# MOTU input-gain correction — 2026-08-01

## Question

Does returning MOTU 828 Mic/Line/Inst inputs 1 and 2 from `31 dB` to `0 dB`
restore the Seed 1 analog-capture transfer measured on 2026-07-30, while
preserving linear response and clean transport?

This is a controlled follow-up to
`2026-08-01-seed1-analog-transfer-recheck.md`. It changes only the two linked
MOTU input gains. It does not write, reset, or change firmware on either Seed.

## Entry state and intervention

- Seed 1 runs the restored rollback bundle
  `be505da26a82b834634807b8c5caea025a97eec1c5ba62e13fd505ed892d6700`,
  attested as application CRC `0x230235d2` after its latest reset.
- Seed 2 remains the protected normal witness at USB session
  `7452198983988` and receives no MIDI.
- Bitwig is fully inactive.
- With both MOTU inputs at `31 dB`, the prior controlled fixture measured
  transfer gains of approximately `4.74` (`+13.5 dB`) and an independently
  linear CC-16/CC-8 peak ratio of approximately `1.995` on both channels.
- The operator inspected the MOTU state and reported both inputs at `31 dB`,
  no input FX, no separately visible input mode, and an unavailable pad for
  the connected quarter-inch cables.
- The operator then changed both input gains to `0 dB`, leaving the cables,
  route, sample rate, firmware, and other interface state unchanged.

The gain change is `-31 dB`, a linear factor of approximately `0.02818`.
Applied to the prior transfer, it predicts a restored transfer near `0.1335`,
which agrees with the 2026-07-30 reference (`0.5` firmware peak to about
`0.0667` captured peak).

## Fixture

Run the exact held-eight Modaline fixture used by the preceding transfer
recheck, in fixed order:

1. select Modaline on every Part with CC 119 value 38;
2. set CC 7 on every Part to 8 and capture for 14 seconds;
3. set CC 7 on every Part to 16 and repeat without another interface change;
4. retain synchronized audio, diagnostic, MIDI, callback, command, and hash
   artifacts under:
   - `seed1-analog-transfer-zero-gain/modaline-cc7-08`; and
   - `seed1-analog-transfer-zero-gain/modaline-cc7-16`.

The exact host predictions remain `0.048461575` peak at CC 7 value 8 and
`0.096923150` at value 16. At the predicted restored transfer, expected
captured peaks are approximately `0.00647` and `0.01294` respectively.

## Gates

- Each run has at least 10 complete matched diagnostic reports, reaches eight
  active voices, and completes with no diagnostic fault-counter movement.
- Both WAVs have zero full-scale or non-finite samples, sample-time gaps, null
  callbacks, dropped frames, or dropped records; absolute DC mean is at most
  `0.01` per channel.
- CC-16 peak divided by CC-8 peak is between `1.90` and `2.10` independently
  on both channels.
- Per-channel transfer is between `0.11` and `0.16`, and left/right transfer
  differs by no more than `0.5 dB`.
- `CC 103` and `CC 100` remain at or below 70; `CC 99`, `CC 105`, `CC 106`,
  `CC 107`, and `CC 114` do not advance.
- Seed 2 retains its normal identity and unchanged session.

If these gates pass, the approximately 31 dB clipping-path drift is attributed
to the MOTU input-gain setting rather than Seed instability or firmware master
limiting. That disposition does not accept the product image: the host-measured
catalog level spread remains a separate firmware calibration defect.

## Disposition

**Passed.** After the operator changed only MOTU input gains 1 and 2 from
`31 dB` to `0 dB`, both synchronized captures completed:

| CC 7 | Captured peak L/R | Transfer L/R | Render / callback / non-render |
| ---: | ---: | ---: | ---: |
| 8 | `0.006378` / `0.006346` | `0.131609` / `0.130949` | 22% / 42% / 23% |
| 16 | `0.012727` / `0.012658` | `0.131310` / `0.130598` | 22% / 41% / 23% |

The doubled-level peak ratios were `1.995453` left and `1.994642` right. The
four measured transfer values lie within `0.11`–`0.16`, agree across channels
within approximately `0.05 dB`, and reproduce the 2026-07-30 reference near
`0.133`. Compared point-for-point with the preceding `31 dB` captures, the
measured reduction is `31.14`–`31.15 dB`.

Each run produced 14 complete matched reports, reached eight active voices,
and had zero movement in CC 99, 105, 106, 107, or 114. Both WAVs contained zero
non-finite or full-scale samples, sample-time gaps, null callbacks, dropped
frames, or dropped records. DC means rounded to zero. Seed 2 remained normally
enumerated at unchanged session `7452198983988`.

The controlled intervention accounts for the complete transfer drift. The
clipping seen in the rejected product checkpoint occurred at the MOTU input
before Bitwig and does not indicate instability in either Seed or engagement
of the firmware limiter. MOTU inputs 1 and 2 remain at `0 dB` as the restored
measurement baseline. Relative four-Machine firmware level remains a separate
gate.

Artifacts:

- `artifacts/seed1-analog-transfer-zero-gain/modaline-cc7-08/`
- `artifacts/seed1-analog-transfer-zero-gain/modaline-cc7-16/`
