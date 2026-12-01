Two fixes to entropy.resource, independent of each other. The interface is as it was: `GetEntropy()`, `AddEntropy()` with its `bits`, `GetEntropyInfo()`. What this had besides (crediting) is gone.

1. **Seed material cannot cancel itself.** All of it was XORed into the 32 bytes of the key before the key was diffused: bytes 32 apart that are alike cancelled each other. The key is now diffused after each 32 bytes.
2. **Hosted on UNIX, the host's entropy.** It had the software collector alone there. The host's generator is a back-end as the others are: asked on every `GetEntropy()` and mixed in at once. Linux's `getrandom()` is asked not to wait (`GRND_NONBLOCK`), as AROS would stand still meanwhile; the other hosts' `getentropy()` may wait, early in the host's start. A host without it: as before; one that fails is asked again.

## Validation

Hosted linux-x86_64, `cunit-entropy` 9/9 (4153 asserts) and `cunit-entropy-mix` 3/3 in each of these; the back-end's calls counted in a traced build of the same source:

| The host's generator | asked | gave |
|---|---|---|
| as it is | 16207 | 16207 |
| symbol absent | 0 | 0 (software only, as before) |
| always fails | 16207 | 0 |
| fails 3 times, then works | 16207 | 16204 |
| works twice, then fails | 16207 | 2 |

The tests pass on the software collector alone too, so they say nothing of the host's part; the counts do.

- **Mutant**, on Linux and on m68k: with the mixing of master "a repeated sample does not cancel" and "order counts" fail.
- **m68k**, emulated A3000: the mixing test, built by hand with a stand-in for CUnit (that build has none): 3/3. `entropy.resource` is 24 bytes of text larger. It is not in the m68k ROM.

Not tested: Darwin, BSD and Android hosts, other architectures, real hardware.
