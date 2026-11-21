Title: config: makedepend searches the extra include directory the compile does

As noted on #2332: the compile rules in `config/make.tmpl` pass `incextra` to `%compile_q`, which searches it for quoted includes, but `%mkdepend_q` takes no `incextra` and searches only `$(TOP)/$(CURDIR)`. A source that includes a header found only through `incextra` makes makedepend fail and leaves its `.d` empty. The build carries on, but a change to that header does not rebuild the object.

On amiga-m68k, `arch/m68k-amiga/partition/partition_platform.c` includes `partition_support.h`, which is in `rom/partition` (the `incextra` of its `%build_archspecific`):

```
arch/m68k-amiga/partition/partition_platform.c:9:31: fatal error: partition_support.h: No such file or directory
```

### What changes

- `%mkdepend_q` takes `incextra`, by default `$(TOP)/$(CURDIR)`, the directory it searched until now, so its other callers get the same command as before.
- Every rule that gives `incextra` to `%compile_q` gives it to `%mkdepend_q` too: `%rule_compile`, `%rule_compile_cxx`, `%rule_compile_objc`, their `_multi` forms and `%build_archspecific`.

No `incextra` reaches these rules empty: `%build_module` and `%build_archspecific` replace an empty one with their default directory.

### Tests

Clean amiga-m68k build of master (`3b114dcbf6`), `make kernel-partition-amiga-m68k-linklib`:

| | master | this |
|---|---|---|
| makedepend of `partition_platform.c` | fatal error | no error |
| `partition_platform.d` | 0 bytes | 14 KB, lists `rom/partition/partition_support.h` |
| `touch rom/partition/partition_support.h`, then `make kernel-partition-amiga-m68k-quick` | object not rebuilt | `partition_platform.c` compiled again |

`make workbench-network-mdnsd` (`%build_prog` with the default `incextra`): every `.d` written, no new error or warning. makedepend still reports `proto/security.h` missing for four `arch/m68k-*/dos` files, as master does: the generated header does not exist yet when makedepend runs. That is a separate problem, not changed here.

No binary changes: only the dependency files.
