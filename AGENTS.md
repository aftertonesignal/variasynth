# Variasynth agent onboarding

This file is the always-loaded floor for coding agents working on Variasynth.
The intent-specific playbooks in [`.agents/skills/`](.agents/skills/) carry
procedures that should not inflate this file.

`HANDOFF.md` (current hardware and diagnostic state), `JOURNAL.md` (narrative
history), dated handoffs, and `planning/` are local working notes and are
git-ignored. When they are present in a checkout, read `HANDOFF.md` first.
When they are absent, no device state is known and none may be assumed. Do
not commit them or link to them from a tracked file.

## What Variasynth is

Variasynth is **a four-Part melody machine, born to be sequenced and
hyper-played** (D-030): an original instrument for one Daisy Seed3 whose voices
are defined by excitation and decay rather than sustain, and which is
deliberately weak at pads, drones, and slow sweeps. That weakness is a
positioning choice and must not be treated as a defect to fix later.

The catalog is **complete** under D-034 and consists of four Machines:
**Modaline** struck modal, **Stringline** plucked delay-loop, **Phasine**
synthetic phase warp, and **Glassine** continuously excited friction. Three
physical engines spanning both the excitation and resonance axes, plus one
synthetic contrast. PhaseFold was removed under D-033 and is not in the catalog;
its source may still be present pending retirement of the production `Engine`.

The single-Seed baseline runs at 48 kHz, exposes four MIDI Parts, and shares
eight preallocated voice slots across them. Per-engine render at eight voices is
roughly 11%, 16%, 19–23%, and 23–28%, so the worst case sits near 25% against
the 70% gate, where PhaseFold alone reached 69%. The currently accepted
backend, clock, image, and connected-device state are operational truth: they
live in `HANDOFF.md` and in dated experiment records, never here. A CPU profile is an evidence-backed engineering choice, not a product
claim.

**Catalog size is not what spends the compute budget.** Only eight voices sound
at once, so the worst case is eight voices of the *most expensive* Structure,
never the sum of the catalog. Adding a second Structure measurably made
rendering faster, and mixing Parts across Structures is cheaper than any single
expensive one. Do not justify limiting the catalog on performance grounds, do
not equate catalog image growth with simultaneous DSP load, and do not treat a
possible effects/master Seed as evidence that the synthesis baseline failed.

Use the spelling **Variasynth** without inter-capping.

## Authority and evidence

`AGENTS.md` and skills codify durable architecture contracts and ways of
working; they are not project memory. Do not put image hashes, current board
state, transient measurements, experiment chronology, or today's next action
in them. Put operational truth in `HANDOFF.md`, raw evidence and dispositions
in `docs/experiments/`, and narrative history in `JOURNAL.md`. Without those
local notes, record evidence in `docs/experiments/` and state source and
device state in the change description.

- [`docs/decisions.md`](docs/decisions.md) lists the accepted product and
  engineering decisions. The project charter, when present under a local
  `planning/` directory, is their full text and the living authority. A new
  or amended decision is the maintainer's to make.
- Any other file under a local `planning/` directory is historical
  brainstorming. Do not implement its code, wiring, terminology, or claims
  without independent validation and explicit adoption.
- `HANDOFF.md` and its dated target, when present, contain the current source,
  flashed-image, symptom, and next-run state. Never infer device state from
  source state.
- [`docs/architecture.md`](docs/architecture.md) records accepted runtime
  contracts.
- [`docs/experiments/`](docs/experiments/) contains measured evidence. Keep
  observation, inference, hypothesis, and accepted decision distinct.
- Do not call an image or change a fix until the exact failing fixture passes
  subjectively and objectively with the required render headroom.

## Load-bearing invariants

- Everything reachable from `Engine::Render` is fixed-cost and real-time
  safe: no heap allocation or deallocation, blocking I/O, USB calls, locks,
  exceptions, logging, graph rebuilds, or unbounded loops.
- Keep the engine, every shared Block, and every Structure's output at
  48 kHz. A selective rate change belongs only inside a measured Block or
  Structure and must include filtering and cost evidence: oversampling around
  the operation that benefits, or a linear internal loop run below 48 kHz and
  rebuilt at 48 kHz (D-040).
- Preserve four-Part continuity and deterministic shared-slot allocation.
  Same-Part retargeting and cross-Part replacement have different lifecycle
  contracts; do not collapse them casually.
- Preserve the raw-Part/prepared-Part/physical-voice ownership boundary.
  Ordered controls mutate raw Part state, fixed prepared snapshots cache
  immutable targets, and envelopes, filters, smoothers, and fading replacement
  state remain per voice. Do not move mutable voice evolution into shared Part
  state or put expensive derivation back into a render-reachable start.
- Preserve the analog callback transaction: one SPSC event handoff, at most 40
  total and 16 high-cost events per block, ordered staging, and at most one
  final publication per dirty Part. The callback is the sole live-Engine
  writer in analog mode.
- Render each performance frame exactly once. USB and codec backends have
  different clock owners; any future dual-output mode must fan out one render
  through bounded buffering rather than advance the engine independently.
- New or changed audible continuous parameters require an explicit smoothing
  decision. Smooth physical state coherently; do not independently interpolate
  mutually dependent filter coefficients.
- Keep samples finite and bounded. Audit division, transcendental domains,
  feedback, resonance, phase wrapping, DC, denormals, and parameter extremes.
- Keep portable engine/DSP code within the project's C++14 subset and hardware
  concerns behind backend/platform boundaries. Initialize state
  deterministically; do not rely on signed overflow, type-punning, object
  padding, unaligned access, or unspecified evaluation. Use compile-time layout
  assertions whenever fixed storage or binary representation depends on it.
- Treat 30% measured peak headroom as a gate for the named worst case. `CC 103`
  measures `Engine::Render` plus adjacent step-event bookkeeping and `CC 106`
  gates that region. In analog mode, also require `CC 100` complete-callback
  load at or below 70%; `CC 98` is complementary non-render work and `CC 107`
  is event-service evidence. Read the backend-specific CC mapping before
  interpreting any counter.
- Flash only through the repository's guarded targets, after verifying exactly
  one intended DFU target and the protected board's simultaneous normal-mode
  witness. Record the built image hash. Internal flash supports byte-for-byte
  readback and QSPI does not, so a boot-managed application carries CRC
  attestation instead; never call it read-back-verified. Verify resolved
  addresses before every write and never assume a direct-flash target is
  bootloader-safe.
- The accepted application is **stored in QSPI and executed from SRAM**. This
  is libDaisy's `BOOT_SRAM` placement (D-019, D-022, D-031). Direct execution
  from QSPI (`BOOT_QSPI`) is rejected on measured complete-callback load and a
  hybrid is unopened. Seed 1 is boot-managed: the pinned Daisy bootloader
  occupies internal flash, copies the application from QSPI to SRAM, and jumps
  there. Recovery is ROM DFU to write the bootloader, then Daisy DFU to write
  the QSPI-stored application; it does not depend on any direct-flash image.
- The QSPI-stored, SRAM-executed USB build is the **feature-capacity baseline**
  under D-036. Gate new common Engine work with
  `make firmware-usb-boot-sram`. `make firmware-usb-direct` is the explicit
  128 KiB compatibility check and `make firmware` remains its legacy alias;
  direct overflow alone must not reject a feature that passes the
  boot-managed build and its declared gates. `make flash-internal` always
  rebuilds the explicit direct target and never a boot-managed image.
- **The bootloader does not validate an application before jumping to it.** It
  was measured accepting a truncated image and jumping into it. CRC attestation
  runs inside the application and therefore cannot detect damage severe enough
  to prevent booting. Detection covers the bootable case, recovery covers the
  other, and neither substitutes for the other.
- **Calibrate Structure output level at eight voices, never at one** (D-035).
  Three of four Machines shipped a wrong level and two were caught by ear rather
  than by instrumentation; none moved `CC 103` or `CC 100`. A per-voice
  measurement does not predict polyphonic level and misleads most for whichever
  Structure sustains, because held voices sum continuously instead of decaying
  out of each other's way. Check limiter engagement and **listen** before
  calling a level settled.
- State application storage and execution placement separately. A boot-managed
  application is stored in QSPI in both `BOOT_SRAM` and `BOOT_QSPI`; only the
  latter executes there. Do not report "moved to QSPI" as an execution result.
- Develop independently with source provenance. Do not copy commercial
  firmware, presets, samples, manuals, layouts, parameter presentation, or
  restricted material. Acknowledge V.A.S.T. and Elektron machine-oriented
  workflow as bounded functional inspirations; do not erase that lineage or
  turn it into a compatibility, origin, or implementation claim. The author's
  prior projects may inform general behavior, but code or assets move only
  after an explicit technical, license, and provenance decision.
- Keep generated builds, local toolchains, and raw captures out of Git.
  Commit their reproducible measurements and filenames instead.
- Make one logical change per commit. Do not rewrite pushed `main`.

## Repository map

```text
firmware/src/
  dsp/             low-level fixed-cost DSP primitives
  engine/          four Parts, shared allocator, render and diagnostics
  structures/      the four catalog Machines and any retired Structure
  platform/        Seed3 USB/MIDI integration and bounded handoff support
tests/              host-side engine and lifecycle regressions
tools/              render/callback benchmarks, probes, MIDI and audio capture
scripts/            pinned toolchain bootstrap and verified ROM-DFU flashing
docs/               architecture, bring-up, provenance, decisions, experiments
third_party/        pinned libDaisy and TinyUSB submodules
```

## Procedural skills

Load the matching skill before acting on its scenario:

- [`variasynth-getting-started`](.agents/skills/variasynth-getting-started/SKILL.md)
  — orient or refresh an agent and choose the correct reading order.
- [`variasynth-render-path-review`](.agents/skills/variasynth-render-path-review/SKILL.md)
  — audit changes reachable from rendering for deadline and numeric safety.
- [`variasynth-add-parameter`](.agents/skills/variasynth-add-parameter/SKILL.md)
  — carry a MIDI-controlled audible parameter through state, smoothing,
  telemetry, tests, and documentation.
- [`variasynth-structure-development`](.agents/skills/variasynth-structure-development/SKILL.md)
  — research, implement, and evaluate a mathematically substantive Structure.
- [`variasynth-seed3-session`](.agents/skills/variasynth-seed3-session/SKILL.md)
  — build, flash, enumerate, capture, diagnose, and close a hardware session.
- [`variasynth-boot-layout`](.agents/skills/variasynth-boot-layout/SKILL.md)
  — compare recoverable bootloader-managed SRAM, QSPI, and hybrid placement.
- [`variasynth-experiment-record`](.agents/skills/variasynth-experiment-record/SKILL.md)
  — design an evidence-bearing experiment and record a defensible disposition.
- [`variasynth-provenance-review`](.agents/skills/variasynth-provenance-review/SKILL.md)
  — review source, dependency, algorithm, asset, naming, and clean-development
  provenance.
- [`atomic-commits`](.agents/skills/atomic-commits/SKILL.md) — split, stage,
  describe, and verify commits intentionally.

## Baseline verification

```sh
git submodule update --init --recursive
make test
make firmware-usb-boot-sram
git diff --check
```

Run `make firmware-usb-direct` as a compatibility check while the common image
still fits 128 KiB; `make firmware` remains an alias for that exact target.
Also run `make firmware-analog` when shared engine or analog callback code
changes. A successful build does not identify the image running on hardware;
reproduce any accepted profile only through the exact command and identity
declared by the active experiment.

`make flash-internal` is deliberately not part of baseline verification.
Read [`docs/bring-up.md`](docs/bring-up.md) and the Seed3-session skill before
touching connected hardware.
