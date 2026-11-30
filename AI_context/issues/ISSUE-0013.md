---
id: ISSUE-0013
title: "AROSTCP: SYN novo na mesma quádrupla não substitui um TIME_WAIT recente; connect() fica sem resposta"
status: backlog
priority: high
type: bug
owner: jaime
milestone: none
area: network
created_at: 2026-11-30
updated_at: 2026-11-30
tags: [upstream, arostcp, tcp, time_wait, rfc9293, rfc5961, isn]
blockers: []
depends_on: []
upstream_refs: [AROS@83004d5cc9 workbench/network/stacks/AROSTCP/bsdsocket/netinet/tcp_input.c:1752-1775, tcp_timer.c:177, tcp_compat.h:7]
related_files: [aros-mcp:tests/aros/connprobe.c]
---

# Por quê

Achado investigando falhas HTTP no aros-mcp; reproduzido só com `bsdsocket.library`, sem código dele. Cerca de 0,5% das conexões seguidas a um mesmo servidor ficavam 20 s (o limite do cliente) sem conectar. Independente do MCP e do Matter; toca a [ISSUE-0012](ISSUE-0012.md) (ISN, TIME_WAIT e troca de chave).

# O que se sabe

## Testado (hosted linux-x86_64, loopback, imagem `aros-build-ipv6-hosted-claude`, 1 execução)

`connprobe`: conecta, envia, lê, fecha, em sequência.

| Teste | Resultado |
|---|---|
| fecha sem ler (RST, sem TIME_WAIT) | 2000 de 2000 |
| lê até o fim, portas locais sempre novas | 2000 de 2000 |
| lê até o fim, portas efêmeras aleatórias | 8 sem conectar em 1705 |
| lê até o fim, ciclo de 40 portas | falha na **primeira** repetição imediata (porta 20000 na chamada 40); as repetições depois dos 3 s de espera passam; de novo na chamada 81, e assim por diante (6 em 400) |

No momento da falha: `connect()` deu EINPROGRESS, `SO_ERROR` 0, `getpeername()` ENOTCONN, `send()` ENOTCONN. O servidor nunca aceitou a conexão (contagem exata). Espera de 20 s também não conecta.

## Lido no código (causa provável, **não confirmada por correção**)

- O reaproveitamento do TIME_WAIT (`tcp_input.c`, "If a new connection request is received while in TIME_WAIT") está dentro de `if(todrop >= tlen)`: só vale para um SYN **além da janela inteira** (`th_seq >= rcv_nxt + rcv_wnd`).
- O relógio do ISN avança `TCP_ISSINCR / PR_SLOWHZ` = 64000 a cada 500 ms, e a parte com chave é a mesma para a mesma quádrupla. Um SYN refeito logo em seguida tem `th_seq > rcv_nxt`, mas **dentro** da janela: é tratado como SYN em janela (challenge ACK, RFC 5961).
- O cliente retransmite o mesmo SYN, então não sai disso até o 2 MSL acabar.
- O RFC 9293 (3.10.7.4) permite aceitar o SYN em TIME_WAIT quando o número é maior que o maior já usado; não exige que esteja além da janela. Conferir o texto e o que FreeBSD e Linux fazem (Linux também usa o timestamp).
- B33 tratou um caso parente (IPv6: `connect()` escolhia par em TIME_WAIT). Aqui o TIME_WAIT é do **servidor**: o cliente não tem como vê-lo, nem no loopback (PCB distinto).

# O quê

Confirmar a causa, corrigir se for o caso, com teste CUnit. **Fora:** troca de chave.

# Passos de validação

- [ ] estado da PCB do servidor e os segmentos (captura na TAP, com o host abrindo portas repetidas) no momento da falha
- [ ] o mesmo no master atual e no m68k; com IPv6
- [ ] RFC 9293, FreeBSD e Linux: trecho e versão
- [ ] protótipo: testar o SYN contra `rcv_nxt` antes do corte pela janela; `connprobe` PORTS 40 sem falhas
- [ ] não regride: RFC 1337 (RST em TIME_WAIT), SYN antigo duplicado, PAWS, challenge ACK em ESTABLISHED
- [ ] relógio do ISN de 500 ms: a RFC 6528 fala em 4 microssegundos; avaliar se a granularidade piora o caso

# Critério de sucesso / falha

- Sucesso se: repetição imediata da quádrupla conecta, e um SYN velho continua recusado.
- Falha se: um SYN duplicado antigo derruba um TIME_WAIT.

# Log

- 2026-11-30: criada a partir do aros-mcp.
