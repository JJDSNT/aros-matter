---
id: ISSUE-0014
title: "Frente de infraestrutura: entropia, chaves TCP e TIME_WAIT (ISSUE-0011 a 0013)"
status: backlog
priority: high
type: coordination
owner: jaime
milestone: none
area: network
created_at: 2026-11-30
updated_at: 2026-11-30
tags: [upstream, arostcp, entropy, tcp]
blockers: []
depends_on: [ISSUE-0011, ISSUE-0012, ISSUE-0013]
---

# Por quê

As três foram pausadas para o aros-mcp concluir a mcp.library. Existem independentemente dele e não podem ser esquecidas. São uma frente coordenada; investigação, implementação, testes e PR continuam **separados**.

# Dependências reais

| Issue | Depende de | Por quê |
|---|---|---|
| 0011 entropia | nada das outras | contrato, fontes e crédito não tocam TCP |
| 0013 TIME_WAIT e ISN | nada das outras | o `F` com chave não muda; só `M` e a regra de reabertura |
| correção mantida à parte | nada | é o primeiro PR: pequena, e a 0013 depende dela |
| 0012 troca de chaves | 0011 e 0013 | da 0011: quando há entropia boa para trocar; da 0013: o que a troca não pode quebrar (ordem do ISN e do timestamp durante o TIME_WAIT do par) |

A 0012 usa o *resultado* da 0013 (o piso do ISN protege o lado servidor), não espera o PR dela ser aceito para ser desenhada.

# Sequência proposta

1. Correção mantida à parte, com teste. Primeiro, porque é segurança e independente.
2. 0011, investigação: medições de fonte em hardware real (m68k) e o contrato C4 com C2. Corre em paralelo com 3.
3. 0013: compilar o ramo do master, CUnit, IPv6, m68k, resíduo em 0 ms, e então PR.
4. 0012: desenho final, só com 2 e 3 concluídos.

# Gatilhos para retomar (o que vier primeiro)

- a mcp.library interna concluída (aros-mcp ISSUE-0012);
- qualquer decisão de habilitar TLS ou publicar endpoint fora de rede confiável (aros-mcp ISSUE-0013): **exige** 0011;
- uma falha de conexão observada em uso real: antecipa a 0013;
- correção da base publicada por outra pessoa: rever o protótipo.

Ao retomar: conferir se os arquivos tocados mudaram no `upstream/master`. Os protótipos foram medidos sobre `ceb821260f`.

# Critério de encerramento

Cada issue com o seu; esta fecha quando as três tiverem decisão registrada (corrigida, proposta upstream ou recusada com motivo).

# Log

- 2026-11-30: criada a pedido do mantenedor.
- 2026-11-30: passos 1 e 3 em PR (#2448 e #2449 draft). Seguem 0011 e depois 0012; B3 continua pendente.
