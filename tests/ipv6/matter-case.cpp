#include "FileStorage.h"
#include "matter-commissioning.h"

#include <credentials/GroupDataProviderImpl.h>
#include <credentials/PersistentStorageOpCertStore.h>
#include <credentials/TestOnlyLocalCertificateAuthority.h>
#include <crypto/DefaultSessionKeystore.h>
#include <crypto/PersistentStorageOperationalKeystore.h>
#include <inet/UDPEndPointImpl.h>
#include <lib/support/CHIPMem.h>
#include <lib/support/DefaultStorageKeyAllocator.h>
#include <messaging/ExchangeMgr.h>
#include <protocols/echo/Echo.h>
#include <protocols/secure_channel/CASESession.h>
#include <protocols/secure_channel/MessageCounterManager.h>
#include <protocols/secure_channel/PASESession.h>
#include <setup_payload/ManualSetupPayloadParser.h>
#include <system/SystemLayerImplSelect.h>
#include <transport/TransportMgrBase.h>
#include <transport/raw/UDP.h>

#include <cstdio>
#include <cstring>
#include <functional>

CHIP_ERROR DiscoverCommissionableBenchPeer(chip::System::LayerImplSelect &layer, uint16_t port,
                                           const chip::SetupDiscriminator &discriminator,
                                           chip::Transport::PeerAddress &destination);
CHIP_ERROR DiscoverOperationalBenchPeer(chip::System::LayerImplSelect &layer, uint16_t port, const chip::PeerId &peer,
                                        chip::Transport::PeerAddress &destination);
CHIP_ERROR WithCommissionableBenchAdvertisement(chip::System::LayerImplSelect &layer, uint16_t port,
                                                const std::function<CHIP_ERROR()> &serve);
CHIP_ERROR DiscoverExternalCommissionablePeer(const chip::Inet::IPAddress &target,
                                              const chip::SetupDiscriminator &discriminator,
                                              chip::Transport::PeerAddress &destination);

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
constexpr NodeId kOtherNode = 0x103;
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

    bool Init(LayerImplSelect &layer, Inet::UDPEndPointManagerImpl &endpoints)
    {
        if (!Check(keys.Init(&storage), "keystore") ||
            !Check(certs.Init(&storage), "certificate store") ||
            !Check(fabrics.Init({&storage, &keys, &certs}), "fabric table"))
            return false;
        groups.SetStorageDelegate(&storage);
        groups.SetSessionKeystore(&sessionKeys);
        if (!Check(groups.Init(), "group data"))
            return false;
        Transport::UdpListenParameters udpParams(&endpoints);
        udpParams.SetListenPort(0);
        return Check(udp.Init(udpParams), "UDP listen") && Check(transport.Init(&udp), "transport") &&
            Check(sessions.Init(&layer, &transport, &counters, &storage, &fabrics, sessionKeys), "session manager") &&
            Check(exchanges.Init(&sessions), "exchange manager") && Check(counters.Init(&exchanges), "message counters");
    }

    bool Provision(TestOnlyLocalCertificateAuthority &ca, NodeId node)
    {
        uint8_t csrBuffer[Crypto::kMIN_CSR_Buffer_Size]{};
        MutableByteSpan csr(csrBuffer);
        if (!Check(fabrics.AllocatePendingOperationalKey(NullOptional, csr), "CSR") ||
            !Check(ca.SetIncludeIcac(true).GenerateNocChain(kFabricId, node, csr).GetStatus(), "issue NOC") ||
            !Check(fabrics.AddNewPendingTrustedRootCert(ca.GetRcac()), "stage root") ||
            !Check(fabrics.AddNewPendingFabricWithOperationalKeystore(ca.GetNoc(), ca.GetIcac(),
                                                                     VendorId::TestVendor1, &index), "stage fabric") ||
            !Check(fabrics.CommitPendingFabricData(), "commit fabric"))
            return false;
        uint8_t compressedBytes[sizeof(uint64_t)]{};
        MutableByteSpan compressed(compressedBytes);
        const auto *fabric = fabrics.FindFabricWithIndex(index);
        return fabric != nullptr &&
            Check(fabric->GetCompressedFabricIdBytes(compressed), "compressed fabric ID") &&
            Check(SetSingleIpkEpochKey(&groups, index, ByteSpan(kIpk), compressed), "install IPK");
    }

    bool Restore(NodeId node)
    {
        if (fabrics.FabricCount() != 1)
            return false;
        const FabricInfo &fabric = *fabrics.begin();
        if (fabric.GetFabricId() != kFabricId || fabric.GetNodeId() != node)
            return false;
        index = fabric.GetFabricIndex();
        return keys.HasOpKeypairForFabric(index);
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
        std::printf("Session establishment ended at stage %u (0x%lx)\n",
                    static_cast<unsigned>(stage), static_cast<unsigned long>(error.AsInteger()));
        failure = error;
    }
    SessionHolder holder;
    CHIP_ERROR failure = CHIP_NO_ERROR;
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
bool PollUntil(LayerImplSelect &layer, Done done, Clock::Timeout deadline = Clock::Milliseconds32(8000))
{
    bool expired = false;
    const auto timeout = [](Layer *, void *arg) { *static_cast<bool *>(arg) = true; };
    if (!Check(layer.StartTimer(deadline, timeout, &expired), "start guard timer"))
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

bool ResolveOperationalPeer(LayerImplSelect &layer, Peer &initiator, Peer &responder, Transport::PeerAddress &destination)
{
    const auto *fabric = initiator.fabrics.FindFabricWithIndex(initiator.index);
    return fabric != nullptr &&
        Check(DiscoverOperationalBenchPeer(layer, responder.udp.GetBoundPort(),
              PeerId().SetCompressedFabricId(fabric->GetCompressedFabricId()).SetNodeId(kResponder), destination),
              "discover operational peer");
}

bool CheckEcho(LayerImplSelect &layer, Peer &initiator, Peer &responder, const SessionHandle &session)
{
    EchoExchange echo;
    const auto request = Echo::MsgType::EchoRequest;
    auto payload = Packet::NewWithData(kPayload, sizeof(kPayload));
    if (payload.IsNull() ||
        !Check(responder.exchanges.RegisterUnsolicitedMessageHandlerForType(request, &echo), "register echo"))
        return false;
    auto *exchange = initiator.exchanges.NewContext(session, &echo);
    const bool passed = exchange != nullptr &&
        Check(exchange->SendMessage(request, std::move(payload), SendMessageFlags::kExpectResponse), "send echo") &&
        PollUntil(layer, [&] { return echo.receivedResponse || echo.failed; }) &&
        echo.receivedRequest && echo.receivedResponse;
    static_cast<void>(responder.exchanges.UnregisterUnsolicitedMessageHandlerForType(request));
    initiator.exchanges.CloseAllContextsForDelegate(&echo);
    responder.exchanges.CloseAllContextsForDelegate(&echo);
    return passed;
}

bool ExchangeWithPase(LayerImplSelect &layer, Peer &initiator, Peer &responder, CommissioningBench &commissioning,
                      TestOnlyLocalCertificateAuthority &ca, const Transport::PeerAddress &destination,
                      uint32_t setupPin, uint16_t failSafeSeconds, bool wrongPin)
{
    constexpr uint32_t kIterations = 1000;
    constexpr uint8_t kSalt[16] = {0x4d, 0x45, 0x33};
    uint32_t pin = 20202021; // Disposable test setup code.
    Crypto::Spake2pVerifier verifier;
    if (!Check(PASESession::GeneratePASEVerifier(verifier, kIterations, ByteSpan(kSalt), false, pin), "generate verifier"))
        return false;

    Established client, server;
    PASESession initiate, accept;
    const auto request = SecureChannel::MsgType::PBKDFParamRequest;
    const auto mrp = MakeOptional(GetDefaultMRPConfig());
    if (!Check(responder.exchanges.RegisterUnsolicitedMessageHandlerForType(request, &accept), "register PBKDF request"))
        return false;
    const bool passed = [&] {
        if (!Check(accept.WaitForPairing(responder.sessions, verifier, kIterations, ByteSpan(kSalt), mrp, &server),
                   "prepare PASE responder"))
            return false;
        auto session = initiator.sessions.CreateUnauthenticatedSession(destination, mrp.Value());
        if (!session.HasValue())
            return false;
        auto *exchange = initiator.exchanges.NewContext(session.Value(), &initiate);
        if (exchange == nullptr ||
            !Check(initiate.Pair(initiator.sessions, setupPin + (wrongPin ? 1 : 0), mrp, exchange, &client),
                   "start PASE"))
            return false;
        if (!PollUntil(layer, [&] {
                return (client.holder && server.holder) ||
                    (wrongPin ? client.failure != CHIP_NO_ERROR && server.failure != CHIP_NO_ERROR
                              : client.failure != CHIP_NO_ERROR || server.failure != CHIP_NO_ERROR);
            }))
            return false;
        if (wrongPin) {
            return !client.holder && !server.holder && client.failure == CHIP_ERROR_INTERNAL &&
                server.failure == CHIP_ERROR_INVALID_PASE_PARAMETER;
        }
        return client.holder && server.holder && client.holder->IsSecureSession() && server.holder->IsSecureSession() &&
            client.holder->AsSecureSession()->IsPASESession() &&
            server.holder->AsSecureSession()->IsPASESession() &&
            CheckEcho(layer, initiator, responder, client.holder.Get().Value()) &&
            StageOperationalCredentials(commissioning, initiator.exchanges, responder.exchanges,
                                        client.holder.Get().Value(), ca, kFabricId, kResponder, kInitiator,
                                        ByteSpan(kIpk), failSafeSeconds);
    }();
    static_cast<void>(responder.exchanges.UnregisterUnsolicitedMessageHandlerForType(request));
    initiate.Clear();
    accept.Clear();
    initiator.sessions.ExpireAllSecureSessions();
    responder.sessions.ExpireAllSecureSessions();
    if (passed && !wrongPin)
        std::puts("PASS PASE used the DNS-SD destination");
    if (passed)
        std::puts(wrongPin ? "PASS PASE rejected incorrect setup PIN" : "PASS PASE encrypted echo over IPv6 UDP");
    return passed;
}

bool ExchangeWithCase(LayerImplSelect &layer, Peer &initiator, Peer &responder, CommissioningBench &commissioning,
                      const Transport::PeerAddress &destination, NodeId initiatorNode, bool administrator,
                      EndpointId *discovered = nullptr)
{
    const bool restored = discovered != nullptr;
    Established client, server;
    CASESession initiate, accept;
    initiate.SetGroupDataProvider(&initiator.groups);
    accept.SetGroupDataProvider(&responder.groups);
    const auto mrp = GetDefaultMRPConfig();
    const auto sigma1 = SecureChannel::MsgType::CASE_Sigma1;
    if (!Check(responder.exchanges.RegisterUnsolicitedMessageHandlerForType(sigma1, &accept), "register Sigma1"))
        return false;

    const bool passed = [&] {
        if (!Check(accept.PrepareForSessionEstablishment(responder.sessions, &responder.fabrics, nullptr, nullptr,
                                                        &server, ScopedNodeId(), MakeOptional(mrp)), "prepare responder"))
            return false;
        auto unauthenticated = initiator.sessions.CreateUnauthenticatedSession(destination, mrp);
        if (!unauthenticated.HasValue())
            return false;
        auto *exchange = initiator.exchanges.NewContext(unauthenticated.Value(), &initiate);
        if (exchange == nullptr ||
            !Check(initiate.EstablishSession(initiator.sessions, &initiator.fabrics, {kResponder, initiator.index},
                                            exchange, nullptr, nullptr, &client, MakeOptional(mrp)), "start CASE"))
            return false;

        if (!PollUntil(layer, [&] { return (client.holder && server.holder) || client.failure != CHIP_NO_ERROR || server.failure != CHIP_NO_ERROR; }) ||
            !client.holder || !server.holder || client.holder->GetPeer() != ScopedNodeId(kResponder, initiator.index) ||
            server.holder->GetPeer() != ScopedNodeId(initiatorNode, responder.index))
            return false;

        std::puts("PASS CASE used the DNS-SD destination");
        if (!administrator)
            return CheckCommissioningAccessDenied(commissioning, initiator.exchanges, responder.exchanges,
                                                  client.holder.Get().Value()) &&
                (!restored || CheckLightControl(commissioning, initiator.exchanges, responder.exchanges,
                                                client.holder.Get().Value(), false, *discovered));
        std::puts("PASS CASE Sigma established mutually authenticated sessions");
        return CompleteCommissioning(commissioning, initiator.exchanges, responder.exchanges,
                                     client.holder.Get().Value(), restored) &&
            (!restored || CheckLightControl(commissioning, initiator.exchanges, responder.exchanges,
                                            client.holder.Get().Value(), true, *discovered)) &&
            CheckEcho(layer, initiator, responder, client.holder.Get().Value());
    }();
    static_cast<void>(responder.exchanges.UnregisterUnsolicitedMessageHandlerForType(sigma1));
    accept.Clear();
    initiate.Clear();
    // If the guard timer expired, let outstanding Sigma work finish while both peers still exist.
    if (!passed || administrator != restored)
        layer.GetArosWorkQueue().Close();
    // Close any timed-out exchange before its delegate goes out of scope.
    initiator.sessions.ExpireAllSecureSessions();
    responder.sessions.ExpireAllSecureSessions();
    return passed;
}

bool ServeExternalPase(LayerImplSelect &layer, Inet::UDPEndPointManagerImpl &endpoints)
{
    Peer responder("SYS:out/responder");
    if (!responder.Init(layer, endpoints))
        return false;
    constexpr uint32_t iterations = 1000;
    constexpr uint8_t salt[16] = {0x4d, 0x45, 0x33};
    uint32_t pin = 20202021;
    Crypto::Spake2pVerifier verifier;
    if (!Check(PASESession::GeneratePASEVerifier(verifier, iterations, ByteSpan(salt), false, pin), "interop verifier"))
        return false;
    Established server;
    PASESession accept;
    const auto request = SecureChannel::MsgType::PBKDFParamRequest;
    if (!Check(responder.exchanges.RegisterUnsolicitedMessageHandlerForType(request, &accept), "interop PBKDF handler"))
        return false;
    const CHIP_ERROR result = WithCommissionableBenchAdvertisement(layer, responder.udp.GetBoundPort(), [&]() -> CHIP_ERROR {
        ReturnErrorOnFailure(accept.WaitForPairing(responder.sessions, verifier, iterations, ByteSpan(salt),
                                                   MakeOptional(GetDefaultMRPConfig()), &server));
        std::puts("READY AROS PASE responder");
        std::fflush(stdout);
        VerifyOrReturnError(PollUntil(layer, [&] { return server.holder || server.failure != CHIP_NO_ERROR; },
                                      Clock::Milliseconds32(30000)), CHIP_ERROR_TIMEOUT);
        ReturnErrorOnFailure(server.failure);
        VerifyOrReturnError(server.holder && server.holder->IsSecureSession() &&
                            server.holder->AsSecureSession()->IsPASESession() &&
                            server.holder->AsSecureSession()->GetPeerAddress().GetIPAddress().IsIPv6LinkLocal(),
                            CHIP_ERROR_INTERNAL);
        return CHIP_NO_ERROR;
    });
    static_cast<void>(responder.exchanges.UnregisterUnsolicitedMessageHandlerForType(request));
    accept.Clear();
    responder.sessions.ExpireAllSecureSessions();
    if (!Check(result, "external PASE"))
        return false;
    std::puts("PASS AROS established PASE with the Linux reference commissioner");
    return true;
}

bool InitiateExternalPase(LayerImplSelect &layer, Inet::UDPEndPointManagerImpl &endpoints, const char *address)
{
    Inet::IPAddress target;
    if (!Inet::IPAddress::FromString(address, target) || !target.IsIPv6LinkLocal()) {
        std::puts("FAIL expected an IPv6 link-local target");
        return false;
    }
    SetupPayload payload;
    char code[32]{};
    auto *input = std::fopen("SYS:out/setup-code", "r");
    if (input == nullptr) {
        std::puts("FAIL missing private setup-code file");
        return false;
    }
    const bool read = std::fgets(code, sizeof(code), input) != nullptr && std::fgetc(input) == EOF && !std::ferror(input);
    std::fclose(input);
    code[std::strcspn(code, "\r\n")] = '\0';
    if (!read ||
        !Check(ManualSetupPayloadParser(code).populatePayload(payload), "parse manual setup code"))
        return false;

    Peer initiator("SYS:out/initiator");
    Transport::PeerAddress destination;
    if (!initiator.Init(layer, endpoints) ||
        !Check(DiscoverExternalCommissionablePeer(target, payload.discriminator, destination),
               "discover external commissionable peer"))
        return false;
    std::puts("PASS discovered the external commissionable peer");
    const auto mrp = MakeOptional(GetDefaultMRPConfig());
    auto session = initiator.sessions.CreateUnauthenticatedSession(destination, mrp.Value());
    if (!session.HasValue())
        return false;
    Established client;
    PASESession pairing;
    auto *exchange = initiator.exchanges.NewContext(session.Value(), &pairing);
    const bool passed = exchange != nullptr &&
        Check(pairing.Pair(initiator.sessions, payload.setUpPINCode, mrp, exchange, &client), "initiate external PASE") &&
        PollUntil(layer, [&] { return client.holder || client.failure != CHIP_NO_ERROR; }, Clock::Milliseconds32(30000)) &&
        client.holder && client.holder->IsSecureSession() && client.holder->AsSecureSession()->IsPASESession();
    pairing.Clear();
    initiator.sessions.ExpireAllSecureSessions();
    std::puts(passed ? "PASS AROS initiated PASE with the external peer" : "FAIL external PASE initiator");
    return passed;
}

bool Run(bool restored, bool external, const char *target)
{
    LayerImplSelect layer;
    if (!Check(layer.Init(), "system layer"))
        return false;
    Inet::UDPEndPointManagerImpl endpoints;
    const bool initialized = Check(endpoints.Init(layer), "endpoint manager");
    const bool passed = initialized && [&] {
        if (external)
            return ServeExternalPase(layer, endpoints);
        if (target != nullptr)
            return InitiateExternalPase(layer, endpoints, target);
        TestOnlyLocalCertificateAuthority ca;
        Peer initiator("SYS:out/initiator"), responder("SYS:out/responder"), other("SYS:out/other");
        CommissioningBench commissioning(layer, responder.fabrics, responder.groups);
        if (!initiator.Init(layer, endpoints) || !responder.Init(layer, endpoints) ||
            !other.Init(layer, endpoints) || !Check(commissioning.InitAccessControl(responder.storage), "access control"))
            return false;

        Transport::PeerAddress operational;
        if (restored) {
            size_t count = 0;
            EndpointId discovered = kInvalidEndpointId;
            return initiator.Restore(kInitiator) && responder.Restore(kResponder) && other.Restore(kOtherNode) &&
                Check(commissioning.accessControl.GetEntryCount(responder.index, count), "read restored ACL") &&
                count == 1 && ResolveOperationalPeer(layer, initiator, responder, operational) &&
                ExchangeWithCase(layer, initiator, responder, commissioning, operational, kInitiator, true, &discovered) &&
                ExchangeWithCase(layer, other, responder, commissioning, operational, kOtherNode, false, &discovered);
        }

        SetupPayload payload;
        Transport::PeerAddress commissionable;
        if (!Check(ManualSetupPayloadParser("34970112332").populatePayload(payload), "parse manual setup code") ||
            payload.setUpPINCode != 20202021 ||
            !Check(DiscoverCommissionableBenchPeer(layer, responder.udp.GetBoundPort(), payload.discriminator, commissionable),
                   "discover commissionable peer") ||
            !ExchangeWithPase(layer, initiator, responder, commissioning, ca, commissionable, payload.setUpPINCode, 0, true) ||
            !Check(ca.Init().GetStatus(), "test CA") ||
            !ExchangeWithPase(layer, initiator, responder, commissioning, ca, commissionable, payload.setUpPINCode, 4, false))
            return false;

        const FabricIndex expiredIndex = commissioning.staged;
        GroupDataProvider::KeySet ipk;
        size_t aclCount = 0;
        uint8_t aclBytes[128];
        uint16_t aclSize = sizeof(aclBytes);
        const auto aclKey = DefaultStorageKeyAllocator::AccessControlAclEntry(expiredIndex, 0);
        if (!Check(commissioning.accessControl.GetEntryCount(expiredIndex, aclCount), "read pending ACL") || aclCount != 1 ||
            !Check(responder.storage.SyncGetKeyValue(aclKey.KeyName(), aclBytes, aclSize), "read persisted pending ACL") ||
            !Check(responder.groups.GetIpkKeySet(expiredIndex, ipk), "read pending IPK") ||
            !PollUntil(layer, [&] { return commissioning.expired; }))
            return false;
        bool isUpdate = false;
        aclSize = sizeof(aclBytes);
        if (!Check(commissioning.cleanupError, "remove expired IPK") || responder.fabrics.FabricCount() != 0 ||
            responder.fabrics.HasPendingOperationalKey(isUpdate) ||
            responder.fabrics.GetPendingNewFabricIndex() != kUndefinedFabricIndex ||
            !Check(commissioning.accessControl.GetEntryCount(expiredIndex, aclCount), "read expired ACL") || aclCount != 0 ||
            responder.storage.SyncGetKeyValue(aclKey.KeyName(), aclBytes, aclSize) != CHIP_ERROR_PERSISTED_STORAGE_VALUE_NOT_FOUND ||
            responder.groups.GetIpkKeySet(expiredIndex, ipk) != CHIP_ERROR_NOT_FOUND)
            return false;
        std::puts("PASS Matter fail-safe expiry reverted the pending fabric");

        if (!ExchangeWithPase(layer, initiator, responder, commissioning, ca, commissionable, payload.setUpPINCode, 30, false) ||
            !initiator.Provision(ca, kInitiator) || !other.Provision(ca, kOtherNode))
            return false;
        responder.index = commissioning.staged;
        return ResolveOperationalPeer(layer, initiator, responder, operational) &&
            ExchangeWithCase(layer, other, responder, commissioning, operational, kOtherNode, false) &&
            ExchangeWithCase(layer, initiator, responder, commissioning, operational, kInitiator, true);
    }();
    if (initialized)
        endpoints.Shutdown();
    layer.Shutdown();
    return passed;
}

} // namespace

int main(int argc, char **argv)
{
    const bool restored = argc == 2 && std::strcmp(argv[1], "restore") == 0;
    const bool external = argc == 2 && std::strcmp(argv[1], "external-pase") == 0;
    const char *target = argc == 3 && std::strcmp(argv[1], "initiate-pase") == 0 ? argv[2] : nullptr;
    if (argc != 1 && !restored && !external && target == nullptr)
        return 20;
    if (!Check(chip::Platform::MemoryInit(), "CHIP memory"))
        return 20;
    const bool passed = Run(restored, external, target);
    chip::Platform::MemoryShutdown();
    if (target == nullptr && (!external || !passed))
        std::puts(passed ? "PASS CASE encrypted echo over IPv6 UDP" : "FAIL Matter session bench");
    return passed ? 0 : 20;
}
