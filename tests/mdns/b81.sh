#!/bin/sh
# b81.sh OUTDIR - a browse begun while mdnsd has more instances in its cache
# than a session's queue holds (64): mdnsd gives them as the session reads,
# not all at once - every one comes, and no LOST (B81). The host announces
# 100 instances of _b81test._udp (PTR records, two packets) before AROS
# browses for them (tests/mdns/dnssdtest -browse).
# AROS_HOSTED_IMAGE as for tools/hosted-run.sh; DNSSDTEST: the test binary;
# MDNSD: another mdnsd, run instead of the image's.
set -u
out=$1; mkdir -p "$out"
root=$(cd "$(dirname "$0")/../.." && pwd)
"$root/tools/tap-up.sh" >/dev/null
pre=""
extra=""
[ -n "${MDNSD:-}" ] && { pre="Copy C:mdnsd SYS:System/Network/Services/mdnsd"; extra=$MDNSD; }
cat > "$out/s.script" <<EOS
$pre
Execute SYS:System/Network/AROSTCP/S/startnet
Wait 25
C:dnssdtest -browse _b81test._udp 8 >SYS:out/b81.log
C:dnssdtest -browse _b81test._udp 8 >SYS:out/b81-again.log
EOS
AROS_TAP_IP=192.168.166.2 AROS_RUN_TIMEOUT=90 \
  "$root/tools/hosted-run.sh" "$out/aros" "$out/s.script" "$DNSSDTEST" $extra \
  > "$out/run.txt" 2>&1 & run=$!
# mdnsd is up at about 10 s; the browse begins at about 30 s
sleep 18
a=""; b=""
for i in $(seq 1 75); do a="$a $(printf 'I%02d' $i)"; done
for i in $(seq 76 100); do b="$b $(printf 'I%02d' $i)"; done
python3 "$root/tests/mdns/peerannounce.py" --ptr 192.168.166.1 _b81test._udp $a > "$out/host.log" 2>&1
python3 "$root/tests/mdns/peerannounce.py" --ptr 192.168.166.1 _b81test._udp $b >> "$out/host.log" 2>&1
wait $run
fails=0
for f in b81 b81-again; do
  line=$(cat "$out/aros/out/$f.log" 2>/dev/null)
  case $line in
    *": 100 adds, 0 lost") echo "PASS $f: $line";;
    *) echo "FAIL $f: $line"; fails=$((fails + 1));;
  esac
done
echo "b81: $fails failed"
