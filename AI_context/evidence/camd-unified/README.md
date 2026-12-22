# CAMD 42.0, unificação de #1972 e #2101

A branch local `codex/camd-series-unified` em `748913c29b` reaplica os 31 commits na ordem original sobre `upstream/master` `4bdb4827f9`. O primeiro commit faz a única subida de versão, de 41.2 para 42.0. Todos os 38 vetores novos estão sob `.version 42` e os 36 vetores preexistentes mantêm as posições. O teste de driver residente e as notas das APIs também usam V42. Os heads originais dos PRs permanecem arquivados. A série foi publicada no #1972; o #2101 continua fechado.

Build no diretório base registrado do Codex para hosted x86_64 com o alvo `workbench-libs-camd` e o par `2026-12-12-37ec9a91d0-image`. Os testes rodaram em overlay da imagem do par, com somente `camd.library` substituída e os executáveis de teste instalados.

- [Versão, relógio, cluster watch e snapshot](camdversion.txt) com [código](camdversion.c).
- [Ciclo de vida do driver residente](camdmemorydriver.txt) com o teste `developer/debug/test/misc/camdmemorydriver.c` da série.
- [UMP nativo por driver residente](camdump.txt) com o probe de aros-midihub, compilado para abrir CAMD 42.0.
- Precodacy contra o master atual produziu a mesma saída da série arquivada contra a sua base original, byte a byte. A comparação confirma que a consolidação não introduziu achados nesse relatório. A série original já continha avisos de cppcheck e flawfinder.
