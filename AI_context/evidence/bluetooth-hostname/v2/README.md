# #2709 v2 and #2712, after Kal's review (2026-12-12)

The files one level up are the evidence for v1, the host name tracking that the maintainer declined. They are kept as the record of B93.

- `btname-*.txt`: `tests/bluetooth/btname.c` (v2 rules) on master `37ec9a91d0` (before) and with #2709 (after).
- `btnamerace-after.txt`: `tests/bluetooth/btnamerace.c`. Name changes in a loop while another process adds and removes the radio 30 times.
- `btnamebuf-*.txt`: `tests/bluetooth/btnamebuf.c` on master and with #2712. The pointer stability is shown. The `bth_WantedName` leak is not measured: B100 hides it.
- `pr-2709.md`, `pr-storage.md`, `reply-kal.md`: the published texts.
