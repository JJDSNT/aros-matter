`struct dnssd_reg` is some 1.3 KB. `start_register()` built one on the stack and handed it to `mdnsRegAddCanonical()`, which copied it into the service; inlined into `dnssdServerMessage()`, that frame was on the stack for every request, updates included. `mdnsRegUpdateRef()` built a second one only to check the new addresses. On m68k the service runs on a stack of 8 KB.

### What changes

- `mdnsRegAdd()` takes the registration's parts and makes it, with `dnssd_reg_init()`, in the service's own storage; a name it refuses is `MDNSD_ERR_BADNAME`, still `DNSSD_ERR_BADNAME` to the client.
- `dnssd_reg_addresses_ok()`: the check of the addresses, taken out of `dnssd_reg_init()`; `mdnsRegUpdateRef()` calls it on the new addresses alone.
- A registration's interface (`DNSSD_Interface`) reaches the registration as before (#2307).

### Measured

m68k (-Os -m68000, gcc 6.5), frames and deepest chain of direct calls from `main()` (`-fstack-usage`), and the most of the stack used under dnssdtest on an emulated A3000/68030 (the free part filled beforehand and read afterwards):

| | master | this |
|---|---|---|
| `dnssdServerMessage` | 1964 | 608 |
| `mdnsRegUpdateRef` | 1516 | 108 |
| deepest chain | 5516 | 2752 |
| most used, of 8192 | 5392 | 2784 |
| text | 52215 | 52173 |

The m68k system was master 83004d5cc9 with this mdnsd; chains through function pointers are not in the computed figure, which is why the stack was measured too.

### Tests

Hosted (linux-x86_64), on a full build of master 746c36819d (mdnsd is the same at 77b251e4a2, the base of this branch), the same on master and with this, 0 failed: dnssdtest 71, tools 38, resolver 25, timing 13, follow 9, samesegment (0 and 20 services) 5 and 6, dnssd_gone 17, scopeconflict 3, hostname 13, foreignaddr 2, probetie LOSE and WIN 2 and 3; dnssdregtest 0 failures. scopeconflict (a service on one interface, #2307) was also run with the line that passes the interface taken out: it fails there.

Emulated A3000: dnssdtest 71 of 71, before and after. New cases in `dnssd_reg_test.c`. cppcheck 2.22 and flawfinder: nothing new. Independent of #2364 and of #2444 (no file section in common; they merge cleanly in either order).
