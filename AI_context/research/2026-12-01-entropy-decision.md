# Decisão arquitetural: entropia (2026-12-01)

Do Kal, trazida pelo mantenedor deste trabalho (não há texto nos PRs): **a responsabilidade de garantir o semeamento antes do uso é do consumidor da aleatoriedade, não da infraestrutura.** Encerra a discussão; não se contorna com outra implementação de mesma finalidade. Substitui, onde diverge, as estratégias anteriores deste dia.

## Aceitas em princípio (infraestrutura)

| | Onde | Estado |
|---|---|---|
| Mistura em 32 bytes | `review/entropy-mix-hosted`, `9a246daba0` | #2452 reduzido a isto e ao hosted, **depois de compilar e testar** |
| Hosted no UNIX, sem esperar no Linux | idem, `08358454bf` | idem |
| RDSEED | #2457 | aberto, inalterado |
| Broadcom | `review/entropy-bcm-warmup` (#2458 fechado) | espera um Raspberry Pi |

Contratos de `GetEntropy()`, `AddEntropy()` (com `bits`) e das funções da CRT: **os do master**.

## Rejeitadas por decisão arquitetural (fora do roadmap)

| | PR | Guardado em |
|---|---|---|
| Crédito, `eb_Pool`, `eb_Seeded` | parte do #2452 | `archive/entropy-2452-as-reviewed` |
| RDRAND 512:1 | #2459, fechado | `archive/entropy-credit-rdrand` |
| `GetSeededEntropy()`, `EIF_SEEDED`, versão 2 | #2460, fechado | `archive/entropy-seeded-flag`, `archive/entropy-crt-contract` |
| `getentropy()` que recusa | #2461, fechado | `archive/entropy-crt-contract` |

Evidências: `evidence/issue-0011-*`, `research/2026-11-30-*` e `2026-12-01-entropy-*`.

## Limitação conhecida, sem intervenção prevista

mbedTLS, `security.library` e timesyncd chamam o recurso e não têm como saber se ele foi semeado; `getentropy()` e `arc4random_buf()` também não informam. Cabe a cada consumidor. **Encerrada.** Nenhum dos três será modificado.

## Suspensas até se saber se a decisão as abrange

| | Guardado em | Evidência que não depende da decisão |
|---|---|---|
| 0016 (estoque, retirada da reserva) | `archive/entropy-stock`, `archive/arostcp-random-nopool`, `archive/arostcp-random-age` | custo por sorteio no m68k; série limpa do descarte |
| 0017 (fallback da CRT) | `review/stdc-arc4-fallback` (local) | **`arc4random_uniform()` falha hoje no m68k**; 63 de 64 chamadas começam iguais a outra; 268 a 372 us contra 56 a 72 |
| netmidid | `review/netmidid-crt-random` (local) | premissa do recurso; identificadores, sem chaves |

Sem novas submissões. A série do m68k em curso termina e fica registrada.

## Independentes (protocolos de rede)

| | Estado |
|---|---|
| DNS, #2456 | aberto |
| 0012 | depois do #2449; por padrão sem o sorteio no primeiro uso (visava à semente tardia): ficam as chaves por uso, os cookies e o contrato de `splnet()` |
| #2449, #2450, #2451 | abertos |

Sem relação com a política: nenhuma linha usa crédito ou semeamento.

## Perguntas em aberto ao Kal

A decisão abrange a 0017 (qualidade do fallback, sem promessa de segurança), a 0016 e o netmidid?
