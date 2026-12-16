#include <inet/UDPEndPointImpl.h>
#include <lib/support/CHIPMem.h>
#include <system/SystemLayerImplSelect.h>
#include "InterfaceSnapshot.h"

#include <cstdio>
#include <cstring>

namespace {

using chip::Inet::IPAddress;
using chip::Inet::IPAddressType;
using chip::Inet::InterfaceId;
using chip::Inet::IPPacketInfo;
using chip::Inet::UDPEndPoint;
using chip::Inet::UDPEndPointManagerImpl;
using chip::System::Layer;
using chip::System::LayerImplSelect;
using chip::System::PacketBufferHandle;

constexpr char kPayload[] = "AROS Matter UDP";

struct ReceiveState {
    IPAddress local;
    IPAddress peer;
    InterfaceId interface;
    uint16_t localPort = 0;
    uint16_t peerPort = 0;
    bool received = false;
    bool failed = false;
};

void OnMessage(UDPEndPoint *endpoint, PacketBufferHandle &&message, const IPPacketInfo *info)
{
    auto &state = *static_cast<ReceiveState *>(endpoint->mAppState);
    state.received = info != nullptr && info->DestAddress == state.local &&
        info->SrcAddress == state.peer && info->DestPort == state.localPort &&
        info->SrcPort == state.peerPort && info->Interface.IsPresent() &&
        (!state.interface.IsPresent() || info->Interface == state.interface) &&
        message->DataLength() == sizeof(kPayload) &&
        std::memcmp(message->Start(), kPayload, sizeof(kPayload)) == 0;
    state.failed = !state.received;
}

void OnError(UDPEndPoint *endpoint, CHIP_ERROR, const IPPacketInfo *)
{
    static_cast<ReceiveState *>(endpoint->mAppState)->failed = true;
}

void Deadline(Layer *, void *state)
{
    static_cast<ReceiveState *>(state)->failed = true;
}

bool ExchangeOnEndpoint(LayerImplSelect &layer, UDPEndPoint &endpoint, ReceiveState &state)
{
    if (endpoint.Bind(IPAddressType::kIPv6, state.local, 0, state.interface) != CHIP_NO_ERROR)
        return false;
    state.localPort = endpoint.GetBoundPort();
    if (state.peerPort == 0)
        state.peerPort = state.localPort;
    if (state.localPort == 0 || endpoint.Listen(OnMessage, OnError, &state) != CHIP_NO_ERROR)
        return false;

    auto payload = PacketBufferHandle::NewWithData(kPayload, sizeof(kPayload));
    if (payload.IsNull() ||
        endpoint.SendTo(state.peer, state.peerPort, std::move(payload), state.interface) != CHIP_NO_ERROR)
        return false;

    using chip::System::Clock::Milliseconds32;
    if (layer.StartTimer(Milliseconds32(1500), Deadline, &state) != CHIP_NO_ERROR)
        return false;
    do {
        layer.PrepareEvents();
        layer.WaitForEvents();
        layer.HandleEvents();
    } while (!state.received && !state.failed && layer.IsSelectResultValid());
    layer.CancelTimer(Deadline, &state);
    return state.received;
}

bool Exchange(LayerImplSelect &layer, UDPEndPointManagerImpl &manager, ReceiveState &state)
{
    UDPEndPointManagerImpl::TypedEndPointHandle endpoint;
    if (manager.NewEndPoint(endpoint) != CHIP_NO_ERROR)
        return false;
    const bool passed = ExchangeOnEndpoint(layer, *endpoint, state);
    endpoint->Close();
    return passed;
}

} // namespace

bool CheckMatterUdpEndpoint(LayerImplSelect &layer, const char *interfaceName)
{
    if (chip::Platform::MemoryInit() != CHIP_NO_ERROR)
        return false;
    UDPEndPointManagerImpl manager;
    const bool initialized = manager.Init(layer) == CHIP_NO_ERROR;
    in6_addr loopback{};
    loopback.s6_addr[15] = 1;
    in6_addr parsed{};
    char formatted[INET6_ADDRSTRLEN]{};
    auto &sockets = layer.GetArosSocketContext();
    const bool addressText = sockets.ParseAddress(AF_INET6, "::1", &parsed) == 1 &&
        IN6_IS_ADDR_LOOPBACK(&parsed) &&
        sockets.FormatAddress(AF_INET6, &parsed, formatted, sizeof(formatted)) != nullptr &&
        std::strcmp(formatted, "::1") == 0 &&
        sockets.ParseAddress(AF_INET6, "invalid", &parsed) == 0;
    std::puts(addressText ? "PASS native IPv6 address conversion" : "FAIL native IPv6 address conversion");
    ReceiveState local{IPAddress(loopback), IPAddress(loopback), InterfaceId::Null()};
    bool passed = initialized && addressText && Exchange(layer, manager, local);
    std::puts(passed ? "PASS SDK UDPEndPoint IPv6 loopback exchange" : "FAIL SDK UDPEndPoint IPv6 loopback");
    if (passed && interfaceName != nullptr) {
        std::vector<matter::aros::IPv6InterfaceAddress> addresses;
        passed = false;
        if (matter::aros::ReadIPv6Interfaces(layer.GetArosSocketContext(), addresses)) {
            in6_addr peer{};
            peer.s6_addr[0] = 0xfe;
            peer.s6_addr[1] = 0x80;
            peer.s6_addr[15] = 1;
            for (const auto &entry : addresses) {
                if (std::strcmp(entry.name, interfaceName) == 0 &&
                    IN6_IS_ADDR_LINKLOCAL(&entry.address.sin6_addr)) {
                    ReceiveState scoped{IPAddress(entry.address.sin6_addr), IPAddress(peer), InterfaceId(entry.index)};
                    scoped.peerPort = 5541;
                    char name[IFNAMSIZ];
                    InterfaceId resolved;
                    const bool nameMatches = scoped.interface.GetInterfaceName(name, sizeof(name)) == CHIP_NO_ERROR &&
                        std::strcmp(name, interfaceName) == 0 &&
                        InterfaceId::InterfaceNameToId(name, resolved) == CHIP_NO_ERROR && resolved == scoped.interface &&
                        scoped.interface.GetInterfaceName(name, 1) == CHIP_ERROR_BUFFER_TOO_SMALL;
                    std::puts(nameMatches ? "PASS SDK interface name lookup" : "FAIL SDK interface name lookup");
                    passed = nameMatches && Exchange(layer, manager, scoped);
                    break;
                }
            }
        }
        std::puts(passed ? "PASS SDK UDPEndPoint scoped IPv6 exchange" : "FAIL SDK UDPEndPoint scoped IPv6");
    }
    if (initialized)
        manager.Shutdown();
    chip::Platform::MemoryShutdown();
    return passed;
}
