#define _GNU_SOURCE
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/auxv.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <ucontext.h>
static volatile sig_atomic_t seen;
static uint32_t magic, end_magic, extended_size, xstate_size;
static uint64_t feature_mask, present, xcomp;
static uint32_t upper[4];
static void handler(int signal, siginfo_t *info, void *opaque)
{
    ucontext_t *uc = opaque;
    const unsigned char *fp = (const void *)uc->uc_mcontext.fpregs;
    (void)signal;
    (void)info;
    if (!fp) return;
    memcpy(&magic, fp + 464, 4);
    if (magic != 0x46505853) { seen = 1; return; }
    memcpy(&extended_size, fp + 468, 4);
    memcpy(&feature_mask, fp + 472, 8);
    memcpy(&xstate_size, fp + 480, 4);
    if (xstate_size < 832 || extended_size < xstate_size + 4 || extended_size > 65536) return;
    memcpy(&present, fp + 512, 8);
    memcpy(&xcomp, fp + 520, 8);
    memcpy(upper, fp + 576 + 15 * 16, 16);
    memcpy(&end_magic, fp + extended_size - 4, 4);
    seen = 1;
}
int main(void)
{
    const uint32_t sentinel[8] = {1,2,3,4,5,6,7,8};
    struct sigaction action = {.sa_sigaction = handler, .sa_flags = SA_SIGINFO};
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGUSR1, &action, NULL)) return 1;
    long pid = getpid();
    long tid = syscall(SYS_gettid);
    long result;
    __asm__ volatile("vmovdqu (%[data]), %%ymm15; syscall; vzeroupper"
                     : "=a"(result)
                     : "a"((long)SYS_tgkill), "D"(pid), "S"(tid), "d"((long)SIGUSR1),
                       [data]"r"(sentinel)
                     : "rcx", "r11", "ymm15", "memory");
    if (result || !seen) return 2;
    printf("magic=%08x end=%08x extended_size=%u xstate_size=%u features=%llx present=%llx xcomp=%llx AT_MINSIGSTKSZ=%lu\n",
           magic, end_magic, extended_size, xstate_size, (unsigned long long)feature_mask,
           (unsigned long long)present, (unsigned long long)xcomp, getauxval(AT_MINSIGSTKSZ));
    printf("ymm15_upper=%u,%u,%u,%u\n", upper[0],upper[1],upper[2],upper[3]);
}
