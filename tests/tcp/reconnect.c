/* reconnect PORT - connects twice from the same local port, the first connection closed
 * in order by the server, with a growing gap; how long the second connect takes. */
#define __CONFIG_ROADSHOW__
#include <exec/types.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/socket.h>
#include <sys/socket.h>
#include <sys/ioctl.h>
#include <sys/time.h>
#include <netinet/in.h>
#include <devices/timer.h>
#include <proto/timer.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct Library *SocketBase;
struct Device *TimerBase;
static struct timerequest tr;
static long ms(void) { struct timeval t; GetUpTime(&t); return t.tv_secs * 1000 + t.tv_micro / 1000; }
static int err;
static int wait_fd(LONG s, int wr, long n)
{
    fd_set r, w;
    struct timeval tv;
    ULONG mask = 0;
    FD_ZERO(&r); FD_ZERO(&w);
    FD_SET(s, wr ? &w : &r);
    tv.tv_sec = n / 1000; tv.tv_usec = (n % 1000) * 1000;
    return WaitSelect(s + 1, &r, &w, NULL, &tv, &mask);
}
static long one(int dport, int lport, long limit)
{
    static const char req[] = "GET /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\n\r\n";
    struct sockaddr_in a;
    LONG s = socket(AF_INET, SOCK_STREAM, 0), on = 1;
    char b[256];
    long t = ms();
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
    memset(&a, 0, sizeof a);
    a.sin_len = sizeof a; a.sin_family = AF_INET; a.sin_port = htons(lport);
    if (bind(s, (struct sockaddr *)&a, sizeof a)) { CloseSocket(s); return -2; }
    IoctlSocket(s, FIONBIO, (char *)&on);
    a.sin_addr.s_addr = htonl(0x7F000001); a.sin_port = htons(dport);
    if (connect(s, (struct sockaddr *)&a, sizeof a) && Errno() != EINPROGRESS) { err = (int)Errno(); CloseSocket(s); return -3; }
    if (wait_fd(s, 1, limit) <= 0) { CloseSocket(s); return -1; }
    t = ms() - t;
    send(s, (APTR)req, sizeof req - 1, 0);
    while (wait_fd(s, 0, 3000) > 0 && recv(s, b, sizeof b, 0) > 0) ;
    CloseSocket(s);
    return t;
}
int main(int argc, char **argv)
{
    static const int gaps[] = { 0, 100, 200, 300, 400, 600, 800, 1000, 1200, 1500, 2000, 3000 };
    int i, k, port = 21000;
    setvbuf(stdout, NULL, _IONBF, 0);
    SocketBase = OpenLibrary("bsdsocket.library", 4);
    OpenDevice("timer.device", UNIT_MICROHZ, (struct IORequest *)&tr, 0);
    TimerBase = tr.tr_node.io_Device;
    for (i = 0; i < 12; i++) {
        printf("gap %4d ms:", gaps[i]);
        for (k = 0; k < 4; k++, port++) {
            long f = one(atoi(argv[1]), port, 4000), t;
            if (gaps[i]) Delay(gaps[i] / 20);
            t = one(atoi(argv[1]), port, 4000);
            if (t == -3 && err == EADDRINUSE) {         /* the old local end is still closing: how long? */
                long t0 = ms();
                int n = 0;
                while (t == -3 && err == EADDRINUSE && ms() - t0 < 4000) { Delay(1); n++; t = one(atoi(argv[1]), port, 4000); }
                printf(" [in use, %ld ms, %d tries]", ms() - t0 - (t > 0 ? t : 0), n);
            }
            if (f < 0) printf(" first %ld", f);
            else if (t == -1) printf("  STUCK");
            else if (t == -2) printf("  bind %d", (int)Errno());
            else if (t < 0) printf("  connect %d", err);
            else printf(" %5ld ms", t);
            Delay(7 + 3 * k);           /* another place in the 500 ms tick each time */
        }
        printf("\n");
    }
    return 0;
}
