# Política de manutenção de toolchains e SDKs AROS

## Um conjunto ativo por arquitetura e target

A pasta dedicada é a fonte compartilhada de compiladores e SDKs para os projetos AROS. Na estação atual ela é `~/aros-sdk`. Cada target tem um `current` que aponta para seu conjunto ativo qualificado. Registre a revisão do AROS e da toolchain, as versões, os hashes, os comandos de construção, os caminhos efetivamente selecionados pelo driver e o resultado dos controles. Use o diretório da revisão para identificar cada build.

Acompanhe a master upstream. Prepare cada substituição com upstream confirmado e fontes verificadas. Qualifique no destino definitivo antes de promover, pois GCC, collect-aros e SDK podem conter caminhos absolutos. Para aplicações, teste compilação, link e execução no alvo, incluindo os contratos C++ disponíveis. Para builds que geram o próprio AROS, valide também a geração de headers e runtimes, a imagem resultante e a inicialização com o novo SDK. Qualifique esses usos separadamente mesmo quando compartilham binários. Os targets `amiga-m68k` e `emu68-m68k` têm critérios de execução diferentes.

## Migração e descarte

1. Levante consumidores, configurações geradas, symlinks, scripts e dependências do prefixo anterior.
2. Reconfigure cada consumidor que tenha substituto qualificado. Use as opções originais de configuração e o prefixo novo. Refaça a análise de dependências e os controles relevantes antes de retomar trabalho.
3. Atualize `current` após validação. Use o caminho versionado na configuração da build. Um refresh de headers deve ser acompanhado dos runtimes correspondentes.
4. Quando não houver consumidores ou dependências técnicas, remova as cópias substituídas e os intermediários regeneráveis. Preserve em Git as referências, receitas, hashes e evidências. Uma retenção temporária requer motivo verificável, como dependência ativa ou substituição ainda sem qualificação.

O perfil de aplicação hosted x86_64 está em `~/aros-sdk/hosted-x86_64/current`. O controle em [tests/sdk-cxx](../tests/sdk-cxx/) rejeita o par incompatível que motivou esta política. Os demais targets seguem o mesmo procedimento de promoção. [Inventário e estado da regularização](../AI_context/evidence/sdk-maintenance/README.md)
