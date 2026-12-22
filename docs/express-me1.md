# ME1 — native Matter SDK port

The AROS port follows the existing [ISSUE-0003](../AI_context/issues/ISSUE-0003.md) pin of connectedhomeip `v1.6.1.0` (`3bcdd56ba54fb88b2afb4bfef575014671df7aa7`). The hosted target uses the qualified x86_64 pair `2026-12-12-37ec9a91d0-image` and GCC 10.5.0. The Linux reference controller remains the independent `v1.5.1.0` build.

## Native crypto

The pinned SDK's mbedTLS PAL and certificate PAL compiled and linked with C++17. The original `TestChipCryptoPAL` suite ran in hosted AROS with mbedTLS 3.6.7 and native AROS hooks for `entropy.resource` and monotonic time. The result was **71 passed, 3 skipped, zero failures**. Passing cases include the SPAKE2+ RFC vectors, P-256 ECDH and ECDSA, HKDF-SHA256, AES-CCM, and CSR generation and verification. The mbedTLS backend skipped two deterministic ECDSA tests and `InitializeFromBitsOrReject`.

The [native test builder](../tests/crypto-host/build-aros.py) generates the SDK's ASN.1 OID header, reuses the [crypto harness](../tests/crypto-host/README.md), and builds a private static mbedTLS archive with the four PBKDF2 and CSR options already selected in ISSUE-0003. The central SDK remains read-only. The test does not exercise controller storage, network sessions or the platform event loop.

## Socket and event-loop build probes

With the harness's socket configuration, AROS GCC accepted `SystemLayerImplSelect.cpp` in a syntax-only build. `InetInterface.cpp` stopped at the missing POSIX `ifaddrs.h`. `UDPEndPointImplSockets.cpp` first exposed the AROS header ordering requirement (`sys/socket.h` before `net/if.h`). Including the socket types first exposed missing POSIX declarations for calls such as `bind`, `setsockopt` and `sendmsg`, along with interface-name and address-string constants. Use AROS's native `bsdsocket.library` and interface enumeration contracts for this adaptation. The select compilation only establishes header compatibility.

The [AROS socket context](../ports/connectedhomeip/aros/SocketContext.cpp) owns a task-local `bsdsocket.library` base, binds errors to that task's `errno`, and fills BSD address lengths for SDK callers. It preserves the caller's scatter/gather vectors because AROSTCP advances them during transfer. The [native probe](../tests/ipv6/matter-sockets.cpp) passed in the pinned guest. It verified loopback datagrams with `sendmsg` and `recvmsg`, IPv6 packet info in both directions, `WaitSelect` readiness, an empty nonblocking read with `EWOULDBLOCK`, and a wakeup through an Exec signal in the same wait API.

The [UDP endpoint patch](../ports/connectedhomeip/aros/udp-endpoint.patch) routes the pinned SDK's socket operations through the owning select layer's context. The [system test builder](../ports/connectedhomeip/aros/build-system-test.sh) applies it to a scratch copy and links the actual SDK endpoint manager, UDP endpoint and packet buffers.

The [select-layer patch](../ports/connectedhomeip/aros/system-layer.patch) gives the AROS build of the SDK's `LayerImplSelect` its own socket context. It waits on that context's descriptors and a task-owned Exec signal in one `WaitSelect` call. Worker tasks can notify the loop without sharing the owner's socket base. The [system test builder](../ports/connectedhomeip/aros/build-system-test.sh) applies the patch to two scratch copies of the pinned SDK sources and links the real SDK select layer, timers and clock with the AROS port. It takes the SDK path, hosted pair and private output directory. Stage the resulting `matter-system-layer` in `C:` in a private hosted overlay, start AROSTCP, and run the executable.

The linked SDK test passed on hosted AROS. It dispatched an 80 ms timer, woke promptly when another task signaled it, and invoked the registered UDP readability callback. The separate socket probe also passed a worker-task wakeup and a timed wait with no socket traffic. The SDK endpoint exchanged a datagram over IPv6 loopback and a scoped link-local datagram with a Linux echo peer on a private TAP. The callback checked the payload, source and destination addresses and ports, and interface index. Use [run-matter-udp.sh](../tests/ipv6/run-matter-udp.sh) with the built test binary, the same hosted pair and a registered output directory to reproduce both cases. This build targets IPv6 only. SDK interface iterator integration and authenticated Matter exchanges are still pending.

## IPv6 interface enumeration

AROSTCP has a private `getifaddrs(struct ifaddrs **, struct SocketBase *)`, used by its interface name/index helpers. The hosted SDK does not export the conventional `getifaddrs()` and `freeifaddrs()` API. The private implementation uses ioctls because AROSTCP lacks the routing sysctl interface dump, and its IPv6 entries leave the netmask unset. The Matter SDK's BSD iterator expects a netmask when calculating prefix length. Publishing the existing private routine as-is would leave that caller contract unmet. [AROSTCP interface ioctls](https://github.com/aros-development-team/AROS/wiki/AROSTCP) · [BSD getifaddrs contract](https://man.openbsd.org/getifaddrs.3)

The port's [IPv6 snapshot](../ports/connectedhomeip/aros/InterfaceSnapshot.cpp) uses `SIOCGLIFADDR`, `SIOCGIFINDEX`, `SIOCGIFFLAGS` and `SIOCGIFAFLAG_IN6` on the native socket context. It records address flags and supplies the native interface index as the zone for link-local addresses. On failure it retains the previous snapshot. It does not report prefixes because the existing IPv6 mask ioctl selects the interface's first address. The hosted probe passed with 20 IPv6 addresses, including 18 aliases on a private TAP. This exceeds the initial 16-entry buffer and verifies that the snapshot grows without dropping the aliases.

A public BSD-compatible API remains a separate AROS contribution. It needs an agreed header and allocator/free contract, complete variable-length snapshots, and accurate IPv4 and IPv6 masks for aliases. The `aros-mdns` repository remains untouched because the current gap and proposed public API belong to the AROSTCP/SDK boundary.

## Persistent storage

[FileStorage](../ports/connectedhomeip/aros/FileStorage.cpp) implements the SDK's synchronous `PersistentStorageDelegate` in a private directory owned exclusively by the controller task. Keys are hex-encoded so that separators and case do not alias. Each key has two generation slots. The delegate flushes and closes a staging file before publishing it to the inactive slot, leaving the current generation readable throughout a failed update. Deletion publishes a tombstone and attempts to remove the obsolete value.

The [storage smoke test](../tests/matter-storage/run.sh) compiled against the pinned SDK and passed in three boots of the same private overlay. It verified binary and zero-length values, a maximum-length key, partial reads, replacement, retention of the committed value when publication was blocked, and deletion across reboot. Pass the pinned SDK checkout, hosted pair and existing private output directory to reproduce it.

These files use the caller's private storage directory and request owner-only permissions on creation. The delegate stores bytes without encryption and provides per-key commits. The hosted run verifies restart behavior and a blocked update. Physical power-loss durability and secure erasure are unqualified.

The SDK's `PersistentStorageOperationalKeystore` also ran with this delegate and the native mbedTLS backend in three hosted boots. It generated a disposable operational key and CSR, rejected activation with a mismatched public key, committed the matching key and signed. After restarting, it signed with the saved key, and the original CSR public key verified the signature. Verification rejected a modified message. After removal and another reboot, signing returned an invalid-fabric error. The test logs report outcomes only. This uses the SDK's reference software keystore for bench keys and does not qualify production key protection or an operational CASE session.

Build this test with [build-aros.py](../tests/crypto-host/build-aros.py) and `--keystore`. Pass the resulting `test-keystore` binary as the fourth argument to [the three-boot runner](../tests/matter-storage/run.sh).

## Fabric table and operational certificates

The SDK's `FabricTable`, `PersistentStorageOpCertStore` and operational keystore ran together on hosted AROS. A test-only CA issued an RCAC, ICAC and NOC for an SDK-generated CSR. The table committed the fabric and reverted a second pending fabric. After reboot it restored exactly one fabric with the expected fabric ID, node ID and vendor, recovered all three certificates and verified a signature against the public key in the recovered NOC. After deletion and another boot, the fabric, certificates and operational key were absent.

The [last-known-good-time patch](../ports/connectedhomeip/aros/last-known-good-time.patch) lets the SDK initialize and check its persisted time against the AROS firmware build timestamp. The test builder stamps the binary with UTC build time, or with `SOURCE_DATE_EPOCH` when provided, and the port converts it to the Matter epoch. The firmware timestamp is a lower bound for the SDK's last-known-good time.

Build with `build-aros.py --fabric` using the same inputs as the native crypto test. Pass `test-fabric` as the fourth argument to the three-boot runner. The bench uses disposable credentials and no controller session with a physical device.

## Secure session transport

`build-aros.py --sessions` builds the SDK's `TestSecureSession` and `TestSessionKeystore` suites plus an AROS IPv6 [secure UDP test](../tests/ipv6/matter-secure-udp.cpp). In hosted AROS, all seven tests passed. The UDP case derived initiator and responder keys with the SDK's ephemeral P-256 path, encrypted a real Matter packet with `SecureMessageCodec`, sent it between two native IPv6 sockets, and decoded the payload and exchange ID. Changing the authentication tag caused decryption to fail. The test supplies the two crypto contexts directly. It exercises encrypted packet transport with disposable keys and leaves CASE establishment and interoperability unverified.

Run the resulting `test-sessions` binary with [run-aros.sh](../tests/crypto-host/run-aros.sh), passing the same hosted pair and an existing registered output directory.

The first `CASESession.cpp` build hit missing AROS Device Layer types (`ChipDevicePlatformEvent` and `PlatformManagerImpl`). The [CASE scheduler patch](../ports/connectedhomeip/aros/case-scheduler.patch) routes Sigma work through the AROS select layer. A dedicated worker runs the background callback and uses the existing wakeup to return the completion to the Matter task. The hosted system-layer bench verified both task identities, drained pending work on shutdown and passed the existing timer and IPv6 UDP checks.

Run [build-case-objects.sh](../ports/connectedhomeip/aros/build-case-objects.sh) with the pinned SDK checkout, its generated `zzz_generated/app-common` directory, the qualified hosted pair and the registered output directory. It applies the patches to copies and compiles `CASESession.cpp` and `SessionManager.cpp` to AROS objects. Pass the dedicated output directory from `build-aros.py --fabric` as a fifth argument to link `test-case-link`, which includes CASE, session transport, exchanges, MRP and the fabric storage bench. Run that binary as the fourth argument to [the three-boot storage runner](../tests/matter-storage/run.sh).

The hosted configuration disables the ICD server and uses the session establishment delegate for completion. The AROS build omits the separate Device Layer event from `PairingSession::Finish` and runs System Layer lambda callbacks on the owner task. Address conversion uses the Roadshow-compatible vectors in AROSTCP's `bsdsocket.library`. Scoped interface lookups use the IPv6 snapshot for index-to-name and `SIOCGIFINDEX` for name-to-index, since the hosted stack does not implement `SIOCGIFNAME`.

The linked binary passed the write, read and deleted phases across three hosted boots. The network bench also passed IPv6 text conversion, scoped interface lookups, UDP and owner-task lambda execution.

### CASE over IPv6

Add `--handshake` after the fabric build directory to build `test-case-handshake`. Run it with [run-matter-case.sh](../tests/ipv6/run-matter-case.sh), passing the binary, qualified hosted pair and registered output directory. It boots a private guest with an isolated TAP and creates peers with separate file stores. The initiator uses [native DNS-SD discovery](express-me2.md) to obtain the responder's scoped IPv6 destination for PASE and CASE.

Before installing any fabric credentials, the bench uses the SDK's PASE implementation to reject an incorrect setup PIN without establishing a session. A new attempt with the PIN parsed from a manual setup code establishes PASE and carries an encrypted Echo round trip over native IPv6 UDP.

After PASE, the initiator sends two `CertificateChainRequest` commands to fetch the DAC and PAI, then sends `AttestationRequest` with a fresh nonce. The bench uses the SDK's Interaction Model Invoke builders, parsers and generated Operational Credentials command codecs over the encrypted IPv6 session. The responder signs with its session challenge. The initiator verifies the received response with its own challenge, the DAC/PAI/PAA chain and the signed Certification Declaration. The bench checks rejection when the development root is absent or the reported product ID, session challenge or nonce differs.

Both fabric tables are still empty at this point. The initiator sends `CSRRequest` and verifies the signed response against the attested DAC key, the PASE challenge and a fresh CSR nonce. A different nonce is rejected. The test CA issues a node certificate for the responder's CSR. The initiator sends `AddTrustedRootCertificate` and `AddNOC` over PASE, and the responder stages the certificates and IPK. The initiator installs its own credentials locally under the same CA.

The bench arms a fail-safe with `ArmFailSafe` over PASE and keeps the responder's fabric pending after `AddNOC`. The SDK ACL grants `Administer` access to the CASE subject named in `AddNOC`. The bench checks that `CommissioningComplete` is rejected over PASE. On the first attempt, the timer expires and the bench verifies removal of the fabric, pending key, IPK and ACL entry. On the second attempt, a third node with valid certificates for the same fabric establishes CASE and receives `UnsupportedAccess`. The administrator then establishes CASE, completes commissioning and exchanges an encrypted Echo request and response.

The bench uses the SDK's in-memory ACL delegate with `DefaultAclStorage` backed by AROS `FileStorage`. On fail-safe expiry it checks that the ACL record was deleted from disk. The runner boots the guest a second time with the same stores and establishes fresh CASE sessions with the restored fabrics and keys. The restored administrator passes the ACL check and receives `NoFailSafe` because commissioning already completed. The other CASE node still receives `UnsupportedAccess`.

The bench serves a subset of the commissioning commands with a dedicated responder. Its timer and rollback use the AROS System Layer and the SDK fabric and group stores. Production integration of the full General Commissioning server, discovery, production trust and revocation, and interoperability with a separate device remain to be tested.

### Linux reference PASE

[run-matter-pase-interop.sh](../tests/ipv6/run-matter-pase-interop.sh) starts an AROS responder and the Linux `chip-tool` reference commissioner on opposite sides of a private TAP. The reference binary is the `v1.5.1.0+snap` build recorded in [ME0](express-me0.md). Pass the handshake binary, the Linux executable, the qualified hosted pair and a registered output directory. The AROS responder advertises the commissioning instance and discriminator subtypes. The Linux commissioner discovers it and completes `pairing code-paseonly` with the disposable manual setup code. Both peers report PASE success.

The same handshake binary supports `initiate-pase <IPv6-link-local-address>` for the reverse direction using the [ME0 physical LAN bench](express-me0.md). The AROS initiator resolves the external peer through native DNS-SD and uses that destination for the SDK's PASE exchange. Physical PASE, subsequent CASE and an authenticated device read remain to be verified.

The interoperability test ends at PASE. Attestation, fabric installation and CASE with an independent commissioning implementation remain to be tested.

### Operational OnOff control

In the second boot, the administrator reads the root Descriptor `PartsList` and probes each listed endpoint's `ServerList`. The first endpoint serves Descriptor only. The controller discovers OnOff on the second endpoint and uses the returned ID to read `OnOff`, invoke `On`, `Toggle` twice and `Off`, and read the expected state after each command.

The test uses the SDK's Invoke and Read/Report messages over CASE. A second CASE node from the same fabric receives `UnsupportedAccess` for both the invoke and the read on that endpoint. The responder keeps a simulated light state in memory. LAN discovery and control of a physical device remain for the interoperability bench.

## Remaining controller work

- Connect the SDK's general interface iterators to the native snapshot. The UDP bench already uses the snapshot to select its scoped IPv6 interface.
- Exercise CASE against a separate commissioned Matter device and use the secure exchange for Interaction Model requests.
- Use the [ME0 bench](express-me0.md) for native discovery and authenticated controller checks once the controller runs.
