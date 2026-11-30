---
id: ISSUE-0011
title: "entropy.resource: contrato de segurança, consumidores e m68k"
status: doing
priority: high
type: research
owner: jaime
milestone: none
area: crypto
created_at: 2026-11-30
updated_at: 2026-11-30
tags: [upstream, entropy, security, m68k, arostcp, mbedtls]
blockers: []
depends_on: []
upstream_refs: [AROS@83004d5cc9 rom/entropy, compiler/crt/stdc/__arc4random.c, compiler/crt/posixc/getentropy.c, rom/security/security_auth.c, workbench/network/stacks/AROSTCP/bsdsocket/kern/kern_random.c]
related_files: [aros-mcp:tests/aros/entropyprobe.c]
---

# Por quê

Antes de propor o recurso na ROM m68k (U4a): **a presença dele não deve passar uma falsa garantia de entropia**. Achado medindo TLS no aros-mcp, mas é questão do AROS, independente do MCP e do Matter.

# O que se sabe

Lido no upstream `83004d5cc9` salvo onde se diz testado.

## Contrato de hoje

| Pergunta | Resposta no código |
|---|---|
| `GetEntropy()` pode dizer "ainda não semeado"? | **Não.** Devolve sempre o tamanho pedido (-1 só com ponteiro NULL) |
| Bloqueia até haver entropia? | Não |
| Há estimativa? | `eb_Bits`, somado por `AddEntropy()`; **ninguém o lê**. O autodoc de `AddEntropy()` diz que `GetEntropyInfo()` o reporta; `GetEntropyInfo()` devolve só flags |
| O que as flags garantem? | `EIF_SOFTWARE` sempre; `EIF_HARDWARE` = fonte instalada na partida (pode falhar depois sem aviso) |
| Núcleo | ChaCha20 com "fast key erasure": bom para expandir, não cria entropia |
| Mistura | XOR da semente dobrada em 32 bytes: em CPU de 32 bits, amostras a 8 palavras de distância caem na mesma posição; amostras correlacionadas podem se cancelar |
| Coletor de software | endereços, cabeças de lista, contadores do escalonador, memória livre, um laço curto. Não lê nenhum relógio. O próprio comentário diz que não pretende ser fonte forte |
| Quem chama `AddEntropy()` | só o teste CUnit |

A documentação dos consumidores promete mais que isso: `getentropy()` fala em bytes "suitable (...) for cryptographic keys".

## Consumidores, e o que fazem sem o recurso

| Consumidor | Para quê | Sem o recurso | Com o recurso só de software |
|---|---|---|---|
| security.library | tickets, desafios, chave do limitador | **sem tickets**, declarado: "need real randomness"; chave "merely unusual" | passa a emitir tickets |
| mbedTLS: sshd (chave RSA do host), ssh-keygen, TLS | chaves | **falha** | gera chaves |
| `getentropy()` | geral | EIO | sucesso |
| AROSTCP `kern_random()` | ISN, SYN cookies, portas, IDs, IIDs temporários | fallback **silencioso** do `arc4random_buf()` | melhora |
| mdnsd | sementes de temporização | fallback silencioso | melhora |
| netmidid | valores da sessão | falha (-1) | sucesso |
| timesyncd | nonce | fallback próprio | melhora |

**Consequência:** incluir o recurso na ROM m68k tem efeitos opostos. Para quem hoje cai no fallback do `arc4random` melhora; para security.library e mbedTLS **transforma recusa em sucesso** sem que haja entropia demonstrada. O fallback é um xorshift128 remontado a cada chamada com `time()` em segundos, endereços e um contador.

## m68k

- Testado: ausente na imagem usada (`aros-build-hist-m68k`, 2026-11-28, Amiberry); não aparece em `arch/m68k-amiga/boot/mmakefile.src`.
- Tamanho dos fontes em C: 1968 bytes de texto (`-m68000 -Os`, sem a cola do módulo). Maiores trechos vazios nas ROMs: 29724 e 41268 bytes.
- Testado, 5 boots emulados, valores que o coletor lê (`entsample`, rodado do User-Startup, não na partida do recurso, que é mais cedo e deve variar menos):

| Campo | Valores distintos em 5 |
|---|---|
| pilha, buffer | 5 (deslocados igual entre si), tarefa 5 |
| TaskReady | 4; TaskWait **1** |
| DispCount 5 (27562 a 27773), IdleCount 5 (1357 a 1393) |  |
| Quantum/Elapsed | 3; IDNest/SysFlags **1** |
| memória livre | **2**; maior bloco **1** |
| laço de jitter | 5 (derivado dos contadores) |

  Cinco boots **não estimam** entropia mínima e o emulador acrescenta variação do hospedeiro que um Amiga real não tem. O que mostram: vários campos não variam e os que variam ficam em faixas curtas e correlacionadas.
- `ReadEClock()` e o `battclock`, que o coletor não lê, variaram em todos. Mesma ressalva.

# Alternativas de contrato (nenhuma escolhida)

| | Contrato | A favor | Contra |
|---|---|---|---|
| C1 | como hoje, e documentar o que não garante | nenhuma mudança de ABI | consumidor não distingue |
| C2 | consulta de estado: `GetEntropyInfo()` com flag "semeado", usando `eb_Bits` | quem gera chaves pode recusar; compatível | `eb_Bits` só vale o que valem as estimativas; exige mudar consumidores |
| C3 | `GetEntropy()` falha até estar semeado | seguro por padrão | quebra quem roda cedo (AROSTCP, security.library); boot travado se nunca semear |
| C4 | duas chamadas: a atual e uma estrita para chaves | separa usos | nova entrada na ABI; consumidores precisam escolher |

Ponto de partida para discutir: C2 ou C4, com mbedTLS, `getentropy()` e security.library usando a forma estrita e o AROSTCP a atual. `EIF_HARDWARE` sozinho não basta como critério, pois deixaria o m68k para sempre fora mesmo bem semeado por eventos.

# Fontes a avaliar (sem depender só da rede)

| Fonte | Disponível sem rede | Observação |
|---|---|---|
| EClock (timers da CIA) em instantes de evento | sim | relógio fino; a incerteza vem do evento, não do relógio |
| Posição do feixe (VHPOSR) | sim (Amiga) | resolução boa, correlacionada com o EClock |
| Tempos de teclado e mouse | com usuário | o autodoc de `AddEntropy()` já os cita; não antes do boot |
| Tempos de disco | com disco | mecânicos variam; flash e emulação, pouco |
| Chegada de pacotes | com rede | observável por quem está no enlace; nunca a única |
| Ruído de áudio (Paula) ou potgo | talvez | hardware específico; caro e duvidoso |
| RAM não inicializada | talvez | depende da máquina; costuma repetir |
| Semente salva no disco e trocada a cada boot | com disco gravável | clássica; não resolve a 1ª partida, cópia de imagem repete, precisa estar protegida |
| battclock | com RTC | previsível; só distingue partidas |

Regras a seguir: crédito conservador; fonte observável não conta; teste de saúde por fonte; `AddEntropy()` não pode ser chamado de interrupção (usa semáforo), então precisa de amostragem em interrupção e entrega por tarefa, com custo medido em m68k.

# Passos de validação

- [ ] contrato escolhido com os mantenedores do recurso e dos consumidores
- [ ] coleta crua de cada fonte em hardware real (não só emulador), muitos boots, estimativa de min-entropia por método publicado
- [ ] valores na partida do recurso (prioridade 45), não no User-Startup
- [ ] custo em m68k de amostrar em interrupção
- [ ] efeito do XOR dobrado em 32 bits, com amostras correlacionadas
- [ ] sem recurso, e com recurso não semeado: o que cada consumidor faz, testado
- [ ] fallback do `arc4random`: previsão demonstrada em ambiente descartável, ou descartada

# Critério de sucesso / falha

- Sucesso se: nenhum consumidor de chaves obtém sucesso sem semente suficiente, e os demais não pioram.
- Falha se: U4a for proposto mudando recusa em sucesso sem esse contrato.

# Decisões tomadas

- 2026-11-30 (mantenedor): entender o contrato antes de propor a inclusão na ROM m68k; fontes não podem depender só do tráfego de rede.

# Log

- 2026-11-30: criada, com a leitura do código, consumidores e 5 boots emulados.
