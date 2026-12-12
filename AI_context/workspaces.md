# Registro de espaços de trabalho

Registro **de toda a máquina**, para todos os repositórios e diretórios do AROS, não só o aros-matter. Regras: [docs/agent-workflow.md](../docs/agent-workflow.md). Atualize este registro **antes** de criar, trocar de branch, compilar, testar ou apagar. Dono: `claude`, `codex` ou `usuário`. Um diretório fora desta lista não tem dono conhecido: não use nem apague sem perguntar ao usuário.

Atualizado: 2026-12-12 (Claude).

## Pares centrais (somente leitura depois de qualificados)

| Caminho | Uso | Estado |
|---|---|---|
| `~/aros-sdk/hosted-x86_64/2026-12-10-gcc10.5` (`current`) | aplicações hosted x86_64 | qualificado |
| `~/aros-sdk/hosted-x86_64/2026-12-12-37ec9a91d0-image` | imagem hosted x86_64, toolchain da HEAD `37ec9a91d0` | em geração pelo Claude, ainda não qualificado |

## Worktrees e builds base

| Dono | Alvo | Worktree | Build | Branch agora | Observação |
|---|---|---|---|---|---|
| claude | linux-x86_64 | `~/AROS-sdk-37ec9a9` | `~/aros-build-sdk-37ec9a9` | detached `37ec9a91d0` | gera o par de imagem; depois vira a base de trabalho do Claude |

## Worktrees e builds temporárias

| Dono | Caminho | Trabalho | Remover quando |
|---|---|---|---|
| claude | `~/AROS-btname` (branch `bluetooth-hostname-name`) | nome Bluetooth (B93–B96) | a branch passar para a worktree base |
| codex | `~/AROS-*-codex`, `~/aros-build-*-codex` (e os symlinks `*-cache-*`) | mDNS/DNS-SD, UDP6 | o Codex ou o usuário decidir |

## Recursos do host em uso

| Recurso | Dono | Desde | Para quê |
|---|---|---|---|
| (nenhum) | | | |

## Ainda sem classificação

Os demais `~/AROS-*`, `~/aros-build-*` e prefixos antigos serão classificados pela auditoria em [research/2026-12-12-disk-audit-lean-workflow.md](research/2026-12-12-disk-audit-lean-workflow.md). Até lá, não use nem apague esses diretórios.
