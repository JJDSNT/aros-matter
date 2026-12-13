Thanks, done. `OM_DISPOSE` now releases the pointer after `ReleaseSemaphore(&MonitorListSem)`, once the monitor is off the list.

I also checked the other way in: `ResetPointer()` calls `MM_SetPointerShape` under `MonitorListSem`, and the new obtain/release there takes the IBase lock too. Both of its callers already hold the IBase lock at that point: `InstallPointer()` takes it itself, and `int_RethinkDisplay()` either takes it or, from `OpenScreen()`, is called with it held. So that path keeps the IBase-then-`MonitorListSem` order.

The branch is rebased on master for the version conflict: intuition.library 50.30. This revision was run on hosted x86_64 only; the m68k results in the description are from the previous one.
