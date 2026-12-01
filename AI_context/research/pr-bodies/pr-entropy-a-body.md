Three steps towards entropy.resource being able to say, later, whether it has been seeded. No call changes, no new one: `GetEntropy()` answers as before, always. Draft, to hear the maintainers' opinion before the next step, which adds to the ABI (below).

1. **Seed material cannot cancel itself.** All of it was XORed into the 32 bytes of the key before the key was diffused: bytes 32 apart that are alike cancelled each other. The key is now diffused after each 32 bytes.
2. **Credit is for the system's own sources, and a seed goes in at once.** Anybody's `AddEntropy()` counted towards the tally (`eb_Bits`), one byte of hardware filled it, and nothing read it. What the back-end brings goes into a pool with an estimate, and into the key when it makes 256 bits. `AddEntropy()`'s data is mixed in as before; its `bits` earn nothing. The estimates of RDSEED/RDRAND and of the Broadcom RNG are one bit in eight: low on purpose, not measured.
3. **Hosted on UNIX: the host's `getentropy()`.** It had the software collector alone there. A host without it: as before.

## Validation

| | before | this |
|---|---|---|
| linux-x86_64 hosted, `cunit-entropy` | 9 of 9 | 9 of 9 |
| same, `cunit-entropy-mix` (new; the resource's own source, with RFC 8439's vector) | - | 6 of 6 |
| m68k, emulated A3000, `cunit-entropy-mix` | - | 6 of 6 |
| hosted, flags and seeded after the start | 1, no (with 1 and 2 alone) | 3, yes |
| hosted, symbol not found on the host (forced) | - | 1, no; 15 of 15 pass |

- **Mutants** (the test built on Linux): the old mixing fails "a repeated sample does not cancel" and "order counts"; credited data also put into the key at once fails "a seed goes in at once"; no limit on the estimate fails "credit does not wrap".
- **x86 back-end**, with the core, run as a Linux program on the PC's CPU: seeded after 4 gathers.
- **m68k:** the core has 196 bytes more of text; a reseed of 56 bytes, on the emulator (its times are not a real machine's), 0.22 to 0.40 ms. The resource is not in the m68k ROM.

Not tested: i386, Raspberry Pi and real hardware; hosted on Darwin, BSD and Android.

## Next, if you agree

A fourth call after `GetEntropyInfo()`, which gives all the bytes or none and says "not seeded yet", and a flag for it; `GetEntropy()` stays best effort. Those who make keys would use it. Nothing of it is here.
