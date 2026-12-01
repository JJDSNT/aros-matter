#include "entropy_chacha.c"
#include "entropy_deliver.c"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <proto/dos.h>
#include <proto/exec.h>
static struct EntropyBase e; static struct SignalSemaphore s1, s2; static UBYTE pool[256]; static int left;
ULONG Entropy_GatherSoftware(struct EntropyBase *b, UBYTE *p, ULONG n){ memset(p, ++b->eb_Sequence, 56); return 56; }
static void res(UBYTE *p, ULONG n){ ObtainSemaphore(&s2); Entropy_Deliver(&e, p, n); ReleaseSemaphore(&s2); }
static void gen(UBYTE *p, ULONG n){ ObtainSemaphore(&s2); Entropy_CRNG_Generate(&e, p, n); ReleaseSemaphore(&s2); }
static void fall(UBYTE *p, ULONG n){ arc4random_buf(p, n); }
static void take(UBYTE *p, ULONG n, void (*fill)(UBYTE *, ULONG), struct SignalSemaphore *s){ ObtainSemaphore(s); if (left < (int)n) { if (fill) fill(pool, 256); else Entropy_Deliver(&e, pool, 256); left = 256; } memcpy(p, pool + 256 - left, n); memset(pool + 256 - left, 0, n); left -= n; ReleaseSemaphore(s); }
static long now(void){ struct DateStamp d; DateStamp(&d); return d.ds_Minute * 3000 + d.ds_Tick; }
#define B(w, N, x) do { long t = now(), i; left = 0; for (i = 0; i < N; i++) { x; } printf("%-58s %ld us\n", w, (now() - t) * 20000 / N); } while (0)
int main(void){ UBYTE b[32]; InitSemaphore(&s1); InitSemaphore(&s2);
 B("no pool: GetEntropy's work, 2 bytes", 1000, res(b, 2));
 B("no pool: the generator alone, 2 bytes", 3000, gen(b, 2));
 B("no pool: arc4random_buf's fallback, 2 bytes", 3000, fall(b, 2));
 B("pool in the stack (its lock), filled by the resource", 20000, take(b, 2, res, &s1));
 B("pool in the C runtime (a lock of its own), same", 20000, take(b, 2, res, &s1));
 B("pool in the resource (its own lock)", 20000, take(b, 2, 0, &s2));
 B("pool in the stack, filled by the fallback", 20000, take(b, 2, fall, &s1));
 B("stack's lock taken, then the pool in the resource", 20000, (ObtainSemaphore(&s1), take(b, 2, 0, &s2), ReleaseSemaphore(&s1)));
 return 0; }
