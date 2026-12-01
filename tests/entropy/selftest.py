#!/usr/bin/env python3
"""minent.py on sources whose entropy is known."""
import os, random, minent
r = random.Random(1)
def least(s): return min(v for v in minent.estimate(s).values() if v is not None)
def check(name, s, lo, hi):
    v = least(s); print('%-34s %.3f  [%.2f, %.2f] %s' % (name, v, lo, hi, 'ok' if lo <= v <= hi else 'FAILED')); return lo <= v <= hi
N = 400000
ok = [check('uniform bytes (8)', list(os.urandom(N)), 7.0, 8.0),
      check('constant (0)', [7] * N, 0, 0.01),
      check('counter (0)', [i & 255 for i in range(N)], 0, 0.01),
      check('one value half of the time (1)', [0 if r.random() < .5 else r.randrange(1, 256) for _ in range(N)], 0.9, 1.0),
      check('4 values even (2)', [r.randrange(4) for _ in range(N)], 1.9, 2.0),
      check('sticky bit, 0.9 (0.152)', (lambda l: [l.append(l[-1] if r.random() < .9 else 1 - l[-1]) or l[-1] for _ in range(N)])([0]), 0.12, 0.16)]
raise SystemExit(0 if all(ok) else 1)
