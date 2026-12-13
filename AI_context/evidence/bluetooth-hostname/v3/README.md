# #2709 v3, after Kal's second review (2026-12-13)

Review: https://github.com/aros-development-team/AROS/pull/2709#issuecomment-7672557721 (apply the name on BEHMB_CONFIGCHG in the event handler, not in btSetAttrsA(); split bSubmitCtrl() into send and wait).

Commit `dd4396e386` on `upstream/master` `bbb54dcced` (#2712 merged as 45.26; this one is 45.27). Tests from aros-matter `tests/bluetooth`, built with `~/aros-sdk/hosted-x86_64/current`, run with `tools/hosted-run.sh` on a copy of its `guest/`.

- `btname-before.txt`: guest (master `37ec9a91d0`): 6/13. The two new steps (configuration loaded / imported after the radio) fail: Kal's case.
- `btname-after.txt`: guest with this library: 13/13.
- `btnamerace-after.txt`: name changes while the radio is added and removed 30 times: finished.
- `btnamebuf-after.txt`: the #2712 storage test with this library: 4/4.
- `pr-2709.md`, `reply-kal.md`: texts for the PR body and the reply.
