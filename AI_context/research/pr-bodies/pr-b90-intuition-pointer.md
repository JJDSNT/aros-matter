A monitor keeps a reference to the pointer it shows.

`MonitorClass__MM_SetPointerShape` stored the `SharedPointer` it was given in the monitor's data without a reference of its own. Whoever gave it (a screen, a window, the default or busy pointer through `InstallPointer()` / `ResetPointer()`) may release it afterwards. At the last release `ReleaseSharedPointer()` frees it and its sprite, but the monitor goes on showing it: `SetPointerPos()`, called from the input handler at every mouse movement, writes the position into the freed sprite. Once that memory belongs to someone else, the write corrupts it.

### How it shows

amiga-m68k (A3000, 68030, emulated), complete system, booted without the network. Most boots died, in one of these ways:
- input.device on a bus fault in `SetPointerPos()`, writing through `pointer->sprite`;
- `Exec_AddTail()` in ExecuteStartup;
- "DoPkt: BAD handler port" from several tasks;
- a grey screen with no Workbench.

Which way depended on the memory layout: changing files on the disk moved it, but no single file caused it. With mungwall, the faulting `pointer->sprite` read `0x1ADEBCA1` (`MUNGWALL_HEADER_ID`), so the `SharedPointer`'s memory had been freed and given to another allocation.

### Change

- `MM_SetPointerShape`: obtains the new pointer, then releases the one the monitor showed before.
- `OM_DISPOSE`: releases the pointer the monitor showed.
- intuition.library 50.28.

### Tested

Same disk each time, only the ROM changed:

| Base | Without the change | With the change |
|---|---|---|
| master 83004d5cc9 | died or hung at the first boot | 5 of 5 boots finished |
| eb6ffb328a (14 Nov) | hung at the first boot | 10 of 10 boots finished |
