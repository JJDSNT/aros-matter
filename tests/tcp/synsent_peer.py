#!/usr/bin/env python3
"""The host side answers AROS's SYN with an ACK that does not cover it, as a peer with an
old TIME-WAIT does. RFC 9293 3.10.7.3: AROS must answer with a reset, and try its SYN again."""
import os, sys, time
sys.argv = ["x", "192.168.166.2", "0"]
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "timewait_peer.py")).read().split("s.send(arp(1")[0]
src = src.replace("if b != sp: continue", "if b != 9000: continue").replace("out.append((fl, seq, ack", "out.append((a, fl, seq, ack")
exec(src)
def answer(dport, seq, ack, fl):
    global DPORT
    DPORT = dport
    tcp(9000, seq, ack, fl)
s.send(arp(1, b"", ip(DST))); recv(9000, 1)
for label, d in (("ack below its SYN (-1000)", -1000), ("ack equal to its SYN", 0), ("ack beyond (+5000)", 5000)):
    r, end = None, time.monotonic() + 20
    while not r and time.monotonic() < end:
        r = recv(9000, 1)
        if r and r[1] & 0x3f != 2: r = None
    if not r: print(label, ": no SYN came"); continue
    p, fl, seq, ack, n, ts = r
    t0 = time.monotonic()
    answer(p, 777, seq + d, 16)
    log = []
    while time.monotonic() - t0 < 5:
        x = recv(9000, .5)
        if x and x[0] == p: log.append(f"{time.monotonic() - t0:.2f}s {NAME.get(x[1], hex(x[1]))} seq{x[2] - seq:+d}" + (" (=our ACK)" if x[1] & 4 and x[2] == (seq + d) & 0xffffffff else ""))
    print(label, "->", log or "nothing", flush=True)
    answer(p, 0, seq + 1, 20)
