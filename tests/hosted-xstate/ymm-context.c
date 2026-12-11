#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <cpuid.h>
#ifdef __AROS__
#include <proto/dos.h>
#include <proto/exec.h>
#else
#include <pthread.h>
#endif
static volatile unsigned start, ready, stop;
static const uint64_t own[4] = {1, 2, 3, 4};
static const uint64_t peer[4] = {11, 12, 13, 14};
static uint64_t observed[4];

static void compete(void)
{
    __asm__ volatile("0: cmpl $0, (%3)\n\t"
                     "je 0b\n\t"
                     "vmovdqu (%1), %%ymm15\n\t"
                     "movl $1, (%0)\n\t"
                     "1: cmpl $0, (%2)\n\t"
                     "je 1b\n\t"
                     "vzeroupper"
                     :: "r"(&ready), "r"(peer), "r"(&stop), "r"(&start) : "ymm15", "cc", "memory");
}
#ifdef __AROS__
static LONG worker(void) { compete(); return 0; }
#else
static void *worker(void *unused) { (void)unused; compete(); return NULL; }
#endif

int main(void)
{
    unsigned a, b, c, d, lo, hi;
    __cpuid(1, a, b, c, d);
    if ((c & 0x18000000u) != 0x18000000u)
        return 2;
    __asm__ volatile("xgetbv" : "=a"(lo), "=d"(hi) : "c"(0));
    if ((lo & 6) != 6) return 2;
    printf("cpuid1_ecx=%08x xcr0=%08x:%08x\n", c, hi, lo);
#ifdef __AROS__
    Forbid();
    struct Process *p = CreateNewProcTags(NP_Entry, (IPTR)worker,
        NP_NotifyOnDeath, (IPTR)TRUE, NP_Priority, (IPTR)FindTask(NULL)->tc_Node.ln_Pri,
        NP_CloseInput, (IPTR)FALSE, NP_CloseOutput, (IPTR)FALSE, TAG_DONE);
    if (!p) { Permit(); return 3; }
    ULONG id = GetETaskID(&p->pr_Task);
    Permit();
#else
    pthread_t id;
    if (pthread_create(&id, NULL, worker, NULL)) return 3;
#endif
    /* Gate the worker until our register is live, via a second shared word. */
    __asm__ volatile("vmovdqu (%2), %%ymm15\n\t"
                     "movl $1, (%4)\n\t"
                     "1: cmpl $0, (%1)\n\t"
                     "je 1b\n\t"
                     "vmovdqu %%ymm15, (%3)\n\t"
                     "movl $1, (%0)\n\t"
                     "vzeroupper"
                     :: "r"(&stop), "r"(&ready), "r"(own), "r"(observed), "r"(&start)
                     : "ymm15", "cc", "memory");
#ifdef __AROS__
    ChildWait(id);
    ChildFree(id);
#else
    pthread_join(id, NULL);
#endif
    printf("expected=1,2,3,4 observed=%llu,%llu,%llu,%llu\n",
           (unsigned long long)observed[0], (unsigned long long)observed[1],
           (unsigned long long)observed[2], (unsigned long long)observed[3]);
    printf("lower_preserved=%d upper_preserved=%d upper_from_peer=%d\n",
        !memcmp(own, observed, 16), !memcmp(own+2, observed+2, 16),
        !memcmp(peer+2, observed+2, 16));
    return 0;
}
