The ISN (RFC 6528), SYN cookies (RFC 4987) and the SYN cache's buckets came from one key, the timestamp offsets (RFC 7323 5.4) from another. They want different things of it: changing the cookies' costs nothing if the one before it still holds for its own; changing the cache's, or losing the cookies', loses every handshake under way; changing the timestamps' makes a connection opened again wait a second for a peer in TIME_WAIT.

Each has its own now, drawn when the stack starts. The cookies' is a new one every 32 s, the one before it good for its own cookies. That the cookies' functions are called at `splnet()`, which is all that keeps two tasks from a key half drawn, is said where they are declared.

## Why those and not the others

Measured, each key changed while in use (hosted, instrumented; Linux 6.18 on the other end):

| changed | effect |
|---|---|
| any, with connections open | none: 20 of 20 echoes |
| ISN, before each reopening from the same port (the peer in TIME_WAIT) | none of 19, with timestamps; without them as without changing it: 9 of 20 after 1 s (today's ISN clock, #2449) |
| timestamps', same | 13 of 19 after 1 s; with the ISN's too 11 of 19 |
| the one key of buckets and cookies, in the middle of handshakes | all lost, 12 of 12 |

FreeBSD renews its cookies' key every 15 s, with two; Linux renews none.

## Validation

| | |
|---|---|
| cookies only, 2 s of delay each SYN and ACK, 75 s: handshakes over two changes (hosted) | 357 served, none lost; with the key before thrown away 20 of 353 lost, at 9 to 11 s and 43 s |
| `cunit-net-tcp*`, `ports`, `synalloc`, `timers`, `timestamp`, `udp`, `frag6` and others, hosted | 78 of 78 |
| m68k, emulated A3000 | 8 connections of 8 at once; `timers` 2 of 2, `ports` 10 of 10 |

That `splnet()` is held at every call was asserted earlier, with a variant of this that also drew the keys at first use, in all 71 `cunit-net-*` programs: 6273 calls, none without. Not tested: real hardware; a real flood; a machine with several processors (hosted is one).
