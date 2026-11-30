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

### Matriz das quatro variantes

`tests/tcp/reconnect.c` (loopback, mesma porta local), servidor `tests/tcp/twserve.c`, 2 execuções, 4 tentativas por intervalo em cada. Mesma árvore (`ceb821260f`) recompilada; só `transport.prot` muda. Por intervalo: faixa vista nas 8 tentativas. Brutos: `AI_context/evidence/issue-0013/`.

| Intervalo | base | só TIME_WAIT (`reuse`) | só relógio do ISN (`isn`) | as duas (`both`) |
|---|---|---|---|---|
| 0 ms ¹ | 1 s (2) ou não conecta (6) | 1 s | 1 s | **0 ms** |
| 100 ms | 1 s (1) ou não conecta (7) | 0 (1) ou 1 s (7) | 1 s | **0 ms** |
| 200 ms | 1 s (3) ou não conecta (5) | 0 (6) ou 1 s (2) | 1 s | **0 ms** |
| 300 ms | 1 s (3) ou não conecta (5) | 0 ms | 1 s | **0 ms** |
| 400 ms | 1 s (6) ou não conecta (2) | 0 (7) ou 1 s (1) | 1 s | **0 ms** |
| 600 a 1000 ms | 1 s | 0 ms | 0 ms | 0 ms |
| 1200 ms | 0 (2) ou 1 s (6) | 0 ms | 0 ms | 0 ms |
| 1500 ms ou mais | 0 ms | 0 ms | 0 ms | 0 ms |

¹ **Resíduo em 0 ms, presente nas quatro:** a *primeira* tentativa falha no próprio `connect()` com `EADDRINUSE` (48), e a segunda, um tique depois, passa (20 a 40 ms, que é a resolução do teste). Na `both` conecta em 0 ms a partir daí. Uma versão anterior do teste chamava qualquer erro de "STUCK" e fez parecer um bloqueio da rede. O que se sabe: o erro é local e curto. O que **não** se sabe: qual estado tem a PCB antiga (a hipótese é LAST_ACK até o último ACK), e se o AROSTCP deveria recusar ou esperar; FreeBSD e Linux também recusam a quádrupla em uso, mas isso não foi conferido para este estado.

### A divergência sobre o challenge ACK

A primeira leitura dizia que o SYN na janela recebia um challenge ACK e o cliente "não saía disso até o 2 MSL". O observado foi 1 s. As duas coisas são **regimes diferentes**, escolhidos pelo número do SYN em relação a `rcv_nxt` (o seguinte ao FIN):

| SYN | Na base | Efeito no cliente | Evidência |
|---|---|---|---|
| além da janela | aceito | 0 ms | par na TAP |
| dentro da janela (`rcv_nxt` ou mais) | challenge ACK | em SYN-SENT responde **RST** na hora (RFC 9293 3.10.7.3), o TIME_WAIT acaba, a retransmissão em 1 s conecta | par na TAP; `synsent_peer.py`: o AROS responde RST em 0,00 s e repete o SYN em 1,00 s |
| abaixo de `rcv_nxt` | o corte tira o SYN e o resto é descartado **sem resposta** | retransmite o mesmo número até desistir | par na TAP ("nothing"); some com `reuse`, que responde challenge ACK, e com `isn`, que evita o número repetido |

O erro da leitura foi supor que o challenge ACK deixava o cliente preso: ele é o que o **solta**. Quem prende é o silêncio do terceiro caso. Ele acontece no loopback por o ISN não avançar em 500 ms: isso é inferência pelas duas intervenções; o ISN repetido não foi capturado num pacote.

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

## Preservado

- Patches do relógio do ISN e do TIME_WAIT: `AI_context/evidence/issue-0013/`. O segundo **não serve sozinho**: a parte dos timestamps depende da correção mantida à parte, que está num bundle local junto com o ramo inteiro.
- Os casos com timestamps da matriz do par não estão aqui pelo mesmo motivo.

## Pendente

- Normativo: conferir o resíduo em 0 ms; MAY-2 (2), voltar a TIME_WAIT se o SYN era duplicado antigo; challenge ACK para SYN abaixo de `rcv_nxt` também nos **outros** estados sincronizados (RFC 5961 4.2 diz "irrespective of the sequence number"; só TIME_WAIT foi tratado); tratamento do SYN antes do teste de sequência.
- Segurança: a correção mantida à parte; inundação de SYN contra quádruplas em TIME_WAIT; SYN cookies durante a reabertura.
- **Esta issue não está resolvida.** A etapa de investigação está consolidada; retoma pela [ISSUE-0014](ISSUE-0014.md).

# O quê

Correção com teste CUnit, em PR próprio. **Fora:** troca de chave.

# Passos de validação

- [x] causa isolada por capturas e por correções separadas
- [x] RFC 9293, 6191, 5961, 6528; FreeBSD `tcp_timewait.c` e Linux `tcp_minisocks.c` (ramos principais em 2026-11-30)
- [x] protótipo: repetição da quádrupla conecta de 100 a 3000 ms; SYN velho recebe challenge ACK
- [x] não regride: `rst_probe` 7/7, `listen_probe` 4/4; `tsval_probe` igual (já tinha `stall_ok: false` na base)
- [x] `connprobe` PORTS 40: 400 de 400, mas a base também (não reproduz com `twserve`); a prova é o `reconnect`
- [x] ramo compilado do master; IPv6; m68k (custo: chamada ao relógio por conexão) (custo do relógio não medido à parte)
- [x] teste CUnit que falha antes
- [x] só cookies durante o TIME_WAIT: 12 de 12 challenge ACK
- [ ] inundação real de SYN em TIME_WAIT; a causa do `EADDRINUSE` de 20 ms em 0 ms

# Critério de sucesso / falha

- Sucesso se: repetição imediata da quádrupla conecta, e um SYN velho continua recusado.
- Falha se: um SYN duplicado antigo derruba um TIME_WAIT.

# Log

- 2026-11-30: criada a partir do aros-mcp.
- 2026-11-30: confirmada, com duas causas; a hipótese inicial (só a janela) não bastava. Protótipo local medido.
- 2026-11-30: etapa consolidada a pedido do mantenedor: matriz com 2 execuções, divergência do challenge ACK explicada, resíduo em 0 ms identificado como EADDRINUSE local. Pausada, não resolvida.
- 2026-11-30: retomada. PR [#2448](https://github.com/aros-development-team/AROS/pull/2448) (opções do SYN, TS.Recent, challenge ACK da RFC 5961 4.2 nos estados sincronizados) e [#2449](https://github.com/aros-development-team/AROS/pull/2449), draft sobre ele (relógio do ISN, TIME_WAIT). Evidência nos corpos (`research/pr-bodies/pr-arostcp-*-body.md`). Uma partida do A3000 não terminou em 240 s com o #2448; não voltou em 4.
- 2026-11-30: `tsval_probe` dá `stall_ok: false` antes e depois; `cunit-net-tcp` falhou uma vez na base (rodada automatizada): não investigados.
