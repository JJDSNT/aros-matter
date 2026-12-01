# accrun.sh IMG MASK DELAYMS N
L2=/tmp/claude-1000/-home-jaime-aros-mcp/62a95883-c3a6-4ebf-b75a-959830c98a40/scratchpad/ent2; P=/tmp/claude-1000/-home-jaime-aros-mcp/cc473a9f-6a9c-4896-bdb0-59d1957877c9/scratchpad/pr
{ echo 'C:entgo'; echo 'Execute SYS:System/Network/AROSTCP/S/startnet'; echo 'Wait 4'; echo 'Run >NIL: C:twserve 8000 1000'; [ $2 = 0 ] || echo "Run >NIL: C:rekey loop 60 $2 60"; echo 'Wait 45'; } > $L2/acc-$1-$2.script
AROS_HOSTED_IMAGE=$L2/img$1 AROS_TAP_IP=192.168.166.2 AROS_RUN_TIMEOUT=70 timeout 80 tools/hosted-run.sh $L2/oAd-$1-$2 $L2/acc-$1-$2.script $L2/t12/rekey $L2/t12/entgo $P/tools/twserve >/dev/null 2>&1 &
for i in $(seq 25); do sleep 1; python3 -c "
import socket,sys
s=socket.socket(); s.settimeout(1)
try: s.connect(('192.168.166.2',8000)); print('up'); sys.exit(0)
except OSError: sys.exit(1)" >/dev/null 2>&1 && break; done; echo "up after $i s"
sudo -n tc qdisc replace dev aros0 root netem delay ${3}ms; echo "$1 mask $2: $(timeout 40 python3 $L2/t12/acc.py 8000 $4)"; sudo -n tc qdisc del dev aros0 root; wait
