#!/usr/bin/env python3
"""
stack-chain.py OBJDUMP DIR [ROOT...]

The deepest chain of direct calls from each ROOT (default: main), adding up
the frames gcc's -fstack-usage wrote (DIR/*.su) along it, the calls read from
OBJDUMP -dr of DIR/*.o. Prints each root's chain, deepest first, and its sum.

Direct calls only: calls through a pointer (jsr (aN)) and to the system
(jsr -N(a6)) are not followed - they add to the sum, they do not shrink it.
A call to itself or back up the chain is not followed again.
Made for m68k objects (bsr/jsr/jbsr); B79, the stack of mdnsd.
"""
import glob, os, re, subprocess, sys

objdump, d = sys.argv[1], sys.argv[2]
roots = sys.argv[3:] or ["main"]

frame = {}
for su in glob.glob(os.path.join(d, "*.su")):
    for line in open(su):
        # file.c:LINE:COL:function<TAB>bytes<TAB>static|dynamic[,bounded]
        parts = line.rstrip("\n").split("\t")
        if len(parts) >= 2:
            name = parts[0].rsplit(":", 1)[-1]
            frame[name] = max(frame.get(name, 0), int(parts[1]))

calls = {}
fn_re = re.compile(r"^[0-9a-f]+ <([^>]+)>:$")
call_re = re.compile(r"\s(j?bsr|jsr)(\.[bwls])?\s+(.*)$")
target_re = re.compile(r"<([^>+]+)(\+0x[0-9a-f]+)?>")
reloc_re = re.compile(r"R_68K_\w+\s+(\S+)$")
for o in glob.glob(os.path.join(d, "*.o")):
    out = subprocess.run([objdump, "-dr", o], capture_output=True, text=True).stdout
    cur, pending = None, False
    for line in out.splitlines():
        m = fn_re.match(line)
        if m:
            cur = m.group(1)
            calls.setdefault(cur, set())
            continue
        if cur is None:
            continue
        m = reloc_re.search(line)
        if m and pending:
            sym = m.group(1).split("+")[0].split("-")[0]
            if not sym.startswith("."):
                calls[cur].add(sym)
            pending = False
            continue
        m = call_re.search(line)
        if m:
            arg = m.group(3)
            pending = False
            if "(a6)" in arg or re.search(r"\(a[0-7]\)", arg):
                continue
            t = target_re.search(arg)
            if t and not t.group(1).startswith("."):
                if t.group(1) != cur or t.group(2) is None:
                    calls[cur].add(t.group(1))
            pending = True     # a relocation on the next line names it

memo = {}


def deepest(fn, path):
    if fn in path:
        return 0, []
    if fn in memo:
        return memo[fn]
    best, chain = 0, []
    for c in calls.get(fn, ()):
        if c == fn or c not in frame:
            continue
        s, ch = deepest(c, path | {fn})
        if s > best:
            best, chain = s, ch
    r = (frame.get(fn, 0) + best, [fn] + chain)
    memo[fn] = r
    return r


for root in roots:
    s, chain = deepest(root, frozenset())
    print("%s: %d bytes" % (root, s))
    for fn in chain:
        print("  %6d  %s" % (frame.get(fn, 0), fn))
