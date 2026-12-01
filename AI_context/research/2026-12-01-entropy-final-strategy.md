# Segurança: estratégia revista depois da avaliação do Kal (2026-12-01)

Substitui o agrupamento da [reorganização](2026-12-01-pr-reorganization.md) onde diverge. Fundamento: [avaliação](2026-12-01-entropy-policy-review.md). **Proposta: nenhum PR alterado até a aprovação.** A avaliação do Kal veio pelo mantenedor; não há texto dele nos PRs.

## Classificação

| Intervenção | Estado | Por quê |
|---|---|---|
| Mistura em 32 bytes | **preservada** | deficiência concreta: amostras iguais a 32 bytes se cancelam; teste falha sem ela |
| Hosted | **preservada, simplificada** | hosted só tinha o coletor de software; sem crédito, mistura na hora como os outros back-ends |
| RDSEED (#2457) | **preservada** | documentação da AMD e da Intel; injeção |
| Broadcom (#2458) | **preservada, à espera** | três sistemas fazem; falta o Pi |
| DNS (#2456) | **preservada** | RFC 5452; complexidade 32 |
| Fallback da CRT (0017) | **preservada** | um teste existente falha no m68k; 4 a 6 vezes mais barato |
| netmidid | **preservada** | premissa do recurso |
| 0012 | **preservada, um ponto a decidir** | ver abaixo |
| 0016 | **a decidir: sem alteração** (recomendado) | perdeu a deficiência |
| Crédito, RDRAND 512:1 (#2459) | **retirada** | política |
| `GetSeededEntropy()`, versão 2, `EIF_SEEDED` (#2460) | **retirada** | política, ABI |
| `getentropy()` que recusa (#2461) | **retirada** | incompatível, recusa permanente |
| ISSUE-0011 (contrato) | **encerrada como investigação** | conclusões ficam |

## #2452: um ou dois PRs

Um, com dois commits (`review/entropy-mix-hosted`, local, sobre o master: `9a246daba0` e `08358454bf`). São independentes (um mexe em `rom/entropy`, o outro em `arch/all-unix`), mas pequenos, reconhecidos, e reaproveitam o PR já pronto para revisão sem abrir outro. Se o Kal preferir separar, cada um sai sozinho sem mudar.

Diferença em relação ao #2452 de hoje: saem `c9e7c30627` (crédito, `eb_Pool`, `eb_Seeded`, `bits` ignorado) e `eb_HWBits`; `d0d4339f31` e `92c034b458` viram um commit. Voltam como no master: `AddEntropy()` com `bits`, `eb_Bits`, mistura imediata em cada `GetEntropy()`. A versão atual fica guardada nos ramos do fork.

Falta antes de publicar: compilar, testes do hosted, falhas injetadas (símbolo ausente, falha, falha no começo) e CI.

## 0016: o que sobra sem semeamento e sem crédito

| Benefício alegado | Depende do que saiu? | O que se mediu |
|---|---|---|
| invalidar na semente | **sim** | não há mais o instante |
| material novo entra logo | em parte | nenhuma fonte tardia na árvore: ninguém chama `AddEntropy()`, e as de hardware estão prontas na partida (a Broadcom em aquecimento, antes do AROSTCP) |
| desempenho | não | só importa se a reserva da pilha sair: um sorteio de 2 bytes por `GetEntropy()` custa 640 a 720 us no m68k emulado (que não tem o recurso), contra 75 com estoque |
| reserva única | não | 260 bytes a menos na pilha, 256 a mais no recurso |
| tirar a redundância | não | no m68k, com o fallback novo, sem reserva custa 56 a 72 us por sorteio contra 62 a 65: igual. No hosted, sem reserva e sem estoque: 323 a 336 mil datagramas em 25 s; com estoque 371 a 394; base 299 a 386 (dispersa) |

| Opção | Complexidade | Ganho |
|---|---|---|
| **S0: deixar como está** | nenhuma | nenhum, e nenhuma deficiência concreta sem fonte tardia |
| S1: expiração por prazo no AROSTCP | 24 linhas | limita a janela; sem custo detectado |
| S2: estoque no recurso e retirada da reserva | cerca de 70 linhas e contrato de `GetEntropy()` para pedidos pequenos | centraliza; útil se houver fontes tardias |
| S3: retirar a reserva, sem estoque, com a 0017 | remove código (144 bytes de texto, 260 de bss) | mais simples; custo no PC por pacote |

**Recomendação: S0 agora.** O que o mantenedor adotou (S2) respondia à transição de semente; sem ela, a deficiência demonstrada (192 bytes de antes) só existe com uma fonte tardia, e só a nossa, simulada, existe. S2 e S3 ficam no fork, com as medidas, para quando houver uma fonte assim. A série do m68k termina e fica registrada de qualquer modo.

## 0012: o primeiro commit perdeu o ganho medido

As chaves no primeiro uso só rendem quando a entropia chega depois da partida: no cenário 2 da bancada, simulado. Sem fonte tardia, o sorteio na partida e no primeiro uso dão o mesmo. O segundo commit (chave por uso, cookies renovados com a anterior válida) tem mérito próprio e medido, e o contrato de `splnet()` também.

| | |
|---|---|
| A | manter os dois commits (simples, sem dano: 176 bytes) |
| **B** | ficar com as chaves por uso e os cookies, sorteadas na partida, e o contrato de `splnet()`; sai o primeiro uso e o atalho da reserva |

Recomendo **B**: menor e sem promessa que hoje não se cumpre. Retomar o primeiro uso com uma fonte tardia.

## Dependências conferidas

Nenhuma linha de DNS, 0012, 0017, netmidid, RDSEED e Broadcom usa crédito, semeamento ou `GetSeededEntropy()` (busca nos diffs: 0 em todos). Textos: a frase da 0017 sobre `getentropy()` corrigida no ramo; os textos do #2456 e #2457 não citam; o da 0012 cita e será reescrito.

## Ordem

Já abertos: #2449, #2450, #2451, #2456, #2457. Depois da aprovação: #2452 reescrito; #2459 fechado. Depois de validar: 0017, netmidid. Depois do #2449: 0012. Com Pi: Broadcom. Nada em draft.

## Pendências

Série do m68k em curso; SMP da 0017 por compilar; hardware real: nenhum.
