#!/bin/bash
set -euo pipefail
if [[ $# != 3 ]]; then
    echo "Usage: bash $0 MATTER_CASE_TEST HOSTED_PAIR EXISTING_OUTPUT_DIR" >&2
    exit 2
fi

binary=$(realpath "$1")
pair=$(realpath "$2")
output=$(realpath "$3")
"$pair/../../tools/disk-check.sh" "$output"
run=$(mktemp -d "$output/case-boot.XXXXXX")
echo "Evidence directory: $run"
mkdir "$run/"{upper,work,guest}

unshare -rmn -- bash -euo pipefail -s -- "$run" "$pair/guest" "$binary" <<'INNER'
run=$1
lower=$2
binary=$3
ip tuntap add dev aros0 mode tap
ip link set aros0 up
mount -t overlay overlay -o "lowerdir=$lower,upperdir=$run/upper,workdir=$run/work" "$run/guest"
cd "$run/guest"
mkdir -p -m 700 out/initiator out/responder out/other
cp "$binary" C/matter-case
printf '%s\n' 'eth0 DEV=DEVS:Networks/tap.device UNIT=0 IP=192.168.166.2 NETMASK=255.255.255.0 UP' \
    >>System/Network/AROSTCP/db/interfaces
printf '%s\n' 'Run >NIL: Execute S:matter-case' >S/User-Startup
for phase in commission restore; do
    args=
    if [[ $phase == restore ]]; then
        args=restore
    fi
    printf '%s\n' 'FailAt 21' 'Execute SYS:System/Network/AROSTCP/S/startnet' 'Wait 4' \
        "C:matter-case $args >SYS:out/$phase.log" 'Shutdown' >S/matter-case
    timeout 60 xvfb-run -a boot/linux/AROSBootstrap >"$run/$phase.boot.log" 2>&1
    grep -q '^PASS CASE encrypted echo over IPv6 UDP$' "out/$phase.log"
done
INNER

log=$run/upper/out/commission.log
restored=$run/upper/out/restore.log
cat "$log" "$restored"
grep -q '^PASS PASE rejected incorrect setup PIN$' "$log"
grep -q '^PASS PASE encrypted echo over IPv6 UDP$' "$log"
grep -q '^PASS PASE used the DNS-SD destination$' "$log"
grep -q '^PASS CASE used the DNS-SD destination$' "$log"
grep -q '^PASS Matter attestation commands over PASE$' "$log"
grep -q '^PASS Matter CSR rejects a changed nonce$' "$log"
grep -q '^PASS Matter CommissioningComplete rejected over PASE$' "$log"
grep -q '^PASS Matter fail-safe expiry reverted the pending fabric$' "$log"
grep -q '^PASS Matter ACL denied CommissioningComplete to a different CASE node$' "$log"
grep -q '^PASS Matter CommissioningComplete committed the fabric over CASE$' "$log"
grep -q '^PASS CASE Sigma established mutually authenticated sessions$' "$log"
grep -q '^PASS CASE encrypted echo over IPv6 UDP$' "$log"
grep -q '^PASS Matter restored ACL authorized the administrator over CASE$' "$restored"
grep -q '^PASS CASE used the DNS-SD destination$' "$restored"
grep -q '^PASS Matter restored ACL denied the other CASE node$' "$restored"
grep -q '^PASS Matter Descriptor discovered OnOff endpoint 17$' "$restored"
grep -q '^PASS Matter ACL denied OnOff invoke and read to the other CASE node$' "$restored"
grep -q '^PASS Matter OnOff state read after On, Off and Toggle over CASE$' "$restored"
