# Fontes de entropia: o que cada uma garante (ISSUE-0011, B2)

2026-11-30. Lido: guia DRNG da Intel (rev. 2.2, set/2025), Linux v6.18, FreeBSD main, NetBSD trunk. Nada foi medido em Amiga ou Raspberry Pi. Coletado e creditado são coisas diferentes: tudo entra na mistura; crédito é só o que tem fundamento.

## x86

| Ponto | Fonte | AROS hoje |
|---|---|---|
| RDSEED: amostras podem ser concatenadas e a resistência soma (3.2.3) | Intel | 1 bit por byte: conservador |
| RDRAND: gerador; até 511 amostras de 128 bits por semente (3.2.2) | Intel | - |
| Semente a partir de RDRAND: 512 amostras de 128 bits para 128 bits (5.2.6), isto é 8 KB | Intel | **256 bytes para 256 bits: crédito em excesso** se só houver RDRAND, ou se RDRAND completa RDSEED |
| RDSEED de 16 e 32 bits devolve 0 com sucesso em Zen 5 sem microcódigo novo; o de 64 não | [AMD-SB-7055](https://www.amd.com/en/resources/product-security/bulletin/amd-sb-7055.html): tratar 0 como falha | o i386 usa a forma de 32 bits e **aceita 0** |
| Autoteste: 8 amostras, ao menos 5 mudanças; senão desativa os dois | Linux `rdrand.c` | só confere que veio algo |
| RDRAND não confiável depois de suspender, em AMD antigos | Linux `amd.c` | não trata |

Candidatos (nenhum implementado): 0 e repetição como falha; autoteste de mudança; crédito por instrução usada (RDRAND 1/64 bit por byte, se seguir o 512:1); sem completar RDSEED com RDRAND dentro do mesmo crédito.

## Raspberry Pi

| Ponto | Fonte | AROS hoje |
|---|---|---|
| bcm2835-rng: contagem de aquecimento 0x40000 no STATUS **antes** de ligar; os primeiros números são "menos aleatórios" | Linux, FreeBSD, NetBSD | **não escreve** (o firmware pode ter escrito: não verificado) |
| Crédito: Linux pôs `quality = 1000` em discussão (2021); revisor perguntou de onde vinha | [lista](https://lists.infradead.org/pipermail/linux-arm-kernel/2021-March/644312.html) | 1 bit por byte |
| RNG200 (BCM2711+): falha NIST e bloqueio em registro próprio; reinicia e tenta de novo | Linux `iproc-rng200.c` | sem back-end |
| Medir saída já processada não diz nada da fonte | [S. Müller, linux-crypto 2020](https://lore.kernel.org/linux-crypto/3640422.T8yoyu11Ch@tauon.chronox.de/) | vale para os nossos números |

## m68k-amiga

- Linux usa VPOSR/VHPOSR como relógio de eventos (ao menos 17 bits a 1,79 MHz); o crédito vem dos **eventos**: 1 bit por 64 interrupções, ou a menor das três diferenças de tempo em teclado e disco, com teto de 11 bits. São heurísticas, não garantias.
- EClock: cerca de 700 kHz. CIA TOD: 15 a 31 kHz, considerado pouco em 2013.
- Uma semente em disco, trocada antes do uso, resolve todas as partidas menos a primeira.
- Custo proporcional: ler um registro por evento e guardar; misturar em lote numa tarefa, só até semear.

## Instrumentos (`tests/entropy/`)

`entdump` (bytes crus do back-end no AROS), `evdump` (m68k: EClock e feixe por evento), `x86raw` (Linux), `minent.py` (limites superiores de min-entropia) e `selftest.py` (6 fontes conhecidas, passa). Não substituem `ea_non_iid`/`ea_restart` do NIST.

Conferência dos instrumentos, não evidência de entropia:

| Coleta | Limite superior |
|---|---|
| RDSEED e RDRAND, 32 e 64 bits, i7-8550U sob WSL2, 1 MB | 7,87 a 7,89 bits por byte; nenhum zero em 32 ou 64 bits |
| hosted, `getentropy()`, 256 KB | 7,77 |
| m68k emulado, Delay(1), EClock, 2 partidas | 2,3 e 3,4 bits por evento: ruído do hospedeiro, **não vale** |

O RDRAND mostra o limite do método: um gerador de 128 bits passa igual ao RDSEED.

## O que depende de hardware

| Validação | Físico | Emulação, código ou documentação |
|---|---|---|
| x86: caminho de falha, 0 e repetição, crédito | não | sim, por injeção |
| x86: bytes crus, RDSEED e RDRAND | Intel feito (WSL2); **AMD, e Zen 5 para o defeito** | - |
| x86 sem RDRAND: continua não semeado | não | emulador sem CPUID (QEMU x86 não instalado) |
| i386 nativo em execução | não | QEMU/PC |
| bcm2835: sequência de aquecimento e registros | não | QEMU `raspi3b` tem o dispositivo: lógica, não entropia |
| bcm2835: se o firmware já aquece; qualidade depois de ligar frio | **Pi 1 a 3** | - |
| RNG200: qualquer coisa | **Pi 4 ou 5** | só código do Linux/FreeBSD |
| m68k: valores por evento, na partida, muitas partidas a frio | **Amiga (68000 e um mais rápido)**, com disco mecânico e flash | emulador só confere o programa |
| m68k: custo por interrupção e por semente | **Amiga** | emulador dá ordem de grandeza |
| m68k: primeira partida sem semente em disco | **Amiga** | - |
| snapshot/cópia no hosted | não | hipótese, não testada: cada `GetEntropy()` consulta o hospedeiro |

Pedido mínimo: um Amiga, um Pi 3, um Pi 4; AMD se houver. Nada disso bloqueia a lógica.

## CRT: quem pode dizer "insuficiente"

| Opção | A favor | Contra |
|---|---|---|
| `getentropy()` recusa (posixc) | função POSIX que já pode falhar; nenhuma nova | o núcleo do AROSTCP não liga a posixc |
| núcleo comum na stdc, interno, usado por `getentropy()` | uma implementação só, hoje o código de abertura existe duas vezes; a posixc já usa internos da stdc | interface interna entre módulos da CRT |
| função nova pública na stdc | AROSTCP a alcança | ABI nova sem outro usuário |
| `arc4random_buf()` falhar | - | contraria o contrato BSD; fora |
| AROSTCP no recurso | direto | desfaz o #2004; fora |

Recomendação: `getentropy()` na D; o núcleo comum só se a D o pedir; nada público para o AROSTCP enquanto a 0012 não mostrar ganho.

## C: uma alternativa menor

`EIF_SEEDED` não volta atrás. Então **ver a flag e depois chamar `GetEntropy()` não tem corrida**, e o argumento contra "só a flag" perde força.

| | `GetSeededEntropy()` | só `EIF_SEEDED` |
|---|---|---|
| Recurso antigo | precisa testar `lib_Version`; errar é salto inválido | bit 0: recusa, seguro sem teste |
| ABI | um vetor e códigos | um bit |
| Esquecer de conferir | impossível | possível |
| Fonte atrasada | tenta na própria chamada | vem por qualquer `GetEntropy()` |

O protótipo local tem os dois. Recomendação provisória: levar **só a flag** aos mantenedores como mínimo, com a chamada como opção. Muda a direção C4 com C2 escolhida em 2026-11-30: decisão do mantenedor.

## B2 implementada localmente (`review/entropy-sources`, sobre o #2452, no fork, sem PR)

`bdffdd2ea1` o back-end diz o crédito (RDRAND 512:1); `f07ed28272` zero do RDSEED é recusa; `e6494562e9` aquecimento da Broadcom. [Evidência](../evidence/issue-0011-b2).

Política:
- **RDRAND:** 1/64 bit por byte; sozinho semeia com 16 KB (até 512 coletas na partida). O 512:1 é da **Intel**. O documento da AMD ([2017](https://www.amd.com/content/dam/amd/en/documents/processor-tech-docs/white-papers/amd-random-number-generator.pdf)): no máximo 2048 valores de 32 bits (8 KB) por semente de 384 bits, e o gerador para até ter nova. O mesmo limite, mas **sem** a razão 512:1 nem receita de semente; vale para o projeto que descreve, não para CPUs anteriores nem de outros fabricantes. As só com RDRAND da AMD são justamente as anteriores: ali o crédito é estimativa. RDSEED segue em 1 bit por byte. Quando RDRAND completa RDSEED, cada byte vale o da sua instrução.
- **Consequência:** numa CPU só com RDRAND, depois de semear, o que ele traz só entra na chave a cada 256 chamadas (antes do #2452, em todas). Vale para recuperar de vazamento do estado, não para a semente.
- **RDSEED:** 0 é recusa em qualquer CPU e tamanho, sem lista de modelos. A AMD dá essa saída; o Linux desliga o RDSEED nos modelos afetados. O zero também é resultado legítimo, 1 em 2^32 (32 bits) ou 2^64: não se distingue da falha. Descartá-lo tira cerca de 2^-32 bit de uma palavra de 32 (log2(2^32 - 1) em vez de 32), contra 4 bits creditados; aceitar a falha creditaria 4 bits por uma palavra conhecida. O descarte universal evita lista de modelos e de microcódigos; o custo é uma nova leitura. O enviesamento não chega à saída: só ao que entra na mistura.
- **Broadcom:** máscara, aquecimento 0x40000, ligar, sem ler antes. A sonda que desistia se a fonte não respondesse logo saiu: durante o aquecimento não há dados. `EIF_HARDWARE` passa a dizer "encontrada pela árvore de dispositivos", não "respondeu".

| | Documentação | Emulado ou injetado | Físico |
|---|---|---|---|
| RDRAND 512:1 | Intel 5.2.6 | 16 KB para semear, 3 caminhos; mutantes do crédito e da mistura falham; 16 KB em 3,5 ms no i7-8550U (WSL2) | partida de PC só com RDRAND: **pendente**; AMD: **pendente** |
| RDSEED zero | AMD-SB-7055 | zeros sempre, um em quatro bons, recusa; palavras de 64 e de 32 bits simuladas; mutante falha | Zen 5 afetado: **pendente**; i386 nativo: **pendente** |
| Broadcom | Linux, FreeBSD, NetBSD | modelo com aquecimento, sem resposta e morte posterior; QEMU raspi3b: acessos e ordem (o QEMU não aquece); dois mutantes falham | tempo e qualidade do aquecimento, firmware, escrever com o RNG já ligado: **pendente** |

Hosted com B2 e com B2 + C: `cunit-entropy-mix` 6 de 6, `cunit-entropy` 11 de 11. i386, x86_64 e aarch64: só compilados isolados, o último só sintaxe.

