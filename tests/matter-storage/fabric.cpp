#include "FileStorage.h"
#include "FirmwareBuildTime.h"

#include <credentials/FabricTable.h>
#include <credentials/PersistentStorageOpCertStore.h>
#include <credentials/TestOnlyLocalCertificateAuthority.h>
#include <crypto/PersistentStorageOperationalKeystore.h>
#include <lib/support/CHIPMem.h>

#include <cstdio>
#include <cstring>

namespace {

using namespace chip;
using namespace chip::Credentials;
using matter::aros::FileStorage;

constexpr FabricIndex kIndex = 1;
constexpr FabricId kFabric = 0x12345678;
constexpr NodeId kNode = 0x87654321;
constexpr VendorId kVendor = VendorId::TestVendor1;
constexpr uint8_t kMessage[] = {0x4d, 0x45, 0x31, 0x03};

bool Ok(CHIP_ERROR error, const char *stage)
{
    if (error == CHIP_NO_ERROR)
        return true;
    std::printf("FAIL %s (0x%lx)\n", stage, static_cast<unsigned long>(error.AsInteger()));
    return false;
}

bool CheckFabric(FabricTable &table)
{
    const FabricInfo *info = table.FindFabricWithIndex(kIndex);
    if (table.FabricCount() != 1 || info == nullptr || info->GetFabricId() != kFabric ||
        info->GetNodeId() != kNode || info->GetVendorId() != kVendor)
        return false;

    uint8_t root[kMaxCHIPCertLength]{}, intermediate[kMaxCHIPCertLength]{}, node[kMaxCHIPCertLength]{};
    MutableByteSpan rootCert(root), intermediateCert(intermediate), nodeCert(node);
    if (!Ok(table.FetchRootCert(kIndex, rootCert), "read RCAC") || rootCert.empty() ||
        !Ok(table.FetchICACert(kIndex, intermediateCert), "read ICAC") || intermediateCert.empty() ||
        !Ok(table.FetchNOCCert(kIndex, nodeCert), "read NOC") || nodeCert.empty())
        return false;

    P256PublicKeySpan publicKeySpan;
    Crypto::P256ECDSASignature signature;
    if (!Ok(ExtractPublicKeyFromChipCert(nodeCert, publicKeySpan), "extract NOC public key") ||
        !Ok(table.SignWithOpKeypair(kIndex, ByteSpan(kMessage), signature), "sign with fabric key"))
        return false;
    const Crypto::P256PublicKey publicKey(publicKeySpan);
    return Ok(publicKey.ECDSA_validate_msg_signature(kMessage, sizeof(kMessage), signature),
              "verify signature with NOC");
}

bool AddPendingFabric(FabricTable &table, TestOnlyLocalCertificateAuthority &authority,
                      FabricId fabric, NodeId node, FabricIndex &index)
{
    uint8_t buffer[Crypto::kMIN_CSR_Buffer_Size]{};
    MutableByteSpan csr(buffer);
    return Ok(table.AllocatePendingOperationalKey(NullOptional, csr), "create fabric CSR") &&
        Ok(authority.SetIncludeIcac(true).GenerateNocChain(fabric, node, csr).GetStatus(), "issue test certificate chain") &&
        Ok(table.AddNewPendingTrustedRootCert(authority.GetRcac()), "stage RCAC") &&
        Ok(table.AddNewPendingFabricWithOperationalKeystore(authority.GetNoc(), authority.GetIcac(),
                                                             kVendor, &index), "stage fabric");
}

bool WriteFabric(FabricTable &table)
{
    TestOnlyLocalCertificateAuthority authority;
    FabricIndex index = kUndefinedFabricIndex;
    if (!Ok(authority.Init().GetStatus(), "initialize test CA") ||
        !AddPendingFabric(table, authority, kFabric, kNode, index) || index != kIndex ||
        !Ok(table.CommitPendingFabricData(), "commit fabric") || !CheckFabric(table))
        return false;

    FabricIndex reverted = kUndefinedFabricIndex;
    if (!AddPendingFabric(table, authority, kFabric + 1, kNode + 1, reverted) || reverted == kIndex)
        return false;
    table.RevertPendingFabricData();
    return table.FindFabricWithIndex(reverted) == nullptr && CheckFabric(table);
}

bool CheckDeleted(FabricTable &table, PersistentStorageOpCertStore &certs, PersistentStorageOperationalKeystore &keys)
{
    using Element = OperationalCertificateStore::CertChainElement;
    return table.FabricCount() == 0 && table.FindFabricWithIndex(kIndex) == nullptr &&
        !keys.HasOpKeypairForFabric(kIndex) &&
        !certs.HasCertificateForFabric(kIndex, Element::kRcac) &&
        !certs.HasCertificateForFabric(kIndex, Element::kIcac) &&
        !certs.HasCertificateForFabric(kIndex, Element::kNoc);
}

bool Run(const char *phase, const char *directory)
{
    FileStorage storage(directory);
    PersistentStorageOperationalKeystore keys;
    PersistentStorageOpCertStore certs;
    FabricTable table;
    if (!Ok(keys.Init(&storage), "initialize keystore") ||
        !Ok(certs.Init(&storage), "initialize certificate store") ||
        !Ok(table.Init({&storage, &keys, &certs}), "initialize fabric table"))
        return false;

    System::Clock::Seconds32 expectedTime, knownGood;
    bool passed = Ok(matter::aros::FirmwareBuildTime(expectedTime), "read firmware build time") &&
        Ok(table.GetLastKnownGoodChipEpochTime(knownGood), "read last-known-good time") && knownGood >= expectedTime;
    if (passed && std::strcmp(phase, "write") == 0) {
        passed = WriteFabric(table);
    } else if (passed && std::strcmp(phase, "read") == 0) {
        passed = CheckFabric(table) && Ok(table.Delete(kIndex), "delete fabric") && CheckDeleted(table, certs, keys);
    } else {
        passed = passed && std::strcmp(phase, "deleted") == 0 && CheckDeleted(table, certs, keys);
    }
    table.Shutdown();
    return passed;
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
