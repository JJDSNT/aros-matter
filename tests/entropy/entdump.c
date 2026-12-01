/* entdump FILE [KB] - raw bytes of entropy.resource's back-end (its private base: for
 * tests of one build only), never through the generator. Says the state and the credit. */
#include <exec/types.h>
#include "entropy_intern.h"
#include <proto/exec.h>
#include <proto/entropy.h>
#include <stdio.h>
#include <stdlib.h>
struct Library *EntropyBase;
int main(int argc, char **argv)
{
    struct EntropyBase *e = (struct EntropyBase *)(EntropyBase = OpenResource(ENTROPYNAME));
    ULONG want = (argc > 2 ? atoi(argv[2]) : 128) * 1024UL, got = 0, stall = 0, n;
    UBYTE b[64];
    FILE *f;

    if (e == NULL || argc < 2) { printf("no entropy.resource, or no file\n"); return 10; }
    printf("flags %lu seeded %d credit per byte %lu\n", (unsigned long)GetEntropyInfo(), e->eb_Seeded, (unsigned long)e->eb_HWBits);
    if (e->eb_HWGather == NULL) { printf("no back-end\n"); return 5; }
    if ((f = fopen(argv[1], "wb")) == NULL) return 10;
    while (got < want && stall < 100000) {
        ObtainSemaphore(&e->eb_Lock);
        n = e->eb_HWGather(e, b, sizeof(b));
        ReleaseSemaphore(&e->eb_Lock);
        if (n == 0) { stall++; continue; }
        fwrite(b, 1, n, f);
        got += n;
    }
    fclose(f);
    printf("collected %lu bytes, %lu empty answers\n", (unsigned long)got, (unsigned long)stall);
    return 0;
}
