# Seed 1 Bitwig audio-state recovery — 2026-07-31

## Question

Can the newly reported bass-light sound and unusually loud USB-correlated
interference be separated into reproducible digital-state and physical-wiring
causes without changing or reflashing Seed 1's accepted firmware image?

This was a live diagnostic recovery, not a predeclared production grounding
experiment. The observations, controlled comparisons, and remaining inference
limits are recorded separately below.

## Fixed identity and route

- Source parent: `e289a9c5d33cd70ba76699e70cdfde60eaac4fdd`.
- Seed 1 image: read-back-verified 480 MHz analog image
  `8a52f10eacf41e2fc1d65f74a248c5968b7f138f707a1b9981732564599e7ad9`,
  124,820 bytes; the device was reset but never flashed during this recovery.
- Seed 1 USB serial: `SEED1-USB-SERIAL`; location
  `0x03113000`; final observed session `6401300556653`.
- Audio: physical Seed3 codec outputs on pins 18 and 19 through the existing
  screw terminal and Hosa TRS-to-dual-TS breakout into MOTU 828 inputs 1 and
  2. CoreAudio capture selected the plain `828` device at 48 kHz.
- MIDI: Bitwig Hardware Instrument to `Variasynth Analog`, channel 1.
- Read-only Bitwig inspection showed the same Hardware Instrument returning
  `Mic/Line/Inst 1/2` at 0 dB, followed by an oscilloscope and Valhalla reverb
  at 22.2% mix. Opening Bitwig therefore monitored the physical input even
  with transport stopped and no notes active.
- Seed 2 was disconnected as an early control and the symptoms remained. It
  has no physical codec route in this topology and is excluded as a cause.

The MOTU gain was not re-queried through a hardware control API. The user did
not change it during the comparisons. Absolute levels therefore describe this
bench state; same-session differences carry the stronger inference.

## Initial symptom capture

With the external pin-20/AGND-to-pin-40/DGND jumper installed, the user played
and stopped the same Bitwig sequence several times. The synchronized capture
and diagnostic log are:

- `artifacts/seed1-bitwig-symptom-pre-reset.wav`, SHA-256
  `dd7e6474f763f55f8b85b8ae2a00243325202d5e16b70d3bc272f43bd2f8c7db`;
- callback sidecar, SHA-256
  `7488f5c32257b433351dd9c08eb5b7aa7a5cbde223470c1b01ad19d27d5624fb`;
- MIDI diagnostics, SHA-256
  `efa497edf35f4b2e8d4c347e48dca7e60f13430daa5259758ddaef9f5dff941d`.

The first ten idle seconds measured -71.993/-72.108 dBFS RMS and
-54.955/-55.484 dBFS peak. The mono 60 Hz and 1 kHz lines measured -83.73 and
-80.53 dBFS respectively. The user heard a constant hum with an additional
pattern synchronized to Seed 1's flashing LED, and heard a short syncopated
tail after Bitwig transport stopped.

The sequence reached eight voices at 54% render and 55% complete-callback
load. Every diagnostic report was complete; deadline, queue-overflow,
render-over-70, event-service, and resynchronization counters remained zero.
The start/stop tail coincided with voices releasing from eight to zero rather
than with a deadline or queue fault.

No parameter control arrived during the captured Bitwig sequence, but Seed 1
began with nine retained recognized parameter changes. Telemetry exposed only
the last pair, `CC 23 = 119`; it did not retain the preceding eight controller
identities and values. Across active quarter-second windows, captured energy
was 0.143% from 20–250 Hz, 4.790% from 250 Hz–1 kHz, and 95.067% from
1–20 kHz. This objectively supports the user's bass-light observation without
assigning it to an unobserved individual controller.

## Reset control

With Bitwig stopped, the user reset Seed 1 normally. The accepted image
re-enumerated without DFU or flashing. Twelve complete diagnostic reports then
held:

- zero active voices;
- zero recognized parameter changes and last parameter `0/0`;
- zero note traffic; and
- every named fault counter at zero.

The bonded post-reset idle artifact is
`artifacts/seed1-ground-bonded-post-reset-idle.wav`, SHA-256
`8abe3d99347c64e21d55bd9010267f58168f4b20e19166b8d3e805bc0f8e8f96`;
its callback sidecar SHA-256 is
`d9fdae5ff005e42e1e95a8caa0168177da351cd0c0f2a6a178164452629f58af`.
It measured -72.969/-73.100 dBFS RMS. The raw interference therefore remained
at the MOTU input while Bitwig was stopped, even though closing the monitor
made it inaudible to the user.

After Bitwig reopened, the user reported that the active sound was again full
frequency and high quality. The final unbonded active control below retained
zero recognized parameter changes. Across its active quarter-second windows,
20–250 Hz energy was 57.780%, 250 Hz–1 kHz was 38.145%, and 1–20 kHz was
4.075%. The reset changed no firmware, wiring, clock, or audio route. Retained
Part parameter state therefore caused the changed timbre, although the
available telemetry cannot identify which of the prior nine values was
individually decisive.

## External ground-bond control

The user then removed only the local jumper joining physical pin 20/AGND to
physical pin 40/DGND and immediately reported that the USB noise became much,
much quieter while audio continued normally. Pins 18/19/20 remained connected
to the output terminal; the TRS and dual-TS audio route remained unchanged.

The unbonded idle artifact is
`artifacts/seed1-ground-unbonded-post-reset-idle.wav`, SHA-256
`0ada3585801ea2726b2e51214ad7bbaeb72e123298512251f4c8a3c27b89645b`;
its callback sidecar SHA-256 is
`e8d95d7a66d1c4762c02d515dd09cbce806798899140b51960f94cad830d31d9`.
It contains exactly 12 seconds with fixed 512-frame callbacks, no sample-time
gap, null callback, or capture overflow. It measured:

| Metric | Bonded, Bitwig open | Local bond removed, Bitwig open | Change |
| --- | ---: | ---: | ---: |
| Left idle RMS | -71.993 dBFS | -76.275 dBFS | -4.282 dB |
| Right idle RMS | -72.108 dBFS | -76.415 dBFS | -4.307 dB |
| 60 Hz mono line | -83.73 dBFS | -109.72 dBFS | -25.99 dB |
| 1 kHz mono line | -80.53 dBFS | -98.50 dBFS | -17.97 dB |

The bonded value uses the first ten zero-voice seconds of the initial
Bitwig-open capture. Retained Part parameters cannot generate audio with zero
voices, so the later reset does not confound this idle comparison. The two
captures were not an alternating multi-trial hardware experiment; connector
movement and time order remain uncontrolled secondary variables.

The final active artifact is
`artifacts/seed1-ground-unbonded-post-reset-active.wav`, SHA-256
`ebee6f7793fe8d1be6a93884bd03ff797f887fe1d336f02cf9872388fce48303`;
its callback sidecar and diagnostic log have SHA-256
`0ed083b55303a0c89bd3efda167094b7c6ea9bb1b702bcf64dafc6bc590236f2`
and
`505e073b13a54070bda4f3e73164907dff91e56878a3f0a51e104a6013ca4b3d`.
It reached eight voices at 53% render and complete-callback load, returned to
zero after transport stopped, and had zero deadline, queue, render-over-70,
service-limit, and resynchronization faults. The capture had fixed callbacks,
no timeline gap, null callback, overflow, or boundary delta above 0.10.

## Disposition

The two reported symptoms are separated:

1. **Bass-light sound recovered.** Persistent Part parameter state, not image
   identity or hardware damage, changed the timbre. Normal reset restored
   default state, zeroed the parameter telemetry, and restored low-frequency
   energy and the user's accepted sound.
2. **Sudden noise increase reduced.** The local AGND-to-DGND jumper materially
   increased total idle noise and the 60 Hz/1 kHz components in this
   host-connected unbalanced topology. Removing it improved the measured and
   heard bench result without disturbing audio or real-time operation.
3. **Residual USB coupling remains.** Bitwig did not create the raw electrical
   signal; its Hardware Instrument return made the MOTU input audible, and
   downstream reverb made patterned tails more conspicuous. The firmware's
   mounted-state LED changes every 500 ms, consistent with the user's
   LED-synchronous listener observation, but no synchronized optical capture
   was made.

The current bench leaves the local pin-20-to-pin-40 jumper removed. This is a
topology-dependent mitigation, not the production grounding decision. Daisy's
official guidance requires AGND and DGND to be connected outside the module.
In this bench, the audio shields, host-connected MOTU, Mac, and Seed USB cable
already provide a longer external connection; adding the local jumper creates
a parallel return path and is the leading explanation for the measured
increase. That circuit inference has not been confirmed with current probes or
a schematic-level carrier measurement.

Do not convert the quieter unbonded breadboard into a general wiring rule. A
durable output must instead predeclare and measure a single-point carrier
ground, balanced output stage, galvanically isolated USB boundary, or a
combination. The earlier battery result remains the stronger causal evidence
that removing the parallel host-USB path eliminates the listener-perceived
defect.
