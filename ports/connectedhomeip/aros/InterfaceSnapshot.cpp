#include "InterfaceSnapshot.h"

#include <cerrno>
#include <climits>
#include <cstring>
#include <netinet/in_var.h>
#include <new>
#include <sys/ioctl.h>

namespace matter::aros {
namespace {

bool ReadAddresses(SocketContext &sockets, int fd, std::vector<in6_ifreq> &records)
{
    for (std::size_t capacity = 16; capacity <= INT_MAX / sizeof(in6_ifreq); capacity *= 2) {
        records.resize(capacity);
        in6_ifconf request{};
        request.ifc6_req = records.data();
        request.ifc6_len = static_cast<int>(capacity * sizeof(in6_ifreq));
        if (sockets.Control(fd, SIOCGLIFADDR, &request) < 0)
            return false;
        if (request.ifc6_len < 0 || request.ifc6_len % sizeof(in6_ifreq) != 0 ||
            static_cast<std::size_t>(request.ifc6_len) > capacity * sizeof(in6_ifreq)) {
            errno = EIO;
            return false;
        }
        const std::size_t count = request.ifc6_len / sizeof(in6_ifreq);
        if (count < capacity) {
            records.resize(count);
            return true;
        }
    }
    errno = EOVERFLOW;
    return false;
}

bool ReadAddressDetails(SocketContext &sockets, int fd, const in6_ifreq &record, IPv6InterfaceAddress &address)
{
    ifreq request{};
    std::memcpy(request.ifr_name, record.ifr_name, sizeof(request.ifr_name));
    request.ifr_name[sizeof(request.ifr_name) - 1] = '\0';
    std::memcpy(address.name, request.ifr_name, sizeof(address.name));
    if (sockets.Control(fd, SIOCGIFFLAGS, &request) < 0)
        return false;
    address.interfaceFlags = request.ifr_flags;
    if (sockets.Control(fd, SIOCGIFINDEX, &request) < 0)
        return false;
    if (request.ifr_index <= 0) {
        errno = ENXIO;
        return false;
    }
    address.index = static_cast<unsigned int>(request.ifr_index);
    address.address = record.ifr_ifru.ifru_addr;
    in6_ifreq flags = record;
    if (sockets.Control(fd, SIOCGIFAFLAG_IN6, &flags) < 0)
        return false;
    address.addressFlags = flags.ifr_ifru.ifru_flags6;
    if (IN6_IS_ADDR_LINKLOCAL(&address.address.sin6_addr))
        address.address.sin6_scope_id = address.index;
    return true;
}

bool ReadSnapshot(SocketContext &sockets, int fd, std::vector<IPv6InterfaceAddress> &snapshot)
{
    std::vector<in6_ifreq> records;
    if (!ReadAddresses(sockets, fd, records))
        return false;
    snapshot.reserve(records.size());
    for (const auto &record : records) {
        IPv6InterfaceAddress address{};
        if (!ReadAddressDetails(sockets, fd, record, address))
            return false;
        snapshot.push_back(address);
    }
    return true;
}

} // namespace

bool ReadIPv6Interfaces(SocketContext &sockets, std::vector<IPv6InterfaceAddress> &addresses)
{
    const int fd = sockets.Create(AF_INET6, SOCK_DGRAM, 0);
    if (fd < 0)
        return false;

    std::vector<IPv6InterfaceAddress> snapshot;
    bool success = false;
    try {
        success = ReadSnapshot(sockets, fd, snapshot);
    } catch (const std::bad_alloc &) {
        errno = ENOMEM;
    }
    const int savedError = errno;
    const int closed = sockets.Close(fd);
    if (!success) {
        errno = savedError;
        return false;
    }
    if (closed < 0)
        return false;
    addresses.swap(snapshot);
    return true;
}

} // namespace matter::aros
