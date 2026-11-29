#!/bin/bash
# b90listbisect.sh NAME LISTFILE [RUNS] - B90: halves LISTFILE (a list that
# put over the hist disk makes it fail, b90overlay.sh) until one file is
# left: the first half is tried; BAD -> go on in it; GOOD -> the second half
# is tried; BAD -> go on in it; both GOOD -> the failure needs files of both
# halves together: stop and say so. Each try is b90overlay.sh NAME-<step>
# (RUNS boots, default 5, stopping at the first failure). The log, one line
# a step, in tests/stack/out/b90var/NAME.log; the lists in
# tests/stack/out/b90lists/NAME-<step>.lst.
set -u
name=$1; list=$(realpath "$2"); runs=${3:-5}
here=$(cd "$(dirname "$0")" && pwd)
L=$here/out/b90lists; log=$here/out/b90var/$name.log
mkdir -p "$L" "$(dirname "$log")"
cur=$L/$name-0.lst; cp "$list" "$cur"; step=0
echo "$(date '+%F %T') start: $(wc -l < "$cur") files" > "$log"
while [ "$(wc -l < "$cur")" -gt 1 ]; do
  n=$(wc -l < "$cur"); h=$(( (n + 1) / 2 )); step=$((step + 1))
  head -n "$h" "$cur" > "$L/$name-${step}a.lst"
  tail -n +"$((h + 1))" "$cur" > "$L/$name-${step}b.lst"
  if ! "$here/b90overlay.sh" "$name-${step}a" "$L/$name-${step}a.lst" "$runs" > /dev/null 2>&1; then
    echo "$(date '+%F %T') step $step: first half ($h of $n) BAD" >> "$log"; cur=$L/$name-${step}a.lst
  elif ! "$here/b90overlay.sh" "$name-${step}b" "$L/$name-${step}b.lst" "$runs" > /dev/null 2>&1; then
    echo "$(date '+%F %T') step $step: first half ($h) GOOD, second half ($((n - h))) BAD" >> "$log"; cur=$L/$name-${step}b.lst
  else
    echo "$(date '+%F %T') step $step: both halves GOOD ($h + $((n - h))): the failure needs files of both together; last BAD list $cur" >> "$log"
    exit 2
  fi
done
echo "$(date '+%F %T') FOUND: $(cat "$cur")" >> "$log"
cat "$log"
