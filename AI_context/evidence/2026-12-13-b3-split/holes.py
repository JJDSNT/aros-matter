#!/usr/bin/env python3
# holes.py AROS_IP PORT N HOLD [IFACE [OWN_IP]] - as root on the host side of the tap
# (IFACE, default aros0). From an address of its own on the tap (OWN_IP, default
# 192.168.166.50, answered by ARP here, so the host's TCP does not reset anything),
# it opens N TCP connections to AROS_IP:PORT, sends each a window of 1448-byte
# segments without the first one, holds them HOLD seconds, then sends the missing
# segments, reports how much AROS acknowledges, and resets the connections.
import random, socket, struct, sys, time

DST, PORT, N, HOLD = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4])
IF = sys.argv[5] if len(sys.argv) > 5 else "aros0"
ME = sys.argv[6] if len(sys.argv) > 6 else "192.168.166.50"
MAC, SEG, WIN, ISS = b"\x02\x00\x00\x00\x00\x50", 1448, 131072, 5000
ip = socket.inet_aton
s = socket.socket(socket.AF_PACKET, socket.SOCK_RAW, socket.htons(3))
s.bind((IF, 0)); s.settimeout(.02)
peer, C = None, {}          # port -> [rcv_nxt, last ack, reset]

def csum(b):
    if len(b) % 2: b += b"\0"
    t = sum(struct.unpack(f"!{len(b) // 2}H", b))
    while t >> 16: t = (t & 0xffff) + (t >> 16)
    return ~t & 0xffff

def arp(op, tha, tpa):
    return ((tha if op == 2 else b"\xff" * 6) + MAC + b"\x08\x06" + struct.pack("!HHBBH", 1, 0x800, 6, 4, op)
            + MAC + ip(ME) + (tha if op == 2 else b"\0" * 6) + tpa)

def tcp(sp, seq, ack, fl, data=b"", mss=False):
    o = b"\x02\x04\x05\xb4" if mss else b""
    h = struct.pack("!HHIIBBHHH", sp, PORT, seq & 0xffffffff, ack & 0xffffffff, (5 + len(o) // 4) << 4, fl, 65535, 0, 0) + o
    c = csum(ip(ME) + ip(DST) + struct.pack("!BBH", 0, 6, len(h) + len(data)) + h + data)
    h = h[:16] + struct.pack("!H", c) + h[18:]
    i = struct.pack("!BBHHHBBH4s4s", 0x45, 0, 20 + len(h) + len(data), random.randrange(65536), 0, 64, 6, 0, ip(ME), ip(DST))
    s.send(peer + MAC + b"\x08\x00" + i[:10] + struct.pack("!H", csum(i)) + i[12:] + h + data)

def pump(sec, want=None):
    global peer
    end = time.monotonic() + sec
    while time.monotonic() < end:
        try: p = s.recv(2000)
        except socket.timeout: continue
        if p[12:14] == b"\x08\x06" and p[38:42] == ip(ME):
            if p[20:22] == b"\0\1": s.send(arp(2, p[22:28], p[28:32]))
            peer = p[22:28]
            if want == "arp": return True
        if p[12:14] == b"\x08\0" and p[23] == 6 and p[30:34] == ip(ME):
            t = p[14 + (p[14] & 15) * 4:]
            _, b, seq, ack, _, fl = struct.unpack("!HHIIBB", t[:14])
            if fl & 0x12 == 0x12:
                C[b] = [seq + 1, ack, False]
                if want == b: return True
            elif b in C:
                C[b][1] = ack
                if fl & 4: C[b][2] = True
    return False

s.send(arp(1, b"", ip(DST))); pump(2, "arp")
assert peer, "no ARP answer from " + DST
for k in range(N):
    p = 31000 + k
    tcp(p, ISS, 0, 2, mss=True)
    if pump(3, p): tcp(p, ISS + 1, C[p][0], 16)
print("connections:", len(C), flush=True)
sent = 0
for p in C:
    for off in range(SEG, WIN - SEG + 1, SEG):      # the window, less its first segment
        tcp(p, ISS + 1 + off, C[p][0], 16, b"z" * SEG); sent += SEG
        if sent % (SEG * 16) == 0: pump(.004)
print("sent out of order:", sent, "bytes; holding", HOLD, "s", flush=True)
pump(HOLD)
for p in C:
    if not C[p][2]: tcp(p, ISS + 1, C[p][0], 16, b"z" * SEG); pump(.05)
pump(1)
acked = [(C[p][1] - ISS - 1) & 0xffffffff for p in C if not C[p][2]]
print("holes filled; acknowledged per connection: the hole only (%d bytes): %d, the hole and queued data: %d"
      % (SEG, sum(a == SEG for a in acked), sum(a > SEG for a in acked)), flush=True)
for p in C: tcp(p, C[p][1], C[p][0], 4)
print("connections reset")
