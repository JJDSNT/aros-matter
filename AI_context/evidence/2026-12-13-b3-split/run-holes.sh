#!/bin/bash
# run-holes.sh VARIANT_DIR OUTDIR - changes 2+3: holes.py (20 conns, hold 150 s) + fill.py at +20 s
set -u
S=/tmp/claude-1000/s/147476251316/scratchpad; V=$1; O=$2
IMG=$S/img-after; A=$IMG/System/Network/AROSTCP
cp $V/C/AROSTCP $A/C/AROSTCP && cp $V/Libs/* $A/Libs/ && cp $V/netstat $IMG/C/netstat || exit 1
cat > $S/net/holes.script <<'EOS'
Path SYS:System/Network/AROSTCP/C ADD
Execute SYS:System/Network/AROSTCP/S/startnet
Wait 6
run >NIL: tapsink 7000 300
run >NIL: tapsink 7002 140
Wait 15
netstat -m >SYS:out/netstat-015.txt
Wait 30
netstat -m >SYS:out/netstat-045.txt
Wait 40
netstat -m >SYS:out/netstat-085.txt
Wait 50
netstat -m >SYS:out/netstat-135.txt
Wait 30
netstat -m >SYS:out/netstat-165.txt
Wait 25
netstat -m >SYS:out/netstat-190.txt
EOS
rm -rf $O; mkdir -p $O
AROS_RUN_TIMEOUT=360 AROS_TAP_IP=192.168.166.2 AROS_HOSTED_IMAGE=$IMG \
  /home/jaime/aros-matter/tools/hosted-run.sh $O/run $S/net/holes.script $S/tapsink > $O/hosted.txt 2>&1 &
HP=$!
for i in $(seq 1 120); do
  python3 -c "import socket;socket.create_connection(('192.168.166.2',7002),1).close()" 2>/dev/null && break
  sleep 1
done
if [ $i -ge 120 ]; then echo "tapsink never reachable" > $O/host.txt; wait $HP; cat $O/host.txt; exit 1; fi
echo "tapsink up after ${i}s" > $O/host.txt
sudo python3 $S/net/holes.py 192.168.166.2 7000 20 150 > $O/holes.txt 2>&1 &
HO=$!
sleep 20
[ -n "${NOFILL:-}" ] || timeout 140 python3 $S/net/fill.py 192.168.166.2 7002 20 > $O/fill.txt 2>&1
wait $HO
wait $HP
cat $O/holes.txt >> $O/host.txt
for f in $O/run/out/netstat-*.txt; do echo "$(basename $f): $(grep -h 'clusters in use\|drain' $f | tr '\n' ' ')"; done >> $O/host.txt
echo "not enough mbufs: $(grep -c 'not enough mbufs' $O/run/serial.log)" >> $O/host.txt
cat $O/host.txt
