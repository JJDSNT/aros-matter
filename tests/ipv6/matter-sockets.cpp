#include "SocketContext.h"
#include "InterfaceSnapshot.h"
#include "TaskWakeup.h"

#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <netinet/in.h>
#include <thread>

using matter::aros::SocketContext;

static bool WaitForRead(SocketContext &sockets, int fd)
{
    fd_set reads;
    FD_ZERO(&reads);
    FD_SET(fd, &reads);
    timeval timeout{};
    timeout.tv_secs = 2;
    return sockets.WaitForSockets(fd + 1, &reads, nullptr, nullptr, &timeout) == 1 && FD_ISSET(fd, &reads);
}

static bool Check(SocketContext &sockets, int fd)
{
    const int on = 1;
    if (sockets.SetOption(fd, IPPROTO_IPV6, IPV6_RECVPKTINFO, &on, sizeof(on)) < 0)
        return false;

    sockaddr_in6 address{};
    address.sin6_family = AF_INET6;
    address.sin6_addr.s6_addr[15] = 1;
    socklen_t size = sizeof(address);
    if (sockets.Bind(fd, reinterpret_cast<sockaddr *>(&address), size) < 0 ||
        sockets.LocalAddress(fd, reinterpret_cast<sockaddr *>(&address), &size) < 0 ||
        address.sin6_port == 0)
        return false;

    char first[] = "Mat";
    char second[] = "ter";
    iovec outgoing[] = {{first, sizeof(first) - 1}, {second, sizeof(second) - 1}};
    msghdr message{};
    address.sin6_len = 0; // The SDK leaves the BSD address length field unset.
    message.msg_name = &address;
    message.msg_namelen = sizeof(address);
    message.msg_iov = outgoing;
    message.msg_iovlen = 2;
    if (sockets.Send(fd, message, 0) != 6 || !WaitForRead(sockets, fd))
        return false;

    char payload[16]{};
    alignas(cmsghdr) unsigned char control[CMSG_SPACE(sizeof(in6_pktinfo))]{};
    sockaddr_in6 sender{};
    iovec incoming{payload, sizeof(payload)};
    msghdr reply{};
    reply.msg_name = &sender;
    reply.msg_namelen = sizeof(sender);
    reply.msg_iov = &incoming;
    reply.msg_iovlen = 1;
    reply.msg_control = control;
    reply.msg_controllen = sizeof(control);
    if (sockets.Receive(fd, reply, MSG_DONTWAIT) != 6 ||
        std::memcmp(payload, "Matter", 6) != 0 || sender.sin6_port != address.sin6_port)
        return false;

    const cmsghdr *packetInfo = CMSG_FIRSTHDR(&reply);
    if (packetInfo == nullptr || packetInfo->cmsg_level != IPPROTO_IPV6 ||
        packetInfo->cmsg_type != IPV6_PKTINFO || packetInfo->cmsg_len < CMSG_LEN(sizeof(in6_pktinfo)))
        return false;
    in6_pktinfo info{};
    std::memcpy(&info, CMSG_DATA(packetInfo), sizeof(info));
    if (info.ipi6_ifindex == 0 || std::memcmp(&info.ipi6_addr, &address.sin6_addr, sizeof(info.ipi6_addr)) != 0)
        return false;

    if (sockets.Receive(fd, reply, MSG_DONTWAIT) != -1 || errno != EWOULDBLOCK)
        return false;

    // The SDK specifies the outgoing IPv6 interface with an ancillary record.
    alignas(cmsghdr) unsigned char sendControl[CMSG_SPACE(sizeof(info))]{};
    message.msg_control = sendControl;
    message.msg_controllen = sizeof(sendControl);
    cmsghdr *outInfo = CMSG_FIRSTHDR(&message);
    outInfo->cmsg_level = IPPROTO_IPV6;
    outInfo->cmsg_type = IPV6_PKTINFO;
    outInfo->cmsg_len = CMSG_LEN(sizeof(info));
    std::memcpy(CMSG_DATA(outInfo), &info, sizeof(info));
    reply.msg_namelen = sizeof(sender);
    reply.msg_controllen = sizeof(control);
    const int sent = sockets.Send(fd, message, 0);
    if (sent != 6) {
        std::printf("FAIL send with packet info (sent=%d, errno=%d)\n", sent, errno);
        return false;
    }
    if (!WaitForRead(sockets, fd)) {
        std::puts("FAIL no readable datagram after send with packet info");
        return false;
    }
    return sockets.Receive(fd, reply, MSG_DONTWAIT) == 6;
}

static bool CheckWakeup(SocketContext &sockets)
{
    using namespace std::chrono;
    matter::aros::TaskWakeup wakeup;
    if (!wakeup.Open())
        return false;
    const ULONG signal = wakeup.Mask();
    ULONG signalMask = signal;
    timeval timeout{};
    timeout.tv_secs = 2;
    bool notified = false;
    std::thread worker([&] {
        std::this_thread::sleep_for(milliseconds(40));
        notified = wakeup.Notify();
    });
    const int ready = sockets.WaitForSockets(0, nullptr, nullptr, nullptr, &timeout, &signalMask);
    worker.join();
    if (!notified || ready != 0 || signalMask != signal || wakeup.Mask() != signal) {
        std::printf("FAIL cross-task Exec wakeup (ready=%d, signal=%lx, expected=%lx)\n", ready,
                    static_cast<unsigned long>(signalMask), static_cast<unsigned long>(signal));
        return false;
    }

    timeout = {};
    timeout.tv_micro = 80000;
    signalMask = signal;
    const auto start = steady_clock::now();
    const int timerReady = sockets.WaitForSockets(0, nullptr, nullptr, nullptr, &timeout, &signalMask);
    const auto elapsed = duration_cast<milliseconds>(steady_clock::now() - start);
    wakeup.Close();
    if (timerReady != 0 || signalMask != 0 || elapsed < milliseconds(70) || wakeup.Notify()) {
        std::printf("FAIL WaitSelect deadline (%ld ms)\n", static_cast<long>(elapsed.count()));
        return false;
    }
    std::printf("PASS cross-task Exec wakeup and WaitSelect deadline (%ld ms)\n",
                static_cast<long>(elapsed.count()));
    return true;
}

static bool CheckInterfaces(SocketContext &sockets, const char *tapName)
{
    std::vector<matter::aros::IPv6InterfaceAddress> addresses;
    if (!matter::aros::ReadIPv6Interfaces(sockets, addresses))
        return false;
    bool loopback = false;
    bool scoped = false;
    unsigned int aliases = 0;
    for (const auto &entry : addresses) {
        const in6_addr &address = entry.address.sin6_addr;
        if ((entry.interfaceFlags & (IFF_UP | IFF_LOOPBACK)) == (IFF_UP | IFF_LOOPBACK) &&
            entry.index != 0 && IN6_IS_ADDR_LOOPBACK(&address))
            loopback = true;
        if (tapName == nullptr || std::strcmp(entry.name, tapName) != 0)
            continue;
        if (IN6_IS_ADDR_LINKLOCAL(&address) && entry.index != 0 &&
            entry.address.sin6_scope_id == entry.index && (entry.interfaceFlags & IFF_MULTICAST) != 0)
            scoped = true;
        if (address.s6_addr[0] == 0x20 && address.s6_addr[1] == 0x01 &&
            address.s6_addr[2] == 0x0d && address.s6_addr[3] == 0xb8)
            ++aliases;
    }
    if (!loopback || (tapName != nullptr && (!scoped || aliases != 18))) {
        std::printf("FAIL IPv6 interfaces (loopback=%d, scoped=%d, aliases=%u)\n",
                    loopback, scoped, aliases);
        return false;
    }
    std::printf("PASS IPv6 interface snapshot (%zu addresses, %u TAP aliases)\n", addresses.size(), aliases);
    return true;
}

int main(int argc, char **argv)
{
    SocketContext sockets;
    if (!sockets.Open()) {
        std::puts("FAIL opening bsdsocket.library");
        return 20;
    }
    int fd = sockets.Create(AF_INET6, SOCK_DGRAM, 0);
    bool passed = fd >= 0 && Check(sockets, fd) && CheckWakeup(sockets);
    if (fd >= 0)
        passed = sockets.Close(fd) == 0 && passed;
    if (!passed) {
        std::printf("FAIL IPv6 UDP socket adapter (errno=%d)\n", errno);
        return 20;
    }
    std::puts("PASS IPv6 UDP sendmsg, WaitSelect, recvmsg, packet info, errno and Exec wakeup");
    return CheckInterfaces(sockets, argc == 2 ? argv[1] : nullptr) ? 0 : 20;
}
