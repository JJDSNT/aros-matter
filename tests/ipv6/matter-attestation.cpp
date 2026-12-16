#include <app/MessageDef/InvokeRequestMessage.h>
#include <app/MessageDef/InvokeResponseMessage.h>
#include <app/data-model/Encode.h>
#include <clusters/OperationalCredentials/Commands.h>
#include <messaging/ExchangeMgr.h>
#include <protocols/interaction_model/Constants.h>
#include <system/SystemLayerImplSelect.h>
#include <system/TLVPacketBufferBackingStore.h>
#include <transport/SecureSession.h>
#include <credentials/CertificationDeclaration.h>
#include <credentials/CHIPCert.h>
#include <credentials/DeviceAttestationConstructor.h>
#include <credentials/DeviceAttestationVendorReserved.h>
#include <credentials/attestation_verifier/DefaultDeviceAttestationVerifier.h>
#include <credentials/examples/DeviceAttestationCredsExample.h>
#include <platform/CHIPDeviceConfig.h>

#include <cstdio>
#include <cstring>

namespace {

using namespace chip;
using namespace chip::Credentials;
using Info = DeviceAttestationVerifier::AttestationInfo;
using Result = AttestationVerificationResult;

bool Verify(DefaultDACVerifier &verifier, const Info &info, Result expected, const char *stage)
{
    Result result = Result::kInternalError;
    Callback::Callback<DeviceAttestationVerifier::OnAttestationInformationVerification> callback(
        [](void *context, const Info &, Result status) { *static_cast<Result *>(context) = status; }, &result);
    verifier.VerifyAttestationInformation(info, &callback);
    if (result == expected)
        return true;
    std::printf("FAIL attestation %s (actual %u, expected %u)\n", stage,
                static_cast<unsigned>(result), static_cast<unsigned>(expected));
    return false;
}

using namespace chip::app;
using namespace chip::Messaging;
using namespace chip::System;
namespace OC = chip::app::Clusters::OperationalCredentials;
namespace Commands = OC::Commands;
using chip::Protocols::InteractionModel::MsgType;

template <class Writer, class Command>
CHIP_ERROR EncodeCommand(CommandDataIB::Builder &command, Writer &writer, const Command &fields)
{
    ReturnErrorOnFailure(command.CreatePath().Encode(ConcreteCommandPath(0, OC::Id, Command::GetCommandId())));
    ReturnErrorOnFailure(fields.Encode(writer, TLV::ContextTag(to_underlying(CommandDataIB::Tag::kFields))));
    return command.EndOfCommandDataIB();
}

CHIP_ERROR ReadPath(CommandDataIB::Parser &command, CommandId &id)
{
    CommandPathIB::Parser path;
    ConcreteCommandPath concrete;
    ReturnErrorOnFailure(command.GetPath(&path));
    ReturnErrorOnFailure(path.GetConcreteCommandPath(concrete));
    VerifyOrReturnError(concrete.mEndpointId == 0 && concrete.mClusterId == OC::Id, CHIP_ERROR_INVALID_MESSAGE_TYPE);
    id = concrete.mCommandId;
    return CHIP_NO_ERROR;
}

template <class Response>
CHIP_ERROR SendResponse(ExchangeContext &exchange, const Response &response)
{
    auto packet = PacketBufferHandle::New(1024);
    VerifyOrReturnError(!packet.IsNull(), CHIP_ERROR_NO_MEMORY);
    PacketBufferTLVWriter writer;
    writer.Init(std::move(packet));
    InvokeResponseMessage::Builder message;
    ReturnErrorOnFailure(message.Init(&writer));
    auto &responses = message.SuppressResponse(false).CreateInvokeResponses();
    auto &entry = responses.CreateInvokeResponse();
    DataModel::FabricAwareTLVWriter responseWriter(writer, exchange.GetSessionHandle()->GetFabricIndex());
    ReturnErrorOnFailure(EncodeCommand(entry.CreateCommand(), responseWriter, response));
    ReturnErrorOnFailure(entry.EndOfInvokeResponseIB());
    ReturnErrorOnFailure(responses.EndOfInvokeResponses());
    ReturnErrorOnFailure(message.EndOfInvokeResponseMessage());
    ReturnErrorOnFailure(writer.Finalize(&packet));
    return exchange.SendMessage(MsgType::InvokeCommandResponse, std::move(packet));
}

CHIP_ERROR Respond(ExchangeContext &exchange, PacketBufferHandle &&packet)
{
    PacketBufferTLVReader reader;
    reader.Init(std::move(packet));
    InvokeRequestMessage::Parser message;
    ReturnErrorOnFailure(message.Init(reader));
    bool timed = false, suppress = false;
    ReturnErrorOnFailure(message.GetTimedRequest(&timed));
    ReturnErrorOnFailure(message.GetSuppressResponse(&suppress));
    VerifyOrReturnError(!timed && !suppress, CHIP_ERROR_INVALID_ARGUMENT);

    InvokeRequests::Parser requests;
    ReturnErrorOnFailure(message.GetInvokeRequests(&requests));
    TLV::TLVReader item;
    requests.GetReader(&item);
    ReturnErrorOnFailure(item.Next());
    CommandDataIB::Parser command;
    ReturnErrorOnFailure(command.Init(item));
    VerifyOrReturnError(item.Next() == CHIP_END_OF_TLV, CHIP_ERROR_INVALID_ARGUMENT);
    CommandId id;
    ReturnErrorOnFailure(ReadPath(command, id));
    TLV::TLVReader fields;
    ReturnErrorOnFailure(command.GetFields(&fields));

    auto *provider = Examples::GetExampleDACProvider();
    if (id == Commands::CertificateChainRequest::Id) {
        Commands::CertificateChainRequest::DecodableType request;
        ReturnErrorOnFailure(request.Decode(fields));
        uint8_t certBytes[kMaxDERCertLength];
        MutableByteSpan cert(certBytes);
        switch (request.certificateType) {
        case OC::CertificateChainTypeEnum::kDACCertificate:
            ReturnErrorOnFailure(provider->GetDeviceAttestationCert(cert));
            break;
        case OC::CertificateChainTypeEnum::kPAICertificate:
            ReturnErrorOnFailure(provider->GetProductAttestationIntermediateCert(cert));
            break;
        default:
            return CHIP_ERROR_INVALID_ARGUMENT;
        }
        Commands::CertificateChainResponse::Type response;
        response.certificate = cert;
        return SendResponse(exchange, response);
    }
    VerifyOrReturnError(id == Commands::AttestationRequest::Id, CHIP_ERROR_INVALID_MESSAGE_TYPE);
    Commands::AttestationRequest::DecodableType request;
    ReturnErrorOnFailure(request.Decode(fields));
    VerifyOrReturnError(request.attestationNonce.size() == 32, CHIP_ERROR_INVALID_ARGUMENT);
    uint8_t cdBytes[kMaxCMSSignedCDMessage];
    MutableByteSpan cd(cdBytes);
    ReturnErrorOnFailure(provider->GetCertificationDeclaration(cd));
    const ByteSpan challenge = exchange.GetSessionHandle()->AsSecureSession()->GetCryptoContext().GetAttestationChallenge();
    uint8_t buffer[1024];
    MutableByteSpan elements(buffer, sizeof(buffer) - challenge.size());
    DeviceAttestationVendorReservedConstructor empty(nullptr, 0);
    ReturnErrorOnFailure(ConstructAttestationElements(cd, request.attestationNonce, 0, ByteSpan(), empty, elements));
    std::memcpy(buffer + elements.size(), challenge.data(), challenge.size());
    uint8_t signatureBytes[Crypto::kP256_ECDSA_Signature_Length_Raw];
    MutableByteSpan signature(signatureBytes);
    ReturnErrorOnFailure(provider->SignWithDeviceAttestationKey(ByteSpan(buffer, elements.size() + challenge.size()), signature));
    Commands::AttestationResponse::Type response;
    response.attestationElements = elements;
    response.attestationSignature = signature;
    return SendResponse(exchange, response);
}

class AttestationExchange : public ExchangeDelegate, public UnsolicitedMessageHandler
{
public:
    CHIP_ERROR OnUnsolicitedMessageReceived(const PayloadHeader &, ExchangeDelegate *&delegate) override
    {
        delegate = this;
        return CHIP_NO_ERROR;
    }

    CHIP_ERROR OnMessageReceived(ExchangeContext *exchange, const PayloadHeader &header, PacketBufferHandle &&packet) override
    {
        const auto session = exchange->GetSessionHandle();
        VerifyOrReturnError(session->IsSecureSession() && session->AsSecureSession()->IsPASESession(),
                            CHIP_ERROR_INCORRECT_STATE);
        if (header.HasMessageType(MsgType::InvokeCommandRequest)) {
            mError = Respond(*exchange, std::move(packet));
            return mError;
        }
        VerifyOrReturnError(header.HasMessageType(MsgType::InvokeCommandResponse), CHIP_ERROR_INVALID_MESSAGE_TYPE);
        mResponse = std::move(packet);
        return CHIP_NO_ERROR;
    }

    void OnResponseTimeout(ExchangeContext *) override { mError = CHIP_ERROR_TIMEOUT; }

    template <class Request, class Response>
    CHIP_ERROR Invoke(LayerImplSelect &layer, ExchangeManager &client, const SessionHandle &session,
                      const Request &request, PacketBufferTLVReader &responseStorage, Response &response)
    {
        auto packet = PacketBufferHandle::New(128);
        VerifyOrReturnError(!packet.IsNull(), CHIP_ERROR_NO_MEMORY);
        PacketBufferTLVWriter writer;
        writer.Init(std::move(packet));
        InvokeRequestMessage::Builder message;
        ReturnErrorOnFailure(message.Init(&writer));
        auto &requests = message.SuppressResponse(false).TimedRequest(false).CreateInvokeRequests();
        ReturnErrorOnFailure(EncodeCommand(requests.CreateCommandData(), writer, request));
        ReturnErrorOnFailure(requests.EndOfInvokeRequests());
        ReturnErrorOnFailure(message.EndOfInvokeRequestMessage());
        ReturnErrorOnFailure(writer.Finalize(&packet));

        auto *exchange = client.NewContext(session, this);
        VerifyOrReturnError(exchange != nullptr, CHIP_ERROR_NO_MEMORY);
        exchange->SetResponseTimeout(Clock::Milliseconds32(4000));
        ReturnErrorOnFailure(exchange->SendMessage(MsgType::InvokeCommandRequest, std::move(packet),
                                                  SendMessageFlags::kExpectResponse));
        while (mResponse.IsNull() && mError == CHIP_NO_ERROR) {
            layer.PrepareEvents();
            layer.WaitForEvents();
            layer.HandleEvents();
            VerifyOrReturnError(layer.IsSelectResultValid(), CHIP_ERROR_INTERNAL);
        }
        ReturnErrorOnFailure(mError);
        responseStorage.Init(std::move(mResponse));
        InvokeResponseMessage::Parser responseMessage;
        ReturnErrorOnFailure(responseMessage.Init(responseStorage));
        InvokeResponseIBs::Parser responses;
        ReturnErrorOnFailure(responseMessage.GetInvokeResponses(&responses));
        TLV::TLVReader item;
        responses.GetReader(&item);
        ReturnErrorOnFailure(item.Next());
        InvokeResponseIB::Parser entry;
        ReturnErrorOnFailure(entry.Init(item));
        VerifyOrReturnError(item.Next() == CHIP_END_OF_TLV, CHIP_ERROR_INVALID_ARGUMENT);
        CommandDataIB::Parser command;
        ReturnErrorOnFailure(entry.GetCommand(&command));
        CommandId id;
        ReturnErrorOnFailure(ReadPath(command, id));
        VerifyOrReturnError(id == Response::GetCommandId(), CHIP_ERROR_INVALID_MESSAGE_TYPE);
        TLV::TLVReader fields;
        ReturnErrorOnFailure(command.GetFields(&fields));
        return response.Decode(fields);
    }

private:
    PacketBufferHandle mResponse;
    CHIP_ERROR mError = CHIP_NO_ERROR;
};

bool VerifyReceivedAttestation(ByteSpan clientChallenge, ByteSpan nonce, ByteSpan dac, ByteSpan pai,
                               const Commands::AttestationResponse::DecodableType &response)
{
    const ByteSpan elements = response.attestationElements;
    const ByteSpan signature = response.attestationSignature;
    constexpr auto vendor = static_cast<VendorId>(CHIP_DEVICE_CONFIG_DEVICE_VENDOR_ID);
    constexpr uint16_t product = CHIP_DEVICE_CONFIG_DEVICE_PRODUCT_ID;
    DefaultDACVerifier verifier(GetTestAttestationTrustStore());
    verifier.EnableCdTestKeySupport(false);
    const Info valid(elements, clientChallenge, signature, pai, dac, nonce, vendor, product);
    ArrayAttestationTrustStore emptyStore(nullptr, 0);
    DefaultDACVerifier withoutRoot(&emptyStore);
    if (!Verify(withoutRoot, valid, Result::kPaaNotFound, "PAA absent from trust store"))
        return false;
    if (!Verify(verifier, valid, Result::kSuccess, "trusted development chain"))
        return false;

    const Info wrongProduct(elements, clientChallenge, signature, pai, dac, nonce, vendor, 0);
    if (!Verify(verifier, wrongProduct, Result::kCertificationDeclarationInvalidProductId, "changed reported product"))
        return false;

    uint8_t differentChallenge[Crypto::CHIP_CRYPTO_SYMMETRIC_KEY_LENGTH_BYTES]{};
    if (clientChallenge.size() != sizeof(differentChallenge))
        return false;
    std::memcpy(differentChallenge, clientChallenge.data(), sizeof(differentChallenge));
    differentChallenge[0] ^= 1;
    const Info wrongSession(elements, ByteSpan(differentChallenge), signature, pai, dac, nonce, vendor, product);
    if (!Verify(verifier, wrongSession, Result::kAttestationSignatureInvalid, "changed session challenge"))
        return false;

    uint8_t differentNonce[32];
    std::memcpy(differentNonce, nonce.data(), sizeof(differentNonce));
    differentNonce[0] ^= 1;
    const Info wrongNonce(elements, clientChallenge, signature, pai, dac, ByteSpan(differentNonce), vendor, product);
    if (!Verify(verifier, wrongNonce, Result::kAttestationNonceMismatch, "changed expected nonce"))
        return false;
    std::puts("PASS Matter attestation commands over PASE");
    return true;
}

} // namespace

bool CheckDeviceAttestation(chip::System::LayerImplSelect &layer, chip::Messaging::ExchangeManager &client,
                            chip::Messaging::ExchangeManager &server, const chip::SessionHandle &session)
{
    AttestationExchange handler;
    if (server.RegisterUnsolicitedMessageHandlerForType(MsgType::InvokeCommandRequest, &handler) != CHIP_NO_ERROR)
        return false;
    const CHIP_ERROR result = [&]() -> CHIP_ERROR {
        PacketBufferTLVReader dacStorage, paiStorage, responseStorage;
        Commands::CertificateChainResponse::DecodableType dac, pai;
        Commands::CertificateChainRequest::Type cert;
        cert.certificateType = OC::CertificateChainTypeEnum::kDACCertificate;
        ReturnErrorOnFailure(handler.Invoke(layer, client, session, cert, dacStorage, dac));
        cert.certificateType = OC::CertificateChainTypeEnum::kPAICertificate;
        ReturnErrorOnFailure(handler.Invoke(layer, client, session, cert, paiStorage, pai));

        uint8_t nonce[32];
        ReturnErrorOnFailure(Crypto::DRBG_get_bytes(nonce, sizeof(nonce)));
        Commands::AttestationRequest::Type request;
        request.attestationNonce = ByteSpan(nonce);
        Commands::AttestationResponse::DecodableType response;
        ReturnErrorOnFailure(handler.Invoke(layer, client, session, request, responseStorage, response));
        const ByteSpan challenge = session->AsSecureSession()->GetCryptoContext().GetAttestationChallenge();
        VerifyOrReturnError(VerifyReceivedAttestation(challenge, ByteSpan(nonce), dac.certificate, pai.certificate, response),
                            CHIP_ERROR_INTERNAL);
        return CHIP_NO_ERROR;
    }();
    static_cast<void>(server.UnregisterUnsolicitedMessageHandlerForType(MsgType::InvokeCommandRequest));
    client.CloseAllContextsForDelegate(&handler);
    server.CloseAllContextsForDelegate(&handler);
    if (result != CHIP_NO_ERROR)
        std::printf("FAIL attestation invoke (0x%lx)\n", static_cast<unsigned long>(result.AsInteger()));
    return result == CHIP_NO_ERROR;
}
