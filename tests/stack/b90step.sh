#!/bin/bash
# b90step.sh REV [RUNS] - one step of B90 (B90_TC: another installed toolchain,
# B90_BLD: another build directory, B90_TAG: suffix of the result directory):
# the AROS m68k system at
# REV, built clean in ~/aros-build-b35t-m68k (toolchain built from
# master 83004d5cc9: ~/aros-toolchain-master-m68k), booted RUNS times
# (default 5) on the emulated A3000 without the network (b35loop.sh
# B35_NONET=1), stopping at the first boot that does not finish.
#   GOOD  every boot finished
#   BAD   a boot did not finish (a DIED one shows whether it has the B90
#         signature: input.device/SetPointerPos, BAD handler port, AddTail;
#         a HUNG one: look at its screen.png - grey, no Workbench = B90)
# Everything in tests/stack/out/b90bisect/<REV>: the build's log, the ROM's
# and the system's SHA-256, the boots. The worktree ~/AROS-b35 is checked
# out at REV (detached) and left there. Exit: 0 GOOD, 1 BAD, 125 SKIP (for
# git bisect run; B90_BISECT=1 there: the revision is already checked out).
set -u
rev=$1; runs=${2:-5}
src=$HOME/AROS-b35; bld=${B90_BLD:-$HOME/aros-build-b35t-m68k}
tc=${B90_TC:-$HOME/aros-toolchain-master-m68k}
here=$(cd "$(dirname "$0")" && pwd)
full=$(/usr/bin/git -C "$src" rev-parse --short=10 "$rev") || exit 2
out=$here/out/b90bisect/$full${B90_TAG:+-$B90_TAG}; mkdir -p "$out"
# under git bisect run, the revision is already checked out
[ -z "${B90_BISECT:-}" ] && { /usr/bin/git -C "$src" checkout -q --detach "$full" || exit 2; }
# a clean build: a system of one revision only (an incremental build going
# back in time keeps what newer revisions installed in the SDK)
rm -rf "$bld"; mkdir -p "$bld"
/usr/bin/git -C "$src" submodule update --init --recursive -q || exit 2
echo "$(/usr/bin/git -C "$src" log -1 --format='%h %ci %an: %s' "$full")" > "$out/rev.txt"
# the revision's own configure, with the same options (configure changed in
# the range); the toolchain already installed is used, not built again
( cd "$bld" && "$src/configure" --target=amiga-m68k \
    --with-aros-toolchain-install=$tc \
    --with-portssources=$HOME/aros-build-ipv6-hosted-claude/bin/Sources > "$out/configure.log" 2>&1 ) || { echo "$full: CONFIGURE FAILED"; exit 3; }
grep -m1 "whether to build crosstools" "$out/configure.log" >> "$out/rev.txt"
( cd "$bld" && make -j8 > "$out/build.log" 2>&1 ); r=$?
# with an old collect-aros (B90_TC of 2026-07-30) Mesa's weak symbol is
# refused (B88): those libraries, never loaded at a boot, are left empty
n=2
while [ $r -ne 0 ] && [ $n -le 4 ]; do
  prev="$out/build.log"; [ $n -gt 2 ] && prev="$out/build$((n - 1)).log"
  for lib in $(grep -o "undefined symbols in .[^:]*Libs/[a-z0-9.-]*\.library" "$prev" | grep -o "[^/]*\.library$" | sort -u); do
    if grep -A2 "undefined symbols in .*$lib" "$prev" | grep -q "w mesa3dgl_render_scale"; then
      : > "$bld/bin/amiga-m68k/AROS/Libs/$lib"; touch -d "+1 hour" "$bld/bin/amiga-m68k/AROS/Libs/$lib"
      echo "B88 placeholder: Libs/$lib (empty)" >> "$out/rev.txt"
    fi
  done
  ( cd "$bld" && make -j8 > "$out/build$n.log" 2>&1 ); r=$?
  n=$((n + 1))
done
echo "build exit $r" >> "$out/rev.txt"
if [ $r -ne 0 ]; then echo "$full: BUILD FAILED (see $out)"; exit 125; fi
( cd "$bld/bin/amiga-m68k" && sha256sum gen/boot/aros-amiga-m68k-rom.bin gen/boot/aros-amiga-m68k-ext.bin \
    AROS/Devs/*.resource AROS/Libs/*.library 2>/dev/null ) > "$out/HASHES.sha256"
B35_NONET=1 B35_STOPFAIL=1 AMIGA_SYSTEM=$bld/bin/amiga-m68k/AROS \
  "$here/b35loop.sh" "$out/boots" v4 all "$runs" > "$out/boots.txt" 2>&1
# GOOD: every boot finished; BAD: a boot died with the B90 signature, or hung
# (the grey screen); a death without the signature is another defect: skip
if grep -q " 0 died, 0 hung" "$out/boots.txt"; then v=GOOD; code=0
elif grep -q "B90 signature\|: HUNG" "$out/boots.txt"; then v=BAD; code=1
else v=SKIP; code=125; fi
echo "$full: $v - $(tail -1 "$out/boots.txt")" | tee -a "$out/rev.txt"
grep -E "B90 signature|OTHER failure|HUNG" "$out/boots.txt" | sort | uniq -c
exit $code
