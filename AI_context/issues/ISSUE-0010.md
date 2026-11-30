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

## Desenho candidato (lido no código, nada implementado)

Experiência reaproveitada: `workbench/network/mdns/dnssd_server.c`. Ele usa **dois** mecanismos, não um: o hook de fim de tarefa do `task.resource` (`AddTaskNotifyHook()`, `TNA_REMOVED`) e, como recuperação, a varredura por `FindTaskByPID()` sobre o ID da tarefa. O hook roda no contexto de quem remove, fora de `Forbid()`, e não pode esperar outra tarefa; por isso só **marca** sob `Forbid()` e sinaliza o mdnsd, que fecha em sua própria tarefa.

**Diferença que impede copiar:** o mdnsd tem uma tarefa para fechar; a `application.library` não tem. O hook pode marcar, mas quem limpa? Opções: (a) a próxima chamada à biblioteca (simples; sem chamada, sem aviso de saída); (b) uma tarefa da biblioteca (aviso pontual; custo permanente e mais um ciclo de vida); (c) limpar no hook o que não espera. Recomendação para avaliar: hook que marca + limpeza em (a), e só considerar (b) se algum consumidor precisar do aviso pontual.

### Ownership

| Recurso | Hoje | Proposta |
|---|---|---|
| Entrada `AppEntry` | da biblioteca | igual; ganha `ae_TaskID` (`et_UniqueID`) e estado GONE |
| Memória da porta | criada pelo dono (`CreateMsgPort`), órfã se ele some | embutida na `AppEntry`, portanto da biblioteca |
| Bit de sinal | do dono; só ele pode liberar | igual; com o dono morto o bit deixou de existir, nada a liberar |
| Mensagens enviadas | da biblioteca, até a resposta | iguais; ver pendentes |

A porta embutida elimina o vazamento de quando outra tarefa desregistra (hoje a porta fica alocada, por decisão comentada no código). `APPATTR_Port` continua devolvendo um ponteiro para ela; falta verificar se alguém a apaga ou guarda depois de desregistrar.

### Concorrência

- `app_Post()` e o hook precisam se excluir: testar GONE e fazer `PutMsg()` no mesmo `Forbid()`. Sem isso, a tarefa some entre o teste e o `Signal()`. Em SMP, `RemTask()` já cancela `Signal()` pendentes (`CancelSignalIPIs`); confirmar que o hook roda antes.
- O hook **não pode** pegar `ab_Lock` (`ObtainSemaphore` espera). Então a lista `ab_Apps` precisa ser percorrível por ele: `Forbid()` em toda inserção e remoção, além do semáforo.
- O ID vem de um contador de 32 bits que só evita IDs em uso; um ID morto só volta depois de dar a volta completa. Não é impossível, é remoto.
- O dono pode morrer **dentro** de uma chamada, com `ab_Lock` tomado. O semáforo fica preso, e nenhum desenho acima resolve; registrar como limite.
- `UnregisterApplicationA()` solta `ab_Lock` no laço de espera das travas de ícone: o hook pode marcar nesse intervalo.

### Portas órfãs e mensagens pendentes

- Ao marcar GONE: sob `Forbid()`, a porta deixa de aceitar (`ae_Port = NULL` ou sinalizador) e as mensagens não lidas são retiradas e devolvidas a `ab_Reaper`, para `ab_Outstanding` voltar a bater.
- Mensagem **já retirada** pela aplicação e não respondida: não está em lista alguma. A biblioteca não sabe qual é e `ab_Outstanding` nunca zera. Correção possível: manter a lista das mensagens emitidas, por destinatário; com o dono morto, libertá-las. Só é seguro porque nenhuma outra tarefa deveria tê-las; documentar.

### Expunge

Hoje: expunge só com `ab_Apps` e `ab_Gone` vazias e `ab_Outstanding` zero, em contexto de pouca memória, sob `Forbid()`. Consequências:

- uma entrada órfã impede o expunge para sempre (o que hoje, por acaso, protege);
- com o hook, `RemTaskNotifyHook()` antes de descarregar; o hook pode estar **executando** em outra tarefa nesse momento. Respondido pela leitura do `task.resource`: a notificação roda com `trb_NotifySem` compartilhado e `RemTaskNotifyHook()` o pega exclusivo, portanto **a remoção espera o hook em execução**. Mas espera: o expunge roda sob `Forbid()` no contexto de pouca memória, onde esperar quebra o `Forbid()`; avaliar `AttemptSemaphore` ou remover o hook antes;
- limpar entradas GONE no expunge não pode escrever prefs nem esperar (o código já evita escrever ali).

### Efeitos a preservar

`AppUnregister`, GameMode, blanker, prefs (`REGAPP_SavePrefs`: escrever as prefs de uma aplicação que morreu? decidir), travas de ícone em `ab_Gone`.

### Limites declarados

Não cobre a aplicação que **caiu e ficou suspensa** (a tarefa existe) nem a que travou. Presença não é prova de vida.

# Passos de validação

- [ ] o mesmo no master atual e no m68k
- [ ] aplicação que cai (alerta), não só a que termina
- [ ] consequência de enviar mensagem ou de `REGAPP_UniqueApplication` com entrada órfã, em ambiente descartável
- [ ] reuso do endereço da tarefa (verificação por `et_UniqueID`, não por ponteiro)
- [ ] comportamento do AmigaOS 4 (documentação)
- [ ] `task.resource`: ordem do hook em relação à liberação da tarefa e das portas; remoção do hook durante execução; SMP
- [ ] protótipo com teste CUnit: dono some com mensagens não lidas, com mensagem retirada e não respondida, durante `app_Post()` de outra tarefa, e expunge depois
- [ ] nenhum registro de aplicação viva removido (estresse com criação e fim de tarefas)

# Critério de sucesso / falha

- Sucesso se: decisão registrada com evidência e, se houver correção, teste CUnit que falha antes e passa depois.
- Falha se: correção que possa remover o registro de uma aplicação viva.

# Log

- 2026-11-30: criada a partir do aros-mcp, a pedido do mantenedor.
- 2026-11-30: correção candidata descrita.
- 2026-11-30: desenho candidato detalhado (ownership, concorrência, portas órfãs, pendentes, expunge), a pedido do mantenedor. Corrige a nota anterior: o dnssd_server usa hook + varredura, e não só a varredura.
- 2026-11-30: `task.resource` lido (`83004d5cc9`): o hook é chamado no início do `RemTask()`, antes de a tarefa sair das
  listas, e nunca sob `Forbid()`. Experimento no aros-mcp (`provtest`, hosted, 3 execuções cada): fim de processo percebido em
  0, 0 e 7,7 ms com o hook e em 100 a 104 ms com busca a cada 100 ms. Como a tarefa ainda existe quando o hook roda, quem
  é avisado precisa confirmar depois por `FindTaskByPID()`.
