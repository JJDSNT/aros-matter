# #2437 (B90, intuition: a monitor keeps a reference to the pointer it shows) - Kal's review of 2026-12-13

Request: in MonitorClass__OM_DISPOSE the pointer was released with
MonitorListSem held exclusively; ReleaseSharedPointer() takes the IBase lock
and int_RethinkDisplay() takes IBase then MonitorListSem -> possible deadlock.
Release after ReleaseSemaphore(&MonitorListSem).

Change: 782acf0ebe -> 2869646a0c (review/intuition-monitor-pointer in
~/AROS-b90, Claude's worktree per the user; built in ~/aros-build-sdk-37ec9a9).
Rebased on master ac8f8469ba
(needed: intuition.conf conflict, master at 50.29) -> 50.30. The release
moved after ReleaseSemaphore(); commit message says why. noreply author and
committer.

Other path checked: ResetPointer() calls MM_SetPointerShape under
MonitorListSem (shared); its callers hold the IBase lock (InstallPointer()
takes it; int_RethinkDisplay() takes it or is called from OpenScreen()'s
action with it held). DisplayDriverNotify() and ShutdownScreen() hold
neither.

Validation, hosted linux-x86_64 only: kernel-intuition 0 warnings; precodacy
clean; tests/stack/b90ptr.c (built with -Wno-pointer-sign, no trace patch)
booted with `mungwall` on the reference guest (50.29) and with the new
library (50.30): same 22 lines, ends "end", no MungWall report or alert. The
hosted driver refuses no pointer, so this is a regression check only. The
monitor dispose path (display driver removal) is not reachable on hosted:
reviewed, not run. The m68k ECS/AGA matrix and boots in the PR are from the
previous revision.
