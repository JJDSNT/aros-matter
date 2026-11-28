/*
 * scopereg - a service registered on one interface alone (DNSSD_Interface),
 * for a conflict that comes by another link (#2307 review, point 2).
 *
 *   scopereg IF SECONDS [HOST IPV4]
 *
 * Registers "Scoped" of _scoped._tcp, port 7000, on interface IF alone
 * (its index, "if IF N", printed first);
 * with HOST and IPV4, for another host of that name and address (a proxy
 * registration). For SECONDS it prints every event of the registration,
 * with the second it came at:
 *   registered <instance> <second>
 *   end <result> <second>
 * and "done" at the end. A rename shows as a second "registered" line with
 * another instance; a registration ended by a conflict as "end -13".
 */
#include <exec/types.h>
#include <dos/dos.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/dnssd.h>
#include <proto/bsdsocket.h>
#include <proto/miami.h>
#include <sys/socket.h>
#include <net/if.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct Library *DNSSDBase, *SocketBase, *MiamiBase;

static int
parse4(const char *s, UBYTE *b)
{
    unsigned int a[4];

    if (sscanf(s, "%u.%u.%u.%u", &a[0], &a[1], &a[2], &a[3]) != 4) {
        return 0;
    }
    b[0] = (UBYTE)a[0]; b[1] = (UBYTE)a[1];
    b[2] = (UBYTE)a[2]; b[3] = (UBYTE)a[3];
    return 1;
}

int
main(int argc, char **argv)
{
    static union {
        struct DNSSDEvent e;
        UBYTE b[2048];
    } buf;
    struct DNSSDAddress addr;
    DNSSDSessionRef s;
    DNSSDOperationRef op;
    struct MsgPort *mp;
    ULONG ifindex, seconds, ticks = 0;
    LONG rc;

    if (argc != 3 && argc != 5) {
        printf("scopereg IF SECONDS [HOST IPV4]\n");
        return 5;
    }
    if ((SocketBase = OpenLibrary("bsdsocket.library", 4)) == NULL) {
        printf("no bsdsocket.library\n");
        return 20;
    }
    if ((MiamiBase = OpenLibrary("miami.library", 0)) == NULL) {
        printf("no miami.library\n");
        return 20;
    }
    ifindex = if_nametoindex((STRPTR)argv[1]);
    CloseLibrary(MiamiBase);
    CloseLibrary(SocketBase);
    printf("if %s %lu\n", argv[1], (unsigned long)ifindex);
    if (ifindex == 0) {
        return 20;
    }
    seconds = (ULONG)atol(argv[2]);
    memset(&addr, 0, sizeof(addr));
    if (argc == 5) {
        addr.da_Family = DNSSD_FAMILY_IPV4;
        addr.da_Length = 4;
        if (!parse4(argv[4], addr.da_Bytes)) {
            printf("bad address %s\n", argv[4]);
            return 5;
        }
    }
    DNSSDBase = OpenLibrary("dnssd.library", 0);
    mp = CreateMsgPort();
    if (DNSSDBase == NULL || mp == NULL ||
        DNSSD_OpenSessionA(&s, mp, NULL) != DNSSD_OK) {
        printf("no dnssd.library\n");
        return 20;
    }
    if (argc == 5) {
        rc = DNSSD_Register(s, "Scoped", "_scoped._tcp", 7000, &op,
            DNSSD_Interface, ifindex, DNSSD_Host, (IPTR)argv[3],
            DNSSD_HostAddress, (IPTR)&addr, TAG_DONE);
    } else {
        rc = DNSSD_Register(s, "Scoped", "_scoped._tcp", 7000, &op,
            DNSSD_Interface, ifindex, TAG_DONE);
    }
    if (rc != DNSSD_OK) {
        printf("register: %ld\n", (long)rc);
        return 20;
    }
    fflush(stdout);
    while (ticks < seconds * 50) {
        for (;;) {
            ULONG size = sizeof(buf);
            const struct DNSSDRef *in = &buf.e.de_Instance;

            if (DNSSD_ReadEvent(s, &buf.e, &size) != DNSSD_OK) {
                break;
            }
            if (buf.e.de_Kind == DNSSD_EVENT_REGISTERED) {
                printf("registered %.*s %lu\n", (int)in->dr_Size,
                    (const char *)buf.b + in->dr_Offset,
                    (unsigned long)(ticks / 50));
            } else if (buf.e.de_Kind == DNSSD_EVENT_END) {
                printf("end %ld %lu\n", (long)buf.e.de_Result,
                    (unsigned long)(ticks / 50));
            }
            fflush(stdout);
        }
        Delay(10);
        ticks += 10;
    }
    printf("done\n");
    DNSSD_Cancel(op);
    DNSSD_CloseSession(s);
    DeleteMsgPort(mp);
    CloseLibrary(DNSSDBase);
    return 0;
}
