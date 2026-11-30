# nsm.sh NAME WORKTREE BASE TARGET... : as nsb.sh, in ~/aros-build-b35c-m68k over ~/AROS-b35 (master 83004d5cc9)
S=/tmp/claude-1000/-home-jaime-aros-mcp/cc473a9f-6a9c-4896-bdb0-59d1957877c9/scratchpad/pr
n=$1 w=$2 base=$3; shift 3
rm -rf $S/$n; mkdir -p $S/$n/su $S/$n/sw $S/$n/bu $S/$n/bw
(cd $w && git diff --name-only $base HEAD -- . ':!*catalogs' | while read f; do mkdir -p $S/$n/su/$(dirname $f); [ -f $f ] && cp $f $S/$n/su/$f; done)
mount -t overlay overlay -o lowerdir=/home/jaime/AROS-b35,upperdir=$S/$n/su,workdir=$S/$n/sw /home/jaime/AROS-b35 || exit 1
mount -t overlay overlay -o lowerdir=/home/jaime/aros-build-b35c-m68k,upperdir=$S/$n/bu,workdir=$S/$n/bw /home/jaime/aros-build-b35c-m68k || exit 1
cd /home/jaime/aros-build-b35c-m68k
for t in "$@"; do timeout 560 make $t > $S/$n/$t.log 2>&1; echo "$n $t rc $? warnings $(grep -c 'warning:' $S/$n/$t.log) compiled $(grep -c '^Compiling' $S/$n/$t.log)"; grep -hE 'error:|undefined ref|No rule' $S/$n/$t.log | head -5; done
[ -n "${TESTS:-}" ] && { D=/home/jaime/aros-build-b35c-m68k/bin/amiga-m68k/AROS/Developer; T=/home/jaime/aros-build-emu68-m68k/bin/linux-x86_64/tools/crosstools; for x in $TESTS; do $T/m68k-aros-gcc --sysroot=$D -I$D/include -I$D/SDK/Extras/include -I$w/developer/debug/test/net/socket -L$D/lib -L$D/SDK/Extras/lib -std=gnu99 -O2 -march=68000 -msoft-float -fno-common -Wall -Wno-pointer-sign -Wno-volatile-register-var -o $S/$n/$x $w/developer/debug/test/net/socket/$x.c -lcunit 2>&1 | head -4; ls -la $S/$n/$x; done; }
