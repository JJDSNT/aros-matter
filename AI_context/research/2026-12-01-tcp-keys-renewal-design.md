# Chaves do TCP: desenho da renovação (ISSUE-0012)

2026-12-01. No papel. Nada decidido, nada implementado além do protótipo do primeiro uso. **Disponibilidade não é garantia:** sem fonte a rede funciona como hoje e as chaves são adivinháveis; nenhuma opção abaixo muda isso, e nenhuma recusa conexões.

## O que cada uso pede

| Uso | Chave hoje | Vida do que é produzido | Se a chave muda | Precisa renovar? |
|---|---|---|---|---|
| ISN (RFC 6528) | `tcp_secret_key` | a conexão, e 2 MSL no par | o ISN da mesma quádrupla salta: se cair abaixo do último, um TIME_WAIT do par recusa ou demora (ISSUE-0013) | só se nasceu sem semente |
| SYN cookie | `tcp_secret_key` | cerca de 6 s | os em voo falham, a menos que a anterior valha mais 6 s | barato e útil: 24 bits de hash por cookie |
| balde do syncache | `tcp_secret_key` | enquanto houver entrada | as entradas ficam inalcançáveis: conexões em abertura se perdem | não por segurança de dados: só evita ataque de colisão |
| deslocamento do timestamp | `tcp_ts_key` | a conexão; PAWS do par por 2 MSL | o timestamp da mesma quádrupla salta: PAWS ou RFC 6191 recusam | só se nasceu sem semente |
| portas, IDs, IIDs | reserva | do pacote a dias (IID) | nada em comum com as chaves | [ISSUE-0016](../issues/ISSUE-0016.md) |
| `tcp_iss` | relógio | - | não é chave | não |

**Conclusão:** uma chave só para ISN, cookie e balde junta necessidades opostas. Separar em quatro (ISN, cookie, balde, timestamp) é o primeiro passo de qualquer renovação, custa 32 bytes e não muda nada no fio por si (a separação por domínio já existe).

## Estratégias

| | Temporal | Pelo semeamento | Híbrida |
|---|---|---|---|
| Quando | a cada T | uma vez, ao semear | uma vez ao semear; por T só os cookies |
| Precisa de sinal | não | **sim** (CRT ou recurso) | sim para ISN e timestamp |
| Fonte atrasada, 1ª conexão antes | boa depois de T | boa em seguida | boa em seguida |
| Sem fonte nunca | troca inútil, com o custo da transição | nunca troca | só cookies, barato |
| Semeada na partida | troca sem ganho de semente | nunca troca | só cookies |
| Risco ao par (ISN, PAWS) | **a cada T** | uma vez | uma vez |
| Complexidade | duas gerações sempre vivas | duas por 2 MSL | duas chaves de cookie; o resto por 2 MSL |
| Ganho além da semente | limita quem obteve a chave | não | nos cookies |

Referências: FreeBSD renova só os cookies, por 15 s, e deixa o ISN; Linux não renova nenhum; ambos sorteiam o ISN no primeiro uso. Coincide com a tabela (renovar o barato, não o caro), mas não decide: lá a semente precede o uso ou é esperada.

## Como trocar ISN e timestamp sem quebrar o par

Três formas, por exigência crescente:

1. **Nada:** aceitar que uma quádrupla reusada em até 2 MSL da troca possa demorar ou falhar uma vez. Só afeta quem reusa porta e endereço nesse prazo.
2. **Quádrupla conhecida:** se a pilha ainda tem o TIME_WAIT dela, usar o ISN acima do último (o #2449 já faz isso no lado de quem aceita). Não cobre o TIME_WAIT que está só no par.
3. **Chave antiga por 2 MSL:** durante 2 MSL, as quádruplas novas usam a antiga. Seguro para o par, mas mantém o material fraco 2 MSL a mais; para conexões novas, é adiar a troca.

(1) com portas efêmeras sorteadas é rara: a mesma quádrupla em 60 s tem probabilidade de 1 em 16384 por conexão ao mesmo destino. Clientes que fixam a porta são a exceção. **A medir** antes de escolher.

## Sinal, sem API pública

| Opção | Onde | Contra |
|---|---|---|
| nenhuma, por tempo curto no começo | trocar uma vez T depois da partida (por exemplo 60 s e 600 s) | adivinha quando a semente chega |
| geração interna da CRT | contador na base da stdc, por linklib | layout interno vira contrato entre módulos |
| `getentropy()` como pergunta | CRT pública que já existe, na D | posixc no núcleo |
| recurso | `EIF_SEEDED` | desfaz o #2004 |

A renovação **escalonada na partida** (primeiro uso, depois uma ou duas trocas em prazos crescentes, e fim) é uma quarta estratégia: temporal, sem sinal, com fim, e o risco ao par limitado a uma ou duas vezes.

## Sequência proposta

1. Chaves separadas por uso; sorteadas no primeiro uso, fora da reserva (protótipo: feito para o último).
2. Cookies com par de chaves e renovação por tempo (o caso barato, com ganho próprio).
3. ISN e timestamp: só com (a) a medida de quantas quádruplas se repetem em 2 MSL e (b) evidência de conexões antes da semente em máquina real.
4. Balde: nunca renovar.

## Custos estimados no m68k (não medidos, salvo o protótipo)

Separar: 32 bytes. Cookies: um teste e até 2 hashes a mais por ACK sem conexão, durante a janela. Protótipo do primeiro uso: 100 bytes de texto, 4 de bss, um teste por hash.

## Protótipo do primeiro uso: o que faltava

- `cunit-net-tcpsynopt`: **14 de 14**, com e sem o protótipo (hosted, com o código do #2448).
- Primeiro uso concorrente: 8 tarefas conectando ao mesmo tempo, sorteio alargado de propósito: 1 sorteio e 8 de 8 conexões, três partidas, e de novo 8 de 8.
- **A trava do protótipo é redundante:** sem ela, o mesmo resultado em três partidas. Quem chama já está sob `splnet()`. O teste, portanto, não distingue a trava; o que garante é a regra de que o hash só é chamado sob spl (os chamadores em `tcp_usrreq` e `tcp_syncache`; lido, não verificado por asserção).
