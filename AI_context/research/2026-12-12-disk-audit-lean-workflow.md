# Auditoria do disco e fluxo econômico de contribuição

Registrado em 2026-12-12. Plano aprovado pelo usuário. **Começa depois que o PR da correção do nome Bluetooth (B93–B96, branch `bluetooth-hostname-name`) estiver aberto.**

## Situação em 2026-12-12

- Cerca de 50 worktrees `~/AROS-*`, cerca de 45 builds `~/aros-build-*` e vários prefixos de toolchain antigos.
- Muitos são de PRs já mesclados: B30, B46, B61, B79, B80, B81, pr2218, pr2258 e outros.
- Disco: 595 GB usados (63%).

## Fase 1: auditoria (só leitura)

Para cada worktree, build e prefixo, gerar uma tabela com:

- tamanho;
- branch e base;
- estado do PR no GitHub (aberto, mesclado ou fechado);
- commits exclusivos (`git cherry` contra a upstream, os refs `archive/*` do fork e os bundles locais);
- consumidores: builds que usam o diretório como prefixo ou fonte (ver [inventário](../evidence/sdk-maintenance/README.md) e `hosted-config-audit.tsv`).

## Critérios para apagar

1. A branch foi mesclada na upstream ou o PR está fechado. Nenhum commit exclusivo se perde: ou está mesclado, ou está preservado em `archive/*` ou em um bundle.
2. As evidências do trabalho já estão no aros-matter.
3. Nenhuma build usa o diretório como prefixo ou fonte. Um prefixo só sai depois que seus consumidores migrarem para o par central qualificado (política (`~/aros-sdk/POLICY.md`)).
4. Pastas `*-codex` pertencem ao trabalho paralelo do Codex e só saem com confirmação específica.
5. **A lista final, com os tamanhos, é mostrada ao usuário antes de qualquer remoção.**

## Fase 2: fluxo econômico

- **Um toolchain central por alvo.** É o par qualificado em `~/aros-sdk/<alvo>/current`. Nenhuma build volta a compilar o GCC: as builds usam `--with-aros-toolchain=yes --with-aros-toolchain-install=<par> --disable-crosstools`.
- **Uma build base por alvo, na HEAD da master.** Ela é atualizada de forma incremental (`git pull` + `make`), em vez de uma build completa por PR.
- **Por PR, só o módulo alterado.** O PR usa uma worktree, que compartilha o `.git`, e uma build que compila apenas o alvo do módulo (por exemplo `make kernel-bluetooth`). Para testar, os binários alterados são aplicados sobre uma cópia da imagem base, como o `tools/hosted-run.sh` já faz com `AROS_AROSTCP`.
- **Limpeza no merge.** Quando o PR é mesclado, a worktree e a build dele saem. As evidências ficam no aros-matter.

A memória [worktree-init-submodules] continua valendo: uma worktree nova precisa de `git submodule update --init --recursive`.

Pendências a decidir na fase 2:

- um script para aplicar binários sobre a imagem base;
- como cada PR registra quais alvos precisa compilar;
- se o ccache ajuda nas builds base.

## Modelo adotado (2026-12-12, a ordem dos itens é livre)

O usuário liberou a ordem dos itens, desde que se evitem rebuilds grandes. Daí este modelo para o hosted x86_64:

- **Par central:** `~/aros-sdk/hosted-x86_64/2026-12-12-37ec9a91d0-image/` guarda `crosstools/` (o toolchain) e `guest/`, a cópia da imagem limpa já qualificada, com Developer. A `guest/` é a imagem de referência ("antes") dos testes e não muda mais.
- **Uma worktree base e uma build base:** a worktree é `~/AROS-sdk-37ec9a9` e a build é `~/aros-build-sdk-37ec9a9`. Cada trabalho entra nessa worktree como branch (`git switch`) e compila só o alvo do módulo (`make kernel-bluetooth`, `make workbench-devs-AHI…`). O make é incremental: recompila só o que mudou em relação à última branch.
- **Branch com base antiga (ex.: #2665):** para testar, os commits do PR são aplicados sobre a base em uma branch temporária, o que dá um rebuild mínimo. A branch publicada só recebe o commit novo, sem rebase, salvo conflito (rebase-only-when-needed).
- **Teste:** os binários do módulo são aplicados sobre uma cópia de `guest/`. Falta escrever o script que faz isso (pendência da fase 2).
- **Fim do trabalho:** a worktree base volta à master, e a próxima atualização da master é um `git pull` + `make` incremental.
- Worktrees separadas só para trabalho paralelo de verdade, como o do Codex.

## Depois da limpeza (fila combinada em 2026-12-12)

Estes dois itens já usam o fluxo novo: o par central, a build base e uma build só do módulo.

1. [#2665](https://github.com/aros-development-team/AROS/pull/2665) (AHI ALSA: guard the output volume scale, `workbench/devs/AHI/Drivers/Alsa/alsa-main.c`). O Kal pediu mudanças em 2026-12-12 13:22, em comentário e não em review formal:
   - escalar contra a faixa inteira, `(val - al_MinVolume) * 0x20 / (al_MaxVolume - al_MinVolume)`;
   - trocar a guarda por `al_MaxVolume > al_MinVolume`, porque a atual `> 0` recusa faixas válidas com máximo ≤ 0 e aceita faixas que não começam em 0.

   O `ALSA_MixerInit()` já preenche `al_MinVolume`, que hoje não é usado. Ao corrigir, vale também:
   - limitar o valor lido a [min, max] antes de escalar;
   - alinhar a mesma conta no setter comentado de `AHIC_OutputVolume`, que também ignora o mínimo;
   - reproduzir o caso literal do Kal, uma faixa que não começa em 0, antes de responder (memória review-exact-case-clean-build).
2. [#2451](https://github.com/aros-development-team/AROS/pull/2451) (cunit-net-timers, `review/arostcp-timers-test`): rebase. O GitHub o marca como CONFLICTING em 2026-12-12, então o rebase é necessário (memória rebase-only-when-needed).

## Resultado da fase 1 (2026-12-12)

O inventário completo está em [evidence/disk-audit/2026-12-12-inventory.tsv](../evidence/disk-audit/2026-12-12-inventory.tsv): 102 diretórios, 328 GB. Todas as 38 worktrees de G1/G2 são worktrees de `~/AROS`, e remover uma worktree não apaga a branch, que continua no `.git` compartilhado. Nenhuma tem mudança não commitada. Única HEAD destacada com commits próprios: `AROS-hist` (4), que recebe o ref `archive/aros-hist-2026-12-12` antes de sair.

| Grupo | GB | Proposta |
|---|---:|---|
| G1: PR mesclado ou fechado (14 worktrees, 17 builds, `AROS-tw13.local`) | 74.8 | remover; as branches ficam |
| G2: branches de PR aberto, frente ativa ou local (24 worktrees, 11 builds) | 61.5 | remover worktree e build; branches ficam; cada trabalho volta pela worktree base |
| G3: prefixos e SDKs que a migração m68k/aarch64 ainda usa | 26.1 | manter até qualificar esses pares |
| G4: Codex (16) | 42.8 | perguntar ao usuário |
| G5: `~/AROS` (31 arquivos alterados), `AROS-camd43-fb`/`-ump` (alterados), a base atual | 28.8 | manter |
| G6: `aros-midihub` (70 GB em `build/`, 153 cópias de imagem de reviews, git-ignored; 7 GB do prefixo antigo `build-aros-linux`), `aros-b90-variants` (8.7, B90 #2437 aberto), `aros-images`, `arosbin`, `aros-local` | 94.4 | perguntar ao usuário |

O cache de fontes dos ports (1,1 GB, em `aros-build-ipv6-hosted-claude/bin/Sources`, citado por 24 configurações) vai para `~/aros-sdk/ports-sources`, fora do git, antes de G1. A build base é reapontada ali preservando o mtime de `config/make.cfg`, para não disparar rebuild.

### G1 executado (2026-12-12)

Foram liberados 77 GB (de 351 para 428 GB livres). O cache dos ports foi unificado em `~/aros-sdk/ports-sources`, e os dois caminhos antigos viraram links. Pendência: 37 scripts em `tests/` e `tools/` têm como imagem padrão `~/aros-build-ipv6-hosted-claude/bin/linux-x86_64/AROS`, que não existe mais. Passe `--image` (ou `AROS_HOSTED_IMAGE`) até que esses padrões sejam trocados pela imagem montada sobre a referência.

### Preservados por decisão do usuário (2026-12-12)

Ficam fora do G2 e de qualquer remoção até nova decisão:
- `~/AROS-b32`, onde está a branch do #2451.
- O ambiente da investigação do B3: a base `~/AROS-sdk-37ec9a9` e `~/aros-build-sdk-37ec9a9`, a imagem de referência `current-image` e o material local `local/b3/`, ignorado pelo git.
