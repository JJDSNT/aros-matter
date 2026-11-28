#!/bin/bash
# sock6late.sh OUTDIR - #2307 review, point 3: a family that comes while
# its socket cannot be opened. Needs an mdnsd built with sock6late.patch
# (MDNSD): its IPv6 socket is not opened for its first 25 s, as with no
# memory. Hosted AROS, eth0 with IPv4 and IPv6 (aros0); a service "Late"
# of _late._tcp registered from the start. IPv6 is usable on eth0 from the
# first seconds - listed as changed then, with no socket. At 30 s an IPv4
# alias added to eth0 (b67wait addr) makes a rescan that opens the IPv6
# socket and lists no IPv6 change. The host's name and the service must
# then be probed for and announced by IPv6 too (captured on aros0).
# B67WAIT: the b67wait binary; EVAL=1 reads OUTDIR's capture again.
# Prints PASS/FAIL.
set -u
out=$1; mkdir -p "$out"
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
b67wait=${B67WAIT:-$here/out/tbin-2307/hosted/b67wait}
[ -n "${MDNSD:-}${EVAL:-}" ] || { echo "MDNSD: an mdnsd with sock6late.patch" >&2; exit 2; }
if [ -z "${EVAL:-}" ]; then
"$root/tools/tap-up.sh" 0 >/dev/null
cp "$MDNSD" "$out/mdnsd.new"
cat > "$out/s.script" <<'EOS'
Copy C:mdnsd.new SYS:System/Network/Services/mdnsd QUIET
Execute SYS:System/Network/AROSTCP/S/startnet
Run >NIL: C:dnssd -R Late _late._tcp . 7001
Wait 30
C:b67wait addr eth0 192.168.166.79 >SYS:out/alias.txt
Wait 20
EOS
sudo -n timeout 110 tcpdump -i aros0 -n -s0 -U -w "$out/aros0.pcap" udp port 5353 >/dev/null 2>&1 &
cap=$!
AROS_TAP_IP=192.168.166.2 AROS_RUN_TIMEOUT=95 \
  "$root/tools/hosted-run.sh" "$out/aros" "$out/s.script" "$out/mdnsd.new" "$b67wait" > "$out/run.txt" 2>&1
sudo -n kill -INT $cap 2>/dev/null; wait $cap 2>/dev/null
fi
tcpdump -r "$out/aros0.pcap" -n -vv 2>/dev/null > "$out/aros0.txt"
fails=0
pass() { echo "PASS $*"; }
fail() { echo "FAIL $*"; fails=$((fails + 1)); }
echo "== alias: $(cat "$out/aros/out/alias.txt" 2>/dev/null)"
# AROS's IPv6 packets: from its own link-local address, not the host's fe80::1
# (tcpdump -vv: an IPv6 packet on one line, "IP6 (...) src > dst: ...")
v6=$(grep -E "fe80::[0-9a-f:]+\.5353 > ff02::fb\.5353" "$out/aros0.txt" | grep -v " fe80::1\.5353 >")
v4=$(grep -E "^ *192\.168\.166\.2\.5353 > 224\.0\.0\.251\.5353" "$out/aros0.txt")
for what in "arosbox.local" "Late._late._tcp.local"; do
  n4=$(echo "$v4" | grep -c "ns: $what\|ns: .*$what\|$what.*(Cache flush)\|PTR $what")
  p6=$(echo "$v6" | grep -c "? $what.* ns: ")
  a6=$(echo "$v6" | grep -c "0\*- .*$what")
  echo "== $what: IPv4 sent $n4; IPv6 probes $p6, answers/announcements $a6"
  [ "$n4" -gt 0 ] || fail "$what never sent by IPv4"
  [ "$p6" -gt 0 ] && [ "$a6" -gt 0 ] && pass "$what probed for and announced by IPv6 once its socket opened" ||
    fail "$what not published by IPv6 (probes $p6, announcements $a6)"
done
echo "sock6late: $fails failed"
