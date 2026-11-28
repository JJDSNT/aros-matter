#!/bin/bash
# b77marks.sh OUTDIR [SECS] - B77: GetUpTime() on the emulated Amiga
# against the Linux host's clock. AROS m68k (tools/amiga-run.sh, A3000,
# A2065 on aros0, 192.168.166.2) runs uptime_marks: a datagram to the host's
# port 9 at each whole second of its uptime, SECS of them (default 60). The
# host's tcpdump stamps their arrival. Prints the intervals by the host's
# clock (least, median, most), the whole span against SECS s, and the
# spread of the stamps around a straight line (what the bench can resolve).
# The marks' deadlines are absolute (start + k s of the uptime); a capture
# in which the host's clock went back is INVALID (pcap-clock.sh). Run it
# three times or more per ROM, with nothing else running.
# AMIGA_ROM / AMIGA_EXTROM / AMIGA_SYSTEM as for amiga-run.sh;
# UPTIME_MARKS: the m68k binary (default out/b77/uptime_marks).
set -u
out=$1; secs=${2:-60}; mkdir -p "$out"
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
marks=${UPTIME_MARKS:-$here/out/b77/uptime_marks}
if [ -z "${EVAL:-}" ]; then
"$root/tools/tap-up.sh" 0 >/dev/null
cat > "$out/s.script" <<EOS
Execute SYS:System/Network/AROSTCP/S/startnet
Wait 10
C:uptime_marks 192.168.166.1 $secs >SYS:out/marks.txt
EOS
sudo -n timeout $((secs + 200)) tcpdump -i aros0 -n -s0 -U -w "$out/marks.pcap" udp dst port 9 >/dev/null 2>&1 &
cap=$!
# the same marks stamped by CLOCK_MONOTONIC (no step; steered like the wall
# clock: under WSL its tick is set 7-9% fast, 2026-11-28) and by
# CLOCK_MONOTONIC_RAW (the hardware counter, not steered at all)
sudo -n timeout $((secs + 200)) python3 -I -c '
import socket, time, sys
s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
s.bind(("192.168.166.1", 9))
while True:
    d = s.recv(256); r = time.clock_gettime(time.CLOCK_MONOTONIC_RAW)
    m = time.clock_gettime(time.CLOCK_MONOTONIC)
    print("%.6f %.6f %s" % (r, m, d.decode(errors="replace")), flush=True)
' > "$out/raw.txt" 2>&1 &
raw=$!
AMIGA_TAP_IP=192.168.166.2 AMIGA_RUN_TIMEOUT=$((secs + 180)) \
  "$root/tools/amiga-run.sh" "$out/aros" "$out/s.script" "$marks" > "$out/run.txt" 2>&1
sudo -n kill -INT $cap 2>/dev/null; wait $cap 2>/dev/null
sudo -n pkill -f "s.bind((\"192.168.166.1\", 9))" 2>/dev/null; wait $raw 2>/dev/null
fi
# the host's clock must only have gone forward while capturing (B78)
wall=ok
"$root/tests/mdns/pcap-clock.sh" "$out/marks.pcap" || wall=INVALID
tcpdump -r "$out/marks.pcap" -n -tt -A 2>/dev/null > "$out/marks.txt"
python3 -I - "$out/marks.txt" "$out/raw.txt" "$secs" "$wall" <<'PY'
import re, sys, statistics
secs = int(sys.argv[3])
def tcpdump_marks(path):
    t = {}; last = None
    for l in open(path).read().splitlines():
        m = re.match(r"^(\d+\.\d+) IP ", l)
        if m: last = float(m.group(1)); continue
        m = re.search(r"mark (\d+) ", l)
        if m and last is not None: t.setdefault(int(m.group(1)), last); last = None
    return t
def raw_marks(path, col):
    t = {}
    for l in open(path).read().splitlines():
        m = re.match(r"^(\d+\.\d+) (\d+\.\d+) mark (\d+) ", l)
        if m: t.setdefault(int(m.group(3)), float(m.group(col)))
    return t
def report(t):
    ks = sorted(t)
    if len(ks) < 2:
        print("no marks"); return
    iv = [(t[b] - t[a]) / (b - a) * 1000 for a, b in zip(ks, ks[1:])]
    span = t[ks[-1]] - t[ks[0]]; n = ks[-1] - ks[0]
    # least squares, k -> host time: the slope is a second of uptime by the host
    mk = sum(ks) / len(ks); mt = sum(t[k] for k in ks) / len(ks)
    slope = sum((k - mk) * (t[k] - mt) for k in ks) / sum((k - mk) ** 2 for k in ks)
    res = [t[k] - (mt + slope * (k - mk)) for k in ks]
    print("marks %d of %d" % (len(ks), secs + 1))
    print("interval: least %.1f, median %.1f, most %.1f ms" %
          (min(iv), statistics.median(iv), max(iv)))
    print("span: %d s of uptime = %.3f s of the host's (%+.2f%%)" % (n, span, (span / n - 1) * 100))
    print("fit: a second of uptime = %.2f ms of the host's; stamps around the line: %.1f ms at most" %
          (slope * 1000, max(abs(r) for r in res) * 1000))
wall = [("tcpdump (wall clock)", tcpdump_marks(sys.argv[1]))] if sys.argv[4] == "ok" else []
if not wall: print("== tcpdump (wall clock): INVALID, the clock went back during the capture (pcap-clock.sh)")
for name, t in wall + [
                ("CLOCK_MONOTONIC (steered by the system, what programs pace by)", raw_marks(sys.argv[2], 2)),
                ("CLOCK_MONOTONIC_RAW (the hardware's, no steering)", raw_marks(sys.argv[2], 1))]:
    print("== " + name)
    report(t)
PY
