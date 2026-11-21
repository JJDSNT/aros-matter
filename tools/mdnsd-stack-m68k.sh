#!/bin/sh
# mdnsd-stack-m68k.sh SRCTREE OUTDIR [ROOT...] - mdnsd's frames on m68k (B79)
# Compiles SRCTREE's workbench/network/mdns/*.c with m68k-aros-gcc 6.5,
# -Os -m68000 -fstack-usage (the m68k build's flags), against the sysroot of
# an m68k build, and prints the deepest chains of direct calls from each ROOT
# (tools/stack-chain.py; default main, dnssdServerMessage), and the biggest
# frames. For comparing two trees: the same compiler and flags for both.
# M68K_BUILD: the m68k build (default ~/aros-build-find-m68k);
# M68K_TOOLS: its crosstools (default ~/aros-build-emu68-m68k's).
set -eu
src=$1; out=$2; shift 2
roots=${*:-main dnssdServerMessage}
build=${M68K_BUILD:-$HOME/aros-build-find-m68k}
tools=${M68K_TOOLS:-$HOME/aros-build-emu68-m68k/bin/linux-x86_64/tools/crosstools}
dev=$build/bin/amiga-m68k/AROS/Developer
mkdir -p "$out"
m=$src/workbench/network/mdns
for c in "$m"/*.c; do
  "$tools/m68k-aros-gcc" --sysroot "$dev" -Os -m68000 -std=gnu99 \
    -fno-strict-aliasing -fomit-frame-pointer -fno-common -fstack-usage \
    -I"$m" -I"$m/include" -I"$src/workbench/network/common/include" \
    -c "$c" -o "$out/$(basename "$c" .c).o"
done
python3 "$(dirname "$0")/stack-chain.py" "$tools/m68k-aros-objdump" "$out" $roots
echo "biggest frames:"
cat "$out"/*.su | awk -F'\t' '{ n = split($1, p, ":"); print $2, p[n] }' | sort -rn | head -8
