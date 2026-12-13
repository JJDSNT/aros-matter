#!/bin/bash
# run-fill.sh VARIANT_DIR OUTDIR - change-1 test: tapsink + fill.py + ping 180 s
set -u
S=/tmp/claude-1000/s/147476251316/scratchpad; V=$1; O=$2
IMG=$S/img-after; A=$IMG/System/Network/AROSTCP
cp $V/C/AROSTCP $A/C/AROSTCP && cp $V/Libs/* $A/Libs/ && cp $V/netstat $IMG/C/netstat || exit 1
cat > $S/net/fill.script <<'EOS'
Path SYS:System/Network/AROSTCP/C ADD
Execute SYS:System/Network/AROSTCP/S/startnet
Wait 6
run >NIL: tapsink 7000 120
Wait 30
netstat -m >SYS:out/netstat-30.txt
Wait 100
netstat -m >SYS:out/netstat-130.txt
Wait 55
netstat -m >SYS:out/netstat-185.txt
EOS
rm -rf $O; mkdir -p $O
AROS_RUN_TIMEOUT=330 AROS_TAP_IP=192.168.166.2 AROS_HOSTED_IMAGE=$IMG \
  /home/jaime/aros-matter/tools/hosted-run.sh $O/run $S/net/fill.script $S/tapsink > $O/hosted.txt 2>&1 &
HP=$!
for i in $(seq 1 120); do
  python3 -c "import socket;socket.create_connection(('192.168.166.2',7000),1).close()" 2>/dev/null && break
  sleep 1
done
if [ $i -ge 120 ]; then echo "tapsink never reachable" > $O/host.txt; wait $HP; cat $O/host.txt; exit 1; fi
echo "tapsink up after ${i}s" > $O/host.txt
ping -n -D -i 0.5 -w 180 192.168.166.2 > $O/ping.txt 2>&1 &
PP=$!
sleep 5
timeout 175 python3 $S/net/fill.py 192.168.166.2 7000 20 > $O/fill.txt 2>&1
wait $PP
wait $HP
python3 - $O/ping.txt >> $O/host.txt <<'EOP'
import re,sys
seqs=set(int(m) for m in re.findall(r"bytes from .*?icmp_seq=(\d+)",open(sys.argv[1]).read()))
for b in range(18):
    print("%3d-%3ds: %2d/20"%(b*10,b*10+10,sum(1 for s in range(b*20+1,b*20+21) if s in seqs)))
EOP
grep -c "not enough mbufs" $O/run/serial.log >> $O/host.txt 2>/dev/null
cat $O/host.txt
