#include "MatterDiscovery.h"

#include <lib/dnssd/TxtFields.h>
#define DNSSD_NOLIBINLINE
#include <proto/dnssd.h>
#include <proto/dos.h>
#include <proto/exec.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <new>
#include <string_view>

namespace matter::aros {
namespace {

using chip::ByteSpan;
using chip::Inet::IPAddress;
using chip::Inet::InterfaceId;
using Clock = std::chrono::steady_clock;

const char *ServiceType(MatterService type)
{
    return type == MatterService::Commissionable ? "_matterc._udp" : "_matter._tcp";
}

class DiscoverySession
{
public:
    ~DiscoverySession()
    {
        if (session)
            __DNSSD_CloseSession_WB(base, session);
        if (port)
            DeleteMsgPort(port);
        if (base)
            CloseLibrary(base);
    }

    CHIP_ERROR Start()
    {
        base = OpenLibrary(reinterpret_cast<CONST_STRPTR>(DNSSDNAME), DNSSD_VERSION);
        if (!base)
            return CHIP_ERROR_NOT_IMPLEMENTED;
        port = CreateMsgPort();
        if (!port)
            return CHIP_ERROR_NO_MEMORY;
        return __DNSSD_OpenSessionA_WB(base, &session, port, nullptr) == DNSSD_OK ? CHIP_NO_ERROR : CHIP_ERROR_INTERNAL;
    }

    template <class Callback>
    CHIP_ERROR Poll(DNSSDOperationRef operation, Clock::time_point deadline, Callback onEvent)
    {
        const ULONG id = __DNSSD_OperationID_WB(base, operation);
        while (Clock::now() < deadline) {
            ULONG size = buffer.size();
            auto *event = reinterpret_cast<DNSSDEvent *>(buffer.data());
            const LONG status = __DNSSD_ReadEvent_WB(base, session, event, &size);
            if (status == DNSSD_ERR_EMPTY) {
                static_cast<void>(GetMsg(port));
                Delay(1);
                continue;
            }
            if (status != DNSSD_OK || size < sizeof(*event) || size > buffer.size() ||
                event->de_Size != size || event->de_Version != DNSSD_EVENT_VERSION ||
                event->de_HeaderSize != sizeof(*event))
                return CHIP_ERROR_INTERNAL;
            if (event->de_Kind == DNSSD_EVENT_LOST)
                return CHIP_ERROR_INTERNAL;
            if (event->de_Operation == id && onEvent(*event))
                return CHIP_NO_ERROR;
        }
        return CHIP_ERROR_TIMEOUT;
    }

    Library *base = nullptr;
    DNSSDSessionRef session = nullptr;

private:
    MsgPort *port = nullptr;
    alignas(DNSSDEvent) std::array<uint8_t, 16384> buffer;
};

ByteSpan Field(const DNSSDEvent &event, const DNSSDRef &ref)
{
    if (ref.dr_Offset < event.de_HeaderSize || ref.dr_Offset > event.de_Size ||
        ref.dr_Size > event.de_Size - ref.dr_Offset)
        return {};
    return {reinterpret_cast<const uint8_t *>(&event) + ref.dr_Offset, ref.dr_Size};
}

bool ReadTxt(ByteSpan txt, chip::Dnssd::CommissionNodeData &result)
{
    while (!txt.empty()) {
        const size_t length = txt[0];
        if (length + 1 > txt.size())
            return false;
        const uint8_t *start = txt.data() + 1;
        const auto *equals = std::find(start, start + length, '=');
        if (equals != start + length) {
            chip::Dnssd::FillNodeDataFromTxt(ByteSpan(start, equals - start),
                                           ByteSpan(equals + 1, start + length - equals - 1), result);
        }
        txt = txt.SubSpan(length + 1);
    }
    return true;
}

bool ReadResolution(Library *base, MatterService type, const DNSSDEvent &event, const MatterServiceInstance &instance,
                    chip::Dnssd::CommissionNodeData &result)
{
    const auto index = instance.interface.GetPlatformInterface();
    const auto host = Field(event, event.de_Target);
    const auto addresses = Field(event, event.de_Addresses);
    const auto txt = Field(event, event.de_TXT);
    if (event.de_Interface != index || event.de_Port == 0 || host.empty() ||
        addresses.size() != event.de_AddressCount * sizeof(DNSSDAddress) ||
        txt.size() != event.de_TXT.dr_Size ||
        __DNSSD_NameToText_WB(base, host.data(), host.size(), result.hostName, sizeof(result.hostName)) <= 0 ||
        !ReadTxt(txt, result))
        return false;

    result.port = event.de_Port;
    result.interfaceId = instance.interface;
    if (type == MatterService::Commissionable)
        std::memcpy(result.instanceName, instance.name.c_str(), instance.name.size() + 1);
    for (size_t at = 0; at < addresses.size() && result.numIPs < result.kMaxIPAddresses; at += sizeof(DNSSDAddress)) {
        DNSSDAddress address{};
        std::memcpy(&address, addresses.data() + at, sizeof(address));
        if (address.da_Interface != index)
            continue;
        if (address.da_Family == DNSSD_FAMILY_IPV6 && address.da_Length == 16) {
            in6_addr native{};
            std::memcpy(&native, address.da_Bytes, sizeof(native));
            result.ipAddress[result.numIPs++] = IPAddress(native);
        }
#if INET_CONFIG_ENABLE_IPV4
        else if (address.da_Family == DNSSD_FAMILY_IPV4 && address.da_Length == 4) {
            in_addr native{};
            std::memcpy(&native, address.da_Bytes, sizeof(native));
            result.ipAddress[result.numIPs++] = IPAddress(native);
        }
#endif
    }
    return result.IsValid();
}

} // namespace

CHIP_ERROR BrowseMatterServices(MatterService type, std::chrono::milliseconds duration,
                                std::vector<MatterServiceInstance> &instances)
{
    DiscoverySession sd;
    ReturnErrorOnFailure(sd.Start());
    DNSSDOperationRef operation = nullptr;
    if (__DNSSD_BrowseA_WB(sd.base, sd.session, ServiceType(type), &operation, nullptr) != DNSSD_OK)
        return CHIP_ERROR_INTERNAL;

    std::vector<MatterServiceInstance> found;
    try {
        const CHIP_ERROR status = sd.Poll(operation, Clock::now() + duration, [&](const DNSSDEvent &event) {
            if (event.de_Kind == DNSSD_EVENT_END)
                return true;
            const auto name = Field(event, event.de_Instance);
            if (name.empty() || name.size() > 63 || event.de_Interface == 0)
                return false;
            const InterfaceId interface(event.de_Interface);
            const std::string_view instance(reinterpret_cast<const char *>(name.data()), name.size());
            if (instance.find('\0') != std::string_view::npos)
                return false;
            const auto match = std::find_if(found.begin(), found.end(), [&](const auto &seen) {
                return seen.interface == interface && seen.name == instance;
            });
            if (event.de_Kind == DNSSD_EVENT_ADD && match == found.end())
                found.push_back({std::string(instance), interface});
            if (event.de_Kind == DNSSD_EVENT_REMOVE && match != found.end())
                found.erase(match);
            return false;
        });
        if (status != CHIP_NO_ERROR && status != CHIP_ERROR_TIMEOUT)
            return status;
    } catch (const std::bad_alloc &) {
        return CHIP_ERROR_NO_MEMORY;
    }
    instances.swap(found);
    return CHIP_NO_ERROR;
}

CHIP_ERROR ResolveMatterService(MatterService type, const MatterServiceInstance &instance,
                                chip::Dnssd::CommissionNodeData &result)
{
    const auto maxName = type == MatterService::Commissionable ? chip::Dnssd::Commission::kInstanceNameMaxLength
                                                                : chip::Dnssd::Operational::kInstanceNameMaxLength;
    if (!instance.interface.IsPresent() || instance.name.empty() || instance.name.size() > maxName ||
        instance.name.find('\0') != std::string::npos)
        return CHIP_ERROR_INVALID_ARGUMENT;
    DiscoverySession sd;
    ReturnErrorOnFailure(sd.Start());
    TagItem tags[] = {{DNSSD_Interface, instance.interface.GetPlatformInterface()}, {DNSSD_Timeout, 4}, {TAG_DONE, 0}};
    DNSSDOperationRef operation = nullptr;
    if (__DNSSD_ResolveA_WB(sd.base, sd.session, instance.name.c_str(), ServiceType(type), &operation, tags) != DNSSD_OK)
        return CHIP_ERROR_INTERNAL;
    chip::Dnssd::CommissionNodeData resolved;
    bool found = false;
    ReturnErrorOnFailure(sd.Poll(operation, Clock::now() + std::chrono::seconds(5), [&](const DNSSDEvent &event) {
        if (event.de_Kind == DNSSD_EVENT_RESOLVED) {
            resolved.Reset();
            found = ReadResolution(sd.base, type, event, instance, resolved);
        }
        return found || event.de_Kind == DNSSD_EVENT_END;
    }));
    if (!found)
        return CHIP_ERROR_NOT_FOUND;
    result = resolved;
    return CHIP_NO_ERROR;
}

} // namespace matter::aros
