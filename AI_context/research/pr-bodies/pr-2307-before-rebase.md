**Draft: depends on #2304** (which depends on #2299). This branch is #2304's nine commits and five more on top; only the last five are this PR. Once #2304 is in, it is rebased onto master and marked ready. mdnsd and its link inventory only: nothing of AROSTCP.

mdnsd's names published per link and address family, and its own packets told from other hosts' when two of its interfaces share a segment. Five commits, each building and tested on its own, in this order.

### Before

The host's name had one state for every link and both families, and so had each service; a service kept, besides, two arrays of 32 slots for the second between two multicasts (RFC 6762 section 6). mdnsd learnt only *that* its links had changed (the inventory's revision). So:

- any change of addresses - an alias added on eth0, IPv4 becoming ready after its conflict detection, IPv4 coming to eth1 - had every name probed for and announced again on every link by both families; while it probed, it answered nowhere: a link that had not changed went unanswered (B76);
- an address that changed was probed for before being announced, although the name was already the host's;
- a packet from an address of the host's other interface was another host's: with two interfaces on one segment the host lost the tie-break to itself and never ended probing, or took another name at each round (B60, Kal on #2264).

### After

A name - the host's, a service's - stays one, with its owner: a conflict on any link gives it up on all of them (sections 9, 14). Where it is in probing and announcing is kept per link it is published on, and on each link per address family (`struct MDNSPub`, `struct MDNSFamilyPub`; `mdns_pub.c`): IPv4 and IPv6 reach different listeners. What a rescan changed is told per link and family, and moves only what changed:

| change | host's name | services |
|---|---|---|
| a family comes to a link | that link and family probe and announce (8.3) | the same, a service standing in for another host too |
| the addresses of a family that stays | announced again twice, cache-flush, no probe (8.4) | nothing: their records name the host |
| a family goes | a goodbye for its addresses by the family the link keeps | nothing goes by it any more |
| a link goes | its publication goes | its publication goes |
| no memory for the list of changes | everything probed for again (as before) | the same |

The claim of a name on a link is the link's, whichever family: when the name answers there by either family, another host's probe is answered in its defence; a tie-break lost puts back every family still probing on that link; other links go on. The transport tells the host's own echoes from other hosts' packets before anything else sees them.

### 1. dnssd_link: what a reconcile changed, per link and family
`dnssd_link_inventory_reconcile_changes()`: per link and family at most one change - `FAMILY_UP`, `FAMILY_DOWN` followed by an `ADDRESS_LOST` for each address it had, or `ADDRESSES`. `dnssd_link_changes_bound()` is room for any reconcile. A tentative address changes nothing until it is ready. `dnssdlinktest`: each case.

### 2. mdnsd: the host's name published per link and address family
The host's publications, the coordinator (`mdnsHostLinksChanged()`), a family's round (`mdnsFamilyStep()`), the list of changes allocated for each rescan. A publication that found no memory is made up for, once a second until there is: only what is missing is published, what is there goes on. Services keep one state in this commit, but no longer restart on an address change of the host.

### 3. mdnsd: the host name's claim on a link is shared by its families
The tie-break and the defence above (sections 8.1, 8.2, 9).

### 4. mdnsd: services published per link and address family
Each service: an array of publications of its own (`struct MDNSServicePub`), only on the links of its scope; the arrays of 32 slots go; the second between multicasts per link and family, the type PTR's (RFC 6763 section 9) per link. `mdnsRegLinksChanged()`; publishing every service anew is left for when the changes could not be listed, and is no entry point any more. A service of the host goes on a link only where the host's name is the host's; one standing in for another host keeps its own lifecycle. The records chosen for an answer and known-answer suppression are as before.

### 5. mdnsd: its own packets heard by another of its interfaces
`mdnsNetIsOwnPacket()`: a packet is the host's own echo only if it comes in by another link, from the address the host has on the link it went out by, and is byte for byte one it sent there (signature and length, kept with that link). A signature goes once its socket has been read past what was there a second after the packet went - seen empty, or the echo of a later packet read from it - however slowly mdnsd reads. With one link nothing is kept. When in doubt a packet is another host's: at worst a conflict with itself, never another host's missed.

### Behaviour that changes
- A registration on one interface (`interface_index`) is published there alone; it was published on every link.
- A multicast answer goes by the family the question came by.
- `mdnsRegRestartAll()` is gone from `mdnsd.h`: restarting every service is recovery only, inside `mdns_reg.c`.
- A service is announced exactly twice per link and family (before, the IPv4 family's arrival announced it again by IPv6).

### Tests
Hosted (two taps) against the host's Avahi, with captures (aros-matter `tests/mdns`):

| | before | after |
|---|---|---|
| alias added and removed on eth0: eth1 without an answer (`availability.sh`) | four stretches of 0.8-0.9 s, 18 probes | none, no probe |
| IPv4 coming to eth1: a service on eth0 (`availability.sh CHANGE=family`) | 1.7 s without an answer, 6 probes on each link | none; 3 probes, eth1 by IPv4 alone |
| IPv4 ready after conflict detection (`ipv4only.sh`) | IPv6 probed for again | IPv4 alone |
| address replaced (`addrreplace.sh`) | no goodbye | goodbye by the family that stays |
| two interfaces on one segment, 0/20/50 services (`samesegment.sh`) | probing never ends / renames | 12 probes, no other name |
| a host on eth0's segment with eth1's address (`foreignaddr.sh`) | conflict seen | conflict seen |
| another host probing for the name at once (`probetie.sh`, three cases) | - | name kept and defended / deferred by both families, one other name / defended by IPv4 |

The suites as before, hosted and 68030 (Amiberry, one board): `dnssdtest` (69), `dnssd_gone`, `tools`, `follow`, `hostname`, `resolver`, `clockstep`, `interop`, `timing`; `dnssdlinktest`, `dnssdlinkarostest`. A test build with the publications' allocations failing at first: the host and a service published on both links once memory is there.

### Memory and size
`tests/mdns/memory.sh` (AvailMem, client and mdnsd), 1, 10, 50 services:

| | before | after |
|---|---|---|
| 68030, one link | 16432 / 58344 / 192216 B | 16216 / 56184 / 181416 B (-216 B a service) |
| hosted, two links | - / - / 221264 B | - / - / 212496 B |

68000, mdnsd: text 49650 -> 57342 bytes, bss 62348 -> 62376 (per commit: +1068, +3296, +156, +1608, +1564; bss +8, +20). The host's publications: 28 bytes a link; the list of changes: 24 bytes a change a rescan can bring, freed after (1.8 KB with two links); the echo journal: nothing with one link, 14.7 KB at most with 50 services on two links, then nothing.

### Known limits
- B60: an echo more than a second late (shown with 2 s of netem on one interface) is taken for another host's packet: a conflict with itself, and other names. Up to 900 ms it is told as the host's.
- B75: when a link loses a family, its addresses' goodbye goes by the family it keeps; a listener of the lost family alone keeps them until they expire (TTL 120 s). With no family left nothing can go.
- The 68000's emulated timing (B77) is not part of this.

