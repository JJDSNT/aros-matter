# ME1 — native Matter SDK port

The AROS port follows the existing [ISSUE-0003](../AI_context/issues/ISSUE-0003.md) pin of connectedhomeip `v1.6.1.0` (`3bcdd56ba54fb88b2afb4bfef575014671df7aa7`). The hosted target uses the qualified x86_64 pair `2026-12-12-37ec9a91d0-image` and GCC 10.5.0. The Linux reference controller remains the independent `v1.5.1.0` build.

## Native crypto

The pinned SDK's mbedTLS PAL and certificate PAL compiled and linked with C++17. The original `TestChipCryptoPAL` suite ran in hosted AROS with mbedTLS 3.6.7 and native AROS hooks for `entropy.resource` and monotonic time. The result was **71 passed, 3 skipped, zero failures**. Passing cases include the SPAKE2+ RFC vectors, P-256 ECDH and ECDSA, HKDF-SHA256, AES-CCM, and CSR generation and verification. The mbedTLS backend skipped two deterministic ECDSA tests and `InitializeFromBitsOrReject`.

The [native test builder](../tests/crypto-host/build-aros.py) generates the SDK's ASN.1 OID header, reuses the [crypto harness](../tests/crypto-host/README.md), and builds a private static mbedTLS archive with the four PBKDF2 and CSR options already selected in ISSUE-0003. The central SDK remains read-only. The test does not exercise controller storage, network sessions or the platform event loop.

## Socket and event-loop build probes

With the harness's socket configuration, AROS GCC accepted `SystemLayerImplSelect.cpp` in a syntax-only build. `InetInterface.cpp` stopped at the missing POSIX `ifaddrs.h`. `UDPEndPointImplSockets.cpp` first exposed the AROS header ordering requirement (`sys/socket.h` before `net/if.h`). Including the socket types first exposed missing POSIX declarations for calls such as `bind`, `setsockopt` and `sendmsg`, along with interface-name and address-string constants. Use AROS's native `bsdsocket.library` and interface enumeration contracts for this adaptation. The select compilation only establishes header compatibility.

The [AROS socket context](../ports/connectedhomeip/aros/SocketContext.cpp) owns a task-local `bsdsocket.library` base, binds errors to that task's `errno`, and fills BSD address lengths for SDK callers. It preserves the caller's scatter/gather vectors because AROSTCP advances them during transfer. The [native probe](../tests/ipv6/matter-sockets.cpp) passed in the pinned guest. It verified loopback datagrams with `sendmsg` and `recvmsg`, IPv6 packet info in both directions, `WaitSelect` readiness, an empty nonblocking read with `EWOULDBLOCK`, and a wakeup through an Exec signal in the same wait API.

A scratch copy of the pinned SDK's `UDPEndPointImplSockets.cpp` also compiled to an AROS object after routing its POSIX calls through this context and providing the AROS header and interface-name compatibility definitions. That compile probe leaves the controller's context accessor unresolved. The upstream source stays unchanged and the adapted endpoint is not yet linked into an AROS controller.

## Remaining controller work

- Connect the native socket context and Exec wakeup to the SDK's controller task and select loop. Replace the interface-enumeration dependency on `ifaddrs.h` and qualify scoped IPv6 UDP and timer deadlines in the linked controller slice.
- Implement the SDK's platform storage interface with restart and failure checks, then link the controller slice with the qualified crypto backend.
- Use the [ME0 bench](express-me0.md) for native discovery and authenticated controller checks once the controller runs.
