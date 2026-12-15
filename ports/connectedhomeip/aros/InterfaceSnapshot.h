#ifndef MATTER_AROS_INTERFACE_SNAPSHOT_H
#define MATTER_AROS_INTERFACE_SNAPSHOT_H

#include "SocketContext.h"

#include <net/if.h>
#include <netinet/in.h>
#include <vector>

namespace matter::aros {

struct IPv6InterfaceAddress {
    char name[IFNAMSIZ];
    unsigned int index;
    short interfaceFlags;
    int addressFlags;
    sockaddr_in6 address;
};

// On success replaces addresses with the current IPv6 snapshot.
// On failure leaves addresses intact and reports the native error in errno.
bool ReadIPv6Interfaces(SocketContext &sockets, std::vector<IPv6InterfaceAddress> &addresses);

} // namespace matter::aros

#endif
