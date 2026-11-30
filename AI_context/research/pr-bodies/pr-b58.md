**Draft: depends on #2364.** The first two commits here, 53ad8e193a and 4173fca3e9, are #2364's (the tools' catalog and NetServices); this PR is the three after them. It will be rebased on master once #2364 is merged.

Related, not required: #2444 (a browse that finds more than a session's queue holds). The library begins a browse again after LOST; with more than 64 instances of a type in mdnsd's cache that browse overflows the queue again until #2444. The find then keeps what it has told and goes on, instead of beginning again without end, but may not see all of them. No change of #2444 is in here; mdnsd is not touched.

## Scope

**1. dnssd.library 2: `DNSSD_FindA()`, and the text and TXT helpers** (0c225be37d)

What the mDNS tools and netmidid each did for themselves - browse, resolve what is found, follow it - once, in the library:

- One `DNSSD_EVENT_FOUND` per instance, by its name (RFC 6762 section 16: without regard to case), over every link it is on: newly reachable (flags 0), `DNSSD_EVENTF_CHANGED`, `DNSSD_EVENTF_REMOVED` when it is reachable on no link any more. It carries every address of every link, IPv4 first.
- `DNSSD_FindFollow` (16) instances are followed; the others are resolved once each, `DNSSD_FindResolve` (4) at a time, and followed when a followed one goes. It uses 1 + follow + resolve of the session's operations.
- LOST begins the browse again inside the library; what is not found again is told REMOVED. When mdnsd ends, the REMOVED of all that was told comes before the STALE.
- Nothing is queued in the library: `DNSSD_ReadEvent()` builds the event of an instance as it is now and compares it with a copy of what it last said, one per call, only for those that changed.
- Events of an operation cancelled lately, which mdnsd had queued already, are dropped (the autodoc of `DNSSD_Cancel()` said otherwise).
- `DNSSD_AddressToText()`, `DNSSD_TextToAddress()`, `DNSSD_TXTAddItem()`, `DNSSD_TXTValue()`.
- New vectors at the end; the events and operations of version 1 are as they were.

**2. mdns tools, NetServices: on `DNSSD_FindA()`** (d449f084b2): sd_common's finder and its copies of the helpers go. dnssd, Nearby, Share, Handshake 42.3; NetServices 42.1.

**3. netmidid: its peers are `DNSSD_FindA()`'s** (528116fae4): a peer on two links was told gone when it left the first; sixteen taken slots dropped further peers for good; those dropped on LOST or when mdnsd began again were never told gone (your note on #2264). A version string, 42.0.

## Validation

Hosted (linux-x86_64), on a full build of master 746c36819d, no warnings in library, tools, commodity, netmidid and tests:

| | master | this | this and #2444 |
|---|---|---|---|
| netmidid_peers (two links, more than 16 peers, mdnsd restarted, LOST) | 6 failed | 0 | 0 |
| dnssdtest | 71, 0 failed | 83, 0 failed (with the find's) | 71, 0 failed (without the find's) |
| tools / follow / dnssd_gone | 38 / 9 / 17, 0 failed | the same | the same |
| netmidid | 12 of 13 in one run | 13 of 13 | 13 of 13 |

dnssdtexttest: 0 failed. The one failure of netmidid on master was "host sees AROS MIDI (2), AppleMIDI"; not looked into, one run each.

Before the rebase (on 852fd73a46): emulated A3000, dnssdtexttest, dnssdtest 81 of 81, tools and netmidid, 0 failed; text on m68k dnssd.library +6172, netmidid -1908 (bss -5912), dnssd, Nearby, Share, Handshake and NetServices about -2000 each.

## Still to do before this leaves draft

- #2364 merged, and the rebase on master.
- The m68k run and sizes again, after the rebase.
- NetServices on the find by hand (hosted and 640 x 256): built, not run again here.
