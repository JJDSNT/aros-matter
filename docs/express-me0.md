# ME0 — platform and reference bench

Status on 2026-12-15. Hosted platform smoke checks, isolated IPv6/DNS-SD checks and physical S505D commissioning and On/Off from the Linux reference controller completed. The AROS guest's physical LAN path and gate acceptance remain pending.

| Area | Existing evidence | Remaining check |
|---|---|---|
| Hosted x86_64 and C++ | Active pair `2026-12-12-37ec9a91d0-image`, AROS `37ec9a91d0019d6b86d0e383377b3b87d8c6763e`, GCC 10.5.0, binutils 2.32. The pair's `qualification/` records boot, constructors, threads, exception propagation and RAII. | Pin this pair for the first bench run. Matter SDK compatibility belongs to ME1. |
| AROSTCP and IPv6 | The [IPv6 suite](../tests/ipv6/README.md) passed three local cases and eight AROS–Linux link cases on the pinned pair. | Verify traffic with an independent peer on the device LAN. |
| DNS-SD | The pinned guest ran `mdnsd` and used `dnssd.library 1.0` to browse and resolve a synthetic commissioning service over scoped IPv6. | Repeat browse and resolve with the S505D and reference controller on the device LAN. |
| Entropy and timers | On the pinned guest, `GetEntropy` returned two distinct 32-byte blocks and reported the software source flag. [uptime_mono](../tests/stack/uptime_mono.c) recorded 2,370,790 uptime reads with zero backwards steps or jumps greater than 0.5 s. Historical hosted logs record [9 entropy API and stress tests](../AI_context/evidence/issue-0011-a/hosted-entropy.txt) and [2 AROSTCP timer tests](../AI_context/evidence/2026-11-30-b32-timers/hosted-base-1.txt), all passing. | Verify timer request delivery and qualify entropy for the selected Matter crypto backend. The smoke check establishes that the API returns data on this boot. |

The local probes ran in two writable overlays of the pinned reference guest under Xvfb. The IPv6 command was `C:ipv6test lo0 local.unicast local.join-semantics local.reuseport-bind` after starting AROSTCP and finished with `done 0`. The entropy probe opened `entropy.resource`, called `GetEntropy` twice and logged return lengths, flags and whether blocks differed. It did not log entropy bytes. The timer command was `C:uptime_mono 5`.

## Isolated AROS–Linux link

The pinned guest ran in an overlay in a private network namespace. The Linux peer used TAP `aros0` with `fe80::1`, and AROSTCP attached it as `eth0`. The command `C:ipv6test eth0 link.linklocal link.send-mcast-if link.send-scopeid link.recv-joined link.pktinfo link.recv-scopeid link.nd-reachable matter.group-send` finished with `done 0`. All five host-side expectations passed. Linux received both mDNS-group datagrams from UDP 5353 and both Matter-group test datagrams from UDP 5540, and its scoped IPv6 ping reached AROS.

In a separate boot on the same topology, the Linux fixture sent PTR, SRV, TXT and AAAA records to `ff02::fb:5353`. `C:dnssd -B _matterc._udp` showed `Bench` with `fe80::1%2`, port `5540` and TXT `D=384`. `C:dnssd -L Bench _matterc._udp` resolved `matter-bench.local:5540` with the same scoped address and TXT. The fixture exercised DNS-SD discovery on the isolated link. The physical S505D and Matter commissioning were outside this run.

## Reference bench

Candidate device: TP-Link Tapo S505D, a Matter-certified wall dimmer that controls a connected light over 2.4 GHz Wi-Fi. It can serve as a physical On/Off test target. Hardware revision, firmware and current Wi-Fi setup remain to be confirmed. The Express acceptance criteria still specify a Matter light. [TP-Link S505D specifications](https://www.tp-link.com/us/home-networking/smart-switch/tapo-s505d/)

The owner confirmed that the S505D is connected to Wi-Fi, controls the light from the Tapo app and exposes a Matter setup QR code. Open the temporary commissioning window immediately before testing on-network discovery and pairing. If it is already in another Matter ecosystem, that controller can also open a commissioning window. [TP-Link multi-controller setup](https://www.tp-link.com/us/support/faq/3573/)

The WSL host check (`ip -brief address`, `ip -6 route`) showed an IPv6 link-local address and route on virtual `eth0`. It did not establish whether the guest can reach the physical device link. IPv6 link-local connectivity is sufficient for the corresponding same-link checks when multicast reaches both peers and link scopes are preserved.

`wslinfo --networking-mode` reported `nat`. A baseline Avahi browse for `_matterc._udp` and `_matter._tcp` returned no instances. With the owner reporting 13 minutes left on the Tapo commissioning timer, a 15-second WSL Avahi browse for `_matterc._udp` also returned no instances. A separate query from the Windows Wi-Fi interface received no unicast reply over IPv4 or IPv6. Discovery remains unverified. The Windows query did not listen for multicast responses.

A follow-up Windows-native probe joined UDP 5353 on `224.0.0.251` and `ff02::fb` on the Wi-Fi interface and listened for five seconds per address family after each query. The `_matterc._udp.local` run received zero IPv4 and four IPv6 mDNS response packets, with no `_matterc` observed. A control run querying `_services._dns-sd._udp.local` received 14 IPv4 and 10 IPv6 mDNS response packets. Counts include unrelated multicast responses. This establishes that the Windows listener receives mDNS on both address families. The Tapo timer was not reconfirmed for this follow-up, so the result does not establish whether the device advertised during an active window.

With 10 minutes left on the confirmed Tapo timer, a repeat Windows probe received no responses to `_matterc._udp.local` over either address family. The separate `_matter._tcp.local` query received five Matter-matching response packets over IPv4 and five over IPv6. These counts are packets, not distinct devices. The operational advertisements were not attributed to the S505D.

A subsequent Windows probe matched one IPv4 source and one scoped IPv6 link-local source of `_matter._tcp.local` responses to the S505D using the owner-supplied MAC and the Windows neighbor table. The dimmer therefore responded to operational Matter discovery on the physical Wi-Fi link over both address families. WSL also received two IPv4 ICMP replies from the dimmer. The guest's IPv6 and multicast paths, commissioning discovery and controller operation still require verification.

[ISSUE-0007](../AI_context/issues/ISSUE-0007.md) identifies `chip-tool` with `lighting-app` as the Linux reference bench. The Canonical `chip-tool` stable snap `v1.5.1.0+snap` (amd64 revision 315) was downloaded and extracted into the private workspace. Its executable SHA-256 is `3658b68d4de751d020921c29fb7322206dfeb6f6d799bd1d03fc99bafb56f962`. The upstream version tag `v1.5.1.0` resolves to `abcc720b48c5e59c0edcfe65c516f76ca9448aa3`. This identifies the Linux reference version. Selection of the AROS port revision remains part of ME1. [Reference controller guide](https://project-chip.github.io/connectedhomeip-doc/development_controllers/chip-tool/chip_tool_guide.html)

The extracted binary started its controller under WSL using a private `--storage-directory`. A 20-second `discover commissionables --discover-once false` run in NAT mode did not report a device, with no confirmed active commissioning window during the run. Pairing and On/Off validation are pending. [Microsoft WSL networking](https://learn.microsoft.com/windows/wsl/networking)

With the owner's approval, WSL was restarted with `networkingMode=mirrored`. `wslinfo --networking-mode` returned `mirrored`. On Linux, Avahi discovered the S505D under `_matter._tcp` on IPv6 `eth0`, resolved its SRV endpoint to port 5540, and resolved the target's AAAA record to its link-local address. A scoped IPv6 ping received two replies.

During a fresh Tapo pairing window in mirrored mode, Avahi resolved `_matterc._udp` on IPv4 and IPv6 to the S505D. In the same window `chip-tool discover commissionables` independently reported the dimmer as commissionable, with vendor ID 4488, product ID 514, commissioning mode 1 and port 5540.

The first physical pairing attempt reached device attestation and retrieved the device certificates. It stopped because the controller lacked the production PAA matching the intermediate certificate's authority key identifier. The controller disarmed the fail-safe during cleanup. The matching TP-Link Matter PAA was downloaded from the [CSA production DCL](https://on.dcl.csa-iot.org/), verified against the expected key identifier and checked with OpenSSL. Its SHA-256 fingerprint is `0d5d74ec2a4cbc5c44aedefa095ffb2f804a0bfcd7c4af546bed94fc2c257e21`.

With that root loaded, `chip-tool` completed attestation verification and commissioned node 505. A new controller process read `Descriptor.PartsList` from endpoint 0 and found endpoint 1. Separate authenticated controller invocations read `OnOff = TRUE`, issued `Off`, read `FALSE`, issued `On` and read `TRUE` again. The dimmer reported its original state after the test. This verifies the Linux reference control path and reuse of the saved fabric across CLI invocations.

## AROS on the physical LAN

Two temporary child interfaces of the WSL mirrored Wi-Fi interface were tested in a separate namespace. With macvlan, IPv6 neighbor discovery for the S505D stayed incomplete and both pings timed out. With IPvlan L2 sharing the parent's MAC, Linux resolved the dimmer's neighbor entry and received both scoped IPv6 ping replies.

The pinned AROS guest opened `eth.device` on the IPvlan interface, brought it up and emitted IPv6 mDNS queries for `_matter._tcp.local`. With Linux explicitly joined to `ff02::fb` on the child, simultaneous IPv6 UDP/5353 captures recorded four guest queries on the child and the same four on the parent. The parent received three mDNS response packets from the S505D during this run. The child received zero from the dimmer and the AROS browse produced zero additions. A separate native Avahi control resolved the dimmer and the parent captured a response from it. The observed failure is inbound delivery from the mirrored parent to the IPvlan child for this setup. AROS physical discovery requires a guest network path that delivers the LAN multicast replies. Both temporary child interfaces and the namespace were removed.

1. Record the Matter device's hardware revision, firmware and supported commissioning transports. Keep setup codes and fabric credentials out of the repository and test logs.
2. Record the physical LAN, the AROS guest's path to it and the reference controller's version. Confirm bidirectional scoped IPv6 UDP and mDNS on the selected guest interface before diagnosing discovery or commissioning.
3. Use the reference controller to discover the light and verify the supported commissioning path, then read and change the actual On/Off state. Record the observed behavior and keep the light available for subsequent AROS commissioning.
4. Record the pinned pair, commands, results and any gap that blocks ME1 or ME2. Confirm entropy and timer availability alongside the networking checks before closing ME0.
