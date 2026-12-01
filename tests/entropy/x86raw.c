/* x86raw rdseed|rdrand 16|32|64 KB >FILE - Linux: the CPU's bytes by the instruction's size; on stderr the refusals and the zeros. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define GEN(n, t, ins, m) static int n(unsigned long long *v) { t x; unsigned char ok; __asm__ volatile(ins " %" m "0\n\tsetc %1" : "=r"(x), "=qm"(ok) :: "cc"); *v = x; return ok; }
GEN(s16, unsigned short, "rdseed", "w") GEN(s32, unsigned int, "rdseed", "k") GEN(s64, unsigned long long, "rdseed", "q")
GEN(r16, unsigned short, "rdrand", "w") GEN(r32, unsigned int, "rdrand", "k") GEN(r64, unsigned long long, "rdrand", "q")
int main(int c, char **a)
{
    int seed, bits; long want, got = 0, no = 0, zero = 0, words = 0; unsigned long long v;
    int (*f)(unsigned long long *);
    if (c < 4) return 1;
    seed = !strcmp(a[1], "rdseed"); bits = atoi(a[2]); want = atol(a[3]) * 1024;
    f = seed ? (bits == 16 ? s16 : bits == 32 ? s32 : s64) : (bits == 16 ? r16 : bits == 32 ? r32 : r64);
    while (got < want) {
        if (!f(&v)) { no++; __builtin_ia32_pause(); continue; }
        words++; zero += v == 0;
        fwrite(&v, bits / 8, 1, stdout); got += bits / 8;
    }
    fprintf(stderr, "%s %d: %ld words, %ld refusals, %ld zeros\n", a[1], bits, words, no, zero);
    return 0;
}
