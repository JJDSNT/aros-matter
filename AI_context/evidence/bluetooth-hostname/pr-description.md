bluetooth.library: the local name follows the system's host name

## Scope

Two AROS machines show up as "AROS" to every other Bluetooth device, and Prefs/Bluetooth shows the same name. The stack already had the policy we want: the configured name, else `HOSTNAME`, else "AROS". But it read `HOSTNAME` once, in `btEnumerateHardware()`. That runs from `BTStackLoader` in the Startup-Sequence, before the TCP/IP stack starts from `Package-Startup` and sets `ENV:HOSTNAME`. So the variable was not there yet, and nothing named the radios again. (`GetVar(..., 0)` also accepted a local Shell variable.)

**1. bluetooth.library: keep the radio's name in the hardware structure.** `bth_LocalName` was a separate allocation. The hardware task freed and replaced it while other tasks could be reading it (`BHA_LocalName` hands out the pointer to the prefs and BTDevLister). `bth_WantedName` was never freed, so each removed radio leaked one block. Both now live in `struct BtHardware`, and a new name overwrites the old one in place.

**2. bluetooth.library: the local name follows the system's host name.** The hardware task chooses and applies the name at every bring-up (reset, firmware load, new or reconnected radio). It also reapplies it whenever the name may have changed, by following a `bt_NameSeq` on its tick, as it already does for the EIR and advertising sequences. The order is:

- the radio's own name (`BHA_LocalName`),
- else the prefs' name (`BGCA_LocalName`),
- else the first label of the host name, as mDNS presents the host,
- else "AROS".

The host name comes from the global variable `HOSTNAME`, the one `uname()` also reads. AROSTCP's `sethostname()` sets it for every name it takes, whether from the configuration, from `hostname`, or learnt from the host's address. Bluetooth needs no network stack and no `bsdsocket.library`: the variable is the system-wide contract, and a socket base would keep the TCP/IP stack from being unloaded. The event broadcaster asks DOS to notify it of writes to `ENV:HOSTNAME`; the file need not exist yet. `ENV:` only moves to `RAM:` in the Startup-Sequence, so the broadcaster renews the request with every configuration it loads, which happens after the move. A value that is not a plain host name (control characters, non-ASCII) is not used.

Also in this commit:

- Setting or clearing `BGCA_LocalName` reaches the radios at once. Before, the prefs' Use/Save only stored it until the radio was added again; clearing it now goes back to the host name.
- Clearing `BHA_LocalName` gives a radio back the stack's name. Before, the radio was left with an empty name.
- An LE-only radio is now named too. `BTPRI_SETLOCALNAME` refused it before, so its GATT Device Name and scan response stayed "AROS".
- The prefs' Local name field explains what an empty name means.
- bluetooth.library 45.26, Prefs/Bluetooth 1.2.

## Validation

Hosted linux-x86_64 at `37ec9a91d0`, with the virtual radio `vbthci.device`. The "before" image is the master image and the "after" image is the same image with this branch's `bluetooth.library` and Prefs/Bluetooth. Both commits build on their own and add no warnings.

- A test program walks through the precedence and the changes, waiting for `BHA_LocalName` after each step. On master 3 of 14 steps pass; on the branch 14 of 14:
  - no host name gives "AROS";
  - a host name that comes after the radio is taken (`alpha.arosnet` becomes `alpha`), and so are later changes;
  - a non-ASCII value falls back to "AROS";
  - the prefs' name wins and holds while the host name changes; clearing it goes back to the host name;
  - the radio's own name wins over the prefs' name; clearing it gives the prefs' name;
  - a radio removed and added again comes back with the right name.
- End to end with AROSTCP, starting with the radio up and no network:

  | Step | master | branch |
  |---|---|---|
  | radio up, no network | AROS | AROS |
  | `startnet` (`HOSTNAME=arosbox.arosnet`) | AROS | arosbox |
  | `hostname delta.example` | AROS | delta |

- No new flawfinder findings; the only new cppcheck findings are suggestions to make some pointers `const`.
- Size: x86_64 code grows by 1.5 KB (+0.5%), and each radio's structure by 498 bytes. The m68k delta is not measured yet.
