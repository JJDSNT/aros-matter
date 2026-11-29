Found the path. Your ownership chain holds when every change of shape succeeds; it breaks when the display driver refuses the new pointer. amigavideo refuses anything wider than 16 pixels without AGA, and the default pointer.prefs uses 32x32 images. After the refusal the monitor still shows the old pointer, but the callers drop it as if it had been replaced:

- ResetPointer() ignores the failure, then InstallPointer() disposes of the old default. With no screen open yet (IPrefs ran before the Workbench screen on that disk), its object was the only owner.
- When a screen's last window closes, the change to the default pointer fails, so the monitor keeps the window's pointer, held only by the screen. CloseScreen() then frees it.

A trace of every obtain/release/shape change at boot shows exactly that: the change is refused (res=0), the old default is freed in PointerClass OM_DISPOSE, and SetPointerPos() writes into it. On the same disk without pointer.prefs, 5 of 5 boots finished. A small test closing a screen after a refused change gives 23 writes into the freed pointer on ECS, none with the change; on AGA it did not show in the same steps, since there the 32 px default is accepted.

So the monitor holding its own reference is what closes it: after a refusal it is the only one that knows it still shows the old pointer. I've updated the description and the commit message and will take this out of draft.
