# Seed 1 catalog-lifecycle checkpoint — 2026-08-01

**Status:** failed on complete-callback load and clipped matrix capture; exact
predecessor restored and attested

**Post-run evidence correction:** the fixture source used for this run swapped
the printed Phasine/Stringline labels and their gated/natural-tail pacing. The
aggregate rapid-workload measurements remain valid, but the named Phasine and
Stringline note-off conclusions are not accepted. The duplicated map was
removed at `0be0a4a` after this run; neither board was touched by that repair.

## Question

Does the exact catalog successor containing the common lifecycle repair,
single-clear Stringline path, and external BSS delay pool behave correctly on
Seed 1 under ordinary note-off, every incompatible Structure replacement,
dense note churn, eight-voice automation, and direct listening while retaining
the accepted BOOT_SRAM load and fault limits?

This is one combined hardware checkpoint for three already-separated source
slices. It is not an invitation to change DSP, defaults, allocation,
diagnostics, or the catalog after observing the board. Attestation proves the
installed bytes only; the lifecycle and audio gates remain independent.

## Candidate identity

- Firmware source: `de07f0b423ddeafdf0b9ae9c1f7297af3f6eb288`
  (`engine: externalize Stringline delay storage`), including lifecycle repair
  `ce5a23d`, complete matrix `f169a8f`, and single-clear correction `2d4eee0`
- Guard/tooling source: `b27517e` (`tools: guard catalog BOOT_SRAM
  programming`)
- Fixed MIDI-fixture source: `240d953` (`tools: add catalog lifecycle
  fixtures`)
- Toolchain: project-local Arm GNU 15.2.Rel1
- Backend/profile: analog codec/SAI, 480 MHz, 48 kHz, 48 frames, BOOT_SRAM,
  QSPI attestation enabled, catalog engine selected
- Build: `make firmware-analog-boot-sram-two-structure`
- BIN: 158,132 bytes, SHA-256
  `3038ef228e0534b06df892137bf5470d79c0378047b25823858a25550999957f`
- ELF SHA-256:
  `121e423899bb59078480611cc1c3b2a516be4b7634e0915c8585df1b3fe33cc4`
- normalized map SHA-256:
  `e6f489d165e0224a5bc79065093db3cdc6e301b395603c19dc7750171eb8b42d`
- attested region: 196,608 bytes
- expected CRC-32/ISO-HDLC: `0xd7d6adbd`; CC 92–97 = 66, 61, 91, 90,
  62, 13
- placement: vector `0x24000000`, text `0x24000298`, data `0x20000000`,
  BSS `0x20005ee0`, entry `0x2401ae25`
- DTCM use: 71,092 / 131,072 bytes

Two independent clean links reproduce BIN, ELF, and normalized map. The
repository CRC tool and Ruby zlib independently produce `0xd7d6adbd`. Ordinary
and ASan/UBSan suites pass 9/9 before the hardware-fixture tool is added.

## Entry state and rollback

Entry state declared from `HANDOFF.md`, then re-derived live rather than
assumed:

- Seed 1 normal product `Variasynth Analog`, USB serial
  `SEED1-USB-SERIAL`, historical location `0x03113000`;
- Seed 1 Daisy-DFU path `3-1.1.3`, serial `SEED1-DFU-SERIAL`;
- Seed 2 normal product `Variasynth M2 Alpha`, USB serial
  `SEED2-USB-SERIAL`, historical location `0x03114000`;
- Seed 2 remains the protected normal-mode witness and is never reset or
  written; and
- the local AGND-to-DGND jumper remains removed.

The handoff initially said Seed 1 ran the 191,204-byte `effc0d8` image,
attestation `0xfdae2e34`. The passive entry probe refused that expectation and
reported `0x230235d2` consistently. A source audit then identified that value
exactly: it is the padded-region CRC of the later `eccc98d` AllNotesOff-routing
image which the prior hardware session had installed and attested, but which
the handoff subsequently mislabeled as the earlier image.

Two independent clean builds of source
`eccc98dd4e6c73f2983399c3c560192e2bcb0300` reproduce:

- BIN: 191,276 bytes, SHA-256
  `be505da26a82b834634807b8c5caea025a97eec1c5ba62e13fd505ed892d6700`;
- ELF SHA-256:
  `9c47f724d0df49492a396f6ca61c598254016021309f10f553819cda729cb153`;
- normalized map SHA-256:
  `002514dd1e8292ccf9efc3f518c646850a35ba2586615aa4085891f3783009be`;
  and
- 196,608-byte padded CRC `0x230235d2`.

The positive passive probe then received three consecutive matching
`0x230235d2` frames from Seed 1. Under the project's attestation contract this
reconciles the installed image with the exact reproducible `eccc98d` payload;
it is CRC attestation, not byte-for-byte QSPI readback. The ignored BIN/ELF/map
set is preserved under `artifacts/seed1-recovery/catalog-eccc98d/`. The earlier
`effc0d8` reconstruction remains preserved as historical evidence but is not
the entry image.

Rollback order:

1. If the new application is unwanted but the Daisy bootloader remains
   healthy, reproduce the predecessor from detached source `eccc98d`, require
   exact BIN `be505da2…6700`, stage that declared recovery set only under a
   recorded recovery action, and use the same guarded QSPI writer with expected
   CRC `0x230235d2`.
2. If application recovery is ambiguous, enter immutable STM32 ROM DFU and
   restore the accepted 124,820-byte direct image `8a52f10e…e7ad` through
   `make flash-internal`. That path overwrites the bootloader and was already
   proved on Seed 1.
3. Stop after either recovery; do not debug by repeated speculative flashes.

## Passive entry observation — 2026-08-01

- Repository: clean `main` at `240d95317ef6db8fa0fd06f38849376a83437b29`,
  synchronized with `origin/main`; pinned libDaisy
  `9498417add4a4c76bc10737d5e9f43750a4da639` and TinyUSB
  `dae3f9a8a11e571536e225ed10108024898cfc38`.
- DFU: none present.
- Seed 1: `Variasynth Analog`, serial `SEED1-USB-SERIAL`, location
  `0x03113000`, session `7768872933429`.
- Seed 2 protected witness: `Variasynth M2 Alpha`, serial
  `SEED2-USB-SERIAL`, location `0x03114000`, session
  `7452198983988`.
- Audio: plain MOTU `828` input device ID 170 with 30 inputs; Seed 2's
  `M2 Alpha Stereo` input remained distinct at ID 268; Seed 1 correctly had no
  USB-audio endpoint in analog mode.
- Attestation: the stale `0xfdae2e34` expectation failed closed while reporting
  `0x230235d2`; the corrected expectation then passed three consecutive frames.
- Analog diagnostics: 8 complete reports, 0 incomplete or backend mismatch,
  0 active voices, 1% maximum render and complete-callback load, 0% maximum
  non-render load, lifetime queue high-water 12, lifetime voice steals 37,
  and no movement in CC 99, 105, 106, 107, or 114. The queue and steal values
  are lifetime history, not current activity.
- Raw diagnostic capture:
  `artifacts/seed1-catalog-checkpoint/entry-midi.log`, 240 lines, SHA-256
  `2876bda0c6d3a75f07b15b6391c53946103d86b0b3f0e49778c6c5596f28b3a6`.

All actions in this observation were receive-only. Neither board was reset,
entered into DFU, written, or sent MIDI.

## Safety and quiet-bus boundary

Before any MIDI is sent, the user must confirm Bitwig transport is stopped and
no other sequencer is sending to `Variasynth Analog`. Monitoring may remain
open for listening. `maximum_event_queue_depth` is a boot-lifetime high-water
mark and is never evidence of a currently live bus.

Every agent-driven note, CC, panic, and Structure selection will be announced
before it is sent. The fixed fixture begins and ends with four-Part
all-notes-off. No free-form MIDI or silent Part reassignment is permitted.

## Fixed catalog-lifecycle fixture

`midi_probe --catalog-lifecycle noteoff|matrix|pending|churn CONFIRM_SEND`
will encode four separately capturable fixed fixtures. The literal
`CONFIRM_SEND` token is required so an exploratory command cannot emit MIDI by
accident. This predeclaration incorrectly named the fixture centers as
PhaseFold 12, Modaline 38, Stringline 64, Phasine 90, and Glassine 116. The
firmware actually decoded 64 as Phasine and 90 as Stringline. That bijective
swap still exercised all five Structures in the complete matrix, but it also
applied the wrong lifecycle pacing and printed the wrong names for those two
Structures.

1. **Ordinary note-off classification.** On Part 1, select each of the five
   resident Structure types, start one note, hold 750 ms, send an ordinary
   note-off, and retain a diagnostic observation window. PhaseFold, Phasine,
   and Glassine receive 2,500 ms to release naturally. Modaline and Stringline
   receive a 1,250 ms post-note-off observation, then a named Part panic before
   the next case.
2. **Repeated gated instance.** Start two Glassine instances of the same note,
   send two ordinary note-offs 1,200 ms apart, and leave 2,000 ms for the
   second release. This targets oldest-matching-instance behavior rather than a
   blanket panic.
3. **Complete replacement matrix.** For each of 25 donor/recipient pairs,
   select the donor on all four Parts, fill exactly eight slots with two notes
   per Part, select the recipient on Part 1, send a ninth Part-1 note, retain a
   100 ms commit window, then panic and return to zero. PhaseFold-to-PhaseFold
   is the compatible control; the other 24 cases must advance incompatible
   replacement accounting.
4. **Pending cancellation.** With eight Glassine donors, deliver one bundled
   note-on/note-off pair for the pending ninth note; repeat with a bundled
   note-on/Part-panic pair. These exercise ordered same-boundary cancellation
   without depending on host scheduling between separate packets.
5. **Dense mixed churn.** Assign Modaline, Stringline, Phasine, and Glassine to
   Parts 1–4 respectively, send 128 deterministic note-on/note-off pairs at
   20 ms per pair, then send four-Part panic and retain a 3,000 ms final-zero
   window.

Each mode begins and ends with panic and runs under a fresh diagnostic capture,
so the matrix's compatible and incompatible counter deltas are not mixed with
the pending or churn cases. These fixtures are a hardware smoke around a
host-proved semantic matrix. They do
not claim that diagnostics alone identify which concrete recipient produced
audio. The host matrix remains the exact recipient proof; hardware adds Cortex
execution, callback load, counter integrity, final-zero, and listening
evidence.

The fixed scheduled durations are 23.65 seconds for `noteoff`, 19.25 seconds
for `matrix`, 4.90 seconds for `pending`, and 6.16 seconds for `churn`.
Diagnostic captures run for 30, 25, 10, and 12 seconds respectively, with
minimum complete-report counts of 20, 17, 5, and 7. Raw logs and audio use the
same mode names beneath ignored `artifacts/seed1-catalog-checkpoint/`.

## Load and audio fixtures

After the lifecycle run, select Glassine on all four Parts and run:

```sh
build/host/midi_probe --device "Variasynth Analog" --cc 1 119 116
build/host/midi_probe --device "Variasynth Analog" --cc 2 119 116
build/host/midi_probe --device "Variasynth Analog" --cc 3 119 116
build/host/midi_probe --device "Variasynth Analog" --cc 4 119 116
build/host/midi_probe --device "Variasynth Analog" \
  --soak-seconds 60
```

This is the declared eight-voice broad CC 17–23 fixture. It is intentionally
the sustaining Structure and therefore the conservative catalog-level and
continuous-control case. Run a simultaneous analog diagnostic capture for at
least 65 complete seconds.

Capture the lifecycle and broad fixtures from the plain MOTU `828` physical
inputs 1/2, not an Aggregate Device, with `coreaudio_capture`. Preserve the
Float32 WAV and callback CSV without normalization. Measure non-finite samples,
peak, RMS, DC, sample-time gaps, null callbacks, overflow, within-callback
steps, and callback-boundary steps. Inspect limiter-like peak concentration and
listen at full eight-voice polyphony; counters cannot settle level or timbre.

## Ordered live procedure

1. Record `git status`, exact commit, submodules, `dfu-util -l`, USB, MIDI, and
   audio inventory. Re-derive both board locations and the Seed 1 CoreMIDI
   occurrence.
2. Confirm the quiet MIDI bus with the user. Read Seed 1's current attestation
   and diagnostics without sending notes or panic.
3. Have the user enter **only Seed 1** into Daisy-bootloader DFU by tapping and
   releasing RESET, then holding BOOT during the grace period. Seed 2 must stay
   normal as the witness.
4. Run the new catalog guard once with
   `VARIASYNTH_DFU_PREFLIGHT_ONLY=YES`. Require exact Seed 1 path/serial, exact
   Seed 2 witness, BOOT_SRAM layout, 158,132 bytes, SHA-256
   `3038ef22…9957f`, and CRC `0xd7d6adbd`.
5. Run the same guarded target without preflight-only mode. It writes only
   QSPI origin `0x90040000`; Daisy v6.4 QSPI upload remains invalid and is not
   called readback.
6. Reset Seed 1 to normal mode and require three matching attestation frames on
   each of three independent boots. Re-derive the CoreMIDI occurrence after
   every boot. A control expecting predecessor CRC `0x230235d2` must fail.
7. With user confirmation immediately before each send, run `noteoff`,
   `matrix`, `pending`, and `churn` under separate diagnostic captures. Capture
   analog audio for `noteoff`, `matrix`, and `churn`; the bundled pending case
   requires telemetry but no separate listener gate.
8. Confirm final zero read-only. Then run the 60-second Glassine broad fixture
   under fresh captures, return to zero, and perform the listener check.
9. Apply the disposition below, panic all four Parts, stop all tools, and write
   the exact resting image to this record, `JOURNAL.md`, and `HANDOFF.md`.

## Predeclared gates

| Gate | Pass rule |
| --- | --- |
| Guard and target identity | Exactly one Seed 1 Daisy-DFU target; Seed 2 normal witness; catalog class; BOOT_SRAM; exact hash |
| Storage identity | Three boots × three frames of exactly `0xd7d6adbd`; predecessor control refused |
| Diagnostic completeness | Zero incomplete analog reports in every capture |
| Ordinary gated note-off | PhaseFold, Phasine, and Glassine all return to zero without panic in their named windows |
| Repeated Glassine note-off | Two ordinary note-offs release the two matching instances; no blanket panic is credited |
| Natural-tail policy | Modaline and Stringline remain finite and are stopped only by the named cleanup panic or their physical decay |
| Replacement matrix | All 25 scheduled cases complete; compatible count advances once, incompatible count advances 24, final active count zero |
| Pending cancellation and churn | No stuck voice, non-finite output, or fault-counter movement; final active count zero |
| Render load | `CC 103` at or below 70% throughout; `CC 106` unchanged |
| Complete callback | `CC 100` at or below 70% throughout |
| Analog faults | `CC 99`, `CC 105`, `CC 107`, and `CC 114` unchanged; no fast fault LED |
| Audio capture | No non-finite sample, sample-time gap, null callback, or capture overflow; bounded steps correlated with named events |
| Level and listening | Eight-voice output is full-band and musically intact without objectionable click, stuck tone, obvious limiter flattening, or new USB-correlated noise |
| Final state | Four-Part panic, zero active voices, exact candidate attestation, both boards identified in normal mode |

Expected steals, note-ons, note-offs, recognized CCs, compatible retargets, and
incompatible replacements are evidence, not faults. Their deltas are recorded
rather than required to remain zero.

## Pass, fail, inconclusive, and resting state

**Pass:** every identity, lifecycle, load, fault, capture, final-zero, and
listener gate succeeds. The combined candidate becomes the accepted Seed 1
hardware image and remains installed.

**Fail:** an exact behavioral fixture fails, either load exceeds 70%, a named
fault moves, output is non-finite, attestation differs, or the listener reports
a material regression. Restore the predecessor or direct recovery image and
stop; do not repair a new defect inside this run.

**Inconclusive:** the bus cannot be made quiet, CoreMIDI occurrence is
ambiguous, reports are incomplete, capture fails, or a physical observation
cannot be aligned to a named phase. Leave the bootable candidate installed only
if identity and safety are proved; otherwise recover. Repeat later without
changing the gates.

No board was inventoried, reset, placed into DFU, programmed, or sent MIDI
while producing this predeclaration.

## Hardware result — 2026-08-01

### Install and storage identity

Seed 1 entered only its Daisy bootloader at path `3-1.1.3`, serial
`SEED1-DFU-SERIAL`; Seed 2 remained normal throughout as the protected witness,
USB serial `SEED2-USB-SERIAL`, session `7452198983988`. The guarded
no-write preflight passed for the exact 158,132-byte payload, then the same
guard wrote it only to QSPI `0x90040000`. Internal flash and the Daisy
bootloader were untouched. This path has no valid QSPI upload, so the result
is not called readback-verified.

Three independent plain-reset boots enumerated Seed 1 normally at sessions
`7956245193936`, `7958500258617`, and `7961326249950`. Each returned three
consecutive `0xd7d6adbd` frames. A control expecting predecessor CRC
`0x230235d2` failed closed while measuring only the candidate value. A fresh
post-boot idle capture then returned eight complete reports, zero active
voices, 1% render and complete-callback load, and no named fault movement.

### Ordinary note-off

The first note-off capture was operationally superseded: its receivers were
started in separate host invocations and the diagnostic window ended during
the repeated-Glassine phase. The fixture itself finished and a following
receive-only capture found zero voices and all seven note-ons and seven
note-offs, but that could not distinguish the second ordinary release from the
final four-Part CC 123 cleanup.

The unchanged fixture was repeated once with both 30-second receivers and the
MIDI sender launched by one synchronized host process. It produced 30 complete
reports and exercised the full sequence. PhaseFold and Glassine returned to
zero after ordinary note-off, and Modaline remained finite under its natural-
tail policy. The repeated Glassine case received both note-offs and active
voices stepped from two to one before the final cleanup; the available one-
second telemetry still did not expose the second voice's gated state before
that cleanup, so the strict no-panic-credit portion is inconclusive on hardware
even though the exact host regression proves both oldest-instance releases.

A later source audit found that the fixture sent value 64 while printing
`Stringline` and treating the case as natural-tail, although value 64 selected
Phasine. It then sent value 90 while printing `Phasine` and treating the case as
gated, although value 90 selected Stringline. The raw schedule can therefore be
reconstructed, but its observation windows and cleanup events were selected
from the wrong lifecycle class. Neither the Phasine gated-note-off result nor
the Stringline natural-tail result is credited from this capture.

Peak render, complete-callback, and non-render load were 9%, 11%, and 2%.
There were zero incomplete or backend-mismatch reports and no movement in
CC 99, 105, 106, 107, or 114. The synchronized WAV contains 1,439,744 frames
over 29.994667 seconds with no sample-time gap, null callback, capture
overflow, NaN, infinity, denormal, or clipping. Left/right peak was
`0.571354`/`0.569123` (-4.86/-4.90 dBFS), RMS was -29.34/-29.37 dBFS, and the
maximum callback-boundary step was `0.042654`/`0.042437`. The listener reported
that it all sounded great, with no click, stuck tone, or sound regression.

### Replacement matrix

All 25 printed donor/recipient cases completed. Because the defect was a
one-to-one Phasine/Stringline swap in both loops, all 25 actual donor/recipient
combinations also ran exactly once. The printed name is wrong for any row or
column involving either of those Structures, so no per-cell attribution may be
made from the labels. Counter arithmetic independently accounts for all 225
scheduled note-ons and all 125 Structure-selection CCs modulo 128, and the
final reports returned to zero voices. The capture produced 25 complete
reports, no backend mismatch, and no movement in CC 99, 105, 106, 107, or 114.

The matrix nevertheless failed two independent gates:

- complete-callback load reached **79%** against the 70% limit, with 55%
  render and 24% complementary non-render work in the same reported second;
  and
- both captured channels reached exact full scale. The 1,200,128-frame WAV
  contains 5,261/5,191 absolute-peak samples left/right, with RMS
  -14.94/-14.96 dBFS. It contains no NaN, infinity, denormal, sample-time gap,
  null callback, or capture overflow, but the peak concentration is direct
  clipping/limiter evidence and fails the declared level rule.

The run also falsified the fixture's isolation premise. `AllNotesOff()` sends
CC 123, whose product semantics release gated Structures rather than stopping
them immediately. The 250 ms inter-case pause therefore left released voices
resident. Instead of the declared `+1` compatible and `+24` incompatible
transition deltas, the run measured `+30` and `+67`, with 97 steals. That is a
fixture defect and means this run cannot verify the isolated 25-cell counter
matrix. It does not erase the 79% callback or full-scale observations: those
belong to the exact rapid workload that was predeclared and actually sent.

### Post-run load correlation

After the fixture-map correction, the raw one-second reports were correlated
with the matrix's cumulative CC 118 note-on counter. The first two reports
precede matrix notes. Each cell contributes nine note-ons, so report 5 ends
after cell 4 and report 6 ends after cell 6. Report 6 is the sole report over
the complete-callback gate: 79% callback, 55% render, and 24% non-render. Its
window spans cell 5, whose donor is PhaseFold, and cell 6, whose recipient is
PhaseFold.

Reports 7 through 19 cover the rest of the rapid sequence and peak at 68%
callback, 47% render, and 23% non-render. They are not a clean four-Machine
control: the first cell of each remaining donor row still selects PhaseFold as
recipient. The correlation therefore supports only a bounded next question.
It does not prove that PhaseFold alone caused the 79%, does not locate the WAV's
full-scale samples, and does not show that a four-Machine rapid matrix passes.
That product-only workload must be measured separately before another hardware
disposition.

The evidence does not yet assign the 24% non-render peak to one source. Eight
same-boundary Stringline starts and their 4 KiB activation clears are a strong
candidate, especially when they overlap expensive released voices, but that
is a hypothesis for a host reproduction rather than the disposition of this
hardware run.

### Stop and rollback

The predeclared failure rule stopped the session before `pending`, `churn`, or
the 60-second Glassine broad fixture. No repair was attempted on the board.

The preserved predecessor set was staged into the generated catalog build
directory and independently rechecked before contact:

- BIN: 191,276 bytes,
  `be505da26a82b834634807b8c5caea025a97eec1c5ba62e13fd505ed892d6700`;
- ELF:
  `9c47f724d0df49492a396f6ca61c598254016021309f10f553819cda729cb153`;
- normalized map:
  `002514dd1e8292ccf9efc3f518c646850a35ba2586615aa4085891f3783009be`;
  and
- padded CRC `0x230235d2`.

The BOOT_SRAM verifier and guarded no-write preflight passed against the exact
same Seed 1 target and Seed 2 witness. The guard then wrote 191,276 bytes at
QSPI `0x90040000`. After one plain reset, Seed 1 enumerated normally at session
`7995868914095` and returned three consecutive `0x230235d2` frames. A negative
control expecting `0xd7d6adbd` failed closed while measuring only the
predecessor CRC. Six final receive-only reports showed zero voices, 1% render
and callback load, and no named fault movement. Seed 2's identity and session
never changed.

### Raw artifacts

Artifacts remain ignored under `artifacts/seed1-catalog-checkpoint/`:

| Artifact | SHA-256 |
| --- | --- |
| `post-boot-baseline-midi.log` | `923e7e3ca8dfa80edce8e0627a9878ab072a6b6f9ce13c619924338e7126470f` |
| `noteoff-rerun-midi.log` | `a92dc7df7b7f2a32a09c92d2eaf0e2b496be05fdb9d572035891d8a0ad196a51` |
| `noteoff-rerun-3038ef22.wav` | `1304668afa00b2acc69c50b90059d21a6f39117f26c6b664b2a6b445d84c1dd2` |
| `noteoff-rerun-3038ef22.wav.callbacks.csv` | `e71430360be45f9a72d78d7e965ca84c0729d3cf81220ad206010a92d73221a3` |
| `matrix-midi.log` | `d773567587181712020bc041138fc6c8bae93c4915b724b97d886fcc6e07d0ba` |
| `matrix-3038ef22.wav` | `42368abc59fcc588d0ff4542d9af378ff3b5b834d680edd7682c052ac86cb7ac` |
| `matrix-3038ef22.wav.callbacks.csv` | `f4681d4f0dc2f45e94087b934ae5799ea7454e2bbd2c0658ac1a715a06238877` |
| `rollback-idle-midi.log` | `386f1e52a0f8ce762beae78b1c53fe3f6a61d0685b59787c48d34dcfc7530c2b` |

The superseded first note-off capture and its post-capture zero check remain
preserved beside these files; they are not used for gate disposition.

## Gate disposition

| Gate | Result | Evidence |
| --- | --- | --- |
| Guard and target identity | **Passed** | Exact Seed 1 target, Seed 2 witness, class, layout, and hash |
| Storage identity | **Passed** | Three boots times three candidate frames; predecessor control refused |
| Diagnostic completeness | **Passed** | Zero incomplete or backend-mismatch reports in synchronized captures |
| Ordinary gated note-off | **Inconclusive** | PhaseFold and Glassine passed; Phasine was mislabeled and received the wrong fixture pacing |
| Repeated Glassine note-off | **Inconclusive** | Both offs received and `2 -> 1` observed before cleanup; no pre-cleanup gated-state or final-zero snapshot |
| Natural-tail policy | **Inconclusive** | Modaline passed; Stringline was mislabeled and received the wrong fixture pacing |
| Replacement matrix | **Failed** | All 25 actual pairs ran, but labels were swapped and cells were not isolated; deltas were `+30/+67`, not `+1/+24` |
| Pending cancellation and churn | **Not run** | Stopped at first failing matrix |
| Render load | **Passed** | 55% maximum; CC 106 unchanged |
| Complete callback | **Failed** | 79% maximum against 70% |
| Analog faults | **Passed** | CC 99, 105, 107, and 114 unchanged; no reported fast fault LED |
| Audio capture | **Failed** | Matrix reached exact full scale thousands of times |
| Level and listening | **Failed** | Note-off listener check passed; matrix objectively clipped and had no separate listener disposition |
| Final state | **Passed after rollback** | Exact predecessor attested; both boards normal; zero voices and faults |

## Decision and next discriminating work

The combined candidate is **rejected as a Seed 1 hardware image** under this
checkpoint and is not accepted merely because its lifecycle source tests and
storage identity pass. Seed 1 rests on the exact predecessor.

This run does not show hardware instability and does not revoke the accepted
BOOT_SRAM placement. It shows a callback/level failure under a valid rapid
catalog workload, plus a host-fixture error that prevented the intended
isolated counter matrix.

Before another device write:

1. reproduce the same-boundary Stringline-clear and released-voice overlap on
   the host analog callback path, measuring render and non-render work
   separately;
2. split the successor evidence into an actually isolated semantic matrix and
   the retained rapid replacement stress, rather than pretending one fixture
   serves both purposes;
3. implement only the smallest source or scheduling correction supported by
   that reproduction and rerun host, sanitizer, static-placement, and exact
   image gates; and
4. predeclare a new Seed 1 checkpoint. Production-`Engine` retirement remains
   behind that hardware acceptance gate.

Follow-up through `0be0a4a` completed the first attribution branch without
selecting a new firmware candidate. Stringline's activation clear explains a
repeatable pending-commit host excess, but Stringline is not the fresh event-
application outlier. Two bit-exact logical-zero candidates removed the excess
and both failed the frozen render-cost gate, so the accepted single eager clear
was restored at `2b77fcc`. The fixture-map audit then removed the duplicated raw
values and lifecycle flags at `0be0a4a`. The remaining no-hardware work is to
separate isolated semantic proof from the retained rapid stress before any new
checkpoint is predeclared.
