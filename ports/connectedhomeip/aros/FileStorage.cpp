#include "FileStorage.h"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <lib/core/CHIPEncoding.h>
#include <limits>
#include <memory>
#include <new>
#include <unistd.h>

namespace matter::aros {
namespace {

using namespace chip::Encoding::LittleEndian;

constexpr unsigned char kMagic[] = {'M', 'S', '0', '1'};
constexpr size_t kHeaderSize = 11; // magic, generation (LE32), size (LE16), flags
using File = std::unique_ptr<FILE, decltype(&std::fclose)>;

enum class SlotState { Missing, Invalid, Valid };

struct Slot {
    SlotState state = SlotState::Missing;
    uint32_t generation = 0;
    uint16_t size = 0;
    bool deleted = false;
};

std::string SlotPath(const std::string &path, int slot)
{
    return path + (slot == 0 ? ".0" : ".1");
}

CHIP_ERROR Inspect(const std::string &path, Slot &slot)
{
    File file(std::fopen(path.c_str(), "rb"), &std::fclose);
    if (!file)
        return errno == ENOENT ? CHIP_NO_ERROR : CHIP_ERROR_PERSISTED_STORAGE_FAILED;

    slot.state = SlotState::Invalid;
    unsigned char header[kHeaderSize];
    if (std::fread(header, 1, sizeof(header), file.get()) != sizeof(header))
        return std::ferror(file.get()) ? CHIP_ERROR_PERSISTED_STORAGE_FAILED : CHIP_NO_ERROR;
    if (std::memcmp(header, kMagic, sizeof(kMagic)) != 0 || header[10] > 1)
        return CHIP_NO_ERROR;
    slot.generation = Get32(header + 4);
    slot.size = Get16(header + 8);
    slot.deleted = header[10] != 0;
    if (slot.generation == 0 || (slot.deleted && slot.size != 0))
        return CHIP_NO_ERROR;
    if (std::fseek(file.get(), 0, SEEK_END) != 0)
        return CHIP_ERROR_PERSISTED_STORAGE_FAILED;
    const long length = std::ftell(file.get());
    if (length < 0)
        return CHIP_ERROR_PERSISTED_STORAGE_FAILED;
    if (length == static_cast<long>(kHeaderSize + slot.size))
        slot.state = SlotState::Valid;
    return CHIP_NO_ERROR;
}

CHIP_ERROR FindActive(const std::string &path, Slot &active, int &index)
{
    index = -1;
    bool invalid = false;
    for (int i = 0; i != 2; ++i) {
        Slot candidate;
        const CHIP_ERROR error = Inspect(SlotPath(path, i), candidate);
        if (error != CHIP_NO_ERROR)
            return error;
        invalid |= candidate.state == SlotState::Invalid;
        if (candidate.state == SlotState::Valid && (index < 0 || candidate.generation > active.generation)) {
            active = candidate;
            index = i;
        }
    }
    return index < 0 && invalid ? CHIP_ERROR_INTEGRITY_CHECK_FAILED : CHIP_NO_ERROR;
}

bool WritePending(const std::string &path, const Slot &slot, const void *value)
{
    const int fd = open(path.c_str(), O_CREAT | O_EXCL | O_WRONLY, 0600);
    if (fd < 0)
        return false;
    FILE *file = fdopen(fd, "wb");
    if (file == nullptr) {
        close(fd);
        unlink(path.c_str());
        return false;
    }

    unsigned char header[kHeaderSize]{};
    std::memcpy(header, kMagic, sizeof(kMagic));
    Put32(header + 4, slot.generation);
    Put16(header + 8, slot.size);
    header[10] = slot.deleted;
    const bool written = std::fwrite(header, 1, sizeof(header), file) == sizeof(header) &&
        (slot.size == 0 || std::fwrite(value, 1, slot.size, file) == slot.size) &&
        std::fflush(file) == 0 && fsync(fd) == 0;
    const bool closed = std::fclose(file) == 0;
    if (!written || !closed)
        unlink(path.c_str());
    return written && closed;
}

} // namespace

FileStorage::FileStorage(const char *directory) : mDirectory(directory == nullptr ? "" : directory)
{
    if (!mDirectory.empty() && mDirectory.back() != '/' && mDirectory.back() != ':')
        mDirectory += '/';
}

CHIP_ERROR FileStorage::KeyPath(const char *key, std::string &path) const
{
    if (key == nullptr || mDirectory.empty() || strnlen(key, kKeyLengthMax + 1) > kKeyLengthMax)
        return CHIP_ERROR_INVALID_ARGUMENT;

    // Hex keeps separators out of the name and preserves distinct keys on case-insensitive filesystems.
    constexpr char hex[] = "0123456789abcdef";
    path = mDirectory + "m-";
    for (const auto *byte = reinterpret_cast<const unsigned char *>(key); *byte != 0; ++byte) {
        path += hex[*byte >> 4];
        path += hex[*byte & 15];
    }
    return CHIP_NO_ERROR;
}

CHIP_ERROR FileStorage::SyncGetKeyValue(const char *key, void *buffer, uint16_t &size) try
{
    if (buffer == nullptr && size != 0)
        return CHIP_ERROR_INVALID_ARGUMENT;
    std::string path;
    CHIP_ERROR error = KeyPath(key, path);
    if (error != CHIP_NO_ERROR)
        return error;
    Slot active;
    int index;
    error = FindActive(path, active, index);
    if (error != CHIP_NO_ERROR)
        return error;
    if (index < 0 || active.deleted)
        return CHIP_ERROR_PERSISTED_STORAGE_VALUE_NOT_FOUND;

    const uint16_t toRead = size < active.size ? size : active.size;
    if (toRead != 0) {
        File file(std::fopen(SlotPath(path, index).c_str(), "rb"), &std::fclose);
        if (!file || std::fseek(file.get(), kHeaderSize, SEEK_SET) != 0 ||
            std::fread(buffer, 1, toRead, file.get()) != toRead)
            return CHIP_ERROR_PERSISTED_STORAGE_FAILED;
    }
    size = toRead;
    return toRead < active.size ? CHIP_ERROR_BUFFER_TOO_SMALL : CHIP_NO_ERROR;
}
catch (const std::bad_alloc &) {
    return CHIP_ERROR_NO_MEMORY;
}

CHIP_ERROR FileStorage::Publish(const std::string &path, const void *value, uint16_t size, bool deleted)
{
    Slot active;
    int index;
    const CHIP_ERROR error = FindActive(path, active, index);
    if (error != CHIP_NO_ERROR)
        return error;
    if (deleted && (index < 0 || active.deleted))
        return CHIP_ERROR_PERSISTED_STORAGE_VALUE_NOT_FOUND;
    if (active.generation == std::numeric_limits<uint32_t>::max())
        return CHIP_ERROR_PERSISTED_STORAGE_FAILED;

    const std::string pending = path + ".tmp";
    const std::string next = SlotPath(path, index == 0 ? 1 : 0);
    const std::string previous = deleted ? SlotPath(path, index) : std::string{};
    // A leftover pending file was never committed.
    if (unlink(pending.c_str()) != 0 && errno != ENOENT)
        return CHIP_ERROR_PERSISTED_STORAGE_FAILED;
    const Slot staged{SlotState::Valid, active.generation + 1, size, deleted};
    if (!WritePending(pending, staged, value))
        return CHIP_ERROR_PERSISTED_STORAGE_FAILED;

    // AROS rename can delete a destination before renaming. Only touch the
    // inactive slot and leave the current generation available throughout.
    const bool published = (unlink(next.c_str()) == 0 || errno == ENOENT) &&
        std::rename(pending.c_str(), next.c_str()) == 0;
    if (!published)
        unlink(pending.c_str());
    if (published && deleted)
        unlink(previous.c_str());
    return published ? CHIP_NO_ERROR : CHIP_ERROR_PERSISTED_STORAGE_FAILED;
}

CHIP_ERROR FileStorage::SyncSetKeyValue(const char *key, const void *value, uint16_t size) try
{
    if (value == nullptr && size != 0)
        return CHIP_ERROR_INVALID_ARGUMENT;
    std::string path;
    const CHIP_ERROR error = KeyPath(key, path);
    return error == CHIP_NO_ERROR ? Publish(path, value, size, false) : error;
}
catch (const std::bad_alloc &) {
    return CHIP_ERROR_NO_MEMORY;
}

CHIP_ERROR FileStorage::SyncDeleteKeyValue(const char *key) try
{
    std::string path;
    const CHIP_ERROR error = KeyPath(key, path);
    return error == CHIP_NO_ERROR ? Publish(path, nullptr, 0, true) : error;
}
catch (const std::bad_alloc &) {
    return CHIP_ERROR_NO_MEMORY;
}

} // namespace matter::aros
