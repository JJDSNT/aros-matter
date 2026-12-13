#!/bin/bash
T=$1; IMG=$2; S=/tmp/claude-1000/s/147476251316/scratchpad/mdns; P=$S/progs/hosted; O=$S/$T; shift 2
cd /home/jaime/aros-matter/tests/mdns; export AROS_HOSTED_IMAGE=$IMG; mkdir -p $O
for t in "$@"; do
 case $t in
  netmidid) sh ./netmidid.sh $O/netmidid > $O/netmidid.txt 2>&1 ;;
  follow) sh ./follow.sh $O/follow > $O/follow.txt 2>&1 ;;
  tools) sh ./tools.sh $O/tools > $O/tools.txt 2>&1 ;;
  peers) RESOLVTEST=$P/resolvtest sh ./netmidid_peers.sh $O/peers > $O/peers.txt 2>&1 ;;
  dnssd) DNSSDTEST=$P/dnssdtest sh ./dnssd.sh $O/dnssd > $O/dnssd.txt 2>&1 ;;
 esac
 echo "== $t: PASS $(grep -c PASS $O/$t.txt) FAIL $(grep -c FAIL $O/$t.txt) | $(tail -1 $O/$t.txt)"
done
