# azure: invalidate cached toolchains when target SDK headers change

Target C++ runtime archives embed structures from the target SDK. Changes in public Exec, pthread and architecture headers can alter those layouts without changing the existing toolchain cache inputs. Include these SDK inputs and configuration sources in the Azure cache key.

The x86_64 spinlock layout change in b2b5f84417 provides a concrete example. On hosted x86_64, a cached-layout GCC 10.5 libstdc++ constructor wrote 768 bytes into an object whose current SDK headers reserve 264 bytes. Rebuilding the condition-variable object with those headers made the out-of-bounds writes disappear and the standalone wait, notify, join and destruction test pass.

The pipeline YAML parses and the new key covers the files changed by b2b5f84417. Azure pipeline execution is pending. This change leaves the spinlock and pthread layouts intact.

Historical submission. The maintainer closed this PR after confirming the bench used locally built SDKs and an outdated local toolchain. The Azure experiment was independent of the observed failure. [Incident record](../../issues/ISSUE-0018.md)

Submitted as [AROS PR #2633](https://github.com/aros-development-team/AROS/pull/2633). [Local regression matrix](cache-fingerprints.txt) · [Archive provenance](cache-provenance.txt)

The owner confirmed that the affected SDK came from local builds and closed this PR. The cache proposal is historical and outside the current qualification.
