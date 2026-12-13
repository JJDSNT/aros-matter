Split from #2717, as asked in its review: this PR bounds what the TCP reassembly queues hold and lets a cluster shortage drain them. #2717 keeps the SANA-II reads alive under a shortage; neither change needs the other.

## Scope

Many connections with a hole each could hold the whole mbuf pool in their reassembly queues, with data the stack can give to nobody, and nothing gave it back. The interfaces' receive buffers come from the same pool.

1. **The reassembly queues together hold a share of the pool** (`netinet/tcp_input.c`, `tcp_subr.c`).
   - The queues are not charged to the socket buffer and were bounded per connection only.
   - All the queues together now hold at most `nmbclusters / 16` segments, as FreeBSD's `net.inet.tcp.reass.maxsegments` has done since 4.x. One entry is kept for the segment at `rcv_nxt`.
   - `tcp_reass_flush()` frees a queue together with the SACK blocks sent for it (FreeBSD's `tcp_clean_sackreport()`).
2. **A cluster shortage drains the protocols, and TCP gives back** (`kern/uipc_mbuf.c`, `kern/amiga_time.c`, `netinet/tcp_subr.c`).
   - `m_reclaim()` ran only when mbufs ran out, never when clusters did, and `tcp_drain()` was empty. Both are as in Net/2.
   - A refused cluster allocation now asks for a drain, which the protocols' slow timeout runs: `m_clalloc()` holds the pool's lock, which `m_reclaim()` is not to be called with. FreeBSD defers it the same way (`uma_zone_set_maxaction()`), and NetBSD uses the pool's drain hook.
   - `tcp_drain()` frees the reassembly queues, as FreeBSD and NetBSD do; that data was not acknowledged and is sent again.

The Readme documents the bound and the drain. bsdsocket.library is now 5.60 (kernel v0.99). #2717 takes the same number in the same lines of `version.h`: whichever of the two is merged second moves to 5.61.

## Validation

Hosted x86_64 only, with `tap.device`, master `0e8625602a` against this branch, each with the `netstat` built with it. Recipe under "How to reproduce": `holes.py` opens 20 connections, sends each a window with a hole, holds them 150 s, then fills the holes; 20 s in, `fill.py` against a second `tapsink` runs the pool out, and that `tapsink` closes at 140 s.

- **master:** the holes alone exhausted the pool within 15 s (1599 of 1600 clusters in use) and the interface stopped receiving (`not enough mbufs` 128 times): `fill.py` could not even connect, no filled hole was acknowledged, and the pool stayed at 1599 to the end, after `holes.py` had reset its connections, because the resets were never received.
- **This branch, the holes alone** (the case master does not survive): the queues stopped at the global bound (383 of 416 clusters in use), no read was lost, and when the holes were filled all 20 connections acknowledged: 2 with their queued data, 18 with the hole only (their segments had been refused at the bound).
- **This branch, the whole recipe:** the queues stopped at the bound and `fill.py` connected. Its shortage started the drain (0 → 7 calls), which released the queues: when the shortage ended the pool went down to 128 clusters in use, below the 383 the queues had held. The shortage also cost the interface its reads (`not enough mbufs` 128 times), so the filled holes were not acknowledged: that is the fault #2717 fixes.
- **This branch with #2717, the whole recipe:** the drain ran 30 times while clusters were short; when the holes were filled all 20 connections acknowledged the hole alone (their queued data was gone), no read was lost, and after `fill.py`'s data was freed the pool went back to 276 clusters in use.
- **The whole cunit-net suite** (76 suites, both CUnit runs): no failures.
- **Build:** no new warnings. precodacy (Codacy's cppcheck and flawfinder on the changed files) finds nothing.
- **Size:** `C/AROSTCP` x86_64 498008 → 498288 bytes (+280), `transport.prot` 135584 → 136376 (+792); the other modules are unchanged.
- **Architectures qualified: hosted x86_64 (linux-x86_64) only.** Every result above was measured there. m68k was neither built nor measured for this PR, so its size change and its behaviour there are not known; no other target was built either.

## How to reproduce

Hosted AROS with `tap.device`, AROSTCP up on `eth0` (192.168.166.2 below; the host side of the tap is 192.168.166.1). Segments with a hole before them are sent from a raw socket on the host. Any TCP server that accepts the connections will do; `tapsink` from #2717 (`developer/debug/test/net/socket/tapsink.c`, it accepts connections and never reads) is used here. In the AROS Shell:

    run tapsink 7000 300
    run tapsink 7002 140

On the host, as root:

    python3 holes.py 192.168.166.2 7000 20 150

About 20 s later, in another terminal, `fill.py 192.168.166.2 7002 20` runs the pool out with in-order data. `netstat -m` in AROS shows the clusters in use and the drain calls along the way. The holes alone (without `fill.py`) show the bound.

<details><summary>fill.py</summary>

```python
#!/usr/bin/env python3
# fill.py AROS_IP [PORT [N]] - N TCP connections to tapsink, each written to until
# its window closes, then held open (Ctrl-C closes them).
import socket, sys, time
ip = sys.argv[1]
port = int(sys.argv[2]) if len(sys.argv) > 2 else 7000
n = int(sys.argv[3]) if len(sys.argv) > 3 else 20
cs = [socket.create_connection((ip, port), 5) for _ in range(n)]
for c in cs:
    c.setblocking(False)
end = time.time() + 15
while time.time() < end:
    for c in cs:
        try:
            c.send(b"x" * 65536)
        except OSError:
            pass
    time.sleep(0.05)
print("windows full; holding the connections")
time.sleep(3600)
```
</details>

<details><summary>holes.py</summary>

```python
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
```
</details>

- **master:** the holes alone exhaust the pool and the interface stops receiving: `fill.py` cannot connect, `holes.py` reports no acknowledgement when it fills the holes, and the pool stays full after it resets its connections.
- **This branch:** the queues stay within the global bound and the interface keeps receiving; a shortage drains the queues and the pool comes back.

## Known limitations and follow-up work

This PR bounds and drains what the reassembly queues hold. It does not make the stack immune to memory pressure. The following remain; each was found while comparing AROSTCP with Net/2, AmiTCP, KAME and current FreeBSD, NetBSD and OpenBSD:

- **Aggregate pressure of default receive buffers.**
  - The autosizing budget (3/8 of the pool) bounds only how far buffers grow. The default 128 KB TCP buffers stay outside it, and up to twice that is stored per connection (`sb_mbmax`).
  - Connections whose applications do not read can therefore fill the pool with data in order that has already been acknowledged. That data can't be discarded, and no drain can reclaim it.
  - With #2717 the interface keeps receiving in that state, and the memory comes back when the sockets are closed.
  - None of the BSDs bounds default buffers globally. OpenBSD comes closest: `sbchecklowmem()` returns grown buffers to their default and refuses larger reservations, and `sonewconn()` refuses connections when the pool is almost full. Neither reaches buffers that are already at the default.
- **Sizing of the pool against the default buffers.**
  - The ratio has shrunk over time: AmiTCP had 16 KB buffers against a 1 MB pool, and AROSTCP now has 128 KB against at least 4 MB.
  - The BSDs avoid the case by sizing: `nmbclusters` scales with memory, and FreeBSD's default receive buffer is 64 KB with autosizing.
  - Choosing the default buffer, the pool's floor, or a window bound under pressure is a trade between throughput and memory, and m68k counts here. It deserves its own change.
- **IPv6 fragments are not drained.**
  - IPv4 frees its fragment queues on a drain (`ip_drain()`). IPv6 has no `pr_drain` (`frag6_drain()` in KAME, which AROSTCP's IPv6 follows, and in all three BSDs), so its queues only time out.
  - The impact is small while the limits are fixed and low (64 fragments in 16 queues). It is IPv4/IPv6 parity work.
