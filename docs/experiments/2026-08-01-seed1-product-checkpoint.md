# Seed 1 product checkpoint — 2026-08-01

**Status:** run; failed at the first default-level capture and restored the
rollback; the later causal recheck attributed that capture's clipping to MOTU
inputs 1 and 2 at `31 dB`, as detailed in the gate disposition below

## Question

Does the exact four-Machine product bundle install reproducibly on Seed 1
through the verified bundle path and pass the product lifecycle, load, fault,
audio, relative-level, and listener gates under synchronized captures, while
retaining an exact tested rollback to the installed predecessor?

This is the first real-device transaction through the content-addressed bundle
programmer and the first product-only Seed 1 acceptance run. It is not a new
DSP experiment. Firmware, fixtures, deployment tooling, capture tooling,
thresholds, and rollback are frozen before the board is inspected.

## Infrastructure stop rule

This is the final planned infrastructure gate before returning to instrument
work. The deployment boundary is frozen at `06de2b9`; the synchronized capture
boundary is frozen at `22aef566d9024b6ecdb8ca813e6e662012396cc6`.

- A pass closes the ordinary build/program/capture workflow. The next
  development slice must be synthesis, Machine-surface, or musical product
  work—not another general pipeline elaboration.
- A reproducible failure may reopen only the named failing boundary. It does
  not reopen boot placement, direct-flash deployment, or unrelated tooling.
- No source or tool is repaired during this hardware run. An objective failure
  is recorded and the rollback is restored. An operationally inconclusive
  capture may be repeated once unchanged as declared below; it is not averaged
  away or relabeled as a pass.

## Frozen identities

### Product application

| Field | Declared value |
| --- | --- |
| Bundle | `build/boot-bundles/293a1dfb6908ae32ee0ff4a7ff31aabb1907c2cdcb14215ad9e278ce183cb94c` |
| Application class / profile | `product` / `product` |
| Firmware source in manifest | `06de2b920f02a9285b5fa3d2d015bf4cfa4492e7` |
| Backend / clock / block | analog codec/SAI, 480 MHz, 48 kHz, 48 frames |
| Storage / execution | QSPI `0x90040000` / SRAM `0x24000000` (`BOOT_SRAM`) |
| BIN | 140,284 bytes, `293a1dfb6908ae32ee0ff4a7ff31aabb1907c2cdcb14215ad9e278ce183cb94c` |
| ELF | `cbc9f8e099d88f56748ed3b25813645ff3408dbf6af45abf55429a9bb08ed59c` |
| Normalized map | `e3a3a840190701359f16ed7752a8e90eba4c9111c9a3b1d85ecd7cfba1f0e3c2` |
| Entry | `0x24011095` |
| Attested region / CRC | 196,608 bytes / `0xae1f3125` |

The current analog build reproduced the same BIN, ELF, map, layout, and entry
after the capture-tool commit. The bundle verifier independently regenerated
the BIN from the ELF and reproduced its manifest hashes and CRC. Storage
integrity after programming is CRC attestation from the running application,
not QSPI readback.

### Exact rollback

| Field | Declared value |
| --- | --- |
| Bundle | `build/boot-bundles/be505da26a82b834634807b8c5caea025a97eec1c5ba62e13fd505ed892d6700` |
| Application class / profile | `recovery` / `legacy-two-structure` |
| Firmware source in manifest | `eccc98dd4e6c73f2983399c3c560192e2bcb0300` |
| Storage / execution | QSPI `0x90040000` / SRAM `0x24000000` (`BOOT_SRAM`) |
| BIN | 191,276 bytes, `be505da26a82b834634807b8c5caea025a97eec1c5ba62e13fd505ed892d6700` |
| ELF | `9c47f724d0df49492a396f6ca61c598254016021309f10f553819cda729cb153` |
| Bundle normalized map | `e5f097f7c95461a30692053f738ce897b0104252f6590c7e6ad45407ba82cbfd` |
| Attested region / CRC | 196,608 bytes / `0x230235d2` |

The rollback is the image last attested on Seed 1. Its source commit alone is
not a complete identity; the declared `legacy-two-structure` profile is
required. Two empty historical reconstructions and the bundle verifier agree
on the BIN, ELF, build metadata, and CRC.

### Host and tool qualification

- Operator/tool source: `22aef566d9024b6ecdb8ca813e6e662012396cc6`.
- libDaisy: `9498417add4a4c76bc10737d5e9f43750a4da639`.
- TinyUSB: `dae3f9a366bfcddbf9dcf1b48d7500286a849539`.
- Host: macOS 26.5.2 build 25F84.
- Compiler: project-local Arm GNU 15.2.Rel1; C++ compiler SHA-256
  `87163a5e5d1cb93b07aa05d49a6fe290529f897642c6dd6ce5225085a2301e6e`.
- `midi_probe`: `6960bf5330658b6d19b3f5824857cf18b2c7757b358ff1758a088e55a596ff80`.
- `diagnostic_probe`:
  `758a6e1add0042336aa9a34acb1a315d49376cc2405c9b7b11cc47302dcf8a68`.
- `coreaudio_capture`:
  `3404e254805caf8cd6f351a228a70147cec0731971af9d1efaccd80240643235`.
- captured-fixture runner:
  `04a69ba300171f5041bbd7e7df3aa054cf1cafc79c39bbc935153bdcc6adb0af`.
- Release and ASan/UBSan host suites: 12/12. Apple's sanitizer ran with its
  unsupported leak detector disabled; ASan and UBSan remained active. The
  readiness/capture failure matrix also passed ten consecutive repetitions.
- Direct USB firmware and analog `BOOT_SRAM` firmware build. The analog build
  retains the exact product identities above.
- Product and rollback bundle verifiers pass.

The hardware entry must additionally record the clean, pushed repository HEAD
used for the run. Generated builds and raw captures remain ignored.

## Declared entry state and physical boundary

The following is the last recorded state and must be re-derived rather than
assumed:

- Seed 1 normal product: `Variasynth Analog`, USB serial
  `SEED1-USB-SERIAL`;
- Seed 1 Daisy-bootloader DFU: path `3-1.1.3`, serial `SEED1-DFU-SERIAL`;
- Seed 1 installed image: exact rollback bundle above, expected CRC
  `0x230235d2`;
- Seed 2 protected normal witness: `Variasynth M2 Alpha`, USB serial
  `SEED2-USB-SERIAL`;
- Seed 2 remains on standalone alpha `4c2fe60b…0d2` and is never reset, sent
  MIDI, entered into DFU, or written in this experiment;
- analog audio remains wired only from Seed 1 to MOTU inputs 1/2; and
- the local Seed 1 AGND-to-DGND jumper remains removed.

Session IDs, USB locations, CoreMIDI occurrence numbers, CoreAudio device IDs,
and the exact MOTU name are volatile. Record them live before any write or MIDI
send. A ROM-DFU serial is not a board identity; the normal-mode Seed 2 witness
and USB path remain required.

Bitwig may be open only for unchanged audio monitoring. Immediately before any
agent-driven MIDI or DFU action, the user must confirm its transport is stopped
and no other sequencer is sending to `Variasynth Analog`. A boot-lifetime MIDI
queue high-water value is not evidence of current traffic.

## Synchronized capture contract

All active fixtures use `scripts/run-captured-midi-fixture.sh`. It starts the
analog diagnostic receiver and plain MOTU CoreAudio capture first, waits for
exclusive readiness markers from both live processes, and only then launches
the fixed `midi_probe` mode. A receiver refusal sends no MIDI. A receiver or
sender failure after launch terminates only the runner's children, attempts a
four-Part panic, retains the failed artifact directory, and returns failure.

Each run is written beneath
`artifacts/seed1-product-293a1dfb/<fixture>/` and must contain:

- unnormalized stereo Float32 `audio.wav`;
- `audio.wav.callbacks.csv`;
- `audio-summary.txt` with sample, callback, peak, RMS, DC, non-finite,
  exact-zero, over-0.92, and full-scale metrics;
- raw and summarized analog diagnostic logs;
- the MIDI transcript;
- source state, exact commands, and executable hashes in `run.txt`; and
- a verified `sha256.txt`.

The 0.92 audio count is in the external capture domain. The MOTU can rescale
the codec output, so this count is recorded and inspected but is not called an
exact firmware limiter-engagement counter.

An operationally inconclusive run—receiver startup failure, incomplete report,
or report phase that cannot settle a declared zero window—may be repeated once
with the exact same image, setup, arguments, routing, and gain under a new
`-retry1` run name. A behavioral, load, fault, clipping, or listener failure is
not eligible for this retry. A second operationally inconclusive result fails
the checkpoint and invokes rollback.

## Ordered live procedure

### 1. Passive entry and quiet-bus proof

1. Require a clean `main` synchronized with `origin/main`; record HEAD,
   submodules, host tool hashes, and both successful bundle verifications.
2. Record `dfu-util -l`, `system_profiler SPUSBDataType SPAudioDataType`, the
   CoreAudio input list, both normal USB identities, and CoreMIDI source and
   destination occurrences. Require no DFU device.
3. Confirm Bitwig transport and every other MIDI source are inactive.
4. Receive three matching Seed 1 frames for rollback CRC `0x230235d2` and take
   at least six complete passive analog diagnostic reports. Require zero
   active voices, zero incomplete/backend-mismatch reports, and no movement in
   `CC 99`, `105`, `106`, `107`, or `114`.

No panic is sent to manufacture the passive entry zero.

### 2. Product programming

Have the user enter only Seed 1 into the pinned Daisy bootloader's DFU grace
path. Seed 2 must remain normally enumerated as the witness. Re-derive the DFU
listing and require exactly one physical DFU device at path `3-1.1.3`, serial
`SEED1-DFU-SERIAL`, with the QSPI alternate containing `0x90040000`.

First run the exact no-write preflight:

```sh
VARIASYNTH_DFU_PREFLIGHT_ONLY=YES make program-boot-bundle \
  BOOT_BUNDLE=build/boot-bundles/293a1dfb6908ae32ee0ff4a7ff31aabb1907c2cdcb14215ad9e278ce183cb94c \
  APPLICATION_SHA256=293a1dfb6908ae32ee0ff4a7ff31aabb1907c2cdcb14215ad9e278ce183cb94c \
  SEED_DFU_PATH=3-1.1.3 SEED_DFU_SERIAL=SEED1-DFU-SERIAL \
  PROTECTED_SEED_USB_SERIAL=SEED2-USB-SERIAL \
  CONFIRM_BOOT_APPLICATION=YES
```

Only if every printed field matches this record, run the identical target
without `VARIASYNTH_DFU_PREFLIGHT_ONLY=YES`. It may write the bundle BIN once
at QSPI `0x90040000`; it must not write internal flash or use the broken Daisy
QSPI-upload path as readback.

### 3. Cold-start identity

After the user resets Seed 1 to normal mode:

1. re-derive normal USB and CoreMIDI identity;
2. require three consecutive `0xae1f3125` attestation frames;
3. repeat for three independent plain-reset boots, re-deriving volatile
   identity after every boot;
4. run a negative control expecting rollback CRC `0x230235d2` and require it
   to refuse while observing only the product CRC; and
5. take a fresh passive idle diagnostic capture before sending MIDI.

The third boot is the default-state start for the level fixtures. No parameter
CC may be sent before those four level runs.

### 4. Default eight-voice level and listener runs

For each Machine, select its representative value on all four Parts using four
explicit CC 119 commands, then run the captured eight-voice hold. The fixed
order and values are Modaline `38`, Stringline `90`, Phasine `64`, and Glassine
`116`. These values are compile-time asserted and covered by
`midi_probe --self-test`.

Selection template:

```sh
for part in 1 2 3 4; do
  build/host/midi_probe --device "Variasynth Analog" \
    --device-occurrence <live-midi-occurrence> --cc "${part}" 119 <value>
done
```

Captured hold template:

```sh
scripts/run-captured-midi-fixture.sh \
  --run seed1-product-293a1dfb/<machine>-level8 \
  --midi-device "Variasynth Analog" \
  --midi-occurrence <live-midi-occurrence> \
  --diagnostic-device "Variasynth Analog" \
  --diagnostic-occurrence <live-diagnostic-occurrence> \
  --audio-device "<live-plain-MOTU-name>" \
  --capture-seconds 14 --minimum-reports 10 \
  CONFIRM_CAPTURED_MIDI -- --hold-seconds 8 --held-voices 8
```

Interface gain, analog wiring, monitoring gain, and capture route remain fixed
across all four. The listener identifies any materially quiet/loud Machine,
loss of low end or bandwidth, clipping/flattening, stuck tone, objectionable
transition, or new USB-correlated interference. No one-voice result is
accepted as a substitute.

### 5. Product lifecycle and stress runs

Use the same runner template and live device fields with these frozen suffixes
and MIDI arguments:

| Run suffix | Capture seconds | Minimum reports | Exact `midi_probe` arguments |
| --- | ---: | ---: | --- |
| `noteoff` | 26 | 20 | `--catalog-lifecycle noteoff CONFIRM_SEND` |
| `product-rapid` | 18 | 13 | `--catalog-lifecycle product-rapid CONFIRM_SEND` |
| `product-isolated` | 80 | 70 | `--catalog-lifecycle product-isolated CONFIRM_SEND` |
| `pending` | 10 | 6 | `--catalog-lifecycle pending CONFIRM_SEND` |
| `churn` | 12 | 8 | `--catalog-lifecycle churn CONFIRM_SEND` |

`product-rapid` is the 13.4-second stress fixture. It is not used for exact
counter semantics because its 250 ms cleanup deliberately permits overlap.
`product-isolated` is the 74.4-second semantic fixture. Every one of its 16
four-second cleanup windows must contain at least two consecutive complete
reports with zero active voices. With no compatible product retarget path, the
isolated start/end deltas modulo 128 must be exactly `+16` steals, `+16`
incompatible replacements, and `+0` compatible retargets.

The note-off run must independently show Phasine and Glassine release without
panic credit in their named windows. Its repeated-Glassine section must show
the two same-note instances respond one at a time to the two ordinary
note-offs and reach zero before the fixture's final cleanup. Modaline and
Stringline follow their declared natural-tail policy and remain finite; the
named cleanup may stop them.

### 6. Live Phasine and broad next-note controls

Before broad control mutation, select Phasine value `64` on all four Parts
with the same four-command setup. Then run:

| Run suffix | Capture seconds | Minimum reports | Exact `midi_probe` arguments |
| --- | ---: | ---: | --- |
| `phasine-live-cc16` | 22 | 17 | `--burst-seconds 15 --burst-kind cc16` |
| `catalog-broad-cc17-23` | 68 | 60 | `--soak-seconds 60` |

The Phasine burst sends 40 high-cost events every 100 ms. Its declared safe
behavior is bounded deferral: `CC 122` reaches but never exceeds 16, `CC 107`
advances whenever a remainder is queued, queue high-water does not exceed 40,
the remainder drains before the next group, and no overflow, resync, deadline,
or over-70 counter advances. The audible live trajectory must be continuous
and musically intact.

The broad soak selects Modaline, Stringline, Phasine, and Glassine across Parts
1–4, starts eight voices, and stages CC 17–23 on every Part at 280 events per
second. Unlike the deliberate high-cost burst, it must not advance `CC 107`;
it must return to zero after cleanup.

### 7. Final state and disposition

After the last active run, take a fresh receive-only analog diagnostic capture.
Require at least three consecutive zero-active reports, exact product
attestation, both normal USB identities, and no DFU device. Do not infer zero
from a panic alone.

If every gate passes, leave the product bundle installed. If any objective or
listener gate fails, or the one permitted unchanged retry remains
inconclusive, restore the rollback immediately under the procedure below.

## Predeclared gates

| Gate | Pass rule |
| --- | --- |
| Repository and tools | Clean pushed HEAD; tool hashes above; Release and ASan/UBSan suites 12/12; both bundle verifiers pass |
| Entry | Exactly the two normal boards; Seed 1 rollback CRC `0x230235d2`; passive zero voices; Seed 2 normal and untouched |
| Product target | Exactly one Seed 1 Daisy-DFU path/serial, Seed 2 witness, product class/profile, `BOOT_SRAM`, exact 140,284-byte hash |
| Product storage identity | Three boots × three frames of exactly `0xae1f3125`; rollback-CRC control refuses |
| Diagnostic completeness | Every credited run meets its minimum count with zero incomplete and zero backend-mismatch reports |
| Four-Machine level | Eight-voice audio from every Machine; largest-to-smallest stereo peak ratio no greater than 12 dB; no material listener level or bandwidth defect |
| Ordinary gated note-off | Phasine and Glassine return to zero before per-case cleanup; repeated Glassine releases one matching instance per ordinary note-off and reaches zero before final cleanup |
| Natural tails | Modaline and Stringline remain finite and obey no-gate/named-cleanup behavior |
| Rapid stress | All 16 product pairs run, final zero, finite/unclipped audio, and both load gates pass; no exact replacement delta is inferred |
| Isolated semantics | All 16 pairs run; every cleanup has two consecutive zero reports; `CC 104 +16`, `CC 109 +16`, `CC 108 +0` modulo 128 |
| Pending and churn | Both bundled pending cancellations and all 128 churn pairs complete; no stuck/pending voice or unexpected counter/fault behavior; final zero |
| Render | `CC 103 <= 70` in every report and `CC 106` unchanged |
| Complete callback | `CC 100 <= 70` in every report; `CC 98` recorded separately |
| Analog integrity | `CC 99`, `CC 105`, and `CC 114` unchanged; no reset, disconnect, or fast fault LED |
| Event service | `CC 107` unchanged except deliberate Phasine burst; broad soak unchanged; burst reaches exactly 16 maximum applied events, drains its <=40 queue, and causes no fault |
| Audio transport | Zero non-finite and full-scale samples, sample-time gaps, null callbacks, dropped frames, and dropped records; `abs(DC mean) <= 0.01` per channel |
| Audio/listener | No objectionable click, flattening, stuck tone, missing low end, materially wrong level, new interference regression, or unexplained event-correlated artifact |
| Final state | Three receive-only zero-active reports, exact resting attestation, both boards normal, no DFU target |

Sample-step maxima and samples above capture-domain 0.92 are recorded and
aligned to named MIDI events; neither is treated as a universal audible-click
or exact limiter threshold. Cumulative counters are compared from initial to
final values, with modulo-128 arithmetic only where the declared delta is
bounded below one wrap.

## Exact rollback and ultimate recovery

If Seed 1 still reaches the Daisy bootloader, enter only Seed 1 into Daisy DFU
and run the rollback preflight with:

```sh
VARIASYNTH_DFU_PREFLIGHT_ONLY=YES make program-boot-bundle \
  BOOT_BUNDLE=build/boot-bundles/be505da26a82b834634807b8c5caea025a97eec1c5ba62e13fd505ed892d6700 \
  APPLICATION_SHA256=be505da26a82b834634807b8c5caea025a97eec1c5ba62e13fd505ed892d6700 \
  SEED_DFU_PATH=3-1.1.3 SEED_DFU_SERIAL=SEED1-DFU-SERIAL \
  PROTECTED_SEED_USB_SERIAL=SEED2-USB-SERIAL \
  CONFIRM_BOOT_APPLICATION=YES
```

Require recovery class, `legacy-two-structure` profile, `BOOT_SRAM`, exact
hash, expected CRC `0x230235d2`, one Seed 1 DFU target, and the Seed 2 witness.
Then run the identical target without preflight-only, reset Seed 1, require
three consecutive rollback CRC frames, require a product-CRC negative control
to refuse, and take three receive-only zero-active reports.

If Seed 1 cannot reach Daisy DFU, use immutable STM32 ROM DFU at the re-derived
Seed 1 USB path to reinstall the pinned Daisy bootloader with the guarded
`program-daisy-bootloader` target and the Seed 2 normal witness. Then enter
Daisy DFU and program the same verified rollback bundle above. The application
is never recovered by direct-flashing an analog image into internal flash.

Stop after one exact recovery. Do not use speculative erases, repeat writes,
the rejected `BOOT_QSPI` layout, a mutable canonical build file, or the old
Daisy QSPI-upload command.

## Disposition rules

**Pass:** every row passes. Seed 1 remains on product CRC `0xae1f3125`, the
ordinary infrastructure workflow is closed, and development returns to the
instrument.

**Fail:** any identity, behavior, load, fault, audio, or listener row fails.
Restore and attest the exact rollback, record the narrow failing boundary, and
stop without an in-session repair.

**Inconclusive:** only an operational capture/phase problem prevents a gate
from being judged. Repeat that exact run once as declared. If it remains
inconclusive, restore the rollback and close the checkpoint inconclusive.

## Gate disposition

The checkpoint **failed at the first default-level fixture and was rolled
back exactly as declared**. Entry, programming, and storage identity had
already passed:

- Seed 1 entered from rollback CRC `0x230235d2` with passive zero voices and
  no fault movement.
- Product bundle `293a1dfb…3cb94c` was written only to Seed 1 through the
  guarded `BOOT_SRAM` path.
- Three independent boots, sessions `8403726109817`, `8404647953364`, and
  `8405238117453`, each produced three frames of CRC `0xae1f3125`; the
  rollback-CRC negative control refused.
- Seed 2 remained normal and untouched.

The first fixed-order level run selected Modaline on all four Parts and wrote
`artifacts/seed1-product-293a1dfb/modaline-level8/`. It produced 14 complete
matched reports, reached eight voices, and measured 22% render, 41% complete
callback, and 22% complementary non-render load with no fault-counter
movement. The WAV transport was otherwise complete and finite, but both
channels reached exactly `1.0`: 656/653 full-scale samples and 1,552/1,541
samples above `0.92`, with peaks `1.0`/`1.0` and RMS approximately
`0.0755`. This was an objective no-retry failure. On playback of the exact WAV,
the listener confirmed definite clipping and noted that it had been audible
before this run as well.

No remaining Machine or lifecycle fixture was run. Seed 1 was immediately
restored with rollback bundle `be505da2…d6700`, restarted as session
`8411473335730`, produced three matching `0x230235d2` frames, refused the
product-CRC negative control, and returned eight passive reports with zero
voices and no faults. A later plain reset was also attested and diagnosed
cleanly at session `8456318251354`. Seed 2 remained at unchanged session
`7452198983988`.

The later two-point transfer experiments located an undeclared external cause:
MOTU inputs 1 and 2 were at `31 dB`. Returning both to `0 dB` restored the
historical transfer by `31.14`–`31.15 dB`. That explains the ADC clipping and
clears both Seeds of the instability hypothesis, but it does not retroactively
credit this failed checkpoint or its three unrun Machine rows. The product
image remains unaccepted; a separately declared level-correction checkpoint
must start from clean identities and the restored `0 dB` interface baseline.

| Gate | Result |
| --- | --- |
| Repository and tools | **Passed** — clean pushed `8a3025b`; Release and ASan/UBSan 12/12; both bundles verified |
| Entry | **Passed** |
| Product target | **Passed** |
| Product storage identity | **Passed** |
| Diagnostic completeness | **Passed for every credited capture** |
| Four-Machine level | **Failed at Modaline; remaining three not run** |
| Ordinary gated note-off | **Not run** |
| Natural tails | **Not run** |
| Rapid stress | **Not run** |
| Isolated semantics | **Not run** |
| Pending and churn | **Not run** |
| Render | **Passed in the credited run** — 22% maximum |
| Complete callback | **Passed in the credited run** — 41% maximum |
| Analog integrity | **Passed in the credited run and rollback proof** |
| Event service | **Passed in the credited run** — no CC 107 movement |
| Audio transport | **Failed** — 656/653 full-scale samples |
| Audio/listener | **Failed** — definite clipping confirmed |
| Final state | **Rollback passed** — exact recovery image, passive zero, both boards normal |
