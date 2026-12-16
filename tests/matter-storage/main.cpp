#include "FileStorage.h"

#include <array>
#include <cstdio>
#include <cstring>
#include <string>
#include <sys/stat.h>

namespace {

using matter::aros::FileStorage;

constexpr char kKey[] = "../fabric:1";
constexpr char kMaxKey[] = "0123456789abcdef0123456789abcdef";
constexpr std::array<unsigned char, 4> kBefore{0, 1, 255, 3};
constexpr std::array<unsigned char, 4> kAfter{4, 0, 5, 254};

bool ReadValue(FileStorage &storage, const std::array<unsigned char, 4> &expected)
{
    std::array<unsigned char, 4> data{};
    uint16_t size = data.size();
    return storage.SyncGetKeyValue(kKey, data.data(), size) == CHIP_NO_ERROR &&
        size == data.size() && data == expected;
}

bool CheckWrite(FileStorage &storage, const std::string &directory)
{
    if (storage.SyncDeleteKeyValue(kKey) != CHIP_ERROR_PERSISTED_STORAGE_VALUE_NOT_FOUND ||
        storage.SyncSetKeyValue(kKey, kBefore.data(), kBefore.size()) != CHIP_NO_ERROR ||
        storage.SyncSetKeyValue(kKey, kAfter.data(), kAfter.size()) != CHIP_NO_ERROR ||
        storage.SyncSetKeyValue(kMaxKey, nullptr, 0) != CHIP_NO_ERROR ||
        storage.SyncSetKeyValue(kKey, nullptr, 1) != CHIP_ERROR_INVALID_ARGUMENT ||
        !ReadValue(storage, kAfter))
        return false;

    // The next update targets slot 0. A non-empty directory prevents publication.
    const auto blocked = directory + "/m-2e2e2f6661627269633a31.0";
    if (std::remove(blocked.c_str()) != 0 || mkdir(blocked.c_str(), 0700) != 0)
        return false;
    FILE *marker = std::fopen((blocked + "/marker").c_str(), "wb");
    if (marker == nullptr || std::fclose(marker) != 0)
        return false;
    return storage.SyncSetKeyValue(kKey, kBefore.data(), kBefore.size()) == CHIP_ERROR_PERSISTED_STORAGE_FAILED &&
        ReadValue(storage, kAfter);
}

bool CheckReadAndDelete(FileStorage &storage, const std::string &directory)
{
    if (!ReadValue(storage, kAfter) || !storage.SyncDoesKeyExist(kMaxKey))
        return false;
    unsigned char head[2]{};
    uint16_t size = sizeof(head);
    if (storage.SyncGetKeyValue(kKey, head, size) != CHIP_ERROR_BUFFER_TOO_SMALL ||
        size != sizeof(head) || std::memcmp(head, kAfter.data(), size) != 0)
        return false;
    size = 0;
    if (storage.SyncGetKeyValue(kMaxKey, nullptr, size) != CHIP_NO_ERROR)
        return false;

    const auto blocked = directory + "/m-2e2e2f6661627269633a31.0";
    return std::remove((blocked + "/marker").c_str()) == 0 &&
        std::remove(blocked.c_str()) == 0 &&
        storage.SyncDeleteKeyValue(kKey) == CHIP_NO_ERROR &&
        !storage.SyncDoesKeyExist(kKey);
}

} // namespace

int main(int argc, char **argv)
{
    if (argc != 3)
        return 20;
    FileStorage storage(argv[2]);
    bool passed = false;
    if (std::strcmp(argv[1], "write") == 0)
        passed = CheckWrite(storage, argv[2]);
    else if (std::strcmp(argv[1], "read") == 0)
        passed = CheckReadAndDelete(storage, argv[2]);
    else if (std::strcmp(argv[1], "deleted") == 0) {
        uint16_t size = 0;
        passed = storage.SyncGetKeyValue(kKey, nullptr, size) == CHIP_ERROR_PERSISTED_STORAGE_VALUE_NOT_FOUND &&
            storage.SyncGetKeyValue(kMaxKey, nullptr, size) == CHIP_NO_ERROR;
    }
    std::printf("%s Matter storage phase %s\n", passed ? "PASS" : "FAIL", argv[1]);
    return passed ? 0 : 20;
}
