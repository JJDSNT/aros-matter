#!/bin/bash
set -euo pipefail
if [[ $# != 3 && $# != 4 ]]; then
    echo "Usage: bash $0 CONNECTEDHOMEIP HOSTED_PAIR EXISTING_OUTPUT_DIR [PHASE_TEST_BINARY]" >&2
    exit 2
fi

sdk=$(realpath "$1")
pair=$(realpath "$2")
output=$(realpath "$3")
here=$(cd -- "$(dirname -- "$0")" && pwd)
repo=$(cd -- "$here/../.." && pwd)
port=$repo/ports/connectedhomeip/aros
if [[ $(git -C "$sdk" rev-parse HEAD) != 3bcdd56ba54fb88b2afb4bfef575014671df7aa7 ]]; then
    echo "Expected connectedhomeip v1.6.1.0 (3bcdd56ba5)" >&2
    exit 1
fi
"$pair/../../tools/disk-check.sh" "$output"
run=$(mktemp -d "$output/storage-boot.XXXXXX")
echo "Evidence directory: $run"
mkdir "$run"/{upper,work,guest}
if [[ $# == 4 ]]; then
    cp "$(realpath "$4")" "$run/matter-storage"
else
    "$pair/bin/x86_64-aros-g++" -std=gnu++17 -Wall -Wextra -Werror -DCHIP_HAVE_CONFIG_H=1 \
        -I"$port" -I"$repo/tests/crypto-host/gen" -I"$sdk/src" -I"$sdk/src/include" \
        -I"$sdk/third_party/nlio/repo/include" -I"$sdk/third_party/nlassert/repo/include" \
        "$port/FileStorage.cpp" "$here/main.cpp" -o "$run/matter-storage"
fi

unshare -rm -- bash -euo pipefail -s -- "$run" "$pair/guest" <<'INNER'
run=$1
lower=$2
mount -t overlay overlay -o "lowerdir=$lower,upperdir=$run/upper,workdir=$run/work" "$run/guest"
cd "$run/guest"
mkdir -p -m 700 out/store
cp "$run/matter-storage" C/matter-storage
printf '%s\n' 'Run >NIL: Execute S:matter-me1' >S/User-Startup
for phase in write read deleted; do
    printf '%s\n' 'FailAt 21' \
        "C:matter-storage $phase SYS:out/store >SYS:out/$phase.log" 'Shutdown' >S/matter-me1
    timeout 45 xvfb-run -a boot/linux/AROSBootstrap >"$run/$phase.boot.log" 2>&1
    cat "out/$phase.log"
    grep -q "^PASS Matter storage phase $phase$" "out/$phase.log"
done
INNER
