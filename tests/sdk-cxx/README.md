# Reproduções independentes de C++ no SDK AROS

Os dois executáveis usam a CRT padrão. A única dependência extra do teste de condition variable é a libpthread. O teste de unwind também pode ser compilado em Linux como controle funcional.

## Checagem do par antes de um build hosted

Mantenha um par validado por alvo e revisão, com o compilador, as bibliotecas de runtime e o SDK `Developer` da imagem identificados em conjunto. Use caminhos explícitos na configuração de builds novos. Revalide se trocar a imagem, o SDK, o compilador ou os arquivos de runtime. Mantenha as versões antigas disponíveis para reproduzir builds já qualificados.

```sh
python3 tests/sdk-cxx/check-pair.py /path/to/x86_64-aros-g++ \
  /path/to/writable/AROS /path/to/evidence
```

A checagem falha se houver escrita além do objeto C++, falha após join ou falha no unwind entre funções. Ela só grava `qualified-pair.json` após as três etapas passarem. Esse arquivo registra caminhos e SHA-256 dos artefatos selecionados. Use o mesmo executável e o mesmo `Developer` ao compilar a aplicação. Um sysroot selecionado corretamente pode coexistir com arquivos de runtime antigos no prefixo do compilador.

Na bancada, o par antigo falhou no primeiro controle, com escrita de 768 bytes para um objeto de 264. O par recompilado passou todos os controles. [Evidência da qualificação](../../AI_context/evidence/sdk-cxx/fresh-toolchain.txt)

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

## Reconstrução atual

O candidato histórico de unwind foi retirado. Nos fontes GNU GCC 10.5.0, a inicialização já é incondicional. A master AROS removeu o patch que introduzia a condição. Use o script abaixo para reproduzir o build limpo e instalar o compilador C/C++, a libgcc e a libstdc++ em um prefixo novo.

```sh
sh tests/sdk-cxx/rebuild-gcc.sh /path/to/AROS /path/to/gcc-10.5.0.tar.xz \
  "$guest/Developer" /path/to/bootstrap-crosstools /path/to/new-work-dir
prefix=/path/to/new-work-dir/install/bin/x86_64-aros
"$prefix-g++" -print-file-name=libgcc.a
"$prefix-g++" -print-file-name=libstdc++.a
```

Forneça os binutils x86_64-aros, collect-aros e as dependências host GMP, MPFR, MPC e ISL no prefixo de bootstrap. Essas ferramentas permitem compilar a nova toolchain e o script gera os seus próprios runtimes de destino. Os fontes GCC e os runtimes mantêm as respectivas licenças e a GCC Runtime Library Exception. [Distribuição GNU GCC 10.5.0](https://ftp.gnu.org/gnu/gcc/gcc-10.5.0/)

Na qualificação, GNU Binutils 2.32 também foi recompilado com o diff fixado do AROS e as opções `--target=x86_64-aros --with-sysroot=<Developer> --disable-werror --disable-nls --enable-separate-code=no`. O collect-aros da mesma revisão foi compilado no host em modo `_CROSS_`, com `env.h` apontando para os novos executáveis de Binutils e com `AROS_LIB=<Developer>/lib`. Os links de teste usaram essas ferramentas recompiladas. [Distribuição GNU Binutils 2.32](https://ftp.gnu.org/gnu/binutils/) · [Hashes e resultados](../../AI_context/evidence/sdk-cxx/fresh-toolchain.txt)

Repita os controles com o prefixo recém-gerado e compile `unwind-chain.cpp` da mesma forma que `unwind.cpp`. A marca positiva é `cross-function unwind, rethrow and RAII passed`, com valor 17 e ordem `LMCR`. Os executáveis usam o caminho normal de link do driver.
