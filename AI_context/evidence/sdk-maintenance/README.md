# Inventário e estado da regularização de toolchains

A master upstream foi conferida em `381f6a489d912f4339ab2a2be5a318dfec4af018`. Entre a base da toolchain `79f9976d5b1ae5303d9dc292329456253b0acae1` e esse HEAD, as mudanças foram de boot ESP32P4 e remoção de linhas de autoria. Os pares só são promovidos depois de qualificados para o target e para o uso declarado. [Política permanente](../../../docs/toolchain-policy.md)

| Target | Configurações encontradas | Disposição |
|---|---:|---|
| `linux-x86_64` | 25 | Um prefixo antigo do aros-midihub. Há 24 builds de imagem com prefixo externo e uma que gera o prefixo antigo. O perfil de aplicação central está qualificado. A migração das builds de imagem depende da qualificação do fluxo que gera o Developer e a imagem. |
| `amiga-m68k` | 20 | Três prefixos preexistentes. O compilador do prefixo master m68k linkou uma prova C com o Developer do build B35t. Amiberry montou a imagem B35t, mas a execução de controle de 30 s terminou sem o marcador de startup nem a saída da prova. Falta qualificar o candidato atualizado no alvo. |
| `emu68-m68k` | 1 | O build gera o prefixo que também atende 17 builds amiga-m68k. Falta qualificar a substituição para Emu68 e resolver os consumidores cruzados. |
| `raspi-aarch64` | 1 | Clang 11 e o Developer local linkaram uma prova C com o collect-aros do build indicado por `-B`. Falta qualificar o candidato atualizado no alvo. |

[Referências por configuração](local-prefix-inventory.tsv) · [Argumentos, fontes e cabeçalhos das 25 builds hosted](hosted-config-audit.tsv)

## Hosted x86_64

O diretório ativo `~/aros-sdk/hosted-x86_64/current` aponta para `2026-12-10-gcc10.5`. O snapshot do GCC, binutils, collect-aros e SDK permanece independente das cópias de trabalho descartadas. A qualificação do aplicativo verifica construtor, join, exceções, relançamento e RAII. [Qualificação do par](../sdk-cxx/fresh-toolchain.txt)

Uma configuração isolada de `linux-x86_64` com a árvore `cf305037ad` aceitou um prefixo intermediário que encaminha os binários ao conjunto central. A tentativa de geração completa do SDK não concluiu. O wrapper de aplicação recusou explicitamente o Developer recém-gerado como sysroot. O prefixo para geração de imagem precisa de validação própria antes de qualquer alteração nas 25 configurações originais.

Com os mesmos binários centrais, um adaptador temporário que usou o GCC diretamente na compilação com `-c` passou em `make -j6 linklibs-pthread` com o sysroot da própria build. O alvo produziu um `libpthread.a` com 39 membros e SHA-256 `a00b07eb21003253706074822245055c8664d85926895bb34d0ca2fe344cf4db`. O arquivo é um intermediário de teste. O hash do runtime da instalação ativa é `5bdbcea330cd6c3af5cc01a9b21be04876c553f5e37f486061a2ffaab1a427b5`. O controle verificou a compilação e o arquivamento. A validação do link com o collect-aros e a inicialização da imagem continuam pendentes. O adaptador original foi restaurado após o teste.

### Revalidação do par de aplicação

O teste executou o compilador central com ambiente limpo. A imagem instalada foi copiada para inicialização, com o Developer apontando para o SDK central. O controle pthread direto, o construtor C++, o join, a destruição e a propagação de exceções entre funções com RAII passaram. A saída do construtor registrou 264 bytes para o objeto e 264 bytes escritos. O teste de exceções reportou valor 17 e ordem LMCR. Em Xvfb, também passou o executável linkado com `-v -Wl,-t`. O vídeo inicializou sem o erro observado no teste de shell de emergência. O driver invocou o collect-aros central e todos os objetos e bibliotecas permanentes listados pelo linker vieram do diretório versionado, incluindo pthread, libgcc e libstdc++. [Trilha do link, boot e hashes](hosted-central-recheck.txt)

A auditoria comparou três headers do Developer de cada build. `spinlock_s.h` e `exec/semaphores.h` coincidiram nas 25. `pthread.h` coincidiu somente em `aros-build-mcpmaster-hosted`. A comparação de conteúdo identifica diferenças de SDK, sem concluir por si só que mudou o layout binário. O caminho de fonte gravado em `build-camd43-ump-hosted/config.log` deixou de existir. Há uma árvore em `~/AROS-camd43-ump` com mudanças locais. A tabela preserva o caminho original e os argumentos do configure para reconfiguração futura.

Na bancada isolada, `--disable-crosstools` foi necessário para evitar que uma build com prefixo externo tentasse reconstruir o GCC. Cada configuração também precisa de um prefixo gravável para o helper `x86_64-aros-uname`. Os wrappers que fixam o SDK de aplicação foram mantidos na instalação central.

## Descarte

Foram removidos 5,6 GiB de árvores de compilação descartáveis da investigação do GCC e binutils. Isso inclui a tentativa interrompida, o candidato de unwind rejeitado e as duplicatas de fontes e instalações de teste. Antes do descarte, os hashes da instalação ativa foram verificados e as bibliotecas e binutils comparados com as cópias promovidas. Os artefatos instalados do conjunto central, logs, receitas, hashes e evidências foram preservados.

Os prefixos antigos ainda referenciados foram mantidos por dependência técnica. A migração ainda não terminou. A investigação de ONNX Runtime permanece pausada.
