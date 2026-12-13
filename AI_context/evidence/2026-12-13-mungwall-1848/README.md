# #1848 (exec: MungWall alignment on free) - Kal's review of 2026-12-13

Request: take the MungWall_Scan() call out of the missing-header path (scan
holds AllocMemListSpinLock across CheckHeader(), which alerts; AvailMem()
during the alert takes the same non-nesting lock; also a legitimate free of
a pre-mungwall/foreign block would scan everything and blame its caller).

Change: commit amended, `cc40ebad9d` -> `0ccc817328` (branch
exec-mungwall-alignment, same base 59b6c2433b, merges cleanly on master
ac8f8469ba): the four lines of the scan removed, and the sentence about it
removed from the commit message. Author and committer re-set to noreply.

Validation (hosted linux-x86_64 only; the commit cherry-picked on master
ac8f8469ba in tmp/mw; kernel-exec + kernel-link-unix, the exec is linked
into boot/linux/kernel, not loaded from Libs/):
- build: 0 warnings in exec; precodacy master..tmp/mw clean.
- mwtest.c (`arguments mungwall` in AROSBootstrap.conf; reference guest
  37ec9a91d0 as "before"): 200 AllocMem + 200 AllocVec of sizes 3..600 and
  68..868, 50 pooled, AllocAbs taken at +4 from a free block and FreeMem()ed
  from the requested address.
  - before: the loops and the pool are clean; the AllocAbs block, freed
    from its requested address (+4, not MEMCHUNK_TOTAL-aligned on x86_64
    either), is rounded down first, its header is missed, it is "freed
    as-is" at the rounded address and TLSF reports "free-list corruption at
    FREE outside TLSF area"; the guest traps (4 more no-header reports
    follow in the crash). The same class of fault as the m68k case.
  - after: 0 reports, 0 TLSF errors, all steps done, AvailMem back
    (259072448 -> 259073600).
- Not run: m68k (the case the PR was written for, Pi 3), any big-endian or
  32-bit target.
- A first mwtest step freeing an interior range of a live block (to drive
  the missing-header path) was dropped: that is not a legal free and TLSF
  rejects it on both builds.
