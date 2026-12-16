#!/bin/bash
# Start an IPv6 UDP echo peer and the Matter SDK guest in one private namespace.
set -euo pipefail
if [[ $# != 3 ]]; then
    echo "Usage: bash $0 MATTER_SYSTEM_TEST HOSTED_PAIR EXISTING_OUTPUT_DIR" >&2
    exit 2
fi

binary=$(realpath "$1")
pair=$(realpath "$2")
output=$(realpath "$3")
"$pair/../../tools/disk-check.sh" "$output"
run=$(mktemp -d "$output/udp-boot.XXXXXX")
echo "Evidence directory: $run"
mkdir "$run"/{upper,work,guest}

unshare -rmn -- bash -euo pipefail -s -- "$run" "$pair/guest" "$binary" <<'INNER'
run=$1
lower=$2
binary=$3
ip tuntap add dev aros0 mode tap
ip link set aros0 up
ip -6 addr add fe80::1/64 dev aros0 nodad
mount -t overlay overlay -o "lowerdir=$lower,upperdir=$run/upper,workdir=$run/work" "$run/guest"
cd "$run/guest"
mkdir -p out
cp "$binary" C/matter-system-layer
printf '%s\n' 'eth0 DEV=DEVS:Networks/tap.device UNIT=0 IP=192.168.166.2 NETMASK=255.255.255.0 UP' \
    >>System/Network/AROSTCP/db/interfaces
printf '%s\n' 'FailAt 21' 'Execute SYS:System/Network/AROSTCP/S/startnet' 'Wait 4' \
    'C:matter-system-layer eth0 >SYS:out/udp.log' 'Shutdown' >S/matter-me1
printf '%s\n' 'Run >NIL: Execute S:matter-me1' >S/User-Startup

python3 -u - >"$run/peer.log" 2>&1 <<'PY' &
import socket

with socket.socket(socket.AF_INET6, socket.SOCK_DGRAM) as peer:
    peer.bind(("fe80::1", 5541, 0, socket.if_nametoindex("aros0")))
    peer.settimeout(45)
    payload, sender = peer.recvfrom(256)
    if payload != b"AROS Matter UDP\0" or sender[3] != socket.if_nametoindex("aros0"):
        raise SystemExit("Unexpected payload or sender scope")
    peer.sendto(payload, sender)
    print("PASS Linux peer received and echoed the scoped datagram")
PY
peer=$!
trap 'kill "$peer" 2>/dev/null || true; wait "$peer" 2>/dev/null || true' EXIT
timeout 55 xvfb-run -a boot/linux/AROSBootstrap >"$run/boot.log" 2>&1
INNER

cat "$run/upper/out/udp.log" "$run/peer.log"
grep -q '^PASS SDK UDPEndPoint scoped IPv6 exchange$' "$run/upper/out/udp.log"
grep -q '^PASS native IPv6 address conversion$' "$run/upper/out/udp.log"
grep -q '^PASS SDK interface name lookup$' "$run/upper/out/udp.log"
grep -q '^PASS SDK lambda executed on the owner task$' "$run/upper/out/udp.log"
grep -q '^PASS SDK work queue drained on shutdown$' "$run/upper/out/udp.log"
grep -q '^PASS Linux peer' "$run/peer.log"
