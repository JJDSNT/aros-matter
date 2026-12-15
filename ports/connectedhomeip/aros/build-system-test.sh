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
build=$(mktemp -d "$output/system-layer.XXXXXX")
mkdir -p "$build/src/system"
cp "$sdk/src/system/SystemLayerImplSelect."{h,cpp} "$build/src/system/"
patch --batch --forward -p1 -d "$build" -i "$port/system-layer.patch"

flags=(-std=gnu++17 -DCHIP_HAVE_CONFIG_H=1 -I"$port"
       -I"$repo/tests/crypto-host/gen" -I"$build/src" -I"$sdk/src" -I"$sdk/src/include"
       -I"$sdk/third_party/nlio/repo/include" -I"$sdk/third_party/nlassert/repo/include")
"$pair/bin/x86_64-aros-g++" "${flags[@]}" -o "$build/matter-system-layer" \
    "$repo/tests/ipv6/matter-system-layer.cpp" "$build/src/system/SystemLayerImplSelect.cpp" \
    "$sdk/src/system/SystemClock.cpp" "$sdk/src/system/SystemTimer.cpp" "$sdk/src/system/SystemError.cpp" \
    "$sdk/src/lib/support/Pool.cpp" "$sdk/src/lib/core/ErrorStr.cpp" "$sdk/src/lib/support/TimeUtils.cpp" \
    "$sdk/src/lib/support/logging/TextOnlyLogging.cpp" "$repo/tests/crypto-host/host-glue/LoggingHost.cpp" \
    "$port/SocketContext.cpp" "$port/TaskWakeup.cpp" -lpthread
echo "$build/matter-system-layer"
