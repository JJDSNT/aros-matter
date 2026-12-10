---
id: ISSUE-0019
title: "Inicialização da tabela de registradores DWARF no GCC 10.5 x86_64"
status: closed-upstream-fixed
type: bug
area: toolchain
updated_at: 2026-12-10
---

# Diagnóstico

O executável independente reproduziu a falha com a libgcc antiga da bancada. O SDK do guest e a toolchain cruzada vinham de gerações diferentes de builds locais. O membro `unwind-dw2.o` da libgcc antiga contém caminhos DWARF para os fontes e o sysroot locais do aros-midihub. O patch GCC preservado nessa build tem o blob `3da9ea3ee638cd46bc37a412acc4684e9fbc6207`, igual ao de `ce48c45504`.

O pacote GNU GCC 10.5.0 já inicializa a tabela de tamanhos dos registradores DWARF sem condicionar a chamada ao fallback. O patch antigo de AROS adicionava a condição e a deixava falsa para x86_64. Em 2026-09-13, o AROS removeu essa condição da sua adaptação do GCC 10.5.0. O HEAD upstream `79f9976d5b1ae5303d9dc292329456253b0acae1` contém essa correção, assim como a revisão de origem do SDK do guest. O candidato preparado no incremento anterior foi descartado ao verificar a aplicação contra a distribuição GNU íntegra. [Correção já integrada](https://github.com/aros-development-team/AROS/commit/52bab89955adf86e6dabf16c5e3c0668439877d8)

# Qualificação

A comparação histórica com um membro recompilado foi um controle causal. A qualificação reconstruiu o GCC C/C++, a libgcc e a libstdc++ a partir da fonte íntegra e do patch AROS já corrigido em upstream. Os links dos testes usaram também binutils e collect-aros recompilados. O GCC selecionou as bibliotecas recém-geradas pelo caminho padrão. No guest, passaram a captura tipada, a propagação entre funções, o relançamento e a sequência de destruição RAII `LMCR`. A toolchain antiga parou antes de alcançar o catch no mesmo caso. [Qualificação](../evidence/sdk-cxx/fresh-toolchain.txt) Nenhum PR de unwind é necessário para a correção já integrada.

# Reprodução e vínculo

[Casos mínimos e comandos](../../tests/sdk-cxx/) · [Evidências executadas](../evidence/sdk-cxx/results.txt) · [Bloqueio do port do ONNX Runtime](https://github.com/JJDSNT/aros-inference/blob/9b93ab0/AI_context/research/2026-12-10-ort-aros-feasibility.md)
