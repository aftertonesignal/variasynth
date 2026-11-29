# Catalog callback activation cost — 2026-08-01

**Status:** both logical-zero candidates rejected on render cost; accepted
single-clear source restored and verified, hardware untouched

## Question

Do Stringline's activation-time delay-line clears create the dominant fixed-cost
outlier at the two catalog callback boundaries implicated by the rejected Seed 1
rapid matrix?

The hardware run reached 24% complementary non-render work and 55% render work
in the same diagnostic second. It also proved that release tails overlapped
between cells, so neither peak can be assigned from the hardware log alone.
This experiment separates a fresh eight-note batch from eight simultaneous
pending commits before any source correction is selected.

## Identity before measurement

- Source base: `ffd9bc2` (`tests: lock channel-qualified note pairing`)
- Worktree: benchmark, build registration, and this predeclaration are the only
  intended changes; they will be committed before the first recorded run
- Submodules: libDaisy `9498417add4a4c76bc10737d5e9f43750a4da639`;
  TinyUSB `dae3f9a366bfcddbf9dcf1b48d7500286a849539`
- Host: macOS 26.5.2 (25F84), arm64
- Compiler: Apple clang 21.0.0, CMake Release, C++14
- Hardware: **not touched**; Seed 1 remains on the exact predecessor recorded
  in `HANDOFF.md`, and Seed 2 remains Machine 2 Alpha

## Frozen fixture

`tools/catalog_callback_benchmark.cpp` owns 256 independent catalog engines and
their separate 32 KiB Stringline pools. That aggregate working set prevents a
single hot 4 KiB line from standing in for the all-slot boundary. Each reported
row has two warmups and seven measured trials; it reports the median and full
trial range in nanoseconds per engine boundary.

Every row uses the exact eight notes and velocities from the rejected hardware
matrix. The timed event interval includes SPSC consumption, high-cost-event
classification, dispatch, raw-to-prepared note derivation, voice selection and
publication. Queue production occurs before timing. The timed render interval
is exactly 48 frames. Diagnostic publication and codec output copy are omitted
because they are invariant controls here, not because they are free on Seed 1.

Two states are measured:

1. **Fresh:** initialize to zero voices, select one Structure on all four Parts,
   enqueue all eight note-ons, time event application, then time the first
   render block. Run PhaseFold, Modaline, Phasine, Stringline, and Glassine so
   the retired implementation still present in the candidate cannot become an
   unmeasured control.
2. **Pending:** start eight Modaline donors, render one block, select the
   recipient on all Parts, enqueue eight replacement notes, time their
   application, then time the one 48-frame block whose last sample commits all
   replacements. Compare Modaline recipient with Stringline recipient. The
   donor render and transition shape are identical, and the recipient produces
   no sample in the timed block; the relevant difference is recipient start
   work at commit.

Every row fails closed unless all eight events drain below the 16-high-cost and
40-total bounds, all eight voices remain accounted for, all pending starts are
incompatible and commit to the named recipient at sample 48, and the checksum
is finite.

## Predeclared interpretation and gates

**Support for the clear hypothesis requires both:**

1. fresh Stringline event application is a repeatable outlier against the other
   fresh Structures; and
2. pending Modaline-to-Stringline render is a repeatable outlier against the
   otherwise identical Modaline-to-Modaline control.

The hypothesis is weakened if only note preparation is expensive, if the
pending render control does not separate, or if trial ranges overlap so broadly
that the host cannot assign the mechanism.

If supported, the next candidate may remove only the activation spike while
retaining bit-exact output against a freshly zeroed line. A candidate must use
fixed storage, fixed loops, no allocation, I/O, locks, exceptions, or deferred
unbounded cleanup. It must preserve stale-line isolation for fresh start,
stop/restart, panic/restart, and pending replacement.

The unchanged tool will then be rerun. Host acceptance requires:

- exact lifecycle and output regressions pass under release and sanitizer;
- fresh and pending Stringline medians no longer carry the activation-clear
  outlier, without regressing stable eight-voice render materially;
- USB, analog, and BOOT_SRAM catalog builds and static placement pass; and
- Cortex disassembly contains no 4,096-byte clear reachable from a note start or
  pending commit.

This host experiment cannot predict a Cortex percentage or accept hardware.
Only a separately predeclared Seed 1 rerun can close CC 98, CC 100, CC 103,
clipping, listening, and final-zero gates. If the host does not assign the
mechanism, do not edit Stringline; instrument a narrower control instead.

## Baseline observation

The frozen benchmark was committed and pushed as `65565ac` before its first
execution. Five complete invocations then ran without a failed row. Each
invocation contains two warmups and seven measured trials per row. The raw log
is ignored at
`artifacts/catalog-callback-activation/baseline-65565ac.log`, SHA-256
`babfd230007b265ba2fa753d3abe1529ce994db62a10259469ba85f9e1ae4b4b`.

The medians from all five invocations were:

| State | Structure | Event p50 ns/run | Render p50 ns/run |
| --- | --- | --- | --- |
| Fresh | PhaseFold | 755.859, 496.258, 497.070, 496.910, 502.605 | 10508.461, 6891.441, 7003.094, 6998.207, 7018.066 |
| Fresh | Modaline | 1395.996, 1220.051, 1203.613, 1236.164, 1223.309 | 3575.195, 3103.352, 3141.113, 3084.312, 3102.379 |
| Fresh | Phasine | 472.984, 457.844, 451.496, 463.215, 456.707 | 1833.168, 1758.953, 1734.699, 1810.383, 1779.457 |
| Fresh | Stringline | 939.125, 945.312, 947.266, 958.820, 958.984 | 1301.270, 1272.461, 1315.266, 1286.949, 1276.203 |
| Fresh | Glassine | 1214.031, 1235.027, 1282.551, 1216.957, 1243.977 | 5827.312, 5850.910, 5829.918, 5874.023, 5859.539 |
| Pending | Modaline recipient | 1281.574, 1304.852, 1307.617, 1323.078, 1305.664 | 3411.945, 3457.684, 3453.777, 3464.027, 3472.820 |
| Pending | Stringline recipient | 527.668, 530.762, 523.273, 524.738, 522.297 | 3938.801, 3852.375, 3882.488, 3941.570, 3904.137 |

### Observed

Stringline was not the fresh event-application outlier. Its medians remained
`939.125..958.984` ns, below both Modaline (`1203.613..1395.996`) and Glassine
(`1214.031..1282.551`). The predeclared first condition therefore failed.

The controlled pending comparison did separate on every invocation. With the
same Modaline donors, transition output, allocator state, and 48-frame boundary,
a Stringline recipient took `3852.375..3941.570` ns median versus
`3411.945..3472.820` ns for Modaline. The Stringline commit added
`394.691..526.856` ns per eight-slot boundary on this host. Both rows retained
the exact checksum `45144.461816` in every invocation, confirming that the
recipient did not contribute audio inside the timed block.

The visibly cold first PhaseFold render remains in the record. No maximum or
single trial was used for the disposition.

### Inference

The one remaining 4,096-byte clear in each pending Stringline start is a causal
contributor to the render-boundary cost. The comparison does not establish that
it caused all of Seed 1's 55% render peak, and host nanoseconds do not predict a
Cortex percentage.

The 24% complementary non-render peak is not assigned to Stringline clearing.
Fresh Modaline and Glassine note derivation were more expensive than the complete
fresh Stringline event path on this host. The hardware maximum may therefore
come from preparation, a different cell, or a combination; the one-second
snapshot cannot distinguish those cases.

### Unresolved and next instrument

The next host-only instrument will hold prepared state constant and split the
fresh boundary into raw-to-prepared derivation and concrete activation. It will
also measure an eight-line 32 KiB zeroing control over the same working set.
That determines how much of Stringline's fresh `~0.95` microsecond boundary is
the clear before any change to its storage semantics.

## Preparation-versus-activation predeclaration

This narrower instrument is frozen after the broad baseline and before any
breakdown observation. `tools/catalog_activation_breakdown_benchmark.cpp` uses
256 independent eight-voice fixtures and the same eight-note distribution. It
adds a deterministic small bend variation across fixtures so preparation cannot
be hoisted into one repeated constant result.

For every implementation it measures:

1. eight calls to `TryPrepareVoiceStart`, with voice initialization outside the
   interval and the prepared results consumed by 48 untimed frames afterward;
2. eight calls to `TwoStructureVoice::Start` using already prepared state, with
   48 untimed validation frames afterward; and
3. for the Stringline storage control, eight explicit 4 KiB fills over a
   contaminated 32 KiB pool, followed by a complete zero check.

Each row has two warmups and seven measured trials; the entire executable will
run five times. No invalid row may be discarded. The median and full trial range
are recorded, while maximums are retained but not used to choose a source
candidate.

The activation clear is assigned only if Stringline activation separates on all
five invocations and its excess over non-clearing activation controls is
consistent with the direct 32 KiB zero row. The fresh boundary is assigned to
preparation only if Stringline's preparation plus activation accounts for its
complete-event scale without an unexplained same-order remainder. Otherwise the
source stays unchanged and the next instrument moves to Cortex call-target or
per-cell diagnostic attribution.

## Preparation-versus-activation observation

The split fixture was committed and pushed as `c940c44` before its first run.
All five complete invocations passed their structural and finite checks. The
ignored raw log is
`artifacts/catalog-callback-activation/breakdown-c940c44.log`, SHA-256
`974460cd5270821860466642510d55c55265f95c02a920ae3fbef430e431e5f3`.

The range of the five invocation medians was:

| Operation | Structure | p50 range, ns/eight voices |
| --- | --- | ---: |
| Prepare | PhaseFold | 156.738–297.363 |
| Prepare | Modaline | 896.648–1289.875 |
| Prepare | Phasine | 186.852–238.117 |
| Prepare | Stringline | 195.965–239.746 |
| Prepare | Glassine | 921.875–1027.504 |
| Activate prepared | PhaseFold | 151.043–152.344 |
| Activate prepared | Modaline | 121.418–123.535 |
| Activate prepared | Phasine | 112.145–113.609 |
| Activate prepared | Stringline | 540.367–604.332 |
| Activate prepared | Glassine | 126.465–127.930 |
| Direct control | 32 KiB zero | 190.918–194.824 |

### Observed

Stringline preparation is not expensive relative to the catalog. Its five
medians remain near Phasine and far below Modaline and Glassine. Stringline's
prepared activation, however, separates on every run. Relative to Modaline it
adds `416.832`, `445.152`, `450.195`, `452.632`, or `480.961` ns depending on
the invocation. Those values occupy the same range as the unchanged pending
render control's `394.691..526.856` ns Stringline recipient gap.

The direct contiguous 32 KiB zero takes `190.918..194.824` ns. It is a lower
bound rather than an equality control: eight actual starts traverse separate
voice objects around each 4 KiB fill and also reset Stringline scalar state.
Even so, it independently establishes a repeatable same-order write cost.

Adding Stringline's preparation and activation medians gives
`736.332..806.316` ns. The complete fresh-event medians were
`939.125..958.984` ns, leaving only `~0.13..0.22` microseconds for queue drain,
allocator/diagnostic refresh, and the surrounding engine boundary. There is no
unexplained same-order remainder.

### Inference and bounded decision

The activation-time 4 KiB-per-voice clear is assigned as the cause of the
Stringline-specific pending-render excess. It also consumes a material portion
of a fresh Stringline batch, but Stringline remains cheaper to prepare and start
than Modaline or Glassine on host. This does not assign Seed 1's 24% non-render
maximum to Stringline, and it does not claim that removing the clear alone will
recover the complete 79% hardware boundary.

The evidence now supports testing an O(1) activation boundary. It does not yet
authorize that candidate because removing the store moves a small validity test
into Stringline rendering, which must have a frozen startup and steady-state
baseline first.

## Render-cost predeclaration

Before editing Stringline, extend the split tool with two eight-voice rows:

1. **startup render:** time the first 1,024 frames after prepared activation,
   exactly the interval in which a logical-zero candidate would still be
   replacing stale storage; and
2. **steady render:** render 1,024 untimed frames, then time the next 4,096 while
   every delay cell is already current.

Both rows use active default Stringline voices, report nanoseconds per
voice-frame, two warmups and seven measured trials, and run five complete
invocations after the extension is committed. The later candidate fails on
host if either five-run median envelope regresses by more than 10%, if any
checksum changes, or if a voice deactivates inside the named interval.

The tool processes one complete voice at a time within each independent
eight-voice fixture. That holds the Stringline algorithm and 32 KiB pool fixed
without mixing in engine limiting or diagnostics; it is a causal render-cost
screen, not a replacement for the block-level or Seed 1 gates.

The extension was committed and pushed as `42d8e75` before observation. Five
complete invocations passed without a deactivated voice or changed checksum.
The ignored raw log is
`artifacts/catalog-callback-activation/render-baseline-42d8e75.log`, SHA-256
`49f8a2df9ffbe0b57b9a5aabeac6116c0a94c3ff3aaa60cdd82c5feb5d774873`.

| Interval | Five p50 values, ns/voice-frame | Checksum each invocation |
| --- | --- | ---: |
| First 1,024 frames | 2.174, 2.179, 2.222, 2.223, 2.204 | `331510.071652` |
| Frames 1,024–5,119 | 2.017, 2.022, 2.029, 2.028, 2.029 | `1355600.972581` |

The startup median envelope is therefore `2.174..2.223` ns/voice-frame and the
steady envelope is `2.017..2.029`. The exact candidate ceilings are 10% above
their slow ends: `2.4453` and `2.2319` ns/voice-frame respectively. Checksums
must remain bit-identical, not merely close.

If that baseline is frozen, the candidate is restricted to this algorithm:

- `Reset()` may retain its eager initialization-time clear;
- `Start()` performs no line clear, resets only scalar state and marks the new
  activation's delay contents logically invalid;
- until the first 1,024 writes complete, a tap returns zero for an index not yet
  written by this activation;
- after the write index wraps once, all cells are current and ordinary raw
  delay reads resume; and
- no generation array, added bulk storage, allocation, deferred cleanup, or
  variable work is permitted.

The contaminated stop/restart fixture must remain bit-exact against a fresh
zeroed voice for 4,096 frames, and a new assertion must prove that `Start()` did
not mutate the delay array. The unchanged callback and breakdown tools must
then show the activation and pending gaps collapsing before any firmware build
or board contact.

## Candidate observation

### Candidate 1 — generic logical validity

Candidate `2abebd0` removed the `Start()` clear, added one validity flag, and
returned zero from each of the three delay reads until its index had been
written by the new activation. `Reset()` retained the initialization-time clear.
The contaminated restart test also began requiring that `Start()` leave all
4 KiB untouched before comparing 4,096 frames bit for bit with a fresh voice.

Release tests passed 9/9. The ASan/UBSan suite also passed 9/9; it was run in two
groups because `engine_tests` alone took about 30 seconds under instrumentation.
USB firmware, production analog firmware, and the BOOT_SRAM catalog firmware
built. The catalog image passed static placement at 158,420 bytes with 71,092
bytes of DTCMRAM use. Its BIN SHA-256 was
`d9278a601e74b061a15b039474719f4c2cfa4d65da2f124455b36cf1e556ac31`,
ELF SHA-256 was
`40bff481993509e2974ad6bb308d3b0c0eb246e7ff7a35ca6a08ad7d38e620c5`,
and normalized-map SHA-256 was
`d02097ec5d1d149a4ec2b1ff40cd9a81e3c7d6565face49383c34cb8033f84fb`.
Cortex disassembly contained no 4,096-byte clear in `StartFresh`; the remaining
one belongs to `TwoStructureEngine::Init`.

Five unchanged breakdown invocations all passed structurally. The ignored raw
log is
`artifacts/catalog-callback-activation/candidate1-breakdown-2abebd0.log`,
SHA-256
`7fe6afdd2260a3c6033846227ed2a1763e54558628110978a6d35657bcbd8a4d`.

| Gate | Baseline | Candidate 1 | Disposition |
| --- | ---: | ---: | --- |
| Prepared activation p50 | 540.367–702.801 ns | 128.418–141.766 ns | **Passed** |
| Startup p50 | 2.174–2.223 ns/voice-frame | 2.871–4.224 | **Failed** — ceiling 2.4453 |
| Steady p50 | 2.017–2.029 ns/voice-frame | 2.514–2.727 | **Failed** — ceiling 2.2319 |
| Startup checksum | `331510.071652` | `331510.071652` | **Passed**, bit exact |
| Steady checksum | `1355600.972581` | `1355600.972581` | **Passed**, bit exact |

The activation spike collapsed exactly as predicted, but all five startup and
steady medians exceeded their predeclared render ceilings. Candidate 1 is
therefore rejected. The stop rule prevented the callback benchmark rerun; a
faster start is not accepted by moving persistent cost into every sample. No
candidate image was written to either board.

### Candidate 2 predeclaration — tap readiness

The generic index test was stronger than the delay topology requires. Starting
from write index zero gives two exact readiness thresholds:

- before `delay_samples` writes, both fractional-delay taps address old cells
  and their interpolated value is zero;
- on write `delay_samples`, the primary tap is the new activation's cell at
  index zero and the secondary tap is still logical zero;
- from the following sample onward, both delay taps always trail the write head
  and therefore always address cells written by this activation; and
- the pickup tap is logical zero before `pickup_samples` writes and always
  current afterward. Its offset is strictly smaller than the main delay.

Candidate 2 may replace the active and validity booleans with three fixed states:
inactive, priming, and ready. Priming performs only those threshold cases. Ready
uses raw delay reads with no validity checks and is tested first in `Process()`,
so its single state branch replaces the old active branch rather than adding to
it. The state becomes ready immediately after processing the one
`write_index == delay_samples` boundary; it need not wait for an irrelevant
full-array wrap because no future tap can reach an unwritten cell.

No other DSP expression, state reset, storage size, or lifecycle behavior may
change. Candidate 2 inherits the exact checksums, contaminated restart test,
activation target, 10% startup and steady ceilings, sanitizer gate, and no-
`memset` call-target gate. If either render envelope still fails, logical-zero
activation is rejected as a family and the next design must move to pre-zeroed
storage rather than weakening the measured ceiling.

### Candidate 2 — tap readiness

Candidate `34256a8` implemented exactly the predeclared inactive, priming, and
ready states. It returned zero until the main-delay and pickup thresholds, used
the one-primary/one-zero interpolation at the exact main-delay boundary, and
used ordinary raw taps after that. The release suite remained 9/9 and all five
unchanged breakdown invocations passed their structural, active-voice, finite,
and exact-checksum checks.

The ignored raw log is
`artifacts/catalog-callback-activation/candidate2-breakdown-34256a8.log`,
SHA-256
`492fea0d0ac6fd1eec07ec44e7e8dd1e72b3ea60d39b11ee85467110c8b043e5`.

| Gate | Baseline | Candidate 2 | Disposition |
| --- | ---: | ---: | --- |
| Prepared activation p50 | 540.367–702.801 ns | 117.676–133.301 ns | **Passed** |
| Startup p50 | 2.174–2.223 ns/voice-frame | 2.610–2.883 | **Failed** — ceiling 2.4453 |
| Steady p50 | 2.017–2.029 ns/voice-frame | 2.268–2.613 | **Failed** — ceiling 2.2319 |
| Startup checksum | `331510.071652` | `331510.071652` | **Passed**, bit exact |
| Steady checksum | `1355600.972581` | `1355600.972581` | **Passed**, bit exact |

Tap readiness improved Candidate 1's render cost, but every five-run startup
median and every steady median still exceeded the frozen ceilings. Candidate 2
is rejected and the logical-zero family reaches its predeclared stop.

An initial symbol-table read appeared to show outlined ready/priming helpers.
A clean target rebuild did not reproduce those symbols, so that apparent cause
is explicitly withdrawn and is not used to justify another source-layout
iteration. Candidate 2 did not proceed to callback, sanitizer, firmware, or
hardware gates.

### Accepted-source restoration

Commit `2b77fcc` restored the one eager 4 KiB clear in
`StringlineVoice::Start`, removed both rejected logical-zero state machines, and
strengthened the contaminated restart regression so it proves that `Start()`
actually zeroes stale storage before the bit-exact render comparison. The
restored `firmware/src/structures/stringline.hpp` blob is
`93babcb4cb26a3216eb6276558bb35e6c932672a`, exactly the same blob used by the
frozen `42d8e75` accepted baseline. This is source identity, not a timing
inference.

The release host suite passed 9/9 immediately after restoration. At the later
typed fixture-map checkpoint `0be0a4a`, with no intervening Stringline DSP
change, release and ASan/UBSan suites both passed 9/9 and USB and analog
firmware builds passed. Neither board was inventoried, reset, sent MIDI, or
written during the complete callback-cost experiment.

## Gate disposition

| Gate | Disposition |
| --- | --- |
| Benchmark committed before observation | **Passed** — `65565ac` |
| All rows structurally valid | **Passed** — five complete invocations |
| Fresh activation control separates | **Failed** — Stringline was not the outlier |
| Pending-commit control separates | **Passed** — Stringline added 395–527 ns median |
| Preparation-versus-activation split | **Passed** — activation added 417–481 ns versus Modaline |
| Startup and steady render baseline | **Passed** — exact five-run envelopes frozen |
| Host lifecycle and output suite | **Passed** — release suite 9/9 before observation |
| Candidate 1 activation and exact output | **Passed** |
| Candidate 1 startup and steady render | **Failed** — rejected before callback rerun |
| Candidate 2 activation and exact output | **Passed** |
| Candidate 2 startup and steady render | **Failed** — logical-zero family stopped |
| Accepted single-clear source restored | **Passed** — exact baseline blob at `2b77fcc` |
| Seed 1 callback and listening acceptance | **Not run** |

## Decision

Both candidates prove that the activation store can disappear without changing
a sample or losing O(1) starts, but neither preserves the accepted render cost.
The accepted single-clear implementation and its restart contract are restored
at `2b77fcc`. Do not weaken the 10% ceiling and do not rearrange logical-zero
checks again. The next activation experiment, if pursued, must first specify a
bounded pre-zeroed-storage design and its burst-exhaustion behavior; it may not
silently move the same work to an unmeasured callback phase.
