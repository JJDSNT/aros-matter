#include "matter-commissioning.h"

#include <access/examples/ExampleAccessControlDelegate.h>
#include <clusters/GeneralCommissioning/Commands.h>
#include <app/MessageDef/InvokeRequestMessage.h>
#include <app/MessageDef/InvokeResponseMessage.h>
#include <app/MessageDef/ReadRequestMessage.h>
#include <app/MessageDef/ReportDataMessage.h>
#include <clusters/Descriptor/AttributeIds.h>
#include <clusters/Descriptor/ClusterId.h>
#include <clusters/OnOff/AttributeIds.h>
#include <clusters/OnOff/Commands.h>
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
#include <credentials/GroupDataProvider.h>
#include <credentials/TestOnlyLocalCertificateAuthority.h>
#include <credentials/attestation_verifier/DefaultDeviceAttestationVerifier.h>
#include <credentials/examples/DeviceAttestationCredsExample.h>
#include <platform/CHIPDeviceConfig.h>

#include <cstdio>
#include <cstring>
#include <vector>
#include <algorithm>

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
namespace GC = chip::app::Clusters::GeneralCommissioning;
using chip::Protocols::InteractionModel::MsgType;
using chip::Protocols::InteractionModel::Status;
namespace OnOff = chip::app::Clusters::OnOff;
namespace Descriptor = chip::app::Clusters::Descriptor;
constexpr EndpointId kRootEndpoint = 0;
// The responder advertises an unrelated endpoint before the light.
constexpr EndpointId kOtherEndpoint = 3;
constexpr EndpointId kLightEndpoint = 17;
constexpr AttributeId kOnOffAttribute = OnOff::Attributes::OnOff::Id;

template <class Writer, class Command>
CHIP_ERROR EncodeCommand(CommandDataIB::Builder &command, Writer &writer, const Command &fields,
                         EndpointId endpoint)
{
    ReturnErrorOnFailure(command.CreatePath().Encode(ConcreteCommandPath(endpoint, Command::GetClusterId(), Command::GetCommandId())));
    ReturnErrorOnFailure(fields.Encode(writer, TLV::ContextTag(to_underlying(CommandDataIB::Tag::kFields))));
    return command.EndOfCommandDataIB();
}

template <class Parser>
CHIP_ERROR ReadPath(const Parser &command, ConcreteCommandPath &concrete)
{
    CommandPathIB::Parser path;
    ReturnErrorOnFailure(command.GetPath(&path));
    return path.GetConcreteCommandPath(concrete);
}

template <class Encode>
CHIP_ERROR SendInvokeReply(ExchangeContext &exchange, Encode encode)
{
    auto packet = PacketBufferHandle::New(1024);
    VerifyOrReturnError(!packet.IsNull(), CHIP_ERROR_NO_MEMORY);
    PacketBufferTLVWriter writer;
    writer.Init(std::move(packet));
    InvokeResponseMessage::Builder message;
    ReturnErrorOnFailure(message.Init(&writer));
    auto &responses = message.SuppressResponse(false).CreateInvokeResponses();
    auto &entry = responses.CreateInvokeResponse();
    ReturnErrorOnFailure(encode(entry, writer));
    ReturnErrorOnFailure(entry.EndOfInvokeResponseIB());
    ReturnErrorOnFailure(responses.EndOfInvokeResponses());
    ReturnErrorOnFailure(message.EndOfInvokeResponseMessage());
    ReturnErrorOnFailure(writer.Finalize(&packet));
    return exchange.SendMessage(MsgType::InvokeCommandResponse, std::move(packet));
}

template <class Response>
CHIP_ERROR SendResponse(ExchangeContext &exchange, const Response &response)
{
    return SendInvokeReply(exchange, [&](InvokeResponseIB::Builder &entry, TLV::TLVWriter &writer) {
        DataModel::FabricAwareTLVWriter responseWriter(writer, exchange.GetSessionHandle()->GetFabricIndex());
        return EncodeCommand(entry.CreateCommand(), responseWriter, response, kRootEndpoint);
    });
}

CHIP_ERROR SendStatus(ExchangeContext &exchange, ClusterId cluster, CommandId id,
                      Status code = Status::Success, EndpointId endpoint = kRootEndpoint)
{
    return SendInvokeReply(exchange, [&](InvokeResponseIB::Builder &entry, TLV::TLVWriter &) -> CHIP_ERROR {
        auto &status = entry.CreateStatus();
        ReturnErrorOnFailure(status.CreatePath().Encode(ConcreteCommandPath(endpoint, cluster, id)));
        ReturnErrorOnFailure(status.CreateErrorStatus().EncodeStatusIB(StatusIB(code)).GetError());
        return status.EndOfCommandStatusIB();
    });
}

CHIP_ERROR SignElements(ExchangeContext &exchange, MutableByteSpan elements, MutableByteSpan &signature)
{
    const ByteSpan challenge = exchange.GetSessionHandle()->AsSecureSession()->GetCryptoContext().GetAttestationChallenge();
    // Callers reserve one challenge's worth of space after the elements.
    std::memcpy(elements.data() + elements.size(), challenge.data(), challenge.size());
    return Examples::GetExampleDACProvider()->SignWithDeviceAttestationKey(
        ByteSpan(elements.data(), elements.size() + challenge.size()), signature);
}

CHIP_ERROR RespondToGeneralCommissioning(ExchangeContext &exchange, CommissioningBench &install,
                                         CommandId id, TLV::TLVReader &fields)
{
    const auto *session = exchange.GetSessionHandle()->AsSecureSession();
    if (id == GC::Commands::ArmFailSafe::Id) {
        VerifyOrReturnError(session->IsPASESession(), CHIP_ERROR_INCORRECT_STATE);
        GC::Commands::ArmFailSafe::DecodableType request;
        ReturnErrorOnFailure(request.Decode(fields));
        ReturnErrorOnFailure(install.Arm(request.expiryLengthSeconds));
        GC::Commands::ArmFailSafeResponse::Type response;
        return SendResponse(exchange, response);
    }
    VerifyOrReturnError(id == GC::Commands::CommissioningComplete::Id, CHIP_ERROR_INVALID_MESSAGE_TYPE);
    GC::Commands::CommissioningComplete::DecodableType request;
    ReturnErrorOnFailure(request.Decode(fields, session->GetFabricIndex()));
    GC::Commands::CommissioningCompleteResponse::Type response;
    if (!session->IsCASESession() || (install.armed && session->GetFabricIndex() != install.staged)) {
        response.errorCode = GC::CommissioningErrorEnum::kInvalidAuthentication;
    } else {
        const Access::RequestPath path{GC::Id, 0, Access::RequestType::kCommandInvokeRequest, id};
        const CHIP_ERROR access = install.accessControl.Check(session->GetSubjectDescriptor(), path,
                                                              Access::Privilege::kAdminister);
        if (access == CHIP_ERROR_ACCESS_DENIED)
            return SendStatus(exchange, GC::Id, id, Protocols::InteractionModel::Status::UnsupportedAccess);
        ReturnErrorOnFailure(access);
        if (install.armed)
            ReturnErrorOnFailure(install.Complete());
        else
            response.errorCode = GC::CommissioningErrorEnum::kNoFailSafe;
    }
    return SendResponse(exchange, response);
}

CHIP_ERROR RespondToCredentialCommand(ExchangeContext &exchange, CommissioningBench &install, CommandId id, TLV::TLVReader &fields)
{
    VerifyOrReturnError(install.armed, CHIP_ERROR_INCORRECT_STATE);
    if (id == Commands::CSRRequest::Id) {
        Commands::CSRRequest::DecodableType request;
        ReturnErrorOnFailure(request.Decode(fields));
        VerifyOrReturnError(request.CSRNonce.size() == 32 && !request.isForUpdateNOC.ValueOr(false),
                            CHIP_ERROR_INVALID_ARGUMENT);
        uint8_t csrBytes[Crypto::kMIN_CSR_Buffer_Size];
        MutableByteSpan csr(csrBytes);
        ReturnErrorOnFailure(install.fabrics.AllocatePendingOperationalKey(NullOptional, csr));
        uint8_t buffer[512 + Crypto::CHIP_CRYPTO_SYMMETRIC_KEY_LENGTH_BYTES];
        MutableByteSpan elements(buffer, 512);
        ReturnErrorOnFailure(ConstructNOCSRElements(csr, request.CSRNonce, ByteSpan(), ByteSpan(), ByteSpan(), elements));
        uint8_t signatureBytes[Crypto::kP256_ECDSA_Signature_Length_Raw];
        MutableByteSpan signature(signatureBytes);
        ReturnErrorOnFailure(SignElements(exchange, elements, signature));
        Commands::CSRResponse::Type response;
        response.NOCSRElements = elements;
        response.attestationSignature = signature;
        return SendResponse(exchange, response);
    }
    if (id == Commands::AddTrustedRootCertificate::Id) {
        Commands::AddTrustedRootCertificate::DecodableType request;
        ReturnErrorOnFailure(request.Decode(fields));
        ReturnErrorOnFailure(install.fabrics.AddNewPendingTrustedRootCert(request.rootCACertificate));
        return SendStatus(exchange, OC::Id, id);
    }
    VerifyOrReturnError(id == Commands::AddNOC::Id, CHIP_ERROR_INVALID_MESSAGE_TYPE);
    Commands::AddNOC::DecodableType request;
    ReturnErrorOnFailure(request.Decode(fields));
    VerifyOrReturnError(IsOperationalNodeId(request.caseAdminSubject) &&
                        request.IPKValue.size() == Crypto::CHIP_CRYPTO_SYMMETRIC_KEY_LENGTH_BYTES,
                        CHIP_ERROR_INVALID_ARGUMENT);
    ReturnErrorOnFailure(install.fabrics.AddNewPendingFabricWithOperationalKeystore(
        request.NOCValue, request.ICACValue.ValueOr(ByteSpan()), request.adminVendorId, &install.staged));
    const FabricInfo *fabric = install.fabrics.FindFabricWithIndex(install.staged);
    VerifyOrReturnError(fabric != nullptr, CHIP_ERROR_INTERNAL);
    uint8_t compressedBytes[sizeof(uint64_t)];
    MutableByteSpan compressed(compressedBytes);
    ReturnErrorOnFailure(fabric->GetCompressedFabricIdBytes(compressed));
    ReturnErrorOnFailure(SetSingleIpkEpochKey(&install.groups, install.staged, request.IPKValue, compressed));

    Commands::NOCResponse::Type response;
    response.statusCode = OC::NodeOperationalCertStatusEnum::kOk;
    response.fabricIndex.SetValue(install.staged);
    ReturnErrorOnFailure(install.GrantAdministrator(request.caseAdminSubject));
    return SendResponse(exchange, response);
}

CHIP_ERROR RespondToOnOff(ExchangeContext &exchange, CommissioningBench &install, CommandId id, TLV::TLVReader &fields)
{
    const auto session = exchange.GetSessionHandle();
    VerifyOrReturnError(session->AsSecureSession()->IsCASESession(), CHIP_ERROR_INCORRECT_STATE);
    const Access::RequestPath path{OnOff::Id, kLightEndpoint, Access::RequestType::kCommandInvokeRequest, id};
    const CHIP_ERROR access = install.accessControl.Check(session->GetSubjectDescriptor(), path, Access::Privilege::kOperate);
    if (access == CHIP_ERROR_ACCESS_DENIED)
        return SendStatus(exchange, OnOff::Id, id, Status::UnsupportedAccess, kLightEndpoint);
    ReturnErrorOnFailure(access);

    bool value = install.lightOn;
    switch (id) {
    case OnOff::Commands::On::Id: {
        OnOff::Commands::On::DecodableType request;
        ReturnErrorOnFailure(request.Decode(fields));
        value = true;
        break;
    }
    case OnOff::Commands::Off::Id: {
        OnOff::Commands::Off::DecodableType request;
        ReturnErrorOnFailure(request.Decode(fields));
        value = false;
        break;
    }
    case OnOff::Commands::Toggle::Id: {
        OnOff::Commands::Toggle::DecodableType request;
        ReturnErrorOnFailure(request.Decode(fields));
        value = !value;
        break;
    }
    default:
        return SendStatus(exchange, OnOff::Id, id, Status::UnsupportedCommand, kLightEndpoint);
    }
    if (value != install.lightOn) {
        install.lightOn = value;
        ++install.lightVersion;
    }
    return SendStatus(exchange, OnOff::Id, id, Status::Success, kLightEndpoint);
}

CHIP_ERROR ReadAttributePath(const AttributePathIB::Parser &path, ConcreteDataAttributePath &concrete)
{
    ReturnErrorOnFailure(path.GetEndpoint(&concrete.mEndpointId));
    ReturnErrorOnFailure(path.GetCluster(&concrete.mClusterId));
    return path.GetAttribute(&concrete.mAttributeId);
}

bool SamePath(const ConcreteDataAttributePath &a, const ConcreteDataAttributePath &b)
{
    return a.mEndpointId == b.mEndpointId && a.mClusterId == b.mClusterId && a.mAttributeId == b.mAttributeId;
}

template <class T, size_t N>
CHIP_ERROR WriteList(TLV::TLVWriter &writer, TLV::Tag tag, const T (&values)[N])
{
    return DataModel::Encode(writer, tag, DataModel::List<const T>(values));
}

CHIP_ERROR EncodeBenchAttribute(TLV::TLVWriter &writer, const ConcreteDataAttributePath &path, const CommissioningBench &install)
{
    const auto tag = TLV::ContextTag(to_underlying(AttributeDataIB::Tag::kData));
    if (SamePath(path, ConcreteDataAttributePath(kLightEndpoint, OnOff::Id, kOnOffAttribute)))
        return writer.PutBoolean(tag, install.lightOn);
    if (SamePath(path, ConcreteDataAttributePath(kRootEndpoint, Descriptor::Id, Descriptor::Attributes::PartsList::Id))) {
        constexpr EndpointId parts[] = {kOtherEndpoint, kLightEndpoint};
        return WriteList(writer, tag, parts);
    }
    VerifyOrReturnError(path.mClusterId == Descriptor::Id && path.mAttributeId == Descriptor::Attributes::ServerList::Id,
                        CHIP_ERROR_INVALID_ARGUMENT);
    if (path.mEndpointId == kOtherEndpoint) {
        constexpr ClusterId servers[] = {Descriptor::Id};
        return WriteList(writer, tag, servers);
    }
    VerifyOrReturnError(path.mEndpointId == kLightEndpoint, CHIP_ERROR_INVALID_ARGUMENT);
    constexpr ClusterId servers[] = {Descriptor::Id, OnOff::Id};
    return WriteList(writer, tag, servers);
}

CHIP_ERROR RespondToLightRead(ExchangeContext &exchange, PacketBufferHandle &&packet, CommissioningBench &install)
{
    const auto session = exchange.GetSessionHandle();
    VerifyOrReturnError(session->AsSecureSession()->IsCASESession(), CHIP_ERROR_INCORRECT_STATE);
    PacketBufferTLVReader reader;
    reader.Init(std::move(packet));
    ReadRequestMessage::Parser request;
    ReturnErrorOnFailure(request.Init(reader));
    AttributePathIBs::Parser paths;
    ReturnErrorOnFailure(request.GetAttributeRequests(&paths));
    TLV::TLVReader item;
    paths.GetReader(&item);
    ReturnErrorOnFailure(item.Next());
    AttributePathIB::Parser path;
    ReturnErrorOnFailure(path.Init(item));
    ConcreteDataAttributePath responsePath;
    ReturnErrorOnFailure(ReadAttributePath(path, responsePath));
    VerifyOrReturnError(item.Next() == CHIP_END_OF_TLV, CHIP_ERROR_INVALID_ARGUMENT);

    const Access::RequestPath readPath{responsePath.mClusterId, responsePath.mEndpointId,
                                      Access::RequestType::kAttributeReadRequest, responsePath.mAttributeId};
    const CHIP_ERROR access = install.accessControl.Check(session->GetSubjectDescriptor(), readPath, Access::Privilege::kView);
    packet = PacketBufferHandle::New(128);
    VerifyOrReturnError(!packet.IsNull(), CHIP_ERROR_NO_MEMORY);
    PacketBufferTLVWriter writer;
    writer.Init(std::move(packet));
    ReportDataMessage::Builder message;
    ReturnErrorOnFailure(message.Init(&writer));
    auto &reports = message.CreateAttributeReportIBs();
    auto &report = reports.CreateAttributeReport();
    if (access == CHIP_ERROR_ACCESS_DENIED) {
        auto &status = report.CreateAttributeStatus();
        ReturnErrorOnFailure(status.CreatePath().Encode(responsePath));
        ReturnErrorOnFailure(status.CreateErrorStatus().EncodeStatusIB(StatusIB(Status::UnsupportedAccess)).GetError());
        ReturnErrorOnFailure(status.EndOfAttributeStatusIB());
    } else {
        ReturnErrorOnFailure(access);
        auto &data = report.CreateAttributeData().DataVersion(install.lightVersion);
        ReturnErrorOnFailure(data.CreatePath().Encode(responsePath));
        ReturnErrorOnFailure(EncodeBenchAttribute(writer, responsePath, install));
        ReturnErrorOnFailure(data.EndOfAttributeDataIB());
    }
    ReturnErrorOnFailure(report.EndOfAttributeReportIB());
    ReturnErrorOnFailure(reports.EndOfAttributeReportIBs());
    message.SuppressResponse(true);
    ReturnErrorOnFailure(message.EndOfReportDataMessage());
    ReturnErrorOnFailure(writer.Finalize(&packet));
    return exchange.SendMessage(MsgType::ReportData, std::move(packet));
}

CHIP_ERROR Respond(ExchangeContext &exchange, PacketBufferHandle &&packet, CommissioningBench &install)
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
    ConcreteCommandPath target;
    ReturnErrorOnFailure(ReadPath(command, target));
    const auto cluster = target.mClusterId;
    const auto id = target.mCommandId;
    VerifyOrReturnError(target.mEndpointId == (cluster == OnOff::Id ? kLightEndpoint : kRootEndpoint),
                        CHIP_ERROR_INVALID_MESSAGE_TYPE);
    TLV::TLVReader fields;
    ReturnErrorOnFailure(command.GetFields(&fields));

    if (cluster == OnOff::Id)
        return RespondToOnOff(exchange, install, id, fields);
    if (cluster == GC::Id)
        return RespondToGeneralCommissioning(exchange, install, id, fields);
    VerifyOrReturnError(cluster == OC::Id && exchange.GetSessionHandle()->AsSecureSession()->IsPASESession(),
                        CHIP_ERROR_INVALID_MESSAGE_TYPE);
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
    if (id != Commands::AttestationRequest::Id)
        return RespondToCredentialCommand(exchange, install, id, fields);
    Commands::AttestationRequest::DecodableType request;
    ReturnErrorOnFailure(request.Decode(fields));
    VerifyOrReturnError(request.attestationNonce.size() == 32, CHIP_ERROR_INVALID_ARGUMENT);
    uint8_t cdBytes[kMaxCMSSignedCDMessage];
    MutableByteSpan cd(cdBytes);
    ReturnErrorOnFailure(provider->GetCertificationDeclaration(cd));
    uint8_t buffer[1024];
    MutableByteSpan elements(buffer, sizeof(buffer) - Crypto::CHIP_CRYPTO_SYMMETRIC_KEY_LENGTH_BYTES);
    DeviceAttestationVendorReservedConstructor empty(nullptr, 0);
    ReturnErrorOnFailure(ConstructAttestationElements(cd, request.attestationNonce, 0, ByteSpan(), empty, elements));
    uint8_t signatureBytes[Crypto::kP256_ECDSA_Signature_Length_Raw];
    MutableByteSpan signature(signatureBytes);
    ReturnErrorOnFailure(SignElements(exchange, elements, signature));
    Commands::AttestationResponse::Type response;
    response.attestationElements = elements;
    response.attestationSignature = signature;
    return SendResponse(exchange, response);
}

class AttestationExchange : public ExchangeDelegate, public UnsolicitedMessageHandler
{
public:
    explicit AttestationExchange(CommissioningBench &install) : mInstallation(install) {}

    CHIP_ERROR OnUnsolicitedMessageReceived(const PayloadHeader &, ExchangeDelegate *&delegate) override
    {
        delegate = this;
        return CHIP_NO_ERROR;
    }

    CHIP_ERROR OnMessageReceived(ExchangeContext *exchange, const PayloadHeader &header, PacketBufferHandle &&packet) override
    {
        const auto session = exchange->GetSessionHandle();
        VerifyOrReturnError(session->IsSecureSession(),
                            CHIP_ERROR_INCORRECT_STATE);
        if (header.HasMessageType(MsgType::InvokeCommandRequest)) {
            mError = Respond(*exchange, std::move(packet), mInstallation);
            return mError;
        }
        if (header.HasMessageType(MsgType::ReadRequest)) {
            mError = RespondToLightRead(*exchange, std::move(packet), mInstallation);
            return mError;
        }
        VerifyOrReturnError(header.HasMessageType(mExpectedResponse), CHIP_ERROR_INVALID_MESSAGE_TYPE);
        mResponse = std::move(packet);
        return CHIP_NO_ERROR;
    }

    void OnResponseTimeout(ExchangeContext *) override { mError = CHIP_ERROR_TIMEOUT; }

    template <class Request, class Decode>
    CHIP_ERROR InvokeEntry(LayerImplSelect &layer, ExchangeManager &client, const SessionHandle &session,
                           const Request &request, PacketBufferTLVReader &responseStorage, Decode decode, EndpointId endpoint)
    {
        auto packet = PacketBufferHandle::New(1024);
        VerifyOrReturnError(!packet.IsNull(), CHIP_ERROR_NO_MEMORY);
        PacketBufferTLVWriter writer;
        writer.Init(std::move(packet));
        InvokeRequestMessage::Builder message;
        ReturnErrorOnFailure(message.Init(&writer));
        auto &requests = message.SuppressResponse(false).TimedRequest(false).CreateInvokeRequests();
        ReturnErrorOnFailure(EncodeCommand(requests.CreateCommandData(), writer, request, endpoint));
        ReturnErrorOnFailure(requests.EndOfInvokeRequests());
        ReturnErrorOnFailure(message.EndOfInvokeRequestMessage());
        ReturnErrorOnFailure(writer.Finalize(&packet));

        ReturnErrorOnFailure(SendRequest(layer, client, session, MsgType::InvokeCommandRequest,
                                         MsgType::InvokeCommandResponse, std::move(packet), responseStorage));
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
        return decode(entry);
    }

    template <class Request, class Response>
    CHIP_ERROR Invoke(LayerImplSelect &layer, ExchangeManager &client, const SessionHandle &session,
                      const Request &request, PacketBufferTLVReader &storage, Response &response)
    {
        return InvokeEntry(layer, client, session, request, storage, [&](InvokeResponseIB::Parser &entry) -> CHIP_ERROR {
            CommandDataIB::Parser command;
            ReturnErrorOnFailure(entry.GetCommand(&command));
            ConcreteCommandPath target;
            ReturnErrorOnFailure(ReadPath(command, target));
            VerifyOrReturnError(target == ConcreteCommandPath(kRootEndpoint, Response::GetClusterId(), Response::GetCommandId()),
                                CHIP_ERROR_INVALID_MESSAGE_TYPE);
            TLV::TLVReader fields;
            ReturnErrorOnFailure(command.GetFields(&fields));
            return response.Decode(fields);
        }, kRootEndpoint);
    }

    template <class Request>
    CHIP_ERROR InvokeStatus(LayerImplSelect &layer, ExchangeManager &client, const SessionHandle &session,
                           const Request &request, EndpointId endpoint = kRootEndpoint)
    {
        PacketBufferTLVReader storage;
        return InvokeEntry(layer, client, session, request, storage, [&](InvokeResponseIB::Parser &entry) -> CHIP_ERROR {
            CommandStatusIB::Parser command;
            ReturnErrorOnFailure(entry.GetStatus(&command));
            ConcreteCommandPath target;
            ReturnErrorOnFailure(ReadPath(command, target));
            VerifyOrReturnError(target == ConcreteCommandPath(endpoint, Request::GetClusterId(), Request::GetCommandId()),
                                CHIP_ERROR_INVALID_MESSAGE_TYPE);
            StatusIB::Parser parser;
            ReturnErrorOnFailure(command.GetErrorStatus(&parser));
            StatusIB status;
            ReturnErrorOnFailure(parser.DecodeStatusIB(status));
            return status.ToChipError();
        }, endpoint);
    }

    template <class Decode>
    CHIP_ERROR ReadAttribute(LayerImplSelect &layer, ExchangeManager &client, const SessionHandle &session,
                             const ConcreteDataAttributePath &requested, Decode decode)
    {
        auto packet = PacketBufferHandle::New(128);
        VerifyOrReturnError(!packet.IsNull(), CHIP_ERROR_NO_MEMORY);
        PacketBufferTLVWriter writer;
        writer.Init(std::move(packet));
        ReadRequestMessage::Builder message;
        ReturnErrorOnFailure(message.Init(&writer));
        auto &paths = message.CreateAttributeRequests();
        ReturnErrorOnFailure(paths.CreatePath().Encode(requested));
        ReturnErrorOnFailure(paths.EndOfAttributePathIBs());
        message.IsFabricFiltered(true);
        ReturnErrorOnFailure(message.EndOfReadRequestMessage());
        ReturnErrorOnFailure(writer.Finalize(&packet));

        PacketBufferTLVReader storage;
        ReturnErrorOnFailure(SendRequest(layer, client, session, MsgType::ReadRequest, MsgType::ReportData,
                                         std::move(packet), storage));
        ReportDataMessage::Parser report;
        ReturnErrorOnFailure(report.Init(storage));
        AttributeReportIBs::Parser reports;
        ReturnErrorOnFailure(report.GetAttributeReportIBs(&reports));
        TLV::TLVReader item;
        reports.GetReader(&item);
        ReturnErrorOnFailure(item.Next());
        AttributeReportIB::Parser entry;
        ReturnErrorOnFailure(entry.Init(item));
        VerifyOrReturnError(item.Next() == CHIP_END_OF_TLV, CHIP_ERROR_INVALID_ARGUMENT);
        AttributeStatusIB::Parser error;
        if (entry.GetAttributeStatus(&error) == CHIP_NO_ERROR) {
            AttributePathIB::Parser path;
            ReturnErrorOnFailure(error.GetPath(&path));
            ConcreteDataAttributePath actual;
            ReturnErrorOnFailure(ReadAttributePath(path, actual));
            VerifyOrReturnError(SamePath(actual, requested), CHIP_ERROR_INVALID_ARGUMENT);
            StatusIB::Parser status;
            ReturnErrorOnFailure(error.GetErrorStatus(&status));
            StatusIB decoded;
            ReturnErrorOnFailure(status.DecodeStatusIB(decoded));
            return decoded.ToChipError();
        }
        AttributeDataIB::Parser data;
        ReturnErrorOnFailure(entry.GetAttributeData(&data));
        AttributePathIB::Parser path;
        ReturnErrorOnFailure(data.GetPath(&path));
        ConcreteDataAttributePath actual;
        ReturnErrorOnFailure(ReadAttributePath(path, actual));
        VerifyOrReturnError(SamePath(actual, requested), CHIP_ERROR_INVALID_ARGUMENT);
        TLV::TLVReader field;
        ReturnErrorOnFailure(data.GetData(&field));
        return decode(field);
    }

private:
    CHIP_ERROR SendRequest(LayerImplSelect &layer, ExchangeManager &client, const SessionHandle &session, MsgType type,
                           MsgType responseType, PacketBufferHandle &&packet, PacketBufferTLVReader &responseStorage)
    {
        mExpectedResponse = responseType;
        auto *exchange = client.NewContext(session, this);
        VerifyOrReturnError(exchange != nullptr, CHIP_ERROR_NO_MEMORY);
        exchange->SetResponseTimeout(Clock::Milliseconds32(4000));
        ReturnErrorOnFailure(exchange->SendMessage(type, std::move(packet),
                                                  SendMessageFlags::kExpectResponse));
        while (mResponse.IsNull() && mError == CHIP_NO_ERROR) {
            layer.PrepareEvents();
            layer.WaitForEvents();
            layer.HandleEvents();
            VerifyOrReturnError(layer.IsSelectResultValid(), CHIP_ERROR_INTERNAL);
        }
        ReturnErrorOnFailure(mError);
        responseStorage.Init(std::move(mResponse));
        return CHIP_NO_ERROR;
    }

    MsgType mExpectedResponse = MsgType::InvokeCommandResponse;
    CommissioningBench &mInstallation;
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

CommissioningBench::~CommissioningBench()
{
    if (armed)
        Revert();
    accessControl.Finish();
    Access::ResetAccessControlToDefault();
}

CHIP_ERROR CommissioningBench::InitAccessControl(PersistentStorageDelegate &storage)
{
    ReturnErrorOnFailure(accessControl.Init(Access::Examples::GetAccessControlDelegate(), deviceTypes));
    Access::SetAccessControl(accessControl);
    return aclStorage.Init(storage, fabrics.begin(), fabrics.end());
}

CHIP_ERROR CommissioningBench::GrantAdministrator(NodeId subject)
{
    Access::AccessControl::Entry entry;
    ReturnErrorOnFailure(accessControl.PrepareEntry(entry));
    ReturnErrorOnFailure(entry.SetFabricIndex(staged));
    ReturnErrorOnFailure(entry.SetPrivilege(Access::Privilege::kAdminister));
    ReturnErrorOnFailure(entry.SetAuthMode(Access::AuthMode::kCase));
    ReturnErrorOnFailure(entry.AddSubject(nullptr, subject));
    return accessControl.CreateEntry(nullptr, staged, nullptr, entry);
}

CHIP_ERROR CommissioningBench::Arm(uint16_t seconds)
{
    VerifyOrReturnError(!armed && seconds > 0 && seconds <= 60, CHIP_ERROR_INVALID_ARGUMENT);
    ReturnErrorOnFailure(layer.StartTimer(Clock::Seconds16(seconds), Expire, this));
    cleanupError = CHIP_NO_ERROR;
    expired = false;
    armed = true;
    return CHIP_NO_ERROR;
}

CHIP_ERROR CommissioningBench::Complete()
{
    VerifyOrReturnError(armed && staged != kUndefinedFabricIndex, CHIP_ERROR_INCORRECT_STATE);
    ReturnErrorOnFailure(fabrics.CommitPendingFabricData());
    layer.CancelTimer(Expire, this);
    armed = false;
    return CHIP_NO_ERROR;
}

void CommissioningBench::Revert()
{
    layer.CancelTimer(Expire, this);
    if (staged != kUndefinedFabricIndex) {
        const CHIP_ERROR access = accessControl.DeleteAllEntriesForFabric(staged);
        const CHIP_ERROR removeIpk = groups.RemoveFabric(staged);
        cleanupError = access != CHIP_NO_ERROR ? access : removeIpk;
    }
    fabrics.RevertPendingFabricData();
    staged = kUndefinedFabricIndex;
    armed = false;
}

void CommissioningBench::Expire(Layer *, void *context)
{
    auto &installation = *static_cast<CommissioningBench *>(context);
    installation.Revert();
    installation.expired = true;
}

bool StageOperationalCredentials(CommissioningBench &installation, ExchangeManager &client, ExchangeManager &server,
                                 const SessionHandle &session, TestOnlyLocalCertificateAuthority &ca, FabricId fabricId,
                                 NodeId node, NodeId admin, ByteSpan ipk, uint16_t failSafeSeconds)
{
    auto &layer = installation.layer;
    AttestationExchange handler(installation);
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
        GC::Commands::ArmFailSafe::Type arm;
        arm.expiryLengthSeconds = failSafeSeconds;
        PacketBufferTLVReader armStorage;
        GC::Commands::ArmFailSafeResponse::DecodableType armResponse;
        ReturnErrorOnFailure(handler.Invoke(layer, client, session, arm, armStorage, armResponse));
        VerifyOrReturnError(armResponse.errorCode == GC::CommissioningErrorEnum::kOk, CHIP_ERROR_INCORRECT_STATE);

        Crypto::P256PublicKey dacKey;
        ReturnErrorOnFailure(Crypto::ExtractPubkeyFromX509Cert(dac.certificate, dacKey));
        uint8_t csrNonce[32];
        ReturnErrorOnFailure(Crypto::DRBG_get_bytes(csrNonce, sizeof(csrNonce)));
        Commands::CSRRequest::Type csrRequest;
        csrRequest.CSRNonce = ByteSpan(csrNonce);
        PacketBufferTLVReader csrStorage;
        Commands::CSRResponse::DecodableType csrResponse;
        ReturnErrorOnFailure(handler.Invoke(layer, client, session, csrRequest, csrStorage, csrResponse));
        DefaultDACVerifier verifier(GetTestAttestationTrustStore());
        ReturnErrorOnFailure(verifier.VerifyNodeOperationalCSRInformation(csrResponse.NOCSRElements, challenge,
            csrResponse.attestationSignature, dacKey, ByteSpan(csrNonce)));
        csrNonce[0] ^= 1;
        VerifyOrReturnError(verifier.VerifyNodeOperationalCSRInformation(csrResponse.NOCSRElements, challenge,
            csrResponse.attestationSignature, dacKey, ByteSpan(csrNonce)) == CHIP_ERROR_INVALID_ARGUMENT,
            CHIP_ERROR_INTERNAL);
        std::puts("PASS Matter CSR rejects a changed nonce");
        ByteSpan csr, echoedNonce, reserved1, reserved2, reserved3;
        ReturnErrorOnFailure(DeconstructNOCSRElements(csrResponse.NOCSRElements, csr, echoedNonce,
                                                    reserved1, reserved2, reserved3));
        ReturnErrorOnFailure(ca.SetIncludeIcac(true).GenerateNocChain(fabricId, node, csr).GetStatus());

        Commands::AddTrustedRootCertificate::Type addRoot;
        addRoot.rootCACertificate = ca.GetRcac();
        ReturnErrorOnFailure(handler.InvokeStatus(layer, client, session, addRoot));
        Commands::AddNOC::Type addNoc;
        addNoc.NOCValue = ca.GetNoc();
        addNoc.ICACValue.SetValue(ca.GetIcac());
        addNoc.IPKValue = ipk;
        addNoc.caseAdminSubject = admin;
        addNoc.adminVendorId = VendorId::TestVendor1;
        PacketBufferTLVReader nocStorage;
        Commands::NOCResponse::DecodableType nocResponse;
        ReturnErrorOnFailure(handler.Invoke(layer, client, session, addNoc, nocStorage, nocResponse));
        VerifyOrReturnError(nocResponse.statusCode == OC::NodeOperationalCertStatusEnum::kOk &&
                            nocResponse.fabricIndex.HasValue() && nocResponse.fabricIndex.Value() == installation.staged,
                            CHIP_ERROR_INTERNAL);
        PacketBufferTLVReader completeStorage;
        GC::Commands::CommissioningCompleteResponse::DecodableType completeResponse;
        ReturnErrorOnFailure(handler.Invoke(layer, client, session, GC::Commands::CommissioningComplete::Type{},
                                            completeStorage, completeResponse));
        VerifyOrReturnError(completeResponse.errorCode == GC::CommissioningErrorEnum::kInvalidAuthentication &&
                            installation.fabrics.GetPendingNewFabricIndex() == installation.staged,
                            CHIP_ERROR_INCORRECT_STATE);
        std::puts("PASS Matter CommissioningComplete rejected over PASE");
        return CHIP_NO_ERROR;
    }();
    static_cast<void>(server.UnregisterUnsolicitedMessageHandlerForType(MsgType::InvokeCommandRequest));
    client.CloseAllContextsForDelegate(&handler);
    server.CloseAllContextsForDelegate(&handler);
    if (result != CHIP_NO_ERROR) {
        installation.Revert();
        std::printf("FAIL commissioning invoke (0x%lx)\n", static_cast<unsigned long>(result.AsInteger()));
    }
    return result == CHIP_NO_ERROR;
}

bool CompleteCommissioning(CommissioningBench &installation, ExchangeManager &client, ExchangeManager &server,
                           const SessionHandle &session, bool restored)
{
    AttestationExchange handler(installation);
    if (server.RegisterUnsolicitedMessageHandlerForType(MsgType::InvokeCommandRequest, &handler) != CHIP_NO_ERROR)
        return false;
    PacketBufferTLVReader storage;
    GC::Commands::CommissioningCompleteResponse::DecodableType response;
    const CHIP_ERROR result = handler.Invoke(installation.layer, client, session,
        GC::Commands::CommissioningComplete::Type{}, storage, response);
    static_cast<void>(server.UnregisterUnsolicitedMessageHandlerForType(MsgType::InvokeCommandRequest));
    client.CloseAllContextsForDelegate(&handler);
    server.CloseAllContextsForDelegate(&handler);
    const auto expected = restored ? GC::CommissioningErrorEnum::kNoFailSafe : GC::CommissioningErrorEnum::kOk;
    if (result != CHIP_NO_ERROR || response.errorCode != expected || installation.armed ||
        installation.fabrics.GetPendingNewFabricIndex() != kUndefinedFabricIndex)
        return false;
    std::puts(restored ? "PASS Matter restored ACL authorized the administrator over CASE" :
                         "PASS Matter CommissioningComplete committed the fabric over CASE");
    return true;
}

bool CheckCommissioningAccessDenied(CommissioningBench &installation, ExchangeManager &client,
                                    ExchangeManager &server, const SessionHandle &session)
{
    AttestationExchange handler(installation);
    if (server.RegisterUnsolicitedMessageHandlerForType(MsgType::InvokeCommandRequest, &handler) != CHIP_NO_ERROR)
        return false;
    const CHIP_ERROR result = handler.InvokeStatus(installation.layer, client, session,
        GC::Commands::CommissioningComplete::Type{});
    static_cast<void>(server.UnregisterUnsolicitedMessageHandlerForType(MsgType::InvokeCommandRequest));
    client.CloseAllContextsForDelegate(&handler);
    server.CloseAllContextsForDelegate(&handler);
    const FabricIndex pending = installation.armed ? installation.staged : kUndefinedFabricIndex;
    if (result != CHIP_IM_GLOBAL_STATUS(UnsupportedAccess) ||
        installation.fabrics.GetPendingNewFabricIndex() != pending)
        return false;
    std::puts(installation.armed ? "PASS Matter ACL denied CommissioningComplete to a different CASE node" :
                                  "PASS Matter restored ACL denied the other CASE node");
    return true;
}

namespace {

template <class T>
CHIP_ERROR ReadList(TLV::TLVReader &field, std::vector<T> &values)
{
    VerifyOrReturnError(field.GetType() == TLV::kTLVType_Array, CHIP_ERROR_WRONG_TLV_TYPE);
    TLV::TLVType outer;
    ReturnErrorOnFailure(field.EnterContainer(outer));
    CHIP_ERROR error;
    while ((error = field.Next()) == CHIP_NO_ERROR) {
        T value;
        ReturnErrorOnFailure(field.Get(value));
        values.push_back(value);
    }
    VerifyOrReturnError(error == CHIP_END_OF_TLV, error);
    return field.ExitContainer(outer);
}

CHIP_ERROR DiscoverLight(AttestationExchange &handler, LayerImplSelect &layer, ExchangeManager &client,
                         const SessionHandle &session, EndpointId &endpoint)
{
    std::vector<EndpointId> parts;
    ReturnErrorOnFailure(handler.ReadAttribute(layer, client, session,
        ConcreteDataAttributePath(kRootEndpoint, Descriptor::Id, Descriptor::Attributes::PartsList::Id),
        [&](TLV::TLVReader &field) { return ReadList(field, parts); }));
    for (EndpointId part : parts) {
        std::vector<ClusterId> clusters;
        ReturnErrorOnFailure(handler.ReadAttribute(layer, client, session,
            ConcreteDataAttributePath(part, Descriptor::Id, Descriptor::Attributes::ServerList::Id),
            [&](TLV::TLVReader &field) { return ReadList(field, clusters); }));
        if (std::find(clusters.begin(), clusters.end(), OnOff::Id) != clusters.end()) {
            endpoint = part;
            return CHIP_NO_ERROR;
        }
    }
    return CHIP_ERROR_NOT_FOUND;
}

} // namespace

bool CheckLightControl(CommissioningBench &installation, ExchangeManager &client, ExchangeManager &server,
                       const SessionHandle &session, bool administrator, EndpointId &endpoint)
{
    AttestationExchange handler(installation);
    if (server.RegisterUnsolicitedMessageHandlerForType(MsgType::InvokeCommandRequest, &handler) != CHIP_NO_ERROR)
        return false;
    const bool readRegistered = server.RegisterUnsolicitedMessageHandlerForType(MsgType::ReadRequest, &handler) == CHIP_NO_ERROR;
    auto &layer = installation.layer;
    const CHIP_ERROR result = [&]() -> CHIP_ERROR {
        VerifyOrReturnError(readRegistered, CHIP_ERROR_INCORRECT_STATE);
        bool state = false;
        const auto readLight = [&] {
            return handler.ReadAttribute(layer, client, session,
                ConcreteDataAttributePath(endpoint, OnOff::Id, kOnOffAttribute),
                [&](TLV::TLVReader &field) { return field.Get(state); });
        };
        if (!administrator) {
            const CHIP_ERROR invoke = handler.InvokeStatus(layer, client, session, OnOff::Commands::On::Type{}, endpoint);
            if (invoke != CHIP_IM_GLOBAL_STATUS(UnsupportedAccess)) {
                std::printf("FAIL OnOff invoke ACL (0x%lx)\n", static_cast<unsigned long>(invoke.AsInteger()));
                return CHIP_ERROR_INTERNAL;
            }
            const CHIP_ERROR read = readLight();
            if (read != CHIP_IM_GLOBAL_STATUS(UnsupportedAccess)) {
                std::printf("FAIL OnOff read ACL (0x%lx)\n", static_cast<unsigned long>(read.AsInteger()));
                return CHIP_ERROR_INTERNAL;
            }
            std::puts("PASS Matter ACL denied OnOff invoke and read to the other CASE node");
            return CHIP_NO_ERROR;
        }
        ReturnErrorOnFailure(DiscoverLight(handler, layer, client, session, endpoint));
        std::printf("PASS Matter Descriptor discovered OnOff endpoint %u\n", static_cast<unsigned>(endpoint));
        const auto expect = [&](bool expected) -> CHIP_ERROR {
            ReturnErrorOnFailure(readLight());
            VerifyOrReturnError(state == expected, CHIP_ERROR_INTERNAL);
            return CHIP_NO_ERROR;
        };
        ReturnErrorOnFailure(expect(false));
        ReturnErrorOnFailure(handler.InvokeStatus(layer, client, session, OnOff::Commands::On::Type{}, endpoint));
        ReturnErrorOnFailure(expect(true));
        ReturnErrorOnFailure(handler.InvokeStatus(layer, client, session, OnOff::Commands::Toggle::Type{}, endpoint));
        ReturnErrorOnFailure(expect(false));
        ReturnErrorOnFailure(handler.InvokeStatus(layer, client, session, OnOff::Commands::Toggle::Type{}, endpoint));
        ReturnErrorOnFailure(expect(true));
        ReturnErrorOnFailure(handler.InvokeStatus(layer, client, session, OnOff::Commands::Off::Type{}, endpoint));
        ReturnErrorOnFailure(expect(false));
        std::puts("PASS Matter OnOff state read after On, Off and Toggle over CASE");
        return CHIP_NO_ERROR;
    }();
    if (readRegistered)
        static_cast<void>(server.UnregisterUnsolicitedMessageHandlerForType(MsgType::ReadRequest));
    static_cast<void>(server.UnregisterUnsolicitedMessageHandlerForType(MsgType::InvokeCommandRequest));
    client.CloseAllContextsForDelegate(&handler);
    server.CloseAllContextsForDelegate(&handler);
    if (result != CHIP_NO_ERROR)
        std::printf("FAIL OnOff interaction (0x%lx)\n", static_cast<unsigned long>(result.AsInteger()));
    return result == CHIP_NO_ERROR;
}
