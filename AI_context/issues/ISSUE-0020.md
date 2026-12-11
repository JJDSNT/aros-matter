---
id: ISSUE-0020
title: "Perda do estado XSAVE na troca de tarefas do AROS Linux hosted x86_64"
status: upstream-pr-open
type: bug
area: kernel
updated_at: 2026-12-11
---

O adaptador de sinais copia 512 bytes de FXSAVE por tarefa. O Linux entrega também o estado estendido, mas o escalonador do AROS descarta a metade superior dos registradores YMM. O controle independente guarda uma sentinela em YMM15 através da preempção e reproduz a perda apenas no AROS Linux hosted x86_64. A análise foi verificada na imagem de origem `cf305037ad` e no upstream `4c877d0553`. [Adaptador upstream](https://github.com/aros-development-team/AROS/blob/4c877d05537cdaa6e67235884427b771916d8756/arch/all-linux/kernel/cpu_x86_64.h#L199-L219)

O JVscribe é uma aplicação afetada. Com o dispatch normal do ONNX Runtime, scores e transcrição variaram entre boots com modelo e entradas fixos. O defeito é independente do runtime, do modelo e do projeto de inferência.

O candidato fica na branch AROS `linux-x86_64-signal-xstate`. A aceitação requer o controle de registradores, regressões pertinentes da inicialização e repetição do JVscribe usando dispatch automático. A qualificação passou no perfil descrito abaixo.

[Controles independentes](../../tests/hosted-xstate/) · [Evidências da causa](../evidence/hosted-xstate/)

## Correção e qualificação

Commit local AROS `10ec7065694c338c1db32a17a8361e7f74d3f694`, sobre
`4c877d05537cdaa6e67235884427b771916d8756`. Linux hosted x86_64
sob WSL2 com quadro XSAVE padrão, máscara `0x7`. O controle YMM15
preservou os 256 bits nos três boots com o kernel candidato. Os
controles upstream de exceção assíncrona do Exec reportaram zero
falhas e 100 callbacks no teste de contexto. Os controles pthread,
unwind, relançamento e RAII passaram.

O executável JVscribe reproduziu os dois PCM com dispatch automático
e sem recompilação do runtime. O hash dos scores de cada amostra se
repetiu nos três boots. Os 22 e 78 quadros válidos, as decisões CTC
por quadro e as transcrições coincidiram com a referência Linux. Os
scores nativos e Linux são métricas distintas da repetição bit a bit
entre boots nativos. [Replay](../evidence/hosted-xstate/candidate-replay.log) · [Regressões](../evidence/hosted-xstate/candidate-regressions.log)

A bancada usou o kernel reconstruído com os módulos da imagem
central qualificada. O link de boot selecionou a CRT estática com
`-nostartfiles -nostdc` após o depurador mostrar um stub de
stdc.library sendo chamado durante a inicialização. Os demais
ajustes do GCC e collect-aros ficaram nos arquivos gerados da
bancada. Hosts sem XSAVE, AVX-512, PKRU e AMX continuam sem
qualificação executada. [Reprodução](../../tests/hosted-xstate/) ·
[Descrição para submissão](../evidence/hosted-xstate/pr-description.md)

### Submissão

[AROS PR #2659](https://github.com/aros-development-team/AROS/pull/2659). A qualificação executada cobre o quadro padrão de 832 bytes, máscara 0x7. O ensaio opcional sem XSAVE parou no carregamento do TCG, antes do boot. Nenhum resultado adicional é atribuído a essa bancada.


### Revisão upstream

A revisão foi incorporada ao único commit `93de5ef0c3a4`. A seleção da
capacidade preserva o caminho FXSAVE quando a folha CPUID está ausente,
XCR0 é incompatível ou o tamanho XSAVE está fora do intervalo. A
sondagem usa a parte legada nessa condição. As macros de contexto
chamam diretamente `linux_TransferFPState()`.
[Observações do mantenedor](https://github.com/aros-development-team/AROS/pull/2659#issuecomment-7622900961)

O controle Linux com CPUID e XCR0 simulados verificou a admissão legada,
a sondagem de quadros e a rejeição de um trailer XSAVE corrompido no
modo estendido. Na imagem existente, o kernel revisado preservou
os 256 bits de YMM15. Os testes de exceção e contexto do Exec deram
zero falhas. O ensaio simulado cobre os ramos de fallback. O boot
em host FXSAVE físico continua sem evidência.
[Resultados](../evidence/hosted-xstate/review-2659.log) ·
[Controle de fallback](../../tests/hosted-xstate/check-fallback.py)
