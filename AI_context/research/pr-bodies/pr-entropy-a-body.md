Four commits: how entropy is mixed, how it is counted, and a source for hosted AROS, which shows the first two at work. They lead towards entropy.resource being able to say, later, whether it has been seeded. No call changes, no new one: `GetEntropy()` answers as before, always. A draft for now, to hear the maintainers.

1. **Seed material cannot cancel itself.** All of it was XORed into the 32 bytes of the key before the key was diffused: bytes 32 apart that are alike cancelled each other. The key is now diffused after each 32 bytes.
2. **Credit is for the system's own sources, and a seed goes in at once.** Anybody's `AddEntropy()` counted towards the tally (`eb_Bits`), one byte of hardware filled it, and nothing read it. What the back-end brings goes into a pool with an estimate, and into the key when it makes 256 bits. `AddEntropy()`'s data is mixed in as before; its `bits` earn nothing. The estimates of RDSEED/RDRAND and of the Broadcom RNG are one bit in eight, provisional: below what Intel says of RDSEED, but above its 512:1 for seeds made of RDRAND alone (8 KB for 128 bits), so a CPU with RDRAND only is credited too much. Nothing reads the state yet.

3. **Hosted on UNIX: the host's `getentropy()`.** It had the software collector alone there, which is no source of entropy. It is credited in full (8 bits a byte): the host's generator is taken as seeded.

4. **Hosted, the host is not waited for, and asked again.** Linux's `getentropy()` waits until the kernel's generator is ready, with AROS standing still: `getrandom()` is asked there, with `GRND_NONBLOCK`. And a host that failed at the first call was taken for one without it, until the next start. On the other hosts it is `getentropy()` as it is, which may wait early in the host's start.

**Collected and credited, of RDSEED/RDRAND and the Broadcom RNG:** 64 bytes collected from such a source are 64 bits credited; a seed takes 256 bytes of it. The bytes are all mixed in.

## Validation

| | before | this |
|---|---|---|
| linux-x86_64 hosted, `cunit-entropy` | 9 of 9 | 9 of 9 |
| same, `cunit-entropy-mix` (new; the resource's own source, with RFC 8439's vector) | - | 6 of 6 |
| m68k, emulated A3000, `cunit-entropy-mix` | - | 6 of 6 |

Hosted, what becomes of the seeded state, each forced in the source (before the fourth commit but for the fifth row), 15 of 15 tests pass in all:

| the host's `getentropy()` | credited | seeded |
|---|---|---|
| (commits 1 and 2 alone) | - | no |
| there and working | yes | yes, from the start |
| not there | no | no |
| fails always | no | no (EIF_HARDWARE: it is there) |
| fails at the start, then works | from then on | later: no at first, yes after the next request |
| fails after the seed | no more | yes |

- **Mutants** (the test built on Linux): the old mixing fails "a repeated sample does not cancel" and "order counts"; credited data also put into the key at once fails "a seed goes in at once"; no limit on the estimate fails "credit does not wrap".
- **x86 back-end**, with the core, run as a Linux program on the PC's CPU: seeded after 4 gathers.
- **m68k:** the core has 196 bytes more of text; a reseed of 56 bytes, on the emulator (its times are not a real machine's), 0.22 to 0.40 ms. The resource is not in the m68k ROM.

**Limits:** the estimates are not measured on any source; the Broadcom back-end does not set the warm-up count that Linux, FreeBSD and NetBSD set (as before). i386's and aarch64's back-ends were only compiled, outside the AROS build (aarch64 syntax only); nothing was run on real hardware; hosted only on Linux x86_64, not Darwin, BSD or Android; the mutants and the x86 back-end ran on Linux, with stubbed AROS types.

## Later, in PRs of their own

Estimates with grounds for each source, and a way for who makes keys to be told "not seeded yet" (an addition to the ABI, for your opinion first). Nothing of either is here.
