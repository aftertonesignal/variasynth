---
name: variasynth-add-parameter
description: >
  Add or change a MIDI-controlled Variasynth parameter end to end across
  Structure state, Part presets, CC mapping, range conversion, active-voice
  propagation, smoothing, transition behavior, diagnostic classification,
  host probes, regression tests, and architecture documentation. Use for "add
  a parameter", "new CC", "map a controller", "new control", "expose a knob",
  "automate this", "change a parameter range", "parameter smoothing", or
  edits to a Machine parameter type or Engine::StageControlChange.
---

# Add a parameter

Treat a parameter as a complete control contract, not a new struct field.
Do not assume a stable parameter-ID schema or persistence layer exists; verify
the accepted architecture first. If either is absent, keep the implementation
explicit and document that limitation rather than inventing a wire format.

## Define the contract first

Record:

- original Variasynth name and musical purpose;
- owning scope: Part, Structure voice, shared engine, or diagnostic only;
- physical or normalized unit;
- legal minimum, maximum, default, and conversion curve;
- whether a MIDI CC is provisional or intended to remain stable;
- fresh-voice behavior;
- active-voice behavior and smoothing time;
- behavior during compatible and incompatible slot transitions; and
- expected cost at eight active slots.

Avoid competitor-specific names, ordering, ranges, and presentation. Confirm
that the proposed CC does not conflict with the table in
`docs/architecture.md`.

## Update authoritative state

For a catalog Machine parameter:

1. Add the field and neutral default to the owning `*Parameters` type under
   `firmware/src/structures/`.
2. Add its fixed prepared representation and exact clamp or derivation to the
   owning `Prepared*Voice` and `Prepare*Voice` path. Update the typed Program
   payload and finite validation in `firmware/src/engine/structure_program.hpp`
   when its representation changes. Remeasure any intentional `Program`,
   `PreparedVoiceStart`, `VoiceSlot`, or `Engine` growth and do not add padding
   by accident.
3. Convert the controller into raw Part state in the matching
   `Stage*Control` helper called by `Engine::StageControlChange`.
4. Decide explicitly whether it is next-note or live. Most catalog controls
   are next-note: staging updates only the raw Program and returns false.
   Phasine CC 16 is the current sole live control: staging returns true,
   `PublishPartParameterTargets` publishes once for the dirty Part, and
   `VoiceSlot::ApplyPhasineBrightness` routes it to the concrete voice.
5. For a new live control, add a typed route through
   `PublishPartParameterTargets` and `VoiceSlot`; do not create a generic
   untyped parameter update or imply that pending replacements already have a
   general update contract.
6. Store evolving smoothers, integrators, envelopes, and other physical state
   on the concrete Machine voice, not in the shared Program or prepared start.

Do not make the MIDI byte the authoritative state. Convert it into the
parameter's physical or normalized domain in `Engine::StageControlChange`,
then publish the dirty Part through `PublishPartParameterTargets`. Immediate
`Engine::ControlChange` and the analog callback's staged transaction must
converge on the same path.

## Choose the conversion

Use a linear mapping only when perceptually and mathematically appropriate.
Frequency and time commonly need exponential mapping; enumerations need
explicit bins and no smoothing; bipolar controls need a defined center.

Clamp both the MIDI input-derived value and the raw-to-prepared receiving
boundary. This protects future non-MIDI control paths from assuming the MIDI
conversion already enforced the range. Compute note- and Part-invariant
transcendentals during bounded preparation, not in a render-reachable voice
start.

If two CCs intentionally alias one parameter, document the reason and keep
decode, diagnostics, probes, and the architecture table consistent.

## Implement smoothing coherently

Classify the parameter:

- **Fresh voice:** initialize immediately while the attack begins from zero.
- **Continuous audible:** set a target and process a bounded smoother only
  while it is moving.
- **Discrete musical step:** apply atomically at a defined boundary; do not
  smear an enum or topology choice.
- **Structural:** do not route through this lightweight path. Validate and
  stage a complete future transaction outside rendering.

Add a bounded smoother only when needed. Keep its physical evolution per voice
and include it in initialization, reset, fresh start, live target publication,
and `Process` while it is moving. Phasine's brightness offset is the current
reference implementation; do not assume every Machine exposes the same helper
names or can support a live control without re-preparing coupled recurrence
state.

If the parameter changes coupled filter or feedback state, smooth the physical
independent variables and recompute dependent terms. Never interpolate
derived coefficients merely because it is mechanically easy.

## Preserve slot-transition semantics

`VoiceSlot` owns a fixed-size `PreparedVoiceStart` for a pending replacement and
does not initialize that concrete DSP before the donor reaches exact zero.
Preserve that boundary. There is no general live-update route into a pending
start; define and test one explicitly if the parameter requires it.

Confirm:

- a live update reaches only matching active voices on the addressed Part;
- a cross-Part pending start remains silent until the old state reaches zero;
- an all-notes-off during the transition does not start the pending voice; and
- a stable voice pays no ongoing smoothing cost after convergence.

## Keep MIDI diagnostics truthful

Add the new controller to `IsEngineParameterController` in
`firmware/src/platform/midi_event.hpp` and the USB backend's controller
classification in `firmware/src/main.cpp`. If its raw MIDI conversion is
expensive, update `IsHighCostMidiEvent` and prove the analog bounds of 40 total
and 16 high-cost events still hold. Otherwise the engine may respond while
diagnostics or bounded event service describe a different workload.

Update the MIDI contract in `docs/midi-control-reference.md` and the runtime
contract in `docs/architecture.md`. Update `docs/bring-up.md` if the acceptance
workload or recommended Bitwig mapping changes.

Do not reuse diagnostic channel 16 CC 99–127 for synthesis control.

## Add verification

Extend `tests/engine_tests.cpp` and, where the concrete seam matters,
`tests/voice_slot_tests.cpp` to cover:

- minimum and maximum stability;
- active-voice propagation;
- fresh initialization;
- exact raw-to-prepared clamp or formula behavior;
- direct concrete voice versus prepared `VoiceSlot` equivalence where
  applicable;
- at-most-once final Part publication for a staged analog batch;
- bounded first-sample or event-boundary change when smoothing is required;
- convergence to the intended target;
- cross-Part pending replacement behavior when relevant.

Extend `tools/control_trajectory_probe.cpp` for a live parameter sweep or
abrupt event if the control can expose zippering, instability, or
discontinuities. Extend `tools/render_benchmark.cpp` when the parameter can
change render cost, and `tools/catalog_callback_benchmark.cpp` when conversion
or publication can change callback-boundary cost.

Run:

```sh
make test
build/host/control_trajectory_probe --self-test
build/host/render_benchmark
make firmware
make firmware-analog
git diff --check
```

Then use a controlled Seed3 session to automate the control at slow and fast
rates while watching render load, complete callback load in analog mode,
over-budget blocks, queue-service limits, event classification, and a direct
audio capture. Exercise both an isolated control and the broad multi-Part
fixture so preparation and smoothing costs are not conflated.

## Stop before inventing future schema

Do not encode UI ordering or raw CC numbers as a future patch schema. If the
accepted architecture still lacks persisted Programs, Performances, or stable
wire identities, keep that absence explicit. Introduce versioned identities
and migration policy as a separate design decision when persistence or
transactional patch transfer begins.
