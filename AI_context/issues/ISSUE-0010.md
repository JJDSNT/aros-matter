---
id: ISSUE-0010
title: "application.library: o registro sobrevive à aplicação que termina sem UnregisterApplication()"
status: backlog
priority: medium
type: upstream
owner: jaime
milestone: none
area: system
created_at: 2026-11-30
updated_at: 2026-11-30
tags: [upstream, application.library, lifecycle, msgport]
blockers: []
depends_on: []
upstream_refs: [AROS@83004d5cc9 workbench/libs/application/application_apps.c RegisterApplicationA/UnregisterApplicationA, application_init.c app_Reap/app_Post, commit 8f9791c6bb (#1967)]
related_files: [aros-mcp:tests/aros/apppresence.c, aros-mcp:tests/aros/apppresence.script]
---

# Por quê

Achado investigando a `application.library` como infraestrutura de presença no aros-mcp (aros-mcp ISSUE-0016). É uma questão do AROS, independente do Matter e do MCP: registrada aqui por ser onde se acompanham os achados upstream.

Uma entrada cujo dono não existe mais continua com a porta dele: `app_Post()` faz `PutMsg()` nessa porta, cujo `mp_SigTask` aponta para uma tarefa já liberada.

# O que se sabe (evidência)

Teste `apppresence`, hosted linux-x86_64, imagem `aros-build-pr2258-hosted` (biblioteca 1.0, de 2026-11-14; a biblioteca não mudou no upstream desde `8f9791c6bb`). 2 de 2 execuções:

- Processo próprio (`Run`) registra e **termina normalmente** sem desregistrar: a entrada continua em `GetApplicationList()`, com porta, e a tarefa dona não está mais nas listas do sistema.
- `Avail FLUSH` não a remove.
- Nova instância recebe `Orphan_1.mcp.test`: o nome fica ocupado.
- Quem ouve `AppNotifications` não recebe `AppUnregister`.
- Outra tarefa consegue removê-la por `UnregisterApplicationA(id)`; nesse caso a porta é deixada alocada, como o comentário do código explica.

Lido no código, **não testado**: `app_Reap()` só libera mensagens respondidas; o dono (`ae_Owner`) só é consultado ao desregistrar. O autodoc manda desregistrar da mesma tarefa antes de sair, então parte é responsabilidade da aplicação; a questão é a robustez quando ela não o faz (inclusive se cair).

# O quê

Decidir se a biblioteca deve tolerar isso e como. **Fora:** registro de capacidades MCP.

Caminhos a avaliar (nenhum escolhido): comportamento do AmigaOS 4; verificar o dono antes de postar; remoção por quem consulta; ferramenta de limpeza; só documentação.

## Correção candidata (lida no código, não implementada)

Guardar o `et_UniqueID` do dono no registro e, sob `ab_Lock`, retirar as entradas cujo `FindTaskByPID()` é NULL nos pontos que já chamam `app_Reap()` e antes de `app_Post()`. O exec só reusa um ID se nenhuma tarefa o tem (`exec_util.c`), o que resolve o reuso de endereço. Precedente: `workbench/network/mdns/dnssd_server.c` fecha assim as sessões de clientes que sumiram.

Pontos delicados:

- verificar e postar precisam ser atômicos em relação ao fim da tarefa (`Forbid()`; avaliar SMP);
- a porta do dono morto não pode ser apagada com `DeleteMsgPort()` por outra tarefa (o bit de sinal é do dono): falta decidir como liberar só a memória;
- mensagens pendentes na porta órfã seguram `ab_Outstanding` e impedem o expunge: precisam ser devolvidas;
- os efeitos de `UnregisterApplicationA()` têm de ocorrer (avisos, GameMode, blanker, prefs, travas de ícone);
- uma remoção só acontece na próxima chamada à biblioteca; sem chamada não há aviso;
- **não cobre** a aplicação que caiu e ficou suspensa: a tarefa ainda existe.

# Passos de validação

- [ ] o mesmo no master atual e no m68k
- [ ] aplicação que cai (alerta), não só a que termina
- [ ] consequência de enviar mensagem ou de `REGAPP_UniqueApplication` com entrada órfã, em ambiente descartável
- [ ] reuso do endereço da tarefa (verificação por `et_UniqueID`, não por ponteiro)
- [ ] comportamento do AmigaOS 4 (documentação)

# Critério de sucesso / falha

- Sucesso se: decisão registrada com evidência e, se houver correção, teste CUnit que falha antes e passa depois.
- Falha se: correção que possa remover o registro de uma aplicação viva.

# Log

- 2026-11-30: criada a partir do aros-mcp, a pedido do mantenedor.
- 2026-11-30: correção candidata descrita.
