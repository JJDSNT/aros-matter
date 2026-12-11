# linux-x86_64: preserve XSAVE state across hosted task switches

Linux supplies the interrupted x86_64 register state in its signal
frame. The hosted AROS scheduler copied only the 512-byte FXSAVE
region. With AVX enabled on the host, a task could resume with changed
upper YMM lanes even though its XMM lanes were restored.

Reserve space for the host's XSAVE capacity before creating the
bootstrap task. Probe the Linux signal-frame layout before normal guest
scheduling and validate subsequent frames against that layout. Save
and restore the task's register payload, preserving the live frame's
Linux-owned format metadata and trailer. Give new tasks an initial FP
state and retain the legacy path for hosts without extended state.
An incompatible frame causes an explicit failure instead of a partial
context restore.

## Validation scope

The independent reproducer and the executable results are tracked in
aros-matter ISSUE-0020. The boot fixture uses the rebuilt kernel over
the existing qualified hosted image. This is a targeted kernel overlay.
The build environment required adjustments to the generated host wrapper
and a static CRT at the final boot link. These are fixture details.

The submission targets Linux hosted x86_64. AVX-512, PKRU, AMX,
other architectures and a host exposing only legacy signal frames
still need separate coverage.

- Three cold boots preserved all 256 bits of YMM15 under forced task
  preemption. The old kernel lost the upper 128 bits in the same control.
- The upstream Exec signal exception checks reported zero failures,
  including the context test with 100 callbacks. The matched SDK
  pthread join/destruction and C++ unwind, rethrow and RAII probes passed.
- Both JVscribe PCM samples produced bit-identical native score arrays
  across the three boots with the original ONNX Runtime binary and
  automatic dispatch. The CTC lengths, frame decisions and transcripts
  agreed with the Linux reference.
