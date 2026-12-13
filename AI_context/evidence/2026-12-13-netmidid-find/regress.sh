#!/bin/bash
# regress.sh TAG IMAGE - mDNS/netmidid regression on one hosted image
T=$1; IMG=$2; S=/tmp/claude-1000/s/147476251316/scratchpad/mdns; P=$S/progs/hosted; O=$S/$T
cd /home/jaime/aros-matter/tests/mdns
export AROS_HOSTED_IMAGE=$IMG
mkdir -p $O
printf 'SYS:Developer/Debug/Tests/dnssd/dnssdtexttest >SYS:out/text.txt\n' > $S/text.script
/home/jaime/aros-matter/tools/hosted-run.sh $O/text $S/text.script > $O/text.run 2>&1; echo "== text: $(tail -3 $O/text/out/text.txt 2>/dev/null | tr '\n' ' ')"
DNSSDTEST=$P/dnssdtest ./dnssd.sh $O/dnssd > $O/dnssd.txt 2>&1; echo "== dnssd: $(tail -2 $O/dnssd.txt | tr '\n' ' ')"
DNSSD_GONE=$P/dnssd_gone ./dnssd_gone.sh $O/gone > $O/gone.txt 2>&1; echo "== gone: $(tail -2 $O/gone.txt | tr '\n' ' ')"
TWO=1 ./interop.sh $O/interop > $O/interop.txt 2>&1; echo "== interop: $(tail -2 $O/interop.txt | tr '\n' ' ')"
sh ./netmidid.sh $O/netmidid > $O/netmidid.txt 2>&1; echo "== netmidid: $(grep -c PASS $O/netmidid.txt) PASS $(grep -c FAIL $O/netmidid.txt) FAIL"
RESOLVTEST=$P/resolvtest ./netmidid_peers.sh $O/peers > $O/peers.txt 2>&1; echo "== peers: $(grep -c PASS $O/peers.txt) PASS $(grep -c FAIL $O/peers.txt) FAIL"
sh ./follow.sh $O/follow > $O/follow.txt 2>&1; echo "== follow: $(grep -c PASS $O/follow.txt) PASS $(grep -c FAIL $O/follow.txt) FAIL"
sh ./tools.sh $O/tools > $O/tools.txt 2>&1; echo "== tools: $(grep -c PASS $O/tools.txt) PASS $(grep -c FAIL $O/tools.txt) FAIL"
