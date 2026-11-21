#!/usr/bin/env python3
"""
peerannounce.py IFADDR TTL TYPE HOST HOSTADDR PORT NAME...
peerannounce.py --ptr IFADDR TYPE NAME[:TTL]...

Announces each instance NAME of service TYPE ("_apple-midi._udp") on the
link of IFADDR alone (IPv4 multicast from that address): its PTR, its SRV
(HOST.local, PORT) and an empty TXT with TTL seconds - 0 is the instance's
goodbye there (RFC 6762 section 10.1) - and HOST.local's A record HOSTADDR,
which stays (TTL 4500): the host is still there, and its other instances.
A host that is on several links, or whose instances leave one link and not
another, which Avahi cannot be made to be.

With --ptr, one packet of PTR records only, one per NAME (TTL 4500, or the
TTL after it: 0 a goodbye), the service type written once and pointed to
(RFC 1035 section 4.1.4): with short names some 75 of them fit in one
packet, more events at once than a session's queue keeps. Plain Python.
"""
import socket, struct, sys


def sender(ifaddr):
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.bind((ifaddr, 5353))
    s.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_IF, socket.inet_aton(ifaddr))
    s.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_TTL, 255)
    return s


if sys.argv[1] == "--ptr":
    ifaddr, stype = sys.argv[2:4]
    service = b"".join(bytes([len(p)]) + p.encode() for p in (stype + ".local").split(".")) + b"\0"
    body = b""
    count = 0
    for item in sys.argv[4:]:
        name, _, t = item.partition(":")
        seconds = int(t) if t else 4500
        # the owner points to the type at offset 12; the instance is its
        # label, then a pointer to the type too
        rdata = bytes([len(name)]) + name.encode() + b"\xc0\x0c"
        owner = service if count == 0 else b"\xc0\x0c"
        body += owner + struct.pack(">HHIH", 12, 1, seconds, len(rdata)) + rdata
        count += 1
    packet = struct.pack(">HHHHHH", 0, 0x8400, 0, count, 0, 0) + body
    if len(packet) > 1472:
        sys.exit("%d bytes: more than one packet" % len(packet))
    sender(ifaddr).sendto(packet, ("224.0.0.251", 5353))
    print("%d PTR records, %d bytes, on %s" % (count, len(packet), ifaddr), flush=True)
    sys.exit(0)

ifaddr, ttl, stype, host, hostaddr, port = sys.argv[1:7]
names = sys.argv[7:]
ttl, port = int(ttl), int(port)


def wire(name):
    return b"".join(bytes([len(p)]) + p.encode() for p in name.rstrip(".").split(".")) + b"\0"


def rr(owner, rtype, rclass, rdata, seconds=None):
    seconds = ttl if seconds is None else seconds
    return wire(owner) + struct.pack(">HHIH", rtype, rclass, seconds, len(rdata)) + rdata


s = sender(ifaddr)
service = stype + ".local"
target = host + ".local"
for name in names:
    instance = name + "." + service
    records = [
        rr(service, 12, 1, wire(instance)),                                    # PTR
        rr(instance, 33, 0x8001, struct.pack(">HHH", 0, 0, port) + wire(target)),  # SRV
        rr(instance, 16, 0x8001, b"\0"),                                       # TXT
        rr(target, 1, 0x8001, socket.inet_aton(hostaddr), 4500),               # A
    ]
    packet = struct.pack(">HHHHHH", 0, 0x8400, 0, len(records), 0, 0) + b"".join(records)
    s.sendto(packet, ("224.0.0.251", 5353))
    print("%s %s ttl %d on %s" % (name, stype, ttl, ifaddr), flush=True)
