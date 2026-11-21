Title: AROSTCP: no declaration repeated where a header has it

Built with `-Wredundant-decls`, the stack's sources (the core and the three protocol libraries) give 65 warnings, the same on linux-x86_64 and amiga-m68k. Each is a variable or function declared again in a `.c` file although a header it includes already declares it: `ifnet` (5 files), `AROSTCP_Task` (6), `socketBaseList` (5), `FDBase`, `syscall_semaphore`, the `sana2errno.h` tables in `net/sana2perror.c`, `tcp_do_pmtud`, old-style `rn_match()`/`ifptoia()`/`ip_reass()`/`in_makeaddr()` declarations, and others. They change nothing today, but each copy is one more place where a signature can drift from the header's. This removes them.

Like the `ip6_output()` declarations in #2279, this was found while checking the stack with stricter warnings.

### Four needed a declaration moved, not removed

For four symbols, the declaration gcc reports as the "previous" one sits inside a function, so it is not in scope in the file that repeats it:

- `AROSTCP_Task` and `socketBaseList` were declared inside the inline functions of `api/amiga_api.h`. The header now declares them at file scope, next to `syscall_semaphore` and `releasedSocketList`.
- `in_ifops` and `in6_ifops` were declared inside `ip_init()` and `ip6_init()`. They are now declared in `netinet/in_var.h` and `netinet6/in6_var.h`. `in.c` and `in6.c`, which define them, include those headers too, so each definition is now checked against its declaration.

### Tests

Clean builds of master (`3b114dcbf6`), the stack and its modules (`workbench-network-stacks-arostcp-bsdsocket`, `-modules`), with `-Wredundant-decls` added for the check only:

| | master | this |
|---|---|---|
| `-Wredundant-decls` in the stack's sources, linux-x86_64 / amiga-m68k | 65 / 65 | 0 / 0 |
| other warnings, errors | none | none |
| objects, linux-x86_64 (165, debug info stripped) | | identical |
| objects, amiga-m68k (165) | | same code and data; in 12 only gcc's numbering of function-local statics differs (`buf.8473` now `buf.8471`) |

On m68k, the genmodule `*_start.c` files of the modules give `-Wredundant-decls` warnings of their own (`__INIT_LIST__` and others). Those are generated code and not part of this change, so the option is not left on in `stack.cfg`.

No version bump: the binaries do not change.
