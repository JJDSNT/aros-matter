# Política de entropia: reavaliação das objeções (2026-12-01)

As objeções chegaram pelo mantenedor deste trabalho, como lista de temas; **o texto do Kal não está nos PRs e não foi lido**. C e D suspensas. Nenhum PR alterado.

## O que faltou no nosso trabalho

A ISSUE-0011 dizia, no começo, que a fonte de software precisava ser **medida** antes de ser recusada. Não foi. Tratamos "sem hardware" como "sem entropia" por prudência, e disso fizemos uma política. Não há no nosso registro nenhuma demonstração de que a saída de um AROS sem fonte seja adivinhável; há só leitura e 5 partidas emuladas, em que alguns campos variam e outros não. Uma recusa permanente em plataformas inteiras precisava de mais que isso.

## Argumento por argumento

| # | Tema | Avaliação | Fundamento |
|---|---|---|---|
| 1 | Sem proteção de memória | **concordo** | qualquer programa lê a chave do gerador, troca vetores ou escreve `eb_Seeded`. Separar quem credita não é fronteira de segurança; protege só de engano. Já estava na ISSUE-0011, e mesmo assim pesou no desenho |
| 2 | Local e remoto | **concordo**, com ressalva | a ameaça que o recurso pode enfrentar é a remota (ISN, portas, IDs, chaves de host e TLS). Para ela importa quanto o atacante **remoto** ignora do estado, não quem chamou `AddEntropy()`. Ressalva: chaves geradas na primeira partida com pouco estado são um problema remoto conhecido noutros sistemas; não demonstrado aqui |
| 3 | Só hardware ou hosted semeiam | **concordo** | no #2452 só back-ends creditam; o coletor de software vale 0 para sempre. O recurso foi feito para o contrário: "always-available fallback source" |
| 4 | `getentropy()` falha para sempre | **concordo** | riscv64, Pi 4, PC sem RDRAND: ENOSYS ou EAGAIN sem fim. Rust e OpenSSL parariam ali. A norma permite falhar, não obriga; e nossa leitura dela (sucesso sem semente não cumpre) supõe o que não medimos |
| 5 | Recurso antigo | **concordo** | a D devolve ENOSYS com a versão 1. Recurso na ROM ou no kickstart e CRT no disco atualizam-se separados: uma CRT nova quebraria um sistema que funcionava |
| 6 | `bits` de `AddEntropy()` | **concordo** | o argumento existe para drivers declararem o que trazem (o autodoc fala em interrupções, teclado, rede); nós o ignoramos. Fato: **não há nenhum chamador na árvore** além do teste. Ressalva: hoje um só byte de hardware leva a contagem ao máximo; se um dia decidir algo, precisa de teto por byte e de estimativas conservadoras |
| 7 | Consistência | **concordo** | o commit 2 cria `eb_HWBits` e o 5 o remove; o 3 traz `getentropy()` e o 4 o troca; a C foi publicada como API a programas e depois como contrato da CRT; o estoque usa `Entropy_Credit()`. A árvore final é coerente, o histórico não |

Onde mantenho ressalva, sem defender a forma original:
- **Entregar sempre esconde a falta.** Hoje a OpenSSL faz uma chave sem fonte e ninguém fica sabendo. Recusar foi remédio pior; não dizer nada também não é bom. Há meio-termo (abaixo).
- Uma contagem que decide algo precisa ser conservadora; uma que só informa, não.

## O que cada peça vale sem a política

| Peça | Depende da política? | Destino |
|---|---|---|
| Mistura em blocos de 32 bytes (`9a246daba0`) | **não** | preservar, sozinha |
| Hosted não bloqueante (`d0d4339f31` + `92c034b458`) | só por uma linha (`eb_HWBits`) | preservar num commit, sem crédito: mistura como os outros back-ends, a cada `GetEntropy()` |
| Crédito e semente de uma vez (`c9e7c30627`) | **é** a política | retirar do PR; ramo fica |
| RDRAND 512:1 (`ab507b2ab0`, #2459) | **é** | retirar; ramo fica |
| `GetSeededEntropy()`, `getentropy()` que recusa | **são** | suspensas; ramos ficam |
| Estoque (0016) | usa a transição de semente | rever (abaixo) |
| #2456 DNS | não (0 linhas da política) | segue |
| #2457 RDSEED | não | segue: é correção de leitura da instrução, vale sem crédito |
| 0012 (chaves do TCP) | não: usa `arc4random_buf()` | segue, depois do #2449; o texto do PR deixa de falar em "seeded" |
| 0017 (fallback) | não no código; **um texto**: o autodoc remete a `getentropy()` como quem sabe recusar | trocar a frase; segue |
| netmidid | não | segue |

## Proposta revisada

1. **Sem porta.** `GetEntropy()` e `getentropy()` continuam a entregar sempre. Nenhuma ABI nova, nenhuma incompatibilidade.
2. **Todas as fontes contam, cada uma como é:** hardware e hospedeiro, coletor de software e `AddEntropy()` são misturados; a contagem (`eb_Bits`) volta ao que era, informativa, com `bits` limitado a 8 por byte. Nada depende dela.
3. **Melhorar as fontes onde faltam**, em vez de recusar: o coletor de software lê um relógio fino (`ReadEClock()`, que hoje não lê); e drivers (teclado, mouse, disco, rede) chamam `AddEntropy()` com amostras guardadas na interrupção, misturadas por tarefa. É o uso para o qual a função foi feita, e beneficia m68k, riscv64 e Pi 4.
4. **Medir antes de qualquer porta:** quanto variam as saídas entre partidas a frio sem fonte de hardware, por arquitetura, em hardware real. Sem esse dado não se propõe recusa.
5. **Se um dia houver aviso,** que seja informação e temporária: quem gera chaves pode avisar o usuário; nunca falha permanente, nunca com recurso antigo.
6. **Estoque e 0016:** a invalidação "na semente" deixa de ter um instante. Passa a "quando entra material novo": `AddEntropy()` descarta o estoque, com um mínimo de bits declarados entre descartes para um driver frequente não o esvaziar a cada amostra; e o estoque é feito logo após a mistura do hardware, se houver. Fica entre recurso e CRT, sem contrato novo. **Mas a urgência cai:** nenhuma fonte tardia existe na árvore hoje, salvo a Broadcom em aquecimento. Guardar o ramo até haver uma (item 3). A reserva da pilha fica onde está; a expiração por prazo (sem custo detectado) segue como alternativa.

Consequência para o que já medimos: as medidas (custo, latência, OpenSSL, transições) continuam válidas como fatos; a conclusão "recusar" é que cai.

## Ação proposta nos PRs (a aprovar)

| PR | Ação |
|---|---|
| #2452 | reduzir a 2 commits: mistura; hosted não bloqueante. Título e texto novos. Como o autor e o Kal já reconheceram as duas partes, é o mínimo revisável |
| #2459 | fechar (política) |
| #2460, #2461 | já fechados; não voltam nesta forma |
| #2456, #2457 | inalterados |
| 0017, netmidid | abrir quando validados, com a frase corrigida |
| 0012 | depois do #2449 |
| 0016 | sem PR |

Se o #2452 for reescrito, o que está lá hoje fica em `local/entropy-credit4` e `local/entropy-credit5`, a enviar ao fork com nome de arquivo.

## Perguntas ao Kal (o que não sei)

1. O texto original das objeções.
2. `bits`: o teto de 8 por byte basta, ou se espera um uso que decida algo?
3. Quer o coletor com relógio fino e os drivers chamando `AddEntropy()`?
