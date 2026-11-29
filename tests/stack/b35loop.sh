#!/bin/bash
# b35loop.sh OUTDIR [v4|v6] [SERVICES] [RUNS] - B35's minimal case on the
# emulated Amiga (tools/amiga-run.sh: A3000, 68030, A2065 on aros0,
# 192.168.166.2): startnet with the stack's services, then 10 times an
# address added to eth0 and removed, a second apart - IPv4 192.0.2.211/24
# (v4, default) or IPv6 2001:db8:4d54:35::1/64 (v6) - then 10 s, then a
# file SYS:out/alive. SERVICES: "all" (default), "none", or the names in
# services.d to keep, comma separated (dhcp,envoyfs,firewall,mdns,netmidi,
# sshd,timesync): the others are deleted before startnet. RUNS (default 5)
# boots, one at a time, each in OUTDIR/run-N, with the serial output
# (AMIGA_SERIAL). Each run is
#   FINISHED  alive written
#   DIED      not written, and an alert or reboot in the serial output
#   HUNG      not written, nothing in the serial output
# and the alert lines of a DIED one are printed. AMIGA_SYSTEM / AMIGA_ROM /
# AMIGA_EXTROM as for amiga-run.sh; B35_NONET=1: no startnet, no loop - only
# the boot and the same wait (B90 control); B35_TIMEOUT seconds a boot may take
# (default 480: each alias waits for its conflict detection); B35_SETTLE
# seconds between startnet and the loop (default 8, as 2026-11-15: the
# loop starts while the services still start; with 20 none died). 2026-11-15 on master eb6ffb328a: with
# every service about 3 in 5 died; with none, 5 in 5 finished.
set -u
out=$1; fam=${2:-v4}; svc=${3:-all}; runs=${4:-5}
mkdir -p "$out"
root=$(cd "$(dirname "$0")/../.." && pwd)
"$root/tools/tap-up.sh" 0 >/dev/null
case $fam in
  v4) add="C:ifconfig eth0 192.0.2.211 netmask 255.255.255.0 alias"
      del="C:ifconfig eth0 192.0.2.211 -alias" ;;
  v6) add="C:ifconfig eth0 inet6 2001:db8:4d54:35::1 prefixlen 64 alias"
      del="C:ifconfig eth0 inet6 2001:db8:4d54:35::1 -alias" ;;
  *) echo "v4 or v6" >&2; exit 2 ;;
esac
db=SYS:System/Network/AROSTCP/db/services.d
{
  case $svc in
    all) ;;
    none) echo "Delete $db/#? QUIET" ;;
    *) for s in dhcp envoyfs firewall mdns netmidi sshd timesync; do
         case ",$svc," in *",$s,"*) ;; *) echo "Delete $db/$s QUIET" ;; esac
       done ;;
  esac
  if [ -n "${B35_NONET:-}" ]; then
    # B90 control: the same boot and the same time, no network at all
    echo "Wait $((${B35_SETTLE:-8} + 40))"
    echo "Echo >SYS:out/alive ok"
  else
  echo "Execute SYS:System/Network/AROSTCP/S/startnet"
  echo "Wait ${B35_SETTLE:-8}"
  for i in 1 2 3 4 5 6 7 8 9 10; do echo "$add"; echo "Wait 1"; echo "$del"; echo "Wait 1"; done
  echo "Wait 10"
  echo "Echo >SYS:out/alive ok"
  fi
} > "$out/s.script"
fin=0; died=0; hung=0
for n in $(seq 1 "$runs"); do
  d="$out/run-$n"; rm -rf "$d"; mkdir -p "$d"
  AMIGA_TAP_IP=192.168.166.2 AMIGA_SERIAL="$d/serial.txt" AMIGA_RUN_TIMEOUT=${B35_TIMEOUT:-480} \
    "$root/tools/amiga-run.sh" "$d/aros" "$out/s.script" > "$d/run.txt" 2>&1
  if [ -f "$d/aros/out/alive" ]; then
    echo "run $n: FINISHED"; fin=$((fin + 1))
  elif grep -qiE "alert|guru|AN_|reboot|exception|corrupt|Software Failure|BAD handler" "$d/serial.txt" 2>/dev/null; then
    echo "run $n: DIED"; died=$((died + 1))
    if grep -qE "SetPointerPos|0x00E36E56|BAD handler port|AddTail|input.device" "$d/serial.txt"; then echo "    B90 signature"; else echo "    OTHER failure (not the B90 signature)"; fi
    grep -iE "alert|guru|AN_|reboot|exception|corrupt|Software Failure|BAD handler|Task :|Error:|PC  " "$d/serial.txt" | head -6 | sed 's/^/    /'
  else
    echo "run $n: HUNG"; hung=$((hung + 1))
  fi
  # B35_STOPFAIL=1: stop at the first run that did not finish (a bisect step)
  if [ -n "${B35_STOPFAIL:-}" ] && [ ! -f "$d/aros/out/alive" ]; then break; fi
done
echo "b35loop $fam services=$svc: $fin finished, $died died, $hung hung of $runs"
