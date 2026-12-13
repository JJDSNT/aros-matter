Thanks, and sorry for the silence: the changes went in on the 12th and I didn't say so here.

- The query now scales over the whole range, `(val - al_MinVolume) * 0x20 / (al_MaxVolume - al_MinVolume)`, after clamping the value to `[al_MinVolume, al_MaxVolume]`.
- The guard is `al_MaxVolume > al_MinVolume`, so a range such as -50..0 is accepted and an empty one reports 0, like a missing mixer.
- The commented-out setter uses the same range.

Checked against the case you described, with the driver's own code run on the host over 0..100, 0..65536, 10..74, -50..0, -10239..400, -100..-20 and empty ranges: the mixer's maximum reads as 0x10000 and its minimum as 0, the volume never falls as the mixer rises, and an empty range gives 0. The second commit fixes `LogToLin()`, which sat one step off `LinToLog()` and made both ends wrong even for 0..max.
