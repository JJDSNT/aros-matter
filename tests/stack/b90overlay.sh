#!/bin/bash
# b90overlay.sh NAME LISTFILE [RUNS] - B90: the hist disk (good) with some of
# experiment A's files put over it (bad disk), booted RUNS times (default 5)
# without the network, stopping at the first boot that does not finish; the
# hist ROM. LISTFILE: paths relative to the AROS directory (./C/Wait, ...),
# copied from A's disk into a copy of hist's, added or replaced. Results in
# tests/stack/out/b90var/NAME. Exit 0 GOOD, 1 BAD.
# B90_GOOD / B90_BAD: the two disks (default ~/aros-build-hist-m68k and
# ~/aros-build-b90old-m68k, bin/amiga-m68k/AROS).
set -u
name=$1; list=$(realpath "$2"); runs=${3:-5}
here=$(cd "$(dirname "$0")" && pwd)
good=${B90_GOOD:-$HOME/aros-build-hist-m68k/bin/amiga-m68k/AROS}
bad=${B90_BAD:-$HOME/aros-build-b90old-m68k/bin/amiga-m68k/AROS}
var=$HOME/aros-b90-variants/$name
out=$here/out/b90var/$name
rm -rf "$var" "$out"; mkdir -p "$out" "$(dirname "$var")"
cp -a --reflink=auto "$good" "$var"
cp "$list" "$out/overlay.lst"
( cd "$bad" && while read -r f; do
    mkdir -p "$var/$(dirname "$f")" && cp -a "$f" "$var/$f"
  done < "$list" )
echo "$name: disk $good + $(wc -l < "$list") files of $bad, ROM of $good" > "$out/variant.txt"
B35_NONET=1 B35_STOPFAIL=1 AMIGA_SYSTEM="$var" \
  AMIGA_ROM="$good/../gen/boot/aros-amiga-m68k-rom.bin" \
  AMIGA_EXTROM="$good/../gen/boot/aros-amiga-m68k-ext.bin" \
  "$here/b35loop.sh" "$out/boots" v4 all "$runs" > "$out/boots.txt" 2>&1
if grep -q " 0 died, 0 hung" "$out/boots.txt"; then v=GOOD; code=0; else v=BAD; code=1; fi
echo "$name: $v - $(tail -1 "$out/boots.txt")" | tee -a "$out/variant.txt"
grep -E "B90 signature|OTHER failure|: HUNG" "$out/boots.txt" | sort | uniq -c
exit $code
