---
id: ISSUE-0012
title: "AROSTCP: transição e rotação das chaves do TCP (tcp_secret_key, tcp_ts_key)"
status: doing
priority: medium
type: research
owner: jaime
milestone: none
area: network
created_at: 2026-11-30
updated_at: 2026-11-30
tags: [upstream, arostcp, security, entropy, rfc6528, syncookies, syncache]
blockers: []
depends_on: [ISSUE-0011]
upstream_refs: [AROS@83004d5cc9 workbench/network/stacks/AROSTCP/bsdsocket/netinet/tcp_subr.c, tcp_syncache.c, tcp_compat.h, kern/kern_random.c]
related_files: []
---

# Por quê

As chaves são sorteadas em `tcp_init()`, uma vez, antes de qualquer fonte de eventos poder semear, e nunca trocadas. Uma semeadura posterior (ISSUE-0011) não melhora uma chave já fraca. Direção de **investigação**, aprovada pelo mantenedor; não é decisão de implementação criptográfica. Nada começou.

# O que se sabe (lido no código, nada executado)

| Uso | Chave | Domínio | Vida do valor produzido |
|---|---|---|---|
| ISN (RFC 6528) | `tcp_secret_key` | `TCPH_ISN` | a conexão, e TIME_WAIT da quádrupla |
| SYN cookie (RFC 4987) | `tcp_secret_key` | `TCPH_COOKIE` | cerca de 6 s (`diff > 6`, contador de 1 s) |
| balde do syncache | `tcp_secret_key` | `TCPH_SYNCACHE` | enquanto a entrada existir |
| deslocamento do timestamp (RFC 7323 5.4) | `tcp_ts_key` | `TCPH_TSOFF` | a conexão (e cookie com timestamp, a conferir) |
| `tcp_iss` | não é chave | - | relógio, parte do ISN e o contador do cookie |

O hash é SipHash-2-4 com separação de domínio (`tcp_conn_hash()`). Corrige a ISSUE-0011, que sugeria chaves separadas por uso como se não houvesse separação: a criptográfica existe; separar **chaves** serve para poder trocar cada uma sem as outras.

A reserva de `kern_random()` (256 bytes) pode guardar sobra de antes da semeadura.

# Questões

## Conexões existentes
- Estabelecidas guardam seu ISN, e o deslocamento de timestamp, em si: a troca não deveria tocá-las. Conferir que nada recalcula a partir da chave (retransmissão de SYN, reabertura, estatística).
- **TIME_WAIT:** uma conexão nova na mesma quádrupla precisa de ISN acima do último usado. Com chave nova, `F()` salta para qualquer lado. Opções: manter a chave antiga para quádruplas em TIME_WAIT; comparar com o estado do TIME_WAIT na hora de aceitar; adiar a troca. Ver o que o RFC 6528 e o RFC 9293 (3.4) pedem e o que Linux e FreeBSD fazem, com citação.
- Timestamp: com deslocamento novo na mesma quádrupla, o PAWS do par e o uso de timestamps no TIME_WAIT (RFC 6191) mudam.

## Cookies em trânsito
- Válidos por cerca de 6 s: aceitar pela chave nova ou pela anterior por um prazo um pouco maior, e só gerar com a nova. A anterior é apagada depois.
- Custo: até 4 hashes por ACK inválido em vez de 2; medir sob inundação, em especial m68k.
- Duas chaves aceitas dobram a chance de um cookie adivinhado; 24 bits de hash. Quantificar.

## Syncache
- O balde é função da chave: trocar com entradas dentro as perde. Opções: chave própria do balde, que não precisa mudar com as outras; redistribuir; esvaziar em geração dupla.
- `sc_iss` e `sc_tsoff` ficam na entrada: não dependem de recalcular. Conferir.

## Quando trocar
- Ao passar a "semeado" (aviso do recurso ou consulta, ISSUE-0011); depois, periodicamente ou nunca: precisa de motivo, pois cada troca tem o custo acima.
- Trocar cedo, antes de haver conexões, é quase de graça: vale esperar a semeadura por um tempo curto na partida? Sem atrasar o boot.
- Com `tcp_secret_key` fraca, o que um atacante fora do caminho consegue, e o que muda com cada passo? Sem isso não há como priorizar.

## Estrutura
- Par de gerações (atual, anterior, instante da troca) e uma só função que escolhe, sob a proteção que o resto do TCP usa.
- Módulos: o TCP pode ser descarregado (as chaves são zeradas); a geração anterior também.

# Passos de validação

- [ ] inventário de tudo que usa as duas chaves, por execução além da leitura
- [ ] o que os RFCs e duas pilhas de referência fazem, com versão e trecho
- [ ] no papel: cada estado de conexão × troca
- [ ] teste que falhe com a troca ingênua: cookie em voo, entrada no syncache, quádrupla reusada em TIME_WAIT
- [ ] custo em m68k, normal e sob inundação
- [ ] análise do ganho para quem ataca

# Critério de sucesso / falha

- Sucesso se: a troca é invisível a conexões, cookies e syncache nos testes, e o ganho justifica o custo.
- Falha se: alguma conexão legítima se perde, ou a proteção contra inundação piora.

# Log

- 2026-11-30: criada, a pedido do mantenedor, separada da ISSUE-0011.
- 2026-11-30: [ISSUE-0013](ISSUE-0013.md) mostra o TIME_WAIT e o ISN interagindo já hoje, sem troca de chave: um
  SYN novo, com número maior mas dentro da janela, não substitui o TIME_WAIT. Com chave nova o número
  salta para qualquer lado: metade das vezes "menor" que o anterior, caso em que nem a correção da
  0013 ajuda. Resolver a 0013 primeiro; e a troca de chave precisa de resposta própria para quádruplas em TIME_WAIT.
- 2026-11-30: a [ISSUE-0013](ISSUE-0013.md) mostrou o que a troca precisa preservar: ordem do ISN e do timestamp da mesma quádrupla durante o TIME_WAIT do par (que quem troca não vê). Não trocar `tcp_secret_key` e `tcp_ts_key` ao mesmo tempo, nem sem conservar a antiga por 2 MSL.
- 2026-11-30: o mantenedor concorda conceitualmente com uma troca única, depois da ISSUE-0011 e de avaliar benefícios, custos e conexões existentes.
- 2026-11-30: o aviso de que há entropia chega ao AROSTCP pela CRT, não pelo recurso (ver o log da ISSUE-0011).
- 2026-11-30: onde há fonte na partida (hosted com B1, PC com RDRAND) as chaves já são sorteadas com o recurso semeado: a troca não traz ganho ali. Restam as máquinas que semeiam tarde. [Pesquisa](../research/2026-11-30-entropy-crt-path.md).
- 2026-11-30: comparação entre sortear no primeiro uso e trocar depois: [pesquisa](../research/2026-11-30-entropy-d-and-0012.md). Recomendado começar pelo primeiro, sem API; falta medir a janela.
- 2026-11-30: experimento com fonte atrasada, três cenários; a reserva de `kern_random()` é deficiência independente. [Pesquisa](../research/2026-11-30-entropy-d-and-0012.md), [evidência](../evidence/issue-0012-late).
- 2026-12-01: protótipo local do primeiro uso, comparado com `GetSeededEntropy()`: [pesquisa](../research/2026-12-01-tcp-keys-first-use.md). A reserva passou à [ISSUE-0016](ISSUE-0016.md). Mantenedor: a ausência de renovação em Linux e FreeBSD não basta para dispensá-la aqui.
- 2026-12-01: [desenho da renovação](../research/2026-12-01-tcp-keys-renewal-design.md), por uso e por estratégia; `tcpsynopt` e uso concorrente do protótipo feitos.
- 2026-12-01: #2462 (rascunho): chaves por uso, primeiro uso, cookies renovados; efeitos da renovação medidos. [estratégia](../research/2026-12-01-security-hardening-strategy.md).
- 2026-12-01: sem fonte tardia, o primeiro uso perde o ganho; recomendado ficar com chaves por uso e cookies. [Estratégia](../research/2026-12-01-entropy-final-strategy.md).
- 2026-12-01: simplificada (`review/arostcp-tcp-keys-per-use`: chaves por uso, cookies renovados, contrato de `splnet()`); sem primeiro uso, sem outra justificativa; a anterior em `archive/arostcp-tcp-keys-first-use`. Revalidada (cookies 357 de 357; controle negativo 20 perdas; suíte 78 de 78; m68k). **Espera o #2449.**
