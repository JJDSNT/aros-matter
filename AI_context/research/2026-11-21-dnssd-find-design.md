# DNSSD_FindA: a browse that resolves and follows, in dnssd.library (B58)

Decision (user, 2026-11-21): the common "browse, resolve and follow" engine lives in dnssd.library, used by
the tools (dnssd, Nearby, Share, Handshake), NetServices and netmidid; sd_common's finder and netmidid's own
peer code go. Kal's note on #2264 (netmidid) is the case: peers keyed per link against one presence per name;
a full set of 16 slots drops ADDs for good; peers dropped on LOST or an mdnsd restart never told gone.
sd_common's finder has the first and third defects too (instances per link; LOST/STALE end it).

## API

```c
LONG DNSSD_FindA(DNSSDSessionRef session, CONST_STRPTR type, DNSSDOperationRef *operation,
                 struct TagItem *tags);
```
- An operation of the session like the others (DNSSD_OperationID, DNSSD_Cancel, DNSSD_CloseSession).
- Tags: DNSSD_Domain, DNSSD_Interface, DNSSD_Subtype (as Browse); DNSSD_FindFollow (instances followed
  at a time, default 16), DNSSD_FindResolve (others resolved once at a time, default 4). It uses
  1 + follow + resolve of the session's operations.
- Events, kind DNSSD_EVENT_FOUND (11), one per instance (its name), over every link it is on:
  - flags 0: newly reachable (its port and an address known on a link);
  - DNSSD_EVENTF_CHANGED: reachable, says something else now (addresses, port, host, TXT);
  - DNSSD_EVENTF_REMOVED: reachable on no link any more; the event says what it was.
  - de_Instance, de_Type, de_Domain; de_Target, de_Port, de_Priority, de_Weight, de_TXT and
    de_Interface of one link it is on, one with an IPv4 address if any; de_Addresses every address of
    every link (each with its da_Interface), IPv4 first, each once.
- More instances than are followed: the others are resolved once each, `resolve` at a time, reported,
  and followed when a followed one goes (what changed meanwhile is told then, CHANGED).
- LOST (mdnsd dropped the session's events): the library begins the browse again; an instance not found
  again is told REMOVED, the others go on (CHANGED if they say something else). LOST reaches the caller
  only when the session has operations other than finds.
- mdnsd ended (STALE/NOENGINE from the read): before saying so, DNSSD_ReadEvent gives the REMOVED of every
  instance it told reachable.
- dnssd.library 2; DNSSD_VERSION 2. mdnsd does not change.

### Helpers (user, 2026-11-21: "se criamos a dnssd.library é para ela ser usada, não duplicar código")

netmidid and sd_common each had their own copy of these; they move to the library (dnssd_text.c), and the
callers use them:
- `DNSSD_AddressToText(address, text, max)` - RFC 5952, "fe80::1%2"; text empty on failure.
- `DNSSD_TextToAddress(text, address)` - IPv4, IPv6 with "::" and "%index".
- `DNSSD_TXTAddItem(txt, &length, max, key, value, valueLength)` - "key=value" (binary) or the key alone.
- `DNSSD_TXTValue(txt, length, key, value, max)` - RFC 6763 6.4, case-insensitive key; length, EMPTY, NOTFOUND.
What stays in sd_common is command-line presentation (TXT shown escaped, \xNN input syntax, output).
netmidid keeps its TXT as wire data (pairs given by the transports) and its addresses as struct DNSSDAddress.

## Inside

- dnssd_find.c: per find, its instances (name, per-link entries: resolve operation, following/once,
  stale after a LOST, the last RESOLVED of the link) and per instance a copy of the event it was last told
  as. Nothing is queued: DNSSD_ReadEvent builds each instance's event as it is now and compares it with
  the copy (reconciliation) - new, CHANGED, or REMOVED (the copy, flagged) - one per call, before reading
  mdnsd; a buffer too small loses nothing. Internal operations are marked (do_Kind) and their events
  consumed there; events of ones cancelled lately (16 IDs) are dropped. After a LOST the stale links that
  the new browse did not find again go at the first EMPTY.
- The find's ID: its first browse's (unique in the session; kept across a restarted browse).

## Clients

- sd_common: SDFinder goes; dnssd -B/-Z, Nearby and NetServices read DNSSD_EVENT_FOUND (ADD = flags 0,
  UPDATE = CHANGED, REMOVE = REMOVED). Type enumeration stays a plain Browse.
- netmidid: discovery.c's peers/waiting/told go; one Find per search (follow 8, resolve 2: with 2 searches and
  2 registrations, 2 x 11 + 2 = 24); its events map straight to netmidi_discovered.

## Base

On #2364 (tools, commodity), worktree ~/AROS-b58 switched to review/dnssd-find, build ~/aros-build-b58-hosted.
dnssd.h at its master place; #2304 moves it (rebase then).

## Revisões depois dos comentários do ChatGPT (2026-11-21)

- Identidade: nome sem distinção de maiúsculas (RFC 6762 §16), tipo/domínio fixos por find, grafia original entregue.
- Cancelamento: sem lista de IDs. O mdnsd não tira da fila, no CANCEL, eventos já enfileirados; a biblioteca descarta todo
  evento de operação que não está mais viva na sessão (LOST passa), nos dois caminhos do ReadEvent. O topo do dnssd.h já
  prometia isso; a AutoDoc do DNSSD_Cancel (que dizia o contrário) foi corrigida. Pego pelo dnssdtest (3 eventos vazavam).
- CPU: reconciliação só das instâncias marcadas (fi_Dirty); escalonador com contadores (df_Following/df_Once), O(1) sem vaga.
- LOST: um recomeço por episódio; outro LOST antes de assentar → o find mantém o que disse e segue (caso E).
- Consistência depois de perdas (distinção do ChatGPT: segurança × consistência): exige o B81, corrigido no mdnsd neste ramo
  (entrega inicial da busca dosada pela leitura da sessão). Com isso o recomeço reconstrói a visão inteira.
- Pilha m68k: a tabela de 32 endereços da montagem do evento foi para a sessão (ds_Addresses); build 876 → 104 B.
- Custo m68k (texto): dnssd.library +6.172 (10.913 → 17.085), mdnsd +528, netmidid -1.908 (bss -5.912), dnssd/Nearby/Share/
  Handshake/NetServices cerca de -2.000 cada: cerca de -5 KB no sistema.
