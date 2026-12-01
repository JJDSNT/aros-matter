**Draft, on #2452**, whose first three commits come first here (its fourth does not touch this); the last is the one to look at.

#2452 credits one bit in eight of what a back-end brings. For RDRAND alone that is too much: 256 bytes made a seed of 256 bits, and Intel makes 128 of 8 KB (DRNG guide 2.2, section 5.2.6: at most 511 samples of 128 bits a seed). A back-end now says how much it answers for, so that RDSEED's bytes and RDRAND's, which stand in for them when RDSEED stalls, are told apart: one bit in eight and one in 512. With RDRAND alone the first seed takes 16 KB: 3.4 to 3.7 ms on an i7-8550U (under WSL2).

| | |
|---|---|
| documents | Intel: the ratio and the bound. AMD (white paper of 2017): the same bound of a seed, 8 KB, but no ratio; nothing of older CPUs, which are those with RDRAND only: there it is this resource's estimate |
| injected failures, the back-end with the core on Linux, words of 64 and 32 bits | RDSEED works: 256 bytes; RDRAND alone, RDSEED refusing: 16384; four RDSEED words, then refusals: credited apart; none: no source. Two mutants (RDRAND's credit, the mix's credit) fail |
| hosted | `cunit-entropy`, `cunit-entropy-mix`: as on #2452 |
| pending | a PC with RDRAND only; AMD; i386 run |

Nothing reads the state yet. With RDRAND only, once seeded, what it brings reaches the key every 256 calls.
