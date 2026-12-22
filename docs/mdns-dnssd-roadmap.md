# AROS mDNS/DNS-SD implementation roadmap

Status: proposed implementation baseline, 2026-12-15; updated 2026-12-17 (M21). Independent of the Matter roadmap; applies to general-purpose AROS discovery infrastructure. NetMIDI, Matter and Sapience are consumers, not scope boundaries.

## Baseline and evidence

Upstream [mdnsd and dnssd.library](https://github.com/aros-development-team/AROS/tree/master/workbench/network/mdns), plus [PR #2732](https://github.com/aros-development-team/AROS/pull/2732) as a prospective baseline (not assumed merged). Existing evidence: [review fixtures](../tests/mdns/review/README.md), [Find design](../AI_context/research/2026-11-21-dnssd-find-design.md), [library design](../AI_context/research/2026-11-12-dnssd-library-design.md). Preserve existing probing, announcements, cache refresh, goodbye, subtypes, proxy registration, interface reconfiguration and session lifecycle.

Static inspection is not runtime qualification. Confirm each candidate against the actual implementation and normative text before changing code. Do not reimplement working mechanisms. RFC requirements, API enhancements and optional extensions are distinct.

## Phase I — mDNS protocol completeness

| ID | Implementation and evidence | Acceptance |
|---|---|---|
| M01 | NSEC generation, interpretation and negative cache; no semantic NSEC handling identified in mdns_dns.h, mdns_host.c, mdns_reg.c or mdns_cache.c. RFC 6762 §6.1. | Negative answers for owned unique names, correct bitmap, expiry and invalidation when records appear; interoperability. |
| M02 | Validate response origin and destination before cache insertion or conflict handling. Candidate: mdnsd.c receives pktinfo; verify existing source checks and prefix availability. RFC 6762 §11. History: [#2119](https://github.com/aros-development-team/AROS/pull/2119) was rejected because it discarded every packet whose TTL was not 255, including the legacy unicast queries of §6.7. The §11 check concerns responses, not queries: one sent to the mDNS group is local by definition; one sent by unicast needs its source compared with the on-link prefixes. The link inventory now in `dnssd_link_aros.c` may supply them. Not started. | Accept legitimate on-link multicast/unicast, reject off-link unicast per RFC; no false conflicts. |
| M03 | Generalize known-answer suppression beyond PTR and handle TC continuation packets. mdns_packet.c limits known answers to PTR and 16 entries; README explicitly notes no continuation wait. RFC 6762 §§7.1–7.2. | Correct TTL comparison, continuation timing, bounded state, no redundant answers or suppression of required answers. |
| M04 | Process all valid questions, not just first eight (MDNS_QUESTIONS_MAX in mdns_packet.c). | Queries with more than eight questions receive all applicable answers; malformed and oversized inputs safely handled. |
| M05 | Duplicate question and answer suppression; no integration identified between received packets and pending cache queries/responses. RFC 6762 §§7.3–7.4. | Equivalent observed traffic suppresses eligible pending transmissions without losing discovery. Depends on M03/M04. |
| M06 | Candidate: per-record multicast response rate control (RFC 6762 §6); inspect existing QU and pending-response logic first. | Repeated queries respect normative rate limits and exceptions. Coordinate with M03–M05. |
| M07 | Publish all eligible addresses; README documents one IPv6 link-local address per interface. Verify exact RFC 6762 §§6.2,14 requirements and address eligibility. | Multiple valid addresses per interface, scoped correctly; add/remove/reconfigure without stale records. |
| M08 | Improve established-name defense and conflict handling. mdnsHostHandleRecord immediately renames on conflict; inspect service equivalent. RFC 6762 §§8–9; enhancement, not automatically noncompliance. | Distinguish probing from established conflicts, defend where appropriate, converge without persistent conflict. |

## Phase II — native API completeness

| ID | Implementation and evidence | Acceptance |
|---|---|---|
| M09 | Preserve per-link service identity; #2732 dnssd_find.c aggregates by instance name and selects representative attributes. | Homonymous services with different SRV/TXT on independent links never produce inconsistent endpoints; safe aggregation, compatible API. |
| M10 | Continuous updates for overflow instances; #2732 resolves excess links once until a follow slot opens. | Address, port and TXT changes observed above follow budget, bounded concurrency and memory, fair scheduling. Depends on M09. |
| M11 | Add explicit record reconfirmation API and cache scheduling, RFC 6762 §10.4; no public vector identified. | Failed endpoint can trigger revalidation; valid records retained, stale records removed according to RFC. |
| M12 | Register/update/remove arbitrary resource records, beyond service-centric publication; additive API enhancement. | Shared and unique records, probing where required, updates, goodbye, ownership and cleanup. Depends on relevant Phase I publication mechanisms. |

| M21 | SRV priority and weighted target selection (AROS issue [#1794](https://github.com/aros-development-team/AROS/issues/1794), RFC 6763 §5 and RFC 2782). `resolve_srv()` in `dnssd_server.c` currently retains one target, priority, weight and port per resolve operation; a later SRV can replace them. Preserve the eligible SRV RRset per instance and link, and make the target selection/order available to consumers without assuming the library owns transport connections. | Prefer reachable lower-numbered priorities; order equal-priority targets by RFC 2782 weights (including zero weights), and allow consumers to try remaining candidates and higher priorities on failure. Correct independent record expiry, updates, removal, target/address association and cancellation; bounded state; existing single-SRV behavior and ABI preserved. Validate multiple targets, arrival-order independence, weighted selection, fallback and independent links. Coordinate with M09 (link identity) and M10 (continuous updates); do not conflate homonymous instances across unrelated links. |

## Phase III — native integration

| ID | Implementation | Acceptance |
|---|---|---|
| M13 | Reverse multicast resolution: publish reverse PTRs and inspect AROSTCP resolver paths (gethostbyaddr/getnameinfo), RFC 6762 §4. | IPv4/IPv6 link-local reverse queries use appropriate multicast path; address changes withdraw old PTRs; conventional DNS remains unaffected. |
| M14 | Recover deferred tools migration to FindA and catalog internationalization, without NetServices commodity. | Existing tools preserve behavior and localization; regression tests. Open the tools PR only after #2732 is accepted; do not fold into #2732. Coordinate with M09/M10 if needed. |

## Phase IV — Wide-Area DNS-SD

dnssd_server.c explicitly restricts service domains to .local and states Wide-Area DNS-SD is unsupported. Implement using existing unicast DNS infrastructure where feasible.

| ID | Implementation | Acceptance |
|---|---|---|
| M15 | Unicast browse/resolve/query and domain-based backend selection (RFC 6763). | PTR/SRV/TXT/A/AAAA discovery in managed DNS domains, coherent events, cancellation and errors; .local unaffected. |
| M16 | Domain enumeration (RFC 6763 §11), b/db/r/dr/lb names and configured domains. | Discover and distinguish browse/register defaults; handle changes and deduplication. Depends on M15. |
| M17 | Authenticated dynamic DNS registration (RFC 2136, 3007; evaluate current authentication specifications such as RFC 8945). | Authorized registration, update and removal; reject unauthorized updates, handle expiry and failures. Depends on M15/M16. |

## Phase V — modern extensions (additional scope, not core RFC conformance)

| ID | Implementation | Acceptance |
|---|---|---|
| M18 | DNS Stateful Operations and DNS Push (RFC 8490, 8765). | Session lifecycle, subscription updates, reconnect/resubscribe, secure transport as required. Depends on M15. |
| M19 | Discovery Proxy (RFC 8766). | Serve delegated discovery domains from link-local discovery with correct link isolation, caching and negative responses. Depends on Phase I and M15. |
| M20 | Service Registration Protocol (RFC 9665); define client/server roles explicitly before implementation. | Authenticated registration, leases, renewal, ownership and expiry; interoperability with independent SRP implementation. Depends on relevant M17 infrastructure. |

## Execution and qualification

- Documentation only at this stage; no implementation or new upstream PRs authorized by this roadmap. Preserve #2732 as submitted. Start implementation only on explicit approval.
- Milestones are implementation deliverables, not necessarily individual PRs. Order is proposed; dependencies and independent work may refine it.
- Maintain additive ABI and bounded memory, operation cancellation, task cleanup, and existing behavior. Qualify initially on hosted x86_64; no m68k qualification required now.
- Each milestone: pin baseline, map exact RFC requirements (including errata), identify files/functions, reproduce deficiency where applicable, implement, run focused and existing regression tests, record evidence. Check Bonjour/Avahi interoperability and IPv4-only, IPv6-only, dual-stack and independent-link topologies as applicable.
- M02 may need socket metadata or prefix access; M13 may need resolver.atcp integration. No other concrete AROSTCP change identified yet. Do not reopen broad stack development; prefer existing APIs. TLS/crypto dependencies for later extensions are not inherently stack changes.
- Before declaring completeness, perform a final requirement-by-requirement review of RFC 6762 and 6763; add any confirmed missing behavior to this roadmap rather than treating this initial inventory as exhaustive.

## Normative references

[RFC 6762](https://www.rfc-editor.org/rfc/rfc6762), [RFC 6763](https://www.rfc-editor.org/rfc/rfc6763), [RFC 2782](https://www.rfc-editor.org/rfc/rfc2782), [RFC 2136](https://www.rfc-editor.org/rfc/rfc2136), [RFC 3007](https://www.rfc-editor.org/rfc/rfc3007), [RFC 8945](https://www.rfc-editor.org/rfc/rfc8945), [RFC 8490](https://www.rfc-editor.org/rfc/rfc8490), [RFC 8765](https://www.rfc-editor.org/rfc/rfc8765), [RFC 8766](https://www.rfc-editor.org/rfc/rfc8766), [RFC 9665](https://www.rfc-editor.org/rfc/rfc9665).
