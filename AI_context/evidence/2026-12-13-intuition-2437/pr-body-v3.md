A monitor keeps a reference to the pointer it shows.

### The defect

The monitor shows the `SharedPointer` of its last successful `MM_SetPointerShape` without a reference of its own. It relies on the owners: the pointer object and the screens. As Kal pointed out, that ownership chain holds as long as every change of shape succeeds. It doesn't hold when the display driver refuses the new pointer. Then the monitor goes on showing the old one, while the callers drop it as if it had been replaced:

- **`ResetPointer()`** ignores the failure. `InstallPointer()` then disposes of the old default pointer, and with no screen open its object was the only owner.
- **Closing a screen's last window**: the change to the default pointer fails, so the monitor keeps the window's pointer, which only the screen holds. `CloseScreen()` then releases it.

At the last release `ReleaseSharedPointer()` frees the pointer and its sprite. From then on, `SetPointerPos()` writes into the freed sprite at every mouse movement.

### How it shows

On amiga-m68k without AGA, amigavideo refuses pointers wider than 16 pixels, and the default `pointer.prefs` installs 32x32 images. A complete system booted on an emulated A3000 (ECS) died at most boots, always in one of these ways:
- an input.device bus fault in `SetPointerPos()`;
- "DoPkt: BAD handler port";
- `Exec_AddTail()` in ExecuteStartup;
- a grey screen with no Workbench.

It happened whenever IPrefs applied `pointer.prefs` before the Workbench screen opened. When the screen opened first, it held the old pointer, so nothing was freed.

A trace of every creation, obtain, release and shape change at boot shows the sequence:
1. the built-in default pointer is shown;
2. the change to the 32 px pointer is refused (`res=0`);
3. the old default reaches 0 in `PointerClass::OM_DISPOSE` and is freed;
4. the monitor writes into it in `SetPointerPos()`.

Controls on the same system with the original ROM: without `pointer.prefs`, 5 of 5 boots finished.

### Change

- `MM_SetPointerShape`: obtains the pointer it now shows, then releases the one it showed before.
- `OM_DISPOSE`: releases the pointer the monitor showed, after `MonitorListSem` is released and the monitor is off the list. `ReleaseSharedPointer()` takes the IBase lock, and `int_RethinkDisplay()` takes the IBase lock before `MonitorListSem`. Every other path that reaches `MM_SetPointerShape` with `MonitorListSem` held (`ResetPointer()`, from `InstallPointer()` and `int_RethinkDisplay()`) already holds the IBase lock.
- intuition.library 50.30 (master is at 50.29).

The alternative would be to handle the failure in each caller. But after a refusal the monitor still shows the old pointer, and it is the only party that knows that, so it holds the reference.

### Tested

amiga-m68k, emulated A3000. A test program does three things, moving the mouse through input.device after each step:
- alternates accepted and refused pointers on a Workbench window;
- closes a screen whose window had an accepted pointer;
- closes a screen whose window had a refused pointer.

| | Original | With the change |
|---|---|---|
| ECS (16 px accepted, 32 px refused) | 23 writes into a freed pointer (closing the screen) | none |
| AGA (16 and 32 px accepted, 128 px refused) | none in these steps (no refusal at a release) | none |
| Boot, complete system, master 83004d5cc9 | died or hung at the first boot | 5 of 5 finished |
| Boot, same disk at eb6ffb328a | hung at the first boot | 10 of 10 finished |

The m68k results above are from the previous revision. This revision moves the release in `OM_DISPOSE` after `MonitorListSem` and is rebased on master `ac8f8469ba`; it was validated on hosted `linux-x86_64` only:
- intuition builds with no warnings;
- the same test program, booted with `mungwall`, finishes with the same output on master and with the change, with no MungWall report or alert. The hosted driver accepts every pointer, so this checks for regressions, not the refusal case.

A monitor is disposed only when its display driver goes away, which the hosted setup does not do; that path was reviewed, not run.

Every pointer the test makes is freed once its owners release it. The only ones left are those still shown or held: by a screen, by the default pointer object, or by the monitor, until it shows another.

On ECS the 32 px pointer from `pointer.prefs` still can't be shown; the built-in one stays. That's a separate matter: the classic preferences could carry a 16 px pointer, or the driver could reduce the image.

