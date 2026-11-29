# Unit-phase endpoint lookup — 2026-07-31

## Question

When layered on the positive-phase source candidate, can a duplicated periodic
sine-table endpoint remove repeated index masking from proven unit-phase
lookups, preserve every rendered bit, and recover the remaining Seed3
eight-slot margin?

This experiment changes table storage and addressing only. It does not change
the sine samples, interpolation, phase normalization, oscillator equations,
ADAA definition, oversampling, filter, parameters, slot target, or clock.

## Predeclared fixture

### Identity and rationale

- Control source commit:
  `100c07b6b2d7d9f04cd71423193c35e756e27ee7`
- Worktree before this record: dirty only with the two completed, rejected
  2026-07-31 optimization experiment records
- libDaisy:
  `9498417add4a4c76bc10737d5e9f43750a4da639` (`v8.1.0`)
- TinyUSB:
  `dae3f9a366bfcddbf9dcf1b48d7500286a849539` (`0.21.0`)
- Host: macOS 26.5.2 build 25F84, Apple clang 21.0.0, CMake 4.1.2,
  Release profile
- Float-WAV control:
  `artifacts/render-radian-division-control-100c07b.wav`
- Control SHA-256:
  `6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f`
- Fresh control eight-voice host medians: 148.609, 149.767, and
  149.794 ns/frame; three-run median 149.767 ns/frame
- Last read-back-verified device image: 126,460-byte analog baseline
  `3ac9b3415a8a5f53de61d4ce9580d0a51c78e170f5eb0caffb00758ec1ad1768`

The current interpolation masks both the current and next table index even
after `LookupPhase()` has normalized the phase into `[0, 1)`. Generated
Cortex-M7 code contains two `ubfx` mask operations for each such lookup.
Within every oversampled PhaseFold pass, the modulator is also already in
`[0, 1)`, while the self-warp lookup intentionally spans `[0, 2)` and must
retain periodic masking.

The expected steady path removes six masks per oversampled pass—two each from
the modulator, carrier, and ADAA cosine lookups—or twelve masks per active slot
per output sample. At eight slots and 48 frames that is 4,608 fewer mask
instructions per render block before secondary compiler effects. This static
count motivates a hardware trial but is not performance evidence by itself.

### Independent variable

1. Store one extra sine-table value at index 2048, exactly equal to index 0.
2. Add a unit-phase interpolator whose documented precondition is
   `0 <= phase < 1`; it directly reads `index` and `index + 1` without masks.
3. Have the general signed lookup call the unit-phase interpolator only after
   its existing normalization.
4. Use the unit-phase interpolator for the wrapped PhaseFold modulator only.
5. Retain the masked positive lookup for self-warp and every phase not proven
   to satisfy the unit interval.

The modulator bound follows from its stored phase starting non-negative and
the fixed two-subtraction wrap that has already been regression-tested over
the accepted note, bend, ratio, and two-times-rate domain.

### Host and artifact procedure

1. Add a 65,536-point regression over `[0, 1)` requiring the unit and masked
   interpolators to agree exactly, including samples approaching the periodic
   endpoint.
2. Run `make test` and `build/host/dsp_probe`.
3. Render `artifacts/render-unit-phase-endpoint-candidate.wav` and require its
   SHA-256 to equal the control exactly.
4. Run three complete `build/host/render_benchmark` passes. Because the target
   operations are single-cycle integer address operations on Cortex-M7, the
   host gate is no more than 1% regression in the median of the three
   eight-voice medians; a host improvement is recorded but not required.
5. Run AddressSanitizer/UndefinedBehaviorSanitizer tests.
6. Build USB, analog, and standalone Release images and record sizes, SRAM
   use, and SHA-256 values.
7. Inspect Cortex-M7 disassembly and require removal of the expected unit-path
   masks without adding division, calls, loops, or an out-of-range read.

### Gates

| Condition | Pass condition |
| --- | --- |
| Table identity | Endpoint equals index 0 and unit/masked lookups match exactly over the dense fixture |
| Signal identity | Candidate float WAV is byte-for-byte identical to control |
| Host correctness | Release tests, DSP probe, and sanitizer tests pass |
| Host cost safety | Three-run eight-voice median regresses by no more than 1% |
| Embedded artifact | All variants build; exact size, memory, and hashes recorded |
| Cortex path | Expected masks are absent from unit lookups; no new unbounded or unsafe work |
| Real-time and lifecycle | No allocation, I/O, locks, exceptions, lifecycle change, or ninth Structure |

Passing these gates authorizes the same analog 400 MHz, 48 kHz, 48-frame,
one/four/six/eight held-slot fixture and report-selection rules in
[`2026-07-30-seed3-render-cost.md`](2026-07-30-seed3-render-cost.md). The
candidate must be flashed only through the guarded internal path after exactly
one ROM-DFU target is verified and read back byte for byte.

The Seed3 compute gate passes only when stable eight-slot `CC 103` is at most
70%, `CC 106` does not advance during the held interval, all requested voice
counts and final zero are observed, and `CC 99`, `CC 105`, `CC 107`, and
`CC 114` remain zero. `CC 103` and `CC 106` exclude PCM conversion, USB work,
and other main-loop work. Failure requires exact rollback to the verified
analog baseline.

## Results

### Host identity and correctness

The 65,536-point unit-phase regression passed with zero difference from the
masked interpolator, including the interval whose next sample is the
duplicated endpoint. Release tests, the complete DSP probe, and the
AddressSanitizer/UndefinedBehaviorSanitizer test build passed.

The five-second float render remained byte-for-byte identical:

| Artifact | SHA-256 |
| --- | --- |
| `artifacts/render-radian-division-control-100c07b.wav` | `6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f` |
| `artifacts/render-unit-phase-endpoint-candidate.wav` | `6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f` |
| `artifacts/unit-phase-endpoint-dsp-probe.txt` | `64d705ea371095eed15f917a8316821d81857e8be397605900b16d34ea09da3d` |

The candidate source is based on commit `100c07b6…ee7`; before an identifying
candidate commit, the diff limited to the two DSP headers and regression test
hashes as
`781ece48a6fcfcccda4fa47950b2a913c723c672906ee408cc9ae509d8d62abd`.
The exact accepted source and regression change was subsequently committed as
`010446c2c1c6d444a7d7516f3ae58e68a6a3396b`.

### Host timing

| Run | Control eight-voice median | Candidate eight-voice median |
| ---: | ---: | ---: |
| 1 | 148.609 ns/frame | 158.155 ns/frame |
| 2 | 149.767 ns/frame | 150.372 ns/frame |
| 3 | 149.794 ns/frame | 149.294 ns/frame |

The first candidate pass showed broad host scheduling interference across all
voice counts. Using the predeclared median-of-three statistic, the candidate
moved from 149.767 to 150.372 ns/frame, a 0.404% regression and therefore
inside the 1% safety gate. This is neutral host evidence, not a speed claim.

### Embedded artifacts and generated path

All three 400 MHz Release variants built:

| Variant | Binary bytes | Linker SRAM | SHA-256 |
| --- | ---: | ---: | --- |
| USB audio/MIDI | 112,764 | 27,764 | `554a0995016a94acd4ac57b8c8e8763bc445b312aa2d876085d190371edda574` |
| Analog codec/MIDI | 126,404 | 28,016 | `884b8f81d5955cd993526fa3878d61d020e76a0c8f919e20d1e461ef588944f3` |
| Standalone analog | 109,748 | 26,216 | `b73c8c16aaacb1a93460049754d3bdcf7a4c0517fa476916c59ec54f9df9d9ec` |

The analog candidate still fits direct internal flash at 96.44%; that narrow
prototype fit does not alter the boot-layout requirement.

In the analog Cortex-M7 image, `PhaseFoldVoice::Process()` is 0x6fe bytes and
contains only two `ubfx` index masks. Inspection places those masks in the
retained non-unit self-warp lookup. The modulator, normalized carrier, and
normalized ADAA cosine paths address the duplicated endpoint directly; no new
division, function call, retry, or loop appears. The variable ADAA quotient
and other existing divisions remain.

The board was still in normal `Variasynth Analog` mode after host screening.
A four-Part panic succeeded. No DFU target was present and no flash occurred.

### Seed3 comparison

The user entered ROM DFU. `dfu-util -l` exposed exactly one STM32 device,
serial `200364500000`, with internal-flash alternate 0 at `0x08000000`. The
guarded analog target rebuilt the 126,404-byte candidate, wrote only that
range, uploaded the programmed bytes, and compared them exactly. The verified
image remained:

`884b8f81d5955cd993526fa3878d61d020e76a0c8f919e20d1e461ef588944f3`

After a normal reset, macOS enumerated USB and CoreMIDI product
`Variasynth Analog`; ROM DFU was absent. A four-Part panic succeeded before
the graduated controls.

The unchanged 15-second fixture produced:

| Held slots | Complete reports | Reports at count | Evaluated stable reports | Stable `CC 103` | Stable `CC 100` | Maximum `CC 101` |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 47 | 16 | 15 | 9% | 9–10% | 4 |
| 4 | 22 | 15 | 14 | 32–33% | 32–33% | 4 |
| 6 | 22 | 15 | 14 | 47–48% | 47–48% | 6 |
| 8 | 22 | 15 | 14 | 62–63% | 62–63% | 8 |

The one-slot receiver remained open longer than planned after its completed
fixture, which accounts for its additional zero-voice reports; it does not
change the predeclared first-at-count exclusion or the 15 evaluated stable
reports.

Every requested count was observed and every run returned to zero. `CC 99`,
`CC 105`, `CC 107`, and `CC 114` remained zero in every complete report.
The cumulative exact-threshold counter `CC 106` remained zero before, during,
and after the eight-slot hold. The stable eight-slot maximum therefore retains
at least 37% measured peak render headroom under the named fixture and clears
both halves of the compute gate.

Raw logs are local and ignored:

| Held slots | Artifact | SHA-256 |
| ---: | --- | --- |
| 1 | `artifacts/seed3-analog-hold-1-884b8f81-midi.log` | `cc352e2d8cbb55feb7612ce00949b0b71857a57e588221ca224991689a31c3db` |
| 4 | `artifacts/seed3-analog-hold-4-884b8f81-midi.log` | `ced2e866613085ceedaeb46e41e709096a0728dd2bdb8be2de9206c1b31c87e9` |
| 6 | `artifacts/seed3-analog-hold-6-884b8f81-midi.log` | `e2339890b32375b70bfe01dbd0ffda270cea4053cf0fae9bb5f8d1bb2ce5cd96` |
| 8 | `artifacts/seed3-analog-hold-8-884b8f81-midi.log` | `e168834ec88be80c2ab232320adc4184707d5a6992b9adf775fb0d25c78afcb4` |

A final four-Part panic was followed by five complete reports with zero active
voices, 2% idle render/callback load, zero `CC 106`, and zero deadline or
handoff faults. Its log is
`artifacts/seed3-analog-final-zero-884b8f81-midi.log`, SHA-256
`b1f50fa077633f6cf0048fd9423e03085cecee888e3a703662ac212eeccb550a`.
The board remains in normal mode on the read-back-verified candidate.

## Gate disposition

| Condition | Disposition |
| --- | --- |
| Table identity | **Passed** |
| Signal identity | **Passed** |
| Host correctness | **Passed** |
| Host cost safety | **Passed** at 0.404% median regression |
| Embedded artifact | **Passed**, flashed and read back byte for byte |
| Cortex path | **Passed** |
| Real-time and lifecycle | **Passed** by static audit and existing regressions |
| Conditional Seed3 compute gate | **Passed** at 62–63% stable eight-slot load with no `CC 106` advance |

## Conclusion

The combined positive-phase and unit-endpoint evaluation is accepted for the
current PhaseFold vertical slice. It preserves the float render bit for bit,
passes the exact eight-slot hardware gate at the unchanged 400 MHz profile,
and leaves 37% measured peak render headroom under the stable fixture. The
result supersedes the earlier positive-phase-only failure without erasing it.

This establishes the PhaseFold stable-slot budget; it does not predict the
cost of Machines 2 through 4, prove the USB-audio backend under this image,
solve host-connected analog interference, or remove the boot-layout gate. A
follow-up dense fixture passed, while sustained automation failed; see
[`2026-07-31-phasefold-stress-headroom.md`](2026-07-31-phasefold-stress-headroom.md).
Machine-specific cost must continue to use the common one/four/eight-slot
evidence contract.
