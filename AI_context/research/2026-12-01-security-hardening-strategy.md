# Security hardening do AROS: estratégia de publicação e estado

> Publicação e agrupamento: ver a [reorganização](2026-12-01-pr-reorganization.md) (2026-12-01).

2026-12-01. Cinco grupos são referência, não PRs. Nada aqui é validação em hardware físico: hosted x86_64 (um núcleo), m68k emulado (Amiberry), injeção no Linux, QEMU raspi3b (lógica) e leitura.

## PRs

| PR | Grupo | Escopo | Estado | Depende (integração) |
|---|---|---|---|---|
| [#2452](https://github.com/aros-development-team/AROS/pull/2452) | entropia | A + B1, 4 commits (mistura, crédito, hosted, hosted sem espera) | rascunho | nada |
| [#2457](https://github.com/aros-development-team/AROS/pull/2457) | entropia | RDSEED: zero é recusa; não é descartado na partida | pronto | nada |
| [#2458](https://github.com/aros-development-team/AROS/pull/2458) | entropia | aquecimento da Broadcom | rascunho | nada |
| [#2459](https://github.com/aros-development-team/AROS/pull/2459) | entropia | crédito por back-end, RDRAND 512:1 | rascunho | #2452 |
| [#2460](https://github.com/aros-development-team/AROS/pull/2460) | entropia | C: `GetSeededEntropy()`, `EIF_SEEDED` (proposta de ABI) | rascunho | #2452 |
| [#2461](https://github.com/aros-development-team/AROS/pull/2461) | CRT | D: `getentropy()` | rascunho | #2460 |
| [#2462](https://github.com/aros-development-team/AROS/pull/2462) | AROSTCP | 0012: chaves no primeiro uso, uma por uso, cookies renovados | rascunho | texto do #2449 |
| [#2456](https://github.com/aros-development-team/AROS/pull/2456) | DNS | ID e validação da resposta (2 commits) | pronto | nada |
| #2449, #2450, #2451 | anteriores | reabertura; configuração; teste dos timers | prontos | nada |

Conflitos de texto, sem dependência: #2457 e #2459 (uma linha do x86), #2458 e #2459 (back-end da Broadcom), #2462 e #2449 (3 trechos).

## Bloqueios

| PR | Abertura | Merge | Desenvolvimento | Complementar, não bloqueia |
|---|---|---|---|---|
| #2452 | nenhum | revisão | nenhum | Darwin, BSD, Android; outras arquiteturas |
| #2457 | nenhum | revisão | nenhum | CPU com o defeito; i386 em execução |
| #2458 | nenhum | **Pi real** (o tempo do aquecimento, o firmware, escrever com o bloco ligado) | nenhum | - |
| #2459 | nenhum | #2452; revisão | nenhum | PC só com RDRAND; AMD |
| #2460 | nenhum | **ABI aceita**; #2452; arm, riscv e ppc compilados; SMP delimitado | nenhum | execução em SMP |
| #2461 | nenhum | **#2460**; decisão sobre máquinas sem fonte | nenhum | TLS, resto do contrib |
| #2462 | nenhum | rebase depois do #2449 | nenhum | SMP, hardware, inundação real |
| #2456 | nenhum | revisão | nenhum | outros servidores de nomes, hardware |

## Ordem recomendada

Sem ordem entre si: #2456, #2457, #2458, #2450, #2451, #2452. Depois: #2449 e então #2462; #2452 e então #2459 e #2460; #2460 e então #2461.

## Não publicado

| Frente | Estado | O que falta |
|---|---|---|
| 0016 | comparada, recomendação abaixo | decisão; depende da 0017 só no m68k |
| 0017 (fallback da CRT) | issue, medido | escolher a melhoria; independente da D |
| D, restante | mbedTLS, security.library, netmidid | a C aceita |
| ISN e timestamp: renovação | **não** será feita sem evidência | conexões antes da semente em máquina real |
| m68k por eventos, RNG200 | sem código | hardware |
| B3 (ISSUE-0015) | aberta, separada; reproduzidores só locais | - |

## 0016: comparação

m68k **emulado**, custo por sorteio de 2 bytes (duas execuções), núcleo da C compilado no programa:

| Forma | us |
|---|---|
| sem reserva: trabalho de `GetEntropy()` | 640, 720 |
| sem reserva: só o gerador | 260, 366 |
| sem reserva: fallback da CRT | 273, 540 |
| reserva na pilha, enchida pelo recurso | 95, 78 |
| reserva na CRT | 86, 75 |
| **reserva no recurso** | **75, 75** |
| reserva na pilha, enchida pelo fallback (m68k hoje) | 65, 62 |
| trava da pilha e reserva no recurso | 156, 129 |

Série limpa do descarte por prazo no AROSTCP ([dados](../evidence/issue-0016/m68k-series)), 15 de 15 execuções válidas, datagramas em 25 s, média por execução: base 4475 (dp 43), 60 s 4595 (129), 0,5 s 4556 (164). Diferenças de +2,7% (p 0,07) e +1,8% (p 0,33), a favor das variantes: **nenhum custo detectado**; com 95%, a perda não passa de cerca de 0,5% e 2%. A dispersão entre execuções da mesma variante é de 1 a 4%.

| | AROSTCP + prazo | CRT | recurso | sem reserva |
|---|---|---|---|---|
| material anterior à semente | janela do prazo | nenhuma, se a CRT souber do estado | **nenhuma**: invalida sob a mesma trava da semente | nenhuma |
| concorrência | `splnet()` | trava nova por base | a trava que já existe | a trava que já existe |
| memória | 256 bytes | 256 por quem abre a stdc (tardia) mais trava | **256, uma vez** | 0 |
| custo por sorteio | como hoje | igual | igual, **se a pilha não segurar a sua trava** | 3 a 9 vezes mais |
| isolamento | da pilha | por base | um fluxo do gerador para todos; cada byte apagado ao sair | idem |
| quem ganha | AROSTCP | programas da stdc | todos | - |
| contrato | - | estado novo na CRT (#2004 muda) | `GetEntropy()` deixa de resemear a cada pedido pequeno | - |
| sem recurso (m68k hoje) | 62 a 65 us | idem, com fallback | **não existe**: cai no fallback, 273 a 540 us | 273 a 540 us |

**Recomendação:** reserva no recurso, para pedidos pequenos (até 15 bytes), como você preferia. A evidência confirma que **não** reintroduz o custo por chamada: o que custa é o semáforo, e a reserva no recurso usa um só. Dois limites: a pilha não pode segurar a própria trava ao pedir, e **no m68k sem o recurso a reserva da pilha não pode sair** antes de o fallback ficar barato (0017) ou o recurso entrar na ROM. Essa é a única dependência efetiva. Até lá, a expiração por prazo é aceitável como paliativo (sem custo detectado), não como solução. Decisão aberta.

## 0012: política de renovação

| Chave | Política | Por quê (medido) |
|---|---|---|
| ISN | primeiro uso, não renova | renovar não atrasou nenhuma das 19 reconexões com timestamps; sem eles, é como hoje (9 de 20 com 1 s, ISSUE-0013); com o #2449, sem timestamps, espera-se atraso em cerca de metade |
| timestamps | primeiro uso, não renova | renovar atrasou 13 de 19 reconexões em 1 s |
| balde do syncache | primeiro uso, não renova | renovar perde os 12 de 12 handshakes em curso |
| cookies | 32 s, com a anterior | com ela 18 de 18; sem ela 11 de 18 |

Conexões abertas não são afetadas por nenhuma (20 de 20 ecos). Sem fonte, nada é recusado e nada é prometido.

## Pendências antigas esclarecidas

- **As 4 falhas da `cunit-net-config`**: é o teste do #2450 sem a correção; falha igual no master sem modificação (0 de 4, executado). Não é regressão.
- **`done.log` ausente**: `cunit-net-uto`, o último, passa de minuto e meio e o limite da execução acabou antes. Com tempo: 7 de 7, no master e na variante instrumentada.
- **Controle negativo do `splnet()`**: as duas primeiras tentativas não serviam (uma não foi montada; na outra quem chama já está sob `splnet()`). A terceira solta o nível com `spl0()` (o dono do semáforo deixa de ser a tarefa, conferido por `ss_Owner`, considerando a recursão) e o restaura em seguida: 16 violações acusadas. Cookies: geração e validação, 89 usos.
- **Medição do m68k**: as séries simultâneas foram descartadas ([registro](../evidence/issue-0016/discarded-2026-12-01)).

## Critérios de encerramento

| | Fecha quando |
|---|---|
| 0011 | #2452, #2459, #2460 e #2461 com decisão; m68k por eventos e medidas em hardware ficam como issues próprias |
| 0012 | #2462 com decisão; renovação do ISN e do timestamp com evidência ou recusada com motivo |
| 0016 | arquitetura decidida e integrada, ou a expiração aceita formalmente |
| 0017 | repetição entre chamadas corrigida e documentação do que não é garantido |
| DNS | #2456 com decisão |

## Decisões

Consolidadas: crédito só das fontes do sistema; C com flag e chamada; ENOSYS e EAGAIN (provisórios até os mantenedores); chaves separadas, cookies renovados; #2004 preservado. Abertas: ABI da C; máquinas sem fonte na D; arquitetura da 0016; melhoria do fallback; `getentropy()` dos hospedeiros que não são Linux.
