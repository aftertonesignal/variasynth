---
name: variasynth-getting-started
description: >
  Orient or refresh an agent in the Variasynth repository, identify the
  authoritative documents, current connected-hardware state, source layout,
  build paths, real-time invariants, and scope-specific reading order. Use for
  "start on Variasynth", "orient me", "understand this repo", "load context",
  "where do I begin", "project overview", "architecture tour", "pick this up
  tomorrow", or work resumed from the handoff notes.
---

# Getting started with Variasynth

Build context from current repository evidence rather than from the historical
brainstorming or an assumed device state.

## Read the authority chain

Read these in order:

1. Root `AGENTS.md` for invariants and skill routing.
2. `HANDOFF.md`, when present, for the current source image,
   connected Seed3 image, tracked symptom, and exact next action. Without it
   no device state is known.
3. `README.md` for what the instrument is and the build entry points.
4. `docs/decisions.md` for the decisions this repository cites. The
   charter, when present under `planning/`, is the full authority
   for committed product direction, targets, options, evidence gates, and
   independent-development safeguards.
5. The scope-specific documents below.

Treat any other file under a local `planning/` directory as historical
brainstorming only. Do not promote its assertions into implementation.

## Hold the stable project model

Variasynth means:

- an explicitly VAST-inspired variable signal-path thesis;
- a machine-oriented four-Part device workflow influenced functionally by
  Elektron instruments while retaining original implementation and identity;
- an initial catalog target of four distinct Structure/machine identities;
- one Daisy Seed3 baseline;
- 48 kHz stereo;
- four independent MIDI Parts;
- eight shared, preallocated layer-voice slots;
- bounded Structures rather than an unrestricted runtime graph;
- a complete catalog of four Machines: Modaline, Stringline, Phasine, and
  Glassine;
- separate USB-audio and codec/SAI-audio backends with one clock owner and one
  engine render per performance frame;
- ordered raw Part state, fixed prepared target snapshots, and per-voice
  physical DSP state; and
- the accepted `BOOT_SRAM` bootloader-managed placement, with Seed 1 running
  from SRAM and recovery through ROM DFU plus the pinned bootloader.

Extra Seed3 devices preserve scale-out optionality. They do not justify
distributed rendering before the single-device baseline is measured and
exhausted.

All four Machines are measured on hardware and confirmed by listening. The
worst case sits near 25% against the 70% gate.

**Catalog size is not what spends the budget.** Only eight voices sound at once,
so the worst case is eight voices of the most expensive Structure, never the sum
of the catalog. Keep code capacity, active-slot DSP cost, and optional hardware
partitioning as separate questions.

Read `docs/architecture.md` for the distinction between internal Structures and
performance-facing Machines, and `docs/midi-control-reference.md` for the
per-Machine control maps.

## Map the repository

```text
firmware/src/main.cpp                 USB-audio scheduler, MIDI, PCM, telemetry
firmware/src/analog_main.cpp          codec callback and bounded MIDI handoff
firmware/src/standalone_main.cpp      no-USB control fixture
firmware/src/engine/engine.*          Parts, allocation, mixing, diagnostics
firmware/src/engine/structure_program.hpp
                                      typed Programs and prepared starts
firmware/src/engine/voice_slot.hpp    four-Machine lifecycle and transitions
firmware/src/structures/*.hpp         Machine parameters, preparation, voices
firmware/src/dsp/primitives.hpp       low-level DSP state and math
firmware/src/platform/                USB, MIDI decode, and handoff support
tests/engine_tests.cpp                routing, allocation, and lifecycle
tests/voice_slot_tests.cpp            concrete-voice parity and transitions
tests/platform_tests.cpp              queues, MIDI decode, and backend helpers
tools/midi_probe.cpp                  CoreMIDI workload and panic generator
tools/coreaudio_capture.cpp           callback-accurate direct capture
tools/render_demo.cpp                 deterministic four-Machine audio render
tools/render_benchmark.cpp            stable and moving render timing
tools/catalog_callback_benchmark.cpp  host callback-boundary causality fixture
tools/catalog_activation_breakdown_benchmark.cpp
                                      preparation and activation cost split
tools/control_trajectory_probe.cpp    Phasine live-control trajectory check
docs/architecture.md                  implemented contracts
docs/bring-up.md                      Seed3 and Bitwig procedure
docs/provenance.md                    dependency and DSP source record
docs/experiments/                     measured trials and gate dispositions
scripts/flash-internal.sh             guarded ROM-DFU write and readback
```

`third_party/libDaisy` and `third_party/tinyusb` are pinned submodules. Do not
edit or advance them incidentally.

## Choose a reading path

For DSP or rendering:

1. `docs/architecture.md`
2. `Engine::Render`
3. `VoiceSlot::ProcessBlockInto` and its transition fallback to `Process`
4. the selected concrete Machine voice's `Process`
5. the `variasynth-render-path-review` skill

For a MIDI-controlled parameter:

1. `Engine::StageControlChange`, `PublishPartParameterTargets`, and
   `ControlChange`
2. the owning Machine's `*Parameters`, `Prepared*Voice`, and `Prepare*Voice`
   definitions under `firmware/src/structures/`
3. the typed payload and `TryPrepareVoiceStart` in
   `firmware/src/engine/structure_program.hpp`
4. any live-voice route in `VoiceSlot` and the concrete Machine voice
5. controller decode/classification in `firmware/src/platform/midi_event.hpp`
   and `firmware/src/main.cpp`
6. the analog stage/publish transaction in `firmware/src/analog_main.cpp`
7. the `variasynth-add-parameter` skill

For hardware testing:

1. `HANDOFF.md` and its dated target, when present
2. `docs/bring-up.md`
3. the active experiment record
4. the `variasynth-seed3-session` and
   `variasynth-experiment-record` skills

For a new Structure:

1. decisions D-008, D-016, D-030, D-034, D-035, and D-040 in
   `docs/decisions.md`, and the charter's Structure, DSP-strategy, and
   independent-development sections when the local notes are present
2. `docs/provenance.md`
3. the `variasynth-structure-development` and
   `variasynth-provenance-review` skills

For deployment or internal-flash pressure:

1. decisions D-018, D-019, D-022, and D-028 in `docs/decisions.md`;
2. the memory section of `docs/architecture.md`;
3. the accepted deployment and recovery identities in `HANDOFF.md`, or in
   the latest installation record under `docs/experiments/` when it is
   absent; and
4. the `variasynth-boot-layout` and `variasynth-seed3-session` skills.

For effects or multi-Seed topology:

1. the charter and implementation plan, when present, for the
   effects and multi-node sections;
2. the audio-clock and future-node boundaries in `docs/architecture.md`;
3. distinguish a global stereo insert from Part stems or pre-mixed send buses;
   and
4. require a named transport and failure-behavior experiment before rewiring,
   flashing another node, or changing the baseline product topology.

For product scope or a pivot:

1. `docs/decisions.md` and, when present, the charter decision ledger;
2. the charter's pivot and optionality framework; and
3. a new decision record when a committed item changes.

Product direction is the maintainer's decision. A contributor proposes a
change to it and does not make one.

## Establish the workspace state

Run:

```sh
git status --short --branch
git submodule status
git log -3 --oneline --decorate
```

Do not infer authorization to clean, discard, flash, or overwrite from a
dirty worktree or a connected board.

## Verify without touching hardware

```sh
make test
make firmware
git diff --check
```

`make test` builds the native engine suite and macOS probes. `make firmware`
cross-builds the default USB configuration with the project-local pinned Arm
toolchain. Also run `make firmware-analog` when shared engine or analog
callback code changes. Neither command proves which image is installed or
which profile an accepted experiment used. Run `make toolchain` only if the
project-local toolchain is absent.

Do not include `make flash-internal` in routine verification. A connected
Seed3 can be running a different, deliberately preserved image.

## Maintain evidence language

Use:

- **observed** for a direct measurement or listener report;
- **reproduced** only with a named fixture;
- **supports** or **rules against** for bounded inference;
- **hypothesis** for a proposed cause;
- **candidate** for an unaccepted implementation; and
- **accepted** only after the documented gate passes.

Always distinguish the source image hash, the built binary hash, the
read-back-verified flashed hash, and the host capture made from it.
