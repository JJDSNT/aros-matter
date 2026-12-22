#include "InterfaceSnapshot.h"
#include "MatterDiscovery.h"

#include <lib/dnssd/ServiceNaming.h>
#include <setup_payload/SetupPayload.h>
#include <system/SystemLayerImplSelect.h>
#include <transport/raw/PeerAddress.h>

#include <algorithm>
#include <cstring>
#include <functional>
#include <proto/dnssd.h>
#include <proto/exec.h>

namespace {

using namespace chip;
using namespace matter::aros;
using namespace std::chrono_literals;

class Advertisement
{
public:
    ~Advertisement()
    {
        if (session)
            DNSSD_CloseSession(session);
        if (port)
            DeleteMsgPort(port);
        if (DNSSDBase)
            CloseLibrary(DNSSDBase);
    }

    CHIP_ERROR Register(MatterService type, const char *name, uint16_t portNumber, const IPv6InterfaceAddress &address)
    {
        DNSSDBase = OpenLibrary(reinterpret_cast<CONST_STRPTR>(DNSSDNAME), DNSSD_VERSION);
        VerifyOrReturnError(DNSSDBase != nullptr, CHIP_ERROR_NOT_IMPLEMENTED);
        port = CreateMsgPort();
        VerifyOrReturnError(port != nullptr, CHIP_ERROR_NO_MEMORY);
        VerifyOrReturnError(DNSSD_OpenSessionA(&session, port, nullptr) == DNSSD_OK, CHIP_ERROR_INTERNAL);

        DNSSDAddress native{};
        native.da_Family = DNSSD_FAMILY_IPV6;
        native.da_Length = 16;
        native.da_Interface = address.index;
        std::memcpy(native.da_Bytes, &address.address.sin6_addr, sizeof(native.da_Bytes));
        // Default manual test code has short discriminator 15.
        constexpr uint8_t commissioningTxt[] = {6, 'D', '=', '3', '8', '4', '0', 4, 'C', 'M', '=', '1'};
        constexpr uint8_t operationalTxt[] = {7, 'S', 'I', 'I', '=', '5', '0', '0'};
        const ByteSpan txt = type == MatterService::Commissionable ? ByteSpan(commissioningTxt) : ByteSpan(operationalTxt);
        const Tag subtype = type == MatterService::Commissionable ? static_cast<Tag>(DNSSD_Subtype) : TAG_IGNORE;
        TagItem tags[] = {
            {DNSSD_Interface, address.index},
            {DNSSD_Host, reinterpret_cast<IPTR>("matter-session-bench")},
            {DNSSD_HostAddress, reinterpret_cast<IPTR>(&native)},
            {DNSSD_TXT, reinterpret_cast<IPTR>(txt.data())},
            {DNSSD_TXTLength, txt.size()},
            {subtype, reinterpret_cast<IPTR>("_S15")},
            {subtype, reinterpret_cast<IPTR>("_L3840")},
            {TAG_DONE, 0},
        };
        DNSSDOperationRef operation = nullptr;
        const char *service = type == MatterService::Commissionable ? "_matterc._udp" : "_matter._tcp";
        VerifyOrReturnError(DNSSD_RegisterA(session, name, service, portNumber, &operation, tags) == DNSSD_OK,
                            CHIP_ERROR_INTERNAL);
        return CHIP_NO_ERROR;
    }

private:
    Library *DNSSDBase = nullptr;
    DNSSDSessionRef session = nullptr;
    MsgPort *port = nullptr;
};

CHIP_ERROR BenchLink(System::LayerImplSelect &layer, IPv6InterfaceAddress &address)
{
    std::vector<IPv6InterfaceAddress> interfaces;
    VerifyOrReturnError(ReadIPv6Interfaces(layer.GetArosSocketContext(), interfaces), CHIP_ERROR_INTERNAL);
    const auto link = std::find_if(interfaces.begin(), interfaces.end(), [](const auto &entry) {
        return std::strcmp(entry.name, "eth0") == 0 && IN6_IS_ADDR_LINKLOCAL(&entry.address.sin6_addr);
    });
    VerifyOrReturnError(link != interfaces.end(), CHIP_ERROR_NOT_FOUND);
    address = *link;
    return CHIP_NO_ERROR;
}

constexpr char kCommissionableName[] = "A101000000000001";

CHIP_ERROR DiscoverBenchPeer(System::LayerImplSelect &layer, MatterService type, const char *name, uint16_t port,
                            const SetupDiscriminator *discriminator, Transport::PeerAddress &destination)
{
    IPv6InterfaceAddress address{};
    ReturnErrorOnFailure(BenchLink(layer, address));
    Advertisement advertisement;
    ReturnErrorOnFailure(advertisement.Register(type, name, port, address));
    std::vector<MatterServiceInstance> instances;
    ReturnErrorOnFailure(BrowseMatterServices(type, 2500ms, instances));
    for (const auto &instance : instances) {
        if (type == MatterService::Operational && instance.name != name)
            continue;
        Dnssd::CommissionNodeData node;
        if (ResolveMatterService(type, instance, node) != CHIP_NO_ERROR ||
            (discriminator && (!discriminator->MatchesLongDiscriminator(node.longDiscriminator) || node.commissioningMode == 0)))
            continue;
        for (size_t i = 0; i < node.numIPs; ++i) {
            if (node.ipAddress[i].IsIPv6LinkLocal()) {
                destination = Transport::PeerAddress::UDP(node.ipAddress[i], node.port, node.interfaceId);
                return CHIP_NO_ERROR;
            }
        }
    }
    return CHIP_ERROR_NOT_FOUND;
}

} // namespace

CHIP_ERROR DiscoverExternalCommissionablePeer(const chip::Inet::IPAddress &target,
                                              const chip::SetupDiscriminator &discriminator,
                                              chip::Transport::PeerAddress &destination)
{
    std::vector<MatterServiceInstance> instances;
    ReturnErrorOnFailure(BrowseMatterServices(MatterService::Commissionable, 5s, instances));
    for (const auto &instance : instances) {
        Dnssd::CommissionNodeData node;
        if (ResolveMatterService(MatterService::Commissionable, instance, node) != CHIP_NO_ERROR ||
            !discriminator.MatchesLongDiscriminator(node.longDiscriminator) || node.commissioningMode == 0)
            continue;
        for (size_t i = 0; i < node.numIPs; ++i) {
            if (node.ipAddress[i] == target) {
                destination = Transport::PeerAddress::UDP(target, node.port, node.interfaceId);
                return CHIP_NO_ERROR;
            }
        }
    }
    return CHIP_ERROR_NOT_FOUND;
}

CHIP_ERROR DiscoverCommissionableBenchPeer(chip::System::LayerImplSelect &layer, uint16_t port,
                                           const chip::SetupDiscriminator &discriminator,
                                           chip::Transport::PeerAddress &destination)
{
    return DiscoverBenchPeer(layer, MatterService::Commissionable, kCommissionableName, port, &discriminator, destination);
}

CHIP_ERROR WithCommissionableBenchAdvertisement(chip::System::LayerImplSelect &layer, uint16_t port,
                                                const std::function<CHIP_ERROR()> &serve)
{
    IPv6InterfaceAddress address{};
    ReturnErrorOnFailure(BenchLink(layer, address));
    Advertisement advertisement;
    ReturnErrorOnFailure(advertisement.Register(MatterService::Commissionable, kCommissionableName, port, address));
    return serve();
}

CHIP_ERROR DiscoverOperationalBenchPeer(chip::System::LayerImplSelect &layer, uint16_t port, const chip::PeerId &peer,
                                        chip::Transport::PeerAddress &destination)
{
    char name[chip::Dnssd::Operational::kInstanceNameMaxLength + 1];
    ReturnErrorOnFailure(chip::Dnssd::MakeInstanceName(name, sizeof(name), peer));
    return DiscoverBenchPeer(layer, MatterService::Operational, name, port, nullptr, destination);
}
