**On #2452**, whose four commits come first; the last is the one to look at. Independent of #2460, though both move the same lines of `getentropy.c` and one of them will be rebased.

A `GetEntropy()` for a port or a packet's number gathers, reseeds and asks the hardware: too much for every packet, so AROSTCP keeps a pool of 256 bytes of its own (`kern_random()`). It is filled once, when the stack starts, and handed out for long after; it does not know when the resource is seeded, and by its design (#2004's: the C runtime, not the resource) it is not to. Measured with a source that is late: 192 bytes of before the seed were left when the network was up, and every port and ID came from them after it.

The resource knows. Requests of up to eight bytes come from a stock of 256 here now, under the lock there is; each byte is given once and wiped; a seed throws the stock away, so does `AddEntropy()`. Larger requests are fresh, as they were.

**What changes for callers:** nothing in the interface. A small request is no longer reseeded for each time: who could read the resource's memory would know up to 256 bytes to come (as of AROSTCP's pool today), and a copy of a running machine could give them twice.

## Why here

Cost of a 2-byte draw, m68k emulated (A3000, the resource's code in a program: it is not in the ROM):

| | us, two runs |
|---|---|
| no stock: `GetEntropy()`'s work | 640, 720 |
| no stock: the generator alone | 260, 366 |
| a pool in the stack, filled by the resource | 95, 78 |
| a pool in the C runtime | 86, 75 |
| **the stock in the resource** | **75, 75** |

What costs is the semaphore; here it is one. One copy of 256 bytes, not one for each caller.

## Validation

| | |
|---|---|
| `cunit-entropy-mix`, new cases: given once and wiped; none survives a seed, also one that comes while it is made; fresh bytes are not of it | 9 of 9, hosted; five mutants fail |
| `cunit-entropy`, hosted | 9 of 9 |
| datagrams by eight tasks in 25 s, hosted, AROSTCP as it is and with no pool of its own | HOSTEDBENCH |
| m68k | the resource is not in the ROM: built, and the table above |

**Not here:** AROSTCP's pool. It can go only when the C runtime's fallback, all there is on m68k, is cheap enough (ARC4PR); measured there.

Not tested: real hardware, SMP (one lock, the one there was).
