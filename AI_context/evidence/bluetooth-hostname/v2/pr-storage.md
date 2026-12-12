bluetooth.library: keep the radio's name in the hardware structure

The storage fixes from #2709, split out as asked in its review.

- `bth_LocalName` was a separate allocation that the hardware task freed and replaced whenever the controller's name was read back or set. Other tasks may still hold that pointer, because `BHA_LocalName` hands it out (the prefs, BTDevLister).
- `bth_WantedName` was never freed in `btRemHardware()`, so each removed radio lost one block.

Both are now covered by one fixed buffer in `struct BtHardware`, sized for the 248-byte HCI name plus a NUL and written over in place. A reader may see the name change, but never freed memory. `bth_WantedName` is gone: the buffer holds the name that is re-applied at bring-up. bluetooth.library is now 45.26. #2709 bumps to the same number, so whichever of the two is merged second will move to 45.27.

Validation, hosted x86_64 with `vbthci.device`, image of master `37ec9a91d0` ("before") and the same image with this library ("after").

What the test shows:
- Changing a radio's name to one of a very different size:
  - Before, the pointer `BHA_LocalName` had handed out moved, and the old one no longer showed the name.
  - After, the pointer stays the same and shows the new name.
  - With names of similar size, the allocator happened to reuse the freed block, which hid the problem.
- A 300-byte name is cut to 247 bytes, before and after.

What it does not show:
- The `bth_WantedName` leak is removed by the code: no allocation is left to free. I did not measure it. Over 40 add/remove cycles, adding and removing a radio loses about 2.5 KB per cycle, the same before and after this change. That loss has another source, which I have not found yet, and it hides a block of a few bytes.

Builds without new warnings. Codacy's checks (cppcheck, flawfinder) find nothing new.
