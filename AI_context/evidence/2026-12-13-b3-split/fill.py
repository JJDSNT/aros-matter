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
