# Catalog dynamics and velocity-response audit

**Status:** Stringline correction accepted; common control remains deferred

**Repository entry:** `e49ada0`

**Baseline probe source:** `c5e661d`

**Correction entry:** `3604aef`

**Accepted source:** `dd89239`

**Hardware:** out of scope; neither Seed may be contacted

## Question

Do the four accepted Machines share enough meaning in MIDI note velocity for
one small next-strike response control, or would that control hide materially
different excitation and lifecycle behavior behind a misleading common name?

This is an audit before an implementation decision. A common amplitude ADSR is
not a candidate. Modaline and Stringline must remain finite strikes with natural
tails, Phasine must retain its own amplitude envelope, and Glassine must remain
a gated friction exciter with a physical release.

## Entry-state inventory

The following are source observations, not proposed behavior.

| Machine | Velocity law | Amplitude or excitation lifecycle | Note-off and termination |
| --- | --- | --- | --- |
| Modaline | `0.5 * velocity / sqrt(contact_samples)` scales the finite contact excitation; velocity also participates in the deterministic noise seed | squared raised-parabola contact lasting 0.25–12 ms; body decay is set by modal pole radii | ordinary note-off is a no-op; deactivates after contact completion and total modal energy below `1e-18` |
| Stringline | `0.55 * velocity` scales the finite filtered pluck burst; velocity also participates in the deterministic noise seed | squared raised-parabola excitation whose duration follows period and hardness; loop loss provides decay | ordinary note-off is a no-op; deactivates after excitation and the output energy follower falls below `2e-5` |
| Phasine | `level * velocity * 0.5` scales oscillator output after its amplitude envelope | 60 dB-time ADSR: default 2 ms attack, 550 ms decay, zero sustain, 200 ms release | gated; note-off enters release; zero-sustain voices also free once they have sounded and amplitude returns below `1e-4` |
| Glassine | `0.02 + 0.20 * pressure * velocity` scales friction drive, leaving a deliberate nonzero contact floor | fixed 45 ms bow take-up while gated; fixed 90 ms bow release; modal poles govern the residual body tail | gated; note-off releases the bow; deactivates after release and total modal energy below `1e-12` |

All four Structures clamp velocity to `[0, 1]`. MIDI note-on velocity zero is
decoded as note-off before preparation. The existing common filter contour also
multiplies its next-strike depth by normalized velocity. Common CC 7 level is a
separate live physical-slot gain and must not be conflated with velocity.

## Baseline measurement

Add a deterministic host probe that renders each Machine at MIDI velocities
`1, 16, 32, 48, 64, 80, 96, 112, 127` under two fixtures:

1. one C4 voice; and
2. the accepted eight-note, four-Part catalog-level chord with one common
   velocity applied to every note.

Use each Machine's reset Program, exact filter bypass, centre pan, default
level, 48 kHz, a two-second measurement window, and explicit cleanup between
rows. Glassine remains held for the window; Phasine receives note-off only
after the window; Modaline and Stringline ring naturally. Record peak, RMS,
integrated square energy, limiter crossings, non-finite samples, active-slot
state, and a deterministic sample hash. Normalize peak, RMS, and energy within
each Machine and voice-count fixture to its velocity-127 result.

The probe must fail if a row is non-finite, crosses the `0.92` limiter
threshold, does not start the requested voice count, fails cleanup, or changes
across two identical executions. Baseline monotonicity is reported rather than
predeclared as a pass gate because Modaline and Stringline deliberately choose
a different deterministic noise sequence for each velocity.

## Baseline result

The declared probe ran at `c5e661d`:

```sh
cmake -S . -B build/host -DCMAKE_BUILD_TYPE=Release
cmake --build build/host --parallel --target catalog_velocity_probe
build/host/catalog_velocity_probe \
  > /tmp/variasynth-catalog-velocity-baseline.txt
shasum -a 256 /tmp/variasynth-catalog-velocity-baseline.txt
```

The raw report SHA-256 was
`df58c1f2a71ea2050199ab0ddb56e580d1f90c8f14aa8b647d697f6c69c11fc4`.
All 72 rows, each rendered twice internally, were bit-deterministic, finite,
limiter-clean, started the requested one or eight voices, and returned to zero.

The response itself separated into three cases:

| Machine | One-voice reversals peak / RMS / energy | Eight-voice reversals peak / RMS / energy | Disposition |
| --- | ---: | ---: | --- |
| Modaline | 0 / 0 / 0 | 0 / 0 / 0 | coherent over the declared samples |
| Phasine | 0 / 0 / 0 | 0 / 0 / 0 | exact linear gain law over the declared samples |
| Glassine | 1 / 0 / 0 | 0 / 0 / 0 | physical nonlinear peak variation; integrated response remains monotonic |
| Stringline | 2 / 3 / 3 | 2 / 1 / 1 | failed as a reliable dynamics relationship |

Stringline's one-voice velocity-112 row measured peak `0.039062820`, RMS
`0.001532057`, and energy `0.000009389`. Velocity 127 fell to peak
`0.033915248`, RMS `0.000913120`, and energy `0.000003335`. The softer strike
therefore had 1.68 times the RMS and 2.82 times the integrated square energy of
the maximum-velocity strike. This is too large to describe as local peak
variation.

The source explains the result. Stringline multiplies excitation by velocity,
but also derives a new noise seed from that velocity. With default noise mix
`0.85`, the changed burst realization can dominate the intended gain change.
The response is deterministic but not reliably dynamic.

## Disposition and bounded correction

Do not implement common Velocity Response on this baseline. A curve that
transforms velocity before Stringline chooses its seed would remap the random
burst as well as its gain and could not promise the response its name implies.
The common control remains a future hypothesis, not an accepted requirement.

Correct Stringline first. Derive its deterministic noise identity from pitch
alone so one note retains one stochastic excitation shape. This does not remove
an existing per-hit variation behavior: the current engine already reproduces
an identical burst for repeated note and velocity. Velocity continues to own
the documented `0.55 * velocity` excitation scale.

The first fixed-identity candidate passed every objective relationship, but its
listener comparison exposed an overcorrection. The entry staircase had more
perceived dynamics and changed tone between strikes; the fixed-identity
candidate rose much more consistently but sounded smoother and less dynamic.
The exact normalized host files were:

| Fixture | SHA-256 | Raw peak | Offline normalization |
| --- | --- | ---: | ---: |
| velocity-dependent seed entry | `e625eb6477a9316f25dbfc609f936ac41424939e7f244c386141013429b4790c` | `0.0390628` | `16.6399` |
| fixed pitch-only seed candidate | `10ea6880fe1a2eb0f4635602e9c12ad178dd7df74fb765ff7953b91403cf41d2` | `0.0481226` | `13.5072` |

Observation: the first file's tone variation was audible, but its level change
was not orderly. The second file's level was orderly, but its timbre no longer
carried enough velocity gesture. Inference: velocity-dependent random identity
was supplying accidental timbre variation. Removing it is necessary for level
coherence but insufficient for the musical result.

The revised candidate keeps the pitch-only seed and gives velocity an explicit,
continuous plectrum-hardness relationship:

```text
effective_hardness = programmed_hardness * (0.35 + 0.65 * velocity)
```

Maximum velocity therefore retains the Program's exact hardness. Softer
strikes lengthen and low-pass the excitation burst through Stringline's
existing hardness law; harder strikes become shorter and brighter. This is a
designed physical relationship rather than a new random draw. It adds no new
parameter or controller and remains next-strike state. Modaline remains
unchanged because both its one- and eight-voice measured curves were monotonic;
any later common response proposal must revisit its seed semantics explicitly.

The correction is accepted only if:

1. Stringline peak, RMS, and integrated energy have zero reversals in both the
   one- and eight-voice declared fixtures;
2. a scale-independent first-difference brightness proxy is recorded for every
   row, and velocity 127 is at least 5% brighter than velocity 16 in the
   one-voice fixture;
3. Modaline, Phasine, and Glassine retain their exact baseline sample hashes;
4. every row remains deterministic, finite, limiter-clean, starts the requested
   voice count, and returns to zero;
5. the full Release and separate ASan/UBSan host suites pass;
6. the accepted catalog-level and lifecycle fixtures remain clean;
7. the change adds no render-reachable work, storage, call, or division; and
8. reproducible BOOT_SRAM USB and analog builds pass resolved placement checks.

Render the revised host Stringline velocity staircase against both earlier
files. The listener gate is that rising velocity reads as a consistent rise in
strike strength while retaining a clear, orderly soft-to-hard timbre change,
without a new click or unstable burst. The fixed-identity candidate is rejected
if the revised candidate satisfies both halves of that gate. Do not recalibrate
the catalog unless the existing eight-voice limiter or level gate fails.

## Accepted Stringline correction

Source `dd89239` implements exactly the declared relation. Stringline now
derives one deterministic noise identity from MIDI pitch alone. Normalized note
velocity retains its existing linear excitation-amplitude law and additionally
scales the Program's hardness from 35% at zero velocity to 100% at maximum
velocity. The already bounded hardness preparation then changes both the pluck
filter coefficient and contact length. No controller, state field, render-loop
operation, storage, lifecycle rule, or other Machine changed.

The final 72-row report is
`/tmp/variasynth-catalog-velocity-revised-final-2026-08-03.txt`, SHA-256
`5c5b24cc5fb9cac391f57daa62d16db0a63cae5672b661d373539156d46679d5`.
The entry report remains SHA-256
`df58c1f2a71ea2050199ab0ddb56e580d1f90c8f14aa8b647d697f6c69c11fc4`.
The accepted rows differ as intended:

| Fixture | Peak reversals | RMS reversals | Energy reversals | Brightness at velocity 16 | Brightness at velocity 127 |
| --- | ---: | ---: | ---: | ---: | ---: |
| Stringline, one voice | 0 | 0 | 0 | `0.176281980` | `0.234021186` |
| Stringline, eight voices | 0 | 0 | 0 | `0.200409646` | `0.358445765` |

The declared one-voice brightness proxy therefore rises by 32.8%, comfortably
above the 5% gate. Every row is bit-deterministic, finite, limiter-clean,
starts the requested voice count, and reaches exact zero after cleanup. The 54
Modaline, Phasine, and Glassine row hashes are exact against entry; the two
hash manifests both have SHA-256
`dad1bb4bc4085385d049cfb98e6078daa45e1b5311363bdbd73e9a6b81ce295b`.

The accepted catalog-level probe remains limiter-clean and returns to zero.
Its dry eight-Stringline row measures peak `0.125477359` and RMS
`0.002002057`; the catalog spread is `11.4757 dB`, so D-035 does not reopen
level calibration. Release and separate ASan/UBSan suites pass 17/17 on the
exact accepted source; the final sanitizer run completed in `103.27 s`.

Seven alternating entry/candidate benchmark pairs show no material cost
regression. Median candidate/entry ratios are `0.994682` for eight-Stringline
render, `1.004184` for fresh-event service, `0.932725` for its adjacent fresh
render, `0.996744` for preparation, `0.997316` for startup, `0.999371` for
steady render, and `1.000000` for Modaline-to-Stringline replacement p50. The
paired artifact manifest and ratios have SHA-256
`00963f9fa562878ad028c1a36dd4d95ec168fdb5db912fe6e6f2c93df7f1fea8`
and
`5cca6b9d7ca570a3c2d6bab8a519df25341075353bbf400c2270dddb09ce2207`.

Both accepted-placement builds reproduce exactly and pass their resolved
placement checks:

| Backend | Bytes | BIN SHA-256 | ELF SHA-256 | Padded CRC-32 |
| --- | ---: | --- | --- | --- |
| USB `BOOT_SRAM` | 135,812 | `32d20666731ea2e73af43364885a3b4c54dcbd8750af661021b3b07fda57e079` | `021591cdafe9ac945bdf2fc26b95460c4f3b4b0b277464e1bde5cb51711529c3` | `0xf450d4fc` |
| analog `BOOT_SRAM` | 149,468 | `922a76367a3cc3db42a9de31c2da77cf23b3e7fc9c1cef5056dfa41f443d0d00` | `0a2ff315c93f280986cbad6f6bac5b727041d05c9d0b7532f33341ae6eb7fb9e` | `0x3850ceaf` |

The normalized-map SHA-256 values are
`e54d8305cc66699e057c85511ee03d9ff956df6c5246d9293e2f788ebc550bc2`
and
`0f34d6962ce76533bb7912c5f770196c9b64aabd32c79c5d4aca1c9908735a90`.
The resolved analog callback retains its entry size, four calls, and 22
existing division instructions. Its disassembly report SHA-256 is
`453bc5a7be3269a75d0919d979cb141977259c075a0c0972b63bde434f58acbc`.

The final listener trial used the same independently reset C4 staircase at
velocities 16 through 127, 0.5 seconds per strike, offline end fade, and exact
global normalization. The blind order was:

| Label | Fixture | WAV SHA-256 |
| --- | --- | --- |
| A | rejected pitch-only seed without hardness gesture | `10ea6880fe1a2eb0f4635602e9c12ad178dd7df74fb765ff7953b91403cf41d2` |
| B | revised velocity-to-hardness candidate | `63d2cbbdc033efbeb5b88927e0c27147f98bdfdb0a1ad326ad4e5d8e2fdd0df9` |
| C | velocity-dependent-seed entry | `e625eb6477a9316f25dbfc609f936ac41424939e7f244c386141013429b4790c` |

After a replay requested because the first pass was missed, the listener
approved the comparison. Candidate B therefore passes the declared combined
strength, timbre, and artifact gate; candidate A remains rejected. The exact
entry renderer was reconstructed in `catalog_velocity_probe render OUTPUT.wav`
and reproduces the preserved entry WAV byte for byte, so this comparison did
not rely on an inferred or drifting fixture.

The correction is accepted. It uses only the existing independently developed
Stringline topology and Program surface, so the provenance disposition remains
unchanged. Neither Seed was inventoried, reset, sent MIDI, placed in DFU,
written, captured, or otherwise contacted.

## Candidate common meaning

The corrected baseline is now eligible for a separate decision about
provisional **Velocity Response**, one possible next-strike Part control on CC
13:

- value 64 is exact linear identity;
- value 0 compresses the lower velocity range upward;
- value 127 expands the lower velocity range downward;
- MIDI velocity endpoints remain exact: zero maps to zero and 127 maps to one;
- the mapping is monotonic for every controller value;
- the transformed velocity feeds both Structure preparation and the common
  filter contour, so one performance gesture is not split into contradictory
  amplitude and spectral velocities;
- active and already-pending voices remain unchanged; and
- CC 7 continues to be the independent live level control.

The bounded candidate law is

```text
x = clamp(midi_velocity / 127, 0, 1)
s = bipolar CC 13 in [-1, +1], with value 64 exactly zero
y = clamp(x - s*x*(1-x), 0, 1)
```

At the endpoints, `s = -1` gives `2x - x^2`, `s = 0` gives exact `x`, and
`s = +1` gives `x^2`. The derivative remains in `[0, 2]`, so the mapping cannot
reverse velocity order. It needs no transcendental, allocation, division, or
new per-sample work.

## Gates for any later common-control implementation

The candidate may proceed only if the baseline and source audit establish all
of the following:

1. the common name describes note-start energy or drive for all four Machines,
   without claiming their acoustic response curves are identical;
2. the Glassine contact floor remains intentional and finite at the expanded
   and compressed corners;
3. value 64 leaves the then-accepted default render bit-identical, including
   its declared deterministic excitation identity;
4. the two endpoints are finite and deterministic at one and eight voices,
   return to zero after declared cleanup, and do not engage the limiter;
5. the raw Program value is fixed-size, trivially copyable, and default-neutral;
6. curve evaluation happens once at bounded note preparation, not in
   `Engine::Render` or a voice's per-sample loop;
7. CC 13 is classified as a cheap ordered Part update and never publishes to
   active voices; and
8. paired host render and capacity-matched callback benchmarks show no material
   regression, followed by reproducible BOOT_SRAM USB and analog builds and
   resolved-call/division comparison.

If these gates fail, record a negative common-control disposition and select a
Machine-specific dynamics improvement in a separate declaration. Do not adjust
catalog calibration, change envelope defaults, replay hardware, or broaden the
slice to effects or persistence while resolving this question.
