# Inventário e estado da regularização de toolchains

O HEAD remoto upstream confirmado para esta revisão é `79f9976d5b1ae5303d9dc292329456253b0acae1`. Os pares só são promovidos depois de qualificados para o target e para o uso declarado. [Política permanente](../../../docs/toolchain-policy.md)

| Target | Configurações encontradas | Disposição |
|---|---:|---|
| `linux-x86_64` | 25 | Um prefixo antigo do aros-midihub. Há 24 builds de imagem com prefixo externo e uma que gera o prefixo antigo. O perfil de aplicação central está qualificado. A migração das builds de imagem depende da qualificação do fluxo que gera o Developer e a imagem. |
| `amiga-m68k` | 20 | Três prefixos preexistentes. O compilador do prefixo master m68k linkou uma prova C com o Developer do build B35t. Falta qualificar o candidato atualizado no alvo. |
| `emu68-m68k` | 1 | O build gera o prefixo que também atende 17 builds amiga-m68k. Falta qualificar a substituição para Emu68 e resolver os consumidores cruzados. |
| `raspi-aarch64` | 1 | Clang 11 e o Developer local linkaram uma prova C com o collect-aros do build indicado por `-B`. Falta qualificar o candidato atualizado no alvo. |

[Referências por configuração](local-prefix-inventory.tsv)

## Hosted x86_64

O diretório ativo `~/aros-sdk/hosted-x86_64/current` aponta para `2026-12-10-gcc10.5`. O snapshot do GCC, binutils, collect-aros e SDK permanece independente das cópias de trabalho descartadas. A qualificação do aplicativo verifica construtor, join, exceções, relançamento e RAII. [Qualificação do par](../sdk-cxx/fresh-toolchain.txt)

Uma configuração isolada de `linux-x86_64` com a árvore `cf305037ad` aceitou um prefixo intermediário que encaminha os binários ao conjunto central. A tentativa de geração completa do SDK não concluiu. O wrapper de aplicação recusou explicitamente o Developer recém-gerado como sysroot. O prefixo para geração de imagem precisa de validação própria antes de qualquer alteração nas 25 configurações originais.

## Descarte

Foram removidos 5,6 GiB de árvores de compilação descartáveis da investigação do GCC e binutils. Isso inclui a tentativa interrompida, o candidato de unwind rejeitado e as duplicatas de fontes e instalações de teste. Antes do descarte, os hashes da instalação ativa foram verificados e as bibliotecas e binutils comparados com as cópias promovidas. Os artefatos instalados do conjunto central, logs, receitas, hashes e evidências foram preservados.

Os prefixos antigos ainda referenciados foram mantidos por dependência técnica. A migração ainda não terminou. A investigação de ONNX Runtime permanece pausada.
