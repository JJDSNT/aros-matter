Thanks. The `MungWall_Scan()` call is out of the missing-header path: that path now only reports the block and frees it as it came, as before this PR. The commit message no longer mentions the scan, and the description is updated.

Rechecked on hosted x86_64 with `mungwall`, the commit on current master: `AllocMem`/`AllocVec`, pooled blocks, and an `AllocAbs` block freed from its requested address, 4 bytes in. Without the change that last free misses the header and TLSF rejects the rounded address; with it, no missing-header report and no TLSF error.
