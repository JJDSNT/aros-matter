#!/usr/bin/env python3
"""minent.py FILE [--event WORDS OFFSET] - quick min-entropy bounds of raw samples, bits a sample.

Most common value (SP 800-90B 6.3.1, 99% upper bound), the same on the first differences and
given the previous sample (first-order), and the repetition and adaptive proportion health
tests (4.4) at H. The least is an UPPER bound of the source's entropy: no test shows that
there is entropy (a counter hashed passes them all). Not the NIST tool: for the record of an
estimate use ea_non_iid and ea_restart of usnistgov/SP800-90B_EntropyAssessment.
--event: the file is records of WORDS 32-bit big-endian words; the differences of word
OFFSET are the samples (their low 8 bits), which is what a clock at events brings."""
import sys, math, struct, collections

def mcv(s):
    n = len(s)
    p = max(collections.Counter(s).values()) / n
    return -math.log2(min(1.0, p + 2.576 * math.sqrt(p * (1 - p) / (n - 1))))

def given_previous(s):
    t = collections.defaultdict(collections.Counter)
    for a, b in zip(s, s[1:]):
        t[a][b] += 1
    n = len(s) - 1
    p = sum(max(c.values()) for c in t.values()) / n
    return -math.log2(min(1.0, p + 2.576 * math.sqrt(p * (1 - p) / (n - 1))))

def health(s, h):
    cut = 1 + math.ceil(20 / h) if h > 0 else 1
    run = best = 1
    for a, b in zip(s, s[1:]):
        run = run + 1 if a == b else 1
        best = max(best, run)
    w = 512
    worst = max((s[i:i + w].count(s[i]) for i in range(0, len(s) - w + 1, w)), default=0)
    return best, cut, worst

def estimate(s):
    r = {'most common value': mcv(s), 'differences': mcv([(b - a) & 255 for a, b in zip(s, s[1:])])}
    few = len(set(s)) ** 2 * 50 > len(s)    # else the largest of few counts is mostly noise
    r['given the previous'] = None if few else given_previous(s)
    return r

def main(a):
    d = open(a[0], 'rb').read()
    if len(a) == 4 and a[1] == '--event':
        n = int(a[2])
        w = struct.unpack('>%dI' % (len(d) // 4), d[:len(d) // 4 * 4])[int(a[3])::n]
        s = [(y - x) & 255 for x, y in zip(w, w[1:])]
    else:
        s = list(d)
    if len(s) < 1000:
        sys.exit('%d samples: too few' % len(s))
    r = estimate(s)
    for k, v in r.items():
        print('%-20s %s' % (k, 'too few samples' if v is None else '%.3f' % v))
    h = min(v for v in r.values() if v is not None)
    b, c, w = health(s, max(h, 0.01))
    print('samples %d, upper bound %.3f bits; longest repeat %d (cut-off %d), most in 512: %d' % (len(s), h, b, c, w))

if __name__ == '__main__':
    main(sys.argv[1:])
