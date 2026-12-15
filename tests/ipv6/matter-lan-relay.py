import ctypes, os, socket, sys, time

proto = socket.htons(0x86DD)
namespace, parent, address = sys.argv[1:]
source = socket.inet_pton(socket.AF_INET6, address)
group = socket.inet_pton(socket.AF_INET6, "ff02::fb")
lan = socket.socket(socket.AF_PACKET, socket.SOCK_RAW, proto)
lan.bind((parent, 0))
lan.settimeout(0.5)
with open("/run/netns/" + namespace, "rb") as ns:
    libc = ctypes.CDLL(None, use_errno=True)
    if libc.setns(ns.fileno(), 0):
        raise OSError(ctypes.get_errno(), "setns")
injection = socket.socket(socket.AF_PACKET, socket.SOCK_RAW, proto)
injection.bind(("me0-out", 0))
stop = time.monotonic() + 45
count = 0
while time.monotonic() < stop:
    try:
        frame, peer = lan.recvfrom(2048)
    except TimeoutError:
        continue
    if (peer[2] != socket.PACKET_OUTGOING and len(frame) >= 74 and
        frame[12:14] == b"\x86\xdd" and frame[20] == 17 and
        frame[22:38] == source and frame[38:54] == group and
        frame[54:58] == b"\x14\xe9\x14\xe9" and frame[64] & 128):
        injection.send(frame)
        count += 1
        print(f"Injected S505D mDNS response {count}", flush=True)
