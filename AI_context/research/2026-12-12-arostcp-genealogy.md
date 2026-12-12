# AROSTCP genealogy (checked in the code, 2026-12-12)

Where each part of AROSTCP comes from, and which reference to use when comparing it with other stacks. It corrects an earlier comparison that took 4.4BSD-Lite2 (Net/3) as the ancestor.

## Lineage

```
4.3BSD Net/2 (1991)
  └─ AmiTCP/IP (AmiTCP/IP Group, hut.fi, 1993–1994; SANA-II layer, bsdsocket.library)
       └─ AROSTCP (in the AROS tree since 2009-01-02, 25a943599a, "Moved AROSTCP network stack to core repository")
            ├─ IPv4/TCP core: evolved in AROS, with mechanisms taken from FreeBSD
            │    (receive and send buffer autosizing "as FreeBSD's", SYN cache, SACK,
            │     NewReno/CUBIC congestion control, a per-connection reassembly limit)
            └─ IPv6: written for AROS in 2026 from KAME
                 (7cfe3914be 2026-02-21 "Initial IPv6 integration", c6edb280ae UDP/IPv6,
                  4c29a51769 2026-03-03 Neighbor Discovery); no KAME Ids in the files
```

## Evidence

- **Net/2:** the AROSTCP Readme ("AmiTCP/IP → AROSTCP, derived from 4.3BSD-Net/2 with a KAME-derived IPv6 stack"). The code agrees:
  - `tcp_drain()` is empty;
  - `MCLALLOC` does not call `m_reclaim()`;
  - `sb_mbmax = 2 × hiwat`;
  - the reference is `unix-history-repo`, branch `BSD-4_3_Net_2`, `31de0db`.
- **AmiTCP:** the headers of 81 files carry "Copyright (C) 1993 AmiTCP/IP Group, <amitcp-group@hut.fi>", and some carry 1993–1994 or 1994. The 2009 import has:
  - `tcp_sendspace`/`tcp_recvspace` = 16 KB (Net/2 had 4 KB);
  - an mbuf pool of `mbconf.maxmem` = 1024 KB, with 2048-byte clusters.
- **KAME:** the historical repository is [kame/kame](https://github.com/kame/kame); its last revision is `2ef74fe`, 2008-10-03, and the technical documentation is in `IMPLEMENTATION`.
  - The shared tree `kame/sys` carries the IPv6 code: `netinet6`, plus `uipc_mbuf2.c` with `m_pulldown()`.
  - The changes to TCP and mbufs are distributed per system (`freebsd2`–`5`, `netbsd`, `openbsd`, `darwin`), and they keep each system's own memory policy.
  - AROSTCP's IPv6 follows KAME's structures (for example `ip6q`, `ln_hold`, `nd6_maxqueuelen`), but it was rewritten rather than copied.

## Reference by area, for comparisons

| Area of AROSTCP | Original ancestor | Later references |
|---|---|---|
| mbufs, socket buffers, TCP, IPv4 | 4.3BSD Net/2, through AmiTCP | FreeBSD (where AROS took features from); NetBSD and OpenBSD for alternatives |
| SANA-II layer (`if_sana.c`, `sana2*.c`) | AmiTCP (no BSD equivalent; the analogue is the drivers' receive ring) | BSD drivers (`fxp`, `dc`, `wm`, `em`), OpenBSD `if_rxr`, FreeBSD `iflib` |
| IPv6 (`netinet6/`) | KAME (rewritten in 2026) | KAME's `kame/sys/netinet6`; the KAME-derived code in FreeBSD, NetBSD and OpenBSD |

To tell an inherited limitation from a divergence introduced later, compare in this order:
1. Net/2;
2. the 2009 import (`25a943599a`);
3. AROSTCP today.

For IPv6 the reference is KAME.
