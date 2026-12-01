#!/bin/bash
# m68kbench.sh OUTDIR: one series of the m68k runs, alone on the machine (exclusive lock); every run in OUTDIR/runs.csv
L2=/tmp/claude-1000/-home-jaime-aros-mcp/62a95883-c3a6-4ebf-b75a-959830c98a40/scratchpad/ent2; O=$1; RUN=240; OUTER=300; GLOBAL=6600; LOCK=/home/jaime/.cache/m68kbench.lock
exec 9>"$LOCK"; flock -n 9 || { echo "another series holds $LOCK"; exit 75; }
[ -e "$O/runs.csv" ] && { echo "$O/runs.csv exists"; exit 73; }
mkdir -p "$O"; echo $$ > "$O/pid"; T0=$SECONDS
echo "round,order,variant,pid,start,end,exit,valid,why,datagrams1,datagrams2,core,load_before,load_after" > "$O/runs.csv"
free_(){ [ "$(ps -eo args -ww | awk '/AppRun --log/ && !/awk/' | wc -l)" = 0 ] && ip -br link show aros0 | grep -q NO-CARRIER; }
one(){ local r=$1 i=$2 v=$3 k sys; case $v in *pool) ;; esac; case $v in base|pool17) k=basem;; *) k=npm;; esac; case $v in *17) sys=$L2/m68sys/AROS;; *) sys=/home/jaime/aros-build-b35c-m68k/bin/amiga-m68k/AROS;; esac; local d="$O/r$1-$3" t0 t1 rc pid valid=1 why= d1 d2 core l0 l1
 [ $((SECONDS - T0)) -gt $GLOBAL ] && { echo "$r,$i,$v,,,,,0,global timeout,,,,," >> "$O/runs.csv"; return 1; }
 for w in $(seq 12); do free_ && break; sleep 5; done; free_ || { echo "$r,$i,$v,,$(date +%T),,,0,not free,,,,," >> "$O/runs.csv"; return 0; }
 l0=$(cut -d' ' -f1 /proc/loadavg); t0=$(date +%T)
 ( cd /home/jaime/aros-matter; AMIGA_SYSTEM=$sys AMIGA_TAP_IP=192.168.166.2 AMIGA_RUN_TIMEOUT=$RUN exec timeout $OUTER tools/amiga-run.sh "$d" $L2/bench.script $L2/m/drawmany $L2/m/$k/acore ) >"$O/r$r-$v.txt" 2>&1 9>&- & pid=$!
 wait $pid; rc=$?; t1=$(date +%T); l1=$(cut -d' ' -f1 /proc/loadavg)
 grep -aq 'aros0. open successful' "$d/amiberry.log" || { valid=0; why="aros0 not opened"; }
 grep -aq 'Operation not permitted' "$d/amiberry.log" && { valid=0; why="aros0 refused"; }
 [ -f "$d/out/done.log" ] || { valid=0; why="${why:+$why; }not finished"; }
 d1=$(grep -oE '^[0-9]+' "$d/out/d1.log" 2>/dev/null); d2=$(grep -oE '^[0-9]+' "$d/out/d2.log" 2>/dev/null); core=$(grep -oE 'AROSTCP +[0-9]+' "$d/out/l.log" 2>/dev/null | grep -oE '[0-9]+$')
 [ "$core" = "$(stat -c %s $L2/m/$k/acore)" ] || { valid=0; why="${why:+$why; }core $core"; }
 echo "$r,$i,$v,$pid,$t0,$t1,$rc,$valid,$why,$d1,$d2,$core,$l0,$l1" >> "$O/runs.csv"; sleep 10; }
r=0; for o in "base pool17 nopool17 nopool" "pool17 nopool17 nopool base" "nopool17 nopool base pool17" "nopool base pool17 nopool17" "nopool17 base nopool pool17"; do r=$((r+1)); i=0; for k in $o; do i=$((i+1)); one $r $i $k || break 2; done; done
for k in base pool17 nopool17 nopool; do n=$(awk -F, -v k=$k '$3==k && $8==1' "$O/runs.csv" | wc -l); x=0; while [ $n -lt 5 ] && [ $x -lt 2 ]; do x=$((x+1)); one $((5+x)) 1 $k || break 2; n=$(awk -F, -v k=$k '$3==k && $8==1' "$O/runs.csv" | wc -l); done; done
echo "end $(date +%T) $((SECONDS - T0)) s" > "$O/end"
