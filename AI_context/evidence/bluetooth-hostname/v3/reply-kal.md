Thanks, both points are addressed:

1. The call is gone from `btSetAttrsA()`. The event handler handles `BEHMB_CONFIGCHG` and sends `BTPRI_SETLOCALNAME` to every running radio, so a loaded or imported configuration and `btSetAttrs(BGA_STACKCFG)` all reach them. Your case is now in the test: a radio added before `btLoadCfgFromDisk()` + `btParseCfg()`, and before `btReadCfg()` + `btParseCfg()`, kept the default on master and takes the configuration's name with this change.
2. `bSubmitCtrl()` is split into `bSendCtrl()` (builds and sends the request, or runs it in the radio's own task) and `bWaitCtrl()` (waits for the reply). `bSubmitCtrl()` and the loop over the radios use both.

The version is now 45.27, since #2712 took 45.26; that version line is why the branch is rebased on master. Results are in the description.
