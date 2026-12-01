/* evdump FILE COUNT - m68k-amiga: what a clock reads when a task wakes from Delay(1), which
 * is the least unpredictable event there is (its result is a floor and a check of the
 * method, not a seed). Per event: EClock (low 32 bits) and VPOSR/VHPOSR, big-endian. */
#include <exec/types.h>
#include <devices/timer.h>
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/timer.h>
#include <stdio.h>
#include <stdlib.h>
struct Device *TimerBase;
static struct timerequest tr;
int main(int argc, char **argv)
{
    struct EClockVal v;
    ULONG r[2];
    long i, n = argc > 2 ? atol(argv[2]) : 1000;
    FILE *f;

    if (argc < 2) return 10;
    if (OpenDevice("timer.device", UNIT_VBLANK, (struct IORequest *)&tr, 0)) { printf("no timer\n"); return 10; }
    TimerBase = tr.tr_node.io_Device;
    if ((f = fopen(argv[1], "wb")) != NULL) {
        for (i = 0; i < n; i++) {
            Delay(1);
            ReadEClock(&v);
            r[0] = v.ev_lo;
            r[1] = *(volatile ULONG *)0xdff004;
            fwrite(r, sizeof(r), 1, f);
        }
        fclose(f);
    }
    else printf("cannot write %s\n", argv[1]);
    CloseDevice((struct IORequest *)&tr);
    return 0;
}
