---
name: variasynth-structure-development
description: >
  Research, specify, prototype, implement, optimize, and accept a new or
  substantially changed Variasynth synthesis Structure or DSP Block while
  preserving mathematical ambition, audible purpose, independent
  development, bounded memory, numeric stability, antialiasing evidence, and
  the common eight-slot real-time budget. Use for "new Structure", "new synth
  engine", "new oscillator", "new filter", "wavefolder", "resonator",
  "feedback topology", "oversampling", "antialiasing", "bold DSP", "improve
  a Machine", "VAST-inspired", "new machine", "four machines", or
  "boundary-pushing synthesis".
---

# Structure development

Spend compute on audible and playable consequence, not feature-count
complexity. Reject both a simplistic convenience engine and an ornate design
whose expensive mathematics cannot survive listening and measurement.

Treat each accepted Structure as the DSP architecture behind a
performance-facing Machine. The initial four-Machine target is **satisfied**
under D-034: Modaline, Stringline, Phasine, and Glassine. A new preset, range,
or option inside an existing Structure does not add a Machine. Any further
Structure must earn its slot on both cost and sound, and must fit the D-030
thesis of excitation and decay rather than sustain.

## Calibrate level at eight voices, and listen

Under D-035, a Structure's output level is calibrated against the catalog at
full polyphony, never from a single voice. Three of the four Machines shipped a
wrong level and two were caught by ear rather than by any counter; none of them
moved `CC 103` or `CC 100`. A per-voice measurement does not predict polyphonic
level and misleads most for whichever Structure sustains, because held voices
sum continuously instead of decaying out of each other's way.

Check peak against the 0.92 limiter threshold at eight voices, compare RMS with
an existing Machine, and **hear it** before calling the level settled. A
sustained Structure legitimately carries more RMS than a struck one at equal
peak; match peak first.

## Write the musical and mathematical thesis

Before implementation, state:

- the sound field or performance behavior the Structure enables;
- the mathematical or signal-processing mechanism that creates it;
- why a cheaper conventional chain is insufficient;
- the parameters a player can understand and control;
- the intended note, velocity, modulation, and transition behavior;
- the expected failure modes; and
- the approximate per-voice operation and state budget.

Use original Variasynth terminology. Do not begin from a competitor's
algorithm number, panel, preset, or parameter ordering.

## Establish provenance before code

Run the `variasynth-provenance-review` skill. Prefer:

- peer-reviewed papers;
- textbooks and original derivations;
- standards;
- public hardware documentation; and
- permissively licensed reference implementations when reuse is necessary.

Record every source in `docs/provenance.md` with exact revision and license
for code. Public competitor manuals may inform a bounded functional question
but are not implementation templates.

Write the functional requirement in original words before consulting example
code deeply. If source reuse is proposed, decide explicitly whether its
license, attribution, architecture, and maintenance cost fit this repository.

## Build a reference model

Create the simplest trustworthy host-side model that can answer:

- Is the topology stable over all legal parameters and notes?
- What spectrum and time response should the embedded form produce?
- Which aliases or nonlinear artifacts are inherent, and which are
  implementation errors?
- Which state must remain continuous across notes or parameter changes?
- Which computations can occur at control rate?

The reference may be slower than real time. Keep it independent enough to
detect errors in the optimized implementation rather than sharing every
approximation.

Host research may establish a Machine's thesis and reference evidence before
deployment work finishes. Do not promote it into the production catalog until
the current application-layout, memory, render-headroom, provenance, and
listening gates in `AGENTS.md`, `docs/decisions.md`, and the local notes are
satisfied.

## Design a bounded runtime representation

Define:

- fixed state and scratch memory per layer-voice slot;
- fixed upper bounds for loops and routing;
- sample-rate and oversampled regions;
- initialization, reset, note-on, retarget, release, and panic semantics;
- parameter ranges and smoothing ownership;
- raw Program/Part state, immutable prepared targets, and mutable per-voice
  physical state as separate representations;
- behavior at incompatible Structure replacement; and
- deterministic cost at the common worst case.

Keep the global engine at 48 kHz. Put oversampling only around the operation
that benefits, add appropriate filtering, and measure both alias reduction
and cost. A linear internal loop may run below 48 kHz when fixed storage
cannot hold it otherwise (D-040); rebuild its output at 48 kHz and measure
what the reconstruction leaves above the loop's band, the level across the
rate boundary, and the cost.

Do not force a new Structure's typed state into another Machine's payload.
Give it an explicit typed Program payload, prepared start, and concrete voice,
then extend the fixed-capacity `VoiceSlot` seam. Shared preparation
infrastructure may be generalized only from concrete needs and must remain
fixed-capacity.

Do not allocate or render a temporary ninth Structure for crossfades. Use the
existing zero-boundary transition contract or propose a separately budgeted,
measured replacement.

## Implement for clarity first

Place reusable low-level primitives under `firmware/src/dsp/` and the bounded
topology under `firmware/src/structures/`. Keep Part allocation and shared
mixing in `firmware/src/engine/`.

Make state ownership explicit. Clamp public inputs at the owner, initialize
every state deterministically, and document non-obvious derivations near the
code.

Avoid adding a dependency for a small derivation unless it materially
improves correctness or maintenance. Avoid retyping a substantial
permissively licensed implementation without carrying its license and
attribution.

## Prove numerical behavior

Test:

- all parameter corners and representative interiors;
- every MIDI note and full pitch-bend range;
- silence, impulse, steady DC, and long decays;
- maximum resonance, drive, feedback, and modulation depth;
- rapid parameter automation;
- fresh note, compatible retarget, release-tail steal, and incompatible
  replacement;
- NaN, infinity, overflow, subnormal, and phase-wrap behavior; and
- deterministic reset and repeatability.

For a nonlinear Structure, compare at least:

- a high-quality or higher-rate reference;
- the point-sampled or cheaper baseline;
- the proposed antialiasing or oversampling method; and
- spectra across low, mid, and high fundamentals at several drive levels.

Record the metric and windowing method. A plot without a defined input and
normalization is not evidence.

## Optimize without erasing the thesis

Profile the full voice at one, four, and eight slots. Optimize the dominant
work:

- cache note- and parameter-invariant values;
- skip stable smoother work;
- replace repeated transcendental evaluation only with a measured equivalent;
- narrow oversampling islands;
- reuse fixed tables;
- reduce redundant state transforms; and
- move control-rate work out of the sample loop.

After each material optimization, compare waveform, spectrum, stability, and
listening against the reference. Document any audible tradeoff.

## Meet the common acceptance gates

Require:

- deterministic host tests and sanitizer pass;
- finite, bounded output at all legal extremes;
- no unexplained DC or channel imbalance;
- documented alias and spectral behavior;
- click-safe intended gestures and defined discrete transitions;
- one-, four-, and eight-slot cost from a release build;
- at least 30% measured peak render headroom and, for analog mode, complete-
  callback headroom under the named worst case;
- flash and SRAM measurements;
- direct Seed3 capture and listening;
- complete source and algorithm provenance; and
- an original name and parameter presentation review.

Run:

```sh
make test
build/host/render_benchmark
make firmware
make firmware-analog
git diff --check
```

Use the render-path-review skill before acceptance and the experiment-record
skill for hardware evidence.

## Reject or pivot explicitly

If the Structure misses the budget, prefer:

1. optimize without changing behavior;
2. simplify the most expensive element;
3. remove ornamental processing;
4. test a visible, musically defensible lower-cost variant; and
5. reject the Structure.

Do not silently reduce four-Part behavior, lower the global sample rate,
change the CPU profile as a hidden rescue, or require more Seed3 devices.
Each Structure and the eventual mixed-Structure worst case must earn the
common budget. Architecture expansion is a maintainer decision, recorded in
the charter and listed in `docs/decisions.md`.

Before acceptance, add the required Structure record to
`docs/provenance.md`: author and date, sources, licenses and revisions,
mathematical and audible purpose, spectral and stability results, real-time
measurements, prohibited-source confirmation, and original naming review.
