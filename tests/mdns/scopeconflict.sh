#!/bin/bash
# scopeconflict.sh OUTDIR [srv|proxy] [aros0|aros1] - #2307 review, point 2:
# hosted AROS with two interfaces on SEPARATE segments (eth0 on aros0,
# 192.168.166.2; eth1 on aros1, 192.168.167.2) registers "Scoped" of
# _scoped._tcp on eth0 alone (scopereg, DNSSD_Interface):
#   srv    for this host; another device on the segment ON announces an SRV
#          and TXT of Scoped._scoped._tcp.local of its own (other.local,
#          port 9999);
#   proxy  for "scopedhost" at 192.168.166.50; another device on ON
#          announces scopedhost.local at 192.168.167.50.
# ON aros1 (default): the name was never in use where the service is: it
# keeps its name (srv) or its registration (proxy). ON aros0: a real
# conflict - renamed (srv) or ended with DNSSD_ERR_CONFLICT (proxy).
# Also checked: nothing of Scoped goes out on aros1 (captured).
# SCOPEREG: the scopereg binary (default out/tbin-2307r/hosted/scopereg);
# MDNSD: an mdnsd in place of the system's. Prints PASS/FAIL.
set -u
out=$1; mode=${2:-srv}; on=${3:-aros1}
mkdir -p "$out"
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
scopereg=${SCOPEREG:-$here/out/tbin-2307r/hosted/scopereg}
case $on in aros0) src=192.168.166.1 ;; aros1) src=192.168.167.1 ;;
  *) echo "ON: aros0 or aros1" >&2; exit 2 ;; esac
"$root/tools/tap-up.sh" 0 >/dev/null
"$root/tools/tap-up.sh" 1 >/dev/null
args="eth0 50"
[ "$mode" = proxy ] && args="eth0 50 scopedhost 192.168.166.50"
cp "$scopereg" "$out/scopereg"
{
  [ -n "${MDNSD:-}" ] && echo "Copy C:mdnsd.new SYS:System/Network/Services/mdnsd QUIET"
  cat <<EOS
Execute SYS:System/Network/AROSTCP/S/startnet
Wait 35
C:scopereg $args >SYS:out/scopereg.log
EOS
} > "$out/s.script"
[ -n "${MDNSD:-}" ] && cp "$MDNSD" "$out/mdnsd.new"
sudo -n timeout 130 tcpdump -i aros1 -n -s0 -U -w "$out/aros1.pcap" udp port 5353 >/dev/null 2>&1 &
cap=$!
AROS_TAP_IP=192.168.166.2 AROS_TAP2_IP=192.168.167.2 AROS_RUN_TIMEOUT=110 \
  "$root/tools/hosted-run.sh" "$out/aros" "$out/s.script" "$out/scopereg" \
  ${MDNSD:+"$out/mdnsd.new"} > "$out/run.txt" 2>&1 & run=$!
# the other device: from 60 s after the boot (the service announced by
# then), once a second for 15 s, cache-flush, TTL 120
sleep 60
MODE=$mode ON=$on SRC=$src python3 - <<'PY' > "$out/sender.txt" 2>&1
import os, socket, struct, time
def wire(name):
    return b"".join(bytes([len(l)]) + l.encode() for l in name.split(".")) + b"\0"
def rr(name, rtype, rdata):
    return wire(name) + struct.pack("!HHIH", rtype, 0x8001, 120, len(rdata)) + rdata
if os.environ["MODE"] == "srv":
    inst = "Scoped._scoped._tcp.local"
    rrs = [rr(inst, 33, struct.pack("!HHH", 0, 0, 9999) + wire("other.local")),
           rr(inst, 16, b"\x05x=foo")]
else:
    rrs = [rr("scopedhost.local", 1, socket.inet_aton("192.168.167.50"))]
pkt = struct.pack("!HHHHHH", 0, 0x8400, 0, len(rrs), 0, 0) + b"".join(rrs)
dev = os.environ["ON"]; src = os.environ["SRC"]
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
s.setsockopt(socket.SOL_SOCKET, 25, dev.encode() + b"\0")   # SO_BINDTODEVICE
s.bind((src, 5353))
s.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_IF, socket.inet_aton(src))
s.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_TTL, 255)
for i in range(15):
    s.sendto(pkt, ("224.0.0.251", 5353)); time.sleep(1)
print("sent on", dev, "from", src)
PY
wait $run
sudo -n kill -INT $cap 2>/dev/null; wait $cap 2>/dev/null
tcpdump -r "$out/aros1.pcap" -n -vv 2>/dev/null > "$out/aros1.txt"
log="$out/aros/out/scopereg.log"
fails=0
pass() { echo "PASS $*"; }
fail() { echo "FAIL $*"; fails=$((fails + 1)); }
echo "== sender: $(cat "$out/sender.txt")"
echo "== scopereg $args:"; cat "$log" 2>/dev/null
grep -q "^registered Scoped [0-9]" "$log" 2>/dev/null &&
  pass "registered on eth0 as Scoped" || fail "not registered as Scoped"
grep -q "^done" "$log" 2>/dev/null || fail "scopereg did not finish"
renamed=$(grep "^registered" "$log" 2>/dev/null | grep -v "^registered Scoped [0-9]" | head -1)
ended=$(grep "^end" "$log" 2>/dev/null | head -1)
case $mode/$on in
  srv/aros1)   [ -z "$renamed" ] && [ -z "$ended" ] && pass "kept its name: Scoped was never in use on eth0's segment" ||
                 fail "conflict from the other link: $renamed $ended" ;;
  srv/aros0)   [ -n "$renamed" ] && pass "renamed on a real conflict: $renamed" ||
                 fail "kept its name though another device on eth0's segment has it" ;;
  proxy/aros1) [ -z "$ended" ] && [ -z "$renamed" ] && pass "kept its registration: scopedhost was never in use on eth0's segment" ||
                 fail "conflict from the other link: $ended $renamed" ;;
  proxy/aros0) echo "$ended" | grep -q "^end -13 " && pass "ended on a real conflict: $ended" ||
                 fail "not ended though another device on eth0's segment has scopedhost: $ended" ;;
esac
leak=$(grep -c "192.168.167.2.5353 >.*[Ss]coped" "$out/aros1.txt")
[ "$leak" -eq 0 ] && pass "nothing of Scoped sent on aros1" || fail "$leak packets of Scoped from AROS on aros1"
echo "scopeconflict $mode $on: $fails failed"
