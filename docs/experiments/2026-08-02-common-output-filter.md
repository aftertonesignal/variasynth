# Common per-voice output filter — 2026-08-02

**Status:** source/host-static slice passed at `35caf6c`; later
hardware/listener accepted in the accumulated checkpoint

## Question

Can Variasynth add one musically useful live low-pass filter after every
concrete Machine voice without masking the four Machine identities, changing
their excitation or note lifecycle, disturbing the accepted dry output,
creating incoherent coefficient motion, or spending a material fraction of the
single-Seed render budget?

This is a host/static synthesis slice. It deliberately follows the completed
live CC 7 slice and does not authorize MIDI transmission, reset, DFU entry,
flash, audio capture, or a claim about either connected Seed.

## Entry identity and scope

- Entry source: `17426e1fb27d86a8672cfb324ba2edc05267a645`.
- Predeclaration: `eacb5350973f864ac898fbb0563c197b3ccc7cfb`.
- Candidate implementation:
  `35caf6c6813abfde66b2a3a6cb65deb714ea63d5`.
- Branch: `main`.
- Host: arm64 macOS 26.5.2.
- Submodules: libDaisy
  `9498417add4a4c76bc10737d5e9f43750a4da639`; TinyUSB
  `dae3f9a366bfcddbf9dcf1b48d7500286a849539`.
- Embedded toolchain: repository-local ARM GNU 15.2.Rel1, GCC 15.2.1.
- Sample rate: 48 kHz throughout the engine.
- Catalog: Modaline, Stringline, Phasine, and Glassine through the shared
  four-Part/eight-slot engine.
- Installed Seed 1 and Seed 2 images remain exactly as stated in `HANDOFF.md`;
  neither board participates in this slice.

The Block sits after a selected concrete Structure's stereo output and before
the physical slot's common CC 7 gain and the existing incompatible-replacement
fade. It does not alter modal poles, delay-loop loss, phase-warp state, friction
feedback, note-off policy, physical termination, allocation, or the engine's
final DC blocker and soft limiter. It is a digital per-voice facility and is
not the separately deferred post-DAC analog-filter proposal.

## Audible purpose and topology

The purpose is a common live spectral gesture: remove upper partials from any
Machine while retaining the excitation and resonance behavior that identifies
that Machine. A two-pole low-pass is selected because it provides an audible
cutoff and bounded resonance without turning the shared facility into another
flagship Structure. A one-pole response would not provide the requested
resonant gesture; a nonlinear or four-pole ladder would add a different sonic
claim, stability problem, and cost that this slice has not justified.

The linear prototype is the ideal state-variable system

```text
dv1/dt = wc * (input - k*v1 - v2)
dv2/dt = wc * v1
output = v2
```

with trapezoidal integration and cutoff prewarping. The independently derived
binary32 recurrence uses

```text
g  = tan(pi * cutoff_hz / sample_rate)
a1 = 1 / (1 + g * (g + k))
a2 = g * a1
a3 = g * a2

v3 = input - ic2
v1 = a1*ic1 + a2*v3
v2 = ic2 + a2*ic1 + a3*v3
ic1 = 2*v1 - ic1
ic2 = 2*v2 - ic2
```

Left and right channels share immutable coefficients and retain separate
integrator states. The output is `v2`. There is no drive, saturation,
self-oscillation, oversampling, filter morph, or hidden level compensation in
this experiment.

## Predeclared control contract

| CC | Control | Mapping | Reset default |
| ---: | --- | --- | --- |
| 24 | Filter cutoff / bypass | values 0–126 map exponentially from 40 Hz to 18 kHz; 127 is exact dry bypass | 127, bypass |
| 25 | Filter resonance | normalized 0–1 maps damping `k` linearly from `sqrt(2)` to `0.5`, equivalent to Q about 0.707–2 | 0 |

The discontinuity between filtered value 126 and bypass value 127 exists only
in raw controller meaning. The physical wet trajectory is smoothed, so it is
not an output discontinuity. Resonance remains stored while bypassed and is
heard when the filter is next engaged.

These controls are common Program state rather than duplicated inside all four
Structure payloads. That establishes one meaning across Structure changes but
does not create a complete Performance mixer or persisted format. Both controls
are live for active and pending voices belonging to the addressed Part and are
classified conservatively as high-cost callback events.

## State ownership and motion

1. Raw cutoff, bypass, and resonance belong to the Part's selected `Program`.
2. Preparation clamps finite domains, performs the exponential MIDI mapping
   and `tan`, and publishes only a complete physical target to a voice start or
   dirty-Part transaction.
3. Each physical `VoiceSlot` owns one stereo filter's integrators, current and
   target physical values, cached dependent coefficients, and one bounded
   trajectory. No mutable filter state is shared by Parts or Structures.
4. A fresh voice starts directly at the Program's target. Filter state starts
   at exact zero; the filter adds no envelope or delayed note onset.
5. A live change advances one shared five-millisecond 60 dB trajectory for
   physical `g`, damping `k`, and wet amount. Dependent `a1`, `a2`, and `a3`
   are recomputed coherently from those physical values once per moving slot
   and sample, never interpolated independently.
6. Stable coefficients are cached. The stable engaged path performs no
   division or transcendental. The moving path performs one bounded division
   per slot/sample and no transcendental.
7. Exact stable bypass returns the dry binary32 samples without filter
   arithmetic and clears integrator state. Engagement starts from that known
   zero state while wet rises over the same trajectory; disengagement continues
   filtering until wet reaches exact zero, then clears state.
8. A pending replacement owns its own prepared target. Donor automation cannot
   leak to another Part's recipient. At the existing exact-zero replacement
   boundary the recipient starts with cleared integrators and its captured
   target; the existing 48-sample fade-in remains separate.

The Block must flush negligible integrator residue to exact zero before it can
become a binary32 subnormal. It may not use heap allocation, I/O, locks,
exceptions, unbounded loops, runtime `tan`, or independent dependent-
coefficient smoothing.

## Host functional and numerical gates

The candidate stops before firmware if any gate fails:

1. **Preparation:** invalid pointers, non-finite values, non-positive sample
   rates, and cutoff values outside the declared physical domain fail closed or
   clamp exactly as documented; every published coefficient is finite.
2. **Reference agreement:** impulse and swept-sine fixtures at 40 Hz, 1 kHz,
   and 18 kHz, each at minimum and maximum resonance, agree with an independent
   double-precision recurrence within a declared binary32 tolerance no looser
   than `2e-5` per sample over 4,096 samples.
3. **Response:** the zero-resonance 1 kHz fixture is within 0.25 dB of the
   expected Butterworth gain at 100 Hz, 1 kHz, and 8 kHz after settling. The
   maximum-resonance response remains finite and its measured 1 kHz cutoff gain
   remains within 0.25 dB of Q=2.
4. **Finite extremes:** silence, DC, impulse, full-scale alternating input,
   every cutoff endpoint, both resonance endpoints, rapid legal automation,
   reset, and at least 30 seconds of worst-case recurrence produce no NaN,
   infinity, subnormal state, or unbounded growth.
5. **Bypass identity:** reset-default output is bit-identical to entry-source
   dry output for every Machine, both the scalar and block render paths, and the
   fixed eight-voice catalog-level fixture.
6. **Motion:** two identical runs of cutoff, resonance, engage, and bypass
   automation are bit-identical; the trajectory reaches exact target; no
   controller boundary advances the existing `0.10` output-step fault counter
   relative to its matched no-change fixture.
7. **Ownership:** controls affect all active and pending voices on only the
   addressed Part; Structure selection does not mutate sounding filter state;
   cross-Part replacement, note-off, panic, natural termination, and zero-level
   recovery retain their existing results.
8. **Composition:** immediate and staged publication render bit-identically for
   the same event stream. Scalar and block paths render bit-identically in
   stable dry, stable filtered, moving, and replacement states.
9. **Eight-voice level:** fixed filtered fixtures for every Machine have no
   non-finite sample or post-mix limiter engagement and retain correct voice
   identity and termination. Dry catalog peak/RMS values remain exactly equal
   to the entry control.
10. **Storage:** ordinary object lifetime and trivial publication remain valid;
    each `VoiceSlot` remains at or below 2,048 bytes, all eight slots remain at
    or below 16 KiB, and `EngineStorage` remains exactly 32 KiB.

Release and ASan/UBSan suites must pass in full. Any discovered lifecycle or
numerical defect receives its own exact regression rather than being explained
away by a broader probe.

## Cost and build gates

Run at least three complete candidate and entry-source benchmark passes and use
the median of reported medians:

- stable exact bypass must remain within 3% of the matching entry-source row;
- stable engaged eight-voice Glassine must remain at or below 1.5 times the
  candidate's stable-bypass Glassine cost;
- continuously moving cutoff and resonance must each remain at or below 1.65
  times the candidate's stable-bypass Glassine cost; and
- the staged callback fixture must apply the declared events within the
  existing 40-total/16-high-cost bound, retain eight voices, and remain finite.

Host timing is a candidate screen, not Seed3 deadline evidence. Both
`make firmware` and `make firmware-analog` must pass, direct internal-flash
capacity must remain valid, BOOT_SRAM placement must remain valid, and resolved
render-reachable code must contain no forbidden operation. Candidate artifact
hashes and section sizes are recorded even though the image is not flashed.

## Acceptance boundary and stop rules

Passing the host, sanitizer, storage, build, and static gates accepts only the
source capability and its uninstalled candidate image. It does not settle the
filter's musical defaults by ear, supersede the installed image, or prove
`CC 100`, `CC 103`, `CC 106`, interface-return level, or subjective quality.
Those remain for a later named multi-feature hardware checkpoint.

Failure of dry identity, finite bounds, lifecycle ownership, deterministic
composition, direct image fit, or any real-time invariant rejects the candidate
without weakening the gate. A timing failure permits only a separately
recorded bounded implementation revision; it does not authorize a hardware run
or an increase to the 70% callback/render limits.

## Implementation

`OutputFilterProgram` is common state carried once by every typed `Program`.
`TryPrepareOutputFilter` validates and clamps the physical domain, then derives
prewarped `g`, damping, and exact wet/bypass state outside rendering. The final
binary32 implementation evaluates mathematical `tan(angle)` as
`sin(angle) / cos(angle)`: the catalog already links both functions for voice
preparation, while adding a separate `tanf` implementation left only 292 bytes
under the legacy direct-flash ceiling. This equivalent form restored 4,340
bytes of margin without changing the recurrence or its declared tolerance.

Each `VoiceSlot` owns one `StereoOutputFilter`. The selected concrete Structure
renders first, then the filter, common CC 7 level, and finally the existing
replacement gain. Stable exact bypass preserves the prior Structure-hoisted
block loops and returns both dry samples bit for bit. An engaged or moving
filter uses the bounded scalar slot path. Stable engaged rendering has no
division; a moving target recomputes the three dependent coefficients from one
coherent `g`/damping/wet trajectory with one bounded division per slot/sample.

CC 24 and CC 25 publish through the existing dirty-Part transaction. One
preparation is performed per dirty Part before the fixed eight-slot visit.
Current and pending voices receive only their owning Part's target. A pending
cross-Part recipient captures its own target; donor state and integrators do
not cross the exact-zero replacement boundary.

The host tools now include stable-engaged and moving-filter render rows, an
eight-event/four-Part callback row, dry and filtered eight-voice level controls,
and deterministic CC 24/25 trajectory fixtures. Extending the general MIDI
soak exposed a tooling boundary during review: adding both new high-cost
controllers to one old burst would have sent 20 high-cost events together.
The sender now emits four-Part controller groups with two callback periods of
pacing, so the probe does not manufacture a workload above the declared
16-high-cost boundary.

## Functional and numerical evidence

Release `make test` passed **14/14**. Debug ASan/UBSan passed **14/14** with
`ASAN_OPTIONS=detect_leaks=0`. The new direct tests and catalog regressions
establish:

- invalid pointers, non-finite inputs, invalid prepared targets, and invalid
  sample rates fail closed; legal finite extremes clamp to the declared range;
- default bypass is bit-identical for both channels and leaves exact-zero
  normal state;
- scalar and block rendering agree bit for bit in stable dry, moving, and
  stable filtered states across all four Machines;
- live cutoff and resonance alter every sounding Machine without changing
  voice identity, lifecycle, or the output-step fault count relative to the
  matched control;
- immediate and staged publication render bit-identically;
- current, pending, and cross-Part ownership follow the declared physical-slot
  boundary; and
- deterministic CC 7, CC 16, CC 24, and CC 25 trajectory self-tests pass.

The independent double recurrence and response fixtures reported:

| Measurement | Result | Gate |
| --- | ---: | ---: |
| Maximum binary32/double recurrence error | `0.000000610` | at most `0.000020000` |
| Butterworth error, 100 Hz | `-0.000000033 dB` | within `0.25 dB` |
| Butterworth error, 1 kHz cutoff | `-0.000002847 dB` | within `0.25 dB` |
| Butterworth error, 8 kHz | `+0.119864535 dB` | within `0.25 dB` |
| Maximum-resonance 1 kHz gain | `2.000001247` | Q=2 within `0.25 dB` |
| Maximum constant-input automation step | `0.050878376` | below `0.10` |
| Thirty-second extreme-input peak | `0.569035590` | finite and bounded |

The rapid legal-automation and thirty-second extreme fixtures produced no
NaN, infinity, or subnormal filter state. Matching runs remained bit
deterministic and every bypass trajectory converged to exact dry zero state.

## Eight-voice output control

The dry held-eight values are unchanged from the accepted CC 7 candidate to
all printed digits:

| Machine | Dry peak | Dry RMS |
| --- | ---: | ---: |
| Modaline | `0.410308033` | `0.016502017` |
| Stringline | `0.119677328` | `0.001759364` |
| Phasine | `0.361600846` | `0.011898942` |
| Glassine | `0.109477267` | `0.031041326` |

A deliberately audible control used CC 24 value 80, about 1,934.815 Hz, with
CC 25 at maximum resonance:

| Machine | Filtered peak | Filtered RMS |
| --- | ---: | ---: |
| Modaline | `0.412293106` | `0.016635714` |
| Stringline | `0.084968142` | `0.001888343` |
| Phasine | `0.405851513` | `0.012511079` |
| Glassine | `0.135714412` | `0.036957757` |

Every dry and filtered row reached eight correctly selected voices, contained
no non-finite sample or limiter crossing, and returned to zero. This is a
fixed host signal control, not a perceptual judgment or hardware listening
result.

## Host cost evidence

An initial unpaired post-commit pass showed the expected macOS scheduler/core
variance in the very cheap Stringline row. Because a comparative percentage
requires contemporaneous controls, the entry and candidate executables were
then run as five interleaved pairs. Values below are the median of the five
reported medians in ns/frame:

| Fixture | Entry `eacb535` | Candidate `35caf6c` | Change |
| --- | ---: | ---: | ---: |
| Modaline, 8 stable dry | `66.009` | `66.052` | `+0.065%` |
| Phasine, 8 stable dry | `35.875` | `36.068` | `+0.538%` |
| Stringline, 8 stable dry | `19.544` | `19.216` | `-1.678%` |
| Glassine, 8 stable dry | `122.702` | `122.823` | `+0.099%` |
| Mixed catalog, 8 stable dry | `62.222` | `62.985` | `+1.226%` |
| Phasine, 8 with CC 16 moving | `35.473` | `36.290` | `+2.303%` |
| Glassine, 8 with CC 7 moving | `122.058` | `122.616` | `+0.457%` |

Every dry/control row remains within the predeclared 3% screen. The new rows,
compared with candidate stable-dry Glassine at `122.823 ns/frame`, were:

| New fixture | Median ns/frame | Ratio to dry Glassine | Gate |
| --- | ---: | ---: | ---: |
| Filter stable engaged | `130.667` | `1.0639x` | at most `1.50x` |
| CC 24 moving | `132.469` | `1.0785x` | at most `1.65x` |
| CC 25 moving | `133.419` | `1.0863x` | at most `1.65x` |

Entry checksum `92.427352905` and candidate checksum `89.109512329` were
stable across every paired run. They differ because the candidate benchmark
adds three new rendered rows. These timings are host screening, not Seed3
deadline evidence.

Across three complete callback-benchmark passes, the live-filter row's median
reported p50 was `150.715 ns/engine` for event application/publication and
`6477.539 ns` for the following 48-frame render. Every fixture applied all
eight CC 24/25 events, classified all eight as high-cost, retained eight active
Glassine voices, and produced the finite checksum `2.017642`. This proves
bounded host causality only; no hardware telemetry was collected.

## Embedded and render-path review

Both embedded surfaces build from candidate commit `35caf6c`:

- `make firmware`: 126,732-byte direct BIN, `96.69%` of the 128 KiB region,
  leaving 4,340 bytes;
- `make firmware-analog`: 141,732-byte BIN with BOOT_SRAM placement verified,
  vectors at `0x24000000`, text at `0x24000298`, data at `0x20000000`, and
  entry `0x240111cd`.

Candidate artifacts are:

| Surface | Artifact | SHA-256 |
| --- | --- | --- |
| Direct | BIN | `77338180d3ca2bcfd41584b0ef7b079d867161c28df27641aae71af60c0fda75` |
| Direct | ELF | `4d480494bd5c44e528a36cceae5033902f6f2e0f0ce4daebf1ee184d34b68403` |
| Direct | map | `5d246c2536a5e7036460205f0d49a261c13a870c1239848e8c65c41940ddf24f` |
| BOOT_SRAM analog | BIN | `a297af79c880db1435b71ccb8ba5fadb796aad0e34ad0c9015d464ed4e254178` |
| BOOT_SRAM analog | ELF | `408ba4848951c379988527990c3df83e49d6fc572d805d6eafeb88c5b50e2d52` |
| BOOT_SRAM analog | normalized map | `fb037e3819ead4f43a92d51c07b4e5c47c3cfcfc06b71a53c00d2d453d5af535` |

The analog image contains `.text` 119,464 bytes, `.data` 21,580 bytes,
ordinary `.bss` 46,788 bytes, 16 bytes of DTCM BSS, and the separate
16,384-byte codec-DMA SRAM1 region. `Program` is 164 bytes,
`PreparedVoiceStart` 500 bytes, one `VoiceSlot` 1,360 bytes, all eight slots
10,880 bytes, `Engine` 19,896 bytes, and `EngineStorage` remains exactly
32,768 bytes.

Source and resolved-image review found no heap, lock, I/O, logging, exception,
or unbounded loop in the new path. The final image has no `tanf` dependency.
The new `sinf`/`cosf` work is bounded preparation at note start or dirty-Part
publication, not a per-sample call. Stable engaged rendering uses cached
coefficients; moving rendering adds one bounded divide and coefficient update
per active slot/sample. Integrator residue flushes before reaching binary32
subnormal state.

## Gate disposition

| Gate | Result |
| --- | --- |
| Raw/prepared/physical ownership | Passed |
| Exact dry bypass and entry output | Passed |
| Double-reference and response agreement | Passed |
| Finite extremes and subnormal prevention | Passed |
| Coherent deterministic live motion | Passed |
| Current, pending, and cross-Part ownership | Passed |
| Lifecycle and replacement independence | Passed |
| Immediate/staged and scalar/block parity | Passed |
| Eight-voice level and limiter control | Passed |
| Release and ASan/UBSan suites | Passed, 14/14 each |
| Fixed storage and direct-image capacity | Passed |
| USB/direct and analog/BOOT_SRAM builds | Passed |
| Host render and callback screens | Passed |
| Seed 1 load, telemetry, capture, and listening | **Not run** |

## Disposition

The common output filter is accepted into source at `35caf6c` as a host/static
musical capability. CC 24 provides live cutoff plus exact dry bypass; CC 25
provides live bounded resonance. The default remains bit-exact dry, so the
uninstalled source change does not silently alter the catalog sound.

This is not an accepted hardware image and does not supersede Seed 1's
installed `8c20191d…e82c8` product bundle. Neither Seed was queried, reset,
sent MIDI, placed in DFU, written, captured, or listened to. A later named
multi-feature checkpoint can install the accumulated musical work; this slice
does not reopen the deferred lifecycle stress rows merely to exercise one new
feature.

That later
[accumulated musical checkpoint](2026-08-02-accumulated-musical-checkpoint.md)
installed exact descendant source `e34ebe0` containing this unchanged CC 24/25
Block. Its focused audition, eight-voice moving load, exact-capture listener
gate, cleanup, and final attestation passed. This supplies the intentionally
deferred hardware evidence without changing this slice's host/static result.

The next synthesis slice should build on this Block with one dedicated filter
envelope/modulation contract rather than imposing a generic amplitude ADSR on
Modaline or Stringline. Its purpose, polarity, time ranges, velocity relation,
live-versus-next-strike policy, per-voice state, coefficient composition, and
cost must be predeclared before implementation. Live pan and the first shared
effect remain separate later slices.
