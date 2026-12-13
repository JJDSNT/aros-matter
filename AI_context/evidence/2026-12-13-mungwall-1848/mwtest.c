/* mwtest - exec frees under mungwall: AllocMem, AllocVec, pools, AllocAbs
 * freed from the requested address. */
#include <exec/memory.h>
#include <proto/exec.h>
#include <stdio.h>

int main(void)
{
    ULONG before = AvailMem(MEMF_ANY), after;
    APTR p, pool, big;
    int i, n = 0;

    for (i = 1; i <= 200; i++) {
        if ((p = AllocMem(i * 3, MEMF_ANY))) { FreeMem(p, i * 3); n++; }
        if ((p = AllocVec(i * 4 + 68, MEMF_CLEAR))) { FreeVec(p); n++; }
    }
    printf("mwtest: %d AllocMem/AllocVec pairs freed\n", n);
    if ((pool = CreatePool(MEMF_ANY, 4096, 1024))) {
        APTR q[50];
        for (i = 0; i < 50; i++) q[i] = AllocPooled(pool, 20 + i * 7);
        for (i = 0; i < 50; i++) if (q[i]) FreePooled(pool, q[i], 20 + i * 7);
        DeletePool(pool);
        printf("mwtest: pool of 50 freed\n");
    }
    /* AllocAbs: a block from the free list, given back, taken again at an
       address 4 bytes into it and freed from there */
    if ((big = AllocMem(8192, MEMF_ANY))) {
        UBYTE *at = (UBYTE *)big + 1024 + 4;
        FreeMem(big, 8192);
        Forbid();
        if ((p = AllocAbs(256, at))) {
            printf("mwtest: big %p at %p AllocAbs gave %p\n", big, at, p);
            fflush(stdout);
            FreeMem(at, 256);
            printf("mwtest: AllocAbs at +4 freed from the requested address\n");
        } else
            printf("mwtest: AllocAbs refused (address taken meanwhile)\n");
        Permit();
    }
    after = AvailMem(MEMF_ANY);
    printf("mwtest: AvailMem %lu -> %lu\nmwtest: done\n", (unsigned long)before, (unsigned long)after);
    return 0;
}
