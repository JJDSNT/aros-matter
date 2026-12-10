---
id: ISSUE-0019
title: "Inicialização da tabela de registradores DWARF no GCC 10.5 x86_64"
status: review
type: bug
area: toolchain
updated_at: 2026-12-10
---

# Diagnóstico

O executável C++ independente imprime a marca pré-throw com a libgcc original e deixa de alcançar o catch tipado e a destruição RAII. A versão anterior do controle atingiu o limite de boot. O fechamento da shell pode variar, por isso o critério de sucesso é a marca positiva da captura acompanhada do destructor.

No GCC 10.5.0, `init_dwarf_reg_size_table` só chama o builtin quando `MD_FALLBACK_FRAME_STATE_FOR` está definido. Na configuração AROS x86_64 usada, a macro está ausente. O unwinder regular ainda precisa das larguras para interpretar as colunas DWARF. O patch do GCC 10.5.0 no HEAD de AROS `79f9976d5b1ae5303d9dc292329456253b0acae1` adapta registro de FDE e startup, porém não altera `unwind-dw2.c`. O defeito acontece com um executável comum, mesmo com a CRT e as seções de exceção registradas pelo startup. Ajustar o objeto de libgcc resolve o caso executado sem trocar a CRT, o kernel ou libstdc++.

# Correção candidata

No patch da toolchain GCC 10.5.0, a inicialização permanece habilitada nos alvos que já usam o fallback e passa a ser habilitada no AROS x86_64. A regressão inseriu exclusivamente o membro recompilado em uma cópia da libgcc e selecionou a cópia pelo caminho normal de busca do driver. O programa então capturou a exceção tipada e confirmou a destruição RAII. A build integral da toolchain, as demais versões, arquiteturas e o registro de frames em bibliotecas carregadas precisam de qualificação própria. Aplicações C++ que dependem de exceções e limpeza de pilha podem ser afetadas. [Patch](../evidence/sdk-cxx/gcc10-x86_64-dwarf-regsizes.patch) · [Proposta de PR](../evidence/sdk-cxx/gcc10-unwind-pr.md)

# Reprodução e vínculo

[Casos mínimos e comandos](../../tests/sdk-cxx/) · [Evidências executadas](../evidence/sdk-cxx/results.txt) · [Bloqueio do port do ONNX Runtime](https://github.com/JJDSNT/aros-inference/blob/9b93ab0/AI_context/research/2026-12-10-ort-aros-feasibility.md)
