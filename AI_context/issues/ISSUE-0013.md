---
id: ISSUE-0013
title: "AROSTCP: SYN novo em TIME_WAIT (RFC 6191) e relógio do ISN de 500 ms; connect() demora 1 s ou não conecta"
status: doing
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

## Confirmado em 2026-11-30 (hosted linux-x86_64, IPv4)

A causa suposta acima estava **incompleta**. São duas, independentes, que se somam:

1. **SYN na janela de um TIME_WAIT:** challenge ACK, o cliente responde RST (conforme, medido: imediato), o TIME_WAIT acaba e a retransmissão conecta. Custo: 1 s.
2. **Relógio do ISN parado por 500 ms:** refeita no mesmo tique, a conexão recebe o **mesmo** ISN, abaixo do que a anterior já usou. Em TIME_WAIT o AROS **não responde nada**, e o cliente retransmite o mesmo número: não conecta.

Prova: `tests/tcp/timewait_peer.py` (TCP próprio na TAP, controla sequência e timestamps), `tests/tcp/reconnect.c` (loopback, mesma porta local, intervalos de 0 a 3000 ms, 4 vezes cada), servidor `tests/tcp/twserve.c`. Cada correção medida isolada, contra a mesma árvore recompilada sem elas; uma execução de cada, sem `gap 0` (EADDRINUSE local, legítimo):

| `reconnect`, intervalo | base | só TIME_WAIT | só ISN | as duas |
|---|---|---|---|---|
| 100 a 400 ms | 1 s ou não conecta | 0 a 1 s | 1 s | 0 ms |
| 600 a 1000 ms | 1 s | 0 ms | 0 ms | 0 ms |
| 1500 ms ou mais | 0 ms | 0 ms | 0 ms | 0 ms |

**Achado à parte, na base:** ao aceitar um SYN em TIME_WAIT depois de enviar 300 KB, o servidor escolhe um ISN **abaixo** do último que usou, o que a condição (1) de MAY-2 proíbe. O relógio de 128000/s perde para quem envia mais rápido. Com a correção, ISN acima nos 12 casos, com 200 e com 300000 bytes.

## RFCs

| Regra | Base | Com a correção |
|---|---|---|
| RFC 9293 3.4.1 MUST-8: relógio de ISN, no mínimo a cada ~4 µs | 500 ms | 4 µs (resolução real: a de `GetUpTime()`) |
| RFC 9293 3.6.1 MAY-2 (1): ISN maior que o maior já usado | não garante | garante (piso); só entra quando há entrada no SYN cache |
| MAY-2 (2): voltar a TIME_WAIT se o SYN era duplicado antigo | não | **não**; FreeBSD e Linux também não (lido no código) |
| SHLD-4 / RFC 6191: usar o timestamp | não | sim (depende de outra correção, mantida à parte) |
| RFC 9293 3.10.7.4, RFC 5961 4.2: challenge ACK para os outros SYN | silêncio abaixo de RCV.NXT | challenge ACK, com o limite de taxa existente |
| RFC 1337, RFC 5961 3 (RST) | iguais | iguais (`rst_probe`: 7 de 7, antes e depois) |

A RFC 6191 manda descartar em silêncio e a RFC 9293, mais nova, um challenge ACK: segue-se a 9293, o que também permite ao cliente legítimo recuperar-se.

## Segurança

- Um SYN forjado que acerte a quádrupla e fique além do último número (metade do espaço) acaba com um TIME_WAIT. Já era assim além da janela; a correção amplia o alcance. O que se perde é o TIME_WAIT, não uma conexão.
- O piso do ISN revela nada a quem não viu a conexão anterior.
- SYN cookies não permitem o piso: enquanto só há cookies, o TIME_WAIT fica.
- ISN: `M` deixa de ser previsível em degraus; `F` continua SipHash com chave.

## Relação com a ISSUE-0012 (troca de chave)

- Trocar `tcp_secret_key` muda `F`: a ordem entre o ISN novo e o antigo da mesma quádrupla vira acaso (RFC 6528 seção 3 fala disso). Um cliente que troca a chave pode ficar abaixo do TIME_WAIT **do par**, que ele não vê.
- O timestamp vira a segunda defesa; mas `tcp_ts_key` também desloca o TSval. **Não trocar as duas ao mesmo tempo**, nem esta sem conservar a antiga por 2 MSL.
- O piso protege o lado servidor mesmo com troca; não protege o cliente.
- Os cookies usam a mesma chave (domínio separado): a troca invalida os que estão em trânsito.

## Protótipo

Local, **não enviado**: worktree `/home/jaime/AROS-tw13`, ramo `review/tcp-timewait`, sobre `upstream/master`. Foi medido na árvore `ceb821260f`, cujos arquivos de TCP diferem do master em poucas linhas; o ramo em si ainda não foi compilado.

# O quê

Correção com teste CUnit, em PR próprio. **Fora:** troca de chave.

# Passos de validação

- [x] causa isolada por capturas e por correções separadas
- [x] RFC 9293, 6191, 5961, 6528; FreeBSD `tcp_timewait.c` e Linux `tcp_minisocks.c` (ramos principais em 2026-11-30)
- [x] protótipo: repetição da quádrupla conecta de 100 a 3000 ms; SYN velho recebe challenge ACK
- [x] não regride: `rst_probe` 7/7, `listen_probe` 4/4; `tsval_probe` igual (já tinha `stall_ok: false` na base)
- [ ] `connprobe` PORTS 40 com a correção
- [ ] ramo compilado do master; IPv6; m68k (custo: chamada ao relógio por conexão)
- [ ] teste CUnit que falha antes
- [ ] SYN cookies ativos durante um TIME_WAIT; inundação de SYN em TIME_WAIT

# Critério de sucesso / falha

- Sucesso se: repetição imediata da quádrupla conecta, e um SYN velho continua recusado.
- Falha se: um SYN duplicado antigo derruba um TIME_WAIT.

# Log

- 2026-11-30: criada a partir do aros-mcp.
- 2026-11-30: confirmada, com duas causas; a hipótese inicial (só a janela) não bastava. Protótipo local medido.
