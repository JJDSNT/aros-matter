---
id: ISSUE-0017
title: "CRT: fallback de arc4random() sem entropy.resource"
status: doing
priority: medium
type: research
owner: jaime
milestone: none
area: crypto
created_at: 2026-12-01
updated_at: 2026-12-01
tags: [upstream, crt, entropy, m68k]
blockers: []
depends_on: []
upstream_refs: [AROS@d62cf1f624 compiler/crt/stdc/__arc4random.c]
related_files: [AI_context/issues/ISSUE-0011.md, AI_context/issues/ISSUE-0016.md]
---

# Por quê

Sem `entropy.resource` (m68k hoje) tudo o que usa `arc4random*()` vem deste fallback. Não é só o AROSTCP: std do Rust (HashMap), mdnsd e qualquer programa do contrib que escolha `arc4random`.

# O quê

Três qualidades diferentes, que não se substituem:

| | O que é | Hoje | O que a melhora |
|---|---|---|---|
| estatística | a sequência não se repete nem tem padrão visível | **ruim entre chamadas**: cada chamada recomeça o gerador com um contador, sem aquecimento | manter o estado, ou aquecer; não precisa de fonte |
| inicialização | de onde parte, e se duas máquinas ou partidas coincidem | hora em segundos, endereço da pilha, da base e da tarefa | misturar EClock, posição do feixe, `battclock`; ainda adivinhável |
| imprevisibilidade criptográfica | quem vê saídas não acha as outras, nem adivinha a partida | **nenhuma**: xorshift de 128 bits, linear, com partida de poucos bits | só uma fonte com crédito (eventos, ISSUE-0011) **e** um gerador criptográfico |

As duas primeiras podem melhorar já; **não dão** a terceira, e isso precisa ficar escrito na documentação da função.

# O que se sabe (m68k emulado)

- Cargas seguidas de 256 bytes começam quase iguais; portas de 14 bits tiradas no mesmo ponto coincidem: 234 distintas em 256, em uma execução com os valores anotados; em todas as 6, 240 ou menos (esperado cerca de 254).
- Custo: 253 us para 2 bytes, 286 a 300 us para 256: quase tudo por chamada (`time()`).
- O contador é da base da stdc, que é por quem abre, sem trava: duas tarefas da mesma base podem lê-lo igual; o endereço da pilha e da tarefa ainda as separa.
- Com o recurso presente o fallback não é usado.

# Relação com as fontes por eventos

Se o recurso entrar na ROM m68k (só depois da ISSUE-0011, etapas B a D), o fallback deixa de ser o caminho normal. Até lá, e onde faltar o recurso, fica. Melhorá-lo não deve adiar nem substituir a fonte; e o recurso presente sem fonte é melhor gerador (ChaCha20), mas **também** não semeado.

# Alternativas (nenhuma escolhida)

| | Custo | Dá |
|---|---|---|
| aquecer (descartar as primeiras saídas) | alguns passos por chamada | estatística entre chamadas |
| estado na base da stdc | 16 bytes por base; exclusão a definir | estatística, e muito mais barato por chamada |
| ChaCha20 com a mesma partida | cerca de 1,3 KB de código na CRT | quem vê saídas não acha o estado; a partida segue adivinhável |
| recurso na ROM, sem fonte | cerca de 2,5 KB de ROM | idem, num lugar só; mas muda recusa em sucesso se a D não vier antes |

# Passos de validação

- [ ] quem mais usa `arc4random*()` no m68k, e para quê
- [ ] repetição entre partidas a frio, em hardware real
- [ ] custo das alternativas no m68k

# Critério de sucesso / falha

- Sucesso se: a sequência não se repete entre chamadas e a documentação diz o que não é garantido.
- Falha se: uma melhora estatística for apresentada como segurança.

# Log

- 2026-12-01: criada, separada da ISSUE-0016.
- 2026-12-01: fallback por chamada, m68k emulado: 273 e 540 us para 2 bytes; é o que impede retirar a reserva da pilha (ISSUE-0016). [estratégia](../research/2026-12-01-security-hardening-strategy.md).
- 2026-12-01: **suspensa** até se saber se a decisão do Kal a abrange; a falha de `arc4random_uniform()` no m68k fica como evidência ([registro](../research/2026-12-01-entropy-decision.md)).
- 2026-12-01: **#2464 aberto** (sem draft; autorizada pelo mantenedor; autocontida; sem autodocs). Validada também no hosted (que é SMP) sem o recurso: 2 de 9 falham no master, 9 de 9 com ela.
