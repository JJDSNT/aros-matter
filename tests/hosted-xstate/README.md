# Controle de contexto XSAVE no hosted x86_64

`ymm-context.c` mantém uma sentinela em YMM15 durante uma troca de
tarefas. A tarefa concorrente escreve uma sentinela diferente e confirma
a execução via memória. O intervalo crítico não chama funções. O
controle Linux usa duas pthreads presas ao mesmo CPU. O controle AROS
usa dois processos Exec com mesma prioridade.

Compile no Linux com `cc -O2 -pthread ymm-context.c -o ymm-linux` e
execute `taskset -c CPU ymm-linux` em um CPU permitido. Compile para o
guest com `x86_64-aros-gcc -O2 ymm-context.c -o ymm-context`, usando o
conjunto central qualificado. Coloque o executável em `C:` e execute
`C:ymm-context` no Shell. O critério de aprovação é a saída
`lower_preserved=1 upper_preserved=1`. O programa imprime o resultado
mesmo em caso de corrupção, para facilitar a coleta no kernel anterior.

`signal-layout.c` é um controle separado da ABI Linux de sinais.
Compile com `cc -O2 -Wall -Wextra -Werror signal-layout.c -o signal-layout`.
Execute em um host Linux x86_64 com AVX e OSXSAVE. Ele observa o quadro
Linux com YMM15 vivo e sem chamadas entre a gravação e o sinal.
## Bancada da correção

Branch AROS `linux-x86_64-signal-xstate`, sobre o upstream
`4c877d05537cdaa6e67235884427b771916d8756`. Configure em um diretório
separado, com `--target=linux-x86_64 --disable-crosstools
--with-gcc-version=10.5.0 --with-aros-toolchain-install=CAMINHO_DO_PAR_CENTRAL`
e construa com `make -j8 kernel`. O alvo hosted usa GCC e binutils do
Linux para os objetos da imagem. Os executáveis de teste usam o GCC e
o SDK de aplicações do conjunto central.

Nesta distribuição, o caminho do linker em `env.h` gerado veio com um
espaço final. O ensaio removeu esse espaço dos dois arquivos gerados e
reconstruiu o collect-aros. Também explicitou
`-fno-stack-protector -fno-pie -fno-pic -no-pie` no wrapper GCC hosted
gerado e recompilou os objetos que já tinham introduzido canários ou GOT
pela configuração implícita do compilador. O módulo independente
`expansion.library` da imagem central foi reaproveitado na bancada
devido à referência ausente `__PROGRAM_ENTRIES__symbol_set_handler_missing`
no link limpo desse módulo. Esses ajustes ficam na bancada de
qualificação e fora do diff do kernel.

O ensaio final religou o alvo `kernel-link-unix` no makefile gerado em
`arch/all-unix/boot` com `NOSTARTUP_LDFLAGS="-nostartfiles -nostdc"`.
Isso selecionou o formatador estático de boot. Preserve os valores
de `TOP`, `SRCDIR`, `CURDIR` e da arquitetura da build ao repetir o
link. Substitua apenas `boot/linux/kernel` numa cópia gravável do
guest central e execute os controles. A qualificação de exceções
usou `signalexception.c` e `exceptioncontext.c` de
`developer/debug/test/exec/signalexception` na mesma revisão AROS,
além de `condition constructor`, `condition threads` e
`unwind-chain` do conjunto central de aplicações.


## Controle das condições de fallback

Execute `python3 tests/hosted-xstate/check-fallback.py CAMINHO_DO_CHECKOUT_AROS`
no Linux. O controle extrai a seleção e o parser da branch revisada do
PR #2659 e usa CPUID, XCR0 e quadros de sinal simulados. Verifica
capacidade legada para a folha ausente, XCR0 incompatível, tamanhos
inválidos e ausência de XSAVE. Também verifica um quadro XSAVE de
832 bytes e rejeita um trailer corrompido no modo estendido.
