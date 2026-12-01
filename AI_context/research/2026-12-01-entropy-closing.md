# Frente de segurança: encerramento técnico (2026-12-01)

Decisões: [Kal](2026-12-01-entropy-decision.md) e o mantenedor. Nada foi integrado por nós; nenhum draft.

| Grupo | Intervenção | Onde | Estado |
|---|---|---|---|
| **Preservada** | Mistura em 32 bytes e hosted | #2452 (`9a246daba0`, `08358454bf`) | **reduzido e publicado**; checks verdes |
| Preservada | RDSEED | #2457 | aberto |
| Preservada | Broadcom | #2458 fechado | espera um Raspberry Pi |
| Preservada | DNS | #2456 | aberto |
| Preservada | Fallback da CRT (0017) | **#2464** | aberto; checks verdes |
| Preservada | netmidid | `review/netmidid-crt-random` | validado; **espera o #2464** (ver abaixo) |
| Preservada | 0012, simplificada | `review/arostcp-tcp-keys-per-use` | validada; espera o #2449 |
| Preservada | B29, B32, reabertura | #2450, #2451, #2449 | abertos |
| **Retirada** | Crédito, semeadura, RDRAND 512:1, `GetSeededEntropy()`, `getentropy()` que recusa | #2459, #2460, #2461 fechados; `archive/*` | fora do roadmap |
| **Investigada, sem intervenção** | 0016 | [ISSUE-0016](../issues/ISSUE-0016.md) | encerrada |
| Limitação conhecida | mbedTLS, `security.library`, timesyncd | - | não modificados |

**Dependência achada ao validar:** sem o recurso, duas chamadas seguidas do fallback do master quase se repetem; o netmidid faz o ID de produto com duas (`71200dcd71200dc5`). No master (com `rand()`) não acontece. O netmidid não é autocontido no m68k sem a 0017: por isso espera por ela.

**Possibilidade futura, sem compromisso:** qualidade da fonte de software, `ReadEClock()` no coletor, drivers em `AddEntropy()`. Não iniciada.

**Validação integrada** (hosted: recurso novo, CRT da 0017, transporte da 0012 e netmidid na mesma imagem): 99 de 99 testes em 13 programas (cunit-entropy 9, mistura 3, CRT 9, rede 78). Não incluiu o DNS (#2456), testado antes em separado.

**Não testado:** hardware real; Darwin, BSD e Android; duas CPUs sorteando ao mesmo tempo.
