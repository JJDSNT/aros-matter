#include "FileStorage.h"

#include <crypto/PersistentStorageOperationalKeystore.h>
#include <lib/support/CHIPMem.h>

#include <cstdio>
#include <cstring>

namespace {

using chip::ByteSpan;
using chip::FabricIndex;
using chip::MutableByteSpan;
using chip::PersistentStorageOperationalKeystore;
using chip::Crypto::P256ECDSASignature;
using chip::Crypto::P256PublicKey;
using matter::aros::FileStorage;

constexpr FabricIndex kFabric = 1;
constexpr char kPublicKeyLabel[] = "test-public-key";
constexpr uint8_t kMessage[] = {0x4d, 0x45, 0x31, 0x00, 0x01};
constexpr uint8_t kChangedMessage[] = {0x4d, 0x45, 0x31, 0x00, 0x02};

bool VerifySignature(PersistentStorageOperationalKeystore &keystore, const P256PublicKey &publicKey)
{
    P256ECDSASignature signature;
    return keystore.SignWithOpKeypair(kFabric, ByteSpan(kMessage), signature) == CHIP_NO_ERROR &&
        publicKey.ECDSA_validate_msg_signature(kMessage, sizeof(kMessage), signature) == CHIP_NO_ERROR &&
        publicKey.ECDSA_validate_msg_signature(kChangedMessage, sizeof(kChangedMessage), signature) ==
            CHIP_ERROR_INVALID_SIGNATURE;
}

bool WriteKey(PersistentStorageOperationalKeystore &keystore, FileStorage &storage)
{
    uint8_t buffer[chip::Crypto::kMIN_CSR_Buffer_Size]{};
    MutableByteSpan csr(buffer);
    P256PublicKey publicKey;
    if (keystore.HasOpKeypairForFabric(kFabric) ||
        keystore.NewOpKeypairForFabric(kFabric, csr) != CHIP_NO_ERROR ||
        chip::Crypto::VerifyCertificateSigningRequest(csr.data(), csr.size(), publicKey) != CHIP_NO_ERROR)
        return false;

    P256PublicKey wrongKey = publicKey;
    wrongKey.Bytes()[1] ^= 1;
    if (keystore.ActivateOpKeypairForFabric(kFabric, wrongKey) != CHIP_ERROR_INVALID_PUBLIC_KEY ||
        keystore.CommitOpKeypairForFabric(kFabric) != CHIP_ERROR_INCORRECT_STATE ||
        keystore.ActivateOpKeypairForFabric(kFabric, publicKey) != CHIP_NO_ERROR ||
        keystore.CommitOpKeypairForFabric(kFabric) != CHIP_NO_ERROR ||
        keystore.HasPendingOpKeypair() || !VerifySignature(keystore, publicKey))
        return false;

    return storage.SyncSetKeyValue(kPublicKeyLabel, publicKey.ConstBytes(), publicKey.Length()) == CHIP_NO_ERROR;
}

bool ReadAndRemoveKey(PersistentStorageOperationalKeystore &keystore, FileStorage &storage)
{
    P256PublicKey publicKey;
    uint16_t size = publicKey.Length();
    if (!keystore.HasOpKeypairForFabric(kFabric) ||
        storage.SyncGetKeyValue(kPublicKeyLabel, publicKey.Bytes(), size) != CHIP_NO_ERROR ||
        size != publicKey.Length() || !VerifySignature(keystore, publicKey))
        return false;
    return keystore.RemoveOpKeypairForFabric(kFabric) == CHIP_NO_ERROR &&
        storage.SyncDeleteKeyValue(kPublicKeyLabel) == CHIP_NO_ERROR;
}

bool CheckRemovedKey(PersistentStorageOperationalKeystore &keystore)
{
    P256ECDSASignature signature;
    return !keystore.HasOpKeypairForFabric(kFabric) &&
        keystore.SignWithOpKeypair(kFabric, ByteSpan(kMessage), signature) == CHIP_ERROR_INVALID_FABRIC_INDEX;
}

bool Run(const char *phase, const char *directory)
{
    FileStorage storage(directory);
    PersistentStorageOperationalKeystore keystore;
    if (keystore.Init(&storage) != CHIP_NO_ERROR)
        return false;
    if (std::strcmp(phase, "write") == 0)
        return WriteKey(keystore, storage);
    if (std::strcmp(phase, "read") == 0)
        return ReadAndRemoveKey(keystore, storage);
    return std::strcmp(phase, "deleted") == 0 && CheckRemovedKey(keystore);
}

} // namespace

int main(int argc, char **argv)
{
    if (argc != 3 || chip::Platform::MemoryInit() != CHIP_NO_ERROR)
        return 20;
    const bool passed = Run(argv[1], argv[2]);
    chip::Platform::MemoryShutdown();
    std::printf("%s Matter storage phase %s\n", passed ? "PASS" : "FAIL", argv[1]);
    return passed ? 0 : 20;
}
