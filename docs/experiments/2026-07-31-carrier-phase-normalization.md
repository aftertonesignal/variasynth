# Bounded carrier-phase normalization — 2026-07-31

## Question

When layered on the positive-phase lookup candidate, does replacing the
general signed phase normalization used only by PhaseFold's provably bounded
carrier phase preserve the rendered output exactly and remove enough repeated
per-slot work to justify another Seed3 eight-slot trial?

This experiment does not change PhaseFold's topology, antialiasing, parameters,
slot target, clock profile, or deployed device image. It screens one evaluation
change before any flash.

## Predeclared fixture

### Identity and control

- Control source commit:
  `100c07b6b2d7d9f04cd71423193c35e756e27ee7`
- Worktree before this record: clean
- libDaisy:
  `9498417add4a4c76bc10737d5e9f43750a4da639` (`v8.1.0`)
- TinyUSB:
  `dae3f9a366bfcddbf9dcf1b48d7500286a849539` (`0.21.0`)
- Host: macOS 26.5.2 build 25F84, Apple clang 21.0.0, CMake 4.1.2,
  Release profile
- Control render:
  `artifacts/render-carrier-phase-control-100c07b.wav`
- Control render SHA-256:
  `6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f`
- Current connected device: USB and CoreMIDI product `Variasynth Analog`
- Last read-back-verified device image remains the 126,460-byte analog
  baseline
  `3ac9b3415a8a5f53de61d4ce9580d0a51c78e170f5eb0caffb00758ec1ad1768`;
  enumeration alone is not used to re-prove that image.

The control's three consecutive eight-voice host medians were 148.282,
148.572, and 149.042 ns/frame. These macOS results are a screening control,
not Cortex-M7 acceptance evidence.

### Independent variable

Add a dedicated sine-table lookup for a phase already proven to lie within
one cycle below zero and one cycle above one. It will normalize with bounded
comparisons and one add or subtraction only when required, then use the
existing positive-phase interpolation. Only the PhaseFold carrier lookup may
use it.

For accepted parameter and smoother state, the carrier phase is bounded by:

```text
0 <= primary phase < 1
-0.75 <= phase index * modulator <= 0.75
-0.12 <= phase warp * self warp <= 0.12
-------------------------------------------------
-0.87 <= carrier phase < 1.87
```

The general signed lookup remains unchanged for ADAA and every caller without
this bound. The candidate must add a regression covering at least the full
`[-0.875, 1.875]` interval and require exact agreement with the general
lookup.

### Host and artifact procedure

1. Add only the bounded lookup, its carrier call site, and its regression.
2. Run `make test` and `build/host/dsp_probe`.
3. Render
   `artifacts/render-carrier-phase-bounded-candidate.wav` with
   `build/host/render_demo`.
4. Require its SHA-256 to match the control render exactly.
5. Run three complete `build/host/render_benchmark` passes and compare the
   one-, four-, six-, and eight-voice medians with the control.
6. Run the AddressSanitizer/UndefinedBehaviorSanitizer suite.
7. Build USB, analog, and standalone release firmware; record sizes and
   SHA-256 values.

### Screening gates

| Condition | Pass condition |
| --- | --- |
| Bound validity | Dense regression over `[-0.875, 1.875]` exactly matches the general lookup |
| Signal identity | Candidate WAV is byte-for-byte identical to the control |
| Host correctness | Release tests, DSP probe, and sanitizer tests pass |
| Host cost direction | Eight-voice median improves in at least two of three complete candidate runs and the three-run median improves by at least 1% |
| Embedded artifacts | All three release variants build and their flash/SRAM use and hashes are recorded |
| Real-time audit | No allocation, I/O, lock, exception, unbounded loop, lifecycle change, or ninth Structure is introduced |

Failure of signal identity, correctness, or bound validity rejects the
candidate. An ambiguous or slower host result reverts the source change rather
than flashing it. Passing these gates only authorizes a controlled hardware
comparison; it does not accept the optimization.

### Conditional hardware gate

If host screening passes, the candidate hardware run will use the same analog
400 MHz, 48 kHz, 48-frame, one/four/six/eight held-slot fixture and report
selection rules recorded in
[`2026-07-30-seed3-render-cost.md`](2026-07-30-seed3-render-cost.md).
It must be built from the recorded candidate source, flashed only through the
guarded internal-flash path after exactly one ROM-DFU target is verified, and
read back byte for byte.

The candidate passes the compute gate only when the stable eight-slot maximum
`CC 103` is at most 70%, `CC 106` does not advance during the held interval,
all requested voice counts and final zero are observed, and `CC 99`, `CC 105`,
`CC 107`, and `CC 114` remain zero. `CC 103` and `CC 106` cover render plus
adjacent step bookkeeping, not PCM conversion, USB work, or the complete main
loop. Failure requires rollback to the read-back-verified baseline image.

## Results

The dense bound regression passed, all Release tests passed, and the DSP probe
completed without changing its output hash. The candidate render was
byte-for-byte identical to the control:

| Artifact | SHA-256 |
| --- | --- |
| `artifacts/render-carrier-phase-control-100c07b.wav` | `6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f` |
| `artifacts/render-carrier-phase-bounded-candidate.wav` | `6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f` |
| `artifacts/carrier-phase-bounded-dsp-probe.txt` | `64d705ea371095eed15f917a8316821d81857e8be397605900b16d34ea09da3d` |

The host cost screen failed at the eight-voice condition:

| Run | Control eight-voice median | Candidate eight-voice median |
| ---: | ---: | ---: |
| 1 | 148.282 ns/frame | 152.552 ns/frame |
| 2 | 148.572 ns/frame | 153.946 ns/frame |
| 3 | 149.042 ns/frame | 154.310 ns/frame |

The median of the three medians moved from 148.572 to 153.946 ns/frame, a
3.62% regression. The candidate's one-, four-, and six-voice medians ranged
from 21.796–22.144, 75.059–75.498, and 109.162–110.032 ns/frame respectively,
but improvement away from the named worst case cannot satisfy the gate.

The added branch formulation therefore preserved signal identity but did not
provide a useful host screening direction. Per the predeclared rollback rule,
the source and regression changes were removed without building embedded
artifacts or flashing the Seed3. Sanitizer coverage was not repeated because
the earlier release checks were sufficient to reject this cost candidate and
the retained source returned to its already verified state.

## Gate disposition

| Condition | Disposition |
| --- | --- |
| Bound validity | **Passed** |
| Signal identity | **Passed** |
| Host correctness | **Passed** for Release tests and DSP probe; sanitizer repetition stopped after cost rejection |
| Host cost direction | **Failed** |
| Embedded artifacts | **Not run** |
| Real-time audit | **Passed** for the bounded candidate; no retained source change |
| Conditional Seed3 compute gate | **Not run** |

## Conclusion and next pivot

Replacing the carrier's general normalization with adjacent-cycle branches is
not a viable next candidate. The result weakens the hypothesis that removing
another whole-phase extraction automatically improves the compiled hot path;
branch shape and code generation matter more than the source-level operation
count suggests.

The retained firmware source remains the positive-phase candidate from
`9e3edf8`, while the deployed board remains on the read-back-verified analog
baseline. The next screen should inspect the generated Cortex-M7 code and
target a larger repeated operation—most plausibly the ADAA folder or stable
per-sample control/filter bookkeeping—rather than adding another lookup
special case. No device or product decision changes.
