Rebased on #2448, which is in.

A connection opened again from the same ports while the server's end of the last one is in TIME_WAIT: over loopback it took a second, or did not connect at all. Two causes, one commit each, and the test; the revision bump is in the last one: 5.54, kernel v0.93.

## Scope

1. **The ISN clock ticks every 4 microseconds** (RFC 9293 §3.4.1, MUST-8). An ISN was `tcp_iss` plus the keyed hash, and `tcp_iss` stands still for 500 ms at a time: a connection opened again within that began at the number the last one had. M is now the monotonic clock; `tcp_iss` stays as what the SYN cookies count by.
2. **A connection request in TIME_WAIT** (RFC 9293 §3.10.7.4 and §3.6.1, RFC 6191). It was taken only beyond the window. One in the window got a challenge ACK, so the client connected after its reset and a second; one below RCV.NXT got no answer. It is now taken if its timestamp is newer than the old connection's; without timestamps on both, or with equal ones, if it begins at RCV.NXT or beyond; and if only the new one has timestamps. The ISN the SYN cache chooses is then above what the old connection sent (MAY-2, first condition; before, it could be below). A SYN cookie's cannot be, so while only cookies are made the TIME_WAIT stays; and the request that fills its bucket still gets an entry, in the place of the oldest, the cookies beginning with the next. Any other request gets a challenge ACK.

It needs #2448: there a SYN's timestamp no longer overwrites `ts_recent` before it is compared with it.

If there is no memory for the entry, the TIME_WAIT is gone and the request unanswered: the client's next SYN, a second later, is one like any other.

Not done: MAY-2's second condition (back to TIME_WAIT if the SYN was an old duplicate), nor do FreeBSD and Linux. A forged SYN that has the ports right and is beyond the last number ends a TIME_WAIT; that was so beyond the window, and is now so in it too.

## Validation

**New CUnit test**, `cunit-net-tcpreopen`, IPv4 and IPv6, eight reopenings in each case:

| | master (hosted: #2448 alone too) | this |
|---|---|---|
| linux-x86_64 hosted | 4 of 4 fail, four runs (and three with #2448 alone) | 4 of 4 pass, six runs |
| m68k, emulated A3000 | 2 of 4 fail, one run | 4 of 4 pass, two runs; `cunit-net-tcpsynopt` 14 of 14 |

**On the wire, hosted**, a raw client on the tap that controls every number (aros-matter `tests/tcp/timewait_peer.py`), after the server sent 300 KB and closed first:

| New SYN | #2448 | this |
|---|---|---|
| no timestamps, 500000 above | SYN-ACK, ISN **not** above the last | SYN-ACK, ISN above |
| no timestamps, 1000 above, or right after the FIN | challenge ACK | SYN-ACK, ISN above |
| no timestamps, the FIN's number, or 1000 below | no answer | challenge ACK |
| newer timestamp, above / below | challenge ACK / no answer | SYN-ACK, ISN above |
| equal timestamp, above / below | challenge ACK / no answer | SYN-ACK, ISN above / challenge ACK |
| older timestamp, above | challenge ACK | challenge ACK |
| only the new one has timestamps, below | no answer | SYN-ACK, ISN above |
| only the old one had, above | challenge ACK | SYN-ACK, ISN above |

With a build that makes only SYN cookies, all twelve get the challenge ACK, and the SYN after the client's reset a SYN-ACK.

**Reopening over loopback** (`reconnect.c`), four tries at each gap. Master: at 100 to 300 ms ten of twelve did not connect in 4 s, at 400 ms one of four, and the rest to 1000 ms took 1 s; from 1500 ms on at once. This: at once at every gap from 100 ms on. With no gap the first `connect()` is refused with EADDRINUSE and one 20 ms later connects at once; on master the first is refused too. Most likely (from the code, not observed) the client's end of the last connection is still in LAST_ACK then, and the four addresses and ports are in use: nothing here changes that.

- **All suites:** all 72 `cunit-net-*` programs on hosted, dual stack, two tap.device units: 447 tests, 0 failures.
- `rst_probe`, `listen_probe`, `tsval_probe`, `loss_probe` as on master.
- Ephemeral ports: 1500 connections each in IPv4 and IPv6, every port in TIME_WAIT passed over.
- **m68k:** `transport.prot` has 282 bytes more of text than with #2448 (50935 to 51217). What the clock costs per connection there was not measured.
- After the last change (the bucket that fills, one line; not exercised by a test of its own): all suites again, both tests three times and the table above on hosted; both tests once more on the A3000.
- **Bisect:** each commit builds on its own, without warnings.

Not tested: real hardware; a real SYN flood during TIME_WAIT (only the cookies it leads to).
