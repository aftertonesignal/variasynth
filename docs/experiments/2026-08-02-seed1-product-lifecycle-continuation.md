# Seed 1 product lifecycle continuation — 2026-08-02

## Status

**Closed with a deliberately partial disposition at the operator's product
priority boundary.** Passive entry, ordinary note-off, the separately declared
pending correction, dense churn, rapid replacement, and all sixteen isolated
replacement cells passed. The original pending artifact remains failed. The
Phasine burst passed its bounded event-service and transport gates but was
inconclusive for the declared live audible trajectory because every diagnostic
report found zero active voices. The broad soak and separate final passive
proof were not run. The operator retained the candidate and directed work back
to synthesis and musical features after approximately 24 hours of platform and
lifecycle testing. No firmware, application bundle, interface setting, or
board image changed during this continuation.

## Question

Does the retained four-Machine product candidate complete its remaining
ordinary note-off, replacement, pending-cancellation, dense-churn, and
continuous-control fixtures on Seed 1 without a lifecycle error, stuck voice,
numerical or audio-transport failure, analog callback overload, or listener
regression?

This is the continuation of the failed
[Seed 1 product checkpoint](2026-08-01-seed1-product-checkpoint.md), after the
[MOTU input-gain correction](2026-08-01-motu-input-gain-correction.md) and the
[catalog eight-voice level correction](2026-08-01-catalog-eight-voice-level-correction.md).
It closes only the product lifecycle/stress boundary that those records did
not credit.

## Credited boundary and exclusions

The following evidence is carried forward and is not repeated:

- the exact candidate was programmed through the guarded boot-bundle path,
  executed from SRAM under accepted `BOOT_SRAM`, and produced matching CRC
  attestation across independent boots;
- Modaline, Stringline, Phasine, and Glassine each passed a synchronized
  default eight-voice capture for selection, render and complete-callback
  load, fault counters, finite/unclipped audio, final zero, and listening;
- the listener judged all four Machines high quality and usable and explicitly
  requested no further level change;
- the auxiliary captured peak-only spread missed its 12 dB gate by about
  0.052 dB, remains a recorded failure, and is not silently rounded into a
  pass; and
- the approximately 31 dB capture-path drift and earlier clipping were
  attributed to MOTU input gain, not to either Seed or the firmware.

No Machine level, firmware source, application bundle, routing, interface
gain, or ground connection is changed here. No level capture is rerun. Peak
spread may be observed in active-fixture audio but is not re-gated. PhaseFold
and the archival five-Structure matrix are outside this product checkpoint.

## Frozen identities

### Repository, source, and build

The declaration was prepared on clean, pushed base HEAD
`06adc4ff4cde9fa97025ae8b43e6c3290897fcbd`. Its eventual documentation
commit must also be clean and pushed before hardware entry. The application
source remains `4f6e603ada98f167919eeefe402df12bc6077e1f`. Two fixture commits relevant
to this declaration modify only host tooling and its operator documentation:

- `64fae6c55d4487e257b3ea7b7949fd82dd763db4` makes the `cc16` burst select
  Phasine on all four Parts inside the captured fixture; and
- `06adc4ff4cde9fa97025ae8b43e6c3290897fcbd` makes the two-voice and
  one-survivor repeated-Glassine states each span more than the one-second
  diagnostic-report period.

The host-only preparation reproduced:

- Release `make test`: 13/13 passed;
- Debug ASan/UBSan with
  `-fsanitize=address,undefined -fno-omit-frame-pointer` and
  `ASAN_OPTIONS=detect_leaks=0`: 13/13 passed;
- `make firmware` and `make firmware-analog`: passed;
- analog image size 140,284 bytes, `.isr_vector` `0x24000000`, `.text`
  `0x24000298`, `.data` `0x20000000`, `.bss` `0x200050e0`,
  `.dtcmram_bss` `0x20010784` with 16 bytes, `.sram1_bss` `0x30000000`
  with 16,384 bytes, `.backup_sram` `0x38800000` with 12 bytes, and entry
  `0x24011095`; and
- clean `git diff --check`.

The pinned submodules are libDaisy
`9498417add4a4c76bc10737d5e9f43750a4da639` and TinyUSB
`dae3f9a366bfcddbf9dcf1b48d7500286a849539`. The host is macOS 26.5.2,
build 25F84. The Arm GNU 15.2.Rel1 `arm-none-eabi-g++` SHA-256 is
`87163a5e5d1cb93b07aa05d49a6fe290529f897642c6dd6ce5225085a2301e6e`.

### Installed and recovery applications

Seed 1's last verified installed application is the retained product bundle:

- bundle and BIN SHA-256
  `8c20191d011ab48805f5efe466008b388c7eeff9fbcae463dedcec90a31e82c8`;
- ELF SHA-256
  `ce446a50efb70775e64e6bf77dba48fd91bc30c3635d42152523706abdc0df1d`;
- normalized map SHA-256
  `e3a3a840190701359f16ed7752a8e90eba4c9111c9a3b1d85ecd7cfba1f0e3c2`;
- padded application CRC `0xc87ab269`; and
- stored in QSPI and executed from SRAM under `BOOT_SRAM`.

The verified recovery bundle remains available but is not installed and is
not part of ordinary entry:

- bundle and BIN SHA-256
  `be505da26a82b834634807b8c5caea025a97eec1c5ba62e13fd505ed892d6700`;
- source `eccc98dd4e6c73f2983399c3c560192e2bcb0300`, explicit
  `legacy-two-structure` build profile;
- 191,276 bytes; and
- padded application CRC `0x230235d2`.

Both `scripts/verify-boot-bundle.sh` invocations passed before this
declaration. Neither bundle is written during this checkpoint. No DFU action
is expected.

### Host executables

| Artifact | SHA-256 |
| --- | --- |
| `build/host/midi_probe` | `fbd04accee3be207369bfa7bed5ec19e1b05e44a807a3f8fd4e4357d0fc3ddd7` |
| `build/host/diagnostic_probe` | `758a6e1add0042336aa9a34acb1a315d49376cc2405c9b7b11cc47302dcf8a68` |
| `build/host/coreaudio_capture` | `3404e254805caf8cd6f351a228a70147cec0731971af9d1efaccd80240643235` |
| `build/host/qspi_attestation_probe` | `8d343c3d14f12504868bb941fe3d00763db2f450a6a4fcc984b5bf03b1fe8804` |
| `scripts/run-captured-midi-fixture.sh` | `04a69ba300171f5041bbd7e7df3aa054cf1cafc79c39bbc935153bdcc6adb0af` |

Any changed hash invalidates the declaration until the change is reviewed and
recorded. A rebuild that reproduces these hashes does not change the installed
image claim.

This table controlled passive entry, `noteoff`, and the rejected first
`pending` run. After that run exposed the schedule defect, host commit
`a3bd018616b756425534bc7a5914fa059483b1f6` changed only `midi_probe`, its
engine regression, and `docs/bring-up.md`. The corrected `midi_probe` SHA-256
is `efb7e2ee7e514eb34b8daf9f2274fe4a920ce0558fc58f9f16d7a913fd9c55f9`;
the other four hashes remain unchanged. Fresh Release and ASan/UBSan suites
pass 13/13, including the corrected 9.9-second schedule self-test and a host
engine proof that both pending cases begin from a clean pool and produce
exactly two replacements. The firmware source and installed candidate remain
unchanged.

## Last known disconnected hardware state

These fields are historical entry information, not a live inventory:

- Seed 1 last enumerated as normal `Variasynth Analog`, USB serial
  `SEED1-USB-SERIAL`, location `0x03113000`, session
  `8569012615773`; its final eight passive reports showed zero voices and no
  fault movement. Its volatile Parts were all Glassine after the last level
  fixture.
- Seed 2 last remained normal and untouched on standalone Machine 2 Alpha
  `4c2fe60b…0d2`, USB serial `SEED2-USB-SERIAL`, location
  `0x03114000`, session `7452198983988`. It has no analog audio route.
- MOTU inputs 1 and 2 were fixed at `0 dB`; the local Seed 1 AGND-to-DGND
  jumper was removed; Bitwig was inactive; and both Seeds were then
  disconnected.

Fresh occurrences, locations, sessions, and device counts must be derived
after reconnection. None is copied forward as current.

## Entry and reconnection

Load the `variasynth-seed3-session` procedure before querying either board.
The operator reconnects both Seeds in normal mode on their separate USB
cables, with Bitwig inactive. Preserve the accepted analog route from Seed 1
through MOTU inputs 1 and 2 at `0 dB`, and leave the local ground jumper
removed.

Before sending any MIDI:

1. Record `git status`, local and remote HEAD, submodules, macOS version,
   `dfu-util -l`, `system_profiler SPUSBDataType SPAudioDataType`, the plain
   CoreAudio input list, and CoreMIDI source/destination occurrences.
2. Require exactly the two expected normal Seed boards and no DFU device.
   Identify each board by normal USB serial and current path; names or
   occurrence numbers alone are insufficient.
3. Require Seed 1 to return three matching frames of CRC `0xc87ab269`:

   ```sh
   build/host/qspi_attestation_probe \
     --device "Variasynth Analog" \
     --device-occurrence <live-seed1-occurrence> \
     --expected 0xc87ab269 --frames 3 --timeout 12
   ```

4. Take an eight-second receive-only analog diagnostic capture with at least
   six complete reports:

   ```sh
   build/host/diagnostic_probe \
     --device "Variasynth Analog" --backend analog \
     --device-occurrence <live-seed1-occurrence> \
     --seconds 8 --minimum-reports 6 \
     --output artifacts/seed1-product-lifecycle-8c20191d/entry-diagnostic.log
   ```

5. Require zero active voices, zero incomplete reports, zero backend
   mismatches, no movement in `CC 99`, `105`, `106`, `107`, or `114`, and raw
   `CC 120 == 0` for the recognized-parameter counter.

Reconnecting a board that was physically disconnected is already a cold
boot. Do not add a reset merely for ceremony. An ordinary Seed 1 reset is used
only if the board was not actually power-cycled or the passive entry reports
non-default parameter state. If used, re-derive every volatile occurrence and
repeat CRC plus passive entry. Seed 2 is neither reset nor sent MIDI.

Failure to establish this passive state stops the session before an active
fixture. It does not authorize DFU or reprogramming.

## Synchronized capture contract

Every active fixture uses `scripts/run-captured-midi-fixture.sh`. The runner
starts the analog diagnostic receiver and plain MOTU CoreAudio capture, waits
for both exclusive readiness markers, and only then launches `midi_probe`. A
receiver refusal sends no MIDI. A receiver or sender failure after launch
terminates only the runner's children, attempts four-Part cleanup, retains the
failed artifact directory, and returns failure.

Template:

```sh
scripts/run-captured-midi-fixture.sh \
  --run seed1-product-lifecycle-8c20191d/<suffix> \
  --midi-device "Variasynth Analog" \
  --midi-occurrence <live-seed1-midi-occurrence> \
  --diagnostic-device "Variasynth Analog" \
  --diagnostic-occurrence <live-seed1-diagnostic-occurrence> \
  --audio-device "<live-plain-MOTU-name>" \
  --capture-seconds <seconds> --minimum-reports <reports> \
  CONFIRM_CAPTURED_MIDI -- <exact-midi-arguments>
```

Each unique run directory must contain the unnormalized stereo Float32 WAV,
callback CSV, audio summary, raw and summarized analog diagnostics, flushed
MIDI transcript, source and command record, executable hashes, and verified
`sha256.txt` generated by the runner. Existing directories are never
overwritten.

An operationally inconclusive run—receiver startup failure, incomplete
report, or report phase that cannot resolve a declared state window—may be
repeated once with unchanged image, routing, gain, commands, and setup under a
new `<suffix>-retry1` directory. Behavioral, load, fault, audio, or listener
failure is not retried away. The reason for every repeat is recorded before
the repeat begins.

Immediately before every active fixture, the user confirms Bitwig and every
other MIDI source are inactive and that listening is ready. The fixture's own
Machine selection is authoritative; no unrecorded setup CC is sent. Each run
is fully gated before the next run begins.

## Ordered fixtures

The order is fail-fast: ordinary lifecycle first, then cancellation and churn,
then replacement stress and semantics, and finally control traffic.

| Order | Run suffix | Capture seconds | Minimum reports | Exact `midi_probe` arguments |
| ---: | --- | ---: | ---: | --- |
| 1 | `noteoff` | 26 | 20 | `--catalog-lifecycle noteoff CONFIRM_SEND` |
| 2 | `pending` | 10 | 6 | `--catalog-lifecycle pending CONFIRM_SEND` |
| 3 | `churn` | 12 | 8 | `--catalog-lifecycle churn CONFIRM_SEND` |
| 4 | `product-rapid` | 18 | 13 | `--catalog-lifecycle product-rapid CONFIRM_SEND` |
| 5 | `product-isolated` | 80 | 70 | `--catalog-lifecycle product-isolated CONFIRM_SEND` |
| 6 | `phasine-live-cc16` | 22 | 17 | `--burst-seconds 15 --burst-kind cc16` |
| 7 | `catalog-broad-cc17-23` | 68 | 60 | `--soak-seconds 60` |

The table above is preserved as the original declaration. Its `pending` row
ran once and failed the exact semantic gate. The sequence stopped before
`churn`; the row is not eligible for the unchanged `-retry1` because the
capture itself was operationally complete.

## Live evidence through the first pending run

### Passive entry

The user reported that both boards had already been powered throughout host
preparation, so entry did not claim a reconnect cold boot. Read-only inventory
found exactly:

- Seed 1 `Variasynth Analog`, USB serial `SEED1-USB-SERIAL`, location
  `0x03113000`, session `9464035202766`;
- Seed 2 `Variasynth M2 Alpha`, USB serial
  `SEED2-USB-SERIAL`, location `0x03114000`, session
  `9464098422551`; and
- no DFU target.

Seed 2 exposed its expected `M2 Alpha Stereo` USB input. Seed 1 exposed no
CoreAudio endpoint, as required by the analog backend. MOTU `828` remained the
plain 48 kHz, 30-input capture device. Seed 1 returned three matching
`0xc87ab269` attestation frames. Its eight-second read-only diagnostic capture
produced ten complete matched reports: voices, queue, batch, steals,
replacements, recognized parameters, and every named fault counter remained
zero; maximum render and complete-callback load were 1%. Raw entry SHA-256 is
`3568801971212dfd3e1a13e323b530ec2e43ac84b143b3072a9ba70ab3c4a67a`.

The default passive state made the conditional reset unnecessary. No reset or
outgoing MIDI preceded the first fixture.

### Ordinary note-off

`artifacts/seed1-product-lifecycle-8c20191d/noteoff/` completed from clean,
pushed source `4d1197eeccc1c0bf4c307b25fd1d70b0eef5cee0` with every checksum valid.
It produced 28 complete matched reports, maximum two active voices, zero
steals or replacements, zero fault movement, 9% maximum render, 11% complete
callback, 3% complementary non-render work, queue/batch maxima 4/4, and final
zero. The raw report stream showed the repeated Glassine state move from two
voices to one and then zero.

The 26.005333-second Float32 capture contained 1,248,256 finite stereo frames,
no non-finite or full-scale samples, no callback gaps, null callbacks, dropped
frames, or dropped records, and effectively zero DC. Peaks were
`0.010584`/`0.010530`; maximum within-callback and boundary deltas were
`0.003378`/`0.003362` and `0.000373`/`0.000369`.

Bitwig was closed and therefore was not a live monitor. The exact unnormalized
WAV was replayed afterward. The listener reported no distortion or unexpected
artifact, distinct note-on/note-off events, and only the already-known quiet
level with MOTU inputs 1/2 at `0 dB`. That level observation does not reopen
calibration.

### Rejected pending schedule

`artifacts/seed1-product-lifecycle-8c20191d/pending/` was operationally
complete and all checksums verify. It produced 12 complete matched reports,
zero backend mismatches or named fault movement, 43% maximum render, 64%
complete callback, 20% complementary non-render work, queue/batch maxima
12/12, and final zero. Its 480,256 stereo frames were finite and gap-free,
with no full-scale samples, null callbacks, dropped frames, or dropped
records. Peaks were `0.011049`/`0.010992`.

The semantic gate nevertheless failed. From the preceding zero baseline,
`CC 104` steals and `CC 109` incompatible replacements advanced
`0 -> 1 -> 8 -> 9`, while `CC 108` remained zero. Active voices moved through
`7 -> 8 -> 7 -> 5 -> 0` around the two cases. The declaration required
exactly `+2`, not `+9`.

Source inspection made the boundary exact. The first pending case released
eight Glassine voices, waited only one second, and then refilled the pool.
Glassine all-notes-off begins a physical release tail; it is not a hard mute.
Seven legitimate tails were therefore still active when the second fill
arrived, and those seven fills were correctly counted as replacements. The
ninth note in each case accounts for the other two. This is a fixture-isolation
defect, not a stuck voice, allocator defect, board instability, or firmware
regression. The failed gate is retained rather than relabeled.

## Predeclared corrective pending fixture

Commit `a3bd018616b756425534bc7a5914fa059483b1f6` replaces both post-cleanup
waits in `pending` with four seconds. The complete MIDI schedule is now 9.9
seconds. The first settle must produce at least two consecutive complete
`CC 102 == 0` reports before the second fill; the final settle must do the
same. No firmware change or programming is involved.

After this corrective declaration is committed, pushed, and remote-verified,
run exactly once under the new, non-retry suffix:

```sh
scripts/run-captured-midi-fixture.sh \
  --run seed1-product-lifecycle-8c20191d/pending-isolated-v2 \
  --midi-device "Variasynth Analog" --midi-occurrence 1 \
  --diagnostic-device "Variasynth Analog" --diagnostic-occurrence 1 \
  --audio-device "828" --capture-seconds 14 --minimum-reports 10 \
  CONFIRM_CAPTURED_MIDI -- --catalog-lifecycle pending CONFIRM_SEND
```

The last complete rejected-run report is the corrective counter baseline:
`CC 104 == 9`, `CC 109 == 9`, and `CC 108 == 0`. No outgoing MIDI may occur
between it and the corrected run. The corrected gate requires:

- both bundled cancellations in the exact transcript;
- at least two consecutive zero-active reports before the second fill and at
  least two after its cleanup;
- final `CC 104 == 11`, `CC 109 == 11`, and `CC 108 == 0`, exactly `+2/+2/+0`
  modulo 128;
- no pending or sounding voice at the end;
- `CC 103 <= 70`, `CC 100 <= 70`, unchanged `CC 99`, `105`, `106`, `107`, and
  `114`, and complete matched diagnostics;
- finite, gap-free, unclipped audio with the common transport gates; and
- replay listening with no phantom ninth note, stuck sound, click, flattening,
  bandwidth loss, or new interference.

This is a separately declared corrective fixture, not an unchanged retry and
not an erasure of the failed first artifact. `churn` and every later row remain
stopped until it passes.

## Continued live evidence and operator pivot

### Corrected pending cancellation

`artifacts/seed1-product-lifecycle-8c20191d/pending-isolated-v2/`
completed from clean, pushed source `84d40848d3fbed00865c752e114eb5bac536737e`.
All seven runner-recorded checksums verify. Sixteen complete matched reports
showed the declared cumulative counters move from `9/9/0` to `11/11/0` for
`CC 104`/`CC 109`/`CC 108`. Reports 6–7 were consecutive zero-active reports
between the two cases, and reports 11–16 supplied six consecutive final zeros.
Both bundled cancellations appear in the flushed transcript.

Maximum render, complete-callback, and complementary non-render loads were
35%, 52%, and 18%. Queue and applied-batch maxima were 12/12. No deadline,
overflow, over-70, service-limit, resynchronization, backend-mismatch, or
incomplete-report condition occurred. The 672,256-frame, 14.005333-second
capture was finite and gap-free, with peaks `0.011066`/`0.011006`, zero
full-scale samples, null callbacks, dropped frames, or dropped records. The
exact WAV was replayed and the listener reported that it sounded fine. The
corrected fixture therefore passed without changing the failed disposition of
the original schedule.

### Dense churn

`artifacts/seed1-product-lifecycle-8c20191d/churn/` contains all 128 declared
note-on/note-off pairs and ends with seven complete zero-active reports. The
steal and incompatible-replacement counters moved from 11 to 3 modulo 128,
or `+120`, consistent with the first eight starts taking free slots and the
remaining rapid starts replacing occupied physical tails; no exact delta was a
declared gate. Maximum render/callback/non-render loads were 22%/24%/3%, queue
and batch maxima were 12/4, and every named fault remained unchanged.

The 576,000-frame, 12-second capture was finite, gap-free, and unclipped, with
peaks `0.026291`/`0.026151` and no capture loss. All checksums verify. The exact
WAV was replayed and the listener reported that it sounded great.

### Rapid and isolated replacement

`artifacts/seed1-product-lifecycle-8c20191d/product-rapid/` contains every
ordered donor/recipient pair and completes at zero voices. Its twenty matched
reports reached 43% render, 64% complete callback, 22% non-render work, queue
depth 12, and batch 8, with no named fault movement. The 863,744-frame,
17.994667-second capture was finite, gap-free, and unclipped; peaks were
`0.058597`/`0.058282`. All checksums verify. The exact replay was accepted by
the listener as fantastic.

`artifacts/seed1-product-lifecycle-8c20191d/product-isolated/` contains all
sixteen ordered cells and 82 complete matched reports. The counter baseline
was `43/43/0`; the final value was `59/59/0`, exactly `+16/+16/+0`. The raw
sequential report stream shows at least two complete zero-active reports after
each one-step incompatible-replacement increment and before the next cell.
Eight final reports were zero. Maximum render/callback/non-render loads were
35%/52%/22%, queue depth was 12, batch was 8, and every named fault remained
unchanged.

Its exact 3,840,000-frame, 80-second capture was finite and gap-free, with
peaks `0.058514`/`0.058201`, no full-scale samples, null callbacks, dropped
frames, or dropped records. All checksums verify. The complete raw WAV was
replayed; the listener explicitly confirmed it was acceptable.

### Phasine CC 16 reachability boundary

`artifacts/seed1-product-lifecycle-8c20191d/phasine-live-cc16/` completed
structurally. The transcript proves captured Phasine selection on all four
Parts followed by 40-event CC 16 groups every 100 ms for 15 seconds. Twenty-four
complete reports showed queue depth 40, applied batch 16, deliberate bounded
service deferral with `CC 107` advancing through multiple modulo-128 wraps,
16% maximum render, 22% complete callback, and 7% complementary non-render
work. Deadline, overflow, over-70, resynchronization, backend-mismatch, and
incomplete-report fields remained clean. The 1,055,744-frame capture was
finite, gap-free, and unclipped, with peaks `0.058320`/`0.058007`. All
checksums verify.

That is valid event-service and transport evidence, but it is not evidence for
the declared continuous audible trajectory: `CC 102` was zero in every report.
Source inspection explains the reachability miss without implicating hardware.
Phasine's default sustain is zero and its default amplitude decay is 0.55
seconds, so the eight starts had decayed before the once-per-second reports
could observe them and before most of the 15-second control trajectory. The WAV
was not replayed for listener acceptance. A future corrected fixture would set
nonzero sustain inside its captured transcript, hold eight voices through the
burst, release them, and restore the default; that correction was deliberately
not implemented in this checkpoint.

### Product-priority decision

The operator reported that the only problem observed in ordinary use was the
known Bitwig route-change case: changing a transmitting track's MIDI channel
while its pattern is active can orphan notes on the old channel. Variasynth's
Part-qualified note ownership requires the matching note-off on the original
channel; exiting Bitwig previously released the observed sound and the board
remained responsive. This is a host-route discontinuity, not evidence of an
allocator, image, or Seed3 fault. The safe workflow remains stop transport and
send CC 123 on the old channel, or send four-Part cleanup, before remapping.

After the accepted replacement replay, the operator judged the accumulated
audio, deployment, and lifecycle evidence sufficient for current development
and explicitly prioritized synthesis features over more acceptance work. The
broad `CC 17–23` soak and the separately declared final attestation/inventory
proof are therefore **not run**, not silently passed. The last active CC 16
artifact itself ended with five consecutive zero-active reports and no named
fault movement. No reset, DFU operation, programming, or rollback followed.

### Fixture-specific evidence

**Ordinary note-off.** Phasine and Glassine must release without panic credit
in their named windows. The repeated-Glassine section must visibly hold two
same-note voices for 1.5 seconds, one surviving voice for 1.2 seconds after
the first ordinary note-off, and zero after the second. Modaline and
Stringline follow their natural-tail policy, remain finite, and may be ended
only by their named cleanup.

**Pending cancellation.** Both same-boundary cases run: ninth-note plus its
ordinary note-off, then ninth-note plus Part all-notes-off. Each begins from
eight Glassine voices and starts one incompatible replacement. From the
last complete passive report of the preceding note-off run through the final
pending report, the bounded expected counter deltas are exactly `CC 104 +2`,
`CC 109 +2`, and `CC 108 +0` modulo 128. No other replacement fixture occurs
between those observations. Neither pending source may become audible after
cancellation, and final active voices must be zero.

**Dense churn.** All 128 note-on/note-off pairs in the transcript must
complete. This is a stress fixture, not an exact steal-count fixture. It must
leave no sounding or pending voice and return to zero.

**Rapid replacement.** All 16 ordered product donor/recipient pairs must
appear in the transcript and complete with 250 ms cleanup pacing. The overlap
is intentional, so no exact replacement-counter delta is inferred. Require
finite/unclipped audio, both load gates, no fault, and final zero.

**Isolated replacement.** The flushed transcript must contain all 16 ordered
cells and its initial four-second settle. The first report before any cell is
the counter baseline. For every cell, the raw sequential report stream must
show the expected one-step plateau in `CC 109` followed by at least two
complete `CC 102 == 0` reports before the next `CC 109` step. Across the full
run, require exactly `CC 104 +16`, `CC 109 +16`, and `CC 108 +0` modulo 128.
This report-order test is the declared alignment method; no timestamps are
invented for diagnostic reports that do not contain them.

**Live Phasine CC 16.** The fixture itself selects Phasine on all four Parts
before starting eight voices. It sends 40 high-cost CC 16 events every 100 ms.
Bounded deferral is expected: `CC 122` reaches exactly 16, `CC 107` advances,
queue high-water is no greater than 40, the remainder drains before the next
group, and no overflow, resync, deadline, or over-70 counter advances. The
audible trajectory must remain continuous and musically intact.

**Broad next-note controls.** The soak selects Modaline, Stringline, Phasine,
and Glassine across Parts 1–4, starts eight voices, and stages CC 17–23 on
every Part at 280 events per second. It must not advance `CC 107`; it must
remain bounded and return to zero after cleanup.

## Common gates

| Gate | Pass rule |
| --- | --- |
| Repository and identity | Clean, pushed declaration HEAD; frozen tool hashes; exact candidate CRC; both bundle verifiers pass |
| Entry | Exactly two expected normal boards; no DFU; Seed 1 CRC `0xc87ab269`; passive zero; Seed 2 normal and untouched |
| Diagnostic completeness | Every credited run meets its minimum complete-report count with zero incomplete and zero backend-mismatch reports |
| Ordinary lifecycle | Gated release, natural-tail, and repeated-note states match the declared fixture-specific rules |
| Pending and churn | Both pending cancellations and all 128 churn pairs complete; no stuck or pending voice; exact pending deltas; final zero |
| Rapid replacement | All 16 product pairs complete; no exact semantic delta inferred; final zero |
| Isolated semantics | All 16 cells complete; two consecutive zero reports after every replacement; `CC 104 +16`, `CC 109 +16`, `CC 108 +0` modulo 128 |
| Render | `CC 103 <= 70` in every report and `CC 106` unchanged |
| Complete callback | `CC 100 <= 70` in every report; `CC 98` recorded separately |
| Analog integrity | `CC 99`, `CC 105`, and `CC 114` unchanged; no reset, disconnect, or fast fault LED |
| Event service | `CC 107` unchanged except for the deliberate Phasine burst; broad soak unchanged; Phasine `CC 122 == 16`, queue high-water `<= 40`, and no fault |
| Audio transport | Zero non-finite and full-scale samples, sample-time gaps, null callbacks, dropped frames, and dropped records; `abs(DC mean) <= 0.01` per channel |
| Listener | No objectionable click, flattening, stuck tone, missing low end, materially wrong transition, new interference regression, or unexplained event-correlated artifact |
| Final state | At least three receive-only zero-active reports, exact resting attestation, both boards normal, and no DFU target |

Sample-step maxima and capture-domain samples above 0.92 are recorded and
aligned to named MIDI events. Neither is treated as a universal audible-click
threshold or an exact limiter-engagement counter. Cumulative counters use
modulo-128 arithmetic only where the declared delta is less than one wrap.

## Listener protocol

Listen live when possible; replay the exact raw WAV when an event was missed
or needs attribution. Do not change MOTU input gain, analog wiring, monitoring
route, or normalization between runs. For each active fixture, the operator
reports whether there is a click or flattened transient, a stuck or missing
voice, loss of low end or bandwidth, a materially wrong transition, or new
USB/activity-correlated interference. The Phasine burst additionally requires
a continuous, musically intact sweep.

This protocol is not a fifth level-tuning pass. A level observation is
recorded, but no calibration change is inferred inside this checkpoint.

## Stop, repeat, and installation rules

- **Pass:** every declared objective and listener gate passes. Leave the
  retained product bundle installed and close the remaining product Engine
  acceptance boundary.
- **Fail:** an objective or listener gate fails. Stop before the next fixture,
  retain the exact artifacts, and record the smallest failing boundary. Reset
  Seed 1 first only if a sound cannot otherwise be stopped safely.
- **Inconclusive:** only an operational artifact problem prevents judgment.
  Permit the one unchanged `-retry1`; a second inconclusive result closes the
  checkpoint inconclusive.

A failure or inconclusive result does **not** automatically authorize rollback
or programming. The candidate remains installed unless the operator explicitly
requests restoration or a reproducible safety fault makes continued use
unsafe. The verified rollback and ROM-DFU recovery remain available but are
separate procedures.

## Final proof

After the last active fixture, repeat the exact candidate attestation and take
at least eight seconds of receive-only analog diagnostics with at least six
complete reports. Require at least three consecutive zero-active reports, no
named fault movement, both normal USB identities, and no DFU device. Record
fresh final sessions and occurrences without treating them as durable board
identity.

## Gate disposition

| Gate | Result |
| --- | --- |
| Host preparation and frozen identity | **Passed** |
| Passive connected entry | **Passed** — exact boards, CRC, passive zero/default state, and no DFU |
| Ordinary note-off and natural tails | **Passed** — `2 -> 1 -> 0`, clean transport/load, listener accepted replay |
| Pending cancellation | **Passed after separately declared correction** — original schedule remains **Failed** at `+9/+9/+0`; `pending-isolated-v2` passed exact `+2/+2/+0`, clean zero windows, and listener replay |
| Dense churn | **Passed** — all 128 pairs, final zero, clean load/transport, listener accepted replay |
| Rapid replacement stress | **Passed** — all 16 ordered pairs, final zero, clean load/transport, listener accepted replay |
| Isolated replacement semantics | **Passed** — all 16 cells, exact `+16/+16/+0`, declared zero windows, and listener acceptance |
| Live Phasine CC 16 | **Inconclusive for audible trajectory** — event-service and transport sub-gates passed, but default zero sustain left `CC 102 == 0` in every report; no listener credit |
| Broad next-note controls | **Not run** — deferred by explicit product-priority decision |
| Render and complete-callback load | **Passed for every completed active artifact** — maxima 43%/64%, both within 70% |
| Analog integrity and event service | **Passed for every completed artifact** — deliberate CC 16 service deferral remained bounded; no named fault movement |
| Audio transport and listener | **Passed for note-off, corrected pending, churn, rapid, and isolated**; CC 16 audio transport passed but its intended live trajectory and listening gate remain inconclusive |
| Final passive state | **Not run as a separate proof** — last active artifact ended with five zero reports and clean faults, but attestation/inventory were not repeated |

The checkpoint is therefore not a blanket product-acceptance pass. Its narrow
conclusion is that the ordinary lifecycle, pending cancellation under an
isolated schedule, dense churn, and every product replacement pairing work on
the retained image with clean audio and comfortable measured headroom. It does
not establish the sustained live-Phasine trajectory, broad next-note control
soak, or the separately declared final inventory proof. Those gaps are
deferred and do not block host-side musical feature development.

## Artifacts

Artifacts are retained beneath
`artifacts/seed1-product-lifecycle-8c20191d/`. The runner-generated checksum
files verify every row below.

| Artifact | SHA-256 |
| --- | --- |
| `noteoff/audio.wav` | `e710f221f3bd2770de938a7e93f09459e3dcfcdd849f2c7c8027fae0e2a49f8a` |
| `noteoff/audio.wav.callbacks.csv` | `e82528f68a6cee0faec8bf3296b1fc7fc3b53493949f540da2d5ade5e7afeede` |
| `noteoff/audio-summary.txt` | `1d79e46ef7c7c9e4adee821e4630ed4a9a4343345087a24d57255a6981043c44` |
| `noteoff/diagnostic-raw.log` | `3b5284e6e8ce5fc7e12c5b988e1635eeaba84ec437f5cb2b6a1822015a799a45` |
| `noteoff/diagnostic-summary.txt` | `8e953018148f938682dad915eda44ffc3d9ada3b5a27bd582d2d66e0ef8391f9` |
| `noteoff/midi-summary.txt` | `24d78575a72188dcd5ac926440d67b1d0b12e9215e3c443959431ced25427011` |
| `noteoff/run.txt` | `72a8bf52adae746b4d35d77ef46c0f6c0fd85edd5118759f78318f21bf3af5be` |
| `pending/audio.wav` | `4c3831cad21e9eb27f565c307209b78e14011f28cd0a5cefb07f6fd0b18f9fa3` |
| `pending/audio.wav.callbacks.csv` | `9b01cffd028a88642986771ad2632d459a763483b30a4e891a4f462be7f5a1c0` |
| `pending/audio-summary.txt` | `cff73c67fa5b99e7506ef23266e33ceeccc3d2005ed8122b7cba3711165df20e` |
| `pending/diagnostic-raw.log` | `f552086313e6aafcaa307582b3a8b45ba3fdc981559d902bccfd71b6e5375b20` |
| `pending/diagnostic-summary.txt` | `f7439be4b6cf896256d021ce9322487999b516fbdd6585a2fa7bf42496d00393` |
| `pending/midi-summary.txt` | `ea8d66ab5ca2b41a5156b273da63ee0a81e50949d4985229767840dcda4fd975` |
| `pending/run.txt` | `a1bb5c84d34c4d207333b189dea92d70e7dbd678025ddd4c85228e8b3b4f4f7e` |
| `pending-isolated-v2/audio.wav` | `cccff7d482a78f4890f59b6dc3ddde799818fa0004838945ba9a9681dbb9bb79` |
| `pending-isolated-v2/audio.wav.callbacks.csv` | `4456a689533a0438dee4ffe50bf10062522267a71d24c298d4ea31a08f8585fd` |
| `pending-isolated-v2/audio-summary.txt` | `7a641940f69e15710db475444f70822b7d11fbc05b19d3eaba2f38378548bf9f` |
| `pending-isolated-v2/diagnostic-raw.log` | `15dbb650e1e73077f23e12fba6c2c39c4fa0d2a9e14d4740a64353f117277c05` |
| `pending-isolated-v2/diagnostic-summary.txt` | `334d905cc7d93fc70fa0afa926cbddecefa7b9d9635d02ef700e7320046f63ad` |
| `pending-isolated-v2/midi-summary.txt` | `ea8d66ab5ca2b41a5156b273da63ee0a81e50949d4985229767840dcda4fd975` |
| `pending-isolated-v2/run.txt` | `24bcc5964c2ce2a6ca22c173cd0ce90913388f33c02235887ff57733fdd2858e` |
| `churn/audio.wav` | `dbcb0fe74f92fb8833e388d1dc9a969ac32c5bcbbb5bfe5a872867fce104bd33` |
| `churn/audio.wav.callbacks.csv` | `cc988c89147e1a681c5abe1709cda985b67f00ee66eb33cb653fdf9563eba98a` |
| `churn/audio-summary.txt` | `2afa2f35bef03fa78fda0c02a71dad1e3a853bd99b490a705963a680fa34f6af` |
| `churn/diagnostic-raw.log` | `07d5c5075bd1027d055d4c8c2debe37f5cd1cf5ec842cead2e196cac788134dd` |
| `churn/diagnostic-summary.txt` | `4cef34c579cbeb06f842d3ff8fb935674c20ce62bbccfc17e3ee82600dc4164d` |
| `churn/midi-summary.txt` | `9913117033024d50ec66d6333c2eeb078eb36a744de8e0155d074a8669defb09` |
| `churn/run.txt` | `278a05f69bfaa3d08eeca3612ebb4bc1f3ee1e8f429a84b4e11a5dea4393f1cd` |
| `product-rapid/audio.wav` | `eb57a60dddb3829052448d8c4d20239805a28388331dd6e2619ad491f4a1bc0c` |
| `product-rapid/audio.wav.callbacks.csv` | `54f2e6e97367192082dc734ce7d3c57a7ecd80be3542a23552e2cec66923a8f0` |
| `product-rapid/audio-summary.txt` | `7cea0cc018f4420e257eb317d7c40415c4ccfe837a658f0e5b0ce5676993d30c` |
| `product-rapid/diagnostic-raw.log` | `f6f145f40849dea7416779bec5a2f87ad4f9941d456347ee25db73a876981bf2` |
| `product-rapid/diagnostic-summary.txt` | `7bd73b52ba5dff7a2fc0f795193e95294e8cc2ca56c94318affba9215fd54c66` |
| `product-rapid/midi-summary.txt` | `113ef53acdbbbf7a2b072e1a272aef12ba3ca995302c1bd2f33160c3d6231a8d` |
| `product-rapid/run.txt` | `3b180034cb57c8b50db4c29b56a34a97a5c95a19a289039462f84946b1e87ff6` |
| `product-isolated/audio.wav` | `d6d0a8548dadc8c85cefc54e2ecffb3b5496ae6a4d74d6442471db55c639a3ce` |
| `product-isolated/audio.wav.callbacks.csv` | `c6b6458e10c6a6d6d97c8d59d1c6cd829bdf63104abddf72442ec1ad4e1e1032` |
| `product-isolated/audio-summary.txt` | `ec26806dcd615b54d65ae565e5320e3bce8da975853415f54614b3257e81b50a` |
| `product-isolated/diagnostic-raw.log` | `d6279d5ce6a0a4042a99058a474afccc1746d56cc60287b047f07412f7ee1376` |
| `product-isolated/diagnostic-summary.txt` | `b7c1c543a4e0921f479d9e194624630f760bdc1318b0ec019a70c2ffef0d1c7f` |
| `product-isolated/midi-summary.txt` | `c09b278df1f5519a521962f89c5c194e534666e5e18aef519bac171be422b5fb` |
| `product-isolated/run.txt` | `80e4f5e280b5d5f1db48d13f44ad1802988efad9f5ec23470ea2a921d15660c4` |
| `phasine-live-cc16/audio.wav` | `e6652382f545a9d82b8088448ea9e0a3048eebf45ef512ce6e971891a3066044` |
| `phasine-live-cc16/audio.wav.callbacks.csv` | `ff0c8cf3ce5c972f6a384758df96a69331af4bdbeea26df0bcd0c94de167c82e` |
| `phasine-live-cc16/audio-summary.txt` | `2bd8e7ac0298643a4a3d3ef8b4e423cc88b07b589df3d59d688ecae2e90aa1bf` |
| `phasine-live-cc16/diagnostic-raw.log` | `51b060199a3610c81fe86868573e3161b972cda709b12c1e2b03af802a93301f` |
| `phasine-live-cc16/diagnostic-summary.txt` | `64eb6d78bacb197bef5649110329ff6a83e616812a2512967a23755942640a4a` |
| `phasine-live-cc16/midi-summary.txt` | `4b6ee71e49f2b0ec54b84a3cb32874920956c23f03748490d0705112b6ed983f` |
| `phasine-live-cc16/run.txt` | `51cb84012004d7df0b82c4226e67c8398baa2cf38b7b1b2927340183ace9a5b9` |

The broad-control and separate final-proof artifact rows do not exist because
those gates were not run.
