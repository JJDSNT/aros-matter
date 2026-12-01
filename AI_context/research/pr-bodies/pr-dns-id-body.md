Two commits on RFC 5452 (resilience against forged answers), independent of each other in the code; no version bump, so as not to collide with #2449's.

1. **A query's ID from the C runtime's random bytes.** Section 9.2: it MUST be unpredictable, of the whole 16 bits. `res_randomid()` was a xorshift generator of 32 bits started from the clock and the task's address; its output gives its state away. It is `kern_random()`'s now, as the source port already is (`inpcb_pickport()`).
2. **An answer is one to the question asked.** Section 9.1: the name, the class and the type MUST match, and the ID. Only the ID was looked at, and of as little as was received. Now also that it is an answer, to that question (its letters' case aside). Anything else is ignored; over TCP the connection is closed and the next server asked. The addresses and ports are the connected socket's to match, as before.

## Validation

**`cunit-net-dnsid`** (new): the name server of 256 look-ups, reads IDs and source ports off the queries; for each bit, the linear complexity (NIST SP 800-22, 2.10), about 128 of 256 in a random sequence.

| | ID | source port | both together |
|---|---|---|---|
| linux-x86_64 hosted, master | **fails**, 32 in each of the 16 bits, 3 runs of 3 | passes | passes |
| hosted, this | passes, 3 of 3 | passes | passes |
| m68k, emulated A3000, master | **fails**, 9 runs of 9 (4 boots) | **fails**, 9 of 9: fewer different ports than there should be | passes |
| m68k, this | passes, 9 of 9 (4 boots; in 6 of them with the first commit alone) | passes | passes |

**`cunit-net-dnsanswer`** (new): a look-up gets an answer that is none (another ID, name, longer name, type, class; a query; another opcode; no question; 8 octets), then the right one.

| | hosted | m68k, emulated A3000 |
|---|---|---|
| master | 3 of 6 fail, 3 runs | 3 of 6 fail, 2 runs |
| this | 6 of 6, 3 runs | 6 of 6, 2 runs |

- **Over TCP** (truncated over UDP, then asked again; a name server on the host): the right answer is found, as on master; one to another name is not, and was on master.
- **Hosted, others:** `cunit-net-resolver`, `resolvermod`, `rdnss`, `ports`, `udp`: 34 tests, as on master.
- **m68k:** `resolver.atcp` has 264 bytes more of text (76 less with the first commit alone).

## Limits

- The ID's test finds a generator that gives itself away; it does not show that one cannot be guessed. m68k has no entropy.resource: there `arc4random_buf()` is its own fallback, from the clock and addresses, and IDs and ports are only as good as that. Its successive fills begin much alike, which is why the ports repeat on master there. That is the C runtime's and not touched; it may make the port test fail on a machine without the resource.
- An error answer that leaves the question out is now ignored, until the time is up: section 9.1 as it is written.
- As before, each datagram that is ignored starts the wait over.
- Not tested: real hardware, other architectures, name servers other than the tests' own.
