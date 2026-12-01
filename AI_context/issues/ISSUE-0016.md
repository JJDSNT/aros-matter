---
id: ISSUE-0016
title: "AROSTCP: a reserva de kern_random() atravessa a transição para semeado"
status: doing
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
