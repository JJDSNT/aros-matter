**Draft, on #2460, whose ABI is open: this is the first use of it, to judge it by.** The last commit is the one to look at.

`getentropy()`: POSIX.1-2024 has its output "unpredictable high quality random data". Today it answers 0 also when nothing has seeded the resource.

| | before | this |
|---|---|---|
| seeded | 0 | 0 |
| there is a source, not seeded yet | 0 | -1, EAGAIN |
| no source, no resource, or one of before `GetSeededEntropy()` | 0 (EIO without the resource) | -1, ENOSYS |
| internal error | EIO | EIO |
| length > 256; NULL | EINVAL; EFAULT | the same |

**The errors.** The page has ENOSYS ("The system does not provide the necessary source of entropy", may fail); XSH 2.3 lets an implementation add errors (EAGAIN, EIO). EAGAIN may last for ever where a source never delivers: who retries needs a limit. `arc4random_buf()` is not touched: it cannot refuse.

## Who notices

| | |
|---|---|
| OpenSSL 4.0.1 of contrib, run on hosted (`libcrypto` built for it) | seeded: makes keys; not seeded, no source, older or no resource: `RAND_bytes()` 0, X25519 refused, "entropy source strength too weak". Today: it makes the key |
| same, its fallback to `/dev/urandom` | taken with any errno; there is no such file. If there ever is, it must give seeded bytes or an error |
| Rust `getrandom` 0.2, 0.3, 0.4 (read) | the error goes to the program |
| git of contrib (read) | an error making temporary names |
| mbedTLS, security.library, netmidid | call the resource themselves: not changed here |

**What changes for a machine without a source** (an old PC, riscv64, a Raspberry Pi 4, m68k): programs that use `getentropy()` fail there. That is meant; whether it is wanted now is for you to say.

## Validation

Hosted, linux-x86_64; `cunit-crt-ext` now takes EAGAIN and ENOSYS, and looks that nothing was written:

| | `getentropy()` | written | `cunit-crt-ext` |
|---|---|---|---|
| seeded; seeded, then the source fails | 0 | yes | 7 of 7 |
| a source that fails always; that fails at first (two calls) | EAGAIN | no | 7 of 7 |
| no source | ENOSYS | no | 7 of 7 |
| resource of version 1; none | ENOSYS | no | 7 of 7 |

`arc4random_buf()` delivers in all of them.

Not tested: TLS, other architectures, real hardware, the rest of contrib.
