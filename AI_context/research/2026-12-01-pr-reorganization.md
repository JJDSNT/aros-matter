# Reorganização dos PRs de segurança (proposta, nada alterado ainda)

2026-12-01. Substitui a parte de publicação da [estratégia](2026-12-01-security-hardening-strategy.md). Motivo: drafts deixam de ser o padrão (posição do Kal, trazida pelo mantenedor; não há comentário nos PRs). Desenvolvimento segue em ramos do fork.

## Premissa (citada pelo mantenedor)

> entropy.resource is not meant to be accessed by applications - it is for the CRT to obtain software or hardware produced entropy. Applications are meant to use the standard C functionality to access it.

| Peça | Conforme? | O que fazer |
|---|---|---|
| #2452, #2457, #2458, #2459 | sim: internos do recurso | nada no código; no #2452, trocar "who makes keys" por "the C runtime" |
| C | código sim; **texto não**: autodoc e PR falam a quem faz chaves | reescrever: contrato entre o recurso e a CRT; aplicações: `getentropy()` |
| `EIF_SEEDED` | sem consumidor: a CRT usa a chamada, e aplicações não devem ver o recurso | **decisão**: retirar (menos ABI) ou manter só como diagnóstico. Recomendo retirar |
| D | sim: é a interface das aplicações | nada |
| 0012, AROSTCP | sim: `arc4random_buf()` | nada |
| 0016 (estoque) | sim: some do AROSTCP, fica atrás da CRT | tirar do PR a tabela que fala da pilha como cliente direto |
| 0017 | sim: dentro da CRT | nada |
| consumidores diretos de hoje | `security.library`, mbedTLS, timesyncd (Nick Andrews), **netmidid (nosso)** | netmidid migra para `arc4random_buf()` ou `getentropy()`, PR próprio; mbedTLS passaria a `getentropy()`; `security.library` é da ROM, a decidir com os mantenedores |

Isto também muda a D: os "consumidores a migrar" deixam de ir para `GetSeededEntropy()` e vão para `getentropy()`.

## PRs propostos

| | Conteúdo (commits) | Estado | Pré-requisito para submeter |
|---|---|---|---|
| **1. #2456** | DNS: ID; resposta | pronto | nenhum: manter |
| **2. #2457** | RDSEED: zero; recusa | pronto | nenhum: manter |
| **3. #2452 + #2459** | entropia: mistura, crédito, hosted, hosted sem espera, RDRAND 512:1 (5) | pronto; o quinto já validado | nenhum: acrescentar o commit ao #2452 e fechar o #2459 |
| **4. fallback da CRT (0017)** | 1 commit | código pronto, série do m68k em curso | fim da série e build SMP |
| **5. C + D** | contrato recurso/CRT; `getentropy()` (2) | pronto; falta o texto e a decisão sobre a flag | **3 integrado**; compilar arm, riscv e ppc |
| **6. ciclo de vida da aleatoriedade (0016)** | estoque no recurso; retirada da reserva do AROSTCP (2) | estoque pronto; retirada é protótipo | **3 e 4 integrados** |
| **7. 0012** | primeiro uso; chaves por uso (2) | pronto | **#2449 integrado**, rebase |
| **8. Broadcom** | 1 commit | pronto em lógica | **Raspberry Pi real** |
| 9. netmidid pela CRT | 1 commit | não começado | nenhum |

Também abertos: #2449, #2450, #2451 (sem mudança).

**Por que assim**
- **3:** o #2452 credita o RDRAND em excesso e o #2459 o corrige: separados, o primeiro entra com defeito conhecido. O mesmo arquivo, a mesma pergunta.
- **4 separado do 6:** corrige sozinho um teste existente que falha no m68k, não depende de nada; preso ao 6 esperaria o #2452.
- **5 junto:** pela premissa a C é o contrato da CRT, e a D é seu único consumidor: a ABI se julga pelo uso.
- **6 junto:** o estoque só se justifica por tirar a reserva da pilha; a retirada depende do estoque e do fallback.
- **7 sozinho:** não depende do 6; o atalho por cima da reserva (16 bytes) sai com a reserva, em uma linha.
- **2 fora do 3:** sem dependência; agrupar o faria esperar.

## Ordem

Já: 1, 2, 3, 4 (quando pronto), #2449, #2450, #2451. Depois de 3: 5. Depois de 3 e 4: 6. Depois do #2449: 7. Com hardware: 8. Independente: 9.

No máximo **sete** abertos ao mesmo tempo (hoje onze): #2449, #2450, #2451, #2452, #2456, #2457 e o 4. Se for muito, o 4 espera um dos três antigos.

## Drafts abertos hoje

| PR | Proposta |
|---|---|
| #2458 Broadcom | fechar por ora; ramo `review/entropy-bcm-warmup` fica |
| #2459 RDRAND | fechar como incorporado ao #2452 |
| #2460 C, #2461 D | fechar por ora; voltam juntos como um só; ramos `review/entropy-seeded`, `review/entropy-getentropy` |
| #2462 0012 | fechar por ora; volta depois do #2449; ramo `review/arostcp-tcp-keys` |

Cada fechamento com uma frase em inglês sobre quando volta. Os ramos não mudam; textos dos PRs em `pr-bodies/`, patches em `evidence/`.

## Maturidade para submeter

1. Sem PR aberto de que dependa (ou agrupado com ele).
2. Teste novo que falha sem a mudança; suítes afetadas iguais ao master.
3. Cada commit compila sozinho, sem avisos; m68k compilado, e executado quando tocar o caminho dele.
4. cppcheck e flawfinder limpos; CI limpo.
5. Conforme à premissa acima.
6. Limites escritos: hardware, SMP, arquiteturas não executadas. Não bloqueiam, salvo se forem o próprio objeto (Broadcom).

## Sem mudança

Nenhum código já conforme é alterado. B3 continua fora. Decisões: agrupamentos acima; `EIF_SEEDED`; quem trata a `security.library`.
