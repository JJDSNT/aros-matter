Thanks for the review, all points are addressed:

1. The storage fixes are split out to #2712 (a single 249-byte name buffer in `struct BtHardware`, no `bth_WantedName`). This PR now only applies a changed `BGCA_LocalName` to the running radios.
2. The host name tracking is gone. The naming is as before (configured name, else `HOSTNAME` as it is, else "AROS"), and `GetVar()` now uses `GVF_GLOBAL_ONLY`.
3. `bth_OwnName` and the precedence logic are gone. `BHA_LocalName` and `BTPRI_SETLOCALNAME` are as on master.
4. `btSetAttrs()` sends `BTPRI_SETLOCALNAME` to each radio when `BGCA_LocalName` changes. It sends the new name, or the default when the name is cleared, using the same rule as `btEnumerateHardware()`.

Both PRs were tested on hosted x86_64 against the virtual radio. The results are in the descriptions.
