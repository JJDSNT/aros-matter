**The ABI here is a proposal, open to change: that is what this draft is for.** It is on #2452, whose four commits come first; the one to look at is the last.

## Why

`GetEntropy()` always delivers, also where nothing has seeded the resource, and who calls it cannot tell. Run on hosted AROS without a source, OpenSSL 4.0.1 (contrib) makes an X25519 key today. `getentropy()` (POSIX.1-2024: "shall be unpredictable high quality random data") answers 0. Those who make keys need to be refused; those who need just any number must not be.

## The contract

| | |
|---|---|
| `GetEntropy()` | as it was: always delivers, best effort (now said in its autodoc) |
| `GetSeededEntropy(buffer, length)`, new, entry 4 | all the bytes (`ENTROPYERR_OK`), or none: `_NOTSEEDED` (there is a source, it may come), `_NOSOURCE` (there is none), `_PARAM`. Does not wait |
| `EIF_SEEDED`, new flag of `GetEntropyInfo()` | the key has had 256 bits of credited entropy; once set it stays |
| `AddEntropy()` | as in #2452: mixed in, no credit |

**Why both.** The flag is the resource's state (to tell the user, to wait with sense). The call is the contract: a caller that has to look at a flag first can forget to, and no mistake shows. Only the flag would be less ABI, and is enough for a caller that looks, for it does not go back; say if you would rather have that. `_NOSOURCE` apart from `_NOTSEEDED`, because a caller may wait for one and not the other (`ENOSYS` and `EAGAIN` in `getentropy()`).

**Older versions.** The three entries there were keep their place and meaning. `OpenResource()` takes no version, so who calls the new entry must look at `lib_Version` (`ENTROPY_SEEDED_VERSION`, 2): on an older resource the vector is not there. An older resource never sets the flag. A caller that refuses flags it does not know would notice the new one: in the tree only the old `cunit-entropy` did; it now asks for those of the resource's version and no others.

## Validation

| hosted, linux-x86_64 | `cunit-entropy` | `cunit-entropy-mix` |
|---|---|---|
| seeded | 11 of 11 | 11 of 11 |
| no source; a source that fails always, or at first; that fails after the seed | 11 of 11 each | 11 of 11 each |
| the resource of version 1, the new test | 11 of 11 | - |
| m68k, emulated A3000 | not in the ROM | 11 of 11 |

- **`cunit-entropy-mix`** builds the resource's own code with back-ends of its own and canaries round the buffer: no source; a late one; one that takes several asks; one that goes after the seed, or is taken away; no buffer, no bytes. Five mutants fail: no source for a late one, writing before the check, asking once, unseeding when the source goes, no limit.
- **All or nothing:** nothing is written before nothing can fail any more.

**How long.** A call asks the source at most eight times, for 64 bytes each, with the lock held; it waits for no source, but may wait for the lock.

| mean | alone | while another task calls `GetEntropy()` all the time |
|---|---|---|
| hosted: seeded | 10 us | 218 us (the other task: 183) |
| a source with nothing | 2.5 us | 248 us (204) |
| eight asks without credit, the most | 23 us | 268 us (150) |
| 512 asks, were there no limit | 1055 us | 1320 us (504) |
| m68k, emulated: eight asks of a back-end that costs nothing | 3.4 ms | |
| m68k: 512 | 233 ms | |
| m68k: no source, as there is today | 6 us | |

Maxima on hosted are its scheduler's and clock's (5 to 40 ms in each row). How long one ask takes is the back-end's to limit: x86 64 refusals; Broadcom 1024 register reads; Linux's `getrandom()` does not wait; the other hosts' `getentropy()` may, early in the host's start.

**`EIF_SEEDED` is information.** Written with the lock held, read without: `__atomic` relaxed, as `rom/exec` uses (inline with GCC 6.5 for the 68000, x86, aarch64; not built for arm, riscv, ppc). It may be seen late on another CPU and orders nothing. It is not seen early: after it `GetSeededEntropy()` does not refuse, as it takes the lock the flag was set under. That is from reading; run on one CPU only.

**Size**, m68k, all of the resource's C (built only): 2206 bytes of text on master, 2618 with this; `struct EntropyBase` 40 bytes more or so.

**Open before this could go in:** the ABI; SMP, not run; arm, riscv, ppc, not built.

**Limits.** Hosted on Linux x86_64 only; the resource is not in the m68k ROM (built there: see the size below). In a program as hostile as AROS lets one be, credit is no protection: there is no memory protection. Not tested: real hardware, other architectures.

Not here: any caller. `getentropy()` is a PR of its own on this one.
