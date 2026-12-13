netmidid's discovery, recovered from #2447 on its own, on current master. #2447 stood on #2364 (its first two commits were #2364's: the tools' catalog and NetServices). #2364 was closed, and NetServices is not proposed again: nothing of it is in here. What #2447 did for netmidid did not need it, so this PR carries only that.

## Scope

Your note on #2264: netmidid kept a peer for each link and told one presence for each name, so a peer on two links was told gone when it left the first. Sixteen taken slots dropped further peers for good, and those dropped on LOST or when mdnsd began again were never told gone.

**1. dnssd.library 2: `DNSSD_FindA()`, and the text and TXT helpers.** The commit is #2447's first own commit; its only change is `const` on pointers that cppcheck asked for. What netmidid did for itself (browse, resolve what is found, follow it) is done once, in the library:
- `DNSSD_FindA()` gives one `DNSSD_EVENT_FOUND` per instance, by its name (RFC 6762 section 16: without regard to case), over every link it is on. The flags say what happened: 0 when it is newly reachable, `DNSSD_EVENTF_CHANGED` when it says something else, and `DNSSD_EVENTF_REMOVED` when it is reachable on no link any more. The event carries every address of every link, IPv4 first.
- `DNSSD_FindFollow` (default 16) instances are followed. The others are resolved once each, `DNSSD_FindResolve` (default 4) at a time, and followed when a followed one goes.
- LOST begins the browse again inside the library, and what is not found again is told REMOVED. When mdnsd ends, the REMOVED of everything told comes before the STALE. A browse that mdnsd ends is begun again by the library.
- Nothing is queued in the library: `DNSSD_ReadEvent()` builds an instance's event as it is now and compares it with what it last said, only for the instances that changed. Events of an operation cancelled lately, which mdnsd had queued already, are dropped, as `DNSSD_Cancel()`'s autodoc now says.
- `DNSSD_AddressToText()`, `DNSSD_TextToAddress()`, `DNSSD_TXTAddItem()`, `DNSSD_TXTValue()`, with a test (`dnssdtexttest`).
- The new vectors are at the end. The events, operations and functions of version 1 are as they were, so the mDNS tools run unchanged. mdnsd does not change.

**2. netmidid: its peers are `DNSSD_FindA()`'s.** The commit is #2447's last; only its version date changed. There is one find for each type it looks for (following 8, resolving 2), and with its two registrations that makes the 24 operations a session is promised. A version string, 42.0.
- A DNS-SD error does not stop netmidid. A read that fails (NOMEM and the like) is read again at the next turn. A registration or search that is refused is tried again at the next poll. When mdnsd ends, everything is asked for again once it is back.
- Services with IPv6 addresses only: netmidid's transports speak IPv4. Such a peer is reported with its addresses and the note that the transport does not reach it yet, and it is not invited (as #2264 did). If it gains an IPv4 address, `DNSSD_EVENTF_CHANGED` makes it invitable, and if it loses its IPv4 address the same event withdraws it.

**Not in here, on purpose:**
- The mDNS tools are not moved to `DNSSD_FindA()`. Version 2 only adds to the library, so nothing in them has to change. #2447's commit that moved them was written on #2364's translated tools, and it goes with the tools' catalog in a later PR.
- Until then, `dnssd -B` and Nearby keep their own finder and its known limits: an instance on two links is shown once for each link, and LOST ends their browse.
- NetServices and the tools' catalog (DNSSD.cd) are not in here.

## Validation

**Architectures qualified: hosted x86_64 (linux-x86_64) only.** Image of master `37ec9a91d0` ("master": dnssd.library, mdnsd and netmidid are the same as on today's master) against the same system built from this branch on `0e8625602a`. Two taps, the host's Avahi. The tests are in aros-matter `tests/mdns/`.

| test | master | this branch |
|---|---|---|
| netmidid_peers: two links, more than 16 peers, mdnsd restarted, LOST | 4 of 9 failed | 9 of 9 |
| dnssdtest | 71 passed; 1 failed: "dnssd.library 1 has no DNSSD_FindA" | 83, 0 failed (with the find's) |
| netmidid: own instance renamed, peer found again on a new port, TTL | 13 of 13 | 13 of 13 |
| tools / follow / dnssd_gone / interop (two links) | not run | 38 / 9 / passed / passed |
| dnssdtexttest | - | 0 failed |

Master's 4 failures:
- TwoLinks was told gone twice, the first time while it was still on the other link.
- Many12 to Many20 were never found: more than 16 peers.
- Restart was never told gone.
- After the mdnsd restart, the last report of Restart still said it was there.

Build: no warnings in dnssd.library, mdnsd, the tools, netmidid and the tests. precodacy finds nothing new beyond the `unknownMacro` (`AROS_LIBFUNC_EXIT`) that every library source gives, `dnssd_api.c` on master included.

Size on x86_64: dnssd.library 38472 → 54584 bytes, netmidid 205352 → 201040.

m68k was neither built nor run for this PR. #2447 had run on an emulated A3000 before #2364's rebase, but that is not claimed here.
