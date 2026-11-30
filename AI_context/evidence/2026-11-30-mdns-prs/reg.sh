# reg.sh IMAGE-NAME TEST... 
S=/tmp/claude-1000/-home-jaime-aros-mcp/cc473a9f-6a9c-4896-bdb0-59d1957877c9/scratchpad/pr
k=$1; shift; cd /home/jaime/aros-matter/tests/mdns
export AROS_HOSTED_IMAGE=$S/img-$k T=$S/tbin/hosted
export NETMIDID=$AROS_HOSTED_IMAGE/System/Network/Services/netmidid
export DNSSDTEST=$T/dnssdtest RESOLVTEST=$T/resolvtest MEMSVC=$T/memsvc SCOPEREG=$T/scopereg DNSSD_GONE=$T/dnssd_gone REXXHOST=/home/jaime/aros-matter/tests/mdns/out/tbin-2307/hosted/rexxhost
for t in "$@"; do
  n=${t%%:*} a=${t#*:}; [ "$a" = "$t" ] && a=""
  case $n in samesegment) export SERVICES=$a; a="";; esac
  timeout -k 5 260 sh $n.sh $S/o/$k-$n$a $a > $S/r-$k-$n${SERVICES:-}$a.txt 2>&1; rc=$?
  echo "$k $n$a${SERVICES:+ services $SERVICES} rc $rc pass $(grep -hcE '^ *(PASS|ok)' $S/r-$k-$n${SERVICES:-}$a.txt) fail $(grep -hE '^ *FAIL' $S/r-$k-$n${SERVICES:-}$a.txt | wc -l) | $(tail -1 $S/r-$k-$n${SERVICES:-}$a.txt | cut -c1-90)" >> $S/reg-$k.txt
  unset SERVICES
done
echo end >> $S/reg-$k.txt
