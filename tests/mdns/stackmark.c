/*
 * stackmark fill|read NAME - how deep a running task's stack has been used
 * (B79: mdnsd's on m68k).
 *
 * fill: while the task NAME waits (its last path part: "mdnsd" matches
 * "SYS:System/Network/Services/mdnsd"), its stack's free part - from
 * tc_SPLower to 256 bytes below the stack pointer it was stopped at - is set
 * to 0xE1 (the byte exec fills with for TF_STACKCHK), all with interrupts
 * off, so that nothing runs on it meanwhile.
 * read: the lowest byte that is no longer 0xE1 is the deepest the task has
 * gone since: prints "NAME: used N of M bytes (free K)".
 *
 * Interrupts run on the supervisor stack on m68k: only the task itself
 * touches its stack. Plain AmigaOS API; built by tests/mdns/build-tests.sh.
 */
#include <exec/types.h>
#include <exec/tasks.h>
#include <exec/execbase.h>
#include <proto/exec.h>
#include <proto/dos.h>

#include <stdio.h>
#include <string.h>

#define FILL    0xE1
#define MARGIN  256

static const char *
last_part(const char *name)
{
    const char *p = name, *q;

    for (q = name; *q; q++) {
        if (*q == ':' || *q == '/') {
            p = q + 1;
        }
    }
    return p;
}

/* with interrupts off: the task named so, in the wait or ready list */
static struct Task *
find(const char *want)
{
    struct List *lists[2];
    struct Node *n;
    int i;

    lists[0] = &SysBase->TaskWait;
    lists[1] = &SysBase->TaskReady;
    for (i = 0; i < 2; i++) {
        for (n = lists[i]->lh_Head; n->ln_Succ != NULL; n = n->ln_Succ) {
            if (n->ln_Name != NULL && strcmp(last_part(n->ln_Name), want) == 0) {
                return (struct Task *)n;
            }
        }
    }
    return NULL;
}

int
main(int argc, char **argv)
{
    struct Task *t;
    UBYTE *lower, *upper, *sp, *p;
    int tries;

    if (argc != 3 || (strcmp(argv[1], "fill") != 0 && strcmp(argv[1], "read") != 0)) {
        printf("usage: stackmark fill|read NAME\n");
        return 20;
    }
    for (tries = 0; tries < 50; tries++) {
        Disable();
        t = find(argv[2]);
        if (t == NULL) {
            Enable();
            printf("%s: no such task\n", argv[2]);
            return 20;
        }
        lower = (UBYTE *)t->tc_SPLower;
        upper = (UBYTE *)t->tc_SPUpper;
        sp = (UBYTE *)t->tc_SPReg;
        if (argv[1][0] == 'r') {
            for (p = lower; p < upper && *p == FILL; p++)
                ;
            Enable();
            printf("%s: used %ld of %ld bytes (free %ld)\n", argv[2],
                (long)(upper - p), (long)(upper - lower), (long)(p - lower));
            return 0;
        }
        if (t->tc_State == TS_WAIT && sp > lower + MARGIN && sp <= upper) {
            for (p = lower; p < sp - MARGIN; p++) {
                *p = FILL;
            }
            Enable();
            printf("%s: filled %ld of %ld bytes (in use %ld)\n", argv[2],
                (long)(sp - MARGIN - lower), (long)(upper - lower), (long)(upper - sp));
            return 0;
        }
        Enable();
        Delay(5);       /* not waiting now: again in a tenth of a second */
    }
    printf("%s: never seen waiting\n", argv[2]);
    return 10;
}
