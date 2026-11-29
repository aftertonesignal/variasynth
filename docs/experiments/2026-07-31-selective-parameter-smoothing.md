# Selective generic parameter smoothing — 2026-07-31

## Question

Can PhaseFold preserve its exact parameter trajectories and sound while
processing only the generic values that are actually moving, eliminating the
measured cost of updating ten smoothers after a one-parameter change?

This candidate addresses the source behavior isolated in
[`2026-07-31-phasefold-controller-isolation.md`](2026-07-31-phasefold-controller-isolation.md).
It does not change parameter mapping, transition duration, filter smoothing,
topology, antialiasing, voice count, clock, or MIDI service bounds.

## Control identity

- Base repository commit:
  `9931a9f240a4c0018603a267c9c40d626c3c7b04`
- Accepted firmware DSP basis:
  `010446c2c1c6d444a7d7516f3ae58e68a6a3396b`
- Current read-back-verified analog image:
  `884b8f81d5955cd993526fa3878d61d020e76a0c8f919e20d1e461ef588944f3`,
  126,404 bytes
- Device: Seed3 serial `200364500000`, 400 MHz, 48 kHz, 48-frame callback
- Last zero state: nine complete reports at 2% render/callback load,
  `CC 106 = 29`, `CC 107 = 95`, and zero deadline, queue-overflow, or
  resynchronization fault
- Float render control:
  `artifacts/render-selective-smoothing-control.wav`, SHA-256
  `6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f`
- DSP-probe control:
  `artifacts/selective-smoothing-control-dsp-probe.txt`, SHA-256
  `64d705ea371095eed15f917a8316821d81857e8be397605900b16d34ea09da3d`
- Three-pass benchmark control:
  `artifacts/render-benchmark-selective-control.txt`, SHA-256
  `cc875ed55595464231ecc7349561de494a772a0f91be1e704d0f7aea31eb0cca`

The benchmark's outer-run medians are 149.333 ns/frame for eight stable
voices, 166.777 ns/frame for eight voices with CC 17 moving, and
152.918 ns/frame for eight voices with CC 18 moving. Event application is
outside each timed ten-block render window.

## Candidate design

Add one fixed-width mask to each `PhaseFoldVoice`, with one bit for each of
the ten generic smoothed values: ratio, phase index, phase warp, edge mix,
ring mix, fold drive, filter morph, voice gain, pan left, and pan right.

After `ApplyParameters()` sets all targets, reconstruct the mask from
`NeedsSmoothing()` for those ten values. This necessarily retains any value
still moving from an earlier overlapping update. If the mask is nonzero,
retain the existing fixed 10 ms sample counter. In `Process()`, use ten fixed
bit tests and call `ProcessMoving()` only for set bits. At window completion,
snap the existing targets exactly and clear both counter and mask.

This remains fixed-cost: no allocation, loop, dynamic dispatch, graph change,
I/O, lock, retry, or unbounded work is introduced. Skipping an unset value is
mathematically and bitwise equivalent to the existing operation on that value,
because its current and target floats are already equal. Fresh start,
compatible retarget, incompatible replacement, pitch, velocity, envelope,
and topology-preserving filter behavior remain unchanged.

## Host and static gates

1. Add regression coverage for an overlapping sequence in which a second
   generic target changes before the first shared window ends. Require finite,
   bounded output and exact settled state behavior through the existing
   deterministic render/probe hashes.
2. `make test` and the ASan/UBSan suite must pass.
3. The candidate float WAV and DSP-probe text must match the control SHA-256
   values exactly.
4. Run three full `render_benchmark` passes. Use the median of the three
   printed eight-voice medians:
   - stable may not regress by more than 1% from 149.333 ns/frame;
   - moving CC 18 may not regress by more than 1% from 152.918 ns/frame; and
   - moving CC 17 must improve by at least 5% from 166.777 ns/frame.
5. Build USB, analog, and standalone 400 MHz variants. Record flash, SRAM,
   binary size, and SHA-256; the analog image must fit direct internal flash.
6. Inspect the analog Cortex-M7 path. The mask dispatch must remain ten fixed
   tests with no new call, division, backward branch, or data-dependent loop.
7. Audit reset, fresh-start snap, overlapping update, window completion, and
   every return path for coherent counter/mask state.

Any signal-identity, sanitizer, finite-state, lifecycle, fixed-bound, or
stable-cost failure rejects the candidate before hardware.

## Conditional Seed3 comparison

If all host and static gates pass:

1. enter ROM DFU and require exactly one internal-flash STM32 target;
2. flash only through `make flash-internal FLASH_VARIANT=analog
   ANALOG_FIXTURE=engine` and require byte-for-byte readback;
3. reset to normal mode, confirm `Variasynth Analog`, and panic all Parts;
4. repeat stable 1/4/6/8-slot holds;
5. repeat the standard dense transition fixture;
6. repeat 15-second isolated CC 17 and CC 18 soaks from their common state;
7. repeat the exact 60-second all-controller soak; and
8. panic and retain at least three complete zero-voice reports.

### Hardware dispositions

| Scope | Pass condition |
| --- | --- |
| Stable fast path | Eight-slot `CC 103` and `CC 100` at most 70%, no `CC 106` advance, lifecycle and faults pass |
| Dense transition | `CC 103` and `CC 100` at most 70%, no `CC 106` advance, deterministic steal and release pass |
| Selective fix | Isolated CC 17 `CC 103` and `CC 100` at most 70%, no `CC 106` or `CC 107` advance; CC 18 does not regress above 70% |
| Broad render closure | All-controller `CC 103` at most 70% and no `CC 106` advance |
| Broad callback closure | All-controller `CC 100` at most 70%; record expected service-limit behavior separately rather than hiding it |
| Integrity | No deadline miss, queue overflow, resynchronization, stuck voice, non-finite output, enumeration failure, or release failure |

The code-level selective fix may be accepted if its named stable, dense, and
isolated gates pass even if the deliberately bursty all-controller callback
fixture remains open. Broad automation closure requires both broad rows and
is not inferred from the narrower result. A load-only broad failure does not
require rollback of a bit-identical, otherwise accepted candidate; an
integrity, signal, or lifecycle failure does.

## Results

Two compiler layouts were screened; neither reached hardware.

### Natural cold-path layout

The fixed ten-bit mask, overlapping-update regression, exact WAV and DSP
probe, Release suite, and ASan/UBSan suite passed. The candidate outputs
retained the control hashes exactly. Three benchmark passes produced outer-
run medians of:

| Fixture | Control | Candidate | Change |
| --- | ---: | ---: | ---: |
| Eight stable voices | 149.333 ns/frame | 150.654 ns/frame | +0.885% |
| Eight voices, CC 17 moving | 166.777 ns/frame | 153.556 ns/frame | -7.927% |
| Eight voices, CC 18 moving | 152.918 ns/frame | 154.359 ns/frame | +0.942% |

All three timing gates passed. The raw benchmark is
`artifacts/render-benchmark-selective-candidate-prelayout.txt`, SHA-256
`3eedc8b2f0b24485f011bf720138ef3ad71b91d22ac9e14a3e60d881cde1300b`.

The 126,780-byte analog image hashed as
`2b0357ece0750f2919c07c40bd78dd4ff48dd8bef9f499908e2aacf8d3ce9859`.
`PhaseFoldVoice::Process()` occupied 0x74a bytes. GCC placed the bounded mask
block after the stable body and emitted one unconditional backward branch to
the common DSP continuation. This is a fixed control-flow merge, not a loop,
but it violates the predeclared literal no-new-backward-branch condition.
Screening therefore continued only to see whether a forward-only layout could
meet the same cost gates.

### Forced forward layout

Marking the moving mask block as the likely path kept the ten fixed tests in
source order and removed that backward merge. The candidate remained
bit-identical, and the 126,756-byte analog image hashed as
`dc75ab0aa9e514076bab41989445c6f5996aac549f80fdec6a7fd663bd75a982`.
It failed host cost decisively:

| Fixture | Control | Candidate | Change |
| --- | ---: | ---: | ---: |
| Eight stable voices | 149.333 ns/frame | 165.731 ns/frame | +10.981% |
| Eight voices, CC 17 moving | 166.777 ns/frame | 168.014 ns/frame | +0.742% |
| Eight voices, CC 18 moving | 152.918 ns/frame | 168.415 ns/frame | +10.135% |

Raw benchmark:
`artifacts/render-benchmark-selective-candidate.txt`, SHA-256
`291c7aad2701d9249e81a79cbd5e1b274507e68f29bf6cecf3ef24553c0c712b`.

## Gate disposition

| Condition | Disposition |
| --- | --- |
| Signal identity | **Passed** for both layouts |
| Release and sanitizer correctness | **Passed** before cost rejection |
| Overlapping-update regression | **Passed** |
| Natural host timing | **Passed** |
| Natural Cortex-path rule | **Failed** literal backward-branch gate |
| Forward-layout Cortex-path rule | **Passed** |
| Forward-layout host timing | **Failed** stable, generic-moving, and filter-moving gates |
| Embedded fit | **Passed** for both layouts |
| Seed3 comparison | **Not run** |

## Conclusion

This predeclared candidate is rejected and its source/test edits were fully
reverted. No flash occurred and the board remains on read-back-verified image
`884b8f81…44f3`.

The useful result is narrower: selective smoothing itself is bit-identical
and measurably cheaper when GCC preserves the stable fast path. The rejected
static proxy treated every backward branch as a loop, even though the emitted
edge was one unconditional merge executed at most once per sample. A successor
must predeclare the exact bounded control-flow distinction before
implementation; it may not retroactively reinterpret this experiment's gate.
