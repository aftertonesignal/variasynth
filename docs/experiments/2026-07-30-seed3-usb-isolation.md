# Seed3 host-USB isolation experiment — 2026-07-30

## Question

Is the audible idle interference in the analog Variasynth prototype causally
dependent on the Seed's host-USB connection rather than on nonzero engine
output or the active codec/SAI path alone?

This experiment identifies a system boundary. It does not yet distinguish
USB bus traffic from shared power or ground current, and it does not select a
production isolation or balanced-output design.

## Fixed setup

- Seed3 analog Variasynth image:
  `3ac9b3415a8a5f53de61d4ce9580d0a51c78e170f5eb0caffb00758ec1ad1768`
- image verified previously by exact internal-flash readback
- default 400 MHz clock, 48 kHz codec/SAI, 48-frame DMA callback
- zero active engine voices after four-Part panic
- identical breadboard placement, AGND-to-DGND bond, screw terminal, Hosa
  breakout, and Seed analog pins
- identical MOTU 828 front inputs 1 and 2, 0 dB gain, phantom off, same
  CoreAudio capture path
- Bitwig on the plain 828 device, with no Aggregate Device
- no firmware, MIDI, gain, cable, or analog-routing change between the
  host-connected and battery conditions

## Independent variable

Seed USB source:

1. direct Mac mini USB-C, carrying host data, power, and ground; then
2. a user-provided battery pack, carrying power only and no USB data or
   second USB-ground branch.

The Seed remains referenced to the host-connected MOTU through the unbalanced
audio-cable shields in both conditions. Battery power therefore removes the
parallel USB ground path; it does not make the whole analog system electrically
floating.

The prior TS4 capture remains a routing control. Moving the Seed from the TS4
to the direct Mac had changed the 1 kHz component by only 0.14 dB and made
total idle RMS about 1 dB higher, ruling strongly against the hub itself as
the primary cause.

## Predeclared gate

The host connection is causally implicated if removing it, while preserving
the running image and analog capture path:

- removes the listener-perceived interference;
- materially lowers captured idle RMS and peak;
- materially suppresses the stationary 1 kHz harmonic comb; and
- retains finite, continuous analog capture.

If the listener still hears the same interference and the comb remains at a
similar level, the codec/SAI or breadboard analog path becomes the stronger
hypothesis.

## Results

### Direct Mac host connection

Artifact:
`artifacts/seed3-analog-variasynth-audible-idle-direct-mac-3ac9b341.wav`

- WAV SHA-256:
  `7864f79a83bcdc0f59874746695b30a3b3e9f7232e7a0d5a37a7e44ffc28afe6`
- callback sidecar SHA-256:
  `aa2298c82fcff39d8789217450e5a53d4e2f5b3257db9553cc185fe1c926fc32`
- 30.005333 seconds, 1,440,256 frames
- RMS: -75.956 dBFS left and -74.962 dBFS right
- peak: -58.483 dBFS left and -57.090 dBFS right
- stationary lines near 1.000 kHz and integer-kilohertz harmonics, plus 60 Hz
  and 180 Hz
- zero sample-time gap, null callback, capture overflow, clipping, or
  non-finite sample
- listener: audible and unacceptable “machine” interference

### Battery power without host USB

Artifact:
`artifacts/seed3-analog-variasynth-idle-battery-3ac9b341.wav`

- WAV SHA-256:
  `014f67b1df3b8b071a4dd000803f5d36128f724c888232de8d83d737de773d6c`
- callback sidecar SHA-256:
  `e7890dbf2f12a2a50df6ab34fcb9c192328c280be8b0580466eecd334fffc7d7`
- 29.994667 seconds, 1,439,744 frames
- RMS: -85.666 dBFS left and -84.511 dBFS right
- peak: -71.641 dBFS left and -70.522 dBFS right
- RMS reduction versus direct Mac: 9.710 dB left and 9.549 dB right
- peak reduction: 13.158 dB left and 13.432 dB right
- the direct condition's 3–5 kHz comb lines fell by approximately 30–32 dB
- 60 Hz fell from -87.47/-86.44 dBFS to -108.46/-110.44 dBFS
- zero sample-time gap, null callback, capture overflow, clipping, or
  non-finite sample
- listener: “ZERO machine noise/interference/feedback” and silent

## Gate disposition

| Condition | Disposition |
| --- | --- |
| Same verified firmware and analog route | Passed |
| Host connection removed without stopping codec/SAI | Passed |
| Listener-perceived interference removed | Passed |
| Captured idle RMS and peak materially reduced | Passed |
| Kilohertz comb materially suppressed | Passed |
| Capture remains finite and continuous | Passed |

## Conclusion

**Passed.** The audible idle defect depends on the Seed's host-USB
connection. PhaseFold is inactive and the same codec/SAI path remains running
on battery, so neither nonzero engine output nor SAI activity alone explains
the audible host-connected result.

This comparison changed power source, the parallel USB ground branch, and USB
traffic together. It therefore does not yet choose between power contamination
and ground-loop current. Data/frame coupling is already weaker because the
standalone control below retains the defect without an application USB stack.
The product must retain firmware and preset transfer, so “remove USB” is not
an acceptable architecture decision.
Measured candidates include a truly galvanically isolated full-speed USB
path, a properly designed balanced output stage and carrier grounding, and a
combination of clean separated power and data-domain isolation.

## Autonomous active-audio control

To let Bitwig monitor actual synthesis with the Seed disconnected from host
USB, a separate standalone diagnostic image was built:

- build: `make firmware-standalone`
- source: `firmware/src/standalone_main.cpp`
- image:
  `build/firmware-standalone/variasynth_seed3.bin`
- size: 109,908 bytes, 83.85% of the direct-flash region
- SHA-256:
  `ce005b245e909cfe9d24933fbda7c9a53cdb680bdd25fa1e8322c39f7903c1a8`
- flashed through `make flash-internal` and verified by byte-for-byte readback
- no TinyUSB application code or USB identity
- one authoritative 48-frame codec callback
- repeating 30-second cycle:
  - 0–5 seconds: engine idle;
  - 5–25 seconds: centered Part 1 PhaseFold arpeggio every 125 ms;
  - 25–30 seconds: note release followed by idle.

This image is a diagnostic fixture, not a candidate product mode.

### Host-connected standalone result

After reset on direct Mac USB power, the user heard the same background
“machine” interference during the initial idle interval, before the
autonomous arpeggio began, and again after its note release. The firmware had
no TinyUSB application stack, USB descriptors, MIDI endpoint, or audio
endpoint.

The following capture began host-connected and contains the subsequent
power-cycle onto the battery:

- artifact:
  `artifacts/seed3-standalone-host-ce005b24.wav`
- WAV SHA-256:
  `6b1fc50ed698f97ddd881f2b1bd71121160cb734123dd4a2c8799bb0977d9f66`
- callback sidecar SHA-256:
  `cf980e26eb5656f0c49b483d860bf270f0b28c30d4dafdbc85738ea01a6ea010`
- 65.002667 seconds, 3,120,128 frames
- zero sample-time gap, null callback, capture overflow, or non-finite sample
- stable host-connected idle from 1–5 seconds measured
  -66.218/-65.236 dBFS RMS and -49.931/-48.874 dBFS peak
- the 1.000 kHz line in that interval measured -79.68/-78.69 dBFS
- the power transition begins near 27.35 seconds; the autonomous pattern
  restarts on battery near 32.55 seconds

Because the user changed power during this capture, it is retained as a
transition record rather than treated as a pure 65-second host condition.

### Battery-only active result

Artifact:
`artifacts/seed3-standalone-battery-ce005b24.wav`

- WAV SHA-256:
  `7f6e07651460307a10ac7da1b450155e5410cb658acf6083acf8f1ef84ad7c20`
- callback sidecar SHA-256:
  `aff80069598a0762642c7ebb9ba0add45d1947d57184af25bc95fcafef4757a9`
- exactly 60.000000 seconds and 2,880,000 finite stereo frames
- 5,625 callbacks, all exactly 512 CoreAudio frames
- zero sample-time gap, null callback, capture overflow, clipping, or
  non-finite sample
- the measured active/idle transitions repeat at a 30.00-second period,
  matching the compiled fixture
- stable battery idle from 20–24 seconds measured
  -84.544/-83.357 dBFS RMS and -70.673/-70.480 dBFS peak
- a second stable idle interval from 50–54 seconds measured
  -85.038/-83.941 dBFS RMS and -71.665/-71.005 dBFS peak
- versus the same image's host-connected 1–5-second idle, battery power
  reduced RMS by 18.326/18.121 dB and peak by 20.742/21.606 dB
- the 1.000 kHz line fell by 46.30/44.96 dB; the 60 Hz line fell by
  24.35/25.73 dB
- a stable active interval from 30–46 seconds measured
  -14.388/-13.178 dBFS RMS and -5.029/-3.813 dBFS peak
- listener: the active sound was “completely fine via battery pack,” with no
  audible background machine interference

The spectral line values use equal-length, Hann-windowed four-second
segments. They are comparative measurements, not a claim about the absolute
analog noise floor of a production output stage.

### Autonomous-control disposition

| Condition | Disposition |
| --- | --- |
| Standalone image verified by device readback | Passed |
| No application USB stack or endpoint active | Passed |
| Host-connected idle interference remains audible | Passed |
| Battery-powered active synthesis runs autonomously | Passed |
| Battery-powered idle materially quieter | Passed |
| Battery-powered active sound accepted by listener | Passed |
| Capture finite and continuous for two full cycle periods | Passed |

The application-level USB audio/MIDI implementation and USB traffic generated
by that implementation are not required to produce the defect. The stronger
boundary is the physical host-USB power/ground connection. This result still
does not distinguish host-power contamination from ground-loop current because
moving to the battery removes VBUS and the parallel USB ground path together.
The surviving audio-shield path and the silence obtained after removing the
parallel path make a ground loop the stronger present hypothesis, not a
confirmed diagnosis.

The next discriminating experiment requires purpose-built hardware: either a
verified full-speed galvanic USB isolator, or a safe power/data split that
keeps host data while supplying the Seed from an independently clean source.
Do not jury-rig that split on the breadboard. Until one of those configurations
passes the same idle and active captures, host-connected unbalanced analog
output remains a release blocker.

## Later ROM-DFU listener observation

While a guarded flash restored the analog-MIDI engine image, the user
reported that the residual USB-related noise in STM32 ROM DFU mode was
minimal, much quieter, and lower in perceived frequency than in normal
application mode. No synchronized capture or level-matched measurement was
made, so this remains a listener observation rather than a passed comparison.

ROM DFU removes the Variasynth application and changes MCU clocks, peripheral
activity, USB behavior, and current demand while retaining the same physical
host power/ground connection. The observation therefore supports the narrow
inference that operating state modulates the spectrum and severity of the
coupled interference. It does not make application USB traffic a necessary
cause—the standalone host-powered image already ruled that out—and it does
not distinguish contaminated VBUS from parallel-ground current.
