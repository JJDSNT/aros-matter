#!/bin/bash
set -euo pipefail
if [[ $# != 3 ]]; then
    echo "Usage: bash $0 MATTER_DISCOVERY_TEST HOSTED_PAIR EXISTING_OUTPUT_DIR" >&2
    exit 2
fi

binary=$(realpath "$1")
pair=$(realpath "$2")
output=$(realpath "$3")
fixture=$(realpath "$(dirname -- "$0")/matter-discovery-peer.py")
"$pair/../../tools/disk-check.sh" "$output"
run=$(mktemp -d "$output/discovery-boot.XXXXXX")
echo "Evidence directory: $run"
mkdir "$run/"{upper,work,guest}

unshare -rmn -- bash -euo pipefail -s -- "$run" "$pair/guest" "$binary" "$fixture" <<'INNER'
run=$1
lower=$2
binary=$3
fixture=$4
ip tuntap add dev aros0 mode tap
ip link set aros0 up
ip -6 addr add fe80::1/64 dev aros0 nodad
mount -t overlay overlay -o "lowerdir=$lower,upperdir=$run/upper,workdir=$run/work" "$run/guest"
cd "$run/guest"
mkdir -p out
cp "$binary" C/matter-discovery
printf '%s\n' 'eth0 DEV=DEVS:Networks/tap.device UNIT=0 IP=192.168.166.2 NETMASK=255.255.255.0 UP' \
    >>System/Network/AROSTCP/db/interfaces
printf '%s\n' 'FailAt 21' 'Execute SYS:System/Network/AROSTCP/S/startnet' 'Wait 4' \
    'C:matter-discovery >SYS:out/discovery.log' 'Shutdown' >S/matter-discovery
printf '%s\n' 'Run >NIL: Execute S:matter-discovery' >S/User-Startup

python3 -u "$fixture" >"$run/peer.log" 2>&1 &
peer=$!
trap 'kill "$peer" 2>/dev/null || true; wait "$peer" 2>/dev/null || true' EXIT
timeout 55 xvfb-run -a boot/linux/AROSBootstrap >"$run/boot.log" 2>&1
INNER

log=$run/upper/out/discovery.log
cat "$log" "$run/peer.log"
grep -q '^PASS Matter commissioning discovery decoded TXT and scoped IPv6$' "$log"
grep -q '^PASS Matter operational discovery supplied the scoped UDP destination$' "$log"
grep -q '^PASS peer received UDP on the advertised Matter port$' "$run/peer.log"
