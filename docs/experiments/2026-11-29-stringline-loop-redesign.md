# Stringline loop redesign

**Date:** 2026-11-29
**Status:** host candidate passed; **nothing installed on hardware and nothing
heard**. Render load on a Seed, level by ear, and the sound of every changed
control are all still owed.

This source was installed on Seed 1 on 2026-11-30. What that established, and
what it did not, is in
[the installation record](2026-11-30-seed1-candidate-install.md).

## Question

Can Stringline's loop be rebuilt inside its existing eight parameters, its
4 KiB delay line, and its resident sizes so that:

1. CC 17 stretches the partials the way bending stiffness does, without moving
   the fundamental;
2. Damping removes a partial at a rate set by that partial's frequency, not by
   the note it happens to belong to; and
3. the octave below 47 Hz plays,

while eight voices stay under the catalog's most expensive Machine on the host
and the eight-voice peak a listener previously accepted is preserved?

## Thesis

**Sound and gesture.** A plucked string whose three loop controls each mean
one physical thing across the whole keyboard: how long it rings, how fast its
treble dies, and how stiff it is. Stiffness runs from a wire through a piano
string to a struck bar, and is the Machine's route to inharmonic,
bell-leaning plucks that Modaline reaches through independent modes instead.

**Mechanism.** One trip round the loop is one period. The loop holds a delay
line, a scalar gain, a one-pole low-pass, and four equal first-order all-pass
sections.

- *Decay* is the scalar gain: `ln(1000) / Decay` nepers per second shared by
  every partial.
- *Damping* adds `loss * f^2` nepers per second. A one-pole with pole `p` has
  squared magnitude `1 / (1 + 4 D sin^2(w / 2))` with `D = p / (1 - p)^2`, so
  under its corner it costs `D w^2 / 2` nepers per trip. A trip lasts one
  period, which gives `D = loss * rate * period / (2 pi^2)`: the pole is
  re-derived for every note. `loss = 3e-7 * 1000^damping` in 1/s per Hz².
- *Inharmonicity* is the stiffness coefficient `B = 0.01 * amount^3`. A stiff
  string's partial `n` sits at `n f0 sqrt(1 + B n^2)`, normalised here so the
  first partial stays on the note, which is a loop whose phase lag is
  `P w - B P^3 w^3 / (8 pi^2)`. One all-pass section with
  low-frequency delay `k` has lag `k w - (k^3 - k) w^3 / 12`. Matching the
  cubic term across four sections gives `k^3 - k = 12 B P^3 / (32 pi^2)`. The
  sections' delay at the fundamental comes off the line, the line is rounded
  to whole samples, and the remainder goes back into `k`. The cascade is
  therefore also the loop's fractional delay; the linear interpolator, and the
  pitch-dependent loss it added, are gone.
- A period longer than the line runs the loop at half rate. The loop is
  linear, so nothing aliases inside it; the output is rebuilt with the
  four-point cubic `(-1, 9, 9, -1) / 16`.

**Why a cheaper chain is not enough.** The previous loop was the cheaper
chain: one fixed one-pole per trip and one all-pass. Its measured defects are
the control below.

**Player's controls.** Unchanged in number, name, CC, range, and protocol
payload. Excitation, velocity law, pickup comb, noise identity, and level
calibration are untouched.

**Note, velocity, transition.** Coefficients are prepared once per note,
including bent pitch, and never move while it sounds, so there is nothing to
smooth and no time-varying filter in the loop. Release remains a no-op.

**Expected failure modes.** Stretch that stops following the stiff-string law
above the partials four sections can reach; images above 12 kHz in the
half-rate octave; damping that undershoots the square law where the one-pole's
loss turns logarithmic.

**Budget.** Per voice and sample: one line read, one one-pole, one gain, four
all-pass sections of two multiplies each, one line write, one pickup read, one
activity follower. Per voice state: 104 bytes on the host and 96 on Arm,
inside the unchanged `VoiceSlot`.

## Control: the previous loop

Measured from the loop this replaces (the working tree before this change,
which already carried the tuning correction recorded in
[the host review](2026-11-29-host-review-candidates.md)).

Fundamental T60 in seconds, previous loop / this loop:

| Program | note 60 | note 72 | note 84 | note 96 |
|---|---:|---:|---:|---:|
| Tautwire (Damping 0.48, Decay 1.55 s) | 1.187 / 1.376 | 0.449 / 1.030 | 0.079 / 0.515 | 0.012 / 0.173 |
| Structure defaults (0.35, 2.0 s) | 1.588 / 1.875 | 0.663 / 1.579 | 0.123 / 0.970 | 0.018 / 0.384 |
| Lightest (0.0, 8.0 s) | 5.718 / 7.814 | 1.950 / 7.305 | 0.327 / 5.798 | 0.047 / 3.185 |

With Damping at zero and Decay at its 8 s maximum the previous loop could not
hold C6 for a third of a second or C7 for fifty milliseconds. Its damping
filter was fixed per trip, and a high note makes more trips per second.

CC 17 moved no partial by a cent once the fundamental was compensated, and in
the opposite direction to a stiff string. Notes 0–30 did not prepare; the
lowest playable note was 31 (G1, 49 Hz).

## Fixture and gates

- **Source state:** `main` at `05bd62cb2b50` plus the dirty worktree, which
  includes the host-review candidates and this change.
- **Submodules:** libDaisy `9498417add4a`; TinyUSB `dae3f9a366bf`. Unmodified.
- **Compilers:** Apple clang 21.0.0, host Release; Arm GNU Toolchain
  15.2.Rel1 for firmware.
- **Reference:** `tools/stringline_reference.cpp`. It designs the same
  topology in double precision by bisection, sharing no code with the
  firmware; solves that network's loop phase for each partial; takes its decay
  rate from loop magnitude over group delay; and estimates the same quantities
  from the rendered voice with a Hann-windowed spectrum. `--self-test` runs
  the gates and is part of `make test`.
- **Level:** `catalog_level_probe`, `catalog_velocity_probe`, and
  `factory_program_probe`, unchanged, against their output before the change.
- **Cost:** `render_benchmark`, `catalog_activation_breakdown_benchmark`,
  `stringline_replacement_benchmark`, and `catalog_callback_benchmark`. The
  last three were also built at `-O3` against a copy of the tree holding the
  previous `stringline.hpp`.
- **Not attempted:** any flash, DFU, capture, or listening step.

Gates declared in the reference tool:

| Gate | Threshold |
|---|---|
| Fundamental against equal temperament, notes 19–108, eight control corners | ≤ 1 cent |
| Measured partial against the network's prediction, partials 2–8 | ≤ 1.5 cents |
| Network against the stiff-string law, partials 2–4, where the law asks 2–60 cents | within 25% |
| Stretch against CC 17, partials 2 and 3, four notes | monotonic over all 128 values |
| Fundamental T60, measured against network, and network against specification | ≤ 3% each |
| One frequency reached as partials 16, 8, 4, and 2 of notes three octaves apart | spread ≤ 15% |
| Harmonic level across the half-rate boundary, noise removed | ≤ 1 dB |
| Energy above 12 kHz against below, half-rate note | ≤ −50 dB factory, ≤ −25 dB brightest |
| Firmware coefficients against the reference design | pole 2e-6, stretch 0.2%, gain 1e-6 |

Two gates were restated after the first run, and neither restatement is a
pass of the original:

- The damping gate first asked every note to be within 8% of `loss * f^2`. At
  Damping 0.5 the lowest note is 11.4% slow, because a one-pole's loss is
  `ln(1 + 4 D sin^2)` and not its small-signal quadratic. That is a property
  of the topology. The gate now asks for a 15% spread and reports the shortfall.
- The half-rate boundary was first compared by band energy. It failed for two
  reasons unrelated to the loop rate: every pitch owns a different noise
  burst, and harmonics cross a fixed band edge from one note to the next. It
  now compares the level of individual harmonics with the noise removed.

## Observed

### Reference

| Measurement | Result | Gate |
|---|---|---|
| Fundamental, worst of eight corners | −0.147 cents (Damping 1.0, note 48); ≤ 0.05 elsewhere | Passed |
| Partial, measured against network | 0.00 cents | Passed |
| Network against stiff-string law, low partials | 19% short at worst | Passed |
| Stretch monotonic in CC 17 | yes | Passed |
| Fundamental T60, measured against network | 0.4% | Passed |
| Fundamental T60, network against specification | 2.0% | Passed |
| 987.8 Hz partial across three octaves | spread 10.8% | Passed |
| Same, against `loss * f^2` | 11.4% slow at worst | Passed as restated |
| Harmonic step, note 30 (half rate) to 31 | 0.34 dB; 31 to 32 is 0.33 dB | Passed |
| Image, note 28, factory voicing | −80.0 dB | Passed |
| Image, note 28, brightest voicing | −30.8 dB | Passed |
| Coefficients | pole 1.2e-7, stretch 4.4e-5, gain 4.3e-8; every line length equal | Passed |

Partials at note 48, cents sharp of the harmonic series, as stiff-string law /
network / measured:

| CC 17 | B | n = 2 | n = 3 | n = 4 | n = 6 | n = 8 |
|---:|---:|---|---|---|---|---|
| 0.25 | 1.6e-4 | 0.4 / 0.4 / 0.4 | 1.1 / 1.1 / 1.1 | 2.0 / 2.0 / 2.0 | 4.7 / 4.4 / 4.4 | 8.5 / 7.6 / 7.6 |
| 0.50 | 1.25e-3 | 3.2 / 3.1 / 3.1 | 8.6 / 8.0 / 8.0 | 16.1 / 14.4 / 14.4 | 37.0 / 30.3 / 30.3 | 65.5 / 48.1 / 48.1 |
| 0.75 | 4.2e-3 | 10.8 / 10.1 / 10.1 | 28.6 / 25.6 / 25.6 | 52.9 / 44.5 / 44.5 | 118.7 / 86.6 / 86.6 | 203.3 / 126.9 / 126.9 |
| 1.00 | 1.0e-2 | 25.3 / 23.5 / 23.5 | 66.0 / 57.5 / 57.5 | 119.9 / 96.8 / 96.8 | 257.6 / 174.7 / 174.7 | 419.6 / 239.8 / 239.8 |

Notes 24 and 72 agree with note 48 to within seven cents in every cell: the
stretch is a function of partial number, not of pitch.

For comparison at full rate, a note a semitone above the boundary carries
−97.5 dB (factory) and −40.6 dB (brightest) above 12 kHz of its own.

### Level (D-035)

`catalog_level_probe`, dry centre row, eight held voices:

| | Peak L / R | RMS L / R | Samples over 0.92 |
|---|---|---|---:|
| Previous loop | 0.090831 / 0.111794 | 0.001667 / 0.002173 | 0 |
| This loop | 0.090779 / 0.114625 | 0.001826 / 0.002289 | 0 |

Catalog peak spread 9.64 dB before and after, against the 12 dB gate.
`kStringlineOutputCalibration` stays 1.8.

`catalog_velocity_probe`: zero peak, RMS, and energy reversals at one and
eight voices, before and after. `factory_program_probe`: Tautwire one voice
peak 0.054570 (unchanged), eight voices 0.155359 (was 0.155077); Low Loom one
voice peak 0.065320 (unchanged).

Per note, one voice, both factory Programs, notes 31–106 in steps of three:
the peak is identical to the previous loop at 41 of 52 notes and up to 3.2 dB
lower at the other 11, all at or above note 70. RMS over twelve seconds
differs by at most 2.1 dB. Each pitch's noise burst makes adjacent notes
differ by more than that in both loops.

### Cost

`render_benchmark`, host, median ns per frame:

| Voices | Previous | This | Change |
|---:|---:|---:|---:|
| 1 | 8.406 | 9.635 | +15% |
| 4 | 18.042 | 24.042 | +33% |
| 8 | 30.042 | 43.094 | +43% |

In the same run eight Phasine voices cost 37.8, Modaline 65.4, and Glassine
125.3.

`catalog_activation_breakdown_benchmark`, p50 ns per eight-voice boundary:

| | Previous | This |
|---|---:|---:|
| Prepare, Stringline | 674 | 1,020 |
| Activate, Stringline | 610 | 240 |
| Prepare, Modaline (unchanged code) | 2,224 | 2,072 |

`stringline_replacement_benchmark` p50: Modaline → Stringline 667 → 708 ns;
Stringline → Stringline 375 → 416 ns. `catalog_callback_benchmark` p50: fresh
event 1,486 → 1,670 ns; pending event 1,053 → 1,360 ns.

### Sizes and images

| | Previous | This |
|---|---:|---:|
| `PreparedStringlineVoice` | 52 | 40 |
| `StringlineVoice`, host / Arm | 96 / 88 | 104 / 96 |
| `PreparedVoiceStart` | 496 | 484 |
| `VoiceSlot`, host / Arm | 1,400 / 1,384 | 1,400 / 1,384 |
| `Engine`, host | 20,360 | 20,360 |
| `EngineStorage` | 36,864 | 36,864 |

Firmware images, **built only**, never written to a device:

| Target | Bytes | BIN SHA-256 | Before this change |
|---|---:|---|---:|
| `firmware-usb-boot-sram` | 169,348 | `b26b27be1ce1eccaeb0dcd172eb18bce613dee18a1c03eb3ff9141c13b94987b` | 167,652 |
| `firmware-analog` (`BOOT_SRAM`) | 194,304 | `482487a81d061086ae19de809100c0a9b572f3a505b81ad262b0f5b57fc447e8` | 192,576 |
| `firmware-machine2-boot-sram` | 86,516 | `eb339b01501aeb292b6acaaef06350742cae1ba57e991e20148ccef683f9c984` | identical |

Analog image regions: DTCMRAM 77,200 bytes of 128 KB, unchanged; SRAM 194,304
bytes of 480 KB. The first build linked a tangent routine and its argument
reduction and grew the image by 5,832 bytes; taking the tangent as sine over
cosine, both already linked, brought that to 1,696.

`make firmware-usb-direct` and `make firmware-standalone` still do not link.
They overflow 128 KiB by 38,020 and 5,260 bytes; before this change it was
36,180 and 3,204.

`render_demo` output is now SHA-256
`753a51817bc1eed20e92e5a2229ca6ff4c4faf2eb630dba25928486c26c06c24`.

### Gates

`make test` 25/25; the ASan/UBSan suite 25/25 with no report;
`make controller-test` 4/4 with no project warning; `git diff --check` clean.

## Inference

- The firmware builds the designed network. Partials, decay, and coefficients
  agree with an independent double-precision design to well inside what can be
  heard.
- The network is close to a stiff string for the low partials and short of it
  above them. Four sections stay within a quarter of the law through the fifth
  partial at full CC 17 and through the eighth at a tenth of that stiffness.
  Past that the stretch levels off. It is bounded and monotonic, not exact.
- Damping is now a property of frequency. At Damping 0.5 the same partial
  decays within 11% on notes three octaves apart; under the previous loop the
  same comparison spans a factor of eight. The one-pole limit grows with the
  control: at full Damping 523 Hz takes 97 ms to fall 60 dB as the
  fundamental of note 72 and 168 ms as the eighth partial of note 36, where
  the law asks 84 ms for both. Those two figures are computed from the
  network, not measured from a render.
- The half-rate octave is continuous with the notes above it in level and in
  harmonic balance. Its image is negligible for the factory voicing and about
  10 dB above a full-rate note's own treble at the brightest legal setting.
- Peak level is unchanged because excitation and pickup are unchanged. RMS
  rises by under 1 dB at eight voices because upper notes ring longer.
- Stringline was the cheapest Machine on the host and is now the second
  cheapest, behind Phasine. Scaling its hardware 11% render figure by the host
  ratio suggests about 16%, under Glassine's 23–28%. **That is an estimate
  from a different processor, not a measurement.**

## Unresolved

- **Nothing here has been heard.** The level is unsettled under D-035 until it
  is.
- **Factory Programs were not revoiced, and they will not sound the same.**
  Damping 0.48 on Tautwire matches the previous loop's treble decay near notes
  43–48, the middle of its register; below that it is somewhat darker than
  before and above it brighter and longer. Low Loom's Damping of 0.72 is
  heavier than before across its low register: at note 36 a 500 Hz partial
  lasts 0.60 s where it lasted 1.2 s. A Damping near 0.57 reproduces the
  previous decay profile at note 36. Whether to revoice is a listening
  decision.
- **Render and callback load on a Seed are unmeasured.**
- **The half-rate loop is a rate change inside a Structure.** When this
  record was written, `AGENTS.md` and the charter said the engine stays at
  48 kHz and named selective *oversampling* as the only permitted exception.
  This is the opposite direction, with filtering and cost evidence above.
  **Resolved 2026-11-29:** the owner accepted it, recorded as D-040. The
  octave's sound and its load on a Seed stay unresolved with everything else
  here.
- **The activity follower** starts at one and takes 0.56 s to reach its
  threshold whatever the string does, so no Stringline voice frees sooner.
  This predates the change and was not altered.
- **The loop's zero-frequency mode** still decays at the Decay rate and still
  reaches the output through the sum comb, as before.
- Preparation uses more transcendental calls than before. On the host it is
  half of Modaline's; on the Cortex-M7 it is unmeasured.

## Gate table

| Condition | Result |
|---|---|
| Reference gates, as declared | Passed, two as restated above |
| Eight-voice peak within the catalog spread gate, no limiter engagement | Passed |
| Velocity relation: zero reversals at one and eight voices | Passed |
| Eight voices below the catalog's most expensive Machine on host | Passed |
| Resident sizes within their ceilings | Passed |
| Host, sanitizer, controller, and boot-managed firmware builds | Passed |
| 30% render headroom, `CC 103` / `CC 106`, eight voices | Not run |
| `CC 100` complete callback at or below 70%, analog | Not run |
| Limiter engagement and listening at eight voices | Not run |
| Pitch against a reference across the keyboard, on hardware | Not run |
| Listening to CC 16 and CC 17 across their ranges | Not run |

## Decision

Accepted as **source**. It is not an accepted image and not a fix.

1. **Narrow conclusion:** on the host, the redesigned loop is in tune,
   stretches partials monotonically toward the stiff-string law, damps by
   frequency, plays from G0, holds the previous peak level, and costs less
   than Modaline.
2. **Not established:** how it sounds, what it costs on a Seed, and whether
   the factory Programs still say what they were voiced to say.
3. **Stronger:** that CC 17 and Damping were limited by topology and
   parametrization, not by the delay-loop idea. **Weaker:** that the bass
   limit needed more memory.
4. **Next smallest experiment:** install through the guarded targets, record
   identity, and run the eight-voice Stringline fixture for `CC 103`, `CC 100`,
   and limiter engagement while listening to Tautwire and Low Loom against a
   capture of the installed image.
5. **Should change:** source and documentation, as here. Device state changes
   only in that session. `AGENTS.md`, the charter, and the Structure skill
   now carry D-040, following the owner's acceptance of the half-rate loop.
