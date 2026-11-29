# Selective smoothing in a bounded cold helper — 2026-07-31

## Question

Can selective generic smoothing retain its exact-output and moving-cost
benefits while keeping mask dispatch out of the stable `Process()` body?

Two pre-hardware predecessors established the constraint:

- [the first candidate](2026-07-31-selective-parameter-smoothing.md) showed
  that forcing the moving block into the hot layout regresses stable cost by
  about 11%; and
- [the bounded-merge candidate](2026-07-31-selective-smoothing-cold-path.md)
  retained a 7.674% CC17 improvement but missed the 1% stable and filter-
  moving host gates.

Both were fully reverted. This document fixes a different code organization
before implementation.

## Identity and controls

- Base repository commit:
  `732153386faf17724276c120030867b1598d20d0`
- Firmware, device, image, float render, DSP probe, benchmark controls,
  parameter mask semantics, overlapping-update behavior, host thresholds,
  firmware variants, Seed3 fixtures, and layered acceptance rules remain
  exactly those defined by the first candidate
- The connected board remains in normal `Variasynth Analog` mode on read-back-
  verified image `884b8f81…44f3`; no rejected candidate was flashed
- No firmware or test source change is present at predeclaration

## Candidate design

Retain the fixed ten-bit per-voice mask and reconstruct it from
`NeedsSmoothing()` after every target update. Retain the existing fixed 10 ms
counter and exact snap semantics.

Move all mask-controlled advancement into one explicitly non-inlined private
helper. `Process()` performs one counter test; only the moving path makes one
direct call to that helper. After the helper returns, `Process()` loads the ten
current values once and continues through the unchanged synthesis body. The
stable path does not call or enter the helper.

The helper:

- contains exactly ten fixed bit tests;
- invokes only the existing inline multiply/add smoother update for set bits;
- decrements the shared counter once;
- snaps targets and clears the mask exactly when the counter reaches zero; and
- contains no allocation, I/O, lock, division, retry, indirect dispatch, or
  loop.

Moving the state update before the local loads is signal-identical to the
existing sequence: the old path loads each current value and then replaces it
with `ProcessMoving()`; the helper path performs that same state update first
and then loads the resulting value. Unset values already have current equal to
target.

## Host and static gates

All prior signal and cost thresholds remain binding:

1. Release and ASan/UBSan tests pass, including overlapping generic updates.
2. Candidate WAV and DSP-probe hashes exactly match
   `6a5722d9…a6d6f` and `64d705ea…da3d`.
3. Across three benchmark passes, eight stable and moving CC18 medians regress
   no more than 1% from 149.333 and 152.918 ns/frame; moving CC17 improves at
   least 5% from 166.777 ns/frame.
4. Cortex disassembly shows one conditional entry and at most one direct call
   from `Process()` to the named helper. The stable path does not call it.
5. The helper has ten fixed tests and no call, division, backward edge,
   indirect branch, retry, or loop. It returns once to the common path.
6. Reset, fresh start, no-op update, overlapping update, completion, and every
   snap clear counter and mask coherently.
7. USB, analog, and standalone images fit and are hashed; per-voice state and
   linker SRAM changes are recorded.

Any signal, sanitizer, stable-cost, filter-control, helper-bound, or embedded-
fit failure stops before hardware.

## Conditional hardware gates

If host and static gates pass, use the exact guarded/read-back flash workflow
and repeat stable 1/4/6/8, dense, isolated CC17, isolated CC18, the 60-second
all-controller workload, and final panic. Apply the same code-level selective-
fix versus broad-automation dispositions from the first candidate. Inherited
counters are compared from each observed starting value; no absolute-zero
assumption is allowed.

## Results

Rejected before embedded build or hardware.

The candidate added the declared ten-bit mask and overlapping-update
regression, then moved the fixed mask dispatch into one non-inlined helper.
Release tests and ASan/UBSan passed. The five-second float render remained
bit-identical to its control at SHA-256
`6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f`.

The DSP-probe hash did not remain exact. Its candidate artifact,
`artifacts/selective-smoothing-helper-dsp-probe.txt`, hashed as
`cdd9a22fef644d463136ae0fbbaafd207eacba341cdee4dd412f30ef140452ad`.
The only printed difference was the CC 16 stress measurement:

- event-boundary delta changed from `0.013815` to `0.013814`; and
- maximum other delta changed from `0.034758` to `0.034759`.

This one-millionth-scale difference is not evidence of an audible defect, but
the experiment predeclared exact probe identity. That gate therefore failed
without post-result reinterpretation.

Three host benchmark passes were retained as diagnostic evidence after the
signal gate failed. The raw output is
`artifacts/render-benchmark-selective-helper.txt`, SHA-256
`5725842b00b089caef29ed2e9150cd019a6ef78d4480afe27ef7d4d0af7cc4ff`.
The median of the three printed medians was:

| Fixture | Control | Candidate | Change | Gate |
| --- | ---: | ---: | ---: | --- |
| Eight stable voices | 149.333 ns/frame | 152.136 ns/frame | +1.877% | **Failed** |
| Eight voices, CC 17 moving | 166.777 ns/frame | 157.726 ns/frame | -5.427% | Passed |
| Eight voices, CC 18 moving | 152.918 ns/frame | 155.542 ns/frame | +1.716% | **Failed** |

The helper retained the intended moving-CC17 benefit, but it failed both
non-regression controls in addition to the exact DSP-probe gate. Static Cortex
inspection, embedded variants, and the conditional Seed3 comparison were not
run because they could not change this disposition. The firmware and test
edits were fully reverted; the board remains on read-back-verified image
`884b8f81…44f3`.
