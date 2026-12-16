#include "SocketContext.h"

#include <crypto/DefaultSessionKeystore.h>
#include <gtest/gtest.h>
#include <lib/support/CHIPMem.h>
#include <netinet/in.h>
#include <transport/SecureMessageCodec.h>

#include <cstring>

namespace {

using namespace chip;
using namespace chip::Crypto;
using chip::System::PacketBufferHandle;

class MatterSecureUdp : public testing::Test
{
protected:
    void SetUp() override
    {
        ASSERT_EQ(Platform::MemoryInit(), CHIP_NO_ERROR);
        ASSERT_TRUE(sockets.Open());
        sender = sockets.Create(AF_INET6, SOCK_DGRAM, 0);
        receiver = sockets.Create(AF_INET6, SOCK_DGRAM, 0);
        ASSERT_GE(sender, 0);
        ASSERT_GE(receiver, 0);
    }

    void TearDown() override
    {
        if (sender >= 0)
            sockets.Close(sender);
        if (receiver >= 0)
            sockets.Close(receiver);
        Platform::MemoryShutdown();
    }

    matter::aros::SocketContext sockets;
    int sender = -1;
    int receiver = -1;
};

TEST_F(MatterSecureUdp, AuthenticPacketRoundTripAndRejectsModifiedTag)
{
    DefaultSessionKeystore keys;
    P256Keypair initiatorKey, responderKey;
    ASSERT_EQ(initiatorKey.Initialize(ECPKeyTarget::ECDH), CHIP_NO_ERROR);
    ASSERT_EQ(responderKey.Initialize(ECPKeyTarget::ECDH), CHIP_NO_ERROR);
    CryptoContext initiator, responder;
    constexpr auto mode = CryptoContext::SessionInfoType::kSessionEstablishment;
    ASSERT_EQ(initiator.InitFromKeyPair(keys, initiatorKey, responderKey.Pubkey(), ByteSpan(), mode,
                                       CryptoContext::SessionRole::kInitiator), CHIP_NO_ERROR);
    ASSERT_EQ(responder.InitFromKeyPair(keys, responderKey, initiatorKey.Pubkey(), ByteSpan(), mode,
                                       CryptoContext::SessionRole::kResponder), CHIP_NO_ERROR);

    constexpr uint8_t contents[] = {0x4d, 0x45, 0x31, 0, 0x43};
    constexpr NodeId kSourceNode = 0x1234;
    auto packet = PacketBufferHandle::NewWithData(contents, sizeof(contents));
    ASSERT_FALSE(packet.IsNull());
    PacketHeader header;
    header.SetSessionId(1).SetMessageCounter(42).SetSourceNodeId(kSourceNode);
    PayloadHeader payload;
    payload.SetExchangeID(17).SetInitiator(true);
    CryptoContext::NonceStorage nonce;
    ASSERT_EQ(CryptoContext::BuildNonce(nonce, header.GetSecurityFlags(), header.GetMessageCounter(), kSourceNode),
              CHIP_NO_ERROR);
    ASSERT_EQ(SecureMessageCodec::Encrypt(initiator, nonce, payload, header, packet), CHIP_NO_ERROR);
    ASSERT_EQ(header.EncodeBeforeData(packet), CHIP_NO_ERROR);

    sockaddr_in6 address{};
    address.sin6_family = AF_INET6;
    address.sin6_addr.s6_addr[15] = 1;
    auto *socketAddress = reinterpret_cast<sockaddr *>(&address);
    socklen_t size = sizeof(address);
    ASSERT_EQ(sockets.Bind(receiver, socketAddress, size), 0);
    ASSERT_EQ(sockets.LocalAddress(receiver, socketAddress, &size), 0);
    iovec outVector{packet->Start(), packet->DataLength()};
    msghdr outgoing{};
    outgoing.msg_name = &address;
    outgoing.msg_namelen = size;
    outgoing.msg_iov = &outVector;
    outgoing.msg_iovlen = 1;
    ASSERT_EQ(sockets.Send(sender, outgoing, 0), packet->DataLength());

    fd_set ready;
    FD_ZERO(&ready);
    FD_SET(receiver, &ready);
    timeval timeout{};
    timeout.tv_secs = 2;
    ASSERT_EQ(sockets.WaitForSockets(receiver + 1, &ready, nullptr, nullptr, &timeout), 1);
    ASSERT_TRUE(FD_ISSET(receiver, &ready));
    auto received = PacketBufferHandle::New(packet->DataLength());
    ASSERT_FALSE(received.IsNull());
    iovec inVector{received->Start(), received->AvailableDataLength()};
    msghdr incoming{};
    incoming.msg_iov = &inVector;
    incoming.msg_iovlen = 1;
    const int length = sockets.Receive(receiver, incoming, MSG_DONTWAIT);
    ASSERT_EQ(length, packet->DataLength());
    received->SetDataLength(length);

    auto modified = received.CloneData();
    ASSERT_FALSE(modified.IsNull());
    modified->Start()[length - 1] ^= 1;
    PacketHeader modifiedHeader;
    ASSERT_EQ(modifiedHeader.DecodeAndConsume(modified), CHIP_NO_ERROR);
    PayloadHeader unused;
    EXPECT_NE(SecureMessageCodec::Decrypt(responder, nonce, unused, modifiedHeader, modified), CHIP_NO_ERROR);

    PacketHeader observed;
    ASSERT_EQ(observed.DecodeAndConsume(received), CHIP_NO_ERROR);
    ASSERT_EQ(observed.GetSourceNodeId().ValueOr(0), kSourceNode);
    ASSERT_EQ(observed.GetSessionId(), 1);
    ASSERT_EQ(observed.GetMessageCounter(), 42u);
    ASSERT_EQ(CryptoContext::BuildNonce(nonce, observed.GetSecurityFlags(), observed.GetMessageCounter(),
                                       observed.GetSourceNodeId().Value()), CHIP_NO_ERROR);
    PayloadHeader decrypted;
    ASSERT_EQ(SecureMessageCodec::Decrypt(responder, nonce, decrypted, observed, received), CHIP_NO_ERROR);
    EXPECT_EQ(decrypted.GetExchangeID(), 17);
    ASSERT_EQ(received->DataLength(), sizeof(contents));
    EXPECT_EQ(std::memcmp(received->Start(), contents, sizeof(contents)), 0);
}

} // namespace
