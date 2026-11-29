# Seed3 analog reference experiment — 2026-07-30

## Question

Does the pinned libDaisy `v8.1.0` `AudioOutput` reference initialize a spare
Seed3's analog audio path and produce its specified equal stereo 220 Hz signal
on physical pins 18 and 19?

This is a compatibility and wiring smoke test. It does not test Variasynth
DSP, USB MIDI, the future analog event handoff, or production analog quality.

## Predeclared fixture

### Source and image

- Variasynth source base:
  `5f75e6c4d44d57e424f1f20effd970bb77d3a04a`
- Worktree: documentation changes from the 2026-07-30 checkpoint are present;
  the reference source and libDaisy submodule are unmodified.
- libDaisy: tag `v8.1.0`, commit
  `9498417add4a4c76bc10737d5e9f43750a4da639`
- Reference source:
  `third_party/libDaisy/examples/AudioOutput/AudioOutput.cpp`
- License: MIT; retained in `third_party/libDaisy/LICENSE`
- Toolchain: Arm GNU `15.2.Rel1`, compiler `15.2.1 20251203`
- Profile: internal flash, default 400 MHz system clock, 48 kHz, 48-frame
  callback, 24-bit SAI
- Generated signal: `sin(2 pi 220 t) * 0.5`, or approximately -6.02 dBFS,
  copied identically to left and right
- Built image:
  `third_party/libDaisy/examples/AudioOutput/build/AudioOutput.bin`
- Image size: 75,052 bytes
- Built-image SHA-256:
  `e7a11c7ec190b121f411b40a46e97b4692c014e4635bb64f9a72c17ad8234a18`
- Device state at predeclaration: built but unflashed

### Hardware and routing

- Spare Seed3 factory application enumerated before the experiment as product
  `Seed`, USB serial `SPARE-SEED-FACTORY-SERIAL`, with CoreAudio device `Seed Audio`
- Seed3 powered only through USB-C
- physical pin 18 / audio left to screw terminal `L`
- physical pin 19 / audio right to screw terminal `R`
- physical pin 20 / analog ground to terminal ground
- external ground bond from physical pin 20 / AGND to physical pin 40 / DGND
- Hosa 3.5 mm TRS to dual 1/4-inch TS breakout
- left and right TS plugs to MOTU 828 front combo inputs 1 and 2
- 828 at 48 kHz; phantom power off; preamp gain 0 dB
- the 828 pad is not applicable to the quarter-inch path and must remain off
- direct CoreAudio capture from the 828's first two input channels, not an
  Aggregate Device

Before reset into a tone-producing image, monitoring must be muted or set to a
conservative level.

## Controls and sequence

1. Capture at least five seconds from MOTU inputs 1 and 2 before the reference
   image runs. This is an idle-chain control, not a product noise-floor
   measurement.
2. Verify exactly one STM32 ROM DFU internal-flash target at `0x08000000`.
3. Flash only through `make flash-internal` with the identified reference
   image and require byte-for-byte readback.
4. Reset without holding `BOOT`.
5. Capture at least ten seconds of the reference tone through the MOTU.
6. Record listener observations only after the capture is secure.

## Metrics and gates

| Condition | Pass condition | Disposition |
| --- | --- | --- |
| Factory-mode identity | One spare Seed3 identified before DFU | Passed |
| Source provenance | Exact pinned example, revision, and MIT license recorded | Passed |
| Reference build | Image size and SHA-256 recorded | Passed |
| DFU identity | Exactly one internal-flash alternate at `0x08000000` | Passed |
| Flash verification | Programmed byte range matches the built image | Passed |
| Analog left output | Finite, unclipped 220 Hz signal on MOTU input 1 | Passed |
| Analog right output | Finite, unclipped 220 Hz signal on MOTU input 2 | Passed |
| Channel balance | Captured RMS difference no greater than 0.5 dB | Passed |
| Channel polarity | Left and right are in phase within capture resolution | Passed |
| DC and stability | No non-finite sample, clipping, dropout, or unexplained DC | Passed |
| Listener check | Stable clean tone without hum, crackle, or intermittent loss | Passed |

Nominal frequency should fall within 219.5–220.5 Hz. Exact captured amplitude
is observational in this smoke test because the temporary MOTU input path and
breadboard are not yet a calibrated production measurement chain.

## Live run

ROM DFU exposed one device at path `3-1.1.3`, serial `200364500000`. It
contained the expected internal-flash alternate 0 at `0x08000000` plus the
same device's separate option-byte alternate. No second STM32 DFU device or
internal-flash target was present.

The five-second idle control was captured while the Seed3 remained in DFU:

- file: `artifacts/seed3-analog-reference-preflash-idle.wav`
- SHA-256:
  `1eea998897bafafc0d04f6ed7a910e7005648edbf6f35ee54d215e60c59d6fd2`
- 240,128 frames at 48 kHz; 469 callbacks of 512 frames
- RMS: -106.16 dBFS left and -107.28 dBFS right
- peak: -93.86 dBFS left and -94.56 dBFS right
- no sample-time gap, null callback, or capture overflow

`make flash-internal` programmed 75,052 bytes at `0x08000000`, read back that
exact range, and matched the built reference image byte for byte:

`e7a11c7ec190b121f411b40a46e97b4692c014e4635bb64f9a72c17ad8234a18`

After reset, the reference intentionally exposed no USB application device.
ROM DFU also disappeared, and the MOTU meters showed activity on both wired
inputs. The direct analog capture contains:

- file: `artifacts/seed3-analog-reference-e7a11c.wav`
- SHA-256:
  `bbac5b8a1ddc65aae0dedfa79d3ccc20d086d43d1bbc135feb60bcae27e71d62`
- 480,256 finite stereo frames, or 10.005333 seconds at 48 kHz
- 938 callbacks, all 512 frames, with no sample-time gap, null callback, or
  capture overflow
- frequency: approximately 220.133 Hz from 4,405 zero crossings per channel
- peak: -23.517 dBFS left and -23.563 dBFS right
- RMS: -26.532 dBFS left and -26.577 dBFS right
- channel RMS difference: 0.045 dB
- left-minus-right residual RMS: -72.185 dBFS, 45.63 dB below the mean signal
  RMS, consistent with equal in-phase outputs plus analog-chain mismatch and
  noise
- DC: approximately -0.000005 full scale on each channel
- zero NaN, infinity, denormal, or clipped sample
- maximum adjacent change: 0.001960 left and 0.001951 right
- no callback-boundary change greater than 0.02

## Current inference

The pinned libDaisy `v8.1.0` `DaisySeed::Init()` and `AudioOutput` path are
compatible enough with this Seed3 to initialize its 48 kHz analog output and
produce correctly mapped, closely balanced stereo through the delivered
breadboard and breakout. This does not yet identify the Seed3 codec's internal
compatibility mechanism, validate analog input, establish a product noise
floor, or prove that Variasynth can safely combine the DMA callback with USB
MIDI.

The user first monitored through the old `Variasynth+828` Aggregate Device.
Because the reference image exposed no Seed3 USB-audio endpoint, that
Aggregate Device had collapsed from 32 to the MOTU's 30 inputs and its first
pair now resolved to MOTU inputs 1 and 2. The audible tone therefore still
came through the measured analog path. After selecting the plain `828` device
and `Mic/Line/Inst In 1/2` explicitly in Bitwig, the user described the
continuous tone as “nice clean tone.” No Seed3 USB MIDI target was present,
as expected for the unmodified reference.

## Result

**Passed.** The official pinned initializer, Seed3 analog outputs, temporary
breadboard wiring, stereo breakout, and MOTU capture path work together at
48 kHz on this spare board. The next smallest experiment is a separately
identified Variasynth analog mode that lets the codec/SAI callback own the
render timeline while retaining USB MIDI through a bounded event handoff. UAC2
audio remains disabled for that experiment.

## Failure pivots

- If one channel is absent or swapped, stop and verify terminal and cable
  continuity before changing firmware.
- If both channels are absent after verified flash, inspect the actual Seed3
  board-detection, SAI, reset, and codec path before writing a custom driver.
- If the tone is present but unstable, preserve the raw capture and separate
  callback/clock failure from analog wiring or gain staging.
- If the reference passes, use the observed initializer behavior to design the
  separate Variasynth analog-validation mode; do not fold this reference image
  into the USB firmware.
