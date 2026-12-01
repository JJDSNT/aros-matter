---
id: ISSUE-0016
title: "AROSTCP: a reserva de kern_random() atravessa a transição para semeado"
status: done
priority: medium
type: bug
owner: jaime
milestone: none
area: network
created_at: 2026-12-01
updated_at: 2026-12-01
tags: [upstream, arostcp, entropy]
blockers: []
depends_on: []
upstream_refs: [AROS@d62cf1f624 workbench/network/stacks/AROSTCP/bsdsocket/kern/kern_random.c]
related_files: [AI_context/evidence/issue-0012-late]
---

# Por quê

O que a pilha sorteia depois de a máquina ter entropia ainda pode vir de antes. Existe sem as chaves do TCP e sem a [ISSUE-0012](ISSUE-0012.md). **Gravidade não classificada** (mantenedor: não pelo tamanho da reserva).

# O quê

Consumidores, consequências e invalidação. **Fora:** as chaves do TCP (0012); dependência nova do recurso (#2004).

# O que se sabe (hosted, fonte atrasada, executado)

- Uma carga de 256 bytes na partida, 192 ainda lá 8 s depois; nenhuma nova carga nos testes. 24 sorteios pequenos depois de semeado saíram da carga antiga em duas conexões locais (2 a 4 bytes cada).
- Num sistema quieto dura até ser gasta: sem prazo.

| Consumidor | bytes | Para quê | Consequência do material adivinhável |
|---|---|---|---|
| `inpcb_pickport()` | 4 | porta efêmera, TCP e **UDP**, portas das consultas DNS inclusive | a proteção da RFC 6056 contra quem está fora do caminho deixa de valer para os sorteios dessa carga |
| `ip_randomid()`, `ip_input`, raw | 2 | ID IPv4 | previsão de ID (RFC 7739): injeção de fragmento e contagem de tráfego |
| `ip6_output` | 4 | ID de fragmento IPv6 | idem |
| `in6_generate_random_iid()` | 8 | IID temporário | o endereço temporário dura horas a dias (RFC 8981): **sobrevive à carga** |
| `tcp_init()` | 36 | chaves e relógio | 0012; duram até reiniciar |
| ARP/ACD | 4 | atrasos | nenhuma de segurança |

O tamanho engana: um valor de 8 bytes que vira endereço, ou de 4 que vira porta de um socket duradouro, vive mais que a reserva. O quanto é adivinhável depende do estado sem semente: sem recurso (m68k) é o fallback da CRT; com recurso, o coletor de software. **Não medido.**

# Invalidação: alternativas

| | Como | API | Custo |
|---|---|---|---|
| I1 | ver `EIF_SEEDED` a cada sorteio até virar; descartar uma vez | o AROSTCP consulta o recurso: contra o #2004 | uma chamada por sorteio até semear, depois um teste |
| I2 | a CRT diz (função nova) | da CRT | igual |
| I3 | prazo: recarregar a cada N s | nenhuma | um relógio por sorteio, uma recarga por prazo; janela de N s |
| I4 | carga menor (32) | nenhuma | 8 vezes mais recargas |
| I5 | sem reserva | nenhuma | uma chamada à CRT por pacote |

- I1 testado (variante V): 224 e 196 bytes descartados no primeiro sorteio depois de semeado, recarga com semente, zero sorteios da carga antiga. Prova o efeito, não a forma.
- Custo da CRT sem recurso, m68k **emulado**: 253 us para 2 bytes, 286 us para 256 (o custo é por chamada, não por byte). I5 pagaria isso por pacote; I4, por 16 sorteios de ID. Com o recurso, os números são outros: cada `GetEntropy()` resemeia 56 bytes (0,40 ms emulado) e gera.
- **I3 parece a menor sem API**, se uma janela curta for aceitável.

# Concorrência

- `kern_random()` roda sob `splnet()`, de qualquer tarefa; a recarga pode esperar o semáforo do recurso com o spl na mão: já é assim hoje.
- Semear acontece noutra tarefa, a qualquer momento. Uma carga pedida antes e recebida depois: ver o estado **antes** de pedir e guardar esse valor com a carga é conservador (no máximo descarta uma boa).
- O estado não volta atrás: ler sem trava basta.
- Quem já recebeu bytes fica com eles: portas abertas, endereços temporários. Invalidar não os refaz.

# Protótipo do descarte por prazo (2026-12-01, experimental)

Ramo local `proto/random-age`: a reserva é zerada 60 s depois de carregada, pelo timer lento da pilha (nenhum relógio por sorteio).

- Hosted, fonte atrasada: 12 sorteios depois de semeado ainda vieram da carga antiga; aos 60 s foram descartados 164 bytes; os 12 seguintes vieram de uma carga com semente. **Reduz a janela, não a elimina.**
- m68k emulado: +96 bytes de texto, +4 de bss no núcleo; duas vezes por segundo um semáforo e uma comparação (58 us cada, 0,012% do tempo); uma recarga de 0,30 ms por minuto, só se houver sorteios. Conexão, `timers` e `ports` iguais à base.
- A janela é o prazo inteiro; um prazo menor custa mais recargas; nenhum prazo garante.

## Sincronização, revista

A frase "ler sem trava basta" valia só para o **estado** (monótono). A **reserva** (bytes, `left`, idade, geração) precisa de exclusão:
- Hoje: `splnet()`, um semáforo. A recarga acontece com ele na mão; o descarte também deve acontecer.
- O atalho do protótipo da 0012 (16 bytes ou mais, direto na CRT) sai de `splnet()`: não toca a reserva, mas duas tarefas podem chamar a CRT ao mesmo tempo. O recurso serializa; o **fallback** da CRT incrementa um contador sem trava: numa coincidência, o valor depende ainda do endereço da pilha e da tarefa.
- Marcar a carga com a geração vista **antes** de pedir, e comparar sob o mesmo spl.
- Bytes já copiados para fora não voltam.

## Interface interna da CRT (sem API pública)

| | Como | Contra |
|---|---|---|
| geração na base da stdc, por função só do linklib | `stdc.static` lê um campo | layout interno vira contrato |
| a CRT guarda o "semeado" visto na última entrega | idem | idem; e é por base, não por sistema |
| `arc4random_buf()` mais lento, sem reserva na pilha | nada novo | custo por pacote |
| a reserva passa à CRT | a CRT, que fala com o recurso, invalida a sua | muda quem paga; **desacopla de verdade**: ninguém acima precisa saber |

A última é a mais coerente com o #2004: a reserva existe porque cada chamada à CRT é cara; se a CRT a tivesse, o AROSTCP não precisaria da sua, e a invalidação ficaria onde o estado é conhecido. A decidir com os mantenedores; toca a stdc.

## O fallback da CRT no m68k

Medido com a pilha (m68k emulado, sem recurso): em cargas seguidas de 256 bytes as **primeiras palavras quase se repetem** (o contador só muda alguns bits e não há aquecimento). Portas sorteadas no mesmo ponto de cargas diferentes saíram iguais: 234 distintas em 256, em todas as execuções; o esperado é cerca de 254. Deficiência da CRT, à parte: aquecer o gerador ou manter o estado entre chamadas não muda API nem dá garantia, mas evita a repetição. Não corrigido.

# Passos de validação

- [ ] quanto do estado sem semente é adivinhável, por arquitetura
- [ ] IID temporário: regenerar ao semear, ou aceitar
- [ ] custo no m68k com o recurso presente (hoje ausente)
- [ ] escolha entre I1 e I4, com o #2004 preservado

# Critério de sucesso / falha

- Sucesso se: nada sorteado depois de semeado vem de antes, dentro de uma janela declarada, sem custo por pacote no m68k.
- Falha se: exigir dependência nova do recurso sem necessidade demonstrada.

# Log

- 2026-12-01: criada, separada da 0012.
- 2026-12-01: protótipo do descarte por prazo, sincronização revista, interface interna da CRT, e a repetição no fallback.
- 2026-12-01: série limpa do m68k, comparação das quatro formas e recomendação (recurso, com a ressalva do m68k). [estratégia](../research/2026-12-01-security-hardening-strategy.md). A conclusão "dentro do ruído" anterior foi retirada; a nova vale para a série limpa.
- 2026-12-01: reavaliada sem semeamento: recomendado não alterar; S1 a S3 documentadas. [Estratégia](../research/2026-12-01-entropy-final-strategy.md).
- 2026-12-01: **suspensa** até se saber se a decisão do Kal a abrange ([registro](../research/2026-12-01-entropy-decision.md)).
- 2026-12-01: **encerrada: investigada, sem necessidade de intervenção na arquitetura atual** (não é "corrigida"; nenhum código upstream). Sem fonte tardia real na árvore não há deficiência concreta; o que se viu dela foi com fonte **simulada**. Custos e séries são reais: [série 2 do m68k](../evidence/issue-0016/m68k-series-2/README.md) (sem reserva com o fallback do master: -5,0%, p 0,016; com a 0017 sem diferença detectada). No mesmo dia o Nick escreveu no master (`d915efdb32`) que a pilha depende só de `arc4random_buf()` e a reserva evita uma chamada por pacote. Protótipos em `archive/entropy-stock`, `archive/arostcp-random-*`.
