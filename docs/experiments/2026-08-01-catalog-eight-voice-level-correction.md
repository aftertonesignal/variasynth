# Catalog eight-voice level correction — 2026-08-01

## Question

Does reducing only the product-seam Modaline level calibration from `6.0` to
`4.0` bring the exact default held-eight catalog fixture within its declared
12 dB peak-spread gate without limiter engagement, numerical failure, or a
listener regression?

This experiment is separate from the MOTU input-gain correction. The external
capture path is restored to its historical transfer at 0 dB input gain; this
change addresses only relative firmware level among the four Machines.

## Control

At source `8a3025bb4a568f9c133e72ef194504977e47a4dc`, the exact product fixture
implemented by `midi_probe --hold-seconds 8 --held-voices 8` renders on host:

| Machine | Peak | RMS | Samples above 0.92 |
| --- | ---: | ---: | ---: |
| Modaline | `0.615462005` | `0.024753027` | 0 |
| Stringline | `0.119677313` | `0.001759364` | 0 |
| Phasine | `0.361600786` | `0.011898941` | 0 |
| Glassine | `0.109477267` | `0.031041328` | 0 |

Every row reached eight correctly selected voices, remained finite, and
returned to zero. The largest-to-smallest peak ratio is approximately `5.62`,
or `15.0 dB`, against the predeclared `12 dB` gate.

The same probe was compiled against the complete engine and Structure source
at `effc0d8983dbd7d85a215e13660d395dd3dbcd67`, the commit that installed the
current Glassine calibration. All four peak and RMS values reproduced bit for
bit. The present spread is therefore not a later product-engine seam
regression. Earlier source comments citing Stringline near `0.790` and
Glassine near `0.570` came from a different measurement context and do not
describe this exact product fixture.

## Candidate derivation

Glassine has the smallest peak but the largest RMS because it sustains. Raising
it merely to equalize transient peak would undo the listening-based correction
that stopped sustained polyphony from running hot. Stringline and Glassine are
therefore held unchanged.

Modaline output is linear in its product-seam calibration. A multiplier no
greater than approximately `4.25` is required for its peak to remain within
12 dB of the fixed Glassine peak. The single candidate is `4.0`, which predicts:

- Modaline peak approximately `0.410308` and RMS approximately `0.016502`;
- no change at all to the other three Machine renders; and
- catalog peak ratio approximately `3.75`, or `11.47 dB`.

The extra half-decibel margin prevents measurement rounding from becoming the
gate. No alternate multiplier will be tried within this experiment.

## Host gates

- The probe reproduces the exact eight notes, Parts, velocities, lead time,
  eight-second hold, and cleanup used by the hardware runner.
- Every Machine reaches eight voices of the requested Structure and returns to
  zero after cleanup.
- Both channels remain finite and contain zero samples above the `0.92`
  firmware limiter threshold.
- Largest-to-smallest peak spread is no greater than `12 dB` across all eight
  Machine/channel peak values.
- Modaline lands between `0.39` and `0.43`; Stringline, Phasine, and Glassine
  retain their control peak and RMS values bit for bit.
- The level probe is a CTest gate, and the complete Release and ASan/UBSan host
  suites pass.
- Product and analog `BOOT_SRAM` firmware builds complete, with no warning or
  whitespace failure.

## Hardware checkpoint

Only after all host gates pass, build one new product boot bundle, record its
source and image identity, and program only Seed 1 through the guarded
boot-managed path. Seed 2 remains the protected normal witness.

With MOTU inputs 1 and 2 fixed at `0 dB`, run the four default held-eight
captures in the fixed order Modaline, Stringline, Phasine, Glassine. Require:

- the same diagnostic, load, transport, fault, and final-zero gates as the
  rejected product checkpoint;
- zero full-scale captured samples and no audible flattening;
- largest-to-smallest stereo captured peak spread no greater than `12 dB`;
  and
- listener confirmation that no Machine is materially wrong in level or
  bandwidth.

If any row fails objectively or by listening, restore and attest the existing
rollback bundle once. A pass permits the broader product lifecycle checkpoint
to resume from a newly declared clean start; it does not retroactively credit
the earlier failed run.

## Disposition

**Mixed result; candidate retained by explicit operator decision.** The sole
`4.0` candidate produced on the host:

| Machine | Peak L/R | RMS L/R | Above 0.92 | Selected / final zero |
| --- | ---: | ---: | ---: | ---: |
| Modaline | `0.410308033` / `0.410308033` | `0.016502017` / `0.016502017` | 0 / 0 | yes / yes |
| Stringline | `0.119677313` / `0.119677313` | `0.001759364` / `0.001759364` | 0 / 0 | yes / yes |
| Phasine | `0.361600786` / `0.361600786` | `0.011898941` / `0.011898941` | 0 / 0 | yes / yes |
| Glassine | `0.109477267` / `0.109477267` | `0.031041328` / `0.031041328` | 0 / 0 | yes / yes |

The largest-to-smallest ratio was `3.747883`, or `11.475721 dB`, and the
three unchanged Machines reproduced their control metrics bit for bit. The
probe is now CTest coverage. Release and ASan/UBSan suites passed 13/13;
Phasine trajectory self-test and the complete render benchmark passed.

Direct USB firmware and analog `BOOT_SRAM` firmware both built. The analog
image remained 140,284 bytes, resolved `.isr_vector` at `0x24000000`, `.text`
at `0x24000298`, and entry at `0x24011095`, and passed the layout verifier.
After commit `4f6e603ada98f167919eeefe402df12bc6077e1f`, the exact verified
product bundle is
`build/boot-bundles/8c20191d011ab48805f5efe466008b388c7eeff9fbcae463dedcec90a31e82c8`:

- BIN `8c20191d011ab48805f5efe466008b388c7eeff9fbcae463dedcec90a31e82c8`;
- ELF `ce446a50efb70775e64e6bf77dba48fd91bc30c3635d42152523706abdc0df1d`;
  and
- normalized map
  `e3a3a840190701359f16ed7752a8e90eba4c9111c9a3b1d85ecd7cfba1f0e3c2`.

The bundle carries padded-region CRC `0xc87ab269` over 196,608 bytes. A first
packaging invocation supplied a 63-character payload hash and refused before
creating a bundle or reaching any device path. The corrected exact-hash
invocation passed every bundle verifier.

With Seed 2 normal as the protected witness, the real preflight passed and
wrote nothing. The guarded write then programmed only Seed 1 at QSPI
`0x90040000`. The first boot produced three matching `0xc87ab269` frames; a
probe expecting rollback CRC `0x230235d2` repeatedly refused. Eight passive
reports then showed zero voices, 1% maximum render and complete-callback load,
and no named fault movement.

At MOTU inputs 1 and 2 fixed at `0 dB`, the exact four hardware fixtures
produced:

| Machine | Captured peak L/R | Captured RMS L/R | Max render / callback / non-render | Result excluding spread |
| --- | ---: | ---: | ---: | --- |
| Modaline | `0.053686` / `0.053396` | `0.001664` / `0.001655` | 22% / 41% / 22% | pass |
| Stringline | `0.016068` / `0.015981` | `0.000169` / `0.000168` | 11% / 20% / 8% | pass |
| Phasine | `0.058538` / `0.058225` | `0.001139` / `0.001133` | 16% / 22% / 7% | pass |
| Glassine | `0.014617` / `0.014539` | `0.003146` / `0.003129` | 35% / 52% / 18% | pass |

Every fixture emitted 14 complete reports, reached exactly eight voices of the
requested Machine, and ended at zero. No queue-overflow, rejected-write,
deadline, service-limit, mismatch, or non-finite counter advanced. The
captures contained no non-finite or full-scale sample, no sample above `0.92`,
no timestamp gap, no null callback, and no capture overflow.

The strict cross-catalog peak gate did **not** pass. Exact `ffmpeg astats`
values put Phasine at `-24.651301` / `-24.697769 dBFS` and Glassine at
`-36.702855` / `-36.749165 dBFS`, a per-channel spread of `12.051554` /
`12.051396 dB`: approximately `0.052 dB` over the declared `12 dB` limit.
That result is not rounded into a pass.

The listener judged all four captures high quality and usable. All sounded a
little low; Phasine seemed slightly quiet despite having the largest measured
transient peak, while Glassine had the smallest peak and the largest RMS in the
catalog. The listener requested no further level change for now. This confirms
that cross-Machine peak equality alone is not a perceptual loudness measure
across struck, plucked, short synthetic, and continuously excited envelopes.
It does not erase the numerical gate miss.

The predeclaration called for rollback on any objective miss. After the exact
miss and listening result were reported, the operator explicitly chose **no
rollback**, retained the candidate, and directed development to continue.
Accordingly, this experiment does not unqualifiedly pass and does not accept a
new peak-only calibration rule. It closes as: host gates pass; every individual
hardware safety, load, transport, audio, lifecycle, and listening gate passes;
the declared catalog peak-spread gate fails narrowly; candidate retained by an
explicit documented exception; further level adjustment deferred.

The final proof again produced three matching `0xc87ab269` frames and eight
passive reports at zero voices, 1% maximum render and callback load, with no
named fault movement. Seed 1 remained normal as `Variasynth Analog`, session
`8569012615773`. Its volatile Part selections were all Glassine after the last
fixture. Seed 2 remained normal and untouched on Machine 2 Alpha
`4c2fe60b...0d2`, session `7452198983988`.

After this proof and the keep decision, the user disconnected both Seeds to
end the hardware session. Neither device is currently enumerated. The image,
session, and volatile-Part statements above are the last observed connected
state, not a live witness for the next session.

Raw evidence is retained under
`artifacts/seed1-catalog-level-correction/`. The WAV and raw diagnostic
SHA-256 pairs are:

- Modaline: `4706e64e163df2276ae779778772b7a3893d794f749ed218af4a0057c8a05b2d`
  / `7b73c84464e45d5486108bb2f31c503d9e19c24c2302ded64449555034b19e6c`;
- Stringline: `fadbf906a01da7c850dfa8860d805dfcad835d04bd9077589a639d8cec78bf22`
  / `552c9f363f0e76bb3bdfb396370224908936759fcd04f94a49730e76c52ed598`;
- Phasine: `336b3f23469520f2fead4fffccd05bdc8cb42cc86ba446c00c3a29d761323f9a`
  / `83109cd5e49b25fadfaf8682fe1d1690285f26c7e440a41857fd49ca9e61766a`;
  and
- Glassine: `ddb3599e693d6ebd5f24410201f6014b996d168eb1479cebcfeb27886780865b`
  / `9a67122ff2c7d66e27d46f23e8f06554f000e27298556b2dbbf039a92d5b2be3`.
