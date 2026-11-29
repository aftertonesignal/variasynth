# Part-owned generic control trajectories — 2026-07-31

## Question

Can PhaseFold advance one exact generic control trajectory per Part, rather
than one duplicate trajectory per attached voice, while preserving every
currently observable sample and lifecycle distinction and bringing the exact
eight-slot automation fixture to at least 30% complete-callback headroom on
one 400 MHz Seed3?

This is a synthesis-runtime ownership experiment. Same-boundary event
publication is already accepted and is not being changed. The candidate must
not reduce voice count, alter the 48 kHz/48-frame contract, raise the clock,
selectively skip individual smoother values, or weaken the callback gate.

## Identity and controls

- Predeclaration parent:
  `8f6d154c5975fa133a8bfb9819608ada803d480b`
- Worktree before this record: clean
- Accepted publication implementation:
  `1839199f7c8e90e9401f7f92d7e94be428a50221`
- Accepted PhaseFold DSP basis:
  `010446c2c1c6d444a7d7516f3ae58e68a6a3396b`
- libDaisy:
  `9498417add4a4c76bc10737d5e9f43750a4da639` (`v8.1.0`)
- TinyUSB:
  `dae3f9a366bfcddbf9dcf1b48d7500286a849539` (`0.21.0`)
- Arm compiler: GNU 15.2.1, project-local pinned toolchain
- Device: breadboarded Seed3, serial `200364500000`
- Running control: normal `Variasynth Analog`, read-back-verified 400 MHz
  image
  `105f3bfc0ab096cc4c57aafda0a0ece206f5fa4a20bbfa3a9ae33e3b5f274318`,
  127,868 bytes
- Last device state: 19 complete zero-voice reports at 2% idle load; deadline,
  overflow, and resynchronization counters zero; inherited `CC 106 = 16` and
  intentionally exercised `CC 107 = 2` unchanged through the closing reports
- Fixed audio contract: 48 kHz, 48-frame codec callback, four Parts, eight
  shared slots, analog stereo output, 400 MHz
- Exact float-render control:
  `6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f`
- Exact DSP-probe control:
  `64d705ea371095eed15f917a8316821d81857e8be397605900b16d34ea09da3d`
- Current binaries: USB 112,876 bytes
  (`fd319d9a1d18ceb68f14411db401e78765dc5cbb68ee3a7feedaf4e36e06f152`),
  analog 127,868 bytes (`105f3bfc…4318`), and standalone 109,772 bytes
  (`559550dbd80d0ca91a6adb6308c690043bd6c6e0eac50f0532a6138d17b07f10`)

The accepted three-pass benchmark control is
`artifacts/render-benchmark-part-publication.txt`, SHA-256
`8f7e2fc2bcf6783c83c2e123d8167cae6d2eb119736b5b7f0097b2067f77c6fa`.
Its outer medians are 150.041 ns/frame for stable eight voices, 168.903
ns/frame for moving CC 17, and 154.026 ns/frame for moving CC 18.

The accepted hardware control is recorded in
[`2026-07-31-same-boundary-part-publication.md`](2026-07-31-same-boundary-part-publication.md):
stable eight-slot render/callback maxima are 65%/68%; the exact automation
fixture reaches a 79% first render interval and 75–78% thereafter, with an 85%
first complete callback and 78–81% thereafter. Its sustained directly measured
callback work outside rendering is 3%, `CC 107` remains zero, and all 28-event
groups are applied at one boundary.

## Why this is not the rejected mask design

The three rejected selective-smoothing candidates left ownership in each
voice and attempted to dispatch only the individual values whose targets
differed. They were compiler-layout-sensitive and failed their predeclared
static, stable-cost, filter-control, or exact-probe gates.

This candidate does not add a per-value mask and does not skip members of the
ten-value group. Whenever a Part trajectory moves, it advances the same ten
`SmoothedValue` recurrences and uses the same fixed 10 ms completion counter as
the accepted implementation. The independent variable is ownership: one
advance per moving Part instead of one identical advance per attached voice.

## Candidate ownership contract

Factor the existing ten render-domain generic values into one fixed
`PhaseFoldControlTrajectory`:

1. oscillator ratio;
2. phase index;
3. scaled phase warp;
4. edge mix;
5. ring mix;
6. fold drive;
7. filter morph;
8. voice gain;
9. equal-power left pan gain; and
10. equal-power right pan gain.

The object contains the existing ten smoothers and one fixed sample counter.
It performs no allocation, I/O, locking, division, transcendental, graph work,
or input-bounded iteration while advancing. Target preparation, including pan
lookup, remains at event publication.

`Engine` owns four such trajectories, one per Part. A four-bit moving mask
allows the stable frame path to bypass Part advancement with one fixed test.
When any bit is set, a fixed four-Part pass advances each selected trajectory
once before any voice renders that frame. All attached voices of that Part
then read the same already-advanced values.

Each `PhaseFoldVoice` retains its existing local ten-value trajectory as a
bounded compatibility fallback. This is not a second normally rendered
Structure and does not add a voice. A voice is either:

- **attached**, reading the Part trajectory without advancing its local copy;
  or
- **detached**, advancing and reading its local copy exactly as the accepted
  implementation does now.

The local fallback preserves sample identity for the cases where current
semantics deliberately make one voice's control state differ from its Part:

| Event or state | Required candidate behavior |
| --- | --- |
| Fresh note while the Part trajectory is stable at the current target | Attach immediately; shared and legacy values are exactly equal |
| Fresh note while the Part is moving | Start locally and snap to the latest Part target, matching current fresh-start behavior; attach only after local and Part trajectories are both stable and exactly equal |
| Compatible same-Part retarget while the Part is moving | Copy the complete Part trajectory into the local fallback before applying the retarget, then retain the current 10 ms reset behavior |
| Compatible retarget while Part and local state are stable and equal | Remain attached; the no-op generic path stays exact |
| Generic target update for an attached voice | Update the Part trajectory once; do not duplicate the same recurrence in that voice |
| Generic target update for a detached voice | Update its local target and counter as today while also updating the Part trajectory |
| Incompatible cross-Part replacement | Copy the old live Part trajectory locally before fade-out; later changes to either Part cannot retarget the old live waveform |
| Pending new-Part start | Retain final pending `StructureParameters`; at zero, start at the pending target and attach only if the new Part trajectory is stable and exactly equal |
| Note-off or panic while pending | Preserve the existing no-regate and zero-boundary cancellation behavior |
| Repeated or overlapping target | Preserve the current target, current value, coefficient, fixed 10 ms reset, and exact snap rule in whichever trajectory owns that voice |

Reattachment is permitted only when all ten current values and targets are
bitwise equal, both counters are zero, and no incompatible old-Part fade-out
is in progress. It occurs before a sample that would read identical values;
therefore it may not create an output change.

Pitch, velocity, envelope, oscillator phases, oversampling memories, filter
integrators, filter physical-coefficient smoothing, replacement gain, and all
note lifecycle state remain per voice. This experiment does not share filter
state or interpolate dependent filter coefficients.

## Event-order requirements

The accepted same-boundary transaction remains the only event-publication
point. The ownership model must preserve these results exactly:

| Same-boundary order | Required state before first sample |
| --- | --- |
| CC, then fresh note | New note uses the final target locally; existing attached voices use the Part trajectory from its prior current value |
| Fresh note, then CC | New note begins at the prior stable target and follows the newly published Part trajectory with its peers |
| CC, then compatible retarget | Retarget starts from the correct pre-render current state and retains the legacy 10 ms reset |
| Cross-Part replacement, then CC for pending Part | Old waveform stays detached from the new Part; pending start retains the final new-Part target |
| CC for old Part, then cross-Part replacement | Old waveform receives that update only if it was published before replacement; a merely staged update cannot cross the zero-boundary ownership change |
| Panic between controller events | No trajectory publication can resurrect or regate the released or cancelled state |

Immediate `Engine::ControlChange()` must continue composing stage and publish.
Pitch bend remains immediate and voice-owned. Queue limits, diagnostic fields,
parameter mapping, sample rate, clock, slot allocation, and callback staging
must not change.

## Host proof and resource gates

Before hardware:

1. add exact trajectory tests for stable, minimum, maximum, repeated, and
   overlapping targets over every sample through final snap;
2. add lifecycle regressions for fresh start during movement, compatible
   retarget during movement, exact reattachment, incompatible old-Part
   detachment, pending target update, note-off, and panic;
3. require the existing same-boundary immediate-versus-staged and pending-
   replacement regressions to remain exact;
4. run Release and ASan/UBSan tests;
5. require the five-second float WAV and complete DSP-probe text to retain
   their accepted hashes exactly; any difference rejects the candidate rather
   than being relabeled an intentional sound change;
6. run three complete render-benchmark passes. Use the median of the three
   printed medians: stable eight and moving CC 18 may regress by no more than
   1% from 150.041 and 154.026 ns/frame, while moving CC 17 must improve by at
   least 3% from 168.903 ns/frame;
7. build USB, analog, standalone, and analog-boost variants; record flash,
   primary SRAM, RAM_D2, raw image sizes, and SHA-256 values; the 400 MHz
   analog image must still fit the 131,072-byte direct-flash prototype region;
8. inspect the exact analog Cortex image and require one stable moving-mask
   bypass, at most four Part advances, ten fixed recurrence updates per moving
   Part, one attached/local choice per active voice, and no allocation, call
   through a function pointer, division, transcendental, lock, retry, or
   input-bounded loop in the new per-sample work; and
9. audit every reset, start, retarget, detach, pending, release, completion,
   and reattachment path for a single valid trajectory owner.

The direct analog control has only 3,204 flash bytes free. A fit failure stops
this candidate before hardware and advances the already-required boot-managed
application-layout experiment. Do not remove diagnostics or tests, raise the
clock, or weaken lifecycle behavior to manufacture a fit.

## Conditional Seed3 fixtures

Only after every host, signal, timing, static, and storage gate passes:

1. require exactly one STM32 internal-flash ROM-DFU target;
2. flash only through `make flash-internal FLASH_VARIANT=analog
   ANALOG_FIXTURE=engine` and verify every byte by readback;
3. reset normally, confirm `Variasynth Analog`, panic all Parts, and retain at
   least three zero-voice reports;
4. repeat controlled 15-second one-, four-, six-, and eight-slot holds;
5. repeat the standard dense transition fixture;
6. repeat isolated moving CC 17 and CC 18 fixtures for 15 seconds each;
7. repeat the exact unchanged 60-second, 280-controller-change-per-second
   automation fixture with eight voices across four Parts;
8. retain complete channel-16 diagnostic logs and hashes; and
9. panic all Parts and retain at least three final zero-voice reports.

Bitwig and subjective listening are not required because signal identity is a
host gate. Any incidental click, timbral divergence, reset, note hang, or
enumeration loss is nevertheless a failure and must be recorded.

## Gates

| Condition | Pass rule |
| --- | --- |
| Identity | Source, submodules, compiler, control artifacts, image, flashed serial, and readback are exact |
| Ownership | Every live voice has exactly one generic trajectory owner; old-Part fade-out and pending new-Part state cannot alias |
| Fixed cost | Source and Cortex establish at most four Part trajectory advances and eight attached/local selections per sample with no unbounded or forbidden work |
| Signal identity | Accepted WAV and DSP-probe hashes remain exact; all samples and trajectory values are finite |
| Lifecycle | Declared start, retarget, detach, pending, panic, release, and reattachment fixtures pass exactly |
| Host timing | Stable and CC 18 regress no more than 1%; CC 17 improves at least 3% across the predeclared three-pass statistic |
| Storage | Every variant builds and the analog candidate fits direct internal flash without weakening evidence or behavior |
| Stable hardware | Eight-slot render and complete callback are each at most 70%; `CC 106` does not advance |
| Dense hardware | Render and complete callback are each at most 70%; deterministic steal, replacement, and release pass |
| Isolated movement | CC 17 and CC 18 render and complete callback are each at most 70%; `CC 106` and `CC 107` do not advance |
| Broad automation | Exact 60-second render and complete callback are each at most 70%; `CC 106` and `CC 107` do not advance |
| Integrity | `CC 99`, `CC 105`, and `CC 114` do not advance; no stuck voice, non-finite output, reset, enumeration loss, or unexplained step occurs |

The candidate is retained only if every row passes. A host improvement without
exact signal/lifecycle identity, or a render improvement that leaves complete
callback above 70%, is useful evidence but not acceptance. Any failure restores
the verified control image if the candidate reached hardware and records the
smallest next discriminating pivot.

## Results

The first attached/local implementation was screened and rejected before an
embedded build. It factored the ten smoothers into a reusable trajectory,
owned four instances in `Engine`, advanced every moving Part before the voice
pass, and retained one local instance in every voice for the declared fallback
semantics. Existing Release tests passed.

The five-second float WAV remained exact:

`artifacts/part-trajectory-candidate.wav`

`6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f`

The complete DSP probe did not. The candidate artifact is:

`artifacts/part-trajectory-candidate-dsp-probe.txt`

`cdd9a22fef644d463136ae0fbbaafd207eacba341cdee4dd412f30ef140452ad`

Its only printed difference from the accepted probe was the CC 16 stress row:

- event-boundary delta changed from `0.013815` to `0.013814`; and
- maximum other delta changed from `0.034758` to `0.034759`.

Those one-millionth-scale differences are not evidence of an audible defect,
but this experiment required the complete text hash exactly and explicitly
forbade relabeling a difference after observation. The signal gate therefore
failed.

One benchmark run had already been taken as a diagnostic before the hash
comparison completed:

| Fixture | Accepted control | Candidate diagnostic | Change |
| --- | ---: | ---: | ---: |
| Eight stable voices | 150.041 ns/frame | 148.562 ns/frame | -0.986% |
| Eight voices, CC 17 moving | 168.903 ns/frame | 160.932 ns/frame | -4.719% |
| Eight voices, CC 18 moving | 154.026 ns/frame | 162.479 ns/frame | +5.488% |

This was not the predeclared median of three and is not promoted to a timing
gate result. It nevertheless supplies no reason to continue after the signal
failure: the intended generic-moving reduction appears, while the filter-only
control is materially worse in that preliminary layout. The checksum changed
from the accepted `108.529350281` to `108.528717041`, consistent with the
failed exact-signal screen.

No sanitizer build, firmware build, Cortex inspection, flash, or hardware run
occurred because none could repair the failed exact hash. All candidate source
edits were reverted. Release tests then passed again, and fresh restored
artifacts returned exactly to the accepted hashes:

| Restored artifact | SHA-256 |
| --- | --- |
| `artifacts/part-trajectory-restored.wav` | `6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f` |
| `artifacts/part-trajectory-restored-dsp-probe.txt` | `64d705ea371095eed15f917a8316821d81857e8be397605900b16d34ea09da3d` |

## Disposition

**Rejected before firmware.** The exact-signal row failed, and the candidate
was fully reverted. The connected Seed3 was not touched and remains on the
read-back-verified `105f3bfc…4318` image recorded above.

This rejects the exact advance-before-voice attached/local source arrangement;
it does not establish that Part ownership is mathematically or audibly
unsound. The generic-moving diagnostic became 4.719% faster while the standard
WAV stayed exact. The stronger next hypothesis is that an ownership refactor
needs an explicitly bounded floating-point comparison and a stable/filter
fast-path gate, not a promise that compiler reorganization will preserve every
reported decimal bit. Any successor must be predeclared independently, retain
the accepted lifecycle contract, preserve the exact standard WAV, add a raw
deterministic automation comparison, and still stop before firmware if the
filter-only host control regresses.
