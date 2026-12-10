# Reproduções independentes de C++ no SDK AROS

Os dois executáveis usam a CRT padrão. A única dependência extra do teste de condition variable é a libpthread. O teste de unwind também pode ser compilado em Linux como controle funcional.

## Preparação

Use um GCC 10.5.0 `x86_64-aros` e uma cópia gravável da imagem hosted x86_64. O SDK de referência vem do AROS `cf305037adbc34dbe47cc1777f2a560eda58232d`. Os candidatos de correção estão fixados no AROS upstream `79f9976d5b1ae5303d9dc292329456253b0acae1`. [Resultados e hashes](../../AI_context/evidence/sdk-cxx/results.txt)

```sh
prefix=/path/to/x86_64-aros
guest=/path/to/writable/AROS
work=/path/to/work
mkdir -p "$work"
for probe in condition unwind; do
  "$prefix-g++" --sysroot="$guest/Developer" -std=gnu++17 -O2 \
    -Wall -Wextra -Werror -Wa,-mrelax-relocations=no \
    "tests/sdk-cxx/$probe.cpp" -lpthread -o "$work/$probe"
done

for mode in constructor pthread threads; do
  python3 tests/sdk-cxx/boot.py "$guest" "$work/condition" "$work/$mode.log" "$mode"
done
python3 tests/sdk-cxx/boot.py "$guest" "$work/unwind" "$work/unwind.log"
```

Use uma inicialização por diagnóstico. A reprodução com arquivos antigos deve registrar a extensão de 768 bytes contra um objeto de 264. Compare o controle pthread bem-sucedido e o encerramento após o join. O critério positivo para unwind é `typed catch and RAII passed`. O status da shell do guest pode ocultar a falha de um comando. Confira as marcas do teste e o log de boot. O runner restaura o Startup-Sequence.

## Regressões com arquivos pareados

Com os fontes GCC 10.5.0 do SDK, compile o membro `libstdc++-v3/src/c++11/condition_variable.cc` com o mesmo sysroot, `-std=gnu++17 -O2 -Wa,-mrelax-relocations=no`. O hash do fonte usado é `f284c5a33f6047add38bc2e527e1e7ff44ef156a52f4535db70bfdf050f04cb7`. Atualize uma **cópia** de `$("$prefix-g++" -print-file-name=libstdc++.a)` com `"$prefix-ar" rcs <cópia> condition_variable.o`. Use `-B<diretório-da-cópia>/` na compilação do executável. A extensão de escrita deve ser 264 e o modo threads deve terminar com `destruction passed`.

Para o unwind, aplique o [patch de AROS](../../AI_context/evidence/sdk-cxx/gcc10-x86_64-dwarf-regsizes.patch) à árvore upstream e o hunk `libgcc/unwind-dw2.c` resultante ao fonte GCC 10.5.0. Seu SHA-256 original é `e5b73674a48894003880b751e22c378f6e49e740e7a20d0a81b74e2191929072`. Para o controle localizado, copie `libgcc/config/no-unwind.h` e `libgcc/gthr-single.h` para um diretório de configuração com os nomes `md-unwind-support.h` e `gthr-default.h`. Nesse diretório crie `tconfig.h` e `libgcc_tm.h` vazios. Compile `unwind-dw2.c` usando estas opções:

```sh
"$prefix-gcc" --sysroot="$guest/Developer" -O2 -fno-pic -fno-pie \
  -Wa,-mrelax-relocations=no -fexceptions -fasynchronous-unwind-tables \
  -DIN_GCC -DIN_LIBGCC2 -D__GCC_FLOAT_NOT_NEEDED -DUSED_FOR_TARGET -fbuilding-libgcc \
  -I"$config" -I"$("$prefix-gcc" -print-file-name=plugin)/include" \
  -I"$gcc_source/libgcc" -I"$gcc_source/include" -c "$gcc_source/libgcc/unwind-dw2.c" \
  -o "$work/unwind-dw2.o"
```

Substitua este membro em uma cópia de `$("$prefix-gcc" -print-file-name=libgcc.a)` com `"$prefix-ar" rcs` e use `-B<diretório-da-cópia>/` para linkar a prova, preservando o startup padrão. Os fontes GCC mantêm suas licenças originais e a GCC Runtime Library Exception. Os controles usam somente o SDK e seus arquivos de runtime.
