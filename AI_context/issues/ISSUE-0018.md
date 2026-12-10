---
id: ISSUE-0018
title: "Incompatibilidade do layout pthread na libstdc++ x86_64"
status: upstream-review
type: bug
area: sdk
updated_at: 2026-12-10
---

# Diagnóstico

A libstdc++ estática do GCC 10.5.0 usada na bancada foi compilada para o layout antigo de AROS. Seus cabeçalhos atuais e a libpthread do guest concordam em 264 bytes para a condition variable. O construtor antigo escreve 768 bytes. A instrução `rep stosq` usa um contador `0x60` de palavras de oito bytes. O registro inicial de 96 bytes interpretava esse contador como bytes. O teste com memória sentinela mede diretamente os 768 bytes escritos.

A mudança de agosto de 2026 troca alinhamento de 128 bytes por preenchimento explícito no spinlock embutido em `SemaphoreRequest` e `SignalSemaphore`. Repondo os dois cabeçalhos históricos sobre o mesmo sysroot, `sizeof(pthread_cond_t)` e `sizeof(std::condition_variable)` voltam a 768. Tanto o sysroot padrão do compilador local quanto o Developer do guest hoje produzem 264. O primeiro link pode, portanto, misturar cabeçalhos atuais com uma biblioteca estática antiga mesmo usando o sysroot padrão. [Mudança de layout no AROS](https://github.com/aros-development-team/AROS/commit/b2b5f84417ecddfbf302ae93a2d72fc566603a5c)

O controle pthread direto passa. Uma cópia da libstdc++ com `condition_variable.o` recompilado com o Developer atual escreve 264 bytes, completa o join e destrói os objetos. Isso isola o problema na composição do SDK. A origem exata do arquivo antigo na bancada permanece sem cadeia de procedência. A alteração do spinlock resolve um problema real de alinhamento e deve ser preservada. A recompilação de um membro serve como controle, pois outras classes C++ podem embutir tipos pthread e semáforos. Uma correção de distribuição exige reconstruir o conjunto pareado.

# Correção candidata

O `upstream/master` confirmado em `79f9976d5b1ae5303d9dc292329456253b0acae1` restaura a toolchain pelo cache do Azure usando os arquivos de `tools/crosstools` e `tools/collect-aros` na chave. O commit que mudou o layout altera somente cabeçalhos fora desses caminhos. O patch inclui cabeçalhos públicos, cabeçalhos específicos da arquitetura, o cabeçalho pthread e insumos de configuração. Revalidamos a aplicação sobre o HEAD e analisamos o YAML resultante e os caminhos históricos. A matriz local usou os arquivos reais do HEAD e o cálculo de fingerprints por conteúdo. Alterar cada um dos seis insumos de cabeçalhos/configuração invalidou a chave candidata e preservou a anterior. Alterações em GCC e collect-aros continuaram a invalidar ambas. O README preservou as duas. O Azure Cache@2 ainda precisa executar restore/save no pipeline upstream. [PR #2633](https://github.com/aros-development-team/AROS/pull/2633) · [Matriz](../evidence/sdk-cxx/cache-fingerprints.txt) · [Semântica Cache@2](https://learn.microsoft.com/en-us/azure/devops/pipelines/release/caching)

Os metadados do driver e do membro de unwind apontam para a build hosted local do aros-midihub. O membro de condition variable ficou sem caminho de compilação em DWARF. O vínculo com um artefato do Azure continua sem comprovação. [Procedência](../evidence/sdk-cxx/cache-provenance.txt)

# Reprodução e vínculo

[Casos mínimos e comandos](../../tests/sdk-cxx/) · [Evidências executadas](../evidence/sdk-cxx/results.txt) · [Bloqueio do port do ONNX Runtime](https://github.com/JJDSNT/aros-inference/blob/9b93ab0/AI_context/research/2026-12-10-ort-aros-feasibility.md)
