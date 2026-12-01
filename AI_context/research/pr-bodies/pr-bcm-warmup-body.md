**Draft: not run on a Raspberry Pi. Can somebody with a Pi 1 to 3 try it?**

Linux, FreeBSD and NetBSD all write the warm-up count (0x40000) to the RNG's STATUS before they enable it: "the initial numbers generated are 'less random'". This back-end did not. While they are discarded there is nothing to read, so the block is no longer put aside for having nothing at once: that would happen each time.

`EIF_HARDWARE` then says the device tree has it, not that it has answered.

| | |
|---|---|
| read | Linux v6.18 `bcm2835-rng.c`, FreeBSD and NetBSD `bcm2835_rng.c` |
| modelled on Linux (registers replaced) | nothing while warming, later data, never data, not in the device tree; two mutants (no warm-up, after enabling) fail |
| QEMU raspi3b, the back-end bare, real register accesses | STATUS holds 0x40000, CTRL enabled, data. QEMU does not model a warm-up: this shows the accesses and not the effect |
| built | aarch64, syntax, outside the AROS build |
| **pending** | how long it takes and what comes first on a real one; whether the firmware has done it; writing STATUS with the block running |

Independent of #2452.
