Thanks for the review. All points are done:

1. Split. The storage fixes are in their own PR, #NNNN. This PR now only applies a changed `BGCA_LocalName` to the running radios. The LE-only naming and the prefs help text are gone.
2. The host name tracking is removed: no notification on `ENV:HOSTNAME`, no sequence counters, no cut to the first label. The naming is as before: the configured name, else `HOSTNAME` as it is, else "AROS". `GetVar()` now uses `GVF_GLOBAL_ONLY`.
3. `bth_OwnName` and the precedence logic are removed. `BHA_LocalName` and `BTPRI_SETLOCALNAME` are as on master.
4. `btSetAttrs()` sends `BTPRI_SETLOCALNAME` to each radio when `BGCA_LocalName` changes: the new name, or the `HOSTNAME`/"AROS" default when it is cleared. The rule is shared with `btEnumerateHardware()` through `bApplyLocalName()`.
5. #NNNN holds a single 249-byte buffer in `struct BtHardware`, and `bth_WantedName` is dropped.
