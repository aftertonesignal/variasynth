# PhaseFold controller-cost isolation — 2026-07-31

## Question

Which individual PhaseFold controller family, if any, reproduces the elevated
render cost seen during the failed eight-slot, 280-CC-per-second automation
soak?

The strongest current hypothesis is cutoff or resonance movement because the
topology-preserving filter recomputes coupled normalization from smoothed
physical state. This experiment tests that attribution before any firmware or
filter implementation change.

## Fixed identity and conditions

- Firmware source: accepted DSP commit
  `010446c2c1c6d444a7d7516f3ae58e68a6a3396b`; later commits through host-tool
  commit `c2704e69c2f0f094c126e35fafb9ae8bf3dbb4e6` change only documentation and
  host tooling
- Host probe: commit `c2704e69c2f0f094c126e35fafb9ae8bf3dbb4e6`
- Device: Seed3 serial `200364500000`
- Read-back-verified analog image:
  `884b8f81d5955cd993526fa3878d61d020e76a0c8f919e20d1e461ef588944f3`,
  126,404 bytes
- Profile: 400 MHz, 48 kHz codec/SAI, 48-frame callback
- MIDI-only product: `Variasynth Analog`
- Bitwig stopped; no listener action or audio capture required
- Last recorded zero-voice state: 2% render/callback load, deadline misses
  zero, queue overflows zero, resynchronizations zero, cumulative
  `CC 106 = 1`, and cumulative `CC 107 = 95`
- No firmware build, flash, reboot, clock change, topology change, or parameter
  change is part of this experiment

The cumulative counters are modulo 128. Each run must compare report-to-report
changes from its own observed starting value. An absolute nonzero value inherited
from the earlier stress fixture is not a new failure, and no exact event count
may be inferred across a wrap.

## Fixture

For each selected controller, `midi_probe`:

1. sends four-Part all-notes-off;
2. paces CC 17–23 to value 64 on each Part in seven groups of four, separated
   by 10 ms, then waits 25 ms;
3. starts two notes on each Part for eight active slots;
4. moves only the selected controller on all four Parts once per 100 ms for
   15 seconds; and
5. sends four-Part all-notes-off and retains two seconds of release.

The moving interval contains 40 controller events per second, not the prior
280. Four events per step are below the callback's 16-event application bound.
The common parameter reset makes the seven comparisons begin from the same
nonselected Part targets while preserving each Part's fixed preset state for
controls outside CC 17–23.

Run in this order so the five nonfilter controls are observed before either
filter control can advance the cumulative render threshold counter:

```sh
build/host/midi_probe --device "Variasynth Analog" --soak-seconds 15 --soak-controller 17
build/host/midi_probe --device "Variasynth Analog" --soak-seconds 15 --soak-controller 20
build/host/midi_probe --device "Variasynth Analog" --soak-seconds 15 --soak-controller 21
build/host/midi_probe --device "Variasynth Analog" --soak-seconds 15 --soak-controller 22
build/host/midi_probe --device "Variasynth Analog" --soak-seconds 15 --soak-controller 23
build/host/midi_probe --device "Variasynth Analog" --soak-seconds 15 --soak-controller 18
build/host/midi_probe --device "Variasynth Analog" --soak-seconds 15 --soak-controller 19
```

Capture channel-16 diagnostics to one ignored raw log per controller:
`artifacts/seed3-analog-isolate-ccNN-884b8f81-midi.log`. Start the receiver
before its probe and retain the zero reports after release. Finish with a
four-Part panic and at least three complete zero-voice reports in
`artifacts/seed3-analog-isolate-final-zero-884b8f81-midi.log`.

## Gates and interpretation rules

| Condition | Rule |
| --- | --- |
| Identity | Exact source, host probe, running image, command, duration, order, and raw-log hash recorded |
| Reports | At least 12 complete eight-voice reports per controller after excluding the first report at count |
| Lifecycle | Eight voices observed in every moving interval; every run and final panic return to zero |
| Render cost | Record maximum `CC 103`; any report above 70% or any `CC 106` change is an individual-controller headroom failure |
| Callback cost | Record maximum analog `CC 100` separately; 70% remains the headroom threshold |
| Event isolation | `CC 107` must not change during any selected run; a change makes that run fixture-invalid |
| Handoff | `CC 99`, `CC 105`, and `CC 114` must not change |
| Queue | `CC 101` must remain below 128; record its maximum |

The filter hypothesis is isolated only if CC 18 and/or CC 19 individually
fails the render gate while CC 17 and CC 20–23 all pass it. If no individual
controller fails, the prior result points instead to combined moving-state
cost, event burst shape, or an interaction among parameters. If a nonfilter
controller fails, broaden attribution to that state path. Do not design a
filter optimization from a mixed or fixture-invalid result.

## Results

### Execution note

The first CC 17 receiver was stopped with `SIGINT`, which did not terminate
that `receivemidi` process. It continued capturing later controller runs into
the same file. The exact receiver and its waiting shell were identified and
terminated before CC 18 and CC 19. The mixed log was preserved, excluded from
the isolated comparison, and hashes as:

`artifacts/seed3-analog-isolate-cc17-multirun-contaminated-884b8f81-midi.log`

`05a0eb8f2f59c258b85b5991a3fe859b6258a85a56ed55d5665dcd3383a3712b`

CC 17 was then repeated into a clean log. The first CC 22 receiver began too
late to meet the 12-report gate; its 8-report log was retained as
`artifacts/seed3-analog-isolate-cc22-884b8f81-midi.log`, SHA-256
`7b0a636124d24dddca0e07a670161387a9b87732c0d84c3628eb4a743d9dbd30`,
and excluded. A complete CC 22 repeat supplied the accepted comparison.

These receiver corrections changed clean-log order but not firmware, device
state, parameter baseline, moving workload, duration, or per-run gates. Every
accepted run contains its own pre-run counter state, at least 14 evaluated
eight-voice reports, and post-release zero reports.

### Controller comparison

The table excludes the first report at eight voices from the rounded maxima,
as predeclared. `CC 106` start, first-eight, and final values are shown
separately because moving the selected parameter begins immediately after
note creation and threshold crossings in that first interval remain valid
evidence.

| CC | Parameter | Reports at 8 | Evaluated | Max `CC 103` | Max `CC 100` | `CC 106` start → first 8 → final | Disposition |
| ---: | --- | ---: | ---: | ---: | ---: | --- | --- |
| 17 | Fold | 15 | 14 | 70% | 72% | 37 → 81 → 102 | Render exact and callback fail |
| 20 | Filter morph | 15 | 14 | 70% | 71% | 66 → 97 → 99 | Render exact and callback fail |
| 21 | Phase warp | 16 | 15 | 71% | 72% | 99 → 109 → 33 | Render and callback fail; counter wrapped |
| 22 | Edge mix | 16 | 15 | 70% | 72% | 102 → 11 → 29 | Render exact and callback fail; counter wrapped |
| 23 | Ring interaction | 15 | 14 | 69% | 72% | 127 → 37 → 37 | First-interval render exact and callback fail; counter wrapped |
| 18 | Filter cutoff | 15 | 14 | 68% | 70% | 37 → 37 → 37 | Pass |
| 19 | Filter resonance | 15 | 14 | 68% | 70% | 37 → 37 → 37 | Pass |

`CC 107` remained at its inherited value 95 in every accepted report. `CC 99`,
`CC 105`, and `CC 114` remained zero. `CC 101` remained at the inherited
high-water mark 28 of 128, so none of these runs established a larger queue
depth. Every run observed eight voices and returned to zero.

Raw accepted logs:

| CC | Artifact | SHA-256 |
| ---: | --- | --- |
| 17 | `artifacts/seed3-analog-isolate-cc17-884b8f81-midi.log` | `6d099ec2a9d207fc39fd0d70df028041be0520d0d91dcbedea91256f8cb1235f` |
| 18 | `artifacts/seed3-analog-isolate-cc18-884b8f81-midi.log` | `69c81d8b8a0346a7a59e5ab7f4c13f4e9b8c437211edc566590d8fd3fbe53490` |
| 19 | `artifacts/seed3-analog-isolate-cc19-884b8f81-midi.log` | `835f5cbcce2afc16e9551bca6920fbb0ba11568368ebd877b98a200d77f89a8e` |
| 20 | `artifacts/seed3-analog-isolate-cc20-884b8f81-midi.log` | `5948d4ad057d917a0038807e5f27ceeb2d0c9b6d0bdc8dfa293540e4e42dcaf3` |
| 21 | `artifacts/seed3-analog-isolate-cc21-884b8f81-midi.log` | `9942649612c8da0c8b5cebc41e83c48cc5f83d9434eae3cfb8f0afea56d49257` |
| 22 | `artifacts/seed3-analog-isolate-cc22-repeat-884b8f81-midi.log` | `4192afccaa4907a72043368d7341247f59d46091097ed8dacc9a4497699567db` |
| 23 | `artifacts/seed3-analog-isolate-cc23-884b8f81-midi.log` | `f3a4aaa24bd6dc4dc67f1a52a4818134e2901b972de42d889d4c68c30b667cd1` |

### Final state

A final four-Part panic produced nine complete reports at zero voices and 2%
render/callback load. `CC 106 = 29` and `CC 107 = 95` remained unchanged;
deadline misses, queue overflows, and resynchronizations remained zero. The
closing log is
`artifacts/seed3-analog-isolate-final-zero-884b8f81-midi.log`, SHA-256
`02790702cb694e8ed2100b94bfb9b09c26e9f53fd35fe31ef36e45e55d9f7313`.
The board remains in normal mode on read-back-verified image `884b8f81…44f3`.

## Attribution and disposition

The filter-normalization hypothesis is rejected as the primary explanation
for this workload. Cutoff and resonance each remain below both headroom
thresholds and never advance the exact counter. Four of the five generic
controller families continue advancing `CC 106` after the first eight-voice
report; all five advance it in their first moving interval and fail callback
headroom.

Source behavior explains the split. `PhaseFoldVoice::ApplyParameters()` sets
targets for ten generic smoothed values after every parameter update. If any
one differs, one shared 10 ms counter becomes active. During that window,
`PhaseFoldVoice::Process()` calls `ProcessMoving()` for all ten values on every
sample of every affected voice, even though nine targets may already equal
their current values. Filter cutoff and resonance use the filter's separate
coherent smoothing path and do not activate this generic group when no generic
target changed.

This is strong source-and-workload attribution, not a per-instruction cycle
breakdown. The next bounded candidate should retain the common 10 ms
transition contract but track which generic values actually need smoothing
and update only those values. It must preserve the stable fast path, parameter
coherence, exact final targets, overlapping-update behavior, and fixed-cost
render bound. Predeclare signal, transition, numeric, host-cost, Cortex-path,
and identical Seed3 fixtures before changing firmware.
