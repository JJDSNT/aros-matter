#!/usr/bin/env python3
"""monocap.py IFACE PCAP [FILTER] - tcpdump -w, stamped by CLOCK_MONOTONIC.

Under WSL the host's wall clock runs fast between corrections and is set
back about 2 s every half minute or so (2026-11-28: tick 10684-10895
steered by the system, CLOCK_REALTIME +7-9% over CLOCK_MONOTONIC_RAW,
then stepped back): tcpdump stamps packets by it, so a capture longer than
that has its timestamps go back (pcap-clock.sh: INVALID) and every gap in
between is too long. CLOCK_MONOTONIC never steps, and is the clock hosted
AROS's timer.device counts by (arch/all-unix/timer). This writes a pcap
(Ethernet) of what IFACE sees, FILTER as tcpdump reads it (compiled with
tcpdump -ddd, attached to the socket), each packet stamped by
CLOCK_MONOTONIC when it is read, in that clock's own seconds - the clock
time.monotonic() reads in the scripts' other tools (avail.py), so that
their times and the capture's are one - or, WALL=1, offset to the wall
clock at the start. Each packet is flushed at once (-U).
Runs until SIGINT/SIGTERM. Needs root (sudo -n python3 -I monocap.py ...).
CLOCK=raw stamps by CLOCK_MONOTONIC_RAW instead.
"""
import ctypes, os, signal, socket, struct, subprocess, sys, time

ETH_P_ALL = 0x0003
SO_ATTACH_FILTER = 26

def bpf(expr):
    out = subprocess.run(["tcpdump", "-ddd", expr], check=True,
                         capture_output=True, text=True).stdout.split()
    n = int(out[0]); ins = list(map(int, out[1:]))
    prog = b"".join(struct.pack("HBBI", ins[4 * i], ins[4 * i + 1],
                                ins[4 * i + 2], ins[4 * i + 3]) for i in range(n))
    buf = ctypes.create_string_buffer(prog)
    return struct.pack("HL", n, ctypes.addressof(buf)), buf

def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    iface, path = sys.argv[1], sys.argv[2]
    expr = " ".join(sys.argv[3:])
    clock = time.CLOCK_MONOTONIC_RAW if os.environ.get("CLOCK") == "raw" \
        else time.CLOCK_MONOTONIC
    s = socket.socket(socket.AF_PACKET, socket.SOCK_RAW, socket.htons(ETH_P_ALL))
    keep = None
    if expr:
        fprog, keep = bpf(expr)
        s.setsockopt(socket.SOL_SOCKET, SO_ATTACH_FILTER, fprog)
    s.bind((iface, 0))
    # the clock's own seconds, as the other tools of a run read it
    # (time.monotonic()); WALL=1 offsets them to the wall clock at the start
    offset = time.clock_gettime(time.CLOCK_REALTIME) - time.clock_gettime(clock) \
        if os.environ.get("WALL") == "1" else 0.0
    f = open(path, "wb")
    f.write(struct.pack("<IHHiIII", 0xa1b2c3d4, 2, 4, 0, 0, 262144, 1))
    f.flush()
    stop = []
    signal.signal(signal.SIGINT, lambda *a: stop.append(1))
    signal.signal(signal.SIGTERM, lambda *a: stop.append(1))
    s.settimeout(0.2)
    while not stop:
        try:
            data, addr = s.recvfrom(262144)
        except socket.timeout:
            continue
        except InterruptedError:
            continue
        t = time.clock_gettime(clock) + offset
        if iface == "lo" and addr[2] == socket.PACKET_OUTGOING:
            continue                    # lo shows each packet twice
        sec = int(t); usec = int((t - sec) * 1e6)
        f.write(struct.pack("<IIII", sec, usec, len(data), len(data)) + data)
        f.flush()
    f.close()

if __name__ == "__main__":
    main()
