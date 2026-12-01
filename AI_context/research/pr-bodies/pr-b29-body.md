On a 64-bit machine the stack did not start with any `MBUF_CONF` item but the first in `general.config`, whatever its value (`MBUF_CONF MAXMEM=4096`, the default, is enough). Independent of #2448 and #2449; no version bump here, so as not to collide with theirs.

QUERY, SET and `general.config` took every table of variables for one of LONG. Those of u_long (the IP, ICMP, TCP and UDP statistics, `MBUF_STAT`, `MBUF_CONF`, `LOG`) are of 64 bits there, as are the pointers of `GUI`:

- `MBUF_CONF`: the address of any item but the first is none `mb_check_conf()` knows, the item is refused, and the network does not start;
- `LOG LEN` wrote into the upper half of `COUNT`;
- `GUI FONT` wrote over the pointer to PANEL's name;
- QUERY gave halves of other items: CHUNK was 0, CLUSTERSIZE 32.

`VAR_ULONG` is the type of a table of u_long, and an item is found by the size its type has. A value set is taken as the 32 bits it is in general.config on every machine: `MAXMEM=4294967295`, or `-1`, gives 4294967295 on x86_64 as on m68k, not 18446744073709551615. Nothing changes where a LONG is as long as a u_long. The first commit is needed by it, and was due in any case: `ultoa()` writes a number of ten digits one byte beyond its buffer.

Not changed: `TCP_SENDSPACE` and `TCP_RECVSPACE` stay as they are (`TCPVAR()` registers them as int).

## Validation

**New CUnit test**, `cunit-net-config` (QUERY through the ARexx port, RexxMast not needed):

| | master | this |
|---|---|---|
| linux-x86_64 hosted, three runs | 4 of 4 fail | 4 of 4 pass |
| m68k, emulated A3000 | 4 of 4 pass | 4 of 4 pass, two runs |

**Setting them at start**, hosted, one boot each:

| `general.config` | master | this |
|---|---|---|
| nothing | starts | starts |
| `MBUF_CONF MAXMEM=4096` | no network | starts |
| the m68k defaults (INITIAL=2, CHUNK=64, CLCHUNK=4, MAXMEM=1024) | no network | starts; QUERY gives 2, 64, 4 (MAXMEM is raised to 4096 by `mb_autosize()`) |
| `LOG LEN=512` | no network | starts, QUERY gives 512 |
| `GUI PANEL=`, `GUI FONT=` | starts; QUERY of them does not end | starts, QUERY gives both |
| `MBUF_CONF CHUNK=1` (below the minimum) | no network | no network, as before |

- **All suites:** all 71 `cunit-net-*` programs on hosted, dual stack, two tap.device units: 433 tests, 0 failures.
**Limits**, set in `general.config` and read back with QUERY, one boot each:

| Value | x86_64, this | m68k, master and this |
|---|---|---|
| `MAXMEM=2147483647` (10 digits) | 2147483647 | 2147483647 |
| `MAXMEM=4294967295`, `MAXMEM=-1` | 4294967295 | 4294967295 |
| `LOG FILTERFILE=2147483647` | 2147483647 | 2147483647 |

Before the last of these was made so, x86_64 gave 18446744073709551615 for the second row, written whole: `ultoa()` with 20 digits and its terminator.

- **m68k:** 4 bytes more of text in AROSTCP, 4 of bss.
- cppcheck and flawfinder: nothing new. Not tested: big-endian 64-bit, real hardware.
