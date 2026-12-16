#!/bin/bash
set -euo pipefail
if [[ $# != 4 ]]; then
    echo "Usage: bash $0 MATTER_CASE_TEST CHIP_TOOL HOSTED_PAIR EXISTING_OUTPUT_DIR" >&2
    exit 2
fi

binary=$(realpath "$1")
controller=$(realpath "$2")
pair=$(realpath "$3")
output=$(realpath "$4")
"$pair/../../tools/disk-check.sh" "$output"
run=$(mktemp -d "$output/pase-interop.XXXXXX")
echo "Evidence directory: $run"
mkdir "$run/"{upper,work,guest}
mkdir -m 700 "$run/controller"
cp "$controller" "$run/controller/chip-tool"

unshare -rmn -- bash -euo pipefail -s -- "$run" "$pair/guest" "$binary" <<'INNER'
run=$1
lower=$2
binary=$3
ip link set lo up
ip tuntap add dev aros0 mode tap
ip link set aros0 up
ip -6 addr add fe80::1/64 dev aros0 nodad
mount -t overlay overlay -o "lowerdir=$lower,upperdir=$run/upper,workdir=$run/work" "$run/guest"
cd "$run/guest"
mkdir -p -m 700 out/responder
cp "$binary" C/matter-case
printf '%s\n' 'eth0 DEV=DEVS:Networks/tap.device UNIT=0 IP=192.168.166.2 NETMASK=255.255.255.0 UP' \
    >>System/Network/AROSTCP/db/interfaces
printf '%s\n' 'FailAt 21' 'Execute SYS:System/Network/AROSTCP/S/startnet' 'Wait 4' \
    'C:matter-case external-pase >SYS:out/pase.log' 'Shutdown' >S/matter-pase
printf '%s\n' 'Run >NIL: Execute S:matter-pase' >S/User-Startup

timeout 55 xvfb-run -a boot/linux/AROSBootstrap >"$run/boot.log" 2>&1 &
guest=$!
trap 'kill "$guest" 2>/dev/null || true; wait "$guest" 2>/dev/null || true' EXIT
ready=false
for (( attempt = 0; attempt < 100; attempt++ )); do
    if grep -q '^READY AROS PASE responder$' out/pase.log 2>/dev/null; then
        ready=true
        break
    fi
    kill -0 "$guest" 2>/dev/null || break
    sleep 0.2
done
if [[ $ready != true ]]; then
    echo "AROS PASE responder did not become ready" >&2
    exit 1
fi
(
    cd "$run/controller"
    unshare -m -- bash -euo pipefail -c '
        mount -t tmpfs -o mode=1777 tmpfs /tmp
        exec timeout 25 ./chip-tool pairing code-paseonly 258 34970112332 \
            --use-only-onnetwork-discovery 1 --storage-directory . --timeout 20
    '
) >"$run/chip-tool.log" 2>&1
wait "$guest"
INNER

cat "$run/upper/out/pase.log"
grep -q '^PASS AROS established PASE with the Linux reference commissioner$' "$run/upper/out/pase.log"
grep -q 'PASE session established with commissionee' "$run/chip-tool.log"
echo 'PASS Linux chip-tool established PASE with the AROS responder'
