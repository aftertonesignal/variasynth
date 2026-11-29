# Radian lookup reciprocal evaluation — 2026-07-31

## Question

Can the two constant `2*pi` divisions performed by PhaseFold's ADAA sine
folder on every output sample be replaced by a precomputed reciprocal without
materially changing the mathematical transfer, while recovering enough
repeated per-slot cost to justify a Seed3 compute-gate trial?

This is an evaluation experiment, not a cheaper synthesis topology. The ADAA
difference quotient, fold drive, table, interpolation, oversampling,
decimation, filter, and voice lifecycle remain unchanged.

## Predeclared fixture

### Identity and observed target

- Control source commit:
  `100c07b6b2d7d9f04cd71423193c35e756e27ee7`
- Worktree before this record: dirty only with the completed, rejected
  carrier-phase normalization experiment record
- libDaisy:
  `9498417add4a4c76bc10737d5e9f43750a4da639` (`v8.1.0`)
- TinyUSB:
  `dae3f9a366bfcddbf9dcf1b48d7500286a849539` (`0.21.0`)
- Host: macOS 26.5.2 build 25F84, Apple clang 21.0.0, CMake 4.1.2,
  Release profile
- Control render:
  `artifacts/render-radian-division-control-100c07b.wav`
- Control render SHA-256:
  `6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f`
- Current connected device: USB and CoreMIDI product `Variasynth Analog`
- Last read-back-verified device image remains the 126,460-byte analog
  baseline
  `3ac9b3415a8a5f53de61d4ce9580d0a51c78e170f5eb0caffb00758ec1ad1768`.

Generated Cortex-M7 disassembly of the current Release image shows one
`vdiv.f32` by the `2*pi` literal in `LookupCosRadians()` for each oversampled
ADAA pass. Because PhaseFold runs two passes per output sample, that constant
division executes twice per active slot per sample. The separate ADAA
difference quotient remains mathematically variable and is not in scope.

The three fresh control eight-voice host medians are 148.609, 149.767, and
149.794 ns/frame. Their median is 149.767 ns/frame. Host timing screens cost
direction only; the Cortex-M7 gate remains definitive.

### Independent variable

Define one compile-time single-precision reciprocal of `2*pi` and implement
`LookupRadians()` and `LookupCosRadians()` by multiplication instead of
runtime division. No other arithmetic, table access, branch, or state changes.

The ADAA input is bounded by accepted PhaseFold state: the interpolated source
is bounded to approximately `[-1, 1]` and fold drive to `[1, 10]`, so the
radian lookup domain under test is `[-10, 10]`. Candidate regressions must use
the original explicit-division lookup as their independent reference rather
than calling the changed helper on both sides.

### Host procedure and numeric gates

1. Add the reciprocal evaluation and independent division-reference tests.
2. Sweep at least 131,073 radian values over `[-10, 10]`; require lookup
   amplitude error no greater than `2e-6`.
3. Run the existing 12,000-sample modulated ADAA fixture against an explicit
   division-based reference; require maximum folder-output error no greater
   than `1e-4` and finite output throughout.
4. Run `make test` and `build/host/dsp_probe`.
5. Render
   `artifacts/render-radian-reciprocal-candidate.wav` with
   `build/host/render_demo`.
6. Compare the original float WAVs without normalization or resampling. The
   full-render null must have peak absolute amplitude no greater than `1e-4`
   and RMS no greater than `-120 dBFS` in either channel.
7. Run three complete `build/host/render_benchmark` passes. The median of the
   three eight-voice medians must improve by at least 5% from the 149.767
   ns/frame control.
8. Run the AddressSanitizer/UndefinedBehaviorSanitizer suite.
9. Build USB, analog, and standalone release firmware and record their sizes,
   SRAM use, and SHA-256 values.
10. Confirm in Cortex-M7 disassembly that the two constant `2*pi` divisions
    became multiplication while the variable ADAA quotient remains.

No listening claim is needed if the numeric gates pass: this candidate changes
only single-precision evaluation rounding and its full-render null is required
to remain below the declared limits. Failure of either null gate rejects the
candidate regardless of speed.

### Real-time and lifecycle gates

The strict path must remain fixed-cost and allocation-free, with no I/O,
locks, exceptions, unbounded loops, graph work, or ninth Structure. Parameter
smoothing, note lifecycle, finite-value behavior, phase wrapping, filter
coherence, output balance, and the PhaseFold topology must remain unchanged.

Passing host and artifact gates authorizes only the same controlled analog
400 MHz, 48 kHz, 48-frame, one/four/six/eight held-slot comparison defined in
[`2026-07-30-seed3-render-cost.md`](2026-07-30-seed3-render-cost.md). The
candidate must be flashed through the guarded path after exactly one ROM-DFU
target is verified and read back byte for byte.

The Seed3 compute gate passes only when stable eight-slot `CC 103` is at most
70%, `CC 106` does not advance during the held interval, all requested voice
counts and final zero are observed, and `CC 99`, `CC 105`, `CC 107`, and
`CC 114` remain zero. Failure requires exact baseline rollback. `CC 103` and
`CC 106` exclude PCM conversion, USB work, and other main-loop work.

## Results

The 131,073-point radian lookup sweep passed its `2e-6` amplitude-error and
finite-value gates. The independent 12,000-sample ADAA comparison did not:
its maximum folder-output error against the original division definition was
`0.00242978`, more than 24 times the predeclared `1e-4` limit.

The Release test suite therefore failed at the numeric gate. Per the
predeclared rule, screening stopped before DSP-probe acceptance, full-render
null analysis, timing comparison, sanitizers, embedded builds, or any Seed3
change. The reciprocal source and its temporary regressions were removed;
the retained firmware returned to the already verified division evaluation.

## Gate disposition

| Condition | Disposition |
| --- | --- |
| Radian lookup error | **Passed** |
| ADAA output error | **Failed** at `0.00242978` maximum |
| Full-render null | **Not run** |
| Host correctness and sanitizers | **Failed** at the predeclared numeric regression; later checks stopped |
| Host cost direction | **Not run** |
| Embedded artifacts and disassembly | **Not run** |
| Real-time and lifecycle audit | **Passed** for bounded execution; no retained source change |
| Conditional Seed3 compute gate | **Not run** |

## Conclusion and next pivot

Replacing the lookup's constant division with a rounded reciprocal is not an
evaluation-transparent ADAA optimization under the declared tolerance. The
lookup error itself is small, but the antiderivative difference quotient can
amplify the changed cosine rounding. The candidate is rejected without using
speed to excuse that signal error.

The next candidate should preserve table interpolation bit for bit and remove
integer address work instead: duplicate the periodic table endpoint and use a
unit-phase lookup without index masks only at callers whose phase is already
proven in `[0, 1)`. This retains the existing division and ADAA definition.
