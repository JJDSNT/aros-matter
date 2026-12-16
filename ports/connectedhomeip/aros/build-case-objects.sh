#!/bin/bash
set -euo pipefail
if [[ $# != 4 ]]; then
    echo "Usage: bash $0 CONNECTEDHOMEIP APP_COMMON HOSTED_PAIR OUTPUT_DIR" >&2
    exit 2
fi

sdk=$(realpath "$1")
app_common=$(realpath "$2")
pair=$(realpath "$3")
output=$(realpath "$4")
port=$(cd -- "$(dirname -- "$0")" && pwd)
repo=$(cd -- "$port/../../.." && pwd)
if [[ $(git -C "$sdk" rev-parse HEAD) != 3bcdd56ba54fb88b2afb4bfef575014671df7aa7 ]]; then
    echo "Expected connectedhomeip v1.6.1.0 (3bcdd56ba5)" >&2
    exit 1
fi
"$pair/../../tools/disk-check.sh" "$output"
build=$(mktemp -d "$output/case-objects.XXXXXX")
mkdir -p "$build/src/system" "$build/src/protocols/secure_channel" "$build/generated/asn1"
cp "$sdk/src/system/SystemLayerImplSelect."{h,cpp} "$build/src/system/"
cp "$sdk/src/protocols/secure_channel/CASESession.cpp" "$build/src/protocols/secure_channel/"
patch --batch --forward -p1 -d "$build" -i "$port/system-layer.patch"
patch --batch --forward -p1 -d "$build" -i "$port/case-scheduler.patch"
python3 "$sdk/src/lib/asn1/gen_asn1oid.py" --output_file "$build/generated/asn1/ASN1OID.h"

flags=(-std=gnu++17 -DCHIP_HAVE_CONFIG_H=1 -include "$port/ArosSocketHeaders.h"
       -I"$port" -I"$build/src" -I"$app_common" -I"$build/generated"
       -I"$repo/tests/crypto-host/gen" -I"$sdk/src" -I"$sdk/src/include"
       -I"$sdk/third_party/nlio/repo/include" -I"$sdk/third_party/nlassert/repo/include")
"$pair/bin/x86_64-aros-g++" "${flags[@]}" -c "$build/src/protocols/secure_channel/CASESession.cpp" -o "$build/CASESession.o"
"$pair/bin/x86_64-aros-g++" "${flags[@]}" -c "$sdk/src/transport/SessionManager.cpp" -o "$build/SessionManager.o"
echo "$build"
