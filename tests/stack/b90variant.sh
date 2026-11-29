#!/bin/bash
# b90variant.sh NAME [RUNS] [PATH...] - B90: a built m68k system with some
# of its files taken away, booted RUNS times (default 5) without the network
# (b35loop.sh B35_NONET=1, stopping at the first boot that does not finish).
# The system is B90_SYS (default the experiment A build,
# ~/aros-build-b90old-m68k/bin/amiga-m68k/AROS), copied to
# ~/aros-b90-variants/NAME, and each PATH (relative to it, a glob allowed)
# is deleted from the copy; its own ROM (B90_SYS/../gen/boot), or B90_ROM
# (and B90_EXTROM, by default the ext.bin beside it). Results in
# tests/stack/out/b90var/NAME: the list of what was deleted, the boots.
# Exit 0 GOOD (every boot finished), 1 BAD (a boot did not finish).
set -u
name=$1; runs=${2:-5}; shift 2
here=$(cd "$(dirname "$0")" && pwd)
sys=${B90_SYS:-$HOME/aros-build-b90old-m68k/bin/amiga-m68k/AROS}
rom=${B90_ROM:-$sys/../gen/boot/aros-amiga-m68k-rom.bin}
ext=${B90_EXTROM:-$(dirname "$rom")/aros-amiga-m68k-ext.bin}
var=$HOME/aros-b90-variants/$name
out=$here/out/b90var/$name
rm -rf "$var" "$out"; mkdir -p "$out" "$(dirname "$var")"
cp -a --reflink=auto "$sys" "$var"
for p in "$@"; do
  ( cd "$var" && for f in $p; do [ -e "$f" ] && rm -rf "$f" && echo "deleted $f"; done )
done > "$out/deleted.txt"
echo "$name: disk $sys, ROM $rom ($(sha256sum "$rom" | cut -c1-16)), $(wc -l < "$out/deleted.txt") deleted" > "$out/variant.txt"
B35_NONET=1 B35_STOPFAIL=1 AMIGA_SYSTEM="$var" \
  AMIGA_ROM="$rom" AMIGA_EXTROM="$ext" \
  "$here/b35loop.sh" "$out/boots" v4 all "$runs" > "$out/boots.txt" 2>&1
if grep -q " 0 died, 0 hung" "$out/boots.txt"; then v=GOOD; code=0; else v=BAD; code=1; fi
echo "$name: $v - $(tail -1 "$out/boots.txt")" | tee -a "$out/variant.txt"
grep -E "B90 signature|OTHER failure|: HUNG" "$out/boots.txt" | sort | uniq -c
exit $code
