# crosstools: initialize DWARF register sizes for GCC 10 on x86_64 AROS

GCC 10.5 restricts DWARF register-size initialization to targets defining MD_FALLBACK_FRAME_STATE_FOR. The x86_64 AROS configuration uses DWARF unwinding and needs the table for ordinary frames. Initialize it for that target and retain the existing condition for other targets.

Tested on hosted x86_64 with a standalone C++ executable. The stock archive failed to reach the catch. After replacing only the unwinder member in a copy of libgcc, the same code caught the typed exception and verified its RAII destructor. The GCC driver selected the replacement archive through its normal library search. The change does not alter the frame registration or startup code.

**Historical candidate, withdrawn.** The clean GNU GCC 10.5 source initializes the table. AROS master already removed the old guard in [52bab89955](https://github.com/aros-development-team/AROS/commit/52bab89955adf86e6dabf16c5e3c0668439877d8). Follow [ISSUE-0019](../../issues/ISSUE-0019.md) for the fresh local build.
