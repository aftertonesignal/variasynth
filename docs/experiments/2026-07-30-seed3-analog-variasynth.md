# Seed3 analog Variasynth bring-up — 2026-07-30

## Question

Does the first codec-clocked Variasynth backend remain silent without MIDI,
enumerate as a MIDI-only USB device, and render the existing four-Part
PhaseFold engine through the Seed3 analog outputs without violating its
bounded callback and event-handoff contracts?

This experiment decides whether the separate analog backend is suitable for
continued analog-chain measurement. It does not accept the 30% render-headroom
gate, simultaneous USB and analog audio, production analog quality, or the
finished instrument architecture.

## Predeclared fixture

### Source and built image

- Source base:
  `5f75e6c4d44d57e424f1f20effd970bb77d3a04a`
- Worktree: dirty with the documented analog-backend implementation and
  checkpoint documentation; no commit identity is assigned to the image
- libDaisy: `9498417add4a4c76bc10737d5e9f43750a4da639`
  (`v8.1.0`)
- TinyUSB: `dae3f9a366bfcddbf9dcf1b48d7500286a849539`
  (`0.21.0`)
- Toolchain: Arm GNU `15.2.Rel1`, compiler `15.2.1 20251203`
- Build command: `make firmware-analog`
- Profile: internal flash, default 400 MHz clock, 48 kHz, 48-frame callback,
  `VARIASYNTH_FIRMWARE_MODE=analog`,
  `VARIASYNTH_ANALOG_FIXTURE=engine`
- Built image: `build/firmware-analog/variasynth_seed3.bin`
- Image size: 126,460 bytes, 96.48% of the 128 KiB link region
- SRAM link report: 28,008 bytes primary SRAM, 16 KiB RAM_D2, and 12 bytes
  backup SRAM
- Built-image SHA-256:
  `3ac9b3415a8a5f53de61d4ce9580d0a51c78e170f5eb0caffb00758ec1ad1768`
- Device state at predeclaration: exactly one Seed3 in ROM DFU at USB path
  `3-1.1.3`, serial `200364500000`; image built but unflashed

The unchanged USB reference still builds byte-for-byte as
`e7e097946744a29a3c86094eec3d5d55f9cf8053c86b5e569726f71638e69d9c`.

### Implemented execution contract

- Seed3 codec/SAI DMA supplies the sole 48 kHz render cadence.
- The audio callback is the only writer of live `Engine` state after startup.
- TinyUSB runs in the main loop and exposes MIDI only, with prototype PID
  `0x4019`; UAC2 is compiled out.
- MIDI channels 1–4 become Parts 1–4 through a fixed-capacity 128-event SPSC
  queue.
- The callback applies at most 16 events per 48-frame block.
- The main loop drains at most 16 USB MIDI packets per service pass.
- Queue overflow requests a bounded four-Part note-off resynchronization
  instead of accepting a partial or unknown event history.
- Diagnostics return through a separate fixed-capacity snapshot queue.
- USB interrupt priority 4 is below the libDaisy SAI DMA priority 0.
- The callback performs no USB calls, allocation, logging, locks, blocking
  I/O, parsing, or unbounded loop.

### Hardware and host routing

- Same spare Seed3, breadboard, AGND-to-DGND bond, screw-terminal TRS adapter,
  and Hosa dual-TS breakout accepted by the analog reference experiment
- Seed3 powered through its single USB-C connection, which also carries MIDI
- physical pins 18/19/20 provide left/right/AGND; physical pin 20 is bonded
  externally to physical pin 40/DGND
- MOTU 828 front quarter-inch inputs 1 and 2, gain 0 dB, phantom power off,
  pad unavailable and off
- macOS 26.5.2 on Apple M4 Mac mini; MOTU and project at 48 kHz
- Bitwig uses the plain `828` audio device and monitors
  `Mic/Line/Inst In 1/2`; no Aggregate Device
- Expected USB identities after reset: product `Variasynth Analog`, MIDI
  endpoint `Variasynth Analog MIDI`, and no CoreAudio Seed output endpoint

### Sequence

1. Verify the identified DFU target immediately before flashing.
2. Flash only through `make flash-internal
   FLASH_IMAGE=build/firmware-analog/variasynth_seed3.bin` and require exact
   readback.
3. Reset without holding `BOOT`.
4. Verify MIDI-only USB enumeration and absence of Seed USB audio.
5. With no MIDI traffic, capture at least ten seconds from MOTU inputs 1 and 2.
6. Send controlled notes to Parts 1–4, then four-Part panic and verify return
   to idle.
7. Replay the existing two-track Bitwig fixture on MIDI channels 1 and 2,
   first below saturation and then at all eight slots.
8. Capture the exact active interval and collect the complete channel-16
   diagnostic report.

Planned raw artifacts:

- `artifacts/seed3-analog-variasynth-idle-3ac9b341.wav`
- `artifacts/seed3-analog-variasynth-phasefold-3ac9b341.wav`
- matching `.callbacks.csv` sidecars
- a MIDI-probe or Bitwig diagnostic log identified with the same image hash

## Metrics and gates

| Condition | Pass condition | Disposition |
| --- | --- | --- |
| Host regressions | Release tests, ASan/UBSan tests, and DSP probe complete without process failure | Passed |
| USB reference preservation | Default USB image retains its accepted SHA-256 | Passed |
| Analog build | Image, link use, and SHA-256 recorded | Passed |
| DFU identity | Exactly one internal-flash alternate at `0x08000000` immediately before flash | Passed |
| Flash verification | Programmed byte range matches `3ac9b341…1768` exactly | Passed |
| USB identity | MIDI source/destination enumerate under the analog identity; no UAC2 endpoint | Passed |
| Idle behavior | No intentional tone, finite unclipped capture, no timeline gap, and no audible continuous output without MIDI | Failed |
| Part routing | MIDI channels 1–4 independently produce Parts 1–4 | Inconclusive |
| Note lifecycle | Note-off and four-Part panic return the output and active-voice count to idle | Inconclusive |
| Event handoff | No queue overflow, service-limit hit, or resynchronization in the named fixture | Passed |
| Callback integrity | No unexpected block and no callback deadline miss in the named fixture | Inconclusive |
| Exact Bitwig fixture | No listener-reported burst, crackle, or intermittent loss in the captured interval | Inconclusive |
| Render headroom | Eight-slot maximum render load is at most 70% | Failed |

The idle capture should contain no 220 Hz reference residue. Captured RMS,
DC, and spectral components will be reported as measurements rather than
treated as a production noise-floor claim. Any audible continuous signal
before MIDI, wrong channel mapping, USB audio endpoint, non-finite output,
verified callback miss, or reproducible burst fails this candidate.

Failure of the existing eight-slot 30% headroom gate does not by itself imply
an analog transport defect; it preserves the already-open compute blocker and
prevents acceptance as the production render profile.

## Results

Immediately before flash, `dfu-util` found one STM32 device at path
`3-1.1.3`, serial `200364500000`, with the expected internal-flash alternate
0 at `0x08000000` and that same device's option-byte alternate. The guarded
flash path wrote 126,460 bytes and read back the exact programmed range. Its
SHA-256 matched the built candidate:

`3ac9b3415a8a5f53de61d4ce9580d0a51c78e170f5eb0caffb00758ec1ad1768`

After reset, macOS enumerated USB product `Variasynth Analog`, serial
`SEED1-USB-SERIAL`, VID:PID `cafe:4019`. The user selected its MIDI
target in Bitwig and reported that the routed pattern generated analog sound.
No Variasynth analog-device entry appeared in the CoreAudio input-device list,
as intended for the MIDI-only build.

A preliminary 29.994667-second direct MOTU capture was preserved:

- WAV:
  `artifacts/seed3-analog-variasynth-phasefold-3ac9b341.wav`
- WAV SHA-256:
  `6203d97c1b306801c1f42ba2c8f5270e1475557bd5391d442571390d5092daee`
- callback sidecar:
  `artifacts/seed3-analog-variasynth-phasefold-3ac9b341.wav.callbacks.csv`
- sidecar SHA-256:
  `c00e5a3267e03eb9a8c54d04799a5d2acab0e0490ff96e42439de65fd3d50dd1`
- 1,439,744 frames in 2,812 callbacks, all 512 frames
- zero sample-time gap, null callback, or capture-overflow frame
- peak: -16.595 dBFS left and -25.285 dBFS right
- RMS: -31.657 dBFS left and -40.342 dBFS right
- maximum within-callback delta: 0.015702 left and 0.005781 right
- maximum callback-boundary delta: 0.007946 left and 0.002924 right
- zero callback-boundary delta above 0.02
- zero NaN, infinity, denormal, or clipped sample

The measured left-over-right RMS difference is 8.685 dB. The default Part 1
pan is `-0.55`; its equal-power gains mathematically predict an 8.661 dB
left-over-right difference. The remaining 0.024 dB is smaller than the
0.045 dB channel mismatch measured with the equal-stereo reference. The
observation is therefore evidence of the intentional Part preset pan, not an
analog-channel gain defect. Centered CC 10 and mirrored Part tests remain to
be run.

The user then ran a sixteenth-note arpeggio and reported that the sound was
“great to the human ear,” responsive, and free of perceived audio, MIDI, or
latency problems. A second requested capture began only after the musical
output had gone idle, so it is retained as a post-pattern idle control rather
than mislabeled as arpeggio evidence:

- WAV:
  `artifacts/seed3-analog-variasynth-16th-arp-3ac9b341.wav`
- WAV SHA-256:
  `a5b18752cdb950840487945f13e68ca2c7ecac51fa27686f10188624cc2ded2d`
- callback sidecar SHA-256:
  `f5d78f646219232308c0503550d283738b74948469abd33443489867258f18e6`
- 1,439,744 frames over 29.994667 seconds
- RMS: -76.982 dBFS left and -75.979 dBFS right
- peak: -60.514 dBFS left and -59.664 dBFS right
- zero sample-time gap, null callback, capture overflow, clipping, non-finite
  sample, or callback-boundary delta above 0.02

This initially appeared to pass the no-continuous-tone question, but the user
then identified the captured idle as audible “machine” interference typical
of an unisolated USB/analog ground path. The idle gate is therefore failed,
not passed.

A second 30.005333-second capture preserved the audible idle symptom:

- WAV:
  `artifacts/seed3-analog-variasynth-audible-idle-3ac9b341.wav`
- WAV SHA-256:
  `7659221c528c37dea562d50f1c3b3e15393a7a10360c5a56b09aa091814b3a74`
- callback sidecar SHA-256:
  `51c080b5e9a4b44e5bca9138e36b931c9f3fabdcca0906ae8d23fe0cc9de4537`
- RMS: -76.947 dBFS left and -75.943 dBFS right
- peak: -60.369 dBFS left and -59.377 dBFS right
- zero sample-time gap, null callback, capture overflow, clipping, non-finite
  sample, or callback-boundary delta above 0.02
- dominant stationary spectral lines at approximately 1.000 kHz and every
  integer-kilohertz harmonic through at least 13 kHz
- additional stationary lines near 60 Hz and 180 Hz

A 262,144-sample Hann-window FFT measured the 1.000 kHz component at
approximately -85.56 dBFS left and -84.59 dBFS right. The repeated
kilohertz comb is consistent with coupling from a one-millisecond digital
cadence such as USB full-speed frames or the 48-frame SAI/DMA schedule; the
current capture does not distinguish those two clocks. It is absent at this
level from the prior DFU idle control. Since the engine had zero active voices
and writes digital zero at idle, the evidence points outside PhaseFold.

At symptom capture time the Seed and MOTU were both connected through a
CalDigit TS4 topology, with the USB cable carrying Seed power, ground, and
MIDI while the unbalanced analog cables completed another ground path. The
next one-variable control is to move only the Seed to a direct Mac mini
USB-C port, keep the same cable, firmware, analog wiring, MOTU path, gain, and
idle condition, and repeat the capture. A high-quality hub can still
participate in a system-level ground-current path; this is not a conclusion
that the TS4 is defective.

The direct-Mac control did not improve the symptom. `ioreg` confirmed the Seed
at a direct 12 Mbit/s Mac USB path before capture. The resulting artifact is:

- WAV:
  `artifacts/seed3-analog-variasynth-audible-idle-direct-mac-3ac9b341.wav`
- WAV SHA-256:
  `7864f79a83bcdc0f59874746695b30a3b3e9f7232e7a0d5a37a7e44ffc28afe6`
- callback sidecar SHA-256:
  `aa2298c82fcff39d8789217450e5a53d4e2f5b3257db9553cc185fe1c926fc32`
- RMS: -75.956 dBFS left and -74.962 dBFS right
- peak: -58.483 dBFS left and -57.090 dBFS right
- 1.000 kHz component: approximately -85.42 dBFS left and -84.46 dBFS
  right
- the same integer-kilohertz comb, 60 Hz component, and finite continuous
  capture as the TS4 condition

Moving from the TS4 to the direct Mac path changed the 1 kHz line by only
0.14 dB and made total RMS approximately 0.99 dB higher on each channel.
The listener still heard the interference. This rules strongly against the
TS4 as the primary cause and leaves shared USB ground/power, USB frame
traffic, the one-millisecond SAI/DMA cadence, codec coupling, and breadboard
ground/output construction as live alternatives.

The next discriminating control is temporary, not a product proposal: power
the same image from an isolated battery or standalone USB supply with no host
data connection, leaving the analog chain unchanged. If the comb disappears,
the host USB ground/data path is causal; if it remains, the SAI/codec/carrier
path becomes stronger. A separate no-USB firmware fixture powered by the same
Mac can then distinguish bus traffic from shared power/ground. Product
options such as galvanically isolated full-speed USB and properly balanced
line outputs remain decisions for measured carrier design; neither requires
giving up MIDI, preset transfer, or firmware updates.

A subsequent passive channel-16 diagnostic read returned complete reports.
The stable values were:

- `CC 99 = 0`: no callback deadline miss;
- `CC 100 = 2` and `CC 103 = 2`: approximately 2% callback/render load while
  idle;
- `CC 101 = 9`: maximum MIDI event queue depth 9 of 128;
- `CC 102 = 0`: no active voice after the pattern;
- `CC 105 = 0`: no MIDI event queue overflow;
- `CC 107 = 0`: no event service-limit hit;
- `CC 114 = 0`: no overflow resynchronization; and
- `CC 106 = 50`: 50 render blocks since boot exceeded the 70% threshold.

The zero deadline, overflow, service-limit, and resynchronization counters
support the observed responsiveness. The nonzero over-70 count means the
known render-headroom gate remains failed even though no audible defect was
reported. Because the unexpected-block LED state was not recorded and the
four-Part panic was not explicitly sent, those broader gates remain
inconclusive.

## Centered-pan control predeclaration

### Question

With one unchanged Part 1 voice and `CC 10 = 64`, do the two analog channels
match the equal-power pan law and the previously measured equal-stereo
hardware reference closely enough to rule out an independent channel-gain
fault?

### Fixture and gate

- same read-back-verified `3ac9b341…1768` analog-MIDI image, 400 MHz profile,
  48 kHz codec rate, and 48-frame callback
- same breadboard, output wiring, Hosa breakout, MOTU inputs 1 and 2, 0 dB
  gain, phantom off, and plain 828 CoreAudio device
- Seed host-connected through the CalDigit TS4; the known idle interference
  remains present but is more than 45 dB below the expected active signal
- no Bitwig MIDI playback during the controlled fixture
- send `CC 10 = 64` to Part 1, then hold one Part 1 note for 30 seconds with:

```sh
build/host/midi_probe --device "Variasynth Analog" --cc 1 10 64
build/host/midi_probe \
  --device "Variasynth Analog" \
  --hold-seconds 30 \
  --held-voices 1
```

- capture 40 seconds from the MOTU so the file includes pre-note idle, the
  sustained interval, note release, and post-note idle
- planned artifact:
  `artifacts/seed3-analog-variasynth-center-pan-hold-3ac9b341.wav`

Seven-bit MIDI has no exact center value. `CC 10 = 64` maps to
`pan = 1/127`, predicting 0.107 dB more signal on the right before analog
channel mismatch. The prior equal-stereo reference measured 0.045 dB more
signal on the left, so the combined point prediction is approximately
0.062 dB right-over-left.

The channel-gain control passes if the stable held interval is finite,
unclipped, and continuous; its measured right-over-left RMS is within
0.25 dB of that prediction; and release returns to the documented
host-connected idle range. A larger stable mismatch fails this control and
must be separated into digital, codec-output, cable, and MOTU-input stages
before further pan judgments.

### Centered-pan result

Artifact:
`artifacts/seed3-analog-variasynth-center-pan-hold-3ac9b341.wav`

- WAV SHA-256:
  `df73574d28086b827465dbddd9ed658a02026b6ed48982720a7217ff3d9e1a21`
- callback sidecar SHA-256:
  `1da2b516f194b1102cc66e8f7fb74f6f1bf0f821ef6fe5083730df04cf1bc1d2`
- exactly 40.000000 seconds and 1,920,000 finite stereo frames
- 3,750 callbacks, all exactly 512 CoreAudio frames
- zero sample-time gap, null callback, capture overflow, clipping, or
  non-finite sample
- stable held interval from 5–28 seconds:
  - RMS -17.798 dBFS left and -16.588 dBFS right
  - peak -15.057 dBFS left and -13.849 dBFS right
  - right-over-left RMS difference 1.2099 dB
- the two active channels correlate at `0.99999979`; a least-squares right
  gain of `1.149462` leaves a residual 63.80 dB below right-channel RMS
- stable pre/post idle returned to approximately -76/-75 dBFS RMS, matching
  the documented host-connected interference condition
- the same approximately 1.21 dB right bias was independently present in the
  centered standalone battery capture

**Failed.** The observed difference is 1.148 dB beyond the predeclared
combined point prediction and is too stable to classify as musical variation.
A new host regression renders the same Part 1 note after `CC 10 = 64` and
passes the mathematical equal-power ratio within 0.01 dB. The discrepancy is
therefore downstream of the host-tested engine calculation, although this
capture alone cannot choose among codec output, level-dependent analog
behavior, cable/contact state, or MOTU input trim.

## Equal-stereo path recheck predeclaration

### Question

Does the present physical path preserve two sample-identical firmware
channels, as it did during the initial analog reference, or does the
approximately 1.21 dB right-channel excess remain without synthesis or pan
processing?

### Fixture and gate

- rebuild the same analog backend with
  `VARIASYNTH_ANALOG_FIXTURE=stereo`
- emit the same bounded 1 kHz sample table to left and right, bypassing the
  engine while retaining the same codec callback and channel-copy code
- identify and read back the exact fixture image before capture
- keep the breadboard, cable, MOTU inputs, trims, phantom state, hub, and
  CoreAudio route unchanged
- capture at least ten seconds from MOTU inputs 1 and 2
- record RMS, peak, channel correlation, least-squares gain, residual, and
  transport integrity

The path passes if right-over-left RMS magnitude is within 0.10 dB and no
transport or numeric fault occurs, consistent with the prior 0.045 dB
equal-stereo reference. A stable difference above 0.50 dB fails the current
physical path and makes input-trim and channel-swap controls mandatory before
changing Variasynth pan behavior.

### Equal-stereo result

The 118,484-byte fixture was flashed through the guarded path and its
programmed range matched:

`641a175d65eec91e50323a83d7e6968f66d4d2dc4b000a0c25fcdffd36f33bfb`

Artifact:
`artifacts/seed3-analog-equal-stereo-641a175d.wav`

- WAV SHA-256:
  `0ee661efc769ac6a58a9904390f160724a2245b93ccc97ad1bd4c71dbe40505e`
- callback sidecar SHA-256:
  `e3ee7fef001f4cb96567f2011a91a2bfaadd50cfbc93180450b326905ca72d2a`
- 14.997333 seconds and 719,872 finite stereo frames
- 1,406 callbacks, all exactly 512 CoreAudio frames
- zero sample-time gap, null callback, capture overflow, clipping, or
  non-finite sample
- frequency 1,000.271 Hz on both channels; the Seed codec and MOTU capture
  clocks are independent
- RMS -7.365 dBFS left and -6.262 dBFS right
- peak -4.350 dBFS left and -3.248 dBFS right
- right-over-left RMS difference 1.10282 dB
- channel correlation `0.9999999898`
- least-squares right gain `1.135380`, with residual 76.89 dB below
  right-channel RMS

**Failed as configured, cause identified.** CueMix 5 showed input 1 at
31 dB gain and input 2 at 32 dB gain. That one-decibel trim difference
accounts for nearly all of the measured 1.10282 dB path mismatch; the
remaining right-channel excess is 0.10282 dB.

The centered MIDI result now closes mathematically:

- present physical path: 1.10282 dB right-over-left;
- `CC 10 = 64` equal-power prediction: 0.10743 dB right-over-left;
- combined prediction: 1.21025 dB right-over-left; and
- measured centered hold: 1.20989 dB right-over-left.

The prediction and measurement differ by only 0.00036 dB. The apparent
center-pan fault is fully explained by the currently implemented seven-bit
CC mapping plus mismatched MOTU input trim. No Seed codec correction or
Variasynth channel compensation is warranted. Whether MIDI pan value 64
should be special-cased to exact center remains a separate control-semantics
decision. Equalize the MOTU trims, repeat the sample-identical fixture, and
only then restore the engine image.

### Matched-trim confirmation

The user set both MOTU input trims to the lower displayed value, 31 dB, while
the exact same read-back-verified fixture continued running.

Artifact:
`artifacts/seed3-analog-equal-stereo-matched-trim-641a175d.wav`

- WAV SHA-256:
  `61240beead5ee4b8c19439884ee1162b375dab40a7ac31f7c5e964a87f2d5290`
- callback sidecar SHA-256:
  `59f7c8476aa938e3e719935d54cea17388c5e17b0207e03951eda658791260d9`
- 14.997333 seconds and 719,872 finite stereo frames
- 1,406 callbacks, all exactly 512 CoreAudio frames
- zero sample-time gap, null callback, capture overflow, clipping, or
  non-finite sample
- RMS -7.361 dBFS left and -7.395 dBFS right
- peak -4.346 dBFS left and -4.381 dBFS right
- left-over-right RMS difference 0.03431 dB
- channel correlation `0.9999999873`
- least-squares right gain `0.996057`, with residual 75.94 dB below
  right-channel RMS

**Passed.** Matching the MOTU trims changed the path from 1.10282 dB right
heavy to 0.03431 dB left heavy. This reproduces the original equal-stereo
reference's 0.045 dB left bias within 0.011 dB. The Seed codec, breadboard,
breakout cable, and analog channel mapping therefore pass this balance
control; the observed musical imbalance was not a firmware or Seed hardware
fault.

## Matched-trim centered-pan repeat predeclaration

### Question

With both MOTU input trims fixed at 31 dB and the engine image restored, does
one unchanged Part 1 voice at `CC 10 = 64` reproduce the combined digital-pan
and measured physical-path prediction?

### Fixture and gate

- read-back-verified engine image `3ac9b341…1768`, default 400 MHz profile,
  48 kHz codec rate, and 48-frame callback
- same Seed3, breadboard, screw terminal, Hosa breakout, CalDigit host
  connection, and plain `828` CoreAudio route
- MOTU inputs 1 and 2 both at 31 dB, phantom power off
- no Bitwig playback; four-Part panic immediately before the run
- send Part 1 `CC 10 = 64`, then hold one Part 1 voice for 30 seconds while
  capturing 40 seconds from the MOTU
- artifact:
  `artifacts/seed3-analog-variasynth-center-pan-matched-trim-3ac9b341.wav`

The implemented MIDI mapping predicts 0.10743 dB right-over-left, while the
matched-trim equal-stereo control measured 0.03431 dB left-over-right. The
combined point prediction is therefore 0.07312 dB right-over-left.

The control passes if the stable held interval is finite, unclipped, and
continuous; right-over-left RMS is within 0.25 dB of the combined prediction;
and release returns to the documented host-connected idle range. A larger
stable discrepancy reopens the downstream-path investigation.

### Result

Artifact:
`artifacts/seed3-analog-variasynth-center-pan-matched-trim-3ac9b341.wav`

- WAV SHA-256:
  `4507a0ea28a7dbfd44944b612677a909108454a60d2c2963a2d23322e13959d1`
- callback sidecar SHA-256:
  `ac850e30da9b4de125be0cc35a881aef999f5cc9194a0c485cb6339eb17c7b34`
- 39.989333 seconds and 1,919,488 finite stereo frames
- 3,749 callbacks, all exactly 512 CoreAudio frames
- zero sample-time gap, null callback, capture overflow, clipping,
  non-finite sample, or denormal
- maximum within-callback delta: 0.032503 left and 0.032740 right
- maximum callback-boundary delta: 0.019156 left and 0.019257 right, with
  zero boundaries above 0.02
- stable held interval from 5–28 seconds:
  - RMS -17.79677 dBFS left and -17.72362 dBFS right
  - peak -15.05577 dBFS left and -14.98113 dBFS right
  - right-over-left RMS difference 0.073147 dB
  - channel correlation `0.999999886`
  - least-squares right gain `1.0084568`, with residual 66.43 dB below
    right-channel RMS
- pre-note idle from 0–3 seconds measured -75.997/-76.128 dBFS RMS
- post-release idle from 36–39 seconds measured -76.558/-76.689 dBFS RMS

**Passed.** The measured balance differs from the 0.07312 dB combined point
prediction by approximately 0.00003 dB. Matching the MOTU trims therefore
closes the apparent channel-imbalance symptom without a firmware or Seed3
hardware correction. This does not decide whether the public MIDI behavior
should special-case `CC 10 = 64` to mathematical center.

## Disposition before four-Part control

**In progress, idle gate failed.** Guarded flash, MIDI-only enumeration,
MIDI-triggered analog sound, event handoff, preliminary finite active capture,
equal-stereo balance, and the matched-trim centered-pan control have passed.
The listener reports excellent sound and responsiveness while notes play,
but audible stationary idle interference remains captured. The physical host
USB power/ground connection is already implicated in the separate experiment.
The read-back-verified engine image `3ac9b341…1768` is restored and running.
All four Parts, a synchronized active arpeggio capture, unexpected-block
evidence, and the separate 30% render-headroom gate remain open.

## Four-Part analog lifecycle control predeclaration

### Question

With the unchanged read-back-verified analog engine image, does the physical
codec path route every Part, sustain the deterministic eight-slot fixture,
report bounded MIDI-to-audio handoff, and return to zero active voices after
release and panic?

### Fixed conditions

- source commit `e4d1d2b8021186072259eda24dc95a6f40837bb7`,
  clean before this predeclaration
- read-back-verified analog engine image
  `3ac9b3415a8a5f53de61d4ce9580d0a51c78e170f5eb0caffb00758ec1ad1768`,
  126,460 bytes
- default 400 MHz profile, 48 kHz codec rate, and 48-frame callback
- same Seed3, breadboard, screw-terminal adapter, Hosa breakout, CalDigit host
  connection, and plain `828` CoreAudio route
- MOTU inputs 1 and 2 both at 31 dB with phantom power off
- no Bitwig playback and no listener action required
- no source change, rebuild, or flash during the run

### Sequence and artifacts

1. Send all-notes-off on Parts 1 through 4.
2. Capture the MOTU input while recording complete channel-16 diagnostic
   reports.
3. Drive Parts 1, 2, 3, and 4 in order with the same two-second deterministic
   arpeggio.
4. Run the standard four-Part dense probe, which fills all eight shared slots,
   forces one deterministic steal, exercises recognized continuous controls,
   and releases all notes.
5. Preserve post-release idle, send a final four-Part panic, and confirm a
   subsequent report has zero active voices.

Raw local artifacts:

- `artifacts/seed3-analog-four-part-lifecycle-3ac9b341.wav`
- `artifacts/seed3-analog-four-part-lifecycle-3ac9b341.wav.callbacks.csv`
- `artifacts/seed3-analog-four-part-lifecycle-3ac9b341-midi.log`

### Gates and inference boundary

The routing and lifecycle gate passes only if each sequential Part interval is
non-silent, the dense interval reaches eight active voices, the cumulative
steal count advances, and `CC 102` returns to zero after release and panic.

The handoff gate passes only if codec deadline misses (`CC 99`), MIDI queue
overflows (`CC 105`), event-service limit hits (`CC 107`), and four-Part
resynchronizations (`CC 114`) remain unchanged at zero; maximum queue depth
(`CC 101`) remains within its 128-event capacity; and reports show the
expected note and control traffic.

The capture gate passes only if the WAV is finite and unclipped, callback
records show no sample-time gap, null callback, or capture overflow, and the
post-release interval returns to the previously measured host-connected idle
range. Step and boundary maxima will be reported without converting them into
an unsupported universal audibility threshold.

The 30% render-headroom gate remains separate: `CC 103` must remain at or below
70 and `CC 106` must not advance to pass it. The already observed 71–74%
eight-slot result makes failure plausible. Such a failure does not erase a
valid routing or lifecycle result, but it prevents acceptance of this image as
the production baseline. This control also cannot accept the physical USB
power/ground path, whose stationary idle interference has already failed.

### Execution amendment before dense repeat

The initial 45-second capture contained all four sequential Part intervals,
but host-side command scheduling placed the dense fixture at approximately
44.75 seconds. Only its first quarter-second reached that WAV. Preserve the
original artifacts and diagnostic log; do not reinterpret the partial dense
interval as a completed capture.

Repeat only the unchanged standard dense probe under a separate 20-second
MOTU capture and complete diagnostic log:

- `artifacts/seed3-analog-four-part-dense-3ac9b341.wav`
- `artifacts/seed3-analog-four-part-dense-3ac9b341.wav.callbacks.csv`
- `artifacts/seed3-analog-four-part-dense-3ac9b341-midi.log`

All fixed conditions and gates above remain unchanged. The second capture
exists solely to close the missing dense-audio interval; it is not a new
candidate or a relaxed gate.

### Result

The first artifact contains 2,160,128 finite stereo frames, or 45.002667
seconds at 48 kHz:

- WAV SHA-256:
  `65b7c730e057595771810c9e7bcb4ffd61d0a624960474a7314d6a7e91245f35`
- callback sidecar SHA-256:
  `81493d90d419c3d06bc486b04bec81e8228f587e46b63984e8aaee7400e28390`
- MIDI log SHA-256:
  `de24c6829a7948df6353f73592960b5146db0532046830cd79505f5e9b790b8b`
- 4,219 callbacks, all exactly 512 CoreAudio frames
- zero sample-time gap, null callback, capture overflow, clipping,
  non-finite sample, or denormal
- peak 0.644870 left and 0.725972 right
- pre-run idle -76.340/-76.482 dBFS RMS and post-Part idle
  -76.642/-76.783 dBFS RMS

Each commanded Part produced a separate non-silent interval. Stable
left/right RMS was:

| Part | Capture interval | Left | Right |
| --- | --- | ---: | ---: |
| 1 | 9.00–10.75 s | -14.295 dBFS | -14.222 dBFS |
| 2 | 18.75–20.50 s | -14.352 dBFS | -16.875 dBFS |
| 3 | 27.00–28.75 s | -32.221 dBFS | -29.767 dBFS |
| 4 | 34.50–36.50 s | -32.645 dBFS | -24.020 dBFS |

The level and stereo-position differences are expected properties of the four
PhaseFold Part presets. This run establishes routing through each Part; it
does not turn those presets into four distinct Machines.

The dense repeat contains 960,000 finite stereo frames, or exactly 20 seconds:

- WAV SHA-256:
  `04c2a94257b1312e0506caf1aecc0b9ec5de289067ac65cfad3dc266b71a1fe3`
- callback sidecar SHA-256:
  `1ff89c42041f163220167a5613485f8102134f479fecd7c74d885e673fef48b0`
- MIDI log SHA-256:
  `8747c5405ffb7f3a29b4bfa21cc85e45dffc16bc082efe531bc46c4b7a92ebc8`
- 1,875 callbacks, all exactly 512 CoreAudio frames
- zero sample-time gap, null callback, capture overflow, clipping,
  non-finite sample, or denormal
- peak 0.883260 left and 0.887746 right
- active audio from approximately 6.2 through 9.6 seconds
- full-slot interval RMS -11.857/-12.755 dBFS
- pre-run idle -76.538/-76.681 dBFS RMS and post-release idle
  -76.381/-76.517 dBFS RMS

The callback recorder saw maximum adjacent changes of 0.307821/0.522120
within callbacks and 0.130260/0.256922 across callback boundaries. These are
measurements after 31 dB of interface gain and occur inside the deliberately
bright multi-Part signal. The engine's unamplified diagnostic counted one
render-boundary step and seven output steps above 0.10, with a maximum
quantized value of 14/127. `CC 111` and `CC 126` were zero, so neither held
maximum was in the first rendered block after a supported MIDI event. No
universal click or audibility conclusion is inferred from those values.

### Synchronized telemetry

The lifecycle and dense logs contain 73 and 32 complete `CC 99` through
`CC 127` reports respectively. During the dense repeat:

- `CC 102` moved from 0 to 4 to 8, then back through 4 to 0;
- `CC 104` advanced from 9 to 10 for the required ninth-note steal;
- `CC 108` likewise advanced once for compatible same-Part retargeting, while
  incompatible replacement `CC 109` remained zero;
- received note-ons advanced by nine and recognized parameter CCs by 21,
  exactly matching the probe;
- maximum MIDI event-queue depth remained 5 of 128;
- codec deadline misses, MIDI queue overflows, event-service limit hits, and
  resynchronizations all remained zero; and
- repeated reports after release and the final panic held `CC 102 = 0`.

The routing/lifecycle, MIDI handoff, and capture gates therefore **pass** for
the recorded fixtures.

The compute gate **fails independently**. Eight active slots produced
`CC 103 = 78%` peak render load and `CC 100 = 81%` peak complete-callback
load. The modulo-128 `CC 106` value advanced during that interval, so the
30% peak-headroom requirement was missed. Its exact number of over-threshold
blocks cannot be reconstructed after one or more counter wraps and is not
claimed.

## Updated disposition

Four-Part analog routing, sequential note lifecycle, the deterministic
eight-slot/one-steal fixture, synchronized diagnostic delivery, release and
panic to zero voices, and CoreAudio timeline continuity have passed. The
unchanged image remains unsuitable as a production baseline because the
eight-slot render/callback headroom gate fails and host-connected unbalanced
analog idle noise remains unacceptable.

Unexpected codec block shapes and diagnostic-snapshot drops are still exposed
only by the analog LED fault pattern and were not machine-recorded in this
run. A future diagnostic revision should make those counters observable
before the platform lane is called completely closed.
