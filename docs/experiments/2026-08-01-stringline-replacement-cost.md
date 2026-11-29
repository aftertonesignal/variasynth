# Stringline replacement cost — 2026-08-01

**Status:** host candidate passed; Seed 1 hardware gate Not run

## Question

How much fixed render-path cost comes from clearing Stringline's 1,024-float
delay line when a pending incompatible replacement commits, and can the
redundant clear in `Stop()` be removed without changing lifecycle or rendered
output?

Claude's catalog-lifecycle correction makes pending Stringline starts commit
for the first time. That exposes a cost which the earlier hardware profiles
could not have measured: `StringlineVoice::Stop()` clears the line when the
donor is retired, and `Start()` clears it again when the recipient begins. A
Stringline-to-Stringline replacement therefore performs 2,048 stores from the
last sample of the 48-sample fade-out.

This experiment separates that render-path question from the later storage
placement change. Moving the same array from initialized data into BSS reduces
the application image but does not itself remove a store.

## Identity before measurement

- Source control: `f169a8f` (`tests: cover every Structure lifecycle transition`)
- Claude lifecycle correction: `ce5a23d`
- Worktree: benchmark and this predeclaration will be committed before the
  first timing run
- Host build: CMake Release, C++14, Apple `steady_clock`
- Hardware: **not touched**; Seed 1 continues to run the pre-fix catalog image
  identified in `HANDOFF.md`

## Fixture

`tools/stringline_replacement_benchmark.cpp` prepares one
`TwoStructureVoice`, starts a donor, queues an incompatible cross-Part
recipient, and times exactly the 48 calls to `Process()` which fade the donor
to zero and commit the recipient. Setup, preparation, reset, and the 48-sample
recipient fade-in are outside the timed interval.

Each row contains 8,192 independently reset transitions:

| Donor | Recipient | Render-reachable delay clears before candidate |
| --- | --- | ---: |
| Modaline | Modaline | 0 |
| Modaline | Stringline | 1 (`Start`) |
| Stringline | Modaline | 1 (`Stop`) |
| Stringline | Stringline | 2 (`Stop`, then `Start`) |

The tool reports minimum, median, 95th percentile, 99th percentile, maximum,
and a rendered checksum. It fails closed unless the recipient commits at
sample 48 and finishes its fade-in at sample 96.

## Predeclared interpretation and gates

**Observed baseline:** record all four timing distributions without selecting
an estimator after seeing them. Host timings are a causal comparison only and
do not transfer to Cortex-M7 load.

**Candidate:** remove the clear from `StringlineVoice::Stop()`. `Stop()` must
still deactivate the voice and clear scalar energy. `Start()` remains the
single authority that zeros the line before any later Stringline sound.

**Pass requires all of:**

1. the complete five-Structure lifecycle matrix remains green;
2. fresh-start, stop/restart, panic/restart, and cross-Structure replacement
   renders remain deterministic and finite;
3. source and Cortex disassembly show no line clear in `Stop()` and exactly
   one bounded line clear when a pending Stringline recipient commits;
4. the candidate does not make either Stringline-donor median or p95 slower
   than its recorded baseline; and
5. host sanitizer, ordinary firmware, analog firmware, and BOOT_SRAM catalog
   builds pass.

**Fail:** stale delay contents reach output, lifecycle state diverges, the
candidate adds unbounded work, or either Stringline-donor distribution becomes
materially slower on repeated runs.

**Hardware acceptance remains Not run** until the later combined Seed 1
checkpoint measures dense replacement with `CC 103`, complete callback with
`CC 100`, integrity counters, final zero voices, and direct listening. A host
pass cannot close that gate.

## Baseline observation

The predeclared tool was committed at `a3ef353` before it was run. Five complete
runs then produced the following distributions. No failed fixture or partial
run was discarded. The first run is visibly cold and remains in the record.

Host: macOS 26.5.2 (25F84), arm64, Apple clang 21.0.0. Every row contains
8,192 transitions and has the identical checksum `105415.510434`.

| Run | Donor | Recipient | min ns | p50 ns | p95 ns | p99 ns | max ns |
| ---: | --- | --- | ---: | ---: | ---: | ---: | ---: |
| 1 | Modaline | Modaline | 833 | 1,042 | 1,167 | 1,375 | 28,625 |
| 1 | Modaline | Stringline | 708 | 875 | 1,000 | 1,042 | 27,166 |
| 1 | Stringline | Modaline | 250 | 334 | 375 | 458 | 27,542 |
| 1 | Stringline | Stringline | 291 | 334 | 375 | 417 | 6,042 |
| 2 | Modaline | Modaline | 416 | 500 | 542 | 584 | 22,833 |
| 2 | Modaline | Stringline | 458 | 500 | 542 | 625 | 23,708 |
| 2 | Stringline | Modaline | 208 | 250 | 292 | 292 | 5,042 |
| 2 | Stringline | Stringline | 208 | 250 | 292 | 292 | 7,625 |
| 3 | Modaline | Modaline | 333 | 417 | 459 | 500 | 13,667 |
| 3 | Modaline | Stringline | 375 | 458 | 459 | 500 | 18,250 |
| 3 | Stringline | Modaline | 166 | 209 | 250 | 292 | 1,125 |
| 3 | Stringline | Stringline | 208 | 250 | 292 | 375 | 8,000 |
| 4 | Modaline | Modaline | 333 | 375 | 417 | 500 | 7,667 |
| 4 | Modaline | Stringline | 333 | 417 | 459 | 500 | 9,750 |
| 4 | Stringline | Modaline | 125 | 208 | 250 | 250 | 7,458 |
| 4 | Stringline | Stringline | 166 | 250 | 250 | 292 | 7,916 |
| 5 | Modaline | Modaline | 333 | 375 | 459 | 542 | 20,625 |
| 5 | Modaline | Stringline | 333 | 417 | 459 | 583 | 8,125 |
| 5 | Stringline | Modaline | 166 | 208 | 250 | 292 | 16,959 |
| 5 | Stringline | Stringline | 166 | 250 | 250 | 333 | 7,625 |

### Source and Cortex evidence

The source has one 1,024-float `line_.fill(0.0f)` in `Stop()` and another in
`Start()`. The current BOOT_SRAM catalog artifact is 191,468 bytes, BIN
`92696b08…f2367`, ELF `6cd8d4dd…e29da`. Its disassembly inlines both paths into
`TwoStructureVoice::StartFresh`: calls at `0x24002252` and `0x240022e8` each
load a 4,096-byte count and call `memset` on the Stringline array.

### Bounded interpretation

Runs 2–5 settle into the host clock's roughly 41–42 ns quantization. With a
Stringline donor, adding a Stringline recipient moves the median from
208–250 ns to 250 ns, and never improves p95. That is consistent with the
second clear carrying a small fixed cost. The maximums are scheduler noise and
are not used to judge the candidate.

The more important result is structural rather than numerical: two 4,096-byte
clears are confirmed inside one render-reachable commit, and one is redundant
because every activation already enters through `Start()`. This supports
testing the predeclared single-clear candidate. It does not predict a Cortex
percentage or close the hardware gate.

## Candidate observation

Candidate `2d4eee0` removes only the delay-line clear from
`StringlineVoice::Stop()`. `Start()` still clears all 1,024 samples before
copying prepared state or setting the voice active. The new regression first
renders 4,096 frames into a Stringline line, stops it, starts a different note
and Program, and requires 4,096 subsequent frames to match a fresh voice bit
for bit.

Five complete candidate runs used the unchanged predeclared tool. Again, no
failed or partial run was discarded and the visibly cold first run remains in
the record. Every row retained checksum `105415.510434`.

| Run | Donor | Recipient | min ns | p50 ns | p95 ns | p99 ns | max ns |
| ---: | --- | --- | ---: | ---: | ---: | ---: | ---: |
| 1 | Modaline | Modaline | 833 | 1,125 | 1,209 | 1,375 | 18,333 |
| 1 | Modaline | Stringline | 708 | 875 | 1,000 | 1,042 | 11,708 |
| 1 | Stringline | Modaline | 208 | 292 | 334 | 375 | 9,375 |
| 1 | Stringline | Stringline | 250 | 292 | 334 | 375 | 6,292 |
| 2 | Modaline | Modaline | 458 | 500 | 583 | 584 | 9,958 |
| 2 | Modaline | Stringline | 458 | 500 | 542 | 625 | 5,542 |
| 2 | Stringline | Modaline | 166 | 208 | 209 | 250 | 9,084 |
| 2 | Stringline | Stringline | 166 | 209 | 250 | 250 | 21,000 |
| 3 | Modaline | Modaline | 375 | 417 | 459 | 500 | 8,917 |
| 3 | Modaline | Stringline | 375 | 458 | 459 | 542 | 9,667 |
| 3 | Stringline | Modaline | 125 | 167 | 209 | 250 | 23,916 |
| 3 | Stringline | Stringline | 125 | 208 | 209 | 250 | 5,708 |
| 4 | Modaline | Modaline | 333 | 375 | 417 | 500 | 24,583 |
| 4 | Modaline | Stringline | 333 | 417 | 459 | 541 | 2,333 |
| 4 | Stringline | Modaline | 125 | 167 | 209 | 250 | 5,417 |
| 4 | Stringline | Stringline | 125 | 208 | 209 | 250 | 7,584 |
| 5 | Modaline | Modaline | 333 | 417 | 458 | 500 | 20,625 |
| 5 | Modaline | Stringline | 375 | 458 | 459 | 583 | 7,708 |
| 5 | Stringline | Modaline | 125 | 167 | 209 | 209 | 292 |
| 5 | Stringline | Stringline | 166 | 208 | 250 | 292 | 16,792 |

Across stabilized runs 2–5, the Stringline-to-Modaline median moves from
208–250 ns to 167–208 ns and p95 from 250–292 ns to 209 ns. The
Stringline-to-Stringline median moves from 250 ns to 208–209 ns and p95 from
250–292 ns to 209–250 ns. Neither Stringline-donor distribution becomes
slower. The Modaline-donor controls remain within the clock quantization seen
in the baseline.

The candidate BOOT_SRAM catalog artifact is 191,364 bytes, 104 bytes smaller
than the baseline. BIN SHA-256 is `5b926560…ceb9`, ELF SHA-256
`79d1e3b8…7aaf2`, and normalized map SHA-256 `6923c79b…55fe`. Static placement
passes with vector `0x24000000`, text `0x24000298`, data `0x20000000`, and the
same 71,052 bytes of DTCMRAM use. Cortex disassembly now has exactly one
4,096-byte `memset` in the pending Stringline start path, at `0x24002222`.

## Gate disposition

| Gate | Disposition |
| --- | --- |
| Five-Structure lifecycle matrix | **Passed** — all 25 donor/recipient pairs plus pending note-off and panic |
| Stop/restart output | **Passed** — contaminated restart matches a fresh voice for 4,096 frames bit for bit |
| Finite and deterministic render | **Passed** — checksum unchanged across every baseline and candidate run |
| Single render-reachable clear | **Passed** by source and Cortex disassembly |
| Host timing does not regress | **Passed** — both Stringline-donor p50 and p95 distributions improve |
| Host suite | **Passed**, 9/9 |
| ASan/UBSan suite | **Passed**, 9/9 |
| USB, analog, and catalog BOOT_SRAM builds | **Passed** |
| BOOT_SRAM static placement | **Passed** |
| Seed 1 dense-replacement `CC 103` and `CC 100` | **Not run** |
| Direct listening and final-zero lifecycle | **Not run** |

## Disposition

The single-clear candidate is accepted at the source and host gates. It removes
fixed work from the strict render path without changing output or lifecycle and
also removes 104 bytes of code. This does **not** accept it on hardware. The
next source slice moves the delay arrays out of the initialized engine object;
both changes will enter one controlled Seed 1 checkpoint so the board is not
flashed twice for adjacent infrastructure work.

## Stop and pivot rule

If `Start()` is not the universal boundary before reactivation, retain the
`Stop()` clear and investigate a generation-tag or incrementally cleared pool
instead. Do not trade deterministic silence for a small timing improvement.
