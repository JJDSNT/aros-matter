# C++ executables: COMDAT sections and LoadSeg time

2026-12-13. Found in aros-inference while measuring conversational latency;
registered here as an opportunity across AROS. Nothing is scheduled; it
does not interrupt the current roadmap.

## Finding

AROS executables, libraries and devices are relocatable ELF (`ld -r`),
and LoadSeg allocates and relocates each loadable section. A C++ program
keeps one COMDAT group section per inline function, template
instantiation and similar. The aros-inference feature helper `stt-fbank`
(kaldi-native-fbank, C++17, 4.4 MB, hosted x86_64, reference pair
`2026-12-12-37ec9a91d0-image`, GCC 10.5.0, binutils 2.32) had 10,509
sections and 45,877 relocations. LoadSeg took 0.71 to 0.97 s for a
program that then ran for 0.01 s.

Relinking with `-Wl,--force-group-allocation` (GNU ld 2.30 and later)
places group members in ordinary output sections, as a final link would:

| Binary | Sections | Relocations | LoadSeg | Run | Features SHA-256 |
|---|---:|---:|---:|---:|---|
| as built | 10,509 | 45,877 | 0.710 / 0.750 s | 0.015 / 0.010 s | `a7008435…` |
| `--force-group-allocation` | 856 | 45,877 | 0.005 / 0.010 s | 0.035 / 0.213 s | `a7008435…` (identical) |

Two runs of each, alternating, in one hosted guest; the second run of the
merged binary includes a slower file write. Raw lines, the timing probe
(`loadtime.c`) and the output hashes: [evidence](../evidence/loadseg-comdat/).
The relocation count is unchanged: the cost is per section, not per
relocation.

Other C++ binaries carry the same pattern. The aros-inference
`inference.library` with llama.cpp and ONNX Runtime has 43,580 sections,
13,304 of them groups, paid once per OpenLibrary (not yet measured).
Any AROS C++ program, library or device built by the same toolchain
should be checked, including aros-matter's own C++ components.

## Two separate opportunities

### Toolchain and link options

Merge groups at link time: `--force-group-allocation` in the final
`ld -r`, per program or in `collect-aros` / the SDK wrappers for every
C++ link.

- Gain: fewer sections, faster loads, less memory per segment.
- Compatibility to check: COMDAT deduplication happens when the groups
  are merged, so duplicate inline definitions across objects must still
  resolve to one; exception tables (`.eh_frame`, `.gcc_except_table`)
  and their registration (`__register_frame_info`) must keep working,
  including in libraries; static constructors and destructors
  (`.ctors`/`.init_array`) must keep their order; debugging (symbols,
  addr2line, the debugger's view of sections) must still work;
  `-ffunction-sections`/`--gc-sections` users may see a different
  layout. Qualify with C++ exception, constructor-order and thread checks
  (the `sdk-cxx` controls here) and with bit-identical outputs.
- Scope: an SDK pair change, so a candidate pair under the aros-sdk
  policy, not a silent change to `current`.

### The ELF loader

Make LoadSeg cheaper per section: the cost suggests per-section
allocation, lookup or relocation passes that grow worse than linearly.

- Investigate in `rom/dos` / the ELF loader: how sections are allocated
  (one AllocMem each?), how relocation targets are found (linear search
  over sections per relocation would explain the time), and whether
  sections could be grouped into fewer allocations at load time.
- Gain: every existing binary loads faster, without rebuilding.
- Compatibility to check: seglist layout that programs or debuggers
  inspect, `UnLoadSeg` symmetry, overlay and hunk paths, memory
  attributes per section (code vs data, MEMF flags), alignment, and
  m68k and other targets that share the loader.
- Scope: an upstream AROS change, with its own evidence and review.

The two are independent: the toolchain fix helps new builds now; a
loader fix helps all binaries, old and new.
