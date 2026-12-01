#!/bin/sh
# qemu_bcm.sh AROS-TREE: the Broadcom back-end with the core, bare on QEMU's raspi3b (real MMIO
# accesses to its device). QEMU's STATUS always says one word is there and keeps what is written
# to its lower 20 bits: this shows the accesses and their order, not a warm-up, nor entropy.
H=$(cd "$(dirname "$0")" && pwd); T=$1; O=$(mktemp -d)
cat > $O/t.c <<'X'
#include <exec/types.h>
#define U0 ((volatile uint32_t *)0x3f201000)
static void pc(char c){ U0[0] = c; } static void ps(const char *s){ while (*s) pc(*s++); } static void pn(ULONG v){ char b[12]; int i = 0; do b[i++] = '0' + v % 10; while (v /= 10); while (i) pc(b[--i]); }
void *memset(void *p, int c, size_t n){ char *q = p; while (n--) *q++ = c; return p; } void *memcpy(void *d, const void *s, size_t n){ char *q = d; const char *r = s; while (n--) *q++ = *r++; return d; }
APTR OpenResource(const char *n){ return (APTR)1; } IPTR KrnGetSystemAttr(ULONG a){ return 0x3f000000; }
void *OF_FindNodeByCompatible(void *k, const char *s){ return (void *)1; } void *OF_FindProperty(void *k, const char *s){ return 0; } const void *OF_GetPropValue(void *p){ return 0; }
#include "entropy_chacha.c"
#include HW
static struct EntropyBase e;
void cmain(void){ int i, n = 0; U0[12] = 0x301; UBYTE b[64]; ULONG bits; Entropy_HW_Init(&e);
 ps("flags "); pn(e.eb_Flags); ps(" status "); pn(*(volatile ULONG *)0x3f104004); ps(" ctrl "); pn(*(volatile ULONG *)0x3f104000);
 for (i = 0; i < 16 && !e.eb_Seeded; i++) { ULONG g; bits = 0; g = e.eb_HWGather(&e, b, 64, &bits); if (!g) break; n += g; Entropy_Credit(&e, b, g, bits); }
 ps(" bytes "); pn(n); ps(" seeded "); pn(e.eb_Seeded); ps("\n"); for (;;) __asm__("wfe"); }
X
printf '.section .text.boot,"ax"\n.globl _start\n_start: mrs x0, mpidr_el1\nand x0, x0, #3\ncbz x0, 1f\n0: wfe\nb 0b\n1: ldr x0, =0x80000\nmov sp, x0\nbl cmain\nb 0b\n' > $O/s.S
printf 'SECTIONS { . = 0x80000; .text : { *(.text.boot) *(.text*) } .rodata : { *(.rodata*) } .data : { *(.data*) } .bss : { *(.bss*) *(COMMON) } }\n' > $O/l.ld
aarch64-linux-gnu-gcc -w -O1 -ffreestanding -fno-builtin -mgeneral-regs-only -mstrict-align -nostdlib -fno-pic -no-pie -I$H/stub -I$T/rom/entropy -DHW="\"$T/arch/arm-native/entropy/entropy_hw.c\"" -T $O/l.ld -Wl,--no-warn-rwx-segments,--build-id=none -o $O/k.elf $O/s.S $O/t.c || exit 1
aarch64-linux-gnu-objcopy -O binary $O/k.elf $O/kernel8.img
timeout 10 qemu-system-aarch64 -M raspi3b -kernel $O/kernel8.img -serial stdio -display none -monitor none || true
