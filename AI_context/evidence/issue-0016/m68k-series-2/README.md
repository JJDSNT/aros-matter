# m68k, emulated A3000: second series (2026-12-01, 20 of 20 valid)

`drawmany`, datagrams in the window; 5 rounds of 4 variants in rotated order, one emulator at a time (`m68kbench2.sh`, `runs.csv`). **Real source of the figures:** the machine's own C runtime, no late source; nothing in this series is simulated.

| variant | mean | sd | against base |
|---|---|---|---|
| base (pool, fallback of master) | 4509 | 61 | - |
| pool17 (pool, fallback of 0017) | 4482 | 105 | -0.6% +-2.8%, p 0.70 |
| nopool17 (no pool, 0017) | 4612 | 128 | +2.3% +-3.2%, p 0.14 |
| nopool (no pool, fallback of master) | 4281 | 168 | **-5.0% +-4.1%, p 0.016** |

p: permutation, 5 against 5. nopool17 against pool17: +2.9% +-3.8%, p 0.11.

Says: removing the pool costs on m68k with the fallback of master, and nothing that this can see with 0017's. It does not say that 0017 makes the stack faster.

## What was simulated, in the rest of ISSUE-0016

Only with a **late source simulated**: the 192 bytes and 24 draws from before, the effect of the invalidation on seeding. Real: costs per draw, datagram counts, this series.
