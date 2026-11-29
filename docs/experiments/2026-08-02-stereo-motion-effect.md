# Shared stereo motion effect — 2026-08-02

**Status:** warm-history Candidate A rejected on exact-dry cost; primed-dry
Candidate B predeclared, not yet run

## Question

Can one fixed-capacity shared stereo microdelay effect add audible motion and
width to the four-Machine mix without pretending to provide independent Part
sends, changing any voice lifecycle, weakening exact dry output, destabilizing
level, introducing audio-rate transcendental work, or spending a material
fraction of the single-Seed budget?

This is a host/static musical slice. It does not authorize device inventory,
MIDI transmission, reset, DFU entry, programming, capture, listening, rewiring,
or any claim about the image on either Seed. Hardware state remains exactly as
recorded in `HANDOFF.md`.

## Entry identity and product boundary

- Entry source: `929003e192b36a834ca6a8febc7d624f635f2a12`.
- Branch: `main`, clean and synchronized to `origin/main` at declaration.
- Engine: four Parts, eight shared physical slots, Modaline, Stringline,
  Phasine, and Glassine at 48 kHz.
- Accepted upstream output path: four-Part voice sum, fixed `0.24` master
  headroom gain, 5 Hz stereo DC block, and bounded soft limiter.
- Current uninstalled musical facilities: common live level, common live
  output filter, and next-strike velocity-shaped filter contour.

The effect is one global Performance/output facility after the four-Part sum
and fixed master gain, and before the accepted DC blocker and limiter. It is
not a Structure, Machine, per-voice Block, insert, Part send, reverb, delay
echo, generic effect rack, second render owner, or reason to use Seed 2.

The performance-facing descriptive name is **Stereo motion**. The internal
Block name is `StereoMotion`. These are descriptive working terms, not a
trademark or compatibility claim.

## Musical thesis

The effect should put short struck and plucked events into a slowly moving
stereo field without blurring the excitation-and-decay identity that defines
Variasynth. It uses a modulated microdelay rather than a reverberant or feedback
tail:

- the dry onset remains present;
- left and right delayed taps move in quadrature, so a centered source acquires
  width and motion;
- the maximum stored tail is nine milliseconds; and
- no feedback can turn a melody-machine event into an indefinite wash.

A conventional feed-forward microdelay is sufficient because the musical job
is coherent stereo movement, not a new synthesis identity. The mathematical
interest belongs in bounded time-varying delay, deterministic fractional
interpolation, coherent smoothing, and routing truth rather than ornamental
nonlinearity.

## Topology and mathematical contract

The Block owns two 512-sample binary32 delay rings. At 48 kHz the fixed centre
delay is 6 ms, or 288 samples. Player depth ranges from 0 to 3 ms, or 0 to 144
samples, so every legal tap remains between 144 and 432 samples. This leaves a
fixed interpolation and indexing margin inside the power-of-two rings.

Let `xL[n]` and `xR[n]` be the stereo mix after the existing `0.24` master
headroom gain. Let `p` be unit phase, `r` rate in Hz, `a` depth in samples, and
`m` wet mix:

```text
pL = p
pR = wrap_unit(p + 0.25)
dL = 0.006 * fs + a * sin(2*pi*pL)
dR = 0.006 * fs + a * sin(2*pi*pR)
zL = fractional_delay(left_ring,  dL)
zR = fractional_delay(right_ring, dR)
yL = xL + m * (zL - xL)
yR = xR + m * (zR - xR)
p' = wrap_unit(p + r/fs)
```

The right tap is one quarter-cycle from the left. `m` is clamped to 0–0.5, so
each output is a convex combination of one current and one delayed sample. It
cannot exceed the larger magnitude solely through wet/dry summation. Linear
fractional interpolation uses one newer and one older ring sample:

```text
i = floor(d)
f = d - i
z = (1 - f) * ring[write - i] + f * ring[write - i - 1]
```

All indices use the fixed 511 mask. There is no input-dependent loop, feedback,
division, or transcendental in the sample recurrence. The accepted engine sine
table supplies the two interpolated LFO values. Phase wraps with one bounded
conditional because the maximum increment is far below one cycle per sample.

Rate is limited to 2 Hz. At maximum 3 ms depth, the peak delay change is about
`144 * 2*pi*2/48000 = 0.0377` samples per sample. Applied to the catalog's
existing 0.45-times-sample-rate upper-frequency construction bound, the upper
first-order time-warp sideband remains below Nyquist. This is a declared
bounded argument, not a claim that interpolation introduces no attenuation or
that every possible input is band-limited.

## Controls and ordered global ownership

The provisional MIDI surface is:

| CC | Control | Mapping | Reset default | Scope |
| ---: | --- | --- | --- | --- |
| 28 | Motion mix | linear 0–0.5 | 0, exact dry | global master |
| 29 | Motion rate | exponential 0.05–2 Hz | 0.35 Hz | global master |
| 30 | Motion depth | linear 0–3 ms | 1.5 ms | global master |

MIDI channels 1–4 may write these controls, but they all address the same
ordered global state. The last event in the callback's existing total order
wins. Sending different master-effect automation from multiple Part tracks is
therefore a deterministic conflict, not four independent effects or sends.
This provisional mapping may later move behind a persisted Performance or
protocol surface; no persisted schema exists today.

CC 29 performs exponential conversion and belongs to the conservative high-
cost union. CC 28 and CC 30 are linear and remain in the total-event class.
Analog staging mutates one raw global target in event order and performs at
most one final prepared publication per callback, separate from the four dirty-
Part publications.

Raw values belong to one engine-owned `StereoMotionProgram`. Final publication
prepares immutable `mix`, `phase_increment`, and `depth_samples` targets.
Mutable phase, delay rings, write index, and smoothing state belong to one
physical `StereoMotion` Block. No mutable effect state enters a Part, Program,
voice, pending replacement, or Structure.

## Smoothing, bypass, reset, and tail semantics

One shared 20 ms, 60 dB trajectory moves mix, rate increment, and depth
coherently. Stable targets skip trajectory arithmetic. When engaging from exact
dry, rate and depth initialize directly at their selected values and only mix
moves up; inaudible parameter history is not exposed as an accidental sweep.
When both current and target mix are dry, rate/depth changes publish directly.

Exact dry output returns the input samples bit for bit. The delay rings still
capture the current stereo stream and the LFO phase remains deterministic, so
engagement does not read stale history. Stable dry skips delay reads and sine-
table lookups. Disengagement moves to exact dry over the shared trajectory and
then returns to that stable path.

The Block has no feedback. If the input becomes exact zero while mix stays
engaged, any audible effect tail ends after at most the nine-millisecond maximum
tap plus one interpolation sample. Active-voice telemetry can therefore reach
zero shortly before master output does. A Part-scoped note-off or CC 123 does
not clear global effect history because another Part may still use it. Engine
initialization clears both rings, resets phase to zero, restores raw defaults,
and produces deterministic exact silence.

Finite values below `1e-20` may be flushed only when written into delay memory
to prevent subnormal retained state. That does not alter the exact-dry returned
sample. Non-finite upstream audio remains an engine fault; the effect is not a
sanitizer that conceals another Block's failure.

## Functional, numerical, and signal gates

The candidate stops before firmware if any gate fails:

1. **Preparation:** null output, non-finite raw state, invalid sample rate, or
   a tap range that exceeds fixed storage fails closed. Finite values clamp to
   the declared ranges.
2. **Exact default identity:** every existing `render_demo`, Machine, mixed-
   catalog, lifecycle, scalar/block, and control-trajectory fixture remains
   bit-identical to entry at reset-default dry.
3. **Fractional-delay reference:** binary32 tap output and phase agree with an
   independent double ring/reference within `2e-5` over minimum, midpoint, and
   maximum controls for at least ten seconds.
4. **Delay endpoints:** impulse fixtures locate the minimum, centre, and
   maximum taps within the declared interpolation samples; no sample is read
   outside the 512-sample rings.
5. **Stereo motion:** a deterministic centered mono input at nonzero depth
   produces finite nonidentical left/right wet output, correlation below
   `0.999`, and less than `0.25 dB` whole-cycle RMS imbalance.
6. **Convex bound:** for finite inputs in `[-1, 1]`, every pre-DC effect output
   remains in `[-1, 1]` across all controls and transitions.
7. **Finite extremes:** silence, impulse, DC, alternating full scale, maximum
   depth/rate/mix, rapid control changes, and at least 30 seconds of recurrence
   produce no NaN, infinity, subnormal retained state, index fault, or
   unbounded growth.
8. **Tail:** with stable wet settings, exact-zero input produces exact-zero
   output no later than 433 frames after the last nonzero input. No feedback
   tail appears.
9. **Transitions:** enable, disable, rate, and depth changes remain
   deterministic; the constant-input and representative mixed-catalog maximum
   adjacent-sample step stays below `0.10`.
10. **Lifecycle independence:** note-off, panic, natural termination, pending
    cancellation, same-Part replacement, cross-Part replacement, allocator
    counters, and active-voice state are unchanged. A bounded master tail is
    observed separately from voice ownership.
11. **Ordered publication:** immediate and staged paths reach the same final
    raw and prepared global state. Multiple Parts and repeated controls resolve
    strictly last-event-wins with one final publication per callback.
12. **Reset:** two separately initialized Blocks and Engines render
    bit-identically. Reset clears stored history and diagnostic comparison state.

Release and ASan/UBSan suites must pass in full. Every discovered defect gets
an exact regression rather than an inference from a broader fixture.

## Output, storage, cost, and build gates

Representative dry, midpoint, and maximum-motion eight-voice fixtures for each
Machine and the mixed catalog must remain finite, preserve correct voice
identity and cleanup, and contain no limiter engagement. Because the effect is
linear and global, these are output-safety controls rather than a substitute
for later listening.

Fixed effect delay storage is exactly 4,096 bytes in caller-owned BSS. The
existing eight Stringline lines remain 32,768 bytes and distinct. `EngineStorage`
must be exactly 36,864 bytes and remain 32-byte aligned. No effect buffer may
enter initialized data. Record `Engine`, storage, BSS, DTCM, SRAM1, and image
sizes.

Run at least seven interleaved entry/candidate host pairs and use the median of
reported medians:

- every reset-default dry row remains within 3% of entry;
- one-voice stable maximum motion remains at or below 1.35 times candidate dry;
- eight-voice mixed stable maximum motion remains at or below 1.15 times
  candidate dry; and
- moving mix/rate/depth remains at or below 1.20 times candidate dry mixed-
  catalog cost.

The analog callback control applies four CC 28, four CC 29, four CC 30, and
eight note-ons: 20 events total and 12 high-cost events. It must perform one
final global effect publication, retain eight correctly selected voices, and
remain finite without exceeding 40 total or 16 high-cost events. This is host
causality evidence, not a Seed3 load claim.

`make firmware` and `make firmware-analog` must both pass. The direct image must
remain within 128 KiB and the analog image must pass accepted `BOOT_SRAM`
placement. If the direct image exceeds its remaining 2,236-byte margin, stop
and make the development-surface decision explicitly; do not silently remove
the effect from one backend, weaken the Block, or call BOOT_SRAM capacity proof
of direct-image fit.

Source and resolved-image review must find no allocation, deletion, lock,
exception, I/O, logging, USB call, audio-rate transcendental, input-dependent
loop, out-of-range index, or second render owner. The effect runs once per
stereo performance frame, never once per voice or once per backend sink.

## Provenance boundary

The functional requirement, topology, parameter roles, ranges, quadrature
choice, convex mix law, fixed storage, smoothing, routing semantics, and gates
above were written in original project terms before consulting implementation
examples. Public mathematical sources may now be consulted only for the
general time-varying fractional-delay foundation and interpolation behavior.

Two public sections of Julius O. Smith III's *Physical Audio Signal Processing*
were consulted after this contract was written:

- [Time-Varying Delay Effects](https://www.dsprelated.com/freebooks/pasp/Time_Varying_Delay_Effects.html)
  for the general `y(t) = x(t - D(t))` and frequency-shift foundation; and
- [Delay-Line Interpolation](https://www.dsprelated.com/freebooks/pasp/Delay_Line_Interpolation.html)
  for the two-neighbor equation and its finite-band error tradeoff.

No third-party source code, table, preset, panel, effect name, parameter order,
competitor manual, firmware, asset, or restricted material is authorized. The
implementation will be an independent C++14 derivation using the engine's
existing sine table and project primitives. The exact functional-only
disposition is recorded in `docs/provenance.md`.

## Acceptance boundary and stop rules

Passing host, sanitizer, output, storage, cost, build, placement, and static
gates accepts only an uninstalled source capability. It does not establish the
musical default by listening, hardware `CC 100`/`CC 103` headroom, codec audio
quality, a persisted Performance, Part sends, independent wet buses, a reverb,
or an effects/master role for Seed 2. Those require later named work.

Exact-dry failure, index or finite failure, lifecycle movement, output-bound
failure, direct-image overflow, forbidden render work, or a cost-gate miss
rejects the candidate. A stereo/correlation miss permits one bounded topology
revision or rejection; it does not authorize feedback, a larger ring, more
hardware, or relaxed real-time limits without a new declaration.

## Candidate A early disposition — rejected

Candidate A implemented the topology above with continuous stable-dry ring
capture. It was stopped before firmware builds or any hardware action because
the exact-dry cost gate failed. All observations below are host-only.

Observed:

- the existing five-second `render_demo` and 153,600-frame CC 16 control
  trajectory remained byte-identical to entry, with SHA-256
  `f6a4e69640938f3d7f691e1fd1b1e05cb493a0c06cb132fed17bf712c5ee40df`
  and `dadfb522ecf368066f9d8633bfd618b87b902c92eaaf69d8bc144a97065d7a4a`;
- the independent minimum/midpoint/maximum double reference reached maximum
  absolute errors `0`, `9.55e-7`, and `4.267e-6`, below the declared `2e-5`;
- impulse fixtures located the left tap at 144, 288, and 431 samples, within
  one interpolation sample of the declared endpoints;
- correlation was `0.611925058`, whole-cycle imbalance was `0.037844264 dB`,
  the convex-bound peak was `0.749863267` for a `0.75` input, transition
  maximum step was `0.009841640`, and the last nonzero tail sample was 422;
- every Machine and the mixed catalog passed midpoint and maximum-motion
  eight-voice finite, voice-identity, cleanup, and no-limiter fixtures;
- the analog-style batch applied 20 events, classified 12 high-cost events,
  published the global target exactly once, and retained eight voices; and
- relative to candidate dry, maximum motion cost was `1.148297` at one
  Glassine voice, `1.044003` for eight mixed voices, and `1.069490` for moving
  eight-voice mixed motion. All three wet-path ratios passed.

The seven-pair alternating-order entry/candidate comparison nevertheless found
multiple reset-dry rows above `1.03`: Phasine one voice was `1.090413`,
Stringline four voices was `1.100929`, and Glassine eight voices was
`1.068633`. The mixed eight-voice row passed at `1.024855`, but the declaration
requires every dry row. Hoisting the bypass branch and phase increment to the
block boundary and making capture contiguous did not close the cheap-row miss;
the two-channel history writes are the remaining required work.

Inference: the wet recurrence is not the cost problem. Continuously maintaining
an inaudible 512-frame history makes disabled cost depend on an implementation
facility the player has not enabled, and its relative penalty is largest for
the cheapest catalog paths.

Disposition: Candidate A is rejected under its predeclared stop rule. Its
implementation remains uncommitted and is not a source capability. No firmware
was built, no device was inventoried, and neither Seed was touched.

## Candidate B delta declaration — primed exact dry

Candidate B changes only the stable-dry history policy. Every topology,
control, range, interpolation, convex bound, smoothing, storage, ownership,
tail, provenance, output, firmware, and hardware boundary above remains in
force except where this section explicitly replaces Candidate A language.

Stable exact dry performs no delay-ring writes or table reads. It preserves
input bits exactly and advances the deterministic Q0.32 LFO phase once per
render block by the same modulo increment that per-frame advancement would
produce. Rate and depth changes while dry still publish directly and remain
inaudible.

When a nonzero mix target arrives from stable dry, the Block enters a fixed
433-frame priming state:

1. output remains exact dry;
2. the post-master-gain stereo stream is written into the rings;
3. LFO phase continues without reset;
4. delayed samples are not read; and
5. after exactly 433 captured frames, the existing 20 ms/60 dB coherent mix
   trajectory begins from zero.

The 433 frames cover the 432-sample maximum tap plus its older interpolation
neighbor, so the first delayed read can address only current priming history.
Old ring contents need not be cleared and can never become audible. The added
engagement latency is `433 / 48000 = 9.020833 ms`; disabling still uses the
declared 20 ms fade and stable exact dry begins when that fade completes.

A zero mix target received during priming cancels engagement and returns
immediately to stable exact dry. Rate, depth, or nonzero mix changes during
priming update the one ordered target without restarting or shortening the
remaining history requirement. Engine reset clears the rings and priming state.
Part note-off and panic still do not own or reset the global Block.

Candidate B adds these gates before the unchanged gates above may be accepted:

1. stable exact dry leaves ring storage and write position unchanged while
   advancing phase by the exact modulo block increment;
2. engagement remains bit-exact dry for the first 433 frames, performs no
   delayed read, and begins a deterministic smooth wet trajectory on frame 434;
3. a sentinel-filled ring cannot leak any pre-engagement value after priming;
4. cancelling during priming returns exact dry without a later delayed onset;
5. repeated target changes during priming preserve one fixed completion point
   and the last target wins;
6. re-engagement after prior wet use primes again before reading retained data;
7. the exact-dry entry/candidate timing comparison is rerun as seven
   alternating-order pairs and every row must be at or below `1.03`; and
8. wet stable and moving ratios, numerical reference, output, lifecycle,
   callback, sanitizer, image-size, and static gates are rerun rather than
   inherited from Candidate A.

Failure of any priming, stale-history, exact-dry, or cost gate rejects Candidate
B. The new declaration does not authorize changing the effect topology,
weakening exact dry, raising the cost limits, or touching hardware.

## Candidate B disposition — rejected on direct-image fit

Candidate B implemented the declared primed-dry topology and passed every host
gate reached before the embedded build boundary. It was then rejected because
the required direct firmware exceeded internal flash. All runtime observations
below are host-only. The analog image was built only to establish placement and
size; neither image was programmed and neither Seed was inventoried or touched.

Observed:

- `make test` passed 15/15, including the new standalone Block, engine
  ownership/lifecycle, platform classification, eight-voice level, callback,
  and deterministic control-trajectory fixtures;
- a separate Debug build with AddressSanitizer and UndefinedBehaviorSanitizer
  passed the same 15/15 tests;
- stable dry left both rings and the write index unchanged, advanced the Q0.32
  phase by the exact block increment, and preserved the entry `render_demo` and
  control-trajectory artifacts bit for bit at SHA-256
  `f6a4e69640938f3d7f691e1fd1b1e05cb493a0c06cb132fed17bf712c5ee40df`
  and `dadfb522ecf368066f9d8633bfd618b87b902c92eaaf69d8bc144a97065d7a4a`;
- frames 1 through 433 of engagement remained exact dry and frame 434 began
  wet motion; sentinel history did not leak, a nonzero retarget did not restart
  priming, zero mix cancelled it, and re-engagement replaced retained history
  before any delayed read;
- minimum, midpoint, and maximum independent-double errors were `0`,
  `7.67e-7`, and `2.103e-6`, below `2e-5`; impulse taps were 144, 288, and 431
  samples; correlation was `0.609244048`; whole-cycle imbalance was
  `0.026359632 dB`; the peak was `0.749705911` for a `0.75` input; transition
  maximum step was `0.009841640`; and the last nonzero tail sample was 414;
- every Machine and the mixed catalog passed midpoint and maximum-motion
  eight-voice finite, identity, cleanup, and no-limiter fixtures;
- the stereo-motion control trajectory was bit-deterministic, peaked at
  `0.148168`, had `0.00368196` maximum event-boundary delta and `0.027491`
  maximum other delta, and produced no step above `0.10` or non-finite sample;
- the callback fixture applied exactly 20 events, classified 12 as high cost,
  coalesced one global publication, and retained eight selected voices;
- all thirteen exact-dry rows passed the seven-pair `1.03` gate. The largest
  paired-median ratios were Stringline eight voices `1.018653`, Stringline one
  voice `1.013495`, and Phasine eight voices `0.995899`; mixed eight voices was
  `0.994863`;
- maximum motion was `1.214807` times dry at one Glassine voice and `1.058943`
  times dry for the mixed eight-voice fixture; moving mixed motion was
  `1.081504` times dry. All passed their respective `1.35`, `1.15`, and `1.20`
  gates;
- the required 36,864-byte, 32-byte-aligned `EngineStorage` and 20,432-byte
  `Engine` layouts passed their compile-time and host checks; and
- `make firmware-analog` passed accepted `BOOT_SRAM` placement at 149,052 image
  bytes, with 73,076 bytes of DTCM, 16,384 bytes of SRAM1, and binary SHA-256
  `6342f16ed27a584de4e10bffdf1336e63855a31af9f0ae9a165c2fbfd092cfc2`.

The required `make firmware` build failed at link: it used 134,572 of 131,072
FLASH bytes and overflowed by 3,500 bytes. The declared entry margin was 2,236
bytes, so Candidate B added 5,736 bytes to this development surface. This is
not evidence against `BOOT_SRAM` production capacity; it is failure of a
separately declared baseline build and cannot be converted into a pass by
omitting the effect from USB firmware or citing analog placement.

Raw timing logs were
`/private/tmp/variasynth-motion-entry-finalcost2.S8TrSj` (SHA-256
`1f0fe67c06347957c533cedab2d3be2afec3fd3d1a79f1f8584481a1949d4639`) and
`/private/tmp/variasynth-motion-candidate-finalcost2.Ud6qn6` (SHA-256
`596743c21df0e36f0face921e8c17c2bf38c7f3401838bb50b89cadf230301e7`).

Inference: the primed-dry lifecycle solved Candidate A's disabled-cost defect,
and the effect itself met its numerical, signal, output, callback, and wet-cost
contracts. The remaining failure is executable size, not DSP correctness or
real-time cost. Recovering 3,500 bytes after overflow would be a new
development-surface or code-size experiment, not a permissible post-failure
tuning of this candidate.

Disposition: Candidate B is rejected under the predeclared direct-image stop
rule. Its implementation is removed rather than committed and is not a source
capability. The direct USB development surface remains common with the analog
engine; no backend-specific omission, relaxed limit, hardware action, or
product decision is implied. A future motion effect requires a new declaration
with a first-class flash budget, or a separately accepted change to the direct
development surface before DSP implementation resumes.
