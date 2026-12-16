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
mkdir -p "$build/src/system" "$build/src/inet" "$build/config/inet"
cp "$sdk/src/system/SystemLayerImplSelect."{h,cpp} "$build/src/system/"
cp "$sdk/src/inet/UDPEndPointImplSockets.cpp" "$build/src/inet/"
patch --batch --forward -p1 -d "$build" -i "$port/system-layer.patch"
patch --batch --forward -p1 -d "$build" -i "$port/udp-endpoint.patch"
# This test exercises IPv6. The production IPv4 interface iterator is pending.
sed 's/^#define INET_CONFIG_ENABLE_IPV4 1$/#define INET_CONFIG_ENABLE_IPV4 0/' \
    "$repo/tests/crypto-host/gen/inet/InetBuildConfig.h" >"$build/config/inet/InetBuildConfig.h"

flags=(-std=gnu++17 -DCHIP_HAVE_CONFIG_H=1 '-DINET_UDP_END_POINT_IMPL_CONFIG_FILE=<inet/UDPEndPointImplSockets.h>'
       -I"$port" -I"$build/config" -include "$port/ArosSocketHeaders.h"
       -I"$repo/tests/crypto-host/gen" -I"$build/src" -I"$sdk/src" -I"$sdk/src/include"
       -I"$sdk/third_party/nlio/repo/include" -I"$sdk/third_party/nlassert/repo/include")
"$pair/bin/x86_64-aros-g++" "${flags[@]}" -o "$build/matter-system-layer" \
    "$repo/tests/ipv6/matter-system-layer.cpp" "$build/src/system/SystemLayerImplSelect.cpp" \
    "$repo/tests/ipv6/matter-udp-endpoint.cpp" "$build/src/inet/UDPEndPointImplSockets.cpp" \
    "$sdk/src/inet/UDPEndPoint.cpp" "$sdk/src/inet/IPAddress.cpp" "$sdk/src/inet/InetError.cpp" "$sdk/src/inet/IPPacketInfo.cpp" \
    "$sdk/src/system/SystemPacketBuffer.cpp" "$sdk/src/lib/support/CHIPMem.cpp" "$sdk/src/lib/support/CHIPMem-Malloc.cpp" \
    "$sdk/src/system/SystemClock.cpp" "$sdk/src/system/SystemLayer.cpp" "$sdk/src/system/SystemTimer.cpp" "$sdk/src/system/SystemError.cpp" \
    "$sdk/src/system/SystemMutex.cpp" \
    "$sdk/src/lib/support/Pool.cpp" "$sdk/src/lib/core/ErrorStr.cpp" "$sdk/src/lib/support/TimeUtils.cpp" \
    "$sdk/src/lib/support/logging/TextOnlyLogging.cpp" "$repo/tests/crypto-host/host-glue/LoggingHost.cpp" \
    "$port/SocketContext.cpp" "$port/TaskWakeup.cpp" "$port/TaskWorkQueue.cpp" "$port/InterfaceSnapshot.cpp" \
    "$port/InetInterfaceName.cpp" "$port/PlatformEventSupport.cpp" -lpthread
echo "$build/matter-system-layer"
