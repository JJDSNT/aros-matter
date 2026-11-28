/*
 * uptime_marks HOST [SECS] - timer.device's GetUpTime() against a clock
 * outside AROS (B77): a UDP datagram to HOST port 9 at each whole second
 * of GetUpTime() from the first, SECS of them after it (default 60). The
 * host's capture (tcpdump) stamps them by its own clock: the intervals
 * and the whole span there, against 1 s and SECS s of the uptime, say how
 * AROS's time runs. Each datagram carries "mark K S.UUUUUU", the uptime
 * it was sent at; the program prints the same lines.
 *
 * Between marks it waits with timer.device (UNIT_MICROHZ, TR_ADDREQUEST)
 * to 20 ms before the second, then reads GetUpTime() until it is there.
 */
#include <exec/types.h>
#include <devices/timer.h>
#include <proto/exec.h>
#include <proto/timer.h>
#include <proto/bsdsocket.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct Device *TimerBase;
struct Library *SocketBase;

static LONG
us_between(const struct timeval *a, const struct timeval *b)
{
    return (LONG)(b->tv_secs - a->tv_secs) * 1000000 +
        (LONG)b->tv_micro - (LONG)a->tv_micro;
}

int
main(int argc, char **argv)
{
    struct MsgPort *mp;
    struct timerequest *tr;
    struct sockaddr_in to;
    struct timeval start, now;
    char buf[64];
    int secs = argc > 2 ? atoi(argv[2]) : 60, k, s;

    if (argc < 2) {
        printf("uptime_marks HOST [SECS]\n");
        return 5;
    }
    mp = CreateMsgPort();
    tr = (struct timerequest *)CreateIORequest(mp, sizeof(*tr));
    if (tr == NULL || OpenDevice("timer.device", UNIT_MICROHZ,
            (struct IORequest *)tr, 0) != 0) {
        printf("no timer.device\n");
        return 20;
    }
    TimerBase = tr->tr_node.io_Device;
    if ((SocketBase = OpenLibrary("bsdsocket.library", 4)) == NULL ||
        (s = socket(AF_INET, SOCK_DGRAM, 0)) < 0) {
        printf("no socket\n");
        return 20;
    }
    memset(&to, 0, sizeof(to));
    to.sin_len = sizeof(to);
    to.sin_family = AF_INET;
    to.sin_port = htons(9);
    to.sin_addr.s_addr = inet_addr((STRPTR)argv[1]);
    GetUpTime(&start);
    for (k = 0; k <= secs; k++) {
        LONG left;

        /* the k-th second after start, by GetUpTime() */
        GetUpTime(&now);
        left = (LONG)k * 1000000 - us_between(&start, &now);
        if (left > 20000) {
            tr->tr_node.io_Command = TR_ADDREQUEST;
            tr->tr_time.tv_secs = (left - 20000) / 1000000;
            tr->tr_time.tv_micro = (left - 20000) % 1000000;
            DoIO((struct IORequest *)tr);
        }
        do {
            GetUpTime(&now);
        } while (us_between(&start, &now) < (LONG)k * 1000000);
        snprintf(buf, sizeof(buf), "mark %d %lu.%06lu", k,
            (unsigned long)now.tv_secs, (unsigned long)now.tv_micro);
        sendto(s, (APTR)buf, strlen(buf), 0, (struct sockaddr *)&to,
            sizeof(to));
        printf("%s\n", buf);
    }
    CloseSocket(s);
    CloseLibrary(SocketBase);
    CloseDevice((struct IORequest *)tr);
    DeleteIORequest((struct IORequest *)tr);
    DeleteMsgPort(mp);
    return 0;
}
