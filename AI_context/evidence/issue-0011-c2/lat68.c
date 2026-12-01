#include "entropy_chacha.c"
#include "entropy_deliver.c"
#include <stdio.h>
#include <string.h>
#include <proto/dos.h>
static struct EntropyBase e; static ULONG g(struct EntropyBase *b, UBYTE *p, ULONG n){ memset(p, 7, n); return n; }
ULONG Entropy_GatherSoftware(struct EntropyBase *b, UBYTE *p, ULONG n){ memset(p, ++b->eb_Sequence, 56); return 56; }
static long now(void){ struct DateStamp d; DateStamp(&d); return d.ds_Minute * 3000 + d.ds_Tick; }
int main(void){ int i; long t; UBYTE b[32]; e.eb_HWGather = g; t = now(); for (i = 0; i < 100; i++) Entropy_SeedHardware(&e, 8); printf("8 gathers, no credit: %ld us\n", (now() - t) * 200); t = now(); for (i = 0; i < 3; i++) Entropy_SeedHardware(&e, 512); printf("512 gathers: %ld ms\n", (now() - t) * 20 / 3); e.eb_HWGather = NULL; t = now(); for (i = 0; i < 20000; i++) Entropy_DeliverSeeded(&e, b, 32); printf("no source: %ld ns\n", (now() - t) * 1000); e.eb_Seeded = 1; t = now(); for (i = 0; i < 500; i++) Entropy_DeliverSeeded(&e, b, 32); printf("seeded, 32 bytes: %ld us\n", (now() - t) * 40); t = now(); for (i = 0; i < 500; i++) Entropy_Deliver(&e, b, 2); printf("GetEntropy's work, 2 bytes: %ld us\n", (now() - t) * 40); t = now(); for (i = 0; i < 3000; i++) Entropy_CRNG_Generate(&e, b, 2); printf("the generator alone, 2 bytes: %ld us\n", (now() - t) * 20000 / 3000); return 0; }
