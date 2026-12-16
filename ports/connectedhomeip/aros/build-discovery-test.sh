#!/bin/bash
set -euo pipefail
if [[ $# != 3 ]]; then
    echo "Usage: bash $0 CONNECTEDHOMEIP HOSTED_PAIR OUTPUT_DIR" >&2
    exit 2
fi

sdk=$(realpath "$1")
pair=$(realpath "$2")
output=$(realpath "$3")
port=$(cd -- "$(dirname -- "$0")" && pwd)
repo=$(cd -- "$port/../../.." && pwd)
if [[ $(git -C "$sdk" rev-parse HEAD) != 3bcdd56ba54fb88b2afb4bfef575014671df7aa7 ]]; then
    echo "Expected connectedhomeip v1.6.1.0 (3bcdd56ba5)" >&2
    exit 1
fi
"$pair/../../tools/disk-check.sh" "$output"
build=$(mktemp -d "$output/discovery.XXXXXX")
"$pair/bin/x86_64-aros-g++" -std=gnu++17 -DCHIP_HAVE_CONFIG_H=1 -DCHIP_DEVICE_CONFIG_MAX_DISCOVERED_IP_ADDRESSES=5 \
    -I"$port" -include "$port/ArosSocketHeaders.h" -I"$repo/tests/crypto-host/gen" -I"$sdk/src" -I"$sdk/src/include" \
    -I"$sdk/third_party/nlio/repo/include" -I"$sdk/third_party/nlassert/repo/include" \
    "$repo/tests/ipv6/matter-discovery.cpp" "$port/"{MatterDiscovery,SocketContext}.cpp \
    "$sdk/src/lib/dnssd/TxtFields.cpp" "$sdk/src/lib/support/BytesToHex.cpp" "$sdk/src/inet/IPAddress.cpp" \
    "$sdk/src/lib/support/logging/TextOnlyLogging.cpp" "$repo/tests/crypto-host/host-glue/LoggingHost.cpp" \
    -o "$build/test-matter-discovery"
echo "$build/test-matter-discovery"
