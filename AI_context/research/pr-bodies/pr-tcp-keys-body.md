**Draft:** it touches lines of #2449 (the ISN's) and will be rebased when that is in; nothing else depends on it, nor it on #2452 and those after it.

The ISN (RFC 6528), SYN cookies (RFC 4987), SYN cache buckets and timestamp offsets (RFC 7323 5.4) come from keys drawn when the stack starts, out of a pool that `kern_random()` fills once. Two commits:

1. **The keys are drawn when first used, past the pool.** The machine may have more entropy when the first connection needs them than when the stack starts. A request of 16 bytes or more does not come from the pool's stock. That `tcp_conn_hash()` is called at `splnet()`, which is all that keeps two tasks from drawing them, is said where it is declared.
2. **A key for each use, the cookies' renewed** every 32 s, the one before it good for its own cookies. The ISN's, the timestamps' and the buckets' stay.

**No promise about what is drawn:** where nothing seeds the C runtime's generator (m68k today) the keys are only as good as its fallback. No connection is refused for it.

## Why those and not the others

Measured, each key changed while in use (hosted, instrumented; Linux 6.18 on the other end):

| changed | effect |
|---|---|
| any, with connections open | none: 20 of 20 echoes |
| ISN, before each reopening from the same port (the peer in TIME_WAIT) | none of 19, with timestamps; without them as without changing it: 9 of 20 after 1 s (today's ISN clock, #2449) |
| timestamps', same | 13 of 19 after 1 s; with the ISN's too 11 of 19 |
| the one key of buckets and cookies, in the middle of handshakes | all lost, 12 of 12, SYN cache and cookies alike |
| timestamps', same | none lost |

FreeBSD renews its cookies' key every 15 s, with two, and leaves the ISN's; Linux renews none; both draw the ISN's when first used.

## Validation

| | |
|---|---|
| source late (hosted, instrumented): seeded before the stack starts; before the first connection; after it | keys of a seeded generator: yes; yes (master: no); no, as on master |
| no `entropy.resource`, or an old one | connects |
| eight tasks' first connection at once, the drawing made slow | one drawing, 8 of 8, three boots |
| `splnet()` held at every call of the hash: asserted over all 71 `cunit-net-*` programs, and with cookies only | 6273 and 321 calls, none without; letting go of it on purpose, 16 found |
| cookies only, a key every 2 s, 800 ms each way: handshakes over a change | 18 of 18; without the one before it 11 of 18 |
| `cunit-net-tcp*`, `tcpsynopt`, `timers`, `ports` and others, hosted | 76 of 76, as on master; also with cookies only |
| m68k, emulated A3000 | connections, 8 at once; `timers` 2 of 2, `ports` 10 of 10. 176 bytes of text, 60 of bss |

`splnet()` is exec's semaphore; on SMP that is a spinlock with the barriers of each architecture. That is from reading: not run on SMP. Not tested: real hardware; a real flood.
