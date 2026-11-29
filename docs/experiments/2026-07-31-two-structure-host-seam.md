# Minimum two-Structure host seam — 2026-07-31

**Status:** Host seam passed; allocator, Performance publication, firmware,
and hardware integration not run

## Question

Can a host-only, fixed-capacity seam give PhaseFold and the modal-body alpha a
stable `StructureId`, typed one-Layer Program payload, precomputed note-start
payload, and zero-boundary incompatible replacement without changing either
DSP topology, rendering two Structures concurrently in one slot, or exceeding
a bounded resident-state ceiling?

This asks only whether two concrete Structures can establish the minimum type
and lifecycle boundary. It does not integrate Machine 2 into the production
`Engine`, build a unified firmware image, close the boot-layout decision,
adopt the experimental Machine 2 allocator or controls, add modulation or
Performance publication, or name Machine 2. `StrikeGrid` remains an
unreviewed naming idea rather than an identifier in this change.

## Authority and identity

- Source parent: `e289a9c5d33cd70ba76699e70cdfde60eaac4fdd`
- Branch: local `main`, tracking `origin/main`
- Worktree: contains the active boot-layout and standalone Machine 2 alpha
  work recorded in `HANDOFF.md`; preserve those edits and add only this seam
  as another uncommitted logical slice
- libDaisy: pinned `v8.1.0` commit
  `9498417add4a4c76bc10737d5e9f43750a4da639`
- TinyUSB: pinned `0.21.0` commit
  `dae3f9a366bfcddbf9dcf1b48d7500286a849539`
- Host compiler: Apple clang 21.0.0 on arm64 Darwin 25.5.0
- Language boundary: portable C++14
- Sample rate: 48 kHz
- Existing PhaseFold and modal-body DSP files are fixed controls; their sample
  algorithms and parameter ranges do not change in this experiment
- Seed 1 and Seed 2 remain normal and untouched; no DFU, flash, reset, capture,
  or hardware claim belongs to this host-only slice

## Candidate representation

The first candidate uses explicit resident storage rather than a manual C++14
union:

- `StructureId` has stable explicit values for PhaseFold and Modal Body;
- `PhaseFoldProgram` and `ModalBodyProgram` retain separate typed parameter
  payloads;
- one fixed `Program` contains the active tag and resident typed payloads;
- `PreparedVoiceStart` contains the active tag plus fixed resident prepared
  start payloads for both concrete Structures;
- `PrepareVoiceStart` validates the tag and performs all note-, velocity-,
  bend-, and parameter-dependent derivation before sample processing;
- one prototype two-Structure slot owns one initialized `PhaseFoldVoice`, one
  `ModalBodyVoice`, one bounded pending start, and a tag selecting exactly one
  renderer; and
- only the selected voice is processed for a sample. An incompatible change
  fades the old selected voice to true zero over 48 samples, stops it, then
  starts and fades in the pending selected voice. It never renders both in one
  sample and never creates a temporary ninth voice.

Resident storage is a hypothesis, not an accepted memory strategy. It is
chosen first because every object has ordinary lifetime and alignment under
C++14. A tagged union or other representation remains a later comparison if
the measured fixed cost is unjustified.

## Lifecycle contract under test

- A fresh inactive slot starts the selected Structure immediately.
- A same-Part PhaseFold-to-PhaseFold note reuses the accepted compatible
  retarget path and preserves evolving PhaseFold state.
- Cross-Part PhaseFold replacement, every cross-Structure replacement, and
  replacement of an active modal body are incompatible zero-boundary changes.
- PhaseFold note-off enters its existing release; modal-body note-off leaves
  the struck body's natural tail unchanged.
- A Program selection changes future note starts only. Existing voices and
  tails retain their selected Structure and immutable prepared state.
- A PhaseFold note-off received while that Structure is pending cancels the
  pending gated start. A modal-body note-off does not cancel a pending strike,
  matching the alpha's duration-independent excitation.
- Reset or panic stops both resident voices and clears any pending start.
- Invalid `StructureId` values are rejected before any slot mutation.

This prototype does not select among eight slots or redefine allocator
fairness. It exercises the per-slot seam beneath the accepted allocator so
allocator integration can remain a separate decision after the boot-layout
gate.

## Controlled fixtures

Add one host test executable that directly compares the seam with each
concrete voice and runs:

1. stable ID and invalid-tag validation;
2. exact fresh PhaseFold output against a direct `PhaseFoldVoice` control;
3. exact fresh modal-body output against a direct `ModalBodyVoice` control;
4. exact same-Part PhaseFold retarget output against its direct control;
5. PhaseFold-to-modal and modal-to-PhaseFold 48-sample replacements, requiring
   the old source alone during fade-out, an exact zero boundary, and the new
   source alone during fade-in;
6. same-Part modal replacement through the incompatible path;
7. PhaseFold and modal note-off semantics, pending-start cancellation, and
   reset during transition;
8. rejection of an invalid tag without mutation of an already active voice;
9. a changed Program snapshot leaving an existing tail bit-exact until the
   next note start;
10. deterministic repeat under a fixed alternating-Structure event sequence;
    and
11. finite output under legal parameter corners and notes.

The test reports `sizeof(Program)`, `sizeof(PreparedVoiceStart)`, and the
prototype slot size. The predeclared ceilings are:

- `Program <= 128` bytes;
- `PreparedVoiceStart <= 384` bytes;
- prototype slot `<= 1,536` bytes; and
- eight such resident slots `<= 12,288` bytes before allocator/Part state.

These are screening ceilings, not accepted final memory budgets.

## Results

### Observed implementation

The host-only candidate adds:

- `firmware/src/engine/structure_program.hpp` for the stable IDs, separate
  typed Program payloads, fixed resident Program, fixed resident prepared
  note-start payload, tag validation, and preparation boundary; and
- `firmware/src/engine/two_structure_voice.hpp` for the resident concrete
  voices, selected render dispatch, compatible PhaseFold retarget, modal
  natural-tail semantics, and 48-sample incompatible replacement.

The source audit finds no allocation, deallocation, I/O, lock, exception,
recursion, virtual dispatch, graph traversal, or input-bounded loop in the
seam. `Process` dispatches one selected concrete voice. The fade-out boundary
commits the already prepared pending payload in place; it does not copy the
full 292-byte prepared object, compute coefficients, or render the incoming
voice in the same sample.

The measured resident sizes under Apple clang 21.0.0 are:

| Type | Measured | Predeclared ceiling | Disposition |
| --- | ---: | ---: | --- |
| `Program` | 100 bytes | 128 bytes | Passed |
| `PreparedVoiceStart` | 292 bytes | 384 bytes | Passed |
| `TwoStructureVoice` | 1,016 bytes | 1,536 bytes | Passed |
| Eight resident voices | 8,128 bytes | 12,288 bytes | Passed |

This supports retaining resident storage for the next host experiment. It
does not establish the final embedded slot or whole-engine memory budget.

### Host controls and regressions

`two_structure_seam_tests` passes all predeclared fixtures. Fresh PhaseFold
and Modal Body samples are bit-exact to direct concrete-voice controls.
Same-Part PhaseFold retarget remains bit-exact and does not enter a transition.
PhaseFold-to-modal, modal-to-PhaseFold, and active modal-to-modal replacement
render only the old source during fade-out, reach exact stereo zero at sample
48, and render only the new source during fade-in. Invalid tags leave inactive
and active slots unchanged. Program selection does not mutate an existing
tail before the next note start. The alternating event sequence repeats bit
exactly, and all four legal-corner fixtures remain finite.

The release build passes all six CTest targets, including the unchanged
PhaseFold engine, Machine 2 reference, standalone Machine 2 engine,
control-trajectory, and callback-setup controls. The existing `dsp_probe`
completes successfully. The full ASan/UBSan CTest run records six of six
passed tests; the final expanded seam executable also passes directly under
ASan/UBSan after the invalid-active-tag and future-note-only fixtures were
added.

### Firmware isolation control

Repository reachability inspection finds the new headers included only by
`tests/two_structure_seam_tests.cpp`. They are absent from production Engine,
backend, descriptor, and firmware target sources. Non-flashing rebuilds pass:

- direct USB: 110,900 bytes, SHA-256
  `89dfd735b1df30bf0c52bf786e0e5316c1d95ced9054b3e47858fcc40bd8ff81`;
- direct analog: 124,820 bytes, SHA-256
  `9940cc0a4e299ec62024ed0c303478f90e3f88de43ae30ca1e112ccef5c458bd`;
  and
- standalone Machine 2 `BOOT_SRAM`: 83,516 bytes, exact unchanged BIN
  SHA-256
  `4c2fe60b152086ddfb3630b2e2a6fc271835b82eb05cdff63e7e1a44e98cd0d2`,
  ELF SHA-256
  `08016add16d049f616a0321205ed26761c7b9ab7ed0f9c3ea92a7868b218a5e0`,
  and normalized map SHA-256
  `e8a5e53a19309630754764459793a67e39cd07555e17a697d842ae1d289aa3a0`.
  The earlier raw map hash was later shown to contain volatile LTO paths.

The Machine 2 layout verifier again passes at QSPI storage origin
`0x90040000`, SRAM vector `0x24000000`, and text `0x24000298`. No firmware was
flashed and neither connected Seed changed state.

## Gates

| Gate | Pass rule | Final disposition |
| --- | --- | --- |
| Scope | No production Engine, backend, firmware build source, descriptor, or device state changes | **Passed** |
| Identity | Two explicit stable IDs; invalid values rejected without state mutation | **Passed** |
| Typed Program | Separate PhaseFold and Modal Body parameter types; no generic float bag or unbounded payload | **Passed** |
| Preparation boundary | Modal trigonometric/exponential preparation and all Program validation occur outside `Process` | **Passed** |
| Fixed execution | One selected concrete voice processes per sample; no allocation, I/O, lock, exception, graph traversal, unbounded loop, or concurrent replacement render | **Passed** |
| Fresh parity | Each Structure's fresh seam output is bit-exact to its direct concrete-voice control | **Passed** |
| Compatible parity | Same-Part PhaseFold retarget is bit-exact to the accepted direct retarget control | **Passed** |
| Incompatible boundary | Old voice alone fades to exact zero in 48 samples; new voice starts afterward and fades in alone | **Passed** |
| Lifecycle | PhaseFold release, modal natural tail, pending cancellation, reset, and future-note-only Program selection match the declared contract | **Passed** |
| Numeric | All named fixtures remain finite and deterministic | **Passed** |
| Storage | Every reported type stays within its predeclared ceiling and uses ordinary C++14 object lifetime | **Passed** |
| Host verification | Release and ASan/UBSan tests pass; existing PhaseFold and Machine 2 suites remain green; `dsp_probe` remains green | **Passed** |
| Provenance | Only existing independently derived Variasynth code is composed; no new external source, dependency, preset, name, or presentation is imported | **Passed** |

## Disposition

**Observed:** The minimum typed host seam passes its exact output, lifecycle,
numeric, storage, sanitizer, and isolation controls.

**Inference:** Two concrete Structures are sufficient to define the first
fixed Program and per-slot replacement boundary without a generic graph or
manual tagged union. Resident storage is viable for continued host work under
the measured screen.

**Unresolved:** The seam is not connected to the accepted four-Part allocator,
does not publish a four-Part Performance, has no continuous typed control or
pitch-bend update path, and has no embedded mixed-Structure size, callback,
headroom, or capture evidence. Modal note-dependent preparation ownership for
the future analog callback also remains an integration question even though
it is explicitly outside `Process` here.

**Decision:** Accept the host-only type and lifecycle prototype as the minimum
two-Structure seam. Keep the production `Engine` and both firmware images
unchanged. The next smallest slice is a host-only four-Part/eight-slot routing
harness that composes this seam with the accepted allocator policy and rejects
invalid Program snapshots before note dispatch. Do not begin embedded
integration until the full boot-layout gate permits it.

## Stop and pivot rules

Reject this representation if it changes a concrete Structure's direct output,
requires both Structures to render during replacement, hides note-dependent
modal preparation inside `Process`, violates a lifecycle fixture, introduces
undefined union or object-lifetime behavior, exceeds a storage ceiling, or
regresses an existing test or sanitizer.

If only resident storage exceeds its ceiling, preserve the type and lifecycle
contract and predeclare a separately measured tagged-storage candidate. Do not
weaken the zero-boundary rule, remove one of eight future slots, change the
global sample rate or clock, or integrate the prototype into firmware to rescue
the host seam.

## Planned verification

```sh
make test
build/host/dsp_probe
cmake -S . -B build/host-sanitize \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"
cmake --build build/host-sanitize --parallel
ASAN_OPTIONS=detect_leaks=0 \
  ctest --test-dir build/host-sanitize --output-on-failure
git diff --check
```

Ordinary firmware builds will be rerun only as a non-regression check if a
shared header becomes reachable from them. No unified Machine 2 firmware or
hardware run is authorized by this experiment.
