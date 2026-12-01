AMD-SB-7055 (CVE-2025-62626): the 16- and 32-bit RDSEED of some CPUs gives 0 with the carry set when it has nothing; i386 uses the 32-bit form. AMD: take 0 for a refusal and ask again; Linux turns RDSEED off on the models. This takes the first, of any CPU and size, so as to keep no list of models and microcode.

Second commit: **RDSEED that has nothing just then is not put aside for good.** Intel recommends 10 retries for RDRAND and says none would do for RDSEED (DRNG guide 2.2, 5.2.1, 5.3.1): others may be taking all there is. 64 refusals at the start put it aside until the next one, all the sooner with a zero a refusal. It stays now and is asked again with the next request; within one, not after it has refused once. On a CPU whose RDSEED never answers that is up to 64 tries a request. RDRAND that gives nothing is put aside as before.

**A legitimate 0** comes once in 2^32 or 2^64 words and cannot be told from the other: dropping it costs a good word some 2^-32 bit. It is asked for again (64 tries, as before), then RDRAND stands in.

| | |
|---|---|
| injected, the back-end with the core on Linux, words of 64 and 32 bits | zeros always, three in four, refusals: none reach the buffer, a CPU that gives nothing else has no source; refusing at the start only: kept; mutants (the check removed, put aside as before, asked for each word) fail |
| built | i386 and x86_64, outside the AROS build |
| pending, not tested | a CPU with the defect; i386 run on AROS |

Independent of #2452.
