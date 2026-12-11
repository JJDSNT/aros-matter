from pathlib import Path
from tempfile import TemporaryDirectory
import argparse
import subprocess

parser = argparse.ArgumentParser(description="Check the reviewed Linux hosted XSAVE admission and frame probe")
parser.add_argument("aros_source", type=Path)
args = parser.parse_args()
source = (args.aros_source / "arch/all-unix/kernel/cpu_x86_64.c").read_text()
start=source.index('enum\n')
end=source.index('static void linux_FPProbeHandler')
body=source[start:end].replace('asm volatile("xgetbv" : "=a"(a), "=d"(d) : "c"(0));',
                              'a = mock_xcr0; d = 0; ++xgetbv_calls;')
prefix=r'''
#include <assert.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef uint32_t ULONG;
typedef uint64_t UQUAD;
typedef unsigned char UBYTE;
struct FPFXSContext { UBYTE data[512]; };
struct AROSCPUContext { UBYTE data[256]; };
struct KernelBase { ULONG kb_ContextSize; };
#define TRUE 1
#define bit_XSAVE (1U<<26)
#define bit_OSXSAVE (1U<<27)
#define ADD2INITLIB(func, pri)
static unsigned mock_leaf, mock_xcr0, mock_size, mock_flags, xgetbv_calls;
#define __get_cpuid(leaf, a, b, c, d) (*(a)=*(b)=*(d)=0, *(c)=mock_flags, 1)
#define __get_cpuid_max(leaf, sig) (mock_leaf)
#define __cpuid_count(leaf, sub, a, b, c, d) ((a)=(c)=(d)=0, (b)=mock_size)
'''
suffix=r'''
static void test(const char *label, unsigned flags, unsigned leaf, unsigned xcr0,
                 unsigned size, unsigned expected, unsigned xgetbv)
{
    UBYTE frame[1024] = {0};
    struct KernelBase kernel = {777};
    struct LinuxFPEnvelope envelope = {LinuxMagic1, 836, 7, 832};
    ULONG trailer = LinuxMagic2;
    UQUAD features = 99;
    memcpy(frame + LinuxLegacyPayload, &envelope, sizeof(envelope));
    memcpy(frame + 832, &trailer, sizeof(trailer));
    mock_leaf=leaf; mock_xcr0=xcr0; mock_size=size; mock_flags=flags; xgetbv_calls=0;
    fpCapacity=sizeof(struct FPFXSContext); cpuFeatures=0;
    assert(linux_InitFPContext(&kernel) == TRUE && xgetbv_calls == xgetbv);
    assert(fpCapacity == expected);
    (void)frameFeatures;
    assert(kernel.kb_ContextSize == (expected == 512 ? 777 : sizeof(struct AROSCPUContext) + expected + 63));
    assert(linux_FPFrameSize(frame, &features) == expected);
    assert(features == (expected == 512 ? 0 : 7));
    if (expected != 512) {
        frame[832] ^= 1;
        assert(linux_FPFrameSize(frame, &features) == 0);
    }
    printf("%s capacity=%u kernel_init=pass probe=pass\n", label, expected);
}

int main(void)
{
    unsigned flags=bit_XSAVE|bit_OSXSAVE;
    test("no XSAVE", 0, 0, 0, 0, 512, 0);
    test("missing XSAVE leaf", flags, 0x0c, 7, 832, 512, 0);
    test("incompatible XCR0", flags, 0x0d, 5, 832, 512, 1);
    test("small XSAVE buffer", flags, 0x0d, 7, 575, 512, 1);
    test("oversized XSAVE buffer", flags, 0x0d, 7, 65537, 512, 1);
    test("XSAVE and corrupt trailer", flags, 0x0d, 7, 832, 832, 1);
    return 0;
}
'''
with TemporaryDirectory() as directory:
    work = Path(directory)
    test_source = work / "fp-fallback.c"
    executable = work / "fp-fallback"
    test_source.write_text(prefix + body + suffix)
    subprocess.run(["cc", "-Wall", "-Wextra", "-Werror", test_source, "-o", executable], check=True)
    subprocess.run([executable], check=True)
