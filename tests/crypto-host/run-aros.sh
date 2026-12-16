#!/bin/bash
# Run a GoogleTest binary in a fresh hosted AROS overlay.
set -euo pipefail
if [[ $# != 3 ]]; then
    echo "Usage: bash $0 TEST_BINARY HOSTED_PAIR EXISTING_OUTPUT_DIR" >&2
    exit 2
fi

binary=$(realpath "$1")
pair=$(realpath "$2")
output=$(realpath "$3")
"$pair/../../tools/disk-check.sh" "$output"
run=$(mktemp -d "$output/crypto-suite.XXXXXX")
echo "Evidence directory: $run"
mkdir "$run"/{upper,work,guest}

unshare -rm -- bash -euo pipefail -s -- "$run" "$pair/guest" "$binary" <<'INNER'
run=$1
lower=$2
binary=$3
mount -t overlay overlay -o "lowerdir=$lower,upperdir=$run/upper,workdir=$run/work" "$run/guest"
cd "$run/guest"
mkdir -p out
cp "$binary" C/matter-suite
printf '%s\n' 'FailAt 21' 'Execute SYS:System/Network/AROSTCP/S/startnet' 'Wait 3' \
    'C:matter-suite --gtest_color=no >SYS:out/suite.log' 'Shutdown' >S/matter-me1
printf '%s\n' 'Run >NIL: Execute S:matter-me1' >S/User-Startup
timeout 60 xvfb-run -a boot/linux/AROSBootstrap >"$run/boot.log" 2>&1
INNER

log=$run/upper/out/suite.log
cat "$log"
grep -Eq '^\[  PASSED  \] [1-9][0-9]* tests?\.$' "$log"
! grep -q '^\[  FAILED  \]' "$log"
