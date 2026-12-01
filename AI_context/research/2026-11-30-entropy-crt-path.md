# De arc4random_buf() à fonte de entropia

2026-11-30. Código: `d62cf1f624`, com as etapas A (`c9e7c30627`), B1 (`014779d26e`) e C (`26a393d3e7`) da [ISSUE-0011](../issues/ISSUE-0011.md). "Testado" = executado no hosted x86_64; o resto é leitura.

## Caminho

AROSTCP `kern_random()` (reserva de 256 bytes) -> `arc4random_buf()` (stdc) -> `GetEntropy()` -> coletor de software, mais o back-end da arquitetura -> ChaCha20.

- A CRT **não guarda estado nem semente**: cada chamada vai ao recurso. Só o ponteiro é guardado; ausência não é guardada, e a próxima chamada tenta de novo.
- A resemeadura é só do recurso, a cada `GetEntropy()`.
- Fallback (recurso ausente, ou `GetEntropy()` <= 0): xorshift128 de `time()` em segundos, endereços e um contador, remontado a cada chamada. Silencioso.
- `getentropy()` (posixc): sem fallback; EIO só na ausência do recurso.
- mdnsd usa `arc4random()`. Vão direto ao recurso: security.library, mbedTLS, netmidid, timesyncd.
- O driver amdgpu tem um `getentropy()` próprio, fraco, interno; fora do escopo.

## Testado

| Recurso | `arc4random_buf()` | `getentropy()` | semeado |
|---|---|---|---|
| ausente | entrega (fallback) | -1, EIO | - |
| presente, sem fonte (A) | entrega | 0 | não |
| presente, com fonte (A + B1) | entrega | 0 | sim, na partida |

A CRT responde igual antes e depois de semeado. Depois, cada chamada já usa o estado bom: nada na CRT precisa ser refeito. O que sobra do estado anterior fica em quem guardou: as chaves do TCP e a reserva do `kern_random()`.

Falhas do `getentropy()` do hospedeiro (B1, forçadas no código):

| Falha | credita | semeado | suítes |
|---|---|---|---|
| símbolo ausente | não | não | 15 de 15 |
| falha sempre | não | não | 15 de 15 |
| responde à sondagem, falha depois | não | não (EIF_HARDWARE fica) | 15 de 15 |
| falha depois de semear | não mais | sim, como deve | 15 de 15 |

## Fontes por arquitetura

| Arquitetura | Recurso no boot | Fonte | Semeado na partida |
|---|---|---|---|
| hosted unix | sim | com a B1, `getentropy()` do hospedeiro | sim (testado) |
| hosted mingw32 | não vi no boot | nenhuma | - |
| i386/x86_64 pc | sim | RDSEED/RDRAND | se a CPU tiver (a lógica, rodada no Linux) |
| raspi com bcm2835-rng | sim | RNG da Broadcom | depende do hardware |
| raspi com RNG200 (BCM2711+) | sim | nenhuma (sem back-end) | não |
| riscv64-sbi | sim | nenhuma | não |
| m68k-amiga | não | nenhuma; CRT sempre no fallback | - |

## Custo no m68k (compilado, não executado)

Todos os arquivos C do recurso (A + C), -Os: 2206 -> 2534 bytes de texto. `struct EntropyBase`: 148 -> 186 bytes. Sem o recurso na ROM, hoje custo zero.

## Estratégia revista

- **#2004 preservado.** Nenhuma deficiência concreta demonstrada no caminho pela CRT. O limite: `arc4random_buf()` não pode dizer "não semeado", por contrato BSD.
- **B1:** pronta; o AROSTCP hosted é atendido sem mudança nele.
- **C:** `GetSeededEntropy()`, entrada 4, versão 2 do recurso; `EIF_SEEDED`. CRT intocada.
- **D:** mbedTLS, security.library e netmidid pela chamada nova; `getentropy()` também, com teste de `lib_Version`. A decidir: EAGAIN ou EIO; recurso antigo (proposta: recusar). Depois da validação de A, B1 e C. timesyncd e mdnsd ficam.
- **E e 0012:** onde há fonte, o recurso (prioridade 45) semeia antes do AROSTCP, e as chaves já nascem boas: **ali a troca não traz ganho**. Resta para quem semeia tarde: m68k por eventos, riscv64, RNG200, PC sem RDRAND. O valor da 0012 depende de essas fontes existirem. Alternativa a comparar: adiar o sorteio para o primeiro uso, ou uma espera curta na partida, em vez da troca.
- Como o AROSTCP saberia: precisa de uma função da CRT que recuse. `getentropy()` é da posixc, que o núcleo da pilha não liga. Decisão dos mantenedores, só na E.
