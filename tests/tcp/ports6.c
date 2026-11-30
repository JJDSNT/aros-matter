/* ports6 FAMILY(4|6) N - B33: N connections one after the other to one port, each closed first by the client, so that
 * its end stays in TIME_WAIT with its ephemeral port; how many connect() refuse, and how many ports came twice. */
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/bsdsocket.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct Library *SocketBase;
static unsigned char seen[65536];
int main(int argc, char **argv)
{
    int f = atoi(argv[1]) == 6 ? AF_INET6 : AF_INET, n = atoi(argv[2]), i, bad = 0, twice = 0, l, c, s; socklen_t len; unsigned short port;
    union { struct sockaddr_in a; struct sockaddr_in6 b; } u, v; char ch;
    SocketBase = OpenLibrary("bsdsocket.library", 4);
    memset(&u, 0, sizeof u);
    if (f == AF_INET) { u.a.sin_len = sizeof u.a; u.a.sin_family = f; u.a.sin_addr.s_addr = htonl(0x7f000001); len = sizeof u.a; }
    else { u.b.sin6_len = sizeof u.b; u.b.sin6_family = f; u.b.sin6_addr.s6_addr[15] = 1; len = sizeof u.b; }
    l = socket(f, SOCK_STREAM, 0); if (bind(l, (void *)&u, len) || listen(l, 5)) { puts("bind"); return 10; }
    getsockname(l, (void *)&u, &len);
    for (i = 0; i < n; i++) {
        c = socket(f, SOCK_STREAM, 0);
        if (connect(c, (void *)&u, len)) { bad++; printf("connect %d: errno %d\n", i, (int)Errno()); CloseSocket(c); continue; }
        getsockname(c, (void *)&v, &len); port = ntohs(v.a.sin_port); if (seen[port]++) twice++;
        s = accept(l, NULL, NULL); CloseSocket(c); recv(s, &ch, 1, 0); CloseSocket(s);
    }
    printf("family %d: %d connections, %d refused, %d ports used twice\n", atoi(argv[1]), n, bad, twice);
    return 0;
}
