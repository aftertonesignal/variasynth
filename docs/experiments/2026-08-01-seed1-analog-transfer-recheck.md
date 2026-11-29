# Seed 1 analog transfer recheck — 2026-08-01

## Question

Did the Seed 1 to MOTU capture transfer change enough to explain why the
product Modaline fixture clips at the ADC even though the exact host fixture
peaks at only `0.615462005` after the firmware limiter?

This is a bounded post-failure diagnostic. It does not retry the rejected
product checkpoint, change a Machine calibration, write either board, alter
the MOTU, or accept the product image.

## Entry state

- Source: `8a3025bb4a568f9c133e72ef194504977e47a4dc` plus the uncommitted
  `catalog_level_probe` measurement tool only.
- Seed 1: restored recovery bundle
  `be505da26a82b834634807b8c5caea025a97eec1c5ba62e13fd505ed892d6700`,
  cold-start CRC `0x230235d2`, USB serial
  `SEED1-USB-SERIAL`.
- Seed 2: protected normal witness `Variasynth M2 Alpha`, USB serial
  `SEED2-USB-SERIAL`; it receives no MIDI and is not reset or written.
- Audio: plain CoreAudio device `828`, input channels 1–2, 48 kHz. No CueMix,
  Bitwig, interface-gain, routing, cabling, or monitoring change is permitted
  between the two runs.
- MIDI and diagnostic device: `Variasynth Analog`, live occurrence 1.

The restored image and current product source use the same Modaline source,
the same sixfold catalog calibration, and the same `0.24` master multiplier.
At the default level `0.8`, today's exact eight-note host fixture measured
`0.615462005` peak per channel. Because Modaline's prepared output gain is
linear in CC 7 level, the predicted host peaks are:

| CC 7 | Normalized level | Predicted peak |
| ---: | ---: | ---: |
| 8 | `8 / 127` | `0.048461575` |
| 16 | `16 / 127` | `0.096923150` |

The prediction is used to estimate transfer gain, not to claim historical
image bit identity.

## Fixture

For each value in the fixed order 8 then 16:

1. select Modaline on all four Parts with CC 119 value 38;
2. set CC 7 on all four Parts to the declared value;
3. use the synchronized capture runner for 14 seconds with the exact
   eight-voice, eight-second held fixture; and
4. preserve WAV, callback CSV, diagnostics, MIDI transcript, commands, tool
   hashes, and artifact hashes.

The run names are:

- `seed1-analog-transfer-rollback/modaline-cc7-08`; and
- `seed1-analog-transfer-rollback/modaline-cc7-16`.

No parameter changes occur during either sounding interval. After both runs,
reset Seed 1 once without holding BOOT, re-attest `0x230235d2`, and require
receive-only zero voices so the rollback rests at its defaults.

## Gates

- Both synchronized runs complete with at least 10 diagnostic reports, zero
  incomplete or backend-mismatch reports, and eight active voices observed.
- Both WAVs contain zero non-finite or full-scale samples, sample-time gaps,
  null callbacks, dropped frames, or dropped records; absolute DC mean remains
  at most `0.01` per channel.
- The captured peak at CC 16 divided by the captured peak at CC 8 is between
  `1.90` and `2.10` independently on both channels.
- Left/right transfer estimates differ by no more than `0.5 dB`.
- `CC 103` and `CC 100` remain at or below 70; `CC 99`, `CC 105`, `CC 106`,
  `CC 107`, and `CC 114` do not advance.
- Seed 2 remains normally enumerated at its unchanged session and identity.

If either low-level run clips, stop: the capture path is too amplified or
misrouted to calibrate from this fixture. Do not lower the firmware again to
chase an unknown external gain. If the two runs are linear, compute the
per-channel transfer from captured peak divided by predicted host peak and
compare it with the 2026-07-30 reference observation (`0.5` firmware peak to
about `0.0667` capture peak). That comparison may establish path drift; it
does not by itself locate the gain inside the Seed codec, MOTU preamp, or MOTU
routing.

## Disposition

**Passed as a bounded diagnostic.** Both captures completed under the unchanged
`31 dB` MOTU input-gain state:

| CC 7 | Captured peak L/R | Transfer L/R | Render / callback / non-render |
| ---: | ---: | ---: | ---: |
| 8 | `0.230009` / `0.229123` | `4.746214` / `4.727931` | 22% / 42% / 23% |
| 16 | `0.458893` / `0.457066` | `4.734607` / `4.715757` | 22% / 41% / 23% |

The doubled-level peak ratios were `1.995109` left and `1.994850` right.
Both runs produced 14 complete matched reports, reached eight active voices,
returned cleanly, and had zero movement in CC 99, 105, 106, 107, or 114.
Both WAVs were finite and had zero full-scale samples, sample-time gaps, null
callbacks, dropped frames, or dropped records. Left/right transfer differed by
about `0.03 dB`.

The transfer was approximately `+13.5 dB`, versus the 2026-07-30 reference of
approximately `-17.5 dB`: a path increase near `31 dB`. This proved a stable,
linear gain change upstream of capture rather than a nonlinear Seed limiter or
an unstable board, but the two-point run alone did not locate it.

The operator then inspected the MOTU and reported both inputs at exactly
`31 dB`, no enabled input FX, no separately visible mode, and an unavailable
pad for the connected quarter-inch cables. That observation supplied a
specific causal intervention, recorded separately in
`2026-08-01-motu-input-gain-correction.md`.

Artifacts:

- `artifacts/seed1-analog-transfer-rollback/modaline-cc7-08/`
- `artifacts/seed1-analog-transfer-rollback/modaline-cc7-16/`
- `artifacts/seed1-analog-transfer-rollback/post-reset-attestation.txt`
- `artifacts/seed1-analog-transfer-rollback/post-reset-diagnostic-summary.txt`
