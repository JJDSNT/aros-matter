---
id: ISSUE-0018
title: "Incompatibilidade do layout pthread na libstdc++ x86_64"
status: closed-local-sdk
type: bug
area: sdk
updated_at: 2026-12-10
---

# Diagnóstico

A libstdc++ estática do GCC 10.5.0 usada na bancada foi compilada para o layout antigo de AROS. Seus cabeçalhos atuais e a libpthread do guest concordam em 264 bytes para a condition variable. O construtor antigo escreve 768 bytes. A instrução `rep stosq` usa um contador `0x60` de palavras de oito bytes. O registro inicial de 96 bytes interpretava esse contador como bytes. O teste com memória sentinela mede diretamente os 768 bytes escritos.

A mudança de agosto de 2026 troca alinhamento de 128 bytes por preenchimento explícito no spinlock embutido em `SemaphoreRequest` e `SignalSemaphore`. Repondo os dois cabeçalhos históricos sobre o mesmo sysroot, `sizeof(pthread_cond_t)` e `sizeof(std::condition_variable)` voltam a 768. Tanto o sysroot padrão do compilador local quanto o Developer do guest hoje produzem 264. O primeiro link pode, portanto, misturar cabeçalhos atuais com uma biblioteca estática antiga mesmo usando o sysroot padrão. [Mudança de layout no AROS](https://github.com/aros-development-team/AROS/commit/b2b5f84417ecddfbf302ae93a2d72fc566603a5c)

O controle pthread direto passa. Uma cópia da libstdc++ com `condition_variable.o` recompilado com o Developer atual escreve 264 bytes, completa o join e destrói os objetos. Isso isola o problema na composição do SDK. A origem exata do arquivo antigo na bancada permanece sem cadeia de procedência. A alteração do spinlock resolve um problema real de alinhamento e deve ser preservada. A recompilação de um membro serve como controle, pois outras classes C++ podem embutir tipos pthread e semáforos. Uma correção de distribuição exige reconstruir o conjunto pareado.

# Encerramento na bancada

O mantenedor confirmou que os SDKs desta bancada vieram de builds locais. A falha foi causada pela combinação local de um sysroot recente com os arquivos de runtime de uma toolchain antiga. Os metadados do driver e do membro de unwind apontam para o build hosted local do aros-midihub. O membro de condition variable não contém um caminho de compilação em DWARF que permita remontar isoladamente sua origem.

A experiência de invalidação de cache foi independente do incidente local. O mantenedor fechou o PR e retirou essa intervenção do escopo. A matriz permanece como registro do experimento. [PR #2633 encerrado](https://github.com/aros-development-team/AROS/pull/2633) · [Procedência](../evidence/sdk-cxx/cache-provenance.txt) · [Matriz histórica](../evidence/sdk-cxx/cache-fingerprints.txt)

A imagem e o Developer do guest são de 2026-12-05. O GCC e as bibliotecas usados inicialmente têm timestamps de 2026-09-30. Com a toolchain recompilada para o Developer do guest, a extensão escrita pelo construtor foi de 264 bytes para um objeto de 264. Inicialização e destruição por pthread, notificação, join e destruição C++ passaram. [Qualificação com toolchain recompilada](../evidence/sdk-cxx/fresh-toolchain.txt)

# Reprodução e vínculo

[Casos mínimos e comandos](../../tests/sdk-cxx/) · [Evidências executadas](../evidence/sdk-cxx/results.txt) · [Bloqueio do port do ONNX Runtime](https://github.com/JJDSNT/aros-inference/blob/9b93ab0/AI_context/research/2026-12-10-ort-aros-feasibility.md)
