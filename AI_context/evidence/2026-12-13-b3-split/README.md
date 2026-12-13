# B3 split into #2717 and #2731 (2026-12-13)

Kal's review of #2717 (https://github.com/aros-development-team/AROS/pull/2717#issuecomment-7672396744) asked for two PRs. Published:
- #2717 `43d3df28d0`: a SANA-II read is not lost for want of memory, with `tapsink`; 5.60/v0.99.
- #2731 `725b87b1a4`: the reassembly queues hold a share of the pool, and a cluster shortage drains them; 5.60/v0.99.
Both on upstream/master `0e8625602a` (#2714 is 5.59); whichever merges second moves to 5.61. Reply to Kal: https://github.com/aros-development-team/AROS/pull/2717#issuecomment-7675987233

They are independent (each fixes its own fault alone) and complementary (the whole B3 recipe recovers only with both).

Architectures qualified: hosted x86_64 (linux-x86_64) only, pair `~/aros-sdk/hosted-x86_64/current` (guest image `37ec9a91d0`) with each variant's whole AROSTCP module set and its own `netstat` copied over a copy of the image. m68k not built nor measured.

- `fill-master.txt`, `fill-rx.txt`: `run-fill.sh` (tapsink + `fill.py` + ping 180 s). master: deaf from 10 s, 128 lost reads; #2717: 20/20 throughout, pool back to 256.
- `holes-master.txt`: `run-holes.sh` on master: pool 1599/1600 from the holes alone, 128 lost reads, nothing acknowledged.
- `holes-reass-nofill.txt`: #2731 alone, holes only: bound at 383/416, no read lost, 20/20 acknowledged (2 with queued data, 18 hole only).
- `holes-reass.txt`: #2731 alone, whole recipe: drain 7 calls, pool down to 128 after the shortage, but 128 reads lost (the #2717 fault), no ack.
- `holes-both.txt`: #2717 + #2731: drain 30 calls, 20 hole-only acks, no read lost, pool back to 276.
- `suite-rx.txt`, `suite-reass.txt`: cunit-net, 76 suites, both CUnit runs, no failures, each branch.
- `pr-2717.md`, `pr-reass.md`, `reply-kal.md`: the published texts. `run-*.sh`, `fill.py`, `holes.py`: the harness (paths are this machine's scratchpad).
- Watchdog check (instrumented build) is from the earlier run on `bf15aedc01`, same code; not repeated.
