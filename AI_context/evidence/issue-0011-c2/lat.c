/* lat SECONDS: GetSeededEntropy(32), its time; alone, and with another task that calls GetEntropy(16) all the while: that one's */
#include <proto/exec.h>
#include <proto/dos.h>
#include <proto/timer.h>
#include <proto/entropy.h>
#include <resources/entropy.h>
#include <devices/timer.h>
#include <dos/dostags.h>
#include <stdio.h>
#include <stdlib.h>
struct Library *EntropyBase; struct Device *TimerBase; static struct timerequest tr; static ULONG f;
static volatile int stop, done; static double omax, osum; static long on; static struct Task *parent;
static double us(struct EClockVal *a, struct EClockVal *b){ return (double)(((unsigned long long)b->ev_hi << 32 | b->ev_lo) - ((unsigned long long)a->ev_hi << 32 | a->ev_lo)) * 1e6 / f; }
static void other(void){ UBYTE b[16]; struct EClockVal x, y; while (!stop) { ReadEClock(&x); GetEntropy(b, 16); ReadEClock(&y); { double u = us(&x, &y); osum += u; on++; if (u > omax) omax = u; } } Forbid(); done = 1; Signal(parent, SIGBREAKF_CTRL_F); }
static void run(const char *w, int n){ UBYTE b[32]; struct EClockVal x, y; double s = 0, m = 0; int i; LONG r = 0; for (i = 0; i < n; i++) { ReadEClock(&x); r = GetSeededEntropy(b, 32); ReadEClock(&y); { double u = us(&x, &y); s += u; if (u > m) m = u; } } printf("%s: answer %d, mean %.1f us, max %.1f us (%d calls)\n", w, (int)r, s / n, m, n); }
int main(int c, char **v){ int n = c > 1 ? atoi(v[1]) : 2000; struct EClockVal x; EntropyBase = OpenResource(ENTROPYNAME); OpenDevice("timer.device", UNIT_MICROHZ, (void *)&tr, 0); TimerBase = tr.tr_node.io_Device; f = ReadEClock(&x); parent = FindTask(NULL);
 run("GetSeededEntropy alone", n); CreateNewProcTags(NP_Entry, (IPTR)other, NP_StackSize, 65536, TAG_DONE); Delay(10); on = 0; osum = omax = 0; Delay(50); printf("GetEntropy of the other task alone: mean %.1f us, max %.1f us\n", osum / on, omax); on = 0; osum = omax = 0; run("GetSeededEntropy, both", n); printf("GetEntropy of the other task, both: mean %.1f us, max %.1f us (%ld)\n", osum / on, omax, on); stop = 1; while (!done) Wait(SIGBREAKF_CTRL_F); return 0; }
