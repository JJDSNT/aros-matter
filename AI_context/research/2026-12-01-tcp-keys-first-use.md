# Chaves do TCP no primeiro uso: protótipo e comparação (ISSUE-0012)

Local, sem PR. Ramo `proto/tcp-keys` (patch em [evidence](../evidence/issue-0012-late/proto)); variantes instrumentadas no mesmo lugar. Não consolida a 0012.

- **L** (`proto/tcp-keys`): chaves no primeiro `tcp_conn_hash()`; pedidos de 16 bytes ou mais vão direto a `arc4random_buf()`, dentro de `kern_random()`, sem ABI entre os módulos.
- **G** (só experimento): igual, mas tenta `GetSeededEntropy()`, se a versão a tiver, e senão `arc4random_buf()`. Toca o recurso: não é proposta.

| Cenário | Hoje | L | G |
|---|---|---|---|
| 1. semente antes da pilha | com semente | com semente | com semente (0) |
| 2. antes da 1ª conexão | **sem** | com semente | com semente (0) |
| 3. depois da 1ª conexão | sem | sem, **sem saber** | sem, e **sabe** (-2) |
| recurso antigo | - | conecta | conecta (sem a chamada) |
| recurso ausente | - | conecta | conecta |

A diferença entre L e G está só no cenário 3: G sabe que a chave é provisória. Isso, sem uma troca posterior, não muda a chave. `arc4random_buf()` não garante semente: em L, a chave é a melhor que havia, sem garantia. G com recusa estrita derrubaria conexões sem fonte: não feito.

## Política de degradação (a decidir)

| Opção | Sem fonte (m68k hoje, riscv64) | Fonte atrasada |
|---|---|---|
| recusar conexões | sem rede: inaceitável | rede parada até semear |
| L | como hoje | melhor se semear antes da 1ª conexão |
| provisória e trocar ao semear | como hoje | boa em qualquer ordem; precisa do sinal e da transição |
| provisória e renovar por tempo | como hoje | boa no máximo um período depois; sem sinal |

A última não precisa de API: Linux e FreeBSD não renovam a chave do ISN, mas suas condições de partida são outras (semente garantida ou esperada antes de usar), e isso não dispensa o AROS. Custo: o da transição (ISN e timestamp da mesma quádrupla por 2 MSL, cookies cerca de 6 s, balde com chave própria).

## Custos

| | |
|---|---|
| m68k, texto | núcleo +36 bytes, transport +64; +4 de bss |
| por hash | um teste; o sorteio uma vez, duas chamadas à CRT (cerca de 0,26 ms cada, emulado, sem recurso), sob `splnet()` |
| hosted | 10 programas de rede, 57 testes, 0 falhas, igual à base |
| A3000 emulado | conexões, `timers` 2 de 2 e `ports` 10 de 10, igual à base; duas execuções (base e protótipo) |

Bancada: copiar um `AROSTCP` novo para `C:` faz a pilha não partir (a imagem usa o de `C:` em vez do da gaveta); copiar com outro nome.

## Não verificado

- Primeiro uso concorrente em várias tarefas (o teste repete sob `splnet()`, não exercitado).
- Descarregar e recarregar o módulo: as chaves são zeradas e sorteadas de novo (só lido).
- `tcpsynopt` com o protótipo: a imagem usada é de antes do #2448.
- O intervalo real entre `tcp_init()`, semente e primeira conexão em hardware.
