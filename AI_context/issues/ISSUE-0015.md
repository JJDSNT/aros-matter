---
id: ISSUE-0015
title: "AROSTCP: esgotamento do pool de mbufs sem recuperação observada (B3)"
status: backlog
priority: high
type: bug
owner: jaime
milestone: none
area: network
created_at: 2026-11-30
updated_at: 2026-12-13
tags: [upstream, arostcp, mbuf, tcp, robustness]
blockers: []
depends_on: []
upstream_refs: [workbench/network/stacks/AROSTCP/bsdsocket/kern/uipc_mbuf.c, workbench/network/stacks/AROSTCP/bsdsocket/netinet/tcp_subr.c]
related_files: [AI_context/bugs.md, AI_context/evidence/2026-11-30-b3-pool]
---

# Por quê

Com o pool de mbufs esgotado, a rede inteira deixa de servir, e não só as conexões que o ocuparam. Não bloqueia as outras intervenções no AROSTCP (mantenedor, 2026-11-30); a investigação é separada.

# O quê

Isolar a causa e entender a ausência de recuperação, para então decidir se há correção e qual. **Fora:** implementar antes disso; B29 e B92 (configuração do pool).

# O que se sabe

**Pelo código** (2026-11-10, detalhe no B3 de [bugs.md](../bugs.md)): `tcp_drain()` é vazio; `m_reclaim()` só roda na falta de mbuf, a falta de cluster não chama nada; as filas de remontagem têm limite por conexão, não global; os buffers padrão não entram no orçamento do autosizing. O FreeBSD limita a remontagem globalmente a 1/16 do pool (do relatório da sessão; conferir na versão usada).

**Medido** (2026-11-30, hosted x86_64, imagem de antes do #2448, pool de 4 MB, uma execução):

| | antes | depois |
|---|---|---|
| clusters em uso | 256/256 | 1599/1600 |
| memória da rede | 642 KB (100%) | 4016 KB (99%) |
| tirado do sistema | 1026 KB | 4046 KB |
| pedidos recusados / adiados | 0 / 0 | 0 / 0 |
| chamadas a rotinas de drenagem | 0 | 5 |

- Do relatório da sessão: com o pool assim, nenhuma conexão nova funcionou e o ping se perdeu; depois de fechadas as conexões, seguia 99% ocupado 4 s mais tarde.
- A condição envolvia dados fora de ordem em várias conexões. **Isso não mostra que as filas de remontagem sejam a causa**: não houve controle.
- As drenagens foram chamadas (5) e o contador de pedidos recusados ficou em 0: não explicado.
- No esgotamento medido antes (auditoria), os clusters estavam em buffers não lidos, com a remontagem vazia.

# Questões abertas

1. É próprio da remontagem, ou também com dados em ordem que a aplicação não lê?
2. Volta sozinho com o tempo? Quanto? O que guarda os mbufs depois que as conexões acabam (quem é o dono de cada um)?
3. Por que conexões novas e ICMP param: falta de mbuf, de cluster, ou reserva de recepção do driver?
4. Por que o contador de recusas fica em 0?
5. Outras arquiteturas e pools (m68k) dão o mesmo?

# Alternativas (nenhuma escolhida)

| Alternativa | Ajuda se | A conferir |
|---|---|---|
| `tcp_drain()` de verdade | os mbufs estão na remontagem | dados já anunciados por SACK podem ser descartados? (RFC 2018 §8); chamar também na falta de cluster |
| limite global das filas de remontagem | idem, por prevenção | fração do pool; tratar quem perde o buraco |
| contabilidade geral dos buffers | a causa é geral | autosizing, limite por socket e global (pressão de memória do Linux, mencionada sem verificação) |
| reserva para o essencial | recepção e controle morrem junto | custo no m68k |

# Passos de validação

- [ ] controle: com e sem dados fora de ordem, mesma ocupação
- [ ] recuperação ao longo de minutos, com o estado dos contadores
- [ ] dono de cada mbuf retido
- [ ] FreeBSD e Linux: versão e trecho citados
- [ ] hosted e m68k

# Critério de sucesso / falha

- Sucesso se: a causa está isolada com controle, e a decisão (corrigir ou não, e como) decorre dela.
- Falha se: uma correção for proposta sem responder às questões 1 e 2.

# Evidências

- [evidence/2026-11-30-b3-pool](../evidence/2026-11-30-b3-pool): contadores antes e depois.
- Os programas de reprodução ficam **só locais** até haver correção: o repositório é público e o defeito não está corrigido no upstream.

# Decisões tomadas

- 2026-11-30 (mantenedor): tratar em separado, sem bloquear o resto do AROSTCP.

# Log

- 2026-11-30: criada. As investigações de duas sessões foram interrompidas antes das questões 1 e 2.
- 2026-12-12: **as mudanças do Kal não corrigiram o B3.** O master atual (imagem `37ec9a91d0`, AROSTCP igual ao master `5959a5dd56`) traz os locks próprios do pool de mbufs e de cada buffer de socket (`ca92f92f29`, 5.57) e os ponteiros de cauda e o autosizing (`5477558287`, 5.56). No código, `tcp_drain()` segue vazio e a falta de cluster (`MCLALLOC`) segue sem drenagem; `m_reclaim()` agora desiste se outra tarefa tem a pilha. Medido com o pool padrão, nas mesmas condições de 30/11, o resultado é igual: 1599/1600 clusters, 5 drenagens, 0 recusas. **175 s depois, o pool segue 99% ocupado e a pilha não responde.** Contadores em [evidence/2026-12-12-b3-pool](../evidence/2026-12-12-b3-pool/). A reprodução e sua saída ficam fora do repositório.
  - **Hipótese (não confirmada):** sem cluster livre, a recepção descarta os segmentos (inclusive os RST) que fechariam as conexões; a memória ficaria presa por conexões que só seriam soltas por um pacote que a pilha não consegue receber. Observado só que o AROS não mandou RST e que os RSTs vindos de fora não liberaram nada. Falta mostrar onde eles são descartados.
- 2026-12-12 (mais tarde): **diagnóstico causal concluído**, medido no master e confirmado no código. Ele responde onde os RSTs se perdem e por que a recuperação existente não solta os clusters (questões 2 e 3). Ficou fora do repositório, com a reprodução, até se decidir o que publicar. As questões 1 e 5 continuam em aberto. Nenhuma correção foi escolhida.
- 2026-12-12 (fim do dia): o B3 são **dois defeitos independentes**, medidos separadamente: cada um persiste com o outro resolvido. Juntos formam um impasse. A fila de órfãos desativada no `if_sana.c` foi examinada: é um gancho nunca implementado, já desativado em 2009, e não serviria à recuperação. Detalhes fora do repositório, como os da reprodução. Nenhuma correção foi escolhida.
- 2026-12-12 (noite): **questão 1 respondida** (medida; detalhes fora do repositório). Comparação feita no código com o 4.3BSD Net/2 (o ancestral direto, via AmiTCP), o AmiTCP da importação de 2009, o KAME (origem do IPv6), o 4.4BSD-Lite2, o FreeBSD 4.11 e o atual, o NetBSD e o OpenBSD. Ela separa as lacunas herdadas do Net/2 das divergências introduzidas no AmiTCP e no AROSTCP. Genealogia em [research/2026-12-12-arostcp-genealogy.md](../research/2026-12-12-arostcp-genealogy.md). Cada defeito tem mecanismo consolidado numa BSD da qual o AROSTCP descende, local a um ou dois arquivos, sem intervenção arquitetural. Detalhes fora do repositório. Nenhuma correção foi escolhida. Fica aberta a questão 5 (m68k).
- 2026-12-12 (noite): **decisão do usuário: a restrição de publicação não se aplica ao PR do B3.** "A pessoa que vai avaliar tem que poder reproduzir o erro": o PR traz a reprodução (programa auxiliar e passos no host). Implementação na branch `review/arostcp-rx-recovery` (defeito B; defeito A, remontagem). Limites conhecidos ficam numa seção própria do PR.
- 2026-12-12 (noite): branch `review/arostcp-rx-recovery` completa (três mudanças + 5.59, local, não publicada): suíte cunit-net 76/76 nas duas execuções, precodacy limpo, sem avisos. Qualificadas no hosted contra o master, cada mudança separadamente, incluindo o watchdog (build instrumentada só para o teste) e, na drenagem, o acionamento separado da liberação das filas. Falta a medida no m68k. Publicação depois da revisão do texto do PR pelo usuário.
- 2026-12-12 (noite): **PR [#2717](https://github.com/aros-development-team/AROS/pull/2717) aberto** (4 commits, 5.60/kernel v0.99 depois do #2714, que usa 5.59; conflito só no `version.h`). Com reprodução, limitações residuais documentadas e m68k declarado não qualificado. Depois: prioridade inference, KITT e ModelHub (decisão do usuário).


# Pendências após o PR #2717 (2026-12-13)

Fonte: [Known limitations and follow-up work do PR #2717](https://github.com/aros-development-team/AROS/pull/2717). Correção submetida, ainda aberta no upstream; não considerar o B3 encerrado. A intervenção elimina o impasse observado, não toda pressão de memória. Itens abaixo ficam em backlog, sem iniciar implementação nem alterar a prioridade das frentes Sapience.

- [ ] Pressão agregada dos buffers TCP padrão: orçamento de autosizing (3/8 do pool) cobre apenas crescimento; buffers padrão de 128 KB ficam fora, com sb_mbmax de até duas vezes esse valor. Dados em ordem já reconhecidos não podem ser descartados pela drenagem. Investigar políticas de admissão/reserva sob pressão, sem presumir solução.
- [ ] Dimensionamento pool/buffers: avaliar defaults, piso do pool e limites de janela sob pressão, equilibrando vazão e memória, especialmente no m68k. Separado de B29/B92 (configuração).
- [ ] Drenagem de fragmentos IPv6: acompanhar B101 em bugs.md; paridade com IPv4, limites atuais de 64 fragmentos/16 filas.
- [ ] Contadores SANA-II: acompanhar B99 em bugs.md; PR conta seus descartes em if_iqdrops, demais contadores e leitura das estatísticas do driver permanecem pendentes.
- [ ] Regressão dedicada e determinística para recepção sob pressão, incluindo reciclagem, recuperação pelo watchdog e limite/drenagem da remontagem. As 76 suítes existentes passaram, mas não exercitam deterministicamente esses caminhos.
- [ ] Qualificação m68k: build, tamanho e comportamento sob pressão ainda não medidos.
- [ ] Acompanhar review/merge upstream e eventual ajuste de version.h em relação ao #2714; verificar a correção no master após integração.

Acompanhar fechamento em [followup.md](../followup.md). As limitações residuais são trabalhos futuros independentes, não requisitos adicionais para ampliar o PR atual.
