#ifndef MATTER_AROS_FILE_STORAGE_H
#define MATTER_AROS_FILE_STORAGE_H

#include <lib/core/CHIPPersistentStorageDelegate.h>
#include <string>

namespace matter::aros {

// The controller task owns the delegate and has exclusive use of the
// existing private storage directory for the lifetime of the delegate.
class FileStorage final : public chip::PersistentStorageDelegate
{
public:
    explicit FileStorage(const char *directory);
    CHIP_ERROR SyncGetKeyValue(const char *key, void *buffer, uint16_t &size) override;
    CHIP_ERROR SyncSetKeyValue(const char *key, const void *value, uint16_t size) override;
    CHIP_ERROR SyncDeleteKeyValue(const char *key) override;

private:
    CHIP_ERROR KeyPath(const char *key, std::string &path) const;
    CHIP_ERROR Publish(const std::string &path, const void *value, uint16_t size, bool deleted);
    std::string mDirectory;
};

} // namespace matter::aros

#endif
