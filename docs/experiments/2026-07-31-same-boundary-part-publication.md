# Same-boundary Part-parameter publication — 2026-07-31

## Question

Can the analog backend preserve the ordered meaning and final audible state of
all MIDI events received before one audio block while applying changed
PhaseFold parameter targets to active voices only once per affected Part?

The intended result is a bounded event-publication primitive, not broad
automation closure. The accepted 400 MHz image already passes stable and dense
eight-slot rendering, but the exact all-controller fixture presents 28 CCs per
100 ms burst. The callback currently publishes every recognized CC to every
active voice immediately and drains at most 16 events. That fixture therefore
does duplicate same-boundary work and advances the service-limit counter.
Part-owned smoothing remains a separate architecture experiment after this
transaction.

## Identity and controls

- Predeclaration parent:
  `817ea1e9c7d10eda5160ab6b5f71defabd2b999c`
- Worktree before this record: clean
- Accepted DSP basis:
  `010446c2c1c6d444a7d7516f3ae58e68a6a3396b`
- libDaisy:
  `9498417add4a4c76bc10737d5e9f43750a4da639` (`v8.1.0`)
- TinyUSB:
  `dae3f9a366bfcddbf9dcf1b48d7500286a849539` (`0.21.0`)
- Arm compiler: GNU 15.2.1, project-local pinned toolchain
- Device: breadboarded Seed3, serial `200364500000`
- Running control: normal `Variasynth Analog`, read-back-verified 400 MHz
  image
  `884b8f81d5955cd993526fa3878d61d020e76a0c8f919e20d1e461ef588944f3`,
  126,404 bytes
- Fixed audio contract: 48 kHz, 48-frame codec callback, four Parts, eight
  shared slots, analog stereo output
- Exact host audio control:
  `6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f`
- Exact DSP-probe control:
  `64d705ea371095eed15f917a8316821d81857e8be397605900b16d34ea09da3d`

The prior 400 MHz all-controller run reported 75–78% render load, 81–86%
complete-callback load, queue high-water 36, maximum application 16, and
repeated `CC 107` movement. The queue peak is consistent with the fixture's
eight initial note-ons immediately followed by its first 28-CC group. The
candidate therefore uses two fixed application ceilings:

- at most 40 total events, enough for the observed 36-event peak with four
  events of explicit margin; and
- at most 16 high-cost events, preserving the predecessor ceiling for note,
  note-off, pitch-bend, panic, oscillator-ratio, and cutoff events.

CC 16, CC 18, and CC 74 are high-cost because their target conversion uses a
transcendental. Every non-parameter event is conservatively high-cost because
it can scan, allocate, retarget, release, or update the eight-slot pool. The
exact startup group contains eight note-ons and four CC 18 events, so it fits
the high-cost ceiling while all 36 events fit the total ceiling. Cheap staged
parameter events can use the larger total bound only because their active-
voice publication is capped separately. Both bounds remain provisional until
their hardware fixtures are measured.

## Candidate contract

Refactor the existing `Engine::ControlChange` path into two explicit phases:

1. stage a recognized controller value into the addressed Part's target
   `StructureParameters`, returning whether that Part became dirty; and
2. publish a caller-supplied four-bit dirty-Part mask through the existing
   fixed eight-slot scan.

The ordinary public `ControlChange` entry point must compose those phases and
retain its immediate behavior for USB audio, standalone firmware, host tools,
and callers outside a declared batch. The analog callback alone accumulates
the dirty mask while draining its fixed event batch and publishes each dirty
Part once after the last applied event and before the first rendered sample.
The mask is callback-local; no unfinished transaction state may survive a
render boundary or queue resynchronization.

The drain stops after 40 total events or immediately after applying its 16th
high-cost event. If events remain, the existing service-limit counter advances.
Do not pop an event that cannot be applied at that boundary, discard work to
make a burst appear serviced, or raise either bound after seeing hardware
results.

Event order still has these meanings:

| Same-boundary order | Required final behavior before render |
| --- | --- |
| CC, then note-on | The note starts from the updated Part target; final publication is harmless and does not restart from a different value |
| Note-on, then CC | The note starts under the prior target and receives the final target before its first sample |
| Several CCs for one Part | Part state follows every event in order; active and pending voices receive only the final set once |
| Cross-Part replacement, then CC for the pending Part | The pending start receives the final new-Part state; the old live fade-out is not retargeted |
| Repeated equal target | One final publication preserves the current target and the existing finite smoothing-window rule |
| Parameter CC around note-off or panic | Note lifecycle remains ordered; publication cannot resurrect or regate a voice |
| Queue resynchronization | The queue is discarded and every Part is released before any newly drained batch; no stale dirty mask exists |

Pitch bend remains immediate and is not coalesced. No controller mapping,
value conversion, smoother coefficient, smoothing duration, filter update,
voice allocation, replacement transition, render code, sample rate, block
size, compiler setting, or clock profile may change in this experiment.

Add one analog-only diagnostic, `CC 98`, for the largest measured complete
callback cost outside the timed render region in the preceding snapshot
interval. Compute it per callback as complete callback cycles minus that
callback's render cycles; do not infer it by subtracting two unrelated peak
reports. It includes event application, output copying, and snapshot work.
Retain `CC 100`, `CC 103`, `CC 106`, `CC 107`, and `CC 122` unchanged.

## Host proof

Before hardware:

1. add an immediate-versus-staged regression that begins from identical
   Engine state and requires exact rendered samples and lifecycle snapshots
   after:
   - several CCs for the same and different Parts;
   - CC/note-on and note-on/CC orderings;
   - a pending cross-Part replacement;
   - repeated equal targets during an unfinished smoothing interval; and
   - note-off and all-notes-off interleavings;
2. retain the existing queue discard/reuse regression as the host proof that
   overflow recovery cannot replay discarded events;
3. run Release tests plus ASan/UBSan;
4. require the accepted render WAV and DSP-probe hashes exactly;
5. run three complete render-benchmark passes and require no regression above
   3% in the median stable-eight, moving-CC17, or moving-CC18 result; and
6. build the 400 MHz analog image, record raw size, flash/SRAM use, and hash,
   and require it to remain within the 131,072-byte direct-flash prototype
   region.

The staged regression must compare actual output, not only final Part values.
If exact equivalence is impossible, stop and explain the state distinction
before defining any tolerance.

## Hardware fixtures

After the host gates pass:

1. require exactly one STM32 internal-flash ROM-DFU target;
2. flash only through `make flash-internal` and verify byte-for-byte readback;
3. reset normally, confirm `Variasynth Analog`, and panic all four Parts;
4. run the stable eight-slot hold;
5. run the exact 60-second all-controller soak without changing its initial
   note timing, 28-controller burst, rate, duration, or values;
6. with eight slots held, run separate 10-second repeated 40-event bursts of
   CC 16, pitch bend, and note-on traffic; require each high-cost burst to stop
   at the 16-event ceiling without a callback deadline miss, queue overflow,
   resynchronization, or stuck final voice;
7. retain complete channel-16 diagnostic logs including at least three final
   zero-voice reports; and
8. restore the verified 400 MHz control if any identity, lifecycle, integrity,
   or deadline gate fails.

Bitwig and subjective listening are not required. Any audible instability
noticed incidentally is nevertheless a failure and must be recorded.

## Gates

| Condition | Pass rule |
| --- | --- |
| Identity | Source, submodules, compiler, image hash and size, flashed serial, and readback are exact |
| Fixed bound | Source and Cortex inspection show at most 40 queue pops, at most 16 high-cost applications, and at most four Part publications before one render |
| Host semantics | Immediate and staged fixtures produce exact samples and matching lifecycle snapshots for every declared ordering |
| Host signal | Accepted render WAV and DSP-probe hashes remain exact; all samples are finite |
| Host timing | Three-pass stable-eight, CC17, and CC18 medians each regress by no more than 3% |
| Service | Exact hardware soak reaches at least 28 applied events, `CC 107` does not advance, and no backlog persists into the next 100 ms group |
| High-cost guard | Each 40-event high-cost burst applies at most 16 events at one boundary, advances `CC 107` when backlog remains, drains between 100 ms groups, and causes no deadline miss |
| Publication overhead | Candidate `CC 98` is at most 15% during the exact soak; record `CC 100` and `CC 103` separately |
| Callback safety | `CC 99` remains unchanged and complete callback load remains below 100% |
| Lifecycle | Eight slots remain active during the soak and all Parts return to zero after panic; allocation and replacement counters remain explainable |
| Integrity | `CC 105` and `CC 114` remain unchanged; no stuck voice, non-finite output, reset, enumeration failure, or unexplained step occurs |
| Storage | Candidate fits internal flash without weakening diagnostics, tests, or the audio contract; exact growth is recorded |

The transaction may be retained if its own semantic, fixed-bound, service,
high-cost-guard, publication-overhead, callback-safety, lifecycle, integrity,
and storage rows pass. A retained transaction does **not** close the 30%
render-headroom gate if `CC 103` still exceeds 70%; that result instead becomes
the clean starting point for the separately predeclared Part-owned
control-trajectory study.

If the 40-event bound itself causes a deadline miss under the exact fixture,
reject the bound and transaction together rather than hiding backlog or
raising the clock. Do not reduce slot count, alter the workload, change the
synthesis output, or adopt 480 MHz after observing the result.

## Results

### Host and build screening

Candidate source commit:
`1839199f7c8e90e9401f7f92d7e94be428a50221`.

The Release suite passed, including exact immediate-versus-staged output for
the declared mixed event orders, repeated targets during an unfinished ramp,
panic, and pending cross-Part replacement. The queue discard/reuse and new
high-cost classification regressions passed. ASan/UBSan also passed. The first
sanitizer invocation requested leak detection, which Apple’s sanitizer runtime
does not support and aborted before executing the test; the same built suite
then passed with leak detection disabled and address/undefined checks active.

The five-second render and DSP probe retained their accepted hashes exactly:

| Artifact | SHA-256 |
| --- | --- |
| `artifacts/part-publication-final.wav` | `6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f` |
| `artifacts/part-publication-final-dsp-probe.txt` | `64d705ea371095eed15f917a8316821d81857e8be397605900b16d34ea09da3d` |

Three complete render-benchmark passes produced these outer medians:

| Fixture | Accepted control | Candidate | Change | Gate |
| --- | ---: | ---: | ---: | --- |
| Eight voices stable | 149.333 ns/frame | 150.041 ns/frame | +0.474% | Passed |
| Eight voices, CC 17 moving | 166.777 ns/frame | 168.903 ns/frame | +1.275% | Passed |
| Eight voices, CC 18 moving | 152.918 ns/frame | 154.026 ns/frame | +0.725% | Passed |

The raw benchmark is
`artifacts/render-benchmark-part-publication.txt`, SHA-256
`8f7e2fc2bcf6783c83c2e123d8167cae6d2eb119736b5b7f0097b2067f77c6fa`.
All three measured changes are inside the predeclared 3% limit; the checksum
remained `108.529350281` in every pass.

The 400 MHz analog candidate uses 127,868 bytes of flash, 28,032 bytes of
primary SRAM, and 16,384 bytes of RAM_D2. Its raw image is 127,868 bytes with
SHA-256
`105f3bfc0ab096cc4c57aafda0a0ece206f5fa4a20bbfa3a9ae33e3b5f274318`.
Relative to the running 126,404-byte control, it adds 1,464 flash bytes and 16
primary-SRAM bytes, leaving 3,204 bytes in the direct-flash prototype region.
USB and standalone firmware also build successfully.

LTO inlines the event application and Part publication into the analog
callback. The candidate callback begins at `0x08005a84` and is `0x3df4` bytes.
Its Cortex code compares the total event count with 40, the high-cost count
with 16, and the dirty-Part loop with 4 before calling the constant-propagated
render. The retained disassembly is
`artifacts/part-publication-callback-disassembly.txt`, SHA-256
`5c31c7aa8794367019f4e1c14748746c02b4b90edd84ba92fa4e44e738d29e46`.

All host, signal, timing, fixed-bound, and storage gates therefore pass.

### Seed3 measurement

Exactly one STM32 internal-flash ROM-DFU target was present on Seed3 serial
`200364500000`. The guarded
`make flash-internal FLASH_VARIANT=analog ANALOG_FIXTURE=engine` path wrote all
127,868 bytes of image
`105f3bfc0ab096cc4c57aafda0a0ece206f5fa4a20bbfa3a9ae33e3b5f274318`
and read them back byte for byte. After normal reset, `Variasynth Analog`
enumerated over CoreMIDI, the panic probe passed, and ROM DFU was absent.

The initial zero-state capture contains 16 complete reports: zero voices, 2%
idle render and callback load, zero publication overhead, and no deadline,
overflow, over-70, service-limit, or resynchronization movement. Its queue
high-water value of four came from the four-Part panic.

The unchanged 15-second eight-slot hold then measured 65% maximum render load
and 68% maximum complete-callback load. Its first moving report measured 4%
callback work outside rendering; sustained reports measured zero. The queue
high-water mark and largest applied batch were eight. Every named fault and
threshold counter remained zero, and release returned the engine to zero
voices.

The exact 60-second all-controller fixture produced 72 complete reports. Its
first combined eight-note/28-controller boundary reported batch 36, 79%
render, 85% complete-callback, and 7% non-render callback work. Every later
moving boundary reported batch 28; render held at 75–78%, complete callback at
78–81%, and directly measured non-render work at 3%. `CC 107` remained zero:
all 28-event groups were applied before the first sample and no backlog
survived into the next 100 ms group. Queue high-water was 36 of 128. Deadline,
overflow, and resynchronization counters remained zero, and the final panic
returned the engine to zero voices.

The transaction therefore closes the event-publication and callback-service
part of this fixture. It does not close its render margin: `CC 106` advanced
and wrapped throughout, and the 75–79% render measurements remain above the
70% gate.

Separate repeated 40-event high-cost fixtures produced:

| Event family | Max `CC 98` | Max callback | Max render | Max queue | Max batch | `CC 107`, modulo 128 | `CC 106` behavior | Final voices |
| --- | ---: | ---: | ---: | ---: | ---: | --- | --- | ---: |
| CC 16 | 3% | 73% | 70% | 40 | 16 | advanced and wrapped, `0 -> 46` | inherited `126`, advanced to `16` in the first moving interval, then held | 0 |
| Pitch bend | 3% | 67% | 64% | 40 | 16 | advanced and wrapped, `46 -> 83` | held at inherited `16` | 0 |
| Note on | 10% | 76% | 67% | 40 | 16 | advanced and wrapped, `83 -> 2` | held at inherited `16` | 0 |

In all three runs, the largest applied boundary was exactly the declared 16
high-cost events. Queue high-water never exceeded the newly enqueued group of
40 despite a new group every 100 ms; together with zero overflow, this is
evidence that each 24-event remainder drained before the next group. The
service-limit counter advanced as required whenever work remained. `CC 99`,
`CC 105`, and `CC 114` stayed at zero throughout. The final panic capture
contains 19 complete zero-voice reports at 2% idle load; its inherited
`CC 107 = 2` did not move.

Raw hardware evidence remains local and ignored:

| Artifact | Complete reports | SHA-256 |
| --- | ---: | --- |
| `artifacts/part-publication-baseline-105f3bfc-midi.log` | 16 | `7202a4b88f2cf72890dd9eba5c81f76011cc5e6213eb66d5198f76a6cbd03286` |
| `artifacts/part-publication-hold8-105f3bfc-midi.log` | 28 | `9f3a1310d0dc860ce715a4b58bb01ebfbffd96a562f4525189915d053123c14e` |
| `artifacts/part-publication-allcc-105f3bfc-midi.log` | 72 | `54dc32d766c461b9dc73aac6adc812297c80c61b5dcff51c42fa2f934155ab3b` |
| `artifacts/part-publication-burst-cc16-105f3bfc-midi.log` | 70 | `2b2e8fd1aee73d1e7295d141b6554e77fa53e7f5d80b1a24bf8007594cbf93bc` |
| `artifacts/part-publication-burst-pitch-105f3bfc-midi.log` | 25 | `6ed09fd44001f20aa8de300be34f56a7c951e6d5f8719cc7d3d8da3970f55970` |
| `artifacts/part-publication-burst-note-105f3bfc-midi.log` | 26 | `e8997884dc3d37b849d4a4eddc45e628b8f98ba7c4d1464a81067e6d6fd1fb29` |
| `artifacts/part-publication-final-zero-105f3bfc-midi.log` | 19 | `f80827d705db4e1a47471cd15af8c2570194648392759753b5f2c870e7e9c65a` |

No subjective listening fixture was used or required. No reset, enumeration
loss, stuck voice, or other incidental instability was observed.

## Disposition

**Retained.** The identity, fixed-bound, host-semantics, host-signal,
host-timing, service, high-cost-guard, publication-overhead, callback-safety,
lifecycle, integrity, and storage gates pass. The accepted implementation is
commit `1839199f7c8e90e9401f7f92d7e94be428a50221`; the connected Seed3 remains in
normal `Variasynth Analog` mode on its read-back-verified image.

The broad 400 MHz automation render gate remains explicitly open at 75–79%.
The next synthesis-runtime experiment is Part-owned generic control
trajectories, not another event-drain change. The analog image also leaves
only 3,204 bytes in the direct internal-flash prototype region, so larger
runtime growth remains gated by the boot-managed application-layout study.
