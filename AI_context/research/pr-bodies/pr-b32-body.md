A regression test only, no change to the stack. `64d00bf2da` made the stack's timer requests its own task's alone: until then `tcp_timer_want()`, called by an application's `send()`, could abort, collect and send the retransmission request in the application's task, and all the stack's timers could stop for good. Nothing tested it.

`cunit-net-timers` reads the stack's counters (`kern/netdiag.h`), in place. A stack without them: the tests are skipped.

- **another task's deadline is the owner's work:** `send()` asks for an earlier deadline from the application's task, and the owner must be signalled for it;
- **the timers run on under load:** four tasks send over loopback for 4 s; the timers must run during it and after it, no request lost or out twice.

## Validation

| | first test | second test |
|---|---|---|
| linux-x86_64 hosted, three runs | pass | pass |
| m68k, emulated A3000, one run | pass | pass |
| mutant 1: `tcp_timer_want()` collects and sends the request in the caller's task; hosted, three runs | **fails** | pass |
| mutant 2: mutant 1, and `timer_poll()` takes the reply before `splsoftclock()`; hosted, three runs | **fails** | pass |

The stack in these runs was a master of before #2448, which changes nothing in `kern/`; the A3000's `83004d5cc9`, with the `transport.prot` of #2449. The mutants were not run on the A3000.

**Limit:** the second test does not catch either mutant: the race itself is too narrow to be hit on purpose. It is the first that guards the fix; the second checks that the timers go on.

Not tested: real hardware.

🤖 Generated with [Claude Code](https://claude.com/claude-code)

https://claude.ai/code/session_017akNWsH5nLQ3NbG6LbJo1x
