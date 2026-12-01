Without `entropy.resource` (m68k) `arc4random()`, `arc4random_buf()` and `arc4random_uniform()` are a fallback of their own. Each call began a xorshift generator anew, from the clock's second, addresses and a counter, and did not warm it up: what one call began with was nearly what the last one had.

It is one generator for each base now, that goes on from call to call: xoshiro128++ 1.0 (Blackman and Vigna, public domain; no multiplication, which the 68000 has none of for 32 bits). It starts from the clock, the E clock and addresses, mixed. Once it is in use the resource is looked for every 256 calls, not in each. The interface is as it was, and nothing changes where the resource is.

**Good numbers, not secret ones.** Three different things: that the sequence does not repeat or show a pattern (this mends it); where it starts (better, and still guessable); that who sees some cannot tell the others (no: 128 bits of state, not a cryptographic generator). No source, no secrets. The autodocs are as they were.

## Validation

m68k, emulated A3000, 68030:

| | master | this |
|---|---|---|
| 64 calls of 256 bytes, the first 14 bits of each | 63 repeated | none, three runs |
| `cunit-crt-stdlib-ext` (with a new case: calls do not begin alike) | 2 of 9 fail, `arc4random_uniform()` among them | 9 of 9, three runs |
| 4 tasks at once, 2048 words | none repeated | none repeated |
| cost of 2, 4, 8, 16 bytes | 268 to 372 us | 56 to 72 us |
| of 256 bytes | 300 us | 276 to 360 us |
| four boots | - | four different starts (the emulator's clock varies more than a machine's) |

- **The generator** against the authors' code: 100000 words, none differs.
- **Memory:** 20 bytes more in each base; SMP builds, a semaphore more. Without SMP the state is made with `Forbid()`, 16 words at a time.
- **Size:** about 290 bytes of text in `stdc.library`.
- **Hosted linux-x86_64**, `cunit-crt-stdlib-ext`:

| | master's `stdc.library` | this |
|---|---|---|
| with the resource | - | 9 of 9 |
| without it | 2 of 9 fail, `arc4random_uniform()` and the new case | 9 of 9 |

Hosted is an `__AROSPLATFORM_SMP__` build: what ran there is the semaphore, on m68k `Forbid()`. Two processors drawing at once were not tried.

Not tested: real hardware; how much it can be guessed on a real machine from a cold start.
