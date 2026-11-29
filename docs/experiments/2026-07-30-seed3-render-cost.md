# Seed3 stable render-cost scaling — 2026-07-30

## Question

At the unchanged 400 MHz analog-engine checkpoint, how does stable
`Engine::Render` cost scale across one, four, six, and eight simultaneously
held voice slots, and which of those counts retains the required 30% peak
render headroom?

This experiment distinguishes a per-slot render-cost problem from event,
queue, and callback-transition costs. It does not change the synthesis
topology, accept a lower voice count, compare clock profiles, or establish the
final polyphony of later Structures.

## Predeclared fixture

### Identity and fixed conditions

- Fixture source commit:
  `bcedb7de51c5c0b95f51a3cec6e86c69b4b4bab3`
- Worktree at predeclaration: dirty only with this experiment record
- libDaisy:
  `9498417add4a4c76bc10737d5e9f43750a4da639` (`v8.1.0`)
- TinyUSB:
  `dae3f9a366bfcddbf9dcf1b48d7500286a849539` (`0.21.0`)
- Host probe build: Release, Apple clang 21.0.0, produced by `make test`
- Device image: read-back-verified analog engine
  `3ac9b3415a8a5f53de61d4ce9580d0a51c78e170f5eb0caffb00758ec1ad1768`,
  126,460 bytes
- The deployed image predates the fixture-only host-tool commit. No firmware
  source, binary, rebuild, reset, or flash changes during this measurement.
- Seed3 profile: 400 MHz, 48 kHz codec/SAI, 48-frame callback
- USB product and CoreMIDI destination: `Variasynth Analog`; no Seed
  CoreAudio endpoint
- Same breadboarded Seed3, CalDigit TS4 host connection, analog wiring, and
  MOTU 828 path as the accepted four-Part lifecycle control
- Bitwig stopped; no DAW, automation, audio capture, or listener action

`CC 103` times `Engine::Render` plus the adjacent output-step event
bookkeeping. It excludes PCM conversion, codec writes, TinyUSB service, and
the rest of the main loop. `CC 100` reports the complete codec callback.

### Independent variable and MIDI fixture

The only independent variable is the requested held-slot count:
one, four, six, or eight.

For each count, the Release host probe:

1. sends all-notes-off to Parts 1 through 4;
2. waits 250 ms;
3. sends the requested notes without automation or further MIDI traffic;
4. holds them unchanged for 15 seconds;
5. sends all-notes-off to all four Parts; and
6. preserves two seconds of release.

The graduated fixture fills one slot per Part before assigning a second slot
to any Part:

| Slot order | Part | MIDI note |
| ---: | ---: | ---: |
| 1 | 1 | 48 |
| 2 | 2 | 36 |
| 3 | 3 | 67 |
| 4 | 4 | 72 |
| 5 | 1 | 60 |
| 6 | 2 | 43 |
| 7 | 3 | 74 |
| 8 | 4 | 79 |

Commands:

```sh
build/host/midi_probe \
  --device "Variasynth Analog" \
  --hold-seconds 15 \
  --held-voices COUNT
```

Each count has a separate complete channel-16 diagnostic log:

- `artifacts/seed3-analog-hold-1-3ac9b341-midi.log`
- `artifacts/seed3-analog-hold-4-3ac9b341-midi.log`
- `artifacts/seed3-analog-hold-6-3ac9b341-midi.log`
- `artifacts/seed3-analog-hold-8-3ac9b341-midi.log`

The first report after a slot-count transition is excluded from stable-cost
maxima because it may include note lifecycle work. Stable reports must show
the requested `CC 102` value in at least three consecutive complete reports.

### Metrics and gates

| Condition | Pass condition |
| --- | --- |
| Fixture identity | Exact source, device image, profile, commands, and raw-log hashes are recorded |
| Slot state | `CC 102` reaches the requested count and returns to zero |
| Stable evidence | At least three post-transition complete reports at each requested count |
| Render headroom | Stable maximum `CC 103` is at most 70% |
| Callback headroom | Stable maximum `CC 100` is recorded separately and is not mislabeled as render cost |
| Deadline and handoff | `CC 99`, `CC 105`, `CC 107`, and `CC 114` remain unchanged at zero |
| Queue bound | `CC 101` remains below its 128-event capacity |
| Over-budget corroboration | Any `CC 106` advance is recorded as a modulo-128 cumulative-counter advance, not converted into an exact block count after a wrap |

The eight-slot production-margin gate passes only if its stable maximum
`CC 103` is at most 70 and `CC 106` does not advance during its held
interval. Results at one, four, and six slots characterize scaling and apply
the same headroom criterion independently; they do not silently replace the
eight-slot target.

No subjective comparison is planned because neither firmware nor audible
synthesis behavior changes in this control. Audible failure, a stuck note,
an unexpected voice count, incomplete reporting, or a nonzero deadline or
handoff fault makes the affected run inconclusive and requires panic before
repetition.

## Results

### Unchanged-image hardware curve

All four controls ran against the unchanged read-back-verified
`3ac9b341…1768` image. The first requested-count report was excluded exactly
as predeclared. The remaining stable reports were:

| Held slots | Complete reports | Reports at count | Evaluated stable reports | Stable `CC 103` | Stable `CC 100` | Maximum `CC 101` |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 34 | 16 | 15 | 11% | 11% | 5 |
| 4 | 37 | 15 | 14 | 38–39% | 38–39% | 5 |
| 6 | 31 | 15 | 14 | 55–56% | 55–56% | 6 |
| 8 | 34 | 15 | 14 | 73–74% | 73–74% | 8 |

The raw logs are:

| Held slots | Artifact | SHA-256 |
| ---: | --- | --- |
| 1 | `artifacts/seed3-analog-hold-1-3ac9b341-midi.log` | `2c4d00c8b05ac9ab92740a7e270022c1f38830698c20e0a46dadcf535fe8f5e1` |
| 4 | `artifacts/seed3-analog-hold-4-3ac9b341-midi.log` | `7885883615f887c00dab2b98bbfbdbb4935b20a73b307e2efb839f1ce6f2365b` |
| 6 | `artifacts/seed3-analog-hold-6-3ac9b341-midi.log` | `dd6df9e37ac9cbe71dd75006b374afc413806570189666e54bdbbeac14ccc2a2` |
| 8 | `artifacts/seed3-analog-hold-8-3ac9b341-midi.log` | `4c533c61a7cc34aee94fe1fe25f99aab8485e07d34b0cdf5c151aadb0603ae43` |

Every run reached its requested `CC 102` value and later reported zero.
Codec deadline misses, queue overflows, event-service limit hits, and
resynchronizations remained zero in every complete report. The cumulative
`CC 106` value stayed at 11 through the one-, four-, and six-slot controls.
It changed repeatedly during the eight-slot hold and ended at 126 after
multiple modulo-128 wraps; no exact over-budget block count is inferred.

The maximum-load points fit approximately

`render percent = 2.38 + 8.97 × active slots`

with residuals below one reported percentage point. This is direct evidence
of a predominantly per-slot PhaseFold render cost rather than a queue,
transition, or nonlinear processor/bandwidth cliff. It does not establish
the cost of future Structures. At six slots the present Structure retains
44% measured peak render headroom. At eight it retains only 26%, missing the
project gate by four reported percentage points.

### Render-path attribution and host screening

Static inspection and the new stable host benchmark place the repeating work
inside `PhaseFoldVoice::Process`: each output sample evaluates two
oversampled oscillator/nonlinear passes, and each pass performs periodic
sine-table interpolation for the already non-negative modulator and
self-warp phases. The general lookup normalized signed phase on every call
even though those two callers never supply a negative value.

An exploratory attempt to add a branch inside every general lookup preserved
the offline render bit for bit but made the eight-voice host benchmark worse,
from roughly 172 to 208 ns/frame in that run. It was rejected and reverted.

The bounded successor in commit
`9e3edf8594ed5b0ddb0f569fb0daadfb90dd05c3` instead:

- retains the general signed lookup for callers that need it;
- gives the two proven non-negative callers a masked periodic lookup without
  signed normalization;
- bounds the high-note, high-ratio modulator phase with a second fixed
  subtraction rather than a loop; and
- adds a 65,537-point regression requiring the positive and general
  interpolators to match exactly over phase 0 through 2.25.

Two paired host-screening runs measured eight-voice baseline medians of
175.336 and 182.655 ns/frame and precursor-candidate medians of 155.760 and
155.336 ns/frame. The final bounded candidate measured 151.945 ns/frame in a
subsequent run. These macOS timings screen the candidate; they are not
substitutes for Cortex-M7 cycle evidence.

The five-second offline render remained byte-for-byte identical:

- baseline:
  `artifacts/render-fast-phase-baseline.wav`
- final candidate:
  `artifacts/render-positive-phase-bounded-candidate.wav`
- shared SHA-256:
  `6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f`

Release tests, AddressSanitizer/UndefinedBehaviorSanitizer tests, the full
DSP probe, and the USB, analog, and standalone firmware builds passed. The
final DSP-probe output is
`artifacts/render-positive-phase-bounded-dsp-probe.txt`, SHA-256
`64d705ea371095eed15f917a8316821d81857e8be397605900b16d34ea09da3d`.

Built, not yet flashed, images from the candidate source are below. The
analog hash was reproduced after the candidate commit with a clean worktree.

| Backend | Bytes | SHA-256 |
| --- | ---: | --- |
| USB audio/MIDI | 112,884 | `231b5090853111f2654a52890ae240b3966d9846c176ea417cc8d64ee628f473` |
| Analog codec/MIDI | 126,412 | `b02568088d530cfb8653c38b66640fd3321abae629b3b0c07017711ff684329f` |
| Standalone analog | 109,860 | `fd1774dce4f328a49724f0577f8e7f68bfe2467c3cb0cc3f2ba6d5bb32413a33` |

### Candidate hardware comparison predeclaration

The next run changes only the deployed image from `3ac9b341…1768` to
`b0256808…329f`. It must:

1. verify exactly one STM32 internal-flash ROM-DFU target;
2. flash only through `make flash-internal FLASH_VARIANT=analog`;
3. require byte-for-byte readback of all 126,412 programmed bytes;
4. reset into normal mode and verify `Variasynth Analog` MIDI enumeration;
5. repeat the same 15-second one-, four-, six-, and eight-slot controls with
   no DAW or automation; and
6. send a final four-Part panic and retain the candidate running only if all
   lifecycle and deadline gates remain clean.

Candidate raw logs will be:

- `artifacts/seed3-analog-hold-1-b0256808-midi.log`
- `artifacts/seed3-analog-hold-4-b0256808-midi.log`
- `artifacts/seed3-analog-hold-6-b0256808-midi.log`
- `artifacts/seed3-analog-hold-8-b0256808-midi.log`

The identical report-selection rule applies. The optimization is accepted
only if the eight-slot stable maximum `CC 103` is at most 70, `CC 106` does
not advance during that hold, all four requested voice counts and final zero
are observed, and `CC 99`, `CC 105`, `CC 107`, and `CC 114` remain zero.
Failure rolls the device back to the verified `3ac9b341…1768` analog image.

### Candidate hardware comparison results

The clean checkout at `ba0f90ed70beff4de6784edda3c99bdc6e02b1a3`
contained only documentation descendants after the candidate source commit
`9e3edf8594ed5b0ddb0f569fb0daadfb90dd05c3`. The guarded analog flash rebuilt
126,412-byte image `b0256808…329f`, programmed Seed3 serial
`200364500000`, and read back the programmed range byte for byte. After reset,
macOS enumerated `Variasynth Analog`.

The four predeclared controls then ran without Bitwig or automation. The first
requested-count report was excluded exactly as in the unchanged-image
measurement:

| Held slots | Complete reports | Reports at count | Evaluated stable reports | Stable `CC 103` | Stable `CC 100` | Maximum `CC 101` |
| ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 24 | 16 | 15 | 10% | 10% | 4 |
| 4 | 25 | 15 | 14 | 36–37% | 36–37% | 4 |
| 6 | 27 | 15 | 14 | 52–53% | 52–54% | 6 |
| 8 | 31 | 15 | 14 | 69–70% | 69–70% | 8 |

The raw logs are:

| Held slots | Artifact | SHA-256 |
| ---: | --- | --- |
| 1 | `artifacts/seed3-analog-hold-1-b0256808-midi.log` | `7221bfb74007d7df9b324cfbc29c95be0990d7776cb8850ab2083eadc16a4942` |
| 4 | `artifacts/seed3-analog-hold-4-b0256808-midi.log` | `e0506e618251b5fa8e822f258db51103943158a69c8c7755417fdd6ad9b119ba` |
| 6 | `artifacts/seed3-analog-hold-6-b0256808-midi.log` | `2c52837460a4cbb87193e655d0a29a91aa46a9cf5a524e9d940afdbb52ccc338` |
| 8 | `artifacts/seed3-analog-hold-8-b0256808-midi.log` | `2c0d07ab6bfdcd11e0ebe9abf9e8a81999a3799e93237519462ecc76f3253193` |

Every run reached its requested voice count and returned to zero. `CC 99`,
`CC 105`, `CC 107`, and `CC 114` remained zero in every complete report.
`CC 106` remained zero through the one-, four-, and six-slot controls.

The eight-slot result fails the second half of the production-margin gate.
The excluded first requested-count report already held `CC 106 = 63`; the
counter then advanced to 87 by the final complete eight-voice report and to
90 during release. The stable one-second `CC 103` maximum of 70 therefore
rounded away individual blocks that still exceeded the exact 70% cycle
threshold. This is why the predeclared gate requires both measurements.

Against the unchanged image, the stable maxima moved from 11% to 10% at one
slot, 39% to 37% at four, 56% to 53% at six, and 74% to 70% at eight. The
candidate is a real, output-bit-identical improvement, but it does not recover
the required 30% peak headroom.

The rollback was reconstructed in a detached worktree at
`d988ee9fc50c09a599bf0dd830fbac8a862b3e54`, whose firmware sources match the
previous analog baseline. The pinned toolchain reproduced the exact
126,460-byte image
`3ac9b3415a8a5f53de61d4ce9580d0a51c78e170f5eb0caffb00758ec1ad1768`.
The guarded external-image path flashed and read it back byte for byte. After
normal reset and four-Part panic, 21 complete reports held zero voices with
`CC 99`, `CC 105`, `CC 106`, `CC 107`, and `CC 114` all zero. The rollback
log is `artifacts/seed3-analog-rollback-3ac9b341-midi.log`, SHA-256
`0c2d77295c731cc7d08646b6b96e6989d47f950d7dcefeedeec08837d9be96f1`.

The board's last verified flashed and running state is therefore the
previously accepted analog baseline, not the candidate. Commit `9e3edf8`
remains an identified, unaccepted optimization basis in source history; it
may support a subsequent bounded candidate but is not evidence that the
compute gate has passed.

## Gate disposition

| Condition | Disposition |
| --- | --- |
| Unchanged-image fixture identity | **Passed** |
| One-slot stable evidence and headroom | **Passed** at 11% |
| Four-slot stable evidence and headroom | **Passed** at 39% maximum |
| Six-slot stable evidence and headroom | **Passed** at 56% maximum |
| Eight-slot stable evidence and headroom | **Failed** at 74% maximum with `CC 106` advancing |
| Deadline and handoff | **Passed** |
| Release to zero | **Passed** |
| Candidate host and build screening | **Passed** |
| Candidate embedded headroom | **Failed** at 69–70% because `CC 106` advanced |
| Candidate deadline, handoff, and release | **Passed** |
| Exact baseline rollback and final zero state | **Passed** |

## Conclusion and next pivot

The positive-phase lookup change removes approximately four reported
percentage points at eight slots without changing output, but it is
insufficient by itself. This result strengthens the attribution to repeated
per-slot PhaseFold work and rules against treating the first candidate as the
headroom fix.

The next smallest compute experiment is another bounded per-slot
optimization, predeclared against the same fixture and layered on or compared
with `9e3edf8`. An explicit 400/480 MHz comparison remains available but must
be recorded as a clock-profile decision, not hidden inside the next DSP
candidate. Six slots and additional Seed3 modules remain fallback evidence,
not adopted product changes.

## 2026-07-31 successor disposition

The next bit-identical candidate duplicated the sine table's periodic endpoint
and removed index masking only from proven unit-phase interpolation paths. Its
read-back-verified 126,404-byte analog image
`884b8f81d5955cd993526fa3878d61d020e76a0c8f919e20d1e461ef588944f3`
passed the identical graduated fixture at stable maxima of 9%, 33%, 48%, and
63% for one, four, six, and eight slots. `CC 106` remained zero through the
eight-slot hold, and all lifecycle and handoff fault counters remained zero.

That successor therefore closes this PhaseFold stable-slot compute gate at
400 MHz without reducing eight slots or adding hardware. The full
predeclaration, rejected intermediate candidates, host evidence, image
identity, raw-log hashes, and final zero state are in
[`2026-07-31-unit-phase-endpoint.md`](2026-07-31-unit-phase-endpoint.md).
