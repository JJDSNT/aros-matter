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

} // namespace

bool CheckDeviceAttestation(chip::ByteSpan clientChallenge, chip::ByteSpan serverChallenge)
{
    auto *provider = Examples::GetExampleDACProvider();
    uint8_t nonceBytes[32];
    uint8_t cdBytes[kMaxCMSSignedCDMessage], dacBytes[kMaxDERCertLength], paiBytes[kMaxDERCertLength];
    MutableByteSpan cd(cdBytes), dac(dacBytes), pai(paiBytes);
    if (clientChallenge.empty() || !clientChallenge.data_equal(serverChallenge) ||
        Crypto::DRBG_get_bytes(nonceBytes, sizeof(nonceBytes)) != CHIP_NO_ERROR ||
        provider->GetCertificationDeclaration(cd) != CHIP_NO_ERROR ||
        provider->GetDeviceAttestationCert(dac) != CHIP_NO_ERROR ||
        provider->GetProductAttestationIntermediateCert(pai) != CHIP_NO_ERROR)
        return false;

    uint8_t buffer[1024];
    if (serverChallenge.size() >= sizeof(buffer))
        return false;
    MutableByteSpan elements(buffer, sizeof(buffer) - serverChallenge.size());
    DeviceAttestationVendorReservedConstructor emptyVendorFields(nullptr, 0);
    if (ConstructAttestationElements(cd, ByteSpan(nonceBytes), 0, ByteSpan(), emptyVendorFields, elements) != CHIP_NO_ERROR)
        return false;
    std::memcpy(buffer + elements.size(), serverChallenge.data(), serverChallenge.size());
    uint8_t signatureBytes[Crypto::kP256_ECDSA_Signature_Length_Raw];
    MutableByteSpan signature(signatureBytes);
    if (provider->SignWithDeviceAttestationKey(ByteSpan(buffer, elements.size() + serverChallenge.size()), signature) != CHIP_NO_ERROR)
        return false;

    constexpr auto vendor = static_cast<VendorId>(CHIP_DEVICE_CONFIG_DEVICE_VENDOR_ID);
    constexpr uint16_t product = CHIP_DEVICE_CONFIG_DEVICE_PRODUCT_ID;
    DefaultDACVerifier verifier(GetTestAttestationTrustStore());
    verifier.EnableCdTestKeySupport(false);
    const Info valid(elements, clientChallenge, signature, pai, dac, ByteSpan(nonceBytes), vendor, product);
    ArrayAttestationTrustStore emptyStore(nullptr, 0);
    DefaultDACVerifier withoutRoot(&emptyStore);
    if (!Verify(withoutRoot, valid, Result::kPaaNotFound, "PAA absent from trust store"))
        return false;
    if (!Verify(verifier, valid, Result::kSuccess, "trusted development chain"))
        return false;

    const Info wrongProduct(elements, clientChallenge, signature, pai, dac, ByteSpan(nonceBytes), vendor, 0);
    if (!Verify(verifier, wrongProduct, Result::kCertificationDeclarationInvalidProductId, "changed reported product"))
        return false;

    uint8_t differentChallenge[Crypto::CHIP_CRYPTO_SYMMETRIC_KEY_LENGTH_BYTES]{};
    if (clientChallenge.size() != sizeof(differentChallenge))
        return false;
    std::memcpy(differentChallenge, clientChallenge.data(), sizeof(differentChallenge));
    differentChallenge[0] ^= 1;
    const Info wrongSession(elements, ByteSpan(differentChallenge), signature, pai, dac, ByteSpan(nonceBytes), vendor, product);
    if (!Verify(verifier, wrongSession, Result::kAttestationSignatureInvalid, "changed session challenge"))
        return false;

    uint8_t differentNonce[sizeof(nonceBytes)];
    std::memcpy(differentNonce, nonceBytes, sizeof(differentNonce));
    differentNonce[0] ^= 1;
    const Info wrongNonce(elements, clientChallenge, signature, pai, dac, ByteSpan(differentNonce), vendor, product);
    if (!Verify(verifier, wrongNonce, Result::kAttestationNonceMismatch, "changed expected nonce"))
        return false;
    std::puts("PASS Matter attestation bound to PASE session");
    return true;
}
