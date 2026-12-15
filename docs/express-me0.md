# ME0 — platform and reference bench

Status on 2026-12-15. Platform evidence reviewed. Reference bench and gate acceptance pending.

| Area | Existing evidence | Remaining check |
|---|---|---|
| Hosted x86_64 and C++ | Active pair `2026-12-12-37ec9a91d0-image`, AROS `37ec9a91d0019d6b86d0e383377b3b87d8c6763e`, GCC 10.5.0, binutils 2.32. The pair's `qualification/` records boot, constructors, threads, exception propagation and RAII. | Pin this pair for the first bench run. Matter SDK compatibility belongs to ME1. |
| AROSTCP and IPv6 | The [IPv6 suite](../tests/ipv6/README.md) covers scoped link-local UDP, multicast in both directions, packet info and membership. The [project tracker](../AI_context/current_state.md) records integration of the stack fixes. | Run focused unicast and multicast cases on the pinned pair and verify the guest can exchange traffic with an independent peer on the device LAN. The suite's isolated TAP topology only exercises its own link. |
| DNS-SD | The [review fixtures](../tests/mdns/review/README.md) and [native discovery roadmap](mdns-dnssd-roadmap.md) document the existing implementation and pending work. | Check the installed library and daemon on the pinned pair. Observe browse and resolve from the guest on the device LAN, including PTR, SRV, TXT, AAAA and interface scope. Record any gap for ME2. |
| Entropy and timers | Historical hosted logs record [9 entropy API and stress tests](../AI_context/evidence/issue-0011-a/hosted-entropy.txt) and [2 AROSTCP timer tests](../AI_context/evidence/2026-11-30-b32-timers/hosted-base-1.txt), all passing. | Confirm usable entropy and monotonic timer delivery on the pinned image. The historical logs cover their own build revisions and test paths. |

## Reference bench

Candidate device: TP-Link Tapo S505D, a Matter-certified wall dimmer that controls a connected light over 2.4 GHz Wi-Fi. It can serve as a physical On/Off test target. Hardware revision, firmware and current Wi-Fi setup remain to be confirmed. The Express acceptance criteria still specify a Matter light. [TP-Link S505D specifications](https://www.tp-link.com/us/home-networking/smart-switch/tapo-s505d/)

The owner confirmed that the S505D is connected to Wi-Fi, controls the light from the Tapo app and exposes a Matter setup QR code. Open the temporary commissioning window immediately before testing on-network discovery and pairing. If it is already in another Matter ecosystem, that controller can also open a commissioning window. [TP-Link multi-controller setup](https://www.tp-link.com/us/support/faq/3573/)

The WSL host check (`ip -brief address`, `ip -6 route`) showed an IPv6 link-local address and route on virtual `eth0`. It did not establish whether the guest can reach the physical device link. IPv6 link-local connectivity is sufficient for the corresponding same-link checks when multicast reaches both peers and link scopes are preserved.

`wslinfo --networking-mode` reported `nat`. A baseline Avahi browse for `_matterc._udp` and `_matter._tcp` returned no instances. With the owner reporting 13 minutes left on the Tapo commissioning timer, a 15-second WSL Avahi browse for `_matterc._udp` also returned no instances. A separate query from the Windows Wi-Fi interface received no unicast reply over IPv4 or IPv6. Discovery remains unverified. The Windows query did not listen for multicast responses.

A follow-up Windows-native probe joined UDP 5353 on `224.0.0.251` and `ff02::fb` on the Wi-Fi interface and listened for five seconds per address family after each query. The `_matterc._udp.local` run received zero IPv4 and four IPv6 mDNS response packets, with no `_matterc` observed. A control run querying `_services._dns-sd._udp.local` received 14 IPv4 and 10 IPv6 mDNS response packets. Counts include unrelated multicast responses. This establishes that the Windows listener receives mDNS on both address families. The Tapo timer was not reconfirmed for this follow-up, so the result does not establish whether the device advertised during an active window.

With 10 minutes left on the confirmed Tapo timer, a repeat Windows probe received no responses to `_matterc._udp.local` over either address family. The separate `_matter._tcp.local` query received five Matter-matching response packets over IPv4 and five over IPv6. These counts are packets, not distinct devices. The operational advertisements were not attributed to the S505D.

A subsequent Windows probe matched one IPv4 source and one scoped IPv6 link-local source of `_matter._tcp.local` responses to the S505D using the owner-supplied MAC and the Windows neighbor table. The dimmer therefore responded to operational Matter discovery on the physical Wi-Fi link over both address families. WSL also received two IPv4 ICMP replies from the dimmer. The guest's IPv6 and multicast paths, commissioning discovery and controller operation still require verification.

[ISSUE-0007](../AI_context/issues/ISSUE-0007.md) records a working isolated TAP link and identifies `chip-tool` with `lighting-app` as the Linux reference bench. The baseline pairing and On/Off run are pending, and `chip-tool` was absent from the host PATH. Use the reference bench to establish the controller baseline and the physical Wi-Fi light to verify the Express setup.

1. Record the Matter device's hardware revision, firmware and supported commissioning transports. Keep setup codes and fabric credentials out of the repository and test logs.
2. Record the physical LAN, the AROS guest's path to it and the reference controller's version. Confirm bidirectional scoped IPv6 UDP and mDNS on the selected guest interface before diagnosing discovery or commissioning.
3. Use the reference controller to discover the light and verify the supported commissioning path, then read and change the actual On/Off state. Record the observed behavior and keep the light available for subsequent AROS commissioning.
4. Record the pinned pair, commands, results and any gap that blocks ME1 or ME2. Confirm entropy and timer availability alongside the networking checks before closing ME0.
