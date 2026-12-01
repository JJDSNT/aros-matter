---
id: ISSUE-0011
title: "entropy.resource: contrato de segurança, consumidores e m68k"
status: done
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

# Contrato proposto: C4 com C2

Alternativas examinadas: C1, como hoje e documentado; C2, informação de estado; C3, `GetEntropy()` falha até semear; C4, chamada estrita à parte. **Direção escolhida pelo mantenedor (2026-11-30): C4 com C2 como complemento, preservando a API existente.** A decisão final é dos mantenedores do recurso. Nada implementado.

| Peça | Contrato | Para quem |
|---|---|---|
| `GetEntropy()` | igual: nunca bloqueia, sempre entrega; passa a ser documentado como **melhor esforço** | AROSTCP (por ora), mdnsd, timesyncd |
| chamada estrita (nome a definir) | entrega tudo **ou** nada, com resultado distinto para "ainda não semeado" e para erro; não bloqueia | mbedTLS, security.library, `getentropy()` |
| estado em `GetEntropyInfo()` | flag "semeado" (e talvez "fonte falhou") | diagnóstico, avisos, esperar com sentido |

- **Por que não C3:** quem roda cedo quebra; o `arc4random` trata falha com o fallback fraco, e o AROSTCP ficaria pior; esperar pode travar o boot para sempre.
- **Por que a chamada, e não só a flag:** não depende de lembrar de consultar, nem há corrida entre consultar e usar.
- Os textos que prometem demais precisam ser corrigidos junto (`getentropy()`, `AddEntropy()` sobre `GetEntropyInfo()`, e `GetEntropyInfo()`, que diz que as flags nunca mudam).

## Preservação da ABI

- As três entradas atuais mantêm vetor, registradores e semântica. A nova vem **depois** da última.
- `OpenResource()` não recebe versão e devolve o que achar. Chamar um vetor que o recurso antigo não tem é salto para fora da tabela. Portanto **é obrigatório testar `lib_Version`** (a base é `struct Library`) antes da chamada estrita; `.version` no `.conf` marca a entrada, mas não protege quem chama. Uma função auxiliar no linklib ou no CRT que teste e devolva "não disponível" evita repetir o teste em cada consumidor.
- A flag nova falha para o lado seguro: num recurso antigo o bit é 0, lido como "não semeado".
- O resultado estrito precisa distinguir: entregue, não semeado, sem suporte (recurso antigo ou ausente), erro de parâmetro. Quem usa precisa decidir o que fazer com cada um.
- `getentropy()` não tem um erro POSIX para "ainda não": hoje usa EIO; avaliar `EAGAIN`. Programas que tratam falha como impossível precisam ser procurados.
- Recurso novo com consumidor antigo e o contrário entram no teste.

## Incorporar dados e dar crédito são coisas separadas

| | Incorporar | Creditar |
|---|---|---|
| Quem pode | qualquer um: `AddEntropy()` | só fontes do sistema, por caminho interno |
| Efeito | mistura, sempre inofensiva se a mistura for boa | conta para "semeado" |
| Parâmetro `bits` de hoje | ignorado para o estado; mantido por compatibilidade | não vem do chamador |

- Hoje `AddEntropy()` soma em `eb_Bits` o que o chamador disser, e um único byte de hardware leva `eb_Bits` ao máximo (na partida e em `GetEntropy()`). Nenhum dos dois pode decidir "semeado".
- O crédito vem de uma estimativa **por fonte**, conservadora, medida e com teste de saúde; fonte reprovada deixa de creditar, sem deixar de incorporar.
- Num sistema sem proteção de memória o crédito não resiste a um programa hostil (ele pode escrever no próprio recurso). A separação protege de **erro e otimismo**, não de ataque local; dizer isso na documentação.
- Como uma fonte do sistema se identifica sem API pública de crédito é parte do desenho.

## Semear e resemear

- **Semeadura inicial:** acumular à parte, sem tocar na saída, até o limiar (a avaliar; 256 bits creditados é o candidato), e então semear **de uma vez**. Doses pequenas misturadas enquanto a saída é observada podem ser adivinhadas uma a uma; é o que acontece hoje, pois cada `GetEntropy()` resemeia.
- **Antes do limiar:** o melhor esforço sai do estado atual; a chamada estrita recusa.
- **"Semeado" volta atrás?** Uma vez semeado por fonte boa, o estado expande com segurança; a falha posterior da fonte deve ser visível, mas não necessariamente retirar o estado. Decidir e justificar.
- **Resemeadura:** por crédito acumulado e por tempo, também em lote; com recuperação de um estado que tenha vazado como objetivo declarado ou não.
- **Saída anterior à semeadura:** o que foi gerado antes continua fraco; ver consumidores.
- **Mistura:** trocar o XOR dobrado por função de mistura (um hash) ou demonstrar que o cancelamento não ocorre.
- **Suspensão, snapshot de máquina virtual, imagem copiada:** o mesmo estado duas vezes; precisa de resposta, sobretudo em hosted e VM.
- **Semente em disco:** gravar a próxima **antes** de usar a atual, e não creditar na primeira partida de uma imagem distribuída.

## Estratégia por arquitetura

| Arquitetura | Hoje | Caminho a investigar |
|---|---|---|
| PC i386/x86_64 | RDSEED/RDRAND, se a CPU tiver | crédito por fonte; CPU antiga cai na estratégia de eventos (TSC em instantes de evento) |
| Raspberry Pi (arm, aarch64) | RNG, se o device tree o descrever | teste de saúde do periférico; sem ele, eventos |
| hosted (unix) | **só software** (testado: flags = 1) | a fonte do hospedeiro (`getrandom()`), pelo mecanismo de acesso ao host; cuidar de snapshot e fork do processo |
| riscv64-sbi | só software (pelo código) | extensão Zkr, se houver e o firmware permitir; senão eventos |
| m68k-amiga | recurso ausente | eventos com EClock e posição do feixe; semente em disco; hardware real obrigatório na medição |
| outras (ppc, mingw32...) | sem back-end próprio na árvore | levantar |

Com o contrato novo, **hosted, riscv64 e m68k responderiam "não semeado"** até terem fonte: sshd e TLS, que hoje funcionam no hosted com o coletor fraco, recusariam. É a resposta honesta, mas define a ordem abaixo.

## AROSTCP: melhor esforço não pode ser o fim

Uso, lido no upstream (`83004d5cc9`):

| Uso | Onde | Exigência | Quando é sorteado |
|---|---|---|---|
| `tcp_secret_key`: ISN, SYN cookies, hash do syncache | `tcp_subr.c:498` | chave secreta (RFC 6528) | **uma vez**, na partida do TCP |
| `tcp_ts_key` | `:499` | chave (RFC 7323 5.4) | uma vez |
| `tcp_iss` | `:500` | ponto de partida | uma vez |
| IIDs temporários | `in6.c:1068` | não previsível (RFC 8981) | por endereço |
| portas efêmeras | `in_pcb.c:561` | não previsível (RFC 6056) | por uso |
| IDs IPv4 e IPv6 | `ip_input.c`, `ip_output.c`, `ip6_output.c:506`, `in_family_raw.c` | não previsível (RFC 7739) | partida ou por uso |
| atrasos de ACD/ARP | `sana2arp.c` | só espalhar | por uso |

As chaves saem **antes** de qualquer evento poder semear, e não são trocadas. Melhorar a entropia depois não melhora nada que dependa delas. E `kern_random()` guarda 256 bytes: sobra do estado anterior à semeadura.

Estratégia a investigar:

1. Classificar os usos como acima: **chave**, **imprevisível por uso**, **só espalhar**. Os dois primeiros não podem ter melhor esforço como destino.
2. **Nova chave quando semeado:** o AROSTCP precisa saber (consulta periódica ou aviso do recurso; um aviso evita espera ativa). Descartar a reserva do `kern_random()` no mesmo momento.
3. A troca não pode quebrar o que está em curso: ISN para a mesma quádrupla precisa continuar avançando (TIME_WAIT, RFC 9293/6528); SYN cookies em voo foram feitos com a chave antiga (manter duas por um tempo); entradas do syncache mudam de balde (re-hash ou chave própria, que nem precisa ser a do ISN); o deslocamento de timestamp é por conexão (conferir PAWS).
4. **Chaves separadas por uso**, para poder trocar cada uma sem as outras (a separação criptográfica já existe: SipHash com domínio por uso, e os timestamps têm chave própria). Detalhe e questões na [ISSUE-0012](ISSUE-0012.md).
5. **Depois de semeado:** resemear chaves periodicamente ou não, com motivo.
6. **Máquina que nunca semeia:** declarar o estado (Readme, `netstat`/estatística), em vez de parecer seguro. Não derrubar a rede.
7. **Prazo:** a etapa em que o melhor esforço deixa de ser aceitável para as chaves precisa estar escrita, com as arquiteturas que a cumprem.

Os fallbacks próprios (`arc4random`, timesyncd, `HashKey` da security.library) entram na mesma revisão: falha silenciosa só onde o uso for "espalhar".

## Ordem proposta

1. Contagem: separar incorporação e crédito; acumular e semear em lote; mistura.
2. Fontes por arquitetura, começando por hosted; m68k por eventos, com medição em hardware.
3. Extensão da ABI: chamada estrita e estado, com versão.
4. Migrar quem gera chaves: mbedTLS, security.library, `getentropy()`.
5. AROSTCP: classificar, trocar chaves ao semear.
6. Só então o recurso na ROM m68k (U4a). Antes, apenas se ficar demonstrado que security.library e mbedTLS já usam a forma estrita.

Cada etapa é independente e revisável; nenhuma começou.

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

- [ ] contrato aceito pelos mantenedores do recurso e dos consumidores
- [ ] matriz de compatibilidade: recurso antigo/novo com consumidor antigo/novo
- [ ] critério de semeadura e de resemeadura justificado, com a fonte da recomendação citada
- [ ] estimativa de crédito por fonte e por arquitetura, com teste de saúde
- [ ] AROSTCP: troca de chave sem quebrar conexões, cookies e TIME_WAIT, no papel e depois em teste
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

- 2026-11-30 (mantenedor): C4 com C2; preservar a API existente; investigar sem implementar; melhor esforço não é o destino dos usos criptográficos do AROSTCP.

- 2026-11-30 (mantenedor): estratégia e ordem A, B1, C aprovadas, incluindo recusar chaves sem entropia suficiente; API existente preservada; recursos proporcionais, sobretudo no m68k; incremental, com validação por etapa.

# Log

- 2026-11-30: criada, com a leitura do código, consumidores e 5 boots emulados.
- 2026-11-30: contrato C4+C2, ABI, crédito, semeadura, arquiteturas e AROSTCP detalhados. Novo: as chaves do TCP são sorteadas uma vez, na partida, e nunca trocadas.
- 2026-11-30: C4+C2 reafirmada pelo mantenedor como direção de investigação; a transição das chaves do TCP passou à ISSUE-0012.
- 2026-11-30: **etapa A pronta localmente**, ramo `review/entropy-credit` (`~/AROS-entropy`, sobre `d62cf1f624`), dois commits: `9a246daba0` (mistura sem cancelamento) e `c9e7c30627` (crédito só das fontes do sistema, semente de uma vez). Evidência: [issue-0011-a](../evidence/issue-0011-a). Hosted x86_64: `cunit-entropy` 9 de 9 (também antes) e `cunit-entropy-mix` 6 de 6; m68k emulado: `cunit-entropy-mix` 6 de 6; três mutantes (mistura antiga, doses no estado, crédito que transborda) falham nos casos esperados (compilados no host, tipos substituídos). Custo em m68k emulado (tempo não é o de hardware): 56 bytes resemeados 0,22 -> 0,40 ms; 196 bytes de código no núcleo. Crédito por byte: 1 bit (x86, Broadcom), estimativa a medir na B2; o hosted e o m68k seguem sem fonte, logo não semeados. Não testado: i386 e Raspberry Pi em execução, hardware.
- 2026-11-30: **B1 pronta** (`014779d26e`, hosted: `getentropy()` do hospedeiro); A e B1 em [#2452](https://github.com/aros-development-team/AROS/pull/2452), rascunho, para ouvir os mantenedores antes da C (ABI). Hosted: flags 1 e não semeado só com A; 3 e semeado com B1; sem o símbolo no hospedeiro, como antes.
- 2026-11-30 (mantenedor): **o AROSTCP não acessa `entropy.resource`; usa a CRT** (`arc4random_buf()`, pedido do Kal no #2004). Corrige a seção "AROSTCP" acima, que falava em ele consultar o recurso ou receber aviso dele: a etapa E passa pela CRT, sem dependência nova do recurso. O que muda:
  - `arc4random_buf()` não informa falha (contrato BSD, em `__arc4random.c`): por ela o AROSTCP não distingue semeado de fallback. A forma que pode recusar na CRT é `getentropy()`, hoje EIO só na ausência do recurso.
  - Candidato: `getentropy()` passa à forma estrita na D e o AROSTCP a tenta até ter sucesso. Conferir antes se o núcleo do AROSTCP pode ligar com a posixc (`getentropy()` é dela; `arc4random` é da stdc), e o custo no m68k.
  - Consumidores diretos do recurso a migrar na D: mbedTLS, security.library, netmidid; timesyncd e mdnsd (este pela CRT) são melhor esforço.
- 2026-11-30: caminho da CRT confirmado, B1 validada em todas as falhas e estratégia revista: [pesquisa](../research/2026-11-30-entropy-crt-path.md). #2452 ficou só com a A; B1 em `review/entropy-hosted`, C em `review/entropy-seeded` (empilhados, sem PR).
- 2026-11-30: **C, primeira versão** (`26a393d3e7`): hosted 11 de 11 semeado, não semeado, com fonte que falha depois e com fonte atrasada (semeia na chamada); recurso antigo com teste novo 11 de 11; recusa removida e crédito em `AddEntropy()` (mutantes) falham onde esperado; `cunit-net-ports`, `timers` e `tcpmss6` passam. Compatibilidade: o teste antigo recusa flags que não conhece (falha 1 de 9 com recurso novo semeado); nenhum outro consumidor na árvore lê as flags. [Evidência](../evidence/issue-0011-c). ABI provisória.
- 2026-11-30: #2452 tem de novo A e B1, três commits (`9a246daba0`, `c9e7c30627`, `d0d4339f31`), rascunho; cada um compila sem avisos, 15 de 15 no hosted; i386 e aarch64 só compilados fora do build do AROS. A afirmação sobre snapshot saiu do código e da mensagem: é hipótese. C rebaseada (`78a77c3d40`).
- 2026-11-30: B2, [fontes](../research/2026-11-30-entropy-sources.md). Três achados por documentação: crédito do RDRAND acima do 512:1 da Intel; 0 aceito do RDSEED de 32 bits (AMD-SB-7055); sem aquecimento no RNG da Broadcom. Texto do #2452 corrigido; código na B2.
- 2026-11-30 (mantenedor): C fica com `EIF_SEEDED` **e** `GetSeededEntropy()`: a chamada encapsula o contrato, não cada consumidor; compatibilidade por versão. Ramo local.
- 2026-11-30: B2 local e testada por injeção ([fontes](../research/2026-11-30-entropy-sources.md)). C (`e024df7255`): o teste das flags exige as da versão do recurso, e só elas. Com C e com B2 + C: `cunit-entropy` 11 de 11, `cunit-net-tcpsynopt` 14 de 14 (imagem com o `transport.prot` do #2449), `ports` e `timers` iguais à base. D: o POSIX descreve ENOSYS para falta de fonte ([pesquisa](../research/2026-11-30-entropy-d-and-0012.md)).
- 2026-11-30: B2 no fork (`review/entropy-sources`, `bdffdd2ea1`, `f07ed28272`, `e6494562e9`), sem PR; limites da AMD e do zero do RDSEED documentados. Protótipo local da D (`proto/entropy-d`): ENOSYS, EAGAIN, EIO, com fonte ausente distinta de atrasada. [Pesquisa](../research/2026-11-30-entropy-d-and-0012.md), [evidência](../evidence/issue-0011-d).
- 2026-12-01: D: OpenSSL do contrib tenta os dispositivos com qualquer errno e, sem eles, recusa. ENOSYS mantido provisoriamente ([pesquisa](../research/2026-11-30-entropy-d-and-0012.md)).
- 2026-12-01: D: OpenSSL 4.0.1 do contrib executado no hosted: com a posixc do protótipo recusa chaves nos quatro casos sem semente; com a de hoje as faz. Requisito de `/dev/urandom` registrado. ENOSYS mantido.
- 2026-12-01: PRs #2452 (4 commits), #2457 a #2461; contratos, latência e transições da C testados. [estratégia](../research/2026-12-01-security-hardening-strategy.md).
- 2026-12-01: política de crédito, `GetSeededEntropy()` e recusa em `getentropy()` **retiradas do roadmap** depois da avaliação do Kal; ficam mistura, hosted e fontes. [Estratégia](../research/2026-12-01-entropy-final-strategy.md). Ramos e evidências preservados.
- 2026-12-01: **encerrada por decisão arquitetural** do Kal ([registro](../research/2026-12-01-entropy-decision.md)): semear é do consumidor. Ficam só mistura, hosted, RDSEED e Broadcom. Consumidores diretos: limitação conhecida.
