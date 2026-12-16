# Matter Express — roadmap

Date: 2026-12-15. Owner-requested planning reference. This is a proposed first functional delivery, not a claim of implementation or authorization to change current project priorities. The full Matter roadmap remains in force.

## Objective

A native Zune application on AROS discovers, commissions and controls a real Matter light over the local IP network, reads its actual On/Off state and retains operational credentials across restarts. No external Matter controller, proprietary bridge or cloud service is required for operational control.

Initial target: hosted x86_64 with the qualified central SDK/image pair, and a Matter-over-Wi-Fi light on an IPv6-capable network. Prefer on-network commissioning of an already connected device. Verify the actual light's commissioning capabilities early; if BLE is required to meet the physical-device acceptance goal, qualify that path or agree explicitly on an alternative device/setup with the owner. Thread border-router functionality, accessory mode and certification remain outside Express.

## Milestones

| Gate | Scope | Acceptance evidence |
|---|---|---|
| ME0 | Platform qualification and reference bench | Reuse existing AROSTCP, IPv6 UDP/multicast, DNS-SD, entropy, timers and C++ toolchain evidence; verify current pair, real LAN reachability and reference controller/device; identify remaining gaps. |
| [ME1](express-me1.md) | Official connectedhomeip SDK port | Pin SDK revision; compile/link/run required controller subset with native sockets, event loop, timers, storage and crypto. Qualify SPAKE2+, P-256, certificates and secure entropy against the selected mbedTLS version; no custom cryptographic primitives. |
| [ME2](express-me2.md) | Discovery | Browse and resolve commissionable and operational Matter services, including TXT/SRV and scoped IPv6 addresses; prefer dnssd.library where suitable, retain SDK minimal_mdns as a qualified alternative. |
| ME3 | Commissioning | Setup code, PASE/SPAKE2+, device attestation and trust policy, fabric creation, operational credentials, fail-safe completion and secure persistence; reject invalid credentials and handle failures without partial state. |
| ME4 | Operational control | CASE, secure exchanges, MRP and Interaction Model; discover endpoints and clusters; read OnOff and invoke On, Off and Toggle against a reference device and real light; verify actual state. |
| ME5 | Reusable controller API and CLI | Prefer native matter.library with explicit lifecycle, async operations, cancellation and error handling; matterctl discovers, commissions, lists, reads and controls a real light. Qualify reconnect and restart without recommissioning. API/ABI details remain subject to design review. |
| ME6 | Native Zune application | Device discovery, pairing, persistent device list, online/error status, real state display, On/Off/Toggle and responsive UI; demonstrate physical light control and recovery after AROS restart. |

ME6 is the Express completion boundary. All gates are pending formal acceptance. The [ME0 platform and reference bench record](express-me0.md) tracks the reviewed evidence and remaining checks. The [bring-up notes](express-bringup.md) collect the problems found and how the bench and port handle them. Do not artificially disable upstream capabilities or replace the full roadmap.

## Architecture and dependencies

Prefer official connectedhomeip and reusable AROS platform adaptations. Keep protocol and credential handling outside the Zune UI. Reuse bsdsocket.library, entropy.resource and existing mbedTLS infrastructure where qualified; evaluate SDK crypto compatibility (including the 2.28 versus 3.6.x differences noted in ISSUE-0003). Matter secure operational sessions are not TLS sessions; do not assume TLS server support is required for Matter. Use native DNS-SD where its contract meets discovery requirements. No dependency on libwebsockets, HTTP.library, QUIC or MQTT is expected for this scope. BLE is conditional on commissioning requirements, not operational control. Generic AROS fixes remain separate upstream candidates, not automatic changes.

## ME6 discovery UI

Provide a user-initiated scan/refresh for commissionable Matter devices using the qualified ME2 discovery path. Display discovered candidates separately from the persistent list of commissioned devices. Show the advertised friendly name, vendor/product identifiers and device type when available; use a meaningful fallback identifier when optional metadata is absent. Do not require a vendor/product name database or invent missing metadata.

Allow the user to select a candidate and initiate pairing through the manual setup-code flow. Match the supplied setup payload against discovery information as required by the SDK; discovery alone does not authenticate a device or expose its secret setup code. Keep scanning responsive and report progress, empty results and errors. Refresh the candidate list without duplicating entries or confusing discovered candidates with authenticated commissioned devices.

Qualify scan, selection and manual pairing with the real device. This is a refinement of ME6, not an additional milestone or a requirement to support new discovery transports.

## ME6 pairing input

Manual Matter setup-code entry is mandatory and must be qualified against the real device. QR-code image import is desirable but optional: evaluate the effort of integrating a reusable decoder (such as ZXing-C++) and implement it only if practical without delaying Express completion. Live webcam scanning is optional and conditional on qualified AROS UVC/capture support.

If QR input is deferred, the Zune UI may expose a disabled option explicitly labelled "Not implemented". Neither QR image import nor live scanning is an acceptance blocker. If implemented, decode locally, use the official SDK setup-payload parser and the same commissioning flow as manual entry, validate malformed or unsupported payloads, and qualify the implemented path. Never log setup codes or QR payloads. Keep capture and decoding separate from Matter protocol handling. This refines ME6 without adding a milestone.

## Final acceptance

- Discover and commission a real Matter light using its setup code, with an explicit attestation/trust policy. Qualify manual code entry in the Zune application. QR image import and live webcam scanning are optional and do not block Express acceptance.
- Physically turn it on and off from the Zune application and verify its reported state, not merely optimistic UI state.
- Recover from network interruption and report failures without freezing the UI.
- Restart AROS, restore the fabric and control the light without pairing again.
- Keep credentials protected, exclude secrets from logs and Git, and preserve reproducible evidence of success and negative tests.
- Demonstrate the native path without an external controller or cloud service during operation.

Use the central aros-sdk policy and persistent workspace workflow. Record the actual device, firmware, network topology, SDK revision and pair, test commands and evidence. m68k qualification remains separate until a suitable pair exists. Stop at ME6 for owner review before extending scope.

## Relationship to existing roadmap

ME0 maps to platform audit (M0); ME1 to SDK feasibility (M1); ME2 to discovery (M2); ME3 to commissioning (M3); ME4 to operational sessions (M4); ME5 extends useful controller (M5); ME6 adds the Zune delivery gate. Existing issues and upstream extraction work remain valid. See [architecture and research](architecture-and-research.md) and [current state](../AI_context/current_state.md).
