#include <proto/exec.h>
#include <proto/bsdsocket.h>
#include <proto/miami.h>
#include <bsdsocket/socketbasetags.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <net/if.h>
#include <arpa/inet.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

struct Library *SocketBase, *MiamiBase;

int main(int argc, char **argv)
{
    struct sockaddr_in6 peer = {0};
    unsigned char request[] = {128, 0, 0, 0, 0x50, 0x5d, 0, 1, 'M', 'E', '0'};
    unsigned char reply[256];
    int fd, index, attempt;
    if (argc != 3 || !(SocketBase = OpenLibrary((STRPTR)"bsdsocket.library", 4)) ||
        !(MiamiBase = OpenLibrary((STRPTR)"miami.library", 0)))
        return 20;
    SocketBaseTags(SBTM_SETVAL(SBTC_ERRNOPTR(sizeof(errno))), (IPTR)&errno, TAG_END);
    index = if_nametoindex(argv[1]);
    peer.sin6_len = sizeof peer;
    peer.sin6_family = AF_INET6;
    peer.sin6_scope_id = index;
    if (index == 0 || inet_pton(AF_INET6, argv[2], &peer.sin6_addr) != 1)
        return 20;
    fd = socket(AF_INET6, SOCK_RAW, IPPROTO_ICMPV6);
    if (fd < 0) { printf("socket errno=%d\n", errno); return 20; }
    if (sendto(fd, request, sizeof request, 0, (struct sockaddr *)&peer, sizeof peer) != sizeof request) {
        printf("send errno=%d\n", errno); return 20;
    }
    for (attempt = 0; attempt < 4; ++attempt) {
        struct timeval timeout;
        struct sockaddr_in6 from;
        socklen_t len = sizeof from;
        fd_set reads;
        timeout.tv_secs = 1;
        timeout.tv_micro = 0;
        FD_ZERO(&reads);
        FD_SET(fd, &reads);
        if (WaitSelect(fd + 1, &reads, NULL, NULL, &timeout, NULL) > 0) {
            int n = recvfrom(fd, reply, sizeof reply, 0, (struct sockaddr *)&from, &len);
            if (n == sizeof request && reply[0] == 129 &&
                memcmp(reply + 4, request + 4, sizeof request - 4) == 0 &&
                memcmp(&from.sin6_addr, &peer.sin6_addr, sizeof peer.sin6_addr) == 0) {
                printf("PASS scoped S505D IPv6 echo reply (interface %d)\n", index);
                CloseSocket(fd);
                CloseLibrary(MiamiBase);
                CloseLibrary(SocketBase);
                return 0;
            }
        }
    }
    printf("No matching IPv6 echo reply\n");
    return 10;
}
