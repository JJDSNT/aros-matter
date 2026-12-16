#!/usr/bin/env python3
"""Advertise two Matter services and echo one datagram at the operational SRV port."""

import ipaddress
import socket
import struct
import time


def name(value):
    return b"".join(bytes([len(label)]) + label.encode("ascii") for label in value.split(".")) + b"\0"


def record(owner, kind, flags, data):
    return name(owner) + struct.pack("!HHIH", kind, flags, 120, len(data)) + data


def announcement(service, instance, port, txt):
    service += ".local"
    instance += "." + service
    target = "matter-discovery.local"
    fields = b"".join(bytes([len(field)]) + field for field in txt)
    return struct.pack("!6H", 0, 0x8400, 0, 4, 0, 0) + b"".join((
        record(service, 12, 1, name(instance)),
        record(instance, 33, 0x8001, struct.pack("!3H", 0, 0, port) + name(target)),
        record(instance, 16, 0x8001, fields),
        record(target, 28, 0x8001, ipaddress.IPv6Address("fe80::1").packed),
    ))


def main():
    interface = socket.if_nametoindex("aros0")
    packets = (
        announcement("_matterc._udp", "0123456789ABCDEF", 5540,
                     (b"D=384", b"VP=4488+514", b"CM=1", b"DN=Bench Dimmer")),
        announcement("_matter._tcp", "1122334455667788-0000000000000102", 5541, (b"SII=500",)),
    )
    with socket.socket(socket.AF_INET6, socket.SOCK_DGRAM) as mdns, socket.socket(socket.AF_INET6, socket.SOCK_DGRAM) as echo:
        mdns.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        mdns.bind(("fe80::1", 5353, 0, interface))
        mdns.setsockopt(socket.IPPROTO_IPV6, socket.IPV6_MULTICAST_IF, interface)
        mdns.setsockopt(socket.IPPROTO_IPV6, socket.IPV6_MULTICAST_HOPS, 255)
        echo.bind(("fe80::1", 5541, 0, interface))
        echo.settimeout(0.5)
        deadline = time.monotonic() + 45
        while time.monotonic() < deadline:
            for packet in packets:
                mdns.sendto(packet, ("ff02::fb", 5353, 0, interface))
            try:
                data, source = echo.recvfrom(128)
            except TimeoutError:
                continue
            if source[3] != interface or data != b"Matter DNS-SD\0":
                raise SystemExit("Unexpected UDP echo payload or scope")
            echo.sendto(data, source)
            print("PASS peer received UDP on the advertised Matter port", flush=True)
            return
    raise SystemExit("No UDP echo request received")


if __name__ == "__main__":
    main()
