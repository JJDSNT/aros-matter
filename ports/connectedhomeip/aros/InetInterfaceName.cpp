#include "InterfaceSnapshot.h"

#include <inet/InetError.h>
#include <inet/InetInterface.h>

#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <cstring>
#include <sys/ioctl.h>

namespace chip::Inet {

CHIP_ERROR InterfaceId::GetInterfaceName(char *name, size_t size) const
{
    char nativeName[IFNAMSIZ]{};
    if (IsPresent()) {
        matter::aros::SocketContext sockets;
        if (!sockets.Open())
            return CHIP_ERROR_POSIX(ENETDOWN);
        std::vector<matter::aros::IPv6InterfaceAddress> addresses;
        if (!matter::aros::ReadIPv6Interfaces(sockets, addresses))
            return CHIP_ERROR_POSIX(errno);
        const auto match = std::find_if(addresses.begin(), addresses.end(), [this](const auto &entry) {
            return entry.index == mPlatformInterface;
        });
        if (match == addresses.end())
            return INET_ERROR_UNKNOWN_INTERFACE;
        std::memcpy(nativeName, match->name, sizeof(nativeName));
    }
    const size_t bytes = std::strlen(nativeName) + 1;
    if (bytes > size)
        return CHIP_ERROR_BUFFER_TOO_SMALL;
    std::memcpy(name, nativeName, bytes);
    return CHIP_NO_ERROR;
}

CHIP_ERROR InterfaceId::InterfaceNameToId(const char *name, InterfaceId &id)
{
    char *end;
    const unsigned long index = std::strtoul(name, &end, 10);
    if (*end == '\0') {
        if (index == 0 || index >= UINT8_MAX)
            return INET_ERROR_UNKNOWN_INTERFACE;
        id = InterfaceId(static_cast<PlatformType>(index));
        return CHIP_NO_ERROR;
    }

    ifreq request{};
    const size_t bytes = std::strlen(name) + 1;
    if (bytes > sizeof(request.ifr_name))
        return INET_ERROR_UNKNOWN_INTERFACE;
    std::memcpy(request.ifr_name, name, bytes);
    matter::aros::SocketContext sockets;
    if (!sockets.Open())
        return CHIP_ERROR_POSIX(ENETDOWN);
    const int fd = sockets.Create(AF_INET6, SOCK_DGRAM, 0);
    if (fd < 0)
        return CHIP_ERROR_POSIX(errno);
    const int result = sockets.Control(fd, SIOCGIFINDEX, &request);
    const int lookupError = errno;
    sockets.Close(fd);
    if (result < 0)
        return lookupError == ENXIO ? INET_ERROR_UNKNOWN_INTERFACE : CHIP_ERROR_POSIX(lookupError);
    id = InterfaceId(static_cast<PlatformType>(request.ifr_index));
    return CHIP_NO_ERROR;
}

} // namespace chip::Inet
