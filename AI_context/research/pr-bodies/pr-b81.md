Title: mdnsd: what a browse finds in the cache, given as the session reads

A browse begun while mdnsd already has instances of its type in the cache is told of them at once: one ADD per instance, all pushed onto the session's queue before the program has run. A session's queue holds 64 events (and a byte budget): with more instances of a type than that on the network the queue overflows, its events are dropped and the program reads DNSSD_EVENT_LOST. A program that begins its browse again - which is what LOST asks for - overflows the queue again, at once, every time: the browse never delivers. `dnssd -B` of a type with more than 64 instances shows it.

### What changes

- Each record of the cache has the order it came in (`ce_Seq`). The cache's list is in that order (records are appended and never moved).
- A watch may be paced (`mdnsCacheWatchPaced()`): it does not tell what the cache holds when it begins; `mdnsCacheReplay()` tells it up to a budget at a time, on from where it stopped, up to the records there were when it began. A record that comes or goes in the meantime and that the replay has not told yet is not told by itself: the replay tells it as it is when it gets there - nothing twice, nothing skipped. What comes after the watch began is told as it comes, as before.
- A browse's PTR watch is paced: half a session's queue at its start, and more each time the session reads. Lookups, resolves and record questions are about one name and stay as they were (a resolve's addresses come with it).

### Tests

aros-matter `tests/mdns/b81.sh`, hosted, against the host: 100 instances of a type announced (in two packets) before AROS browses for them, twice.

| | master | this |
|---|---|---|
| first browse | 35 ADD, 1 LOST | 100 ADD, 0 LOST |
| second browse | 35 ADD, 1 LOST | 100 ADD, 0 LOST |

Regression (hosted, this mdnsd in #2307's image): dnssdtest 69/69, tools, resolver, timing, follow, samesegment (0 and 20 services): 0 failed; dnssd_gone 17/17; interop on two links: each side sees the other's service.

m68k (-Os): mdnsd text +528 bytes.
