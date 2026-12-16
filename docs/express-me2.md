# ME2 — native Matter discovery

[MatterDiscovery](../ports/connectedhomeip/aros/MatterDiscovery.h) uses AROS `dnssd.library` to browse `_matterc._udp` and `_matter._tcp`. Browse results carry the instance label and interface. Resolution is constrained to that interface and returns the SRV host and port, addresses on that link, and TXT metadata parsed by connectedhomeip. The functions are synchronous and bounded for use from an owning AROS task.

The hosted test uses a Linux peer on an isolated TAP. It checks commissioning TXT fields and a scoped IPv6 address, then resolves an operational service and sends a UDP echo to the advertised address, scope and port. Both services are synthetic. The operational echo establishes reachability of the resolved destination.

Build with [build-discovery-test.sh](../ports/connectedhomeip/aros/build-discovery-test.sh), passing the pinned connectedhomeip checkout, qualified hosted pair and registered output directory. Run [run-matter-discovery.sh](../tests/ipv6/run-matter-discovery.sh) with the resulting binary, pair and output directory.

The [ME1 session runner](express-me1.md#case-over-ipv6) also advertises its responder using the native DNS-SD stack on the private TAP. The initiator matches the commissioning discriminator from the manual setup code and builds the operational instance name from its fabric and the responder node ID. PASE and CASE use the resolved link-local IPv6 address, SRV port and interface. After reboot, the test rediscovers the operational service before setting up fresh CASE sessions and exercising OnOff.

The AROS initiator and responder in the session runner share a guest. A separate [PASE interoperability test](express-me1.md#linux-reference-pase) uses the Linux reference commissioner across the TAP. Validation with AROS as commissioner against an independent responder and with the S505D remains pending. The [ME0 LAN notes](express-me0.md) record the WSL multicast workaround used with the physical dimmer.
