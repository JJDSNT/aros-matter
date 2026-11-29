#!/usr/bin/env python3
"""b90trace.py TRACE - checks a B90 trace (repro/b90-trace.patch lines, B90T
marks of b90ptr): a POS or SHAPE old= naming a pointer freed and not made
again is a use after free; a pointer made after the start mark and never
freed is reported as kept (the default pointers and the screens' may stay).
Exit 1 if a use after free is found."""
import re, sys
live, freed, made, step, bad = {}, set(), {}, "boot", 0
for line in open(sys.argv[1], errors="replace"):
    line = line.strip()
    if line.startswith("B90T "):
        step = line[5:]; print("--", step); continue
    m = re.match(r"B90 (\w+) (.*)", line)
    if not m: continue
    kind, rest = m.groups(); f = dict(re.findall(r"(\w+)=(\w+)", rest))
    p = f.get("p")
    if kind == "NEW":
        freed.discard(p); live[p] = 1; made[p] = step
    elif kind == "GET": live[p] = int(f["r"])
    elif kind == "REL": live[p] = int(f["r"])
    elif kind == "FREE":
        freed.add(p); live.pop(p, None); print("   FREE", p)
    elif kind == "POS" and p in freed:
        bad += 1; print("   USE AFTER FREE: monitor %s writes into freed %s" % (f["m"], p))
    elif kind == "SHAPE" and "old" in f:
        ok = "" if f["old"] not in freed else "  <- old pointer already FREED"
        print("   SHAPE old=%s new=%s%s" % (f["old"], f["new"], ok))
        if ok: bad += 1
    elif kind == "SHAPE": print("   SHAPE res=%s" % f["res"])
print("== kept at the end:", ", ".join("%s r=%s (made at %s)" % (p, r, made.get(p, "?")) for p, r in live.items()) or "none")
print("== uses after free:", bad)
sys.exit(1 if bad else 0)
