#!/bin/bash
# Validate the S505D from hosted AROS on mirrored WSL.
set -eu
if [[ ( $# != 4 && $# != 5 ) || $EUID != 0 ]]; then
    echo "Usage: sudo bash $0 LAN_IF DIMMER_LINK_LOCAL HOSTED_PAIR OUTPUT_DIR [HANDSHAKE_BINARY < PRIVATE_CODE_FILE]" >&2
    exit 2
fi
parent=$1
dimmer=$2
pair=$(realpath "$3")
root=$(realpath "$4")
handshake=
if [[ $# == 5 ]]; then
    handshake=$(realpath -e "$5")
    if ! IFS= read -r code && [[ -z $code ]]; then
        echo "Expected a manual setup code on standard input" >&2
        exit 2
    fi
    if [[ ! $code =~ ^([0-9]{11}|[0-9]{21})$ ]]; then
        echo "Expected an 11- or 21-digit manual setup code" >&2
        exit 2
    fi
fi
here=$(cd -- "$(dirname -- "$0")" && pwd)
sdk_root=$(dirname "$(dirname "$pair")")
guest_address=$(python3 - "$parent" "$dimmer" <<'PY'
from ipaddress import IPv6Address
from pathlib import Path
import sys

interface, dimmer = sys.argv[1:]
address = IPv6Address(dimmer)
if not address.is_link_local or address.scope_id is not None:
    raise SystemExit("Pass a link-local IPv6 address without an interface suffix.")
if interface != Path(interface).name:
    raise SystemExit("Pass a Linux interface name.")
mac = bytearray.fromhex(Path("/sys/class/net", interface, "address").read_text().replace(":", ""))
mac[0] ^= 2
print(IPv6Address(bytes.fromhex("fe80000000000000") + mac[:3] + b"\xff\xfe" + mac[3:]))
PY
)
timeout 20 "$sdk_root/tools/disk-check.sh" "$root"
run=$(mktemp -d "$root/matter-lan.XXXXXX")
ns=${run##*/}
echo "Evidence directory: $run"
"$pair/bin/x86_64-aros-gcc" -Wall -Wextra -Wno-pointer-sign -O2 -o "$run/echo6-me0" "$here/matter-lan-echo.c"
mkdir "$run/upper" "$run/work" "$run/guest"
ip netns add "$ns"
cap=
relay=
cleanup() {
 if test -n "$cap"; then kill "$cap" 2>/dev/null || true; wait "$cap" 2>/dev/null || true; fi
 if test -n "$relay"; then kill "$relay" 2>/dev/null || true; wait "$relay" 2>/dev/null || true; fi
 ip netns del "$ns"
 if [[ -f "$run/upper/out/setup-code" ]]; then rm -- "$run/upper/out/setup-code"; fi
 chown -Rh --reference="$root" "$run"
}
trap cleanup EXIT
if [[ -n $handshake ]]; then
    mkdir -m 700 "$run/upper/out" "$run/upper/out/initiator"
    (umask 077; printf '%s\n' "$code" > "$run/upper/out/setup-code")
    unset code
fi
ip link add link "$parent" name me0-lan netns "$ns" type ipvlan mode l2
ip -n "$ns" link set me0-lan name eth0
ip -n "$ns" link set lo up
ip -n "$ns" link set eth0 up
ip -n "$ns" -6 addr add "$guest_address/64" dev eth0 nodad
ip -n "$ns" link add me0-out type veth peer name me0-in
ip -n "$ns" link set me0-out up
ip -n "$ns" link set me0-in up
ip netns exec "$ns" tc qdisc add dev me0-in clsact
ip netns exec "$ns" tc filter add dev me0-in ingress protocol ipv6 flower ip_proto udp dst_port 5353 action mirred ingress redirect dev eth0
python3 "$here/matter-lan-relay.py" "$ns" "$parent" "$dimmer" >"$run/relay.log" 2>&1 &
relay=$!
tcpdump -l -nn -i "$parent" 'icmp6' >"$run/parent.log" 2>"$run/parent-error.log" &
cap=$!
ip netns exec "$ns" unshare -m --propagation private bash -eu -c 'run=$1
lower=$2
dimmer=$3
handshake=$4
mount -t overlay overlay -o "lowerdir=$lower,upperdir=$run/upper,workdir=$run/work" "$run/guest"
cd "$run/guest"
mkdir -p out
cp "$run/echo6-me0" C/
printf "%s\n" "eth0 DEV=DEVS:Networks/eth.device UNIT=0 UP" >> System/Network/AROSTCP/db/interfaces
printf "%s\n" "FailAt 21" "Execute SYS:System/Network/AROSTCP/S/startnet" "Wait 6" "C:echo6-me0 eth0 $dimmer >SYS:out/echo6.log" "Run >NIL: C:dnssd -B _matter._tcp >SYS:out/browse.log" "Wait 15" "Shutdown" > S/matter-me0
if [[ -n $handshake ]]; then
    cp "$handshake" C/matter-handshake
    printf "%s\n" "FailAt 21" "Execute SYS:System/Network/AROSTCP/S/startnet" "Wait 6" "C:echo6-me0 eth0 $dimmer >SYS:out/echo6.log" "C:matter-handshake initiate-pase $dimmer >SYS:out/pase.log" "Delete SYS:out/setup-code QUIET" "Shutdown" > S/matter-me0
fi
printf "%s\n" "Run >NIL: Execute S:matter-me0" > S/User-Startup
tcpdump -l -nn -i eth0 '\''icmp6'\'' >"$run/child.log" 2>"$run/child-error.log" &
cap=$!
trap '\''kill "$cap" 2>/dev/null || true; wait "$cap" 2>/dev/null || true'\'' EXIT
timeout 65 xvfb-run -a boot/linux/AROSBootstrap > "$run/boot.log" 2>&1' sh "$run" "$pair/guest" "$dimmer" "$handshake"
cat "$run/upper/out/echo6.log"
grep -q "^PASS " "$run/upper/out/echo6.log"
if [[ -n $handshake ]]; then
    cat "$run/upper/out/pase.log"
    grep -q "^PASS AROS initiated PASE with the external peer$" "$run/upper/out/pase.log"
    exit
fi
grep -q "^Injected " "$run/relay.log"
awk '$1 == "ADD" && $3 == "_matter._tcp" && $5 == 5540 { n++ }
     END { print "AROS Matter browse additions:", n + 0; exit(n == 0) }' "$run/upper/out/browse.log"
