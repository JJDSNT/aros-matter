#!/bin/bash
# echoflood.sh OUTDIR - #2307 review, point 1: how far the echo journal
# grows when no echo comes and the socket is never idle. Hosted AROS with
# two interfaces on SEPARATE segments (eth0 on aros0, eth1 on aros1: no
# echo), AROS_MEMORY MB of RAM (default 32), SERVICES services (memsvc, default 40); from
# 45 s after the boot the Linux host on aros0 asks for their SRV records,
# round robin, as fast as it can for FLOOD seconds (default 40): every
# multicast answer adds a signature, and the socket has always something
# to read. MDNSD: an mdnsd built with MDNS_ECHO_DEBUG (its "echo journal"
# lines in the debug output); MEMSVC: the memsvc binary.
# Prints the journal's sizes and the free memory memsvc saw.
set -u
out=$1; mkdir -p "$out"
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
memsvc=${MEMSVC:-$here/out/tbin-2307r/hosted/memsvc}
flood=${FLOOD:-40}; services=${SERVICES:-40}
[ -n "${MDNSD:-}" ] || { echo "MDNSD: an mdnsd with MDNS_ECHO_DEBUG" >&2; exit 2; }
"$root/tools/tap-up.sh" 0 >/dev/null
"$root/tools/tap-up.sh" 1 >/dev/null
cp "$MDNSD" "$out/mdnsd.new"
cat > "$out/s.script" <<EOS
Copy C:mdnsd.new SYS:System/Network/Services/mdnsd QUIET
Execute SYS:System/Network/AROSTCP/S/startnet
Wait 20
C:memsvc $services 70 >SYS:out/memsvc.txt
EOS
AROS_MEMORY=${AROS_MEMORY:-32} AROS_TAP_IP=192.168.166.2 AROS_TAP2_IP=192.168.167.2 \
  AROS_RUN_TIMEOUT=140 \
  "$root/tools/hosted-run.sh" "$out/aros" "$out/s.script" "$out/mdnsd.new" "$memsvc" > "$out/run.txt" 2>&1 & run=$!
sleep 45
SERVICES=$services FLOOD=$flood python3 - <<'PY' > "$out/flood.txt" 2>&1
import os, socket, struct, time
def wire(name):
    return b"".join(bytes([len(l)]) + l.encode() for l in name.split(".")) + b"\0"
qs = [struct.pack("!HHHHHH", 0, 0, 1, 0, 0, 0) +
      wire("Mem %d._memsvc._tcp.local" % (i + 1)) + struct.pack("!HH", 33, 1)
      for i in range(int(os.environ["SERVICES"]))]
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
s.setsockopt(socket.SOL_SOCKET, 25, b"aros0\0")
s.bind(("192.168.166.1", 5353))
s.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_IF, socket.inet_aton("192.168.166.1"))
s.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_TTL, 255)
end = time.time() + int(os.environ["FLOOD"]); n = 0
while time.time() < end:
    s.sendto(qs[n % len(qs)], ("224.0.0.251", 5353)); n += 1
print("sent", n, "queries")
PY
wait $run
log=$(ls "$out"/aros/serial.log "$out"/run.txt 2>/dev/null)
echo "== flood: $(cat "$out/flood.txt")"
echo "== memsvc:"; cat "$out/aros/out/memsvc.txt" 2>/dev/null
echo "== echo journal:"
grep -h "echo journal" $log | sed 's/^.*\[mdnsd\] //' | uniq -c | tail -25
max=$(grep -ho "echo journal: [0-9]* signatures" $log | awk '{print $3}' | sort -n | tail -1)
full=$(grep -hc "echo journal: full" $log | paste -sd+ | bc)
echo "echoflood: largest ring ${max:-0} signatures, oldest dropped $full times"
