# ov.sh DIR TARGET...: build in an overlay of ~/aros-build-b61-hosted, DIR/su laid over ~/AROS-b61
d=$1; shift
mount -t overlay overlay -o lowerdir=/home/jaime/AROS-b61,upperdir=$d/su,workdir=$d/sw /home/jaime/AROS-b61 || exit 1
mount -t overlay overlay -o lowerdir=/home/jaime/aros-build-b61-hosted,upperdir=$d/bu,workdir=$d/bw /home/jaime/aros-build-b61-hosted || exit 1
cd /home/jaime/aros-build-b61-hosted
for t in "$@"; do make $t > $d/$t.log 2>&1; echo "$t rc $?"; done
