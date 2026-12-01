#!/usr/bin/env python3
"""inject.py AROS-TREE [MUTANT] - the x86 and Broadcom back-ends with the core, on Linux, their
instructions and registers replaced by ones that fail as told (the replaced functions are
named below; all else is the tree's own source). MUTANT undoes one of the changes."""
import sys, os, re, subprocess, tempfile
T, M = sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else ''
H = os.path.dirname(os.path.abspath(__file__)); O = tempfile.mkdtemp()
X = open(T + '/arch/all-pc/entropy/entropy_hw.c').read()
B = open(T + '/arch/arm-native/entropy/entropy_hw.c').read()
def once(s, a, b):
    assert s.count(a) == 1, (a, s.count(a)); return s.replace(a, b)
if M == 'zero': X = once(X, '(hw_rdseed(v) && *v != 0)', 'hw_rdseed(v)')
if M == 'credit': X = once(X, 'seed + (got - seed) / 64', 'got')
if M == 'topup': X = once(X, 'seeded = use_seed = 0;', 'use_seed = 0; seeded = 1;')
if M == 'drop': X = once(X, 'if (!hw_word(use_seed, &test) && have_rdrand && !hw_word(0, &test))\n        caps &= ~X86ENT_RDRAND;', 'if (!hw_word(use_seed, &test)) { if (have_rdrand && have_rdseed && hw_word(0, &test)) caps &= ~X86ENT_RDSEED; else caps = 0; }')
if M == 'again': X = once(X, 'seeded = use_seed = 0;', 'seeded = 0;')
if M == 'nowarm': B = once(B, '    bcm_rng_write(base, BCM_RNG_STATUS, BCM_RNG_STATUS_WARMUP);\n', '')
if M == 'order':
    w = '    bcm_rng_write(base, BCM_RNG_STATUS, BCM_RNG_STATUS_WARMUP);\n'
    B = once(B, w, ''); i = B.index('    /* It may well have nothing'); B = B[:i] + w + B[i:]
def body(s, name, new):
    r, n = re.subn(r'(static inline [^;{}]*\b%s\([^)]*\)\n\{).*?\n\}' % name, lambda m: m[1] + new + '\n}', s, flags=re.S)
    assert n == 1, name; return r
X = body(X, 'hw_cpuid', 'if (pa) *pa = leaf == 0 ? 7 : 0; if (pb) *pb = leaf == 0 ? 7 : leaf == 7 && has_seed ? 1u << 18 : 0; if (pc) *pc = leaf == 1 && has_rand ? 1u << 30 : 0; if (pd) *pd = 0;')
X = X.replace('if (maxleaf >= 7)', 'maxleaf = 7; if (maxleaf >= 7)')
X = body(X, 'hw_rdrand', 'unsigned long long x; int ok = in_rand(&x); *v = (xword)x; return ok;')
X = body(X, 'hw_rdseed', 'unsigned long long x; int ok = in_seed(&x); *v = (xword)x; return ok;')
X = body(X, 'hw_pause', '')
x86 = '''#include <stdio.h>
#include <string.h>
static int has_seed, has_rand, n_seed, n_rand, m_seed, m_rand;
static unsigned long long st = 88172645463325252ULL;
static unsigned long long rnd(void){ st ^= st << 13; st ^= st >> 7; st ^= st << 17; return st | 1ULL | 1ULL << 32; }
/* modes: 0 works, 1 refuses, 2 gives zero as an answer, 3 works one time in four and gives zero the rest, 4 answers 4 words then refuses, 5 refuses 64 times then works */
static int in(int m, int *n, unsigned long long *x){ (*n)++; *x = rnd(); switch (m) { case 1: *x = 0; return 0; case 2: *x = 0; return 1; case 3: if (*n & 3) *x = 0; return 1; case 5: if (*n <= 64) { *x = 0; return 0; } return 1; case 4: if (*n > 4) { *x = 0; return 0; } return 1; } return 1; }
static int in_rand(unsigned long long *x){ return in(m_rand, &n_rand, x); }
static int in_seed(unsigned long long *x){ return in(m_seed, &n_seed, x); }
#include "core.c"
#include "x.c"
static int bad;
#define T(c) do { if (!(c)) { bad++; printf("  FAILED line %d: %s\\n", __LINE__, #c); } } while (0)
static struct EntropyBase e; static int calls; static ULONG bytes;
static void up(int hs, int hr, int ms, int mr){ int i; memset(&e, 0, sizeof e); has_seed = hs; has_rand = hr; m_seed = ms; m_rand = mr; n_seed = n_rand = 0; calls = 0; bytes = 0; Entropy_HW_Init(&e);
 for (i = 0; i < ENTROPY_SEED_TRIES && !e.eb_Seeded && e.eb_HWGather; i++) { UBYTE b[64]; ULONG bits = 0, n = e.eb_HWGather(&e, b, 64, &bits); if (!n) break; calls++; bytes += n; T(bits <= n); Entropy_Credit(&e, b, n, bits); } }
int main(void){
 up(0,0,0,0); T(!e.eb_HWGather && !e.eb_Seeded && !(e.eb_Flags & EIF_HARDWARE));
 up(1,1,0,0); T(e.eb_Seeded && bytes == 256 && n_rand == 0);              /* RDSEED: 256 bytes */
 up(0,1,0,0); T(e.eb_Seeded && bytes == 16384);                           /* RDRAND alone: 16 KB */
 up(1,1,1,0); T(e.eb_Seeded && bytes == 16384);                           /* RDSEED refuses: RDRAND's terms */
 up(1,1,2,0); T(e.eb_Seeded && bytes == 16384);                           /* RDSEED gives zeros: the same */
 up(1,0,2,0); T(e.eb_HWGather && !e.eb_Seeded);                           /* and no RDRAND: a source, with nothing */
 up(1,0,1,0); T(e.eb_HWGather && !e.eb_Seeded);
 up(1,1,5,0); T(e.eb_Seeded && bytes == 256 && n_rand == 1);              /* RDSEED refuses at the start only: not put aside */
 up(1,1,1,0); T(n_seed <= 64 * (calls + 1));                              /* asked 64 times a request, not a word */
 up(0,1,0,1); T(!(e.eb_Flags & EIF_HARDWARE));
 up(0,1,0,1); T(!e.eb_HWGather && !e.eb_Seeded);
 up(1,1,3,0); T(e.eb_Seeded && bytes == 256);                             /* zeros among good words: skipped */
 { UBYTE b[64]; ULONG bits = 0, n, i, z = 0; up(1,1,3,0); n = e.eb_HWGather(&e, b, 64, &bits); for (i = 0; i + sizeof(xword) <= n; i += sizeof(xword)) { xword v; memcpy(&v, b + i, sizeof v); z += v == 0; } T(n == 64 && z == 0); }
 { UBYTE b[64]; ULONG bits = 0, n; memset(&e, 0, sizeof e); has_seed = has_rand = 1; m_seed = 4; m_rand = 0; n_seed = n_rand = 0; Entropy_HW_Init(&e); n = e.eb_HWGather(&e, b, 64, &bits);
   T(n == 64 && bits == 3 * sizeof(xword)); }                             /* three words of RDSEED (one was the probe), the rest RDRAND */
 { UBYTE b[64]; ULONG bits = 0, n; up(1,0,0,0); m_seed = 1; n = e.eb_HWGather(&e, b, 64, &bits); T(n == 0 && bits == 0 && e.eb_Seeded); } /* fails later */
 printf("x86, words of %d bytes: %s\\n", (int)sizeof(xword), bad ? "FAILED" : "ok"); return bad != 0; }
'''
def run(name, src, files, flags):
    for f, s in files.items(): open(O + '/' + f, 'w').write(s)
    open(O + '/t.c', 'w').write(src)
    subprocess.run(['gcc', '-w', '-O2', '-I' + H + '/stub', '-I' + T + '/rom/entropy', '-I' + O, '-o', O + '/t', O + '/t.c'] + flags, check=True)
    return subprocess.run([O + '/t']).returncode
core = open(T + '/rom/entropy/entropy_chacha.c').read()
rc = run('64', x86, {'core.c': core, 'x.c': X}, [])
X32 = X.replace('typedef unsigned long long xword;', 'typedef unsigned int xword;').replace('#define XWORD_BYTES 8', '#define XWORD_BYTES 4')
rc |= run('32', x86, {'core.c': core, 'x.c': X32}, [])
Bm = body(B.replace('static ULONG bcm_rng_read', 'static inline ULONG bcm_rng_read').replace('static void bcm_rng_write', 'static inline void bcm_rng_write'), 'bcm_rng_read', 'return in_read(offset);')
Bm = body(Bm, 'bcm_rng_write', 'in_write(offset, value);')
bcm = '''#include <stdio.h>
#include <string.h>
#include <exec/types.h>
static int warm, on, present, n_write, polls, dead; static ULONG log_off[16], log_val[16];
/* a model: after it is enabled the first reads of STATUS that follow a warm-up find nothing */
static ULONG in_read(ULONG o){ if (o == 4) { polls++; if (dead || !on) return 0; if (warm > 0) { warm--; return 0; } return 4u << 24; } if (o == 8) return 0x9e3779b9u * ++polls; return 0; }
static void in_write(ULONG o, ULONG v){ if (n_write < 16) { log_off[n_write] = o; log_val[n_write] = v; } n_write++; if (o == 4) warm = v ? 3000 : 0; if (o == 0) on = v & 1; }
APTR OpenResource(const char *n){ return (APTR)1; }
IPTR KrnGetSystemAttr(ULONG a){ return 0x3f000000; }
void *OF_FindNodeByCompatible(void *k, const char *s){ return present ? (void *)1 : 0; }
void *OF_FindProperty(void *k, const char *s){ return 0; }
const void *OF_GetPropValue(void *p){ return 0; }
#include "core.c"
#include "b.c"
static int bad;
#define T(c) do { if (!(c)) { bad++; printf("  FAILED line %d: %s\\n", __LINE__, #c); } } while (0)
static struct EntropyBase e;
static ULONG one(void){ UBYTE b[64]; ULONG bits = 0, n = e.eb_HWGather(&e, b, 64, &bits); T(bits == n); if (n) Entropy_Credit(&e, b, n, bits); return n; }
static void up(int p, int d){ memset(&e, 0, sizeof e); present = p; dead = d; on = warm = n_write = polls = 0; Entropy_HW_Init(&e); }
int main(void){ int i;
 up(0,0); T(!e.eb_HWGather && n_write == 0 && !(e.eb_Flags & EIF_HARDWARE));            /* not in the device tree: not touched */
 up(1,0); T(e.eb_HWGather && n_write == 3);
 T(log_off[0] == 0x10 && log_off[1] == 4 && log_val[1] == 0x40000 && log_off[2] == 0 && (log_val[2] & 1)); /* mask, warm-up, enable */
 T(one() == 0 && !e.eb_Seeded && e.eb_Bits == 0);                                       /* warming up: nothing, no credit */
 for (i = 0; i < 8 && !e.eb_Seeded; i++) one();
 T(e.eb_Seeded);                                                                       /* later it seeds */
 up(1,1); for (i = 0; i < 20; i++) T(one() == 0); T(!e.eb_Seeded && e.eb_Bits == 0);    /* never gives: never seeded */
 up(1,0); while (!e.eb_Seeded) one(); dead = 1; T(one() == 0 && e.eb_Seeded);           /* dies later */
 printf("bcm2835: %s\\n", bad ? "FAILED" : "ok"); return bad != 0; }
'''
rc |= run('bcm', bcm, {'core.c': core, 'b.c': Bm}, [])
sys.exit(rc)
