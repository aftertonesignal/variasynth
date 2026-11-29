# Accumulated musical hardware checkpoint — 2026-08-02

**Status:** passed; candidate installed, heard, load-gated, and finally attested

## Question

Does the exact accumulated common Engine—live level and pan, common output
filter, velocity-shaped filter contour, and global stereo motion—boot and attest
on Seed 1, preserve the analog callback and output-safety gates under one named
worst case, and sound free of unexpected artifacts in one focused four-Machine
audition?

This is one accumulated musical checkpoint, not another platform campaign. It
does not rerun the closed note-off, pending, churn, replacement-matrix, catalog
level, bootloader-recovery, invalid-update, broad-soak, or USB-audio gates. It
does not contact, reset, program, or send MIDI to Seed 2.

## Declaration and source boundary

- Declaration base:
  `c57528cd784712505cfa45a3fbd5f25bc499f258` on clean synchronized `main`.
- Musical Engine source:
  `e34ebe0934affcd432ae338bc49c740484c625b8`.
- Stereo-motion declaration:
  `9141c20114cce5c13b0666a8dadfbd22632b2fb0`.
- Stereo-motion host/static acceptance:
  `c57528c` and the
  [re-entry record](2026-08-02-stereo-motion-effect-reentry.md).
- Sample rate and callback: 48 kHz, 48 stereo frames.
- CPU profile: accepted 480 MHz analog profile.
- Application storage and execution: stored in QSPI at the Daisy bootloader's
  application region, copied to and executed from SRAM. LibDaisy names this
  `BOOT_SRAM`.
- Candidate analog BIN: 146,636 bytes,
  `1261faa5b3007e7caed97b8fc08787f11b0963603b69e8a1628bcda836196222`.
- Candidate ELF:
  `2ad4e0f351b9586edf0845c4a385dc9918565cf5f6e1356e76eacb5e0ef8951a`.
- Candidate normalized map:
  `03450c3a2a8795a1f526927bf5c3121dd8afb7739eac8333b6d0ba708b88563d`.
- Candidate padded region: 196,608 bytes, CRC `0x95acd9c7`.
- Candidate vectors `0x24000000`, text `0x24000298`, data `0x20000000`,
  BSS `0x20005620`, entry `0x24019a65`.
- Feature-capacity USB build and direct compatibility result are already
  recorded and are not hardware-tested here. Direct internal flash overflows
  by 884 bytes and is non-gating under D-036.

The candidate was built but not programmed under the source-acceptance record.
The experiment file and the two host fixtures below must be committed, pushed,
and verified before any USB inventory or MIDI send. Host-tool-only commits may
change repository HEAD but must not change the firmware-scoped source identity
or any candidate BIN, ELF, normalized-map, size, placement, or CRC field above.

## Carried hardware state, not a live claim

At the last read-only inventory:

- Seed 1 was normal `Variasynth Analog`, serial
  `SEED1-USB-SERIAL`, on the retained product bundle/BIN
  `8c20191d011ab48805f5efe466008b388c7eeff9fbcae463dedcec90a31e82c8`,
  CRC `0xc87ab269`; its application is also QSPI-stored and SRAM-executed;
- Seed 1's Daisy-DFU identity was path `3-1.1.3`, serial `SEED1-DFU-SERIAL`;
- Seed 2 was normal `Variasynth M2 Alpha`, serial
  `SEED2-USB-SERIAL`, with no analog route;
- MOTU inputs 1 and 2 were at `0 dB`, Seed 1's local AGND-to-DGND jumper was
  removed, and Bitwig was inactive.

All paths, occurrences, sessions, endpoints, and mode claims must be re-derived
live. A reconnection or power cycle is already a cold boot and does not justify
an extra reset. No panic is sent to manufacture a passive zero.

The exact verified rollback remains the retained bundle above. Its ELF is
`ce446a50efb70775e64e6bf77dba48fd91bc30c3635d42152523706abdc0df1d`,
its padded CRC is `0xc87ab269`, and it is used only under the stop rule below.
The older PhaseFold recovery bundle is not the ordinary rollback for this
checkpoint.

## Host-tool gate before hardware

Add two explicit `midi_probe` fixtures behind one literal confirmation token:

```text
--musical-checkpoint audition CONFIRM_SEND
--musical-checkpoint load CONFIRM_SEND
```

No existing default, soak, lifecycle, burst, arpeggio, hold, or panic behavior
may change. `--self-test` must validate the two exact names, fixed Machine order,
fixed durations, control groups, high-cost bounds, cleanup, and rejection of a
missing or wrong token. Release and separate Debug ASan/UBSan suites must pass.
The candidate firmware identities above must reproduce after this host-only
change.

### Audition fixture

The fixed Machine order is Modaline, Stringline, Phasine, Glassine on Part 1.
It begins with four-Part all-notes-off and two seconds of silence. Each Machine
then receives the following phases, with the tool printing the Machine and
phase before it sends:

1. select the Machine; set CC 7 to 102, CC 10 to 64, CC 24 to exact bypass,
   CC 25 to zero, and CC 26 to neutral; wait 200 ms;
2. start the Machine's fixed three-note chord; after 750 ms move pan to 16 for
   400 ms, to 112 for 400 ms, then center it while reducing level to 64 for
   400 ms; restore level to 102, engage CC 24 at 80 and CC 25 at 64, and wait
   600 ms; send four-Part all-notes-off and wait 1,500 ms;
3. set CC 26 to 100 and CC 27 to 64, start the same chord as a new strike, wait
   1,500 ms, send four-Part all-notes-off, and wait 1,500 ms; and
4. restore filter bypass and neutral contour; set global CC 28 to 64, CC 29 to
   67, and CC 30 to 96; start the same chord, wait 1,000 ms, change CC 29 to
   100 and CC 30 to 127, wait 1,500 ms, set CC 28 to zero, send four-Part
   all-notes-off, and wait 1,500 ms.

The chords are C4/E4/G4 for Modaline, C3/G3/C4 for Stringline, G4/B-flat4/D5
for Phasine, and C4/G4/C5 for Glassine, with velocity 110 for every note. After
the fourth cell, the fixture
restores global motion to mix zero, rate 67, and depth 64, selects Modaline on
all four Parts, sends four-Part all-notes-off, and waits three seconds. The
nominal MIDI schedule is 50 seconds; the synchronized capture is 55 seconds
with at least 50 complete reports.

This fixture is for musical/artifact listening and synchronized evidence. It
is not a new level-comparison gate and does not require equal peak or RMS among
Machines or phases.

### Load fixture

The fixture begins with four-Part all-notes-off and two seconds of silence,
selects Glassine on all four Parts in one four-event packet, and waits 200 ms.
It then establishes the named state in four bounded packets: four CC 7 level
events at 102 plus four CC 10 pan events at 64; four CC 24 cutoff events at 80
plus four CC 25 resonance events at 64; four CC 26 contour-amount events at 64
plus four CC 27 contour-time events at 64; and global CC 28/29/30 events at
127. The first three setup packets contain eight total events, the fourth
contains three, and consecutive packets are separated by 10 ms. After the
fourth packet it waits 200 ms, starts the existing fixed eight-note/two-per-Part
set in one eight-event packet, and waits one second.

For exactly 12 seconds it sends one 11-event group every 100 ms:

- four CC 24 filter-cutoff events, one per Part;
- four CC 25 resonance events, one per Part;
- one global CC 29 rate event;
- one global CC 28 nonzero mix event; and
- one global CC 30 depth event.

Let `T(step, offset)` be the probe's existing deterministic 7-bit triangle in
`0..127`. CC 24/25 use `16 + floor(110*T/127)`, so they remain engaged in
`16..126`; CC 28 uses `32 + floor(95*T/127)`, so it remains nonzero in
`32..127`; and CC 29/30 use `T` directly. The four per-Part controls use fixed
Part offsets 0, 31, 63, and 95; CC 29 rate, CC 28 mix, and CC 30 depth use
offsets 17, 59, and 101 respectively. Each group contains nine conservatively
high-cost and eleven total events, below the 16-high-cost and 40-total callback
bounds even if one complete group lands at one boundary. The eight-note start
is eight high-cost events. Every setup, note-start, and motion group is
separated from its neighbors, so none can merge into an undeclared larger
burst.

The fixture then sends four-Part all-notes-off, sets motion mix to zero,
restores rate/depth, waits three seconds, selects Modaline on all Parts, and
finishes at zero. Its nominal MIDI schedule is 18.43 seconds; synchronized
capture is 24 seconds with at least 20 complete reports.

## Entry and package gates

Before hardware contact:

1. Require a clean synchronized branch, pinned submodules, `make test`, separate
   Debug ASan/UBSan, `git diff --check`, and the fixture self-test.
2. Run two clean `make firmware-analog` links and require every candidate
   identity and placement field above to reproduce.
3. Run the fake-device bundle pipeline with:

   ```sh
   make boot-pipeline-self-test \
     APPLICATION_SHA256=1261faa5b3007e7caed97b8fc08787f11b0963603b69e8a1628bcda836196222
   ```

4. Verify both the new content-addressed candidate bundle and retained rollback
   bundle. Record final host-tool SHA-256 identities.

### Host and package result — passed 2026-08-02

The declaration was committed and pushed as
`43442f8894ce2f039c2c6c571b3623aadf3deaee`; the guarded fixture
implementation was committed and pushed as
`9439a5d7c4cce0725eff9832346c462a3884afe0`. At the latter clean synchronized
HEAD:

- Release passed 16/16 and the separate Debug ASan/UBSan build passed 16/16
  with `ASAN_OPTIONS=detect_leaks=0`;
- `midi_probe --self-test` exercised both exact fixture names and actual option
  parsing for the accepted token, missing token, and altered token; it also
  checked Machine order, notes, velocity, control groups, schedule durations,
  setup sizes, moving-group classification, value bounds, and reset state;
- two independent from-clean analog links reproduced 146,636 bytes, BIN
  `1261faa5…196222`, ELF `2ad4e0f3…ef8951a`, normalized map
  `03450c3a…88563d`, every declared section address, and entry
  `0x24019a65` exactly; and
- `make boot-pipeline-self-test` passed bundle integrity, ELF/BIN binding,
  no-write preflight, exact-target guarding, and refusal paths. Independent
  bundle verification passed for both candidate `1261faa5…196222`, source
  `e34ebe0`, CRC `0x95acd9c7`, and retained rollback `8c20191d…e82c8`, source
  `4f6e603`, CRC `0xc87ab269`.

The final host artifacts for live entry are:

| Artifact | SHA-256 |
| --- | --- |
| `build/host/midi_probe` | `85884ec0b99f82c960febbd45d7adbebce4c8c41d732d4a71fd34dbdf05202be` |
| `build/host/diagnostic_probe` | `758a6e1add0042336aa9a34acb1a315d49376cc2405c9b7b11cc47302dcf8a68` |
| `build/host/coreaudio_capture` | `3404e254805caf8cd6f351a228a70147cec0731971af9d1efaccd80240643235` |
| `build/host/qspi_attestation_probe` | `8d343c3d14f12504868bb941fe3d00763db2f450a6a4fcc984b5bf03b1fe8804` |
| `scripts/run-captured-midi-fixture.sh` | `04a69ba300171f5041bbd7e7df3aa054cf1cafc79c39bbc935153bdcc6adb0af` |

No USB inventory, MIDI send, reset, DFU transition, or board write occurred
during these gates.

Only then, and after telling the user that read-only hardware inventory is
beginning, record `dfu-util -l`, USB, CoreMIDI, and CoreAudio state. Require
both expected Seeds normal on separate paths, no DFU device, the plain MOTU
input route, and explicit confirmation that Bitwig and every other MIDI source
are inactive. Require three frames of Seed 1's installed `0xc87ab269` CRC and
at least six passive analog reports over eight seconds with zero voices,
complete backend match, and no named fault movement.

Failure stops before DFU. It does not authorize reset or programming.

### Read-only live entry result — passed 2026-08-02

At `2026-08-03T00:56:50Z`, both expected boards were normal on separate USB
locations and `dfu-util -l` reported no DFU target:

- Seed 1: `Variasynth Analog`, location `0x03113000`, session
  `9464035202766`, serial `SEED1-USB-SERIAL`;
- Seed 2: `Variasynth M2 Alpha`, location `0x03114000`, session
  `9464098422551`, serial `SEED2-USB-SERIAL`; and
- CoreAudio: plain MOTU `828`, device ID 172, 30 input channels at 48 kHz.

No Bitwig process was present. Seed 1 was CoreMIDI source occurrence 1, index
2. Three consecutive frames matched retained CRC `0xc87ab269`.

The first diagnostic process, launched immediately after the attestation
receiver exited, created an empty output then refused to open the still-
enumerated CoreMIDI source. No MIDI was sent and no device changed. One bounded
retry after confirming both USB devices and no DFU target succeeded with 10
complete reports, no incomplete or backend-mismatch report, zero active
voices, zero applied batch, 1% maximum callback and render load, and zero
movement in CC 99, 105, 106, 107, and 114. CC 107 remained 7; the boot-lifetime
queue high-water and steal values remained 40 and 59 and are not current
traffic.

| Artifact | Rows | SHA-256 |
| --- | ---: | --- |
| `entry-installed/diagnostic-raw.log` (refused attempt) | 0 | `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855` |
| `entry-installed/diagnostic-raw-retry.log` | 300 | `fa37eb12c2f1315e31434bab79065d7520ae5ed7a15eec918f63509c56496255` |

This entry queried but did not reset, enter DFU, program, capture audio, or
send MIDI to either board. Explicit user confirmation of an inactive MIDI
environment remains required immediately before the physical DFU action.

## Guarded programming

Tell the user before the physical action. Have the user enter only Seed 1 into
the pinned Daisy bootloader grace path by tapping and releasing RESET and then
holding BOOT. Seed 2 remains normal as the protected witness. Re-derive exactly
one Daisy-DFU target, expected path `3-1.1.3`, expected serial `SEED1-DFU-SERIAL`,
and the QSPI alternate containing `0x90040000`; live identity overrides stale
path text and must be written into this record before the command.

Run the exact verified bundle first with the no-write preflight:

```sh
VARIASYNTH_DFU_PREFLIGHT_ONLY=YES make program-boot-bundle \
  BOOT_BUNDLE=build/boot-bundles/1261faa5b3007e7caed97b8fc08787f11b0963603b69e8a1628bcda836196222 \
  APPLICATION_SHA256=1261faa5b3007e7caed97b8fc08787f11b0963603b69e8a1628bcda836196222 \
  SEED_DFU_PATH=<live-seed1-daisy-path> \
  SEED_DFU_SERIAL=<live-seed1-daisy-serial> \
  PROTECTED_SEED_USB_SERIAL=<live-seed2-normal-serial> \
  CONFIRM_BOOT_APPLICATION=YES
```

Require exact target, product class/profile, `sram` execution layout, image
hash, size, padded CRC, protected witness, and QSPI origin. Only then run the
identical target without `VARIASYNTH_DFU_PREFLIGHT_ONLY`. It may write exactly
one candidate BIN at QSPI `0x90040000`; it must not write internal flash or
claim QSPI readback.

After the user resets Seed 1 to normal mode, re-derive its occurrence and
require three consecutive frames of CRC `0x95acd9c7`. A negative control
expecting predecessor CRC `0xc87ab269` must refuse while observing only the
candidate CRC. Take a fresh eight-second passive diagnostic capture before any
active MIDI. One boot and one matching three-frame attestation are sufficient;
this checkpoint does not repeat the already closed multi-boot placement gate.

### Programming and candidate-idle result — passed 2026-08-02

The user entered only Seed 1 into the Daisy bootloader. Live enumeration
showed exactly one DFU target at path `3-1.1.3`, serial `SEED1-DFU-SERIAL`, session
`10184985778593`, with QSPI alternate 0 containing application origin
`0x90040000`. Seed 2 remained normal in unchanged session `9464098422551` at
serial `SEED2-USB-SERIAL`.

The exact candidate bundle first passed the no-write preflight. The identical
guarded command then erased and downloaded exactly 146,636 bytes at
`0x90040000`; it did not target internal flash, contact Seed 2, or claim QSPI
readback. After one plain RESET, Seed 1 returned as `Variasynth Analog` at
location `0x03113000`, session `10199712907256`.

Three consecutive frames matched candidate CRC `0x95acd9c7`. The predecessor
negative control received only measured `0x95acd9c7` frames and timed out with
zero `0xc87ab269` matches. The fresh candidate-idle capture then produced 10
complete reports, no incomplete or backend-mismatch report, zero voices, zero
queue depth, zero applied batch, zero steals, 1% maximum callback/render load,
and zero start/end value for CC 99, 105, 106, 107, and 114.

| Artifact | Rows | SHA-256 |
| --- | ---: | --- |
| `candidate-idle/diagnostic-raw.log` | 300 | `3568801971212dfd3e1a13e323b530ec2e43ac84b143b3072a9ba70ab3c4a67a` |

No active note or control fixture has yet been sent. Seed 2 remains untouched.

## Synchronized active runs

Use `scripts/run-captured-midi-fixture.sh` so diagnostics and MOTU capture prove
readiness before MIDI begins. No Bitwig transport runs concurrently.

Audition:

```sh
scripts/run-captured-midi-fixture.sh \
  --run seed1-accumulated-musical-1261faa5/audition \
  --midi-device "Variasynth Analog" --midi-occurrence <live-occurrence> \
  --diagnostic-device "Variasynth Analog" \
  --diagnostic-occurrence <live-occurrence> \
  --audio-device "Mic/Line/Inst In 1/2" \
  --capture-seconds 55 --minimum-reports 50 \
  CONFIRM_CAPTURED_MIDI -- \
  --musical-checkpoint audition CONFIRM_SEND
```

Load:

```sh
scripts/run-captured-midi-fixture.sh \
  --run seed1-accumulated-musical-1261faa5/load \
  --midi-device "Variasynth Analog" --midi-occurrence <live-occurrence> \
  --diagnostic-device "Variasynth Analog" \
  --diagnostic-occurrence <live-occurrence> \
  --audio-device "Mic/Line/Inst In 1/2" \
  --capture-seconds 24 --minimum-reports 20 \
  CONFIRM_CAPTURED_MIDI -- \
  --musical-checkpoint load CONFIRM_SEND
```

The actual CoreAudio device string is re-derived and substituted without
changing the physical MOTU 1/2 route. Each send gets a user warning and
confirmation. A failed receiver readiness sends no MIDI; a later failure keeps
the artifacts and requests bounded four-Part cleanup as the runner defines.
There is no automatic retry. One retry is allowed only for a proven
capture-orchestration failure that occurred before MIDI began.

## Predeclared gates

### Identity and safety

- Candidate bundle verification and guarded preflight pass before the sole
  QSPI write.
- Seed 2 remains normally enumerated and untouched throughout.
- Candidate CRC `0x95acd9c7` is received after programming; predecessor-CRC
  negative control refuses.
- Passive entry and candidate-idle reports are complete, backend-matched, at
  zero voices, and show no movement in CC 99, 105, 106, 107, or 114.
- No active run records non-finite output, full-scale capture samples, capture
  overflow, null callback, timestamp gap, queue overflow, callback miss,
  resynchronization, or rejected transport event.

### Load

- The load fixture reaches exactly eight active Glassine voices in at least
  one complete report and returns to zero after cleanup.
- CC 103 and analog CC 100 are each at most 70% in every complete report; CC
  106 does not advance.
- CC 122 reports no applied batch above 11 for the moving phase and no batch
  above the declared eight-note start outside it.
- CC 107 does not advance; the fixture is a below-bound service workload, not a
  deliberate saturation test.
- CC 110 and CC 125 do not advance for render-boundary or output steps above
  0.10. Both channels remain finite and the firmware limiter has zero
  engagement in the synchronized host-equivalent gate; captured audio has no
  full-scale sample or audible flattening.

### Listener

The user hears the complete audition once, in the printed Machine order. For
each Machine ask only:

1. did dry, pan/level, filter, contour, and motion phases remain recognizably
   that Machine and free of click, pop, clipping, dropout, harsh discontinuity,
   or unexpected bandwidth loss; and
2. did the motion phase provide usable width/movement rather than an obviously
   broken, hollow, or unstable result?

Quiet output already known from the 0 dB MOTU route is not a failure and level
calibration is not reopened. Preference among Machines or a desire for later
range/default tuning is recorded separately from a defect. Host measurements
do not substitute for this observation.

## Stop, rollback, and close

Stop active sends immediately on non-finite/full-scale output, repeated
transport fault, callback or render load above 70%, stuck final voices,
unbounded step counters, or a listener-reported severe artifact. Send
four-Part cleanup once. If the candidate cannot boot/attest or fails an
objective safety, transport, or load gate, restore the exact retained
`8c20191d…e82c8` bundle through the same live guard and prove CRC `0xc87ab269`.
Use immutable ROM DFU plus the pinned bootloader only if Daisy DFU is genuinely
unreachable; do not rehearse recovery in an otherwise successful checkpoint.

If objective gates pass but stereo motion is merely unconvincing, do not call
it listener-accepted. Its reset default is exact dry, so this preference result
alone does not force an emergency rollback; keep it dry, record the result, and
return to source design. Any broader keep/rollback choice remains the user's
explicit decision.

After successful cleanup, require read-only zero-voice reports. Tell the user
to tap RESET once, re-derive Seed 1's occurrence, receive three final
`0x95acd9c7` frames, and take a short passive zero-state report. Record exact
source, bundle, device sessions, tool hashes, artifact hashes, objective rows,
listener words, and final Part/default state in this file, `JOURNAL.md`, both
handoffs, and the implementation plan.

Passing accepts one installed accumulated musical checkpoint and the shared
motion effect's first listener/hardware boundary. It does not accept persisted
Performance state, Part effect sends, a second effect, USB-audio hardware for
the feature-capacity build, another Seed role, or a new level calibration.

## Result — passed 2026-08-02

### Active captures

Both declared fixtures ran from a clean worktree at repository commit
`90e198d9ac6be43448a78f87659521c106f4c7d1`; the installed firmware remained
exact source `e34ebe0934affcd432ae338bc49c740484c625b8`, BIN
`1261faa5b3007e7caed97b8fc08787f11b0963603b69e8a1628bcda836196222`,
and padded CRC `0x95acd9c7`.

| Run | Reports | Max voices | CC 100 callback | CC 103 render | CC 98 non-render | Queue / batch | Result |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | --- |
| audition | 57 | 3 | 46% | 37% | 10% | 11 / 11 | passed |
| load | 26 | 8 | 66% | 51% | 20% | 11 / 11 | passed |

Both runs had zero incomplete or backend-mismatch reports, zero voice steals,
no movement in CC 99, 105, 106, 107, 110, 114, or 125, and five final reports
at zero voices. The load run reached exactly eight Glassine voices and applied
no batch above 11. Its last five CC 122 values were `4, 0, 0, 0, 0`.

The audition capture contained 2,640,384 finite frames over 55.008 seconds.
Peak absolute input was `0.022975 / 0.023135`; there were no timestamp gaps,
null callbacks, capture overflows, full-scale samples, or callback boundaries
above 0.02. The load capture contained 1,152,512 finite frames over 24.010667
seconds. Peak absolute input was `0.011159 / 0.011137`; it likewise had no
timestamp gap, null callback, capture overflow, full-scale sample, or callback
boundary above 0.02.

The user missed the first live audition because headphones were not being
worn, then requested one identical replay. That second hardware run also
completed with 57 reports, 46% callback, 37% render, clean faults, and final
zero, but the headphones still received no live input: with Bitwig closed,
neither the capture utility nor macOS automatically routed MOTU inputs 1/2 to
the MOTU output. The primary audition WAV was therefore played directly
through the default `828` output with `afplay`; this sends no MIDI and preserves
the exact credited audio. The user then reported that all four Machines
"sounded fine," recognized the intentionally short sequential notes/chords,
and heard only the already-known quiet level. Stereo motion produced no hollow,
unstable, broken, clipped, or otherwise objectionable result. The listener
gate passed without reopening level calibration.

### Cleanup and final identity

A fresh post-load passive capture produced 10 complete reports, zero voices,
zero applied batch, and 1% maximum callback/render load. The user then tapped
only Seed 1 RESET once. It returned at the same `0x03113000` location in new
session `10237222469905`; Seed 2 remained normal and unchanged in session
`9464098422551`. Three consecutive application frames matched `0x95acd9c7`.
The final passive capture produced eight complete reports, zero voices, zero
queue depth, zero applied batch, 1% maximum callback/render load, and no named
fault movement.

Observed final state is normal enumeration, exact candidate identity, and
idle telemetry. By the deterministic reset contract, the volatile application
state is four Modaline Parts at source defaults and exact-dry stereo motion;
that Program-state statement is an inference from the audited reset path, not
a field in the diagnostic report.

### Artifacts

Raw captures remain ignored; the content hashes below bind the evidence:

| Artifact | SHA-256 |
| --- | --- |
| `audition/sha256.txt` | `4f81d3478def2acf354eed25b819e5fd0629522eb2a77a187b28f189c7ae1dd1` |
| `audition/audio.wav` | `fc282aeeb8443936abcff17e32ec1b4cd75ff939cd6d9cd49b300acd726c1985` |
| `audition/diagnostic-raw.log` | `be7e4f610c098e9e71b8b1b6f42b9c60b996d58de6b5b047a62fd4faa36e7862` |
| `audition-listener-replay/sha256.txt` | `da7640439e994a1f3ed1b7624d22d6000ed395fa4a32b013963962c09234b189` |
| `load/sha256.txt` | `22d6f76220177a4ef5ba1d8ccb0e659ed1515995732ec586ea1db765af4fbfaa` |
| `load/audio.wav` | `d126cfb2c87362f851d974f6e2b4d0bd6b73084eea1aa46a98d6544f1e44bb87` |
| `load/diagnostic-raw.log` | `dc283af15c2f841d6b23ac3611042459b858927c4d7b4233e24b311533adc083` |
| `post-load-zero/diagnostic-raw.log` | `7da1c94ea0c37536f60bacc81bdb1f7a281bd34fdca21ca53e546affaca22a25` |
| `final-post-reset/diagnostic-raw.log` | `923e7e3ca8dfa80edce8e0627a9878ab072a6b6f9ce13c619924338e7126470f` |

### Disposition

The exact accumulated analog image is accepted and retained on Seed 1. The
common level, pan, filter, filter contour, and global stereo-motion surface has
now crossed its bounded hardware and listener gate. No rollback is required.
The known quiet MOTU-return level remains deferred by explicit operator choice;
it did not clip or invalidate this run.

USB-audio hardware for the feature-capacity build, persisted Performance
state, Part effect sends, another effect, and any expanded role for Seed 2
remain outside this result. The next work returns to a separately declared
host-first synthesis/modulation capability, not another infrastructure or
revalidation campaign.
