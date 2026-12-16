#include "MatterDiscovery.h"
#include "SocketContext.h"

#include <cstdio>
#include <cstring>

namespace {

using namespace matter::aros;
using namespace std::chrono_literals;
using chip::Dnssd::CommissionNodeData;

bool Check(CHIP_ERROR error, const char *stage)
{
    if (error == CHIP_NO_ERROR)
        return true;
    std::printf("FAIL %s (0x%lx)\n", stage, static_cast<unsigned long>(error.AsInteger()));
    return false;
}

bool Discover(MatterService service, const char *name, uint16_t port, CommissionNodeData &node)
{
    std::vector<MatterServiceInstance> instances;
    if (!Check(BrowseMatterServices(service, 2500ms, instances), "browse"))
        return false;
    for (const auto &instance : instances) {
        if (instance.name != name)
            continue;
        if (!Check(ResolveMatterService(service, instance, node), "resolve"))
            return false;
        return node.port == port && node.interfaceId == instance.interface &&
            node.numIPs == 1 && node.ipAddress[0].IsIPv6LinkLocal();
    }
    std::printf("FAIL browse did not report %s\n", name);
    return false;
}

bool Echo(const CommissionNodeData &node)
{
    SocketContext sockets;
    if (!sockets.Open())
        return false;
    const int fd = sockets.Create(AF_INET6, SOCK_DGRAM, 0);
    if (fd < 0)
        return false;
    sockaddr_in6 address{};
    address.sin6_family = AF_INET6;
    address.sin6_port = htons(node.port);
    address.sin6_scope_id = node.interfaceId.GetPlatformInterface();
    address.sin6_addr = node.ipAddress[0].ToIPv6();
    char payload[] = "Matter DNS-SD";
    iovec outgoing{payload, sizeof(payload)};
    msghdr send{};
    send.msg_name = &address;
    send.msg_namelen = sizeof(address);
    send.msg_iov = &outgoing;
    send.msg_iovlen = 1;

    fd_set readable;
    FD_ZERO(&readable);
    FD_SET(fd, &readable);
    timeval timeout{3, 0};
    char buffer[sizeof(payload)]{};
    iovec incoming{buffer, sizeof(buffer)};
    sockaddr_in6 source{};
    msghdr reply{};
    reply.msg_name = &source;
    reply.msg_namelen = sizeof(source);
    reply.msg_iov = &incoming;
    reply.msg_iovlen = 1;
    const bool passed = sockets.Send(fd, send, 0) == sizeof(payload) &&
        sockets.WaitForSockets(fd + 1, &readable, nullptr, nullptr, &timeout) == 1 &&
        sockets.Receive(fd, reply, 0) == sizeof(buffer) && std::memcmp(buffer, payload, sizeof(buffer)) == 0 &&
        source.sin6_port == address.sin6_port && source.sin6_scope_id == address.sin6_scope_id &&
        std::memcmp(&source.sin6_addr, &address.sin6_addr, sizeof(source.sin6_addr)) == 0;
    sockets.Close(fd);
    return passed;
}

} // namespace

int main()
{
    CommissionNodeData commissionable, operational;
    if (!Discover(MatterService::Commissionable, "0123456789ABCDEF", 5540, commissionable) ||
        commissionable.longDiscriminator != 384 || commissionable.vendorId != 4488 ||
        commissionable.productId != 514 || commissionable.commissioningMode != 1 ||
        std::strcmp(commissionable.deviceName, "Bench Dimmer") != 0) {
        std::puts("FAIL Matter commissioning discovery");
        return 20;
    }
    std::puts("PASS Matter commissioning discovery decoded TXT and scoped IPv6");
    if (!Discover(MatterService::Operational, "1122334455667788-0000000000000102", 5541, operational) ||
        !operational.mrpRetryIntervalIdle || operational.mrpRetryIntervalIdle->count() != 500 ||
        !Echo(operational)) {
        std::puts("FAIL Matter operational discovery");
        return 20;
    }
    std::puts("PASS Matter operational discovery supplied the scoped UDP destination");
    return 0;
}
