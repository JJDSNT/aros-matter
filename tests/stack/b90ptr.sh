#!/bin/bash
# b90ptr.sh NAME ROM [aga] - B90: tests/stack/b90ptr on the emulated Amiga
# (tools/amiga-run.sh, no network), the system B90_SYS (default the master
# build ~/aros-build-b35c-m68k), the ROM given (one built with
# repro/b90-trace.patch: its serial output is the trace). "aga": the A3000
# with the AGA chipset, and b90ptr's refused pointer 128 px wide instead of
# 32. Results in tests/stack/out/b90ptr/NAME: serial.txt (the whole trace),
# trace.txt (the B90 lines from b90ptr's start), out/ (the program's output).
set -u
name=$1; rom=$2; mode=${3:-ecs}
here=$(cd "$(dirname "$0")" && pwd); root=$(cd "$here/../.." && pwd)
sys=${B90_SYS:-$HOME/aros-build-b35c-m68k/bin/amiga-m68k/AROS}
out=$here/out/b90ptr/$name; rm -rf "$out"; mkdir -p "$out"
arg=""; chip=""
[ "$mode" = aga ] && { arg=a; chip=aga; }
printf 'Wait 25\nC:b90ptr %s >SYS:out/b90ptr.txt\nWait 3\n' "$arg" > "$out/s.script"
AMIGA_SYSTEM=$sys AMIGA_ROM=$rom AMIGA_EXTROM=$(dirname "$rom")/aros-amiga-m68k-ext.bin \
  AMIGA_CHIPSET=$chip AMIGA_SERIAL=$out/serial.txt AMIGA_RUN_TIMEOUT=240 \
  "$root/tools/amiga-run.sh" "$out/aros" "$out/s.script" "$here/out/b90ptr/b90ptr" > "$out/run.txt" 2>&1
r=$?
cp -r "$out/aros/out" "$out/out" 2>/dev/null
sed -n '/B90T start/,$p' "$out/serial.txt" | grep -E "^B90" > "$out/trace.txt"
echo "$name ($mode): run exit $r; $(grep -c '^B90T' "$out/trace.txt") marks"
grep -E "alert|Alert|BAD handler|Software Failure" "$out/serial.txt" | head -3
exit $r
