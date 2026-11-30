/*
 * twserve - a server that closes first: one connection after the other, it
 * reads a request up to the blank line, sends BYTES and closes. IPv4
 * on PORT, until the program is killed (timewait_probe.py, reconnect.c).
 *
 * Usage: twserve PORT BYTES
 */
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/bsdsocket.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct Library *SocketBase;

int main(int argc, char **argv)
{
    static char buf[16384];
    struct sockaddr_in a;
    long n, total, done;
    int l, c, on = 1;

    if (argc < 3 || !(SocketBase = OpenLibrary((STRPTR)"bsdsocket.library", 4)))
        return 20;
    total = atol(argv[2]);
    memset(buf, 'x', sizeof(buf));
    l = socket(AF_INET, SOCK_STREAM, 0);
    setsockopt(l, SOL_SOCKET, SO_REUSEADDR, &on, sizeof(on));
    memset(&a, 0, sizeof(a));
    a.sin_len = sizeof(a);
    a.sin_family = AF_INET;
    a.sin_port = htons(atoi(argv[1]));
    if (l < 0 || bind(l, (struct sockaddr *)&a, sizeof(a)) || listen(l, 8))
        return 10;
    while ((c = accept(l, NULL, NULL)) >= 0) {
        char last[4] = { 0, 0, 0, 0 };
        while (memcmp(last, "\r\n\r\n", 4) && recv(c, buf, 1, 0) == 1) {
            memmove(last, last + 1, 3);
            last[3] = buf[0];
        }
        for (done = 0; done < total; done += n)
            if ((n = send(c, buf + 1, total - done < 16000 ? total - done : 16000, 0)) <= 0)
                break;
        CloseSocket(c);
    }
    return 0;
}
