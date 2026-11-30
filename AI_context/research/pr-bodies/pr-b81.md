A browse begun while mdnsd already has instances of its type in the cache is told of them at once: one ADD per instance, all pushed onto the session's queue before the program has run. A session's queue holds 64 events (and a byte budget): with more instances of a type than that on the network the queue overflows, its events are dropped and the program reads DNSSD_EVENT_LOST. A program that begins its browse again - which is what LOST asks for - overflows the queue again, at once, every time: the browse never delivers. `dnssd -B` of a type with more than 64 instances shows it.

### What changes

- Each record of the cache has the order it came in (`ce_Seq`). The cache's list is in that order (records are appended and never moved).
- A watch may be paced (`mdnsCacheWatchPaced()`): it does not tell what the cache holds when it begins; `mdnsCacheReplay()` tells it up to a budget at a time, on from where it stopped, up to the records there were when it began. A record that comes or goes in the meantime and that the replay has not told yet is not told by itself: the replay tells it as it is when it gets there - nothing twice, nothing skipped. What comes after the watch began is told as it comes, as before.
- A browse's PTR watch is paced: half a session's queue at its start, and more each time the session reads. Lookups, resolves and record questions are about one name and stay as they were (a resolve's addresses come with it).
- A second commit gives mdnsd a version string (`Version` could not tell which one a system runs).

### Tests

Hosted (linux-x86_64), on a full build of master 746c36819d; mdnsd's sources are the same at 77b251e4a2, the base of this branch. aros-matter `tests/mdns/b81.sh`: 100 instances of a type announced by the host before AROS browses for them, twice.

| | master | this |
|---|---|---|
| first browse | 35 ADD, 1 LOST | 100 ADD, 0 LOST |
| second browse | 35 ADD, 1 LOST | 100 ADD, 0 LOST |

Regression, the same on master and with this, 0 failed: dnssdtest 71, tools 38, resolver 25, timing 13, follow 9, samesegment (0 and 20 services) 5 and 6, dnssd_gone 17, scopeconflict 3, hostname 13, foreignaddr 2, probetie LOSE and WIN 2 and 3.

m68k: emulated A3000/68030 (system of master 83004d5cc9 with this mdnsd): dnssdtest 71 of 71, the stack used as before (5392 bytes of 8192). Text (-Os, with the version string) 52215 -> 52718.

cppcheck 2.22: two new style notes (a parameter and a variable that could be pointers to const), in `sweep()`. Independent of #2364 and of #2445 (they merge cleanly in either order).
