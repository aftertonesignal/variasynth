---
name: variasynth-experiment-record
description: >
  Design and document a reproducible Variasynth engineering experiment with a
  single question, controlled fixture, source and firmware identity, host and
  hardware conditions, raw artifacts, objective measurements, listener
  observations, gate disposition, bounded inference, and next pivot. Use for
  "run an experiment", "benchmark", "measure polyphony", "investigate
  crackle", "compare builds", "soak test", "record results", "update the
  journal", "write the handoff", "acceptance test", or any hardware or DSP
  claim that needs evidence.
---

# Experiment record

Make an experiment useful to a future agent who did not witness it. Preserve
the failed hypotheses and controls that narrow the next step.

## Ask one bounded question

Write a question whose answer changes a decision. Examples:

- Does the exact Bitwig clip's largest boundary step follow a recognized MIDI
  event?
- Does stable-path smoothing recover 30% headroom at eight slots?
- Does two-times oversampling reduce a named alias metric enough to justify
  its cost?

Avoid questions such as "does it sound better?" without a comparison,
listener protocol, level match, and decision criterion.

## Predeclare the fixture and gates

Record before the run:

- independent variable;
- fixed variables;
- control or baseline;
- exact MIDI or audio fixture;
- duration and repetition count;
- objective metrics;
- subjective listening question;
- pass, fail, and inconclusive conditions; and
- rollback or next-pivot rule.

Change one causal variable at a time where practical. If the DAW event
sequence is suspected, a generic arpeggio is a control, not a replacement for
the exact failing clip.

## Identify every layer

Record:

- Git commit and dirty-worktree status;
- submodule revisions;
- compiler and build profile;
- firmware size and SHA-256;
- whether that hash was only built or verified by device readback;
- Seed3 clock profile;
- USB format and render quantum;
- host OS, DAW, sample format, buffer, aggregate-device state, and routing;
- Part, slot, Program or Structure state;
- probe command line; and
- capture filename and sidecar filename.

For a deployment experiment, also record the bootloader binary hash and
compatibility basis, ROM-DFU recovery image, application placement, vector and
text addresses, linker script, update address, boot time, and whether integrity
was established by readback or by a weaker named mechanism.

Do not label a capture with a source hash unless that same image was verified
on the device before the capture.

## Preserve raw artifacts without committing them

Put WAV, CSV, telemetry dumps, and verbose logs under ignored `artifacts/`.
Use descriptive names containing the fixture and abbreviated image hash when
known.

Commit:

- filenames;
- commands;
- durations;
- sample counts;
- hashes when useful;
- derived measurements;
- relevant excerpts or summaries; and
- the reason a raw artifact was accepted, rejected, or superseded.

Do not normalize, trim, resample, or otherwise transform an acceptance
capture without preserving and identifying the original.

## Separate evidence classes

Use distinct subsections or sentences:

- **Observed:** direct counters, waveform measurements, enumeration, listener
  report.
- **Control result:** what happened under the comparison fixture.
- **Inference:** causes supported or ruled against within stated limits.
- **Unresolved:** alternatives the evidence cannot distinguish.
- **Decision:** accepted change, rejected candidate, or next instrument.

Do not turn absence of evidence into evidence of absence. For example, zero
rejected queue writes and service-limit hits rule against those mechanisms
for the observed interval; they do not prove all future USB transport is
robust.

## Combine objective and subjective audio evidence

For a reported artifact, capture:

- exact frame count and duration;
- callback count and sizes;
- sample-time gaps and capture overflow;
- NaN, infinity, full-scale, silence, repeated-frame, and DC checks;
- peak and RMS by channel;
- maximum within-callback and callback-boundary deltas;
- clusters, cadence, and render-quantum position;
- device telemetry during the same interval; and
- listener callouts mapped with delivery latency accounted for.

Use a sample delta to locate and compare events, not as a universal
psychoacoustic click threshold.

For sound-quality comparison, level-match, preserve both renders, randomize or
blind when practical, and distinguish preference from defect detection.

## Record resource evidence

For render-path work, include:

- one-, four-, and eight-slot load where applicable;
- maximum CC 103, not an average alone;
- CC 106 over-budget increments;
- flash and SRAM use; and
- the exact active automation workload.

Read the backend-specific table in `docs/architecture.md` rather than using a
remembered CC meaning. In both backends, CC 103 and CC 106 cover
`Engine::Render` plus adjacent step-event bookkeeping, not total MCU load.

For USB audio, also record FIFO depth, zero-length completions, rejected
whole-packet writes, unexpected packet sizes, bounded audio-service hits, and
sustained stream continuity.

For analog audio, also record:

- CC 100 complete-callback load and CC 98 complementary non-render work;
- CC 101 MIDI event-queue high-water and CC 122 maximum applied batch;
- CC 99 callback deadline misses;
- CC 105 MIDI event-queue overflows;
- CC 107 bounded event-service hits; and
- CC 114 four-Part resynchronizations.

Passing requires the named worst case to retain at least 30% measured peak
render headroom and, for analog mode, complete-callback headroom unless an
explicit decision record changes that target. Counter values must be compared
with their initial state; modulo-128 equality alone does not prove no movement
across a long run.

## Maintain the document roles

Use:

- `docs/experiments/YYYY-MM-DD-<slug>.md` for complete evidence and gate
  history;
- `JOURNAL.md`, when present, for the chronological human
  narrative and lessons;
- `HANDOFF.md`, when present, for current operational truth
  and the next action;
- `docs/architecture.md` for accepted implemented contracts; and
- the charter, with its entry in `docs/decisions.md`, for
  product-direction changes.

Board-specific USB serial numbers do not go in a tracked record. Use the
aliases defined in `docs/experiments/README.md`.

Do not bury the current next step only in a long journal or copy volatile
device hashes into evergreen skills.

## Close with a gate table

For each predeclared condition, write one of:

- **Passed**
- **Failed**
- **Inconclusive**
- **Not run**

Then state:

1. the narrow conclusion;
2. what it does not establish;
3. which hypothesis is now stronger or weaker;
4. the next smallest experiment that discriminates remaining causes; and
5. whether source, firmware, documentation, or device state should change.

If a candidate improves transitions but retains the exact reported burst or
misses the CPU gate, record both results and reject the fix claim.
