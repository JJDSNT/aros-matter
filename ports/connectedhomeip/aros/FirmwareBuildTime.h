#ifndef MATTER_AROS_FIRMWARE_BUILD_TIME_H
#define MATTER_AROS_FIRMWARE_BUILD_TIME_H

#include <lib/support/TimeUtils.h>
#include <system/SystemClock.h>

namespace matter::aros {

inline CHIP_ERROR FirmwareBuildTime(chip::System::Clock::Seconds32 &buildTime)
{
    uint32_t timestamp = 0;
    if (!chip::UnixEpochToChipEpochTime(MATTER_AROS_BUILD_UNIX_SECONDS, timestamp))
        return CHIP_ERROR_INVALID_ARGUMENT;
    buildTime = chip::System::Clock::Seconds32(timestamp);
    return CHIP_NO_ERROR;
}

} // namespace matter::aros

#endif
