# Development instructions

AROS toolchains, SDKs and working rules live in the central, project-agnostic folder `~/aros-sdk` (a git repository of its own). Follow its policy (`~/aros-sdk/POLICY.md`: select the qualified central installation for the architecture, target and build use) and workflow (`~/aros-sdk/WORKFLOW.md`). Claude and Codex both work on this machine: before creating, switching, building in, testing with or deleting any AROS worktree, build directory, image or shared host resource (TAP interfaces, fixed ports), read and update the registry `~/aros-sdk/WORKSPACES.md`. Work only in directories your agent owns; never switch branches or run make in another agent's tree. Central pairs and reference images are read-only. Build incrementally: one base worktree and build per agent and target, a branch per task, only the changed module's targets, tests on a copy of the reference image.

This repository's own operational tracker is `AI_context/` (start at `AI_context/current_state.md`).

## Endianness independence (required)

Follow the [shared endianness policy](https://github.com/JJDSNT/aros-sdk/blob/main/POLICY.md#7-endianness-independence). Design portable code for both little-endian and big-endian targets; never implicitly depend on host byte order. Use explicit format/protocol conversions at binary boundaries, preserving existing native ABI semantics. Do not infer big-endian runtime qualification from cross-compilation or host tests.

Priority retrospective audit: record a dedicated open work item in the existing tracker and integrate audit findings into the current development cycle without changing existing Express acceptance or reopening qualified milestones.

Audit focus: connectedhomeip platform configuration and endian detection, TLV encoding, IPv6/UDP packet fields, commissioning and secure-session binary data, persistent fabric/credential storage and crypto dependencies. Record exact revisions, configurations, findings, corrective actions, byte-vector/interoperability tests and actual LE/BE qualification or blockers. Preserve approved priorities and Express scope.
