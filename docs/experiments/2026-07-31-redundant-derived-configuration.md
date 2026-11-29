# Redundant derived-configuration elimination — 2026-07-31

## Question

Can Variasynth remove mathematically redundant fresh-start and repeated-
parameter configuration work so the supported 480 MHz image clears the exact
initial 36-event complete-callback gate with useful margin, while preserving
signal, lifecycle, smoothing, render cost, and fixed-bound behavior exactly?

The
[post-publication clock recheck](2026-07-31-post-publication-480mhz-profile.md)
isolated a narrow failure. Its first combined eight-note plus 28-controller
boundary measured 65% render, 6% non-render work, and 71% complete callback
load. The next 59 eight-voice reports measured 63–65% render and 65–67%
complete callback load. `CC 106`, `CC 107`, deadline misses, queue overflows,
and resynchronizations all remained zero.

Source inspection identifies repeated derived setup rather than PhaseFold
rendering as the smallest relevant target:

- every fresh voice recomputes the oversampling coefficient even though it
  depends only on the immutable sample rate;
- every fresh voice configures and normalizes a placeholder filter target in
  `Reset()`, then immediately replaces it with the Part target before the
  voice can render; and
- every Part publication reconfigures all three envelope time coefficients
  and the filter target even when their driving values have not changed.

At the first broad boundary, eight fresh starts are followed by publication
to those same eight voices. In the accepted Cortex callback this reaches
runtime call sites for `expf`, `tanf`, and `powf`; the repeated envelope,
oversampling, and placeholder-filter evaluations have no intended state or
signal effect. This is a locally derived optimization from Variasynth source
and measurements. It adds no dependency or external algorithm provenance.

## Identity and current device state

- Predeclaration parent:
  `7b199d26bb522f784c7aeb89845cb17d56da0949`
- Accepted publication implementation:
  `1839199f7c8e90e9401f7f92d7e94be428a50221`
- Accepted PhaseFold DSP basis:
  `010446c2c1c6d444a7d7516f3ae58e68a6a3396b`
- libDaisy:
  `9498417add4a4c76bc10737d5e9f43750a4da639` (`v8.1.0`)
- TinyUSB:
  `dae3f9a366bfcddbf9dcf1b48d7500286a849539` (`0.21.0`)
- Arm compiler: GNU 15.2.1, project-local pinned toolchain
- Device: Seed3 serial `200364500000`, currently in STM32 ROM DFU
- Programmed recovery bytes: exact 400 MHz image
  `105f3bfc0ab096cc4c57aafda0a0ece206f5fa4a20bbfa3a9ae33e3b5f274318`,
  127,868 bytes, written and read back exactly but not booted
- Rejected 480 MHz control image:
  `388d3ce05366723de6341b51ee5a3cddee2f07241e659552bc55d7a986a79fce`,
  127,868 bytes
- Fixed runtime contract: 480 MHz development profile, 48 kHz, 48-frame
  analog callback, four Parts, eight slots, USB MIDI

Source, build, flashed bytes, and running state remain separate facts. No
candidate image exists and no device action may occur before every host and
static gate below passes.

## Allowed candidate

The candidate may change only PhaseFold's derived-configuration lifecycle and
direct regressions for it:

1. compute the oversampling coefficient once in `Init()` after the sample rate
   is established, not in audio-time `Reset()`;
2. let `Reset()` clear filter state without configuring and normalizing a
   placeholder target that `StartFresh()` replaces before activation;
3. track whether a voice has a valid parameter-derived configuration; and
4. in `ApplyParameters()`, call envelope or filter configuration only when
   that subsystem's exact driving fields differ from the last applied fields,
   or when configuration is invalid after reset.

Direct float comparisons are appropriate here: the proposed skip is legal
only when the exact stored inputs are unchanged. Different values that happen
to clamp to the same target may still recompute; this experiment does not add
canonicalization or tolerance semantics.

The candidate may not change:

- parameter values, mappings, clamping, time constants, or target formulas;
- note, retarget, release, panic, steal, replacement, or pending-slot order;
- the 10 ms generic transition or coherent filter smoothing behavior;
- event order, the 40-total/16-high-cost bounds, queue capacity, or
  same-boundary publication;
- `Engine::Render`, oscillator/filter/folder equations, sample rate, block
  size, slot count, diagnostics, or the workload; or
- the literal 70% architecture gate.

Every fresh start must establish envelope and filter configuration before the
voice becomes renderable, including reuse after a different Part and the
default-parameter case. An unchanged repeated application must leave every
coefficient, smoother target, and output bit exactly as the accepted path.

## Frozen host controls

The separately committed `callback_setup_benchmark` reproduces the exact
engine portion of the first 36-event boundary: eight ordered note-ons, seven
controllers on each of four Parts in fixture order, then one dirty-Part
publication. It excludes queue/diagnostic wrapping and rendering, verifies
eight active voices, renders one untimed block to retain the result, and uses
seven internal trials over 256 independently initialized engines.

After one unrecorded process warm-up, five clean control processes measured:

`413.574`, `417.156`, `418.781`, `412.598`, and `415.039` ns/boundary.

The outer median is **415.039 ns/boundary**. Every pass reports checksum
`14336.000976562`. Raw output:
`artifacts/redundant-derived-config-control-callback-benchmark.txt`, SHA-256
`abbf89e0ef95a5ee529d34fb92991028a52ab4044cff19b07b85c55b7e786214`.

Three complete render-benchmark controls have checksum `108.529350281` and
outer medians:

| Fixture | Frozen control | Maximum candidate value |
| --- | ---: | ---: |
| Eight voices stable | 147.641 ns/frame | 149.117 ns/frame |
| Eight voices, CC 17 moving | 165.655 ns/frame | 167.312 ns/frame |
| Eight voices, CC 18 moving | 151.421 ns/frame | 152.935 ns/frame |

Those candidate maxima are the exact one-percent non-regression bounds. Raw
control output:
`artifacts/redundant-derived-config-control-render-benchmark.txt`, SHA-256
`f9a0f518bb819f2d3a39e96305301114c7d02ea793c9c80daf8173a29ba305df`.

The accepted signal controls remain:

| Signal artifact | Required SHA-256 |
| --- | --- |
| Standard float WAV | `6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f` |
| Complete DSP probe | `64d705ea371095eed15f917a8316821d81857e8be397605900b16d34ea09da3d` |
| Raw automation WAV | `636e7b223fde15f2a34c5a18132d2b01db3747c3383f0a9b8b399ba838b4aac6` |

## Host and static gates

Stop and revert before firmware if any row fails:

1. Release tests, including new reset/reuse and unchanged-application
   lifecycle coverage, pass;
2. ASan/UBSan pass with leak detection disabled on the Apple runtime;
3. standard WAV, DSP probe, and raw automation hashes remain exact and all
   samples remain finite;
4. after one unrecorded warm-up, the outer median of five callback-setup
   processes is at most **332.031 ns/boundary**, a 20% reduction, with the
   exact checksum in every pass;
5. three render-benchmark passes remain inside all frozen one-percent bounds;
6. USB, 480 MHz analog, and standalone images build with exact sizes, memory
   use, and hashes recorded; the analog image fits the 131,072-byte direct
   flash region;
7. `PhaseFoldVoice::Process()` and `Engine::Render()` Cortex bytes remain
   exact; the callback remains bounded and contains no new allocation, I/O,
   lock, exception, retry, or data-dependent loop; and
8. Cortex inspection confirms the sample-rate-only exponential and
   placeholder filter tangent are absent from fresh reset, while unchanged
   envelope/filter inputs guard their derived reconfiguration.

The 20% host setup requirement is a candidate-worth gate, not a claim that
host nanoseconds predict Cortex cycles. The Seed3 callback remains the
acceptance measurement.

## Hardware sequence and gates

The board is already in ROM DFU to avoid profile churn. After all host/static
gates pass:

1. require exactly one STM32 internal-flash target with serial
   `200364500000`;
2. flash only the identified 480 MHz candidate through the guarded external-
   image path and require byte-for-byte readback;
3. reset normally, confirm `Variasynth Analog`, confirm ROM DFU is absent,
   panic all four Parts, and capture at least five zero-voice reports;
4. run the unchanged 15-second one-, four-, six-, and eight-slot holds;
5. run the standard dense transition fixture;
6. run the unchanged 15-second isolated CC 17 and CC 18 fixtures;
7. run the exact 60-second broad fixture, including the complete first
   36-event report and every sustained 28-event report; and
8. panic and retain at least five final zero-voice reports.

Every requested count must occur and return to zero. `CC 99`, `CC 105`,
`CC 106`, `CC 107`, and `CC 114` must remain unchanged at zero. Every render
and complete-callback report must be at most 70%. In addition, the first
36-event report must be at most **69% complete callback** with at most **4%
non-render work**; this supplies a two-point rounded improvement rather than
accepting an edge reading. The first batch must remain 36 and sustained
batches must remain 28 without backlog at the following group.

No automatic 400/480 alternation follows a clean performance-only result. If
the candidate passes, keep it running as the active development image and
separately schedule extended power/thermal evidence. If it misses only a
headroom target while signal, integrity, release, and enumeration remain
clean, capture the failure and retain the explicit device state for the next
bounded successor. Restore the exact 400 MHz recovery image immediately for
any signal, numeric, lifecycle, deadline, overflow, resynchronization,
enumeration, reset, or stuck-voice failure.

## Acceptance boundary

Passing accepts the redundant-configuration elimination and the 480 MHz
profile as the current **development** baseline. It does not select a
production clock, prove enclosure thermals or power integrity, solve the
host-connected analog ground-noise path, expand flash capacity, lower the
eight-slot budget, or authorize Machine 2. Production use still requires the
separate extended power and thermal study.

## Results

The local candidate changed only `phase_fold.hpp` and its direct regression.
Its uncommitted diff hashed
`4700b7abcda0963262f52a28a032f6a99077af17d9a243b0b5046ea0bfc224ae`.
Release tests passed, including exact repeated-parameter idempotence and reuse
after reset with default parameters.

After the required unrecorded warm-up, the five callback-setup processes
measured:

`377.930`, `384.930`, `381.023`, `390.137`, and `376.465` ns/boundary.

The outer median was **381.023 ns/boundary**, an 8.196% improvement from the
415.039 ns/boundary control. It exceeded the frozen 332.031 ns/boundary bound
by 48.992 ns. Every pass retained the exact checksum
`14336.000976562`. Raw output:
`artifacts/redundant-derived-config-candidate-callback-benchmark.txt`,
SHA-256
`e5d258cd163ccb25001ac48a26214e1d29283c849508cb4b39200e0bcdac88e5`.

The candidate therefore failed the fourth host/static gate. Per the declared
stop rule, no ASan/UBSan, exact signal render, render benchmark, firmware
build, Cortex inspection, flash, or hardware fixture followed. The source and
test edits were fully reverted with `apply_patch`; the tracked worktree
returned to the predeclaration source and the complete Release suite passed
again. The Seed3 was untouched and remains in ROM DFU with the exact 400 MHz
recovery bytes programmed and read back.

## Disposition

**Rejected before firmware.** Removing the most obvious idempotent work is
correct and measurable, but the isolated source shape does not meet the
predeclared candidate-worth threshold. The 20% gate is not weakened after the
result, and the 8.196% host observation is not extrapolated into a Cortex
claim.

No candidate source remains. A successor must be materially more substantive
than another conditional-skip or compiler-layout attempt. The promising
architectural direction is to derive expensive, immutable parameter targets
once per Part and hand those prepared values to voices, while retaining local
per-voice physical smoothing, filter state, envelope state, pending
replacement state, and exact mixed-event ordering. That is distinct from the
two rejected Part-owned trajectory layouts and requires its own predeclared
state/lifecycle contract.
