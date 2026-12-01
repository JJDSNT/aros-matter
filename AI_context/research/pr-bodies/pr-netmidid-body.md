entropy.resource is the C runtime's; programs have `arc4random()`. netmidid opened the resource itself: it takes its random values from the C runtime now.

They are identifiers: an SSRC, AppleMIDI's initiator token, the first sequence number, a product's instance ID. None is a key or a nonce, and none authenticates: netmidid turns down Network MIDI 2.0's authentication. `GetEntropy()` was best effort too. The token's and the SSRC's being hard to guess makes it harder to forge a reply; that is as good as it was.

Where there is no resource (m68k) it said so and went on with `rand()`; it is the C runtime's fallback now, and it is not said, since `arc4random()` does not tell.

**After #2464.** Where there is no resource the C runtime's fallback on master begins two calls alike, and the instance ID is made of two: `71200dcd71200dc5`. With #2464: `e90211c81b644e08`. Where there is the resource it depends on nothing.

## Validation

Hosted linux-x86_64, two boots each: an AppleMIDI invitation from Linux is answered with its token and a different SSRC in each boot, with the resource and without it. Network MIDI 2.0 instance IDs, two boots each:

| | IDs |
|---|---|
| with the resource | 2f78209f575b657c, 0bf844c0bddf9c5a |
| without it, master's C runtime | 71200dcd71200dc5, 3005049e30050496 |
| without it, #2464's | e90211c81b644e08, 29548b8e7ae3884e |
| without it, netmidid of master (`rand()`) | 8609a08b121e002d, 056541ef376697ca |

Not tested: m68k; real hardware.

