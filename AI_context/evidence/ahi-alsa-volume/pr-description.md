Makes the ALSA driver's `AHIC_OutputVolume_Query` report the host mixer's volume correctly for any mixer range.

- **Scale over the whole range** (review): the volume is clamped to the mixer's range and scaled as `(val - al_MinVolume) * 0x20 / (al_MaxVolume - al_MinVolume)`. The guard is `al_MaxVolume > al_MinVolume`, so a range such as -50..0 is accepted and an empty one reports 0, like a missing mixer. The commented-out setter uses the same scale.
- **Ends of the scale**: `LogToLin()` sat one step off `LinToLog()`, so the mixer at its maximum was reported as 0xb53c (-3 dB) and at its minimum as 0x10000 (full volume). Step 0 now gives 0x10000 and step 0x20 gives 0.

This is the standalone output-volume fix split from [PR #2620](https://github.com/aros-development-team/AROS/pull/2620#issuecomment-7622290634), independent of the capture and duplex changes, and it applies cleanly on current master.

Validation:
- A host test takes the table, `LinToLog()`, `LogToLin()` and the query's case from `alsa-main.c` and drives them over the ranges 0..100, 0..65536, 10..74, -50..0, -10239..400, -100..-20 and the empty ones.
  - On the previous version of this PR it fails at both ends of every range, and for ranges not starting at 0 also in between.
  - Now: maximum gives 0x10000, minimum gives 0, the volume never falls as the mixer rises, `LinToLog()` of the result is the mixer's step, and an empty range gives 0.
- The hosted x86_64 driver builds without warnings, and Codacy's checks (cppcheck, flawfinder) find nothing new.
