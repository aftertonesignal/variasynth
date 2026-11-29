# Catalog lifecycle fixture split — 2026-08-01

**Status:** host tooling accepted at `ea5a4d7`; hardware untouched

## Question

Can the rejected checkpoint's overloaded `matrix` fixture be replaced by two
unambiguous fixed modes: one that reproduces the exact rapid MIDI workload that
reached 79% complete-callback load and full scale, and one that can prove the
25-cell replacement semantics only when every cell measurably returns to zero?

This slice changes host tooling and operator documentation only. It does not
change CC 123 product semantics, add a fixture-only hard stop, change a
Structure, select a new firmware candidate, or authorize a board write.

## Entry identity and corrected map

- Source base: `efc999d` (`docs: close the Stringline activation experiment`)
- Shared selection authority: `0be0a4a`
- Firmware CC 119 bands and fixed representatives:
  - PhaseFold `0..25`, representative 12;
  - Modaline `26..51`, representative 38;
  - Phasine `52..77`, representative 64;
  - Stringline `78..103`, representative 90; and
  - Glassine `104..127`, representative 116.
- Hardware: not inventoried or contacted. Seed 1 and Seed 2 remain in the exact
  states declared by `HANDOFF.md`.

The previous sender duplicated both raw values and lifecycle flags, swapping
Phasine with Stringline. The shared typed map has already removed that defect.
This experiment must not reintroduce a second value/policy table in executable
fixture code.

## Frozen rapid fixture

The old ambiguous name `matrix` is removed. `matrix-rapid` preserves the exact
MIDI bytes, selection-band order, and pacing of the rejected hardware run while
printing the corrected Structure names:

1. send CC 123 to all four Parts and wait 1,000 ms;
2. iterate donor and recipient in the historical physical order PhaseFold 12,
   Modaline 38, Phasine 64, Stringline 90, Glassine 116;
3. for each of 25 cells, select the donor on four Parts, wait 100 ms, fill eight
   slots, wait 150 ms, select the recipient on Part 1, wait 50 ms, send the
   ninth note, wait 100 ms, send four-Part CC 123, and wait 250 ms; and
4. after the last cell, wait 2,000 ms.

The scheduled duration remains exactly 19,250 ms. This is a rapid stress, not
an isolated semantic proof. Released tails may overlap, and compatible,
incompatible, and steal deltas are observations rather than fixed semantic
expectations. A future hardware run must retain the existing 70% render and
complete-callback limits, finite/fault gates, unclipped full-polyphony gate, and
listener disposition. Renaming the workload cannot turn its earlier failure
into a pass.

## Frozen isolated fixture

`matrix-isolated` uses the same 25 actual donor/recipient pairs and activation
sequence but separates them with a declared zero-settle window:

1. send four-Part CC 123 and wait 4,000 ms before the first cell;
2. for each cell, select the donor on four Parts, wait 100 ms, fill eight slots,
   wait 150 ms, select the recipient on Part 1, wait 50 ms, send the ninth note,
   and retain a 100 ms commit window;
3. send four-Part CC 123 and wait 4,000 ms before starting the next cell; and
4. print and flush a numbered begin and cleanup marker with milliseconds since
   fixture start so a synchronized diagnostic capture can align every window.

The scheduled duration is exactly 114,000 ms. Four seconds is a controlled
default-state observation window, not an assertion that CC 123 is a hard mute.
The fixture is accepted as isolated only if the hardware capture shows at least
two consecutive complete reports with zero active voices in every cleanup
window before the following cell begins. Any non-zero window makes the semantic
run inconclusive and does not get repaired by relabeling it as stress.

Given proved zero entry for every cell, the expected aggregate deltas are 225
note-ons, 125 Structure-selection CCs, 25 steals, one compatible PhaseFold-to-
PhaseFold retarget, 24 incompatible replacements, and final active count zero.
Those expectations remain separate from the rapid fixture.

## Host gates

Before this tool change is accepted:

- `midi_probe` gains a no-device self-test registered with CTest;
- the self-test independently checks all five display names, representative
  values, lifecycle classes, historical rapid order, both exact durations, and
  rejection of the ambiguous bare `matrix` name;
- fixture execution derives selection values and gated policy only from the
  shared typed authority;
- release and ASan/UBSan host suites pass;
- USB and analog firmware builds remain clean even though firmware behavior is
  unchanged; and
- `git diff --check` passes.

No MIDI send, reset, DFU transition, flash, audio capture, or listener action is
part of this host slice. A new Seed 1 checkpoint requires its own later
predeclaration after these gates pass and the current handoff is reconciled.

## Host result

Commit `ea5a4d7` implements the frozen split. `matrix-rapid` uses the exact
historical physical order and 19,250 ms schedule while printing corrected
Structure names. `matrix-isolated` uses the declared 114,000 ms schedule and
flushes numbered begin/cleanup markers with elapsed milliseconds. The bare
`matrix` name fails closed.

The new no-device `midi_probe_self_test` independently checks:

- all five `StructureId`, display-name, representative-value, and lifecycle
  tuples, including Phasine 64/gated and Stringline 90/natural-tail;
- historical rapid order 12, 38, 64, 90, 116;
- exact scheduled durations 19,250 and 114,000 ms;
- acceptance of all five explicit fixture names; and
- rejection of the ambiguous old `matrix` name.

Release and ASan/UBSan suites both pass 10/10. USB and analog firmware builds
pass, and `git diff --check` is clean. The firmware builds are unchanged
controls: this commit edits only the host sender and its build-time self-test.

## Disposition

The fixture split is accepted for later use. It does not accept the rejected
firmware candidate or settle how a PhaseFold-containing historical control
relates to the four-Machine product image. That sequencing question must be
answered from the checkpoint telemetry and D-033 before another hardware
predeclaration. Neither Seed was inventoried, reset, sent MIDI, placed in DFU,
or written during implementation and verification.
