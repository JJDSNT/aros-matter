# nsb.sh NAME WORKTREE BASE TARGET... : build in an overlay of ~/aros-build-b61-hosted, the
# files WORKTREE changes since BASE laid over ~/AROS-b61
S=/tmp/claude-1000/-home-jaime-aros-mcp/cc473a9f-6a9c-4896-bdb0-59d1957877c9/scratchpad/pr
n=$1 w=$2 base=$3; shift 3
rm -rf $S/$n; mkdir -p $S/$n/su $S/$n/sw $S/$n/bu $S/$n/bw
(cd $w && git diff --name-only $base HEAD -- . ':!*catalogs' | while read f; do mkdir -p $S/$n/su/$(dirname $f); [ -f $f ] && cp $f $S/$n/su/$f; done)
mount -t overlay overlay -o lowerdir=/home/jaime/AROS-b61,upperdir=$S/$n/su,workdir=$S/$n/sw /home/jaime/AROS-b61 || exit 1
mount -t overlay overlay -o lowerdir=/home/jaime/aros-build-b61-hosted,upperdir=$S/$n/bu,workdir=$S/$n/bw /home/jaime/aros-build-b61-hosted || exit 1
cd /home/jaime/aros-build-b61-hosted
for t in "$@"; do make $t > $S/$n/$t.log 2>&1; echo "$n $t rc $? warnings $(grep -c 'warning:' $S/$n/$t.log) compiled $(grep -c '^Compiling' $S/$n/$t.log)"; grep -hE 'error:|undefined ref|No rule' $S/$n/$t.log | head -5; done
