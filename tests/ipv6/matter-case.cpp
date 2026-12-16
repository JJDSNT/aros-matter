#include "FileStorage.h"

#include <credentials/GroupDataProviderImpl.h>
#include <credentials/PersistentStorageOpCertStore.h>
#include <credentials/TestOnlyLocalCertificateAuthority.h>
#include <crypto/DefaultSessionKeystore.h>
#include <crypto/PersistentStorageOperationalKeystore.h>
#include <inet/UDPEndPointImpl.h>
#include <lib/support/CHIPMem.h>
#include <messaging/ExchangeMgr.h>
#include <protocols/echo/Echo.h>
#include <protocols/secure_channel/CASESession.h>
#include <protocols/secure_channel/MessageCounterManager.h>
#include <system/SystemLayerImplSelect.h>
#include <transport/TransportMgrBase.h>
#include <transport/raw/UDP.h>

#include <cstdio>
#include <cstring>

namespace {

using namespace chip;
using namespace chip::Credentials;
using namespace chip::Messaging;
using namespace chip::System;
using namespace chip::Protocols;
using Packet = PacketBufferHandle;

constexpr FabricId kFabricId = 0x12345678;
constexpr NodeId kInitiator = 0x101;
constexpr NodeId kResponder = 0x102;
constexpr uint8_t kIpk[Crypto::CHIP_CRYPTO_SYMMETRIC_KEY_LENGTH_BYTES] = {0x4d, 0x45, 0x31};
constexpr uint8_t kPayload[] = {0x53, 0x69, 0x67, 0x6d, 0x61};

bool Check(CHIP_ERROR err, const char *stage)
{
    if (err == CHIP_NO_ERROR)
        return true;
    std::printf("FAIL %s (0x%lx)\n", stage, static_cast<unsigned long>(err.AsInteger()));
    return false;
}

struct Peer {
    explicit Peer(const char *directory) : storage(directory) {}

    bool Init(LayerImplSelect &layer, Inet::UDPEndPointManagerImpl &endpoints,
              TestOnlyLocalCertificateAuthority &ca, NodeId node)
    {
        if (!Check(keys.Init(&storage), "keystore") ||
            !Check(certs.Init(&storage), "certificate store") ||
            !Check(fabrics.Init({&storage, &keys, &certs}), "fabric table"))
            return false;
        uint8_t csrBuffer[Crypto::kMIN_CSR_Buffer_Size]{};
        MutableByteSpan csr(csrBuffer);
        if (!Check(fabrics.AllocatePendingOperationalKey(NullOptional, csr), "CSR") ||
            !Check(ca.SetIncludeIcac(true).GenerateNocChain(kFabricId, node, csr).GetStatus(), "issue NOC") ||
            !Check(fabrics.AddNewPendingTrustedRootCert(ca.GetRcac()), "stage root") ||
            !Check(fabrics.AddNewPendingFabricWithOperationalKeystore(ca.GetNoc(), ca.GetIcac(),
                                                                     VendorId::TestVendor1, &index), "stage fabric") ||
            !Check(fabrics.CommitPendingFabricData(), "commit fabric"))
            return false;
        groups.SetStorageDelegate(&storage);
        groups.SetSessionKeystore(&sessionKeys);
        uint8_t compressedBytes[sizeof(uint64_t)]{};
        MutableByteSpan compressed(compressedBytes);
        const auto *fabric = fabrics.FindFabricWithIndex(index);
        Transport::UdpListenParameters udpParams(&endpoints);
        udpParams.SetListenPort(0);
        return fabric != nullptr && Check(groups.Init(), "group data") &&
            Check(fabric->GetCompressedFabricIdBytes(compressed), "compressed fabric ID") &&
            Check(SetSingleIpkEpochKey(&groups, index, ByteSpan(kIpk), compressed), "install IPK") &&
            Check(udp.Init(udpParams), "UDP listen") && Check(transport.Init(&udp), "transport") &&
            Check(sessions.Init(&layer, &transport, &counters, &storage, &fabrics, sessionKeys), "session manager") &&
            Check(exchanges.Init(&sessions), "exchange manager") && Check(counters.Init(&exchanges), "message counters");
    }

    ~Peer()
    {
        sessions.ExpireAllSecureSessions();
        counters.Shutdown();
        exchanges.Shutdown();
        sessions.Shutdown();
        transport.Close();
        groups.Finish();
        fabrics.Shutdown();
    }

    matter::aros::FileStorage storage;
    PersistentStorageOperationalKeystore keys;
    PersistentStorageOpCertStore certs;
    FabricTable fabrics;
    Crypto::DefaultSessionKeystore sessionKeys;
    GroupDataProviderImpl groups;
    Transport::UDP udp;
    TransportMgrBase transport;
    SessionManager sessions;
    ExchangeManager exchanges;
    secure_channel::MessageCounterManager counters;
    FabricIndex index = kUndefinedFabricIndex;
};

struct Established : SessionEstablishmentDelegate {
    void OnSessionEstablished(const SessionHandle &session) override { holder.Grab(session); }
    void OnSessionEstablishmentError(CHIP_ERROR error, SessionEstablishmentStage stage) override
    {
        std::printf("CASE failed at stage %u\n", static_cast<unsigned>(stage));
        Check(error, "CASE establishment");
        failed = true;
    }
    SessionHolder holder;
    bool failed = false;
};

struct EchoExchange : ExchangeDelegate, UnsolicitedMessageHandler {
    CHIP_ERROR OnUnsolicitedMessageReceived(const PayloadHeader &, ExchangeDelegate *&delegate) override
    {
        delegate = this;
        return CHIP_NO_ERROR;
    }
    CHIP_ERROR OnMessageReceived(ExchangeContext *exchange, const PayloadHeader &header, Packet &&packet) override
    {
        if (!exchange->GetSessionHandle()->IsSecureSession() || packet->DataLength() != sizeof(kPayload) ||
            std::memcmp(packet->Start(), kPayload, sizeof(kPayload)) != 0)
            return CHIP_ERROR_INVALID_MESSAGE_TYPE;
        if (header.HasMessageType(Echo::MsgType::EchoRequest)) {
            receivedRequest = true;
            return exchange->SendMessage(Echo::MsgType::EchoResponse, std::move(packet));
        }
        receivedResponse = header.HasMessageType(Echo::MsgType::EchoResponse);
        return receivedResponse ? CHIP_NO_ERROR : CHIP_ERROR_INVALID_MESSAGE_TYPE;
    }
    void OnResponseTimeout(ExchangeContext *) override { failed = true; }
    bool receivedRequest = false;
    bool receivedResponse = false;
    bool failed = false;
};

template <class Done>
bool PollUntil(LayerImplSelect &layer, Done done)
{
    bool expired = false;
    const auto timeout = [](Layer *, void *arg) { *static_cast<bool *>(arg) = true; };
    if (!Check(layer.StartTimer(Clock::Milliseconds32(8000), timeout, &expired), "start guard timer"))
        return false;
    while (!done() && !expired) {
        layer.PrepareEvents();
        layer.WaitForEvents();
        layer.HandleEvents();
        if (!layer.IsSelectResultValid())
            break;
    }
    layer.CancelTimer(timeout, &expired);
    return !expired && done();
}

bool ExchangeWithCase(LayerImplSelect &layer, Peer &initiator, Peer &responder)
{
    Established client, server;
    CASESession initiate, accept;
    EchoExchange echo;
    initiate.SetGroupDataProvider(&initiator.groups);
    accept.SetGroupDataProvider(&responder.groups);
    const auto mrp = GetDefaultMRPConfig();
    const auto sigma1 = SecureChannel::MsgType::CASE_Sigma1;
    const auto request = Echo::MsgType::EchoRequest;
    if (!Check(responder.exchanges.RegisterUnsolicitedMessageHandlerForType(sigma1, &accept), "register Sigma1"))
        return false;

    const bool passed = [&] {
        if (!Check(accept.PrepareForSessionEstablishment(responder.sessions, &responder.fabrics, nullptr, nullptr,
                                                        &server, ScopedNodeId(), MakeOptional(mrp)), "prepare responder"))
            return false;
        in6_addr loopback{};
        loopback.s6_addr[15] = 1;
        auto peer = Transport::PeerAddress::UDP(Inet::IPAddress(loopback), responder.udp.GetBoundPort());
        auto unauthenticated = initiator.sessions.CreateUnauthenticatedSession(peer, mrp);
        if (!unauthenticated.HasValue())
            return false;
        auto *exchange = initiator.exchanges.NewContext(unauthenticated.Value(), &initiate);
        if (exchange == nullptr ||
            !Check(initiate.EstablishSession(initiator.sessions, &initiator.fabrics, {kResponder, initiator.index},
                                            exchange, nullptr, nullptr, &client, MakeOptional(mrp)), "start CASE"))
            return false;

        if (!PollUntil(layer, [&] { return (client.holder && server.holder) || client.failed || server.failed; }) ||
            !client.holder || !server.holder || client.holder->GetPeer() != ScopedNodeId(kResponder, initiator.index) ||
            server.holder->GetPeer() != ScopedNodeId(kInitiator, responder.index))
            return false;
        std::puts("PASS CASE Sigma established mutually authenticated sessions");

        auto payload = Packet::NewWithData(kPayload, sizeof(kPayload));
        if (payload.IsNull() ||
            !Check(responder.exchanges.RegisterUnsolicitedMessageHandlerForType(request, &echo), "register echo"))
            return false;
        auto *secure = initiator.exchanges.NewContext(client.holder.Get().Value(), &echo);
        if (secure == nullptr)
            return false;
        return Check(secure->SendMessage(request, std::move(payload), SendMessageFlags::kExpectResponse), "send echo") &&
            PollUntil(layer, [&] { return echo.receivedResponse || echo.failed; }) &&
            echo.receivedRequest && echo.receivedResponse;
    }();
    static_cast<void>(responder.exchanges.UnregisterUnsolicitedMessageHandlerForType(request));
    static_cast<void>(responder.exchanges.UnregisterUnsolicitedMessageHandlerForType(sigma1));
    initiator.exchanges.CloseAllContextsForDelegate(&echo);
    responder.exchanges.CloseAllContextsForDelegate(&echo);
    accept.Clear();
    initiate.Clear();
    // If the guard timer expired, let outstanding Sigma work finish while both peers still exist.
    layer.GetArosWorkQueue().Close();
    // Close any timed-out exchange before its delegate goes out of scope.
    initiator.sessions.ExpireAllSecureSessions();
    responder.sessions.ExpireAllSecureSessions();
    return passed;
}

bool Run()
{
    LayerImplSelect layer;
    if (!Check(layer.Init(), "system layer"))
        return false;
    Inet::UDPEndPointManagerImpl endpoints;
    const bool initialized = Check(endpoints.Init(layer), "endpoint manager");
    const bool passed = initialized && [&] {
        TestOnlyLocalCertificateAuthority ca;
        Peer initiator("SYS:out/initiator"), responder("SYS:out/responder");
        return Check(ca.Init().GetStatus(), "test CA") && initiator.Init(layer, endpoints, ca, kInitiator) &&
            responder.Init(layer, endpoints, ca, kResponder) && ExchangeWithCase(layer, initiator, responder);
    }();
    if (initialized)
        endpoints.Shutdown();
    layer.Shutdown();
    return passed;
}

} // namespace

int main()
{
    if (!Check(chip::Platform::MemoryInit(), "CHIP memory"))
        return 20;
    const bool passed = Run();
    chip::Platform::MemoryShutdown();
    std::puts(passed ? "PASS CASE encrypted echo over IPv6 UDP" : "FAIL CASE bench");
    return passed ? 0 : 20;
}
