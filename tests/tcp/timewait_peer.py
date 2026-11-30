#!/usr/bin/env python3
"""A minimal TCP client on the tap (own address, no kernel TCP), which controls every
number: makes AROS close a connection first, then sends a new SYN on the same ports.
usage: timewait_peer.py AROS_IP PORT   (server: any that answers GET and closes)"""
import socket, struct, sys, time
DST, DPORT = sys.argv[1], int(sys.argv[2])
ME, MAC, IF = "192.168.166.50", b"\x02\x00\x00\x00\x00\x50", "aros0"
s = socket.socket(socket.AF_PACKET, socket.SOCK_RAW, socket.htons(3)); s.bind((IF, 0)); s.settimeout(.05)
ip = socket.inet_aton; peer = None
def csum(b):
    if len(b) % 2: b += b"\0"
    t = sum(struct.unpack(f"!{len(b)//2}H", b))
    while t >> 16: t = (t & 0xffff) + (t >> 16)
    return ~t & 0xffff
def arp(op, tha, tpa): return (tha if op == 2 else b"\xff" * 6) + MAC + b"\x08\x06" + struct.pack("!HHBBH", 1, 0x800, 6, 4, op) + MAC + ip(ME) + (tha if op == 2 else b"\0" * 6) + tpa
def tcp(sp, seq, ack, fl, data=b"", ts=None, win=65535, mss=False):
    o = (b"\x02\x04\x05\xb4" if mss else b"") + (b"\x01\x01\x08\x0a" + struct.pack("!II", *ts) if ts else b"")
    h = struct.pack("!HHIIBBHHH", sp, DPORT, seq & 0xffffffff, ack & 0xffffffff, (5 + len(o) // 4) << 4, fl, win, 0, 0) + o
    c = csum(ip(ME) + ip(DST) + struct.pack("!BBH", 0, 6, len(h) + len(data)) + h + data)
    h = h[:16] + struct.pack("!H", c) + h[18:]
    i = struct.pack("!BBHHHBBH4s4s", 0x45, 0, 20 + len(h) + len(data), 1, 0, 64, 6, 0, ip(ME), ip(DST))
    s.send(peer + MAC + b"\x08\x00" + i[:10] + struct.pack("!H", csum(i)) + i[12:] + h + data)
def recv(sp, sec):
    global peer
    end = time.monotonic() + sec; out = []
    while time.monotonic() < end:
        try: p = s.recv(2000)
        except socket.timeout: continue
        if p[12:14] == b"\x08\x06" and p[38:42] == ip(ME):
            if p[20:22] == b"\0\1": s.send(arp(2, p[22:28], p[28:32]))
            peer = p[22:28]
        if p[12:14] == b"\x08\0" and p[23] == 6 and p[30:34] == ip(ME):
            t = p[14 + (p[14] & 15) * 4: 14 + struct.unpack("!H", p[16:18])[0]]
            a, b, seq, ack, off, fl = struct.unpack("!HHIIBB", t[:14])
            if b != sp: continue
            opts, ts, o = t[20:(off >> 4) * 4], None, 0
            while o < len(opts) and opts[o]:
                if opts[o] == 1: o += 1; continue
                if opts[o] == 8: ts = struct.unpack("!II", opts[o + 2:o + 10])
                o += opts[o + 1]
            out.append((fl, seq, ack, len(t) - (off >> 4) * 4, ts))
            return out[-1]
    return None
NAME = {2: "SYN", 16: "ACK", 18: "SYN-ACK", 4: "RST", 20: "RST-ACK", 17: "FIN-ACK", 24: "PSH-ACK", 25: "FIN-PSH-ACK", None: "nothing"}
def connect(sp, iss, ts):
    tcp(sp, iss, 0, 2, ts=(ts, 0) if ts else None, mss=True)
    r = recv(sp, 3)
    return r if r and r[0] & 0x12 == 0x12 else r
def full(sp, iss, ts):
    """One connection AROS closes first; returns our next seq, its last ack-able seq, its last ts."""
    r = connect(sp, iss, ts)
    if not r or r[0] & 0x12 != 0x12: return None
    q = b"GET /mcp HTTP/1.1\r\nHost: x\r\n\r\n"; a, lastts = r[1] + 1, r[4]
    mk = lambda: ((ts, lastts[0]) if ts and lastts else None)
    tcp(sp, iss + 1, a, 16, ts=mk()); tcp(sp, iss + 1, a, 24, q, ts=mk()); n = iss + 1 + len(q); fin = False; end = time.monotonic() + 4
    while time.monotonic() < end and not fin:
        r = recv(sp, 1)
        if not r: continue
        if r[4]: lastts = r[4]
        if r[1] == a & 0xffffffff:
            a += r[3]; fin = bool(r[0] & 1); a += fin
            tcp(sp, n, a, 16, ts=mk())
    tcp(sp, n, a, 17, ts=mk()); n += 1
    time.sleep(.3)
    while recv(sp, .05): pass
    return (n, a) if fin else None
s.send(arp(1, b"", ip(DST)))
recv(0, 1)
assert peer, "no ARP answer"
port, bad = 30000, 0
for label, with_ts, newts, dseq in (
    ("no timestamps, seq above window (+500000)", 0, 0, 500000), ("no timestamps, seq just above (+1000)", 0, 0, 1000),
    ("no timestamps, seq right after the FIN", 0, 0, 0), ("no timestamps, seq of the FIN (-1)", 0, 0, -1), ("no timestamps, seq below (-1000)", 0, 0, -1000),
    ("timestamps, newer, seq just above", 1000, 2000, 1000), ("timestamps, newer, seq below", 1000, 2000, -100000),
    ("timestamps, equal, seq just above", 1000, 1000, 1000), ("timestamps, equal, seq below", 1000, 1000, -1000), ("timestamps, older, seq above", 5000, 1000, 1000),
    ("old without, new with timestamps, seq below", 0, 3000, -1000), ("old with, new without timestamps, seq just above", 1000, 0, 1000)):
    port += 1
    st = full(port, 1000000, with_ts)
    if not st: print(f"{label}: FIRST CONNECTION FAILED"); bad += 1; continue
    n, a = st
    r = connect(port, n + dseq, newts)
    what = NAME.get(r[0] if r else None, hex(r[0]) if r else "")
    extra = ""
    if r and r[0] & 0x12 == 0x12: extra = f" (its ISN {'above' if 0 < ((r[1] - a) & 0xffffffff) < 1 << 31 else 'NOT above'} its last)"; tcp(port, n + dseq + 1, 0, 4)
    elif r and r[0] == 16:
        tcp(port, r[2], 0, 4)               # what RFC 9293 makes a SYN-SENT peer answer
        time.sleep(.2); r2 = connect(port, n + dseq, newts)
        extra = f"; after our RST, the SYN again: {NAME.get(r2[0] if r2 else None, r2)}"
        if r2 and r2[0] & 0x12 == 0x12: tcp(port, n + dseq + 1, 0, 4)
    print(f"{label}: {what}{extra}", flush=True)
