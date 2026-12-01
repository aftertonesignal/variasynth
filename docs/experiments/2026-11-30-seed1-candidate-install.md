# Seed 1: installing the host-verified candidate

**Date:** 2026-11-30
**Status:** in progress. Phase A passed. **Phase B failed its
complete-callback gate on the named worst case.** Pitch, level, listening,
publication-scope, and interrupted-save checks are not run.

## Question

Does the source accepted on host in
[the source review](2026-11-29-host-review-candidates.md) and
[the Stringline loop redesign](2026-11-29-stringline-loop-redesign.md)
install on Seed 1, boot, attest, and restore the Performance stored by the
previous image? Later phases ask whether it holds the load, pitch, and level
gates those two records left owed. Each later phase is declared in this
record before it runs.

## Fixture

- **Source:** `main` at `a40c92868f98`, clean. libDaisy `9498417add4a`;
  TinyUSB `dae3f9a366bf`. Arm GNU Toolchain 15.2.Rel1.
- **Image:** analog `BOOT_SRAM` product application, stored in QSPI from
  `0x90040000` and executed from SRAM. 194,304 bytes, BIN SHA-256
  `482487a81d061086ae19de809100c0a9b572f3a505b81ad262b0f5b57fc447e8`,
  expected cold-start attestation `0xc5965783`. It reproduces the image built
  for the redesign record byte for byte.
- **Bundle:** `build/boot-bundles/482487a8…`, created and verified by
  `make boot-pipeline-self-test`, which also passed the fake-device preflight,
  exact-target, and refusal suite. Host suite 25/25.
- **Board:** Seed 1 alone. Seed 2 absent.
- **Board state before, derived live and passively unless noted:**
  - enumerates as `Variasynth Analog`, serial `SEED1-USB-SERIAL`, IOKit
    location `0x03113000`; no DFU target present;
  - two attestation frames `0xe0720115`, the image installed on 2026-08-15;
  - six complete channel-16 reports in six seconds: `CC 100` 1, `CC 103` 1,
    every other field 0;
  - default state query (sends SysEx, changes no state): Ready, revision 2,
    fingerprint `0x77c2ade6`, `persistent_performance=1`, zero rejected
    transfers.
- **Identity guard:** the writer's single-Seed mode, binding the Daisy DFU
  path and serial observed live to location `0x03113000` and the prior
  normal-mode serial.
- **Rollback:** none prepared. The owner declared this board a disposable
  testbed for this session. Recovery remains the Daisy bootloader's DFU, and
  STM32 ROM DFU beyond that.

## Phase A — install

1. The owner enters Daisy DFU: tap and release `RESET`, then press and hold
   `BOOT` during the pulse.
2. `dfu-util -l` shows exactly one device, with the QSPI alternate.
3. Preflight with `VARIASYNTH_DFU_PREFLIGHT_ONLY=YES` through
   `make program-boot-bundle`. No write occurs.
4. One write through `make program-boot-bundle`, from the bundle only.
5. The owner taps `RESET`. Three independent boots follow.

**Pass:**

- preflight and write both report the declared bundle, target, and hash;
- each of three boots enumerates as `Variasynth Analog` at the same serial
  and location and yields three consecutive `0xc5965783` frames;
- the default state query returns Ready, revision 2, fingerprint
  `0x77c2ade6`, `persistent_performance=1`, and zero rejected transfers, so
  the changed journal reads the record the previous image wrote; and
- at least five complete idle reports show zero active voices and no fault
  counter moved.

**Fail:** any other attestation value, a missing enumeration, a changed
revision or fingerprint, or a refused or ambiguous DFU target. On failure,
stop and record; do not retry a write without a new declaration.

Attestation proves the bytes installed. It proves nothing about behaviour.

### Phase A observed

| Gate | Result |
|---|---|
| Daisy DFU identity | Passed — one device, path `3-1.1.3`, serial `SEED1-DFU-SERIAL`, QSPI alternate, bootloader node at `0x03113000` |
| Preflight | Passed — declared bundle, target, `0x90040000`, 194,304 bytes, hash; no write |
| Write | Passed — one `dfu-util` download of 194,304 bytes to `0x90040000`, "File downloaded successfully"; not read back, by design |
| Boot 1 | Passed — `Variasynth Analog`, same serial and location, three `0xc5965783` frames |
| Boot 2 | Passed — same identity, three `0xc5965783` frames |
| Boot 3 | Passed — same identity, three `0xc5965783` frames |
| Stored state | Passed on boots 1 and 3 — Ready, revision 2, fingerprint `0x77c2ade6`, `persistent_performance=1`, zero rejected transfers |
| Idle | Passed on boots 1 and 3 — six complete reports each, zero active voices, `CC 100` 1, `CC 103` 1, every other field 0 |

One operator event, not a fault: before boot 2 the owner pressed `BOOT` after
`RESET`, which held the board in the bootloader's extended grace period for
more than 15 seconds. A plain `RESET` then started the application. Three
application boots were observed in total; the held bootloader session is not
counted as one.

The image installed on Seed 1 is therefore `482487a8…`, attested
`0xc5965783`. The record written by the previous image's journal was read
unchanged by this one.

## Phase B — load

Declared before any note is sent. Every run is preceded by confirming a quiet
bus with the owner, and `diagnostic_probe --backend analog` listens for the
whole run.

1. **Named worst case.**
   `midi_probe --device "Variasynth Analog" --musical-checkpoint load CONFIRM_SEND`:
   Glassine on all four Parts, eight voices, maximum stereo motion, and 120
   moving control groups. The last recorded hardware result for this fixture
   was 19% non-render, 57% complete-callback, and 37% render.
2. **Eight voices of each Machine in turn.** `CC 119` on all four Parts
   selects the Machine (Modaline 38, Stringline 90, Phasine 64, Glassine
   116), then `midi_probe --hold-seconds 15 --held-voices 8`. Stringline is
   the case the redesign record left owed: its host cost rose 43%.

**Pass, for every run:** `CC 103` and `CC 100` at or below 70 in every
complete report; `CC 106` does not move; `CC 99`, `CC 105`, `CC 107`, and
`CC 114` stay zero; no incomplete or backend-mismatched report; active voices
return to zero after cleanup.

**Fail:** any of those. A failure is recorded as measured and the run is not
repeated with a lighter workload.

These runs measure load. They are not a level, pitch, or listening result.

### Phase B observed

All five runs were sent in the declared order with no reset between them. The
worst-case fixture leaves level 102, centred pan, cutoff `CC 24` 80,
resonance `CC 25` 64, and contour `CC 26`/`CC 27` 64 on every Part and resets
stereo motion, so the four per-Machine runs measured eight voices **with the
output filter engaged on every voice**. They are not comparable with a figure
taken with the filter open.

Every run returned only complete reports, with no backend mismatch. In every
run `CC 99`, `CC 105`, `CC 106`, `CC 107`, `CC 114`, and `CC 104` stayed
zero, queue depth peaked at 11, and active voices returned to zero.

| Run | Render `CC 103` max | Callback `CC 100` peak | Callback while held | Non-render `CC 98` max | Gate |
|---|---:|---:|---:|---:|---|
| Named worst case | 53 | **72** | 56 | 24 | **Failed** — one report above 70 |
| Modaline × 8 | 30 | 58 | 30 | 28 | Passed |
| Stringline × 8 | 24 | 39 | 21 | 14 | Passed |
| Phasine × 8 | 26 | 39 | 27 | 12 | Passed |
| Glassine × 8 | 50 | 65 | 46 | 18 | Passed |

The callback peak in each run is the single one-second report in which the
eight notes started; in the worst case that report read 48 render and 72
callback. Glassine's render reading rose from 46 to 50 for the two reports
after the notes were released.

Active-voice counts during the fifteen-second hold, one report per second:

- Modaline: eight for five reports, then 6, 2, 0.
- Stringline: eight for two reports, then 0.
- Phasine: eight for one report, then two until release.
- Glassine: eight until release.

Whether the Stringline and Phasine counts are the intended decay of their
selection defaults or a fault is not established by these counters.

After these runs the owner played all four Parts from Bitwig on channels 1
to 4 and heard four identical sounds. That was the state the last run left:
Glassine selected on every Part. A plain `RESET` restored the stored
Performance, and the owner then reported four distinct sounds that "sound
good". That is an informal first impression, not the declared listening gate.

### Owner playing, passive

Not a declared fixture. While the owner played from Bitwig after that reset,
`diagnostic_probe` listened for 120 seconds and sent nothing. All 120 reports
were complete; notes sounded in 53 of them, with up to eight active voices.

| Field | Reading |
|---|---|
| Render `CC 103` max | 47 |
| Callback `CC 100` max | **81**; nine reports above 70 |
| Non-render `CC 98` max | 37 |
| Queue depth `CC 101` max | 29 |
| Service-limit hits `CC 107` | moved from 2 to 22 |
| Voice steals `CC 104` | moved from 91 to 99 |
| `CC 99`, `CC 105`, `CC 106`, `CC 114`, `CC 125` | unchanged at zero |

The workload is not known: the Bitwig project, its note density, and any
controller data it sent were not recorded. The readings show that ordinary
playing on this image exceeds the complete-callback limit, mostly through
work outside the timed render region, and that the callback reached its
bounded event-service limit twenty times. No deadline was missed.

### Controller, first Program update

Not a declared fixture. The owner then connected the Standalone controller.
Its window showed Part 1 holding the factory Patch Arc Bloom, "Part matches
device", and Ready at revision 3, fingerprint `0x8c83ebc2`. The state probe
had read revision 2, fingerprint `0x77c2ade6`, before the load runs. A second
controller instance, launched later from a fresh build of this source,
reported the same revision and fingerprint after its own discovery and query.

So the installed image accepted one Program update from the controller and
its authoritative Performance is no longer the factory one. That reading is
the controller's own; it was not repeated with the state probe, and it was
not followed by a reset.

## Inference

- The worst case exceeded the complete-callback gate by two points, in the
  report where eight Glassine notes started under maximum stereo motion. The
  timed render region never exceeded 70%.
- The last recorded hardware run of the same fixture, on the 2026-08-04
  image, read 19 non-render, 57 callback, and 37 render
  ([record](2026-08-04-seed1-state-publication-checkpoint.md)). Render is 16
  points higher here. That fixture was not run on the 2026-08-15 image, so
  this comparison spans more than this candidate's changes and does not
  attribute the rise to any one of them.

## Unresolved

- Whether the rise in Glassine render load comes from this candidate or was
  already present in the image it replaced.
- Whether the short Stringline and Phasine voice lifetimes are intended.
- Whether ordinary playing exceeded the limit on the image this one replaced.

A bundle of the replaced image has been rebuilt from the source recorded for
it and reproduces `32a9fb35…`, attested `0xe0720115`. Running the same five
fixtures on it is the comparison that would attribute the rise. It has not
been run.

## Decision

Pending. The candidate is installed and attested, and it is **not accepted**:
it failed a declared load gate.
