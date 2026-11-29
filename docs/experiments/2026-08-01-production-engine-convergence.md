# Production-engine convergence — 2026-08-01

**Status:** passed; host/static convergence accepted; hardware untouched and
product image not yet accepted on Seed 1

## Question

Can the accepted four-Machine catalog become Variasynth's only production
engine while PhaseFold and the PhaseFold-only production implementation leave
the source tree, without weakening the accepted four-Part, eight-slot,
publication, callback, diagnostic, storage, lifecycle, determinism, or
real-time contracts?

This experiment implements D-033 and the sequencing declared in `HANDOFF.md`.
It does not accept a firmware image on hardware. A Seed 1 write remains behind
a separate later predeclaration after every host and static gate below passes.

## Entry identity

- Source base: `d0fdabf` (`docs: hand off four-Machine convergence`).
- Branch: `main`, synchronized with `origin/main` at entry.
- Submodules:
  - libDaisy `9498417add4a4c76bc10737d5e9f43750a4da639`; and
  - TinyUSB `dae3f9a366bfcddbf9dcf1b48d7500286a849539`.
- Entry host control: Release suite passes 10/10 at `d0fdabf`.
- Accepted catalog authority: D-034 selects Modaline, Stringline, Phasine, and
  Glassine; D-033 removes PhaseFold and explicitly unblocks removal of its
  source with retirement of the old PhaseFold-only `Engine`.
- Seed 1 and Seed 2 are not inventoried or contacted in this slice. Their last
  recorded states remain the states in `HANDOFF.md`; they must be re-derived
  before any later hardware action.

The entry source has two engine families. `engine.*`, `voice_slot.hpp`, and
`phase_fold.hpp` form the still-default PhaseFold production path. The
misnamed `two_structure_*` family has grown into the typed five-Structure
catalog path and is already the source of the catalog hardware candidate. The
work is convergence of those paths, not a new synthesis design.

## Frozen product identity and selection policy

The retirement must not renumber accepted product identities:

- numeric identity `0` becomes invalid/reserved; it no longer names a
  renderable Structure;
- Modaline remains `1`;
- Phasine remains `2`;
- Stringline remains `3`; and
- Glassine remains `4`.

There is no persistent Program store to migrate in the current product. A
future snapshot carrying identity `0` must reject rather than silently become
another Machine.

CC 119 keeps every accepted product representative value and absorbs only the
retired low band:

- `0..51` selects Modaline, representative `38`;
- `52..77` selects Phasine, representative `64`;
- `78..103` selects Stringline, representative `90`; and
- `104..127` selects Glassine, representative `116`.

This is deliberately not a new equal-quarter map. Moving the four established
representatives would break host fixtures and saved DAW automation for no
product benefit. Static boundary and round-trip assertions plus the no-device
MIDI-probe regression must own this map; executable code must not grow a
second table.

The default Program becomes Modaline. An invalid or out-of-range identity must
fail closed. PhaseFold's Program payload, prepared payload, resident voice,
controller mapping, compatible-retarget path, benchmark fixtures, and source
are removed rather than left unreachable.

## Contracts that must survive

### Runtime and ownership

- Four MIDI Parts share exactly eight preallocated physical slots.
- The accepted fairness allocator remains the one authority. A busy Part pays
  for its own growth before another represented Part is erased, and an
  underrepresented Part can grow from a donor deterministically.
- Raw Part Programs, immutable prepared starts, and mutable physical-voice
  state retain their present ownership boundary.
- Stringline's eight 4 KiB delay lines remain caller-owned, 32-byte-aligned,
  all-zero bulk storage in BSS, separate from initialized engine data.
- The engine remains non-copyable and fixed-capacity. Program and Performance
  snapshots remain trivially copyable and atomically validated before
  publication.

### Lifecycle

- Modaline and Stringline keep their natural ring-out lifecycle.
- Phasine and Glassine keep their gated note-off lifecycle as implemented.
- All four use the accepted 48-sample incompatible zero-boundary replacement;
  a pending natural-tail start commits even without a gate, while a pending
  gated start cancelled before commit does not sound.
- None of the four accepted Machines has a compatible state-continuous note
  retarget. The compatible-retarget diagnostic field remains for protocol
  continuity and must remain zero in product-only fixtures; inventing a new
  compatibility rule is outside this slice.
- CC 123 remains lifecycle all-notes-off, not an immediate hard mute. This
  convergence does not add a fixture-only stop path.
- Note pairing remains channel/Part-qualified. A note-on on one Bitwig MIDI
  channel is not released by a same-pitch note-off on another channel, because
  collapsing that distinction would break four-Part ownership. The repeated
  Bitwig channel-remap orphan-note observation remains an operator/host cleanup
  case, not authorization for a cross-Part firmware release.

### Controls

- Structure selection and all next-note controls affect future starts without
  changing sounding voices.
- Phasine CC 16 remains the catalog's one live continuous control and keeps
  its coherent five-millisecond smoothing path.
- Pitch bend remains future-strike-only for all four accepted Machines.
- Immediate USB/standalone control composition and the analog staged-then-one-
  publication transaction must produce the same final Part state at a render
  boundary.

### Rendering, diagnostics, and platform

- Everything reachable from rendering remains fixed-cost, allocation-free,
  lock-free, I/O-free, and bounded in the C++14 subset.
- Each performance frame is rendered once. Slot accumulation order, DC
  blocking, limiting, and diagnostic step bookkeeping stay deterministic.
- Diagnostic field meanings and CC transport remain unchanged, including
  active voices, per-Part counts, steals, incompatible replacement, output and
  boundary steps, render frames, peak, and publication counters.
- The analog callback remains the sole live-engine writer and retains one SPSC
  handoff, at most 40 events and 16 high-cost events per block, ordered staging,
  and at most one final publication per dirty Part.
- USB audio, analog codec, standalone, and isolated Machine 2 builds all remain
  compilable. The Machine 2 alpha source and behavior are not folded into the
  production engine or otherwise changed by this migration.

## Coverage transfer before deletion

Legacy coverage may be deleted only after its durable assertion has a
PhaseFold-independent home:

| Legacy coverage | Required destination |
| --- | --- |
| audio queue, SPSC queue, USB-MIDI decode, and high-cost classification | platform regression independent of a synthesis Structure |
| four-Part fairness, donor growth, release preference, repeated note-off | product catalog routing/lifecycle regression |
| staged versus immediate publication and pending final-state application | product catalog publication regression |
| DC blocker and step diagnostics | product engine/DSP regression |
| finite render, deterministic mixed render, corner inputs, adversarial replacement | product catalog render regression |
| continuous-control smoothing and deterministic trajectory | Phasine CC 16 product regression and host probe |

PhaseFold oscillator, ADAA, filter, envelope, compatible-retarget, and
PhaseFold bit-parity tests are retirement evidence, not product contracts.
They leave with the code after the table above is satisfied. Historical
experiment records retain their observations and are not rewritten as if they
had measured the four-Machine engine.

## Implementation order

1. Make the typed catalog schema and voice seam product-only while the legacy
   engine remains available as a build control. Freeze IDs, CC 119 bands,
   default Program, validation, lifecycles, and mixed deterministic render.
2. Give the product engine the complete firmware-facing API: caller-owned
   storage, frame type, immediate control composition, staged publication,
   notes, bend, panic, rendering, diagnostics, and snapshots.
3. Switch USB, analog, and standalone firmware to that API. Remove the
   diagnostic-only catalog build flag and make the accepted BOOT_SRAM catalog
   build the normal analog BOOT_SRAM path.
4. Move durable legacy tests and useful host tools to the product engine.
   Remove obsolete parity and PhaseFold-only tools rather than retaining a
   hidden second product implementation.
5. Rename the catalog path to the canonical production `Engine`/voice surface,
   delete the old engine, adapter, PhaseFold source, and stale build targets,
   then update architecture and operator documentation.

Each stage is one logical commit and must leave its declared build surface
passing. A failure is fixed or the stage is reverted before advancing; it is
not explained away by the later hardware checkpoint.

## Host and static gates

Before this convergence is accepted:

1. Release CTest passes with no lost durable coverage.
2. ASan/UBSan CTest passes with leak detection disabled only for the known
   macOS sanitizer-runtime limitation.
3. `git diff --check` passes and production source contains no PhaseFold type,
   include, payload, render case, controller case, or build target.
4. CC 119 exhaustively maps all 128 values to one of the four product Machines,
   identity `0` rejects as a Program, and representatives `38/64/90/116` retain
   their established meanings.
5. Allocator fairness, channel-qualified note pairing, ordinary note-off,
   natural tail, panic, pending cancellation/commit, all 16 product replacement
   pairs, deterministic mixed render, and legal finite corners pass.
6. Immediate and staged controls converge to the same Part state. Phasine CC 16
   changes active voices through smoothing; other declared next-note controls
   leave active voices bit-identical and affect the following start.
7. USB, analog, standalone, Machine 2, and 480 MHz analog `BOOT_SRAM` firmware
   build cleanly with warnings enabled.
8. The BOOT_SRAM placement verifier passes, with the 32 KiB delay pool in the
   declared BSS region and no application load segment in internal flash.
9. Two independent clean `BOOT_SRAM` links reproduce the exact BIN and ELF and
   the normalized map identity. Record image bytes, hashes, CRC, section
   origins, entry point, and memory use.
10. Cortex disassembly and the render-path review find no unbounded work,
    allocation, I/O, lock, exception, runtime transcendental, division, or
    accidental Stringline delay clear newly reachable per sample.
11. Product-only host cost controls cover stable one/four/eight-voice render,
    fresh start, pending commit, mixed Structures, and rapid replacement. They
    are comparisons against declared catalog baselines, not substitutes for
    the later `CC 103` and `CC 100` hardware gates.

Any failed functional, sanitizer, placement, identity, numeric, lifecycle, or
render-path gate blocks convergence. Host timing movement is investigated and
recorded; it does not become a hardware pass by inference.

## Explicit non-goals and stop boundary

This slice does not change synthesis mathematics, Machine names, full-polyphony
level calibration, output gain, limiter law, audio routing, sample rate, CPU
clock, effects topology, Seed 2 responsibility, MIDI channel ownership, panic
semantics, or bootloader behavior. It does not send MIDI, reset, enter DFU,
flash, capture hardware audio, or claim listener acceptance.

After all host/static gates pass, stop and write a new Seed 1 experiment. That
later record must bind the exact image and recovery set and cover product-only
rapid and isolated replacement, pending replacement, churn, broad automation,
clipping, eight-voice level/listening, telemetry faults, load, and final zero.
Until then Seed 1 remains on its exact rollback image and Seed 2 remains on the
standalone Machine 2 alpha.

## Exit implementation

The convergence landed as deliberately separated changes:

- `7d5555f` made the typed seam product-only and reserved identity zero;
- `cce0d5c` promoted the catalog Engine to every production backend;
- `a1d7e5c` transferred platform coverage out of the PhaseFold fixture;
- `70d599b` moved useful host probes to the product Engine;
- `cf1446d` made `Engine` and `VoiceSlot` canonical and deleted the old engine,
  adapter, PhaseFold source, parity targets, and obsolete build surfaces;
- `37c8bb7` removed the dead PhaseFold oscillator, ADAA, smoothing, and filter
  primitives that remained in the shared DSP header;
- `97ca6d6` froze distinct product rapid and isolated lifecycle fixtures while
  keeping the exact rejected five-Structure rapid schedule archival;
- `f29e31e` made the default probe and broad soak explicitly select all four
  product Machines; and
- `2e32619` removed the final misleading compatible-retarget wording from the
  allocator comments without changing behavior.

The four-Machine product source at `b111b066906642c24c2ea03ca2fd1c6b639be3e4`
was the exit tree used for the final clean artifact pair below. The result and
handoff commits that follow are documentation-only.

## Host observations

### Functional and sanitizer suites

A fresh AppleClang 21 Release directory built every host target and passed all
9 tests:

```text
platform_tests
engine_tests
machine2_reference_self_test
machine2_engine_tests
voice_slot_tests
performance_publication_tests
control_trajectory_probe_self_test
qspi_crc32_self_test
midi_probe_self_test
```

The entry suite had 10 tests. The count fell because the legacy PhaseFold test
target was deleted after its durable queue, allocator, publication, DSP, and
lifecycle assertions acquired product-independent homes. No accepted coverage
was waived.

A separate empty Debug directory built with
`-fsanitize=address,undefined -fno-omit-frame-pointer`. The first invocation
used `ASAN_OPTIONS=detect_leaks=1`; Apple's runtime aborted every process before
test code because leak detection is unsupported on this platform. The same
binaries then ran with `detect_leaks=0`, retained ASan and UBSan, and passed
9/9 with no sanitizer report. This is a runner limitation, not a hidden test
failure.

The product regressions cover all 128 CC 119 inputs, the stable representatives
and boundaries, invalid identity zero, four-Part fairness, channel-qualified
note pairing, ordinary and repeated note-off, natural tails, pending
cancellation and commit, every one of the 16 product replacement pairs,
deterministic mixed render, finite adversarial corners, immediate/staged state
convergence, and the live Phasine CC 16 trajectory.

### Host cost controls

The final clean Release host run produced finite stable checksums. Median
steady render cost was:

| Structure | 1 voice | 4 voices | 8 voices |
| --- | ---: | ---: | ---: |
| Modaline | 22.854 ns/frame | 55.474 ns/frame | 67.175 ns/frame |
| Phasine | 6.494 ns/frame | 20.162 ns/frame | 36.262 ns/frame |
| Stringline | 6.705 ns/frame | 11.872 ns/frame | 20.393 ns/frame |
| Glassine | 19.445 ns/frame | 65.455 ns/frame | 128.343 ns/frame |

The eight-voice mixed catalog median was 63.974 ns/frame. Eight Phasine voices
with CC 16 moving measured 37.377 ns/frame. The render checksum was
`97.535659790`.

The callback boundary control measured fresh event/render medians of
`2142.578/5023.926 ns` for Modaline, `533.691/2316.895 ns` for Phasine,
`1091.148/1505.371 ns` for Stringline, and `1230.305/5996.094 ns` for
Glassine. Pending Modaline and Stringline event/render medians were
`1351.074/3474.445 ns` and `526.855/3964.191 ns` respectively.

The activation breakdown kept the accepted Stringline clear visible and
bounded: eight fresh Stringline activations had a 523.273 ns median, while the
separate 32 KiB zero control measured 223.633 ns. The rapid incompatible-
replacement benchmark completed all four Modaline/Stringline directions over
8,192 transitions per row with finite checksum `105415.510434`. These timings
establish host causality and regression control only; none is a Cortex deadline
pass.

### Product MIDI fixtures

The no-device sender regression now distinguishes:

- `matrix-rapid`: the exact archival 25-cell, 19.25-second raw schedule from
  the rejected five-Structure image; not a product acceptance workload;
- `product-rapid`: all 16 product donor/recipient pairs in 13.4 seconds with
  250 ms lifecycle-cleanup stress; and
- `product-isolated`: the same 16 pairs in 74.4 seconds with a four-second
  cleanup window and flushed alignment marker after every cell.

The old `matrix-isolated` and ambiguous `matrix` names now fail closed. The
default probe and broad soak select Modaline, Stringline, Phasine, and Glassine
before sending notes. No CoreMIDI destination was opened during this host work.

## Firmware and placement observations

USB, 480 MHz analog `BOOT_SRAM`, standalone, and standalone Machine 2 builds
all completed. The output contained only the known pinned-libDaisy unused-
parameter and no-sys/linker warnings; no new project-source warning appeared.
The Machine 2 build retained its independent source behavior, and neither board
was queried or written.

Two final builds started from separate empty directories with the same pinned
Arm GNU 15.2.1 toolchain and exact analog configuration. Both placement
verifiers passed, and `cmp` found the BIN and ELF byte-identical:

| Artifact | Final identity |
| --- | --- |
| image bytes | 140,284 |
| BIN SHA-256 | `293a1dfb6908ae32ee0ff4a7ff31aabb1907c2cdcb14215ad9e278ce183cb94c` |
| ELF SHA-256 | `cbc9f8e099d88f56748ed3b25813645ff3408dbf6af45abf55429a9bb08ed59c` |
| normalized map SHA-256 | `e3a3a840190701359f16ed7752a8e90eba4c9111c9a3b1d85ecd7cfba1f0e3c2` |
| padded attestation bytes | 196,608 |
| padded CRC-32 | `0xae1f3125` |
| entry | `0x24011095` |

The verifier reported:

| Section or region | Address / use |
| --- | --- |
| `.isr_vector` | `0x24000000` |
| `.text` | `0x24000298` |
| `.data` | `0x20000000` |
| `.bss` | `0x200050e0`, 46,756 bytes |
| `.dtcmram_bss` | `0x20010784`, 16 bytes |
| `.sram1_bss` | `0x30000000`, 16,384 bytes |
| `.backup_sram` | `0x38800000`, 12 bytes |
| DTCMRAM total | 67,476 bytes |
| SRAM image | 140,284 / 491,520 bytes |
| internal flash application load | 0 bytes |

The resolved `engine_storage` symbol is 32,768 bytes at `0x20005860`, inside
ordinary BSS and aligned to 32 bytes. The separate SRAM1 region is libDaisy's
two 8 KiB codec DMA buffers, not the Stringline pool.

## Resolved Cortex render review

Arm disassembly, symbol, program-header, and source control-flow review found:

- LTO inlined `Engine::Render` into `AudioCallback`; the steady render body has
  no resolved call instruction;
- every render loop is bounded by 48 frames, eight slots, eight Modaline modes,
  or six Glassine modes;
- no heap, lock, exception, logging, USB call, filesystem access, blocking I/O,
  or unbounded loop is render-reachable;
- note-start preparation resolves bounded calls to `powf`, `expf`, `sinf`,
  `cosf`, and `sqrtf` from `Engine::NoteOn`, outside the steady sample loop;
- exponential control conversion resolves `powf` calls in the bounded analog
  event path before final dirty-Part publication;
- fresh and reset Stringline starts resolve bounded clears from `NoteOn`; a
  pending render-boundary Stringline commit resolves one 4,096-byte `memset` at
  `0x2400a266`; it is not an accidental per-sample clear; and
- the callback's other resolved calls are bounded note/panic/diagnostic work,
  copies, and the declared event conversions.

The review did not manufacture a “no division” claim. Existing per-sample
divisions remain in four audited, positive-domain locations: two guarded
Phasine warp denominators, Glassine's `1 + relative²` friction denominator,
Stringline's prepared excitation count of at least one, and the limiter's
positive over-threshold denominator. No new division or transcendental became
reachable per sample through convergence.

## Gate disposition

| Gate | Disposition | Evidence |
| --- | --- | --- |
| 1. Release suite | Pass | Fresh 9/9; removed test was PhaseFold-only after coverage transfer |
| 2. ASan/UBSan | Pass | Fresh 9/9 with unsupported Apple leak detector disabled |
| 3. Clean product source | Pass | No production PhaseFold surface; `git diff --check` clean at verification |
| 4. Product identity and CC 119 | Pass | Exhaustive 128-value test, stable representatives, identity zero rejected |
| 5. Allocator and lifecycle | Pass | Fairness, pairing, tails, panic, pending, 16 replacements, determinism, corners |
| 6. Control publication | Pass | Immediate/staged equivalence and live Phasine CC 16 trajectory |
| 7. Firmware surfaces | Pass | USB, analog, standalone, and Machine 2 builds |
| 8. BOOT_SRAM placement | Pass | Verifier, zero internal-flash load, aligned 32 KiB delay BSS |
| 9. Reproducible artifacts | Pass | Two empty build directories; exact BIN/ELF/map identity above |
| 10. Render-path review | Pass | Resolved Cortex and source audit; bounded declared activation clear |
| 11. Product cost controls | Pass | Render, callback, activation, mixed, moving-control, and rapid-replacement controls |

## Disposition and remaining boundary

**Inference:** the accepted four-Machine catalog is now the only production
Engine, and the old PhaseFold implementation can no longer confuse product
source, tests, tools, or firmware selection. The static runtime, placement,
determinism, ownership, and reproducibility contracts survive convergence.

**Not inferred:** this does not accept the 140,284-byte image on Seed 1, prove
its Cortex load under product rapid/isolated workloads, settle eight-voice
relative level, locate clipping, or provide listener acceptance. Host timing
does not substitute for `CC 103`, `CC 100`, fault counters, and direct audio.

**Next:** write a separate Seed 1 product checkpoint that binds a newly rebuilt
exact payload and recovery set. It must run ordinary note-off, `product-rapid`,
`product-isolated`, pending, churn, broad control staging, live Phasine CC 16,
per-Machine eight-voice level/listening, limiter/clipping analysis, load and
fault telemetry, and final zero. Seed 1 remains on its rollback image and Seed
2 remains on the standalone alpha until that record authorizes a write.
