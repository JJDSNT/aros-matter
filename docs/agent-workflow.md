# Fluxo de trabalho dos agentes (Claude e Codex)

Vale para todo agente (Claude, Codex) e para **todo trabalho de AROS nesta máquina**, não só para o aros-matter. Isso inclui a árvore do AROS e as worktrees (`~/AROS*`), as builds (`~/aros-build-*`), os pares centrais (`~/aros-sdk`), as imagens hosted e os repositórios ligados ao AROS: aros-midihub, aros-mcp, aros-websockets, aros-inference, aros-agents, aros-pestinha, aros-bluzing e os demais. As instruções globais dos agentes (`~/.claude/CLAUDE.md` e `~/.codex/AGENTS.md`) apontam para este documento, que fica versionado aqui junto com o registro. Objetivos: não refazer builds grandes sem necessidade e evitar que o trabalho de um agente contamine o do outro. Toolchain e SDK seguem a [política de toolchains](toolchain-policy.md).

## Registro de espaços de trabalho

[`AI_context/workspaces.md`](../AI_context/workspaces.md) lista cada worktree, build, imagem e recurso compartilhado do host, com o dono e o uso de cada um. **Consulte e atualize o registro antes de criar, trocar de branch, compilar, testar ou apagar.** Um diretório que não está no registro não tem dono conhecido: não o use e não o apague. Pergunte ao usuário.

## Regras de convivência

1. **Cada agente trabalha só nos próprios diretórios.** Nunca troque de branch numa worktree de outro agente nem rode `make` na build dele. O make aproveita um `.o` mais novo e pula o seu fonte: dois trabalhos se misturam sem nenhum aviso, como aconteceu em 2026-10-30, quando um `.o` do Codex entrou numa validação do Claude.
2. **O par central em `~/aros-sdk/<alvo>/<versão>` é somente leitura para todos.** Um par qualificado não muda mais. Um par novo ganha um diretório versionado novo, e `current` só muda depois da qualificação, com evidência no repositório.
3. **A imagem de referência (`<par>/guest/`) também é somente leitura.** Teste sempre sobre uma cópia, por exemplo com `tools/hosted-run.sh WORKDIR ...`, num `WORKDIR` próprio. O boot escreve no disco da imagem.
4. **As worktrees compartilham o `.git` de `~/AROS`.** Não apague branches, worktrees ou refs de outro agente e não rode `git worktree prune` nem `git gc --prune` sem conferir o registro. Os nomes de branch são livres, porque aparecem no upstream: o dono de cada branch fica no registro.
5. **Os recursos do host são exclusivos enquanto estão em uso.** Isso vale para as TAPs `aros0`/`aros1`, as portas fixas e o Xvfb com display fixo. Marque o recurso no registro antes de usá-lo e libere ao terminar.
6. **Diretórios novos levam o sufixo do agente:** `~/AROS-<nome>-claude`, `~/aros-build-<nome>-codex` etc. Os diretórios antigos sem sufixo valem pelo registro.

## Receita de build (por agente e por alvo)

- **Um par central qualificado por alvo**, conforme a política. Hosted x86_64, uso imagem: `~/aros-sdk/hosted-x86_64/2026-12-12-37ec9a91d0-image/` (`crosstools/`, e `guest/` depois de qualificado).
- **Uma worktree base e uma build base por agente e por alvo.** Configure a build com o par:

  ```
  <worktree>/configure --target=<alvo> --with-aros-toolchain=yes \
      --with-aros-toolchain-install=<par>/crosstools --disable-crosstools \
      --with-portssources=<cache de fontes>
  ```

  O toolchain nunca é recompilado numa build de trabalho.
- **Cada trabalho entra na worktree base como branch** (`git switch <branch>`). Compile só o alvo do módulo alterado (`make kernel-bluetooth`, `make workbench-devs-AHI-...`, o alvo do teste). O make é incremental e recompila só o que difere da branch anterior.
- **Branch criada sobre uma master antiga:** para testar, aplique os commits sobre a base atual numa branch temporária. Publique só os commits novos, sem rebase, a menos que haja conflito.
- **Teste:** use uma cópia de `guest/`, com os binários do módulo copiados por cima. Não gere uma imagem nova por PR.
- **Ao terminar:** volte a worktree base para a master. Atualizar a master é `git pull` + `make` incremental.
- **Worktree e build separadas só se justificam** para trabalho simultâneo no mesmo alvo pelo mesmo agente. Registre-as e apague-as quando o trabalho for mesclado.

## Ao concluir um trabalho

Guarde no aros-matter as evidências e o que for preciso para reproduzir o trabalho. Quando o PR for mesclado ou fechado, remova a branch local e os diretórios temporários do trabalho e atualize o registro. Plano de limpeza em andamento: [`AI_context/research/2026-12-12-disk-audit-lean-workflow.md`](../AI_context/research/2026-12-12-disk-audit-lean-workflow.md).
