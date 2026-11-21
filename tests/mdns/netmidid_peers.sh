#!/bin/sh
# netmidid_peers.sh OUTDIR - netmidid's peers by instance (B58), on hosted
# AROS with two links (taps aros0 and aros1); the host announces with
# tests/mdns/peerannounce.py, again every 4 s while an instance is there
# (it answers no question: after an mdnsd restart the announcements are
# what finds it again):
#   A. "TwoLinks" (_apple-midi._udp) on both links - checked first:
#      dnssd -L on AROS has both addresses; its goodbye on aros1, then on
#      aros0: told gone once, when it leaves the second link, not when it
#      leaves the first while still reachable on the other;
#   B. Many01..Many20 on aros0, more than the 16 peers followed; then the
#      goodbyes of Many01..Many08: every one is found, those past the
#      followed once there is room;
#   C. mdnsd is stopped (resolvtest -k mdns) and started again; "Restart"
#      says goodbye meanwhile: told gone, not found again; Many20, still
#      announced, is found again;
#   D. then 75 instances in one packet (PTR records alone), more events at
#      once than a session's queue keeps (64): mdnsd drops them (LOST);
#      "Lost1"'s goodbye is in the same packet, its REMOVE among those
#      dropped: it must be told gone all the same. The 75 say goodbye a
#      second later, in one packet too: a browse begun again with more than
#      64 instances in mdnsd's cache would overflow the queue again and
#      again (B81).
#   E. then 75 more in one packet, that stay: a browse begun again after
#      that LOST overflows the queue again (B81); the find begins again once
#      only, keeps what it has, and goes on: "After1", there since B, says
#      goodbye 5 s later and is told gone.
# netmidid says "advertised by the system mDNS service" again once mdnsd is
# back: what comes before that line is before the restart.
# Prints PASS/FAIL per check. AROS_HOSTED_IMAGE as for tools/hosted-run.sh;
# RESOLVTEST: tests/mdns/resolvtest built for hosted (build-tests.sh).
# NETMIDID: another netmidid binary, run instead of the image's (from C:).
set -u
out=$1; mkdir -p "$out"
root=$(cd "$(dirname "$0")/../.." && pwd)
"$root/tools/tap-up.sh" >/dev/null
"$root/tools/tap-up.sh" 1 >/dev/null
resolvtest=${RESOLVTEST:?built by tests/mdns/build-tests.sh}
netmidid=SYS:System/Network/Services/netmidid
extra=""
[ -n "${NETMIDID:-}" ] && { netmidid=C:netmidid; extra=$NETMIDID; }
cat > "$out/NetMIDI" <<EOC
session_name=AROS MIDI
local_port=5004
EOC
# AROS: netmidid from about 15 s; dnssd -L at about 37 s; mdnsd stopped at
# about 110 s and started again at about 140 s. The host: TwoLinks alone
# first (A), so that it is not hidden by the peers netmidid has no room for,
# then the others (B), the restart (C) and the burst (D), last because a
# LOST begins the searches again, which would find B's instances anew.
cat > "$out/s.script" <<EOS
Copy SYS:C/NetMIDI ENV:NetMIDI
Echo >ENV:netmidid.log "SYS:out/netmidid.log" NOLINE
Execute SYS:System/Network/AROSTCP/S/startnet
Wait 10
Run >NIL: $netmidid
Wait 22
C:dnssd -L TwoLinks _apple-midi._udp >SYS:out/twolinks.log
Wait 70
C:resolvtest -k mdns >SYS:out/kill.log
Wait 30
Run >NIL: SYS:System/Network/Services/mdnsd
Wait 90
EOS
ann="$out/announced"; rm -rf "$ann"; mkdir -p "$ann/0" "$ann/1"
announce() {    # announce LINK TTL NAME...
  link=$1; ttl=$2; shift 2
  echo "$(date +%s.%N | cut -c1-14) link $link ttl $ttl: $*" >> "$out/host.log"
  python3 "$root/tests/mdns/peerannounce.py" "192.168.$((166 + link)).1" "$ttl" \
    _apple-midi._udp peerhost "192.168.$((166 + link)).1" 5004 "$@" > /dev/null 2>&1
}
# the announcements again and the goodbyes take turns (a lock): no name is
# announced again after its goodbye
there() {       # there LINK NAME...: announced, and again every 4 s
  link=$1; shift
  ( flock 9
    for n in "$@"; do : > "$ann/$link/$n"; done
    announce "$link" 4500 "$@" ) 9> "$out/ann.lock"
}
gone() {        # gone LINK NAME...: not announced any more, its goodbye
  link=$1; shift
  ( flock 9
    for n in "$@"; do rm -f "$ann/$link/$n"; done
    announce "$link" 0 "$@" ) 9> "$out/ann.lock"
}
many=""; for i in $(seq 1 20); do many="$many $(printf 'Many%02d' $i)"; done
few=""; for i in $(seq 1 8); do few="$few $(printf 'Many%02d' $i)"; done
burst=""; for i in $(seq 1 75); do burst="$burst $(printf 'B%02d' $i)"; done
byes=""; for b in $burst; do byes="$byes $b:0"; done
stay=""; for i in $(seq 1 75); do stay="$stay $(printf 'P%02d' $i)"; done
AROS_TAP_IP=192.168.166.2 AROS_TAP2_IP=192.168.167.2 AROS_RUN_TIMEOUT=270 \
  "$root/tools/hosted-run.sh" "$out/aros" "$out/s.script" "$out/NetMIDI" "$resolvtest" $extra \
  > "$out/run.txt" 2>&1 & run=$!
( while kill -0 $run 2>/dev/null; do
    sleep 4
    ( flock 9
      for link in 0 1; do
        names=$(ls "$ann/$link")
        [ -n "$names" ] && announce "$link" 4500 $names
      done ) 9> "$out/ann.lock"
  done ) & again=$!
sleep 25
there 0 TwoLinks
there 1 TwoLinks
sleep 20
gone 1 TwoLinks
sleep 10
gone 0 TwoLinks
sleep 5
there 0 Restart Lost1 After1 $many
sleep 12
gone 0 $few
sleep 48
gone 0 Restart
sleep 45
( flock 9
  rm -f "$ann/0/Lost1"
  python3 "$root/tests/mdns/peerannounce.py" --ptr 192.168.166.1 _apple-midi._udp \
    $burst Lost1:0 >> "$out/host.log" 2>&1
  sleep 1
  python3 "$root/tests/mdns/peerannounce.py" --ptr 192.168.166.1 _apple-midi._udp \
    $byes >> "$out/host.log" 2>&1 ) 9> "$out/ann.lock"
sleep 15
python3 "$root/tests/mdns/peerannounce.py" --ptr 192.168.166.1 _apple-midi._udp \
  $stay >> "$out/host.log" 2>&1
sleep 5
gone 0 After1
wait $run
kill $again 2>/dev/null

log=$out/aros/out/netmidid.log
fails=0
pass() { echo "PASS $1"; }
fail() { echo "FAIL $1"; fails=$((fails + 1)); }
grep -q 'address 192.168.166.1' "$out/aros/out/twolinks.log" &&
  grep -q 'address 192.168.167.1' "$out/aros/out/twolinks.log" &&
  pass "AROS sees TwoLinks on both links" || fail "AROS did not see TwoLinks on both links (set-up)"
n=$(grep -c 'session "TwoLinks" is gone' "$log" 2>/dev/null)
[ "$n" = 1 ] && pass "TwoLinks gone once, when it left both links" || fail "TwoLinks gone $n times"
# the restart: the second "advertised" line
cut=$(grep -n 'advertised by the system mDNS service' "$log" | sed -n 2p | cut -d: -f1)
[ -n "$cut" ] || cut=$(($(wc -l < "$log") + 1))
head -n $((cut - 1)) "$log" > "$out/before.log"
tail -n +"$cut" "$log" > "$out/after.log"
missing=""
for i in $(seq 9 20); do
  grep -q "session \"$(printf 'Many%02d' $i)\" found at" "$out/before.log" ||
    missing="$missing $(printf 'Many%02d' $i)"
done
[ -z "$missing" ] && pass "Many09..Many20 all found (before the restart)" || fail "never found:$missing"
grep -q 'session "Restart" is gone' "$log" && pass "Restart told gone" || fail "Restart never told gone"
last=$(grep 'session "Restart"' "$log" | tail -1)
case $last in *"is gone"*) pass "Restart not found again";; *) fail "Restart last: $last";; esac
grep -q 'session "Many20" found at' "$out/after.log" && pass "Many20 found again after the restart" ||
  fail "Many20 not found again after the restart"
grep -q 'session "Lost1" found at' "$out/after.log" && pass "Lost1 found (after the restart)" ||
  fail "Lost1 not found after the restart"
grep -q 'session "Lost1" is gone' "$out/after.log" && pass "Lost1 told gone, its REMOVE dropped" ||
  fail "Lost1 never told gone"
grep -q 'session "After1" is gone' "$out/after.log" &&
  pass "After1 told gone after a burst that stays (no LOST round and round)" ||
  fail "After1 never told gone after the burst that stays"
echo "netmidid_peers: $fails failed"
