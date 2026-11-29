# Phasine live resonance amount — 2026-08-03

**Status:** the five-millisecond candidate at `9c18ac3` is rejected by its
listener gate, and the 40 ms exponential revision is rejected by its moving-
render gate. The 100 ms linear slew fails moving cost, and the optimized 40 ms
evaluation fails the listener gate. The live replacement-crossfade law is
rejected. Commit `60d0581` restores accepted next-strike CC 19 behavior and
removes the experimental live path. No hardware action occurred.

## Question

Can Phasine make its existing normalized resonance amount on provisional CC 19
live for active and pending voices, with one bounded five-millisecond physical
mix trajectory, without changing the resonant frequency, the accepted default
render, another Machine's CC 19 policy, fixed representation sizes, or the
eight-slot real-time budget?

## Entry state and boundary

- Repository entry: clean `main` at `414c7b2`, synchronized with
  `origin/main`.
- Current accepted Engine implementation: `1cd4f53`.
- Release, separate ASan, and separate UBSan suites: 17/17.
- `PhasineParameters::resonance` already exists in normalized `[0, 1]`, maps
  from CC 19, defaults to exact zero, and is captured at the next note.
- Phasine already prepares one hard-synchronized resonant partial, one
  alias-bounded increment, and a normalized mix. No new oscillator, table,
  envelope, feedback path, or controller is required.
- `PreparedPhasineVoice` is 56 bytes and uses two terminal booleans plus two
  padding bytes for validity and a render-branch flag. Host `PhasineVoice` is
  112 bytes. `Program`, `PreparedVoiceStart`, host/Arm `VoiceSlot`, `Engine`,
  and `EngineStorage` are 176, 496, 1,400/1,384, 20,360, and 36,864 bytes.
- Current reproducible QSPI-stored, SRAM-executed builds are a 138,212-byte USB
  BIN with SHA-256
  `35ff2d7f714d929edaa0f54e8d620cd7a701304cf82a5914969c62809ffbfbca`
  and CRC `0x2b821f03`, and a 151,924-byte analog BIN with SHA-256
  `3adc27d32080428bfcdfc2d252fc27910658325c39c908977199ff6f0332d00d`
  and CRC `0xeeb0e94c`.
- Direct internal-flash compatibility currently overflows by 5,924 bytes. It
  remains a recorded non-gating result under D-036.
- Seed 1 retains installed source `e34ebe0`, bundle/BIN
  `1261faa5b3007e7caed97b8fc08787f11b0963603b69e8a1628bcda836196222`,
  and CRC `0x95acd9c7`. Seed 2 retains its standalone alpha. Those are handoff
  facts, not a fresh inventory.

This is one host-first Machine-surface experiment. It does not inventory,
reset, send MIDI to, capture, program, or otherwise contact either Seed. It
does not add a MIDI source, controller, generic matrix, Expression, common
envelope, effect, persistence schema, sequencer, allocator rule, Machine, or
Seed role.

## Read-only product-surface audit

The accepted catalog already has three distinct control policies:

- Modaline and Stringline prepare a strike and then ring from immutable
  recurrence state. Their existing physical controls remain next-strike.
- Glassine is continuously driven. CC 16 plus Channel Pressure already moves
  friction force on its 45 ms contact-acquisition trajectory. Live bow speed
  would be physically coherent, but the present voice has no current-speed
  cell: adding one would widen every `VoiceSlot` and the nearly full `Engine`.
- The common low–band–high filter response is deliberately next-strike. Its
  accepted role is sequenced articulation of a ringing voice's spectral view;
  reopening it as a live morph would contradict that contract and require a
  second response trajectory.
- Phasine already computes a hard-synchronized resonant burst for every sample
  when enabled. Its amount is an independent normalized mix, not a pole,
  frequency, phase increment, or coupled coefficient. Making only that amount
  live therefore changes a meaningful Machine gesture without rebuilding DSP
  or pretending the catalog has a generic modulation surface.

The selected relationship is **Phasine Resonance Amount**. It lets a short
sequenced or held Phasine event acquire and shed its metallic synchronized
partial after note-on. The musical intent is a focused spectral accent, not a
volume envelope, resonant filter, oscillator tune control, pad gesture, or
second brightness mapping.

## Frozen control contract

| Item | Contract |
| --- | --- |
| Name | Phasine Resonance Amount |
| Owner | raw `PhasineParameters::resonance`, then one prepared/fresh value and one per-voice moving value |
| Unit | normalized mix in `[0, 1]` |
| MIDI | existing provisional CC 19; linear `value / 127` |
| Default | `0`, exact resonant branch off |
| Fresh note | starts directly at the current Program value; no unintended smoothing attack |
| Active Phasine | moves to the latest CC 19 target with the existing five-millisecond one-pole coefficient and an exact convergence snap |
| Pending Phasine | pending snapshot receives the latest value and starts directly there only after the donor reaches exact zero |
| Other Machines | their existing CC 19 meanings and next-strike policies remain unchanged |
| Resonance ratio | existing CC 20, next-strike only |

The current oscillator phase, hard synchronization, once-per-cycle squared
window, resonance ratio, and anti-alias increment stay unchanged. CC 19 moves
only the final convex mix:

```text
output = lerp(phase_warp_signal, resonant_burst, resonance_amount)
```

The mix is bounded by its two endpoints and adds no feedback. A live change
does not restart either phase, retrigger the amplitude or distortion envelope,
change pitch, or reset a voice.

The five-millisecond value is the existing Phasine live-control one-pole time
constant, prepared once from sample rate. Stable state skips the update. A
binary32 convergence threshold must snap current exactly to target; the probe
must establish the threshold above the observed quantization floor before it
is frozen in source. It may not exceed `2e-5` without a new numerical reason.

## Alias-unavailable behavior

The existing preparation sets `resonance_increment` to zero when the requested
partial would reach or exceed Nyquist. With a nonzero static amount, the old
boolean still enters the resonant branch, whose sine remains at zero; that can
turn anti-alias rejection into an unintended crossfade toward silence.

This experiment closes that ambiguity. When `resonance_increment == 0`, the
resonant component is unavailable and resonance amount is an **exact no-op**.
Preparation and live publication canonicalize its effective target to zero.
No folded partial, clamped substitute frequency, or level reduction is
allowed. A note whose partial is available keeps the current exact hard-sync
law.

## Ownership and transition behavior

1. CC 19 mutates only the selected Part's raw typed Phasine payload.
2. `Engine::StageControlChange` requests live publication only when that Part's
   selected Structure is Phasine. The same controller remains next-strike for
   Modaline, Stringline, and Glassine.
3. The analog callback stages any number of allowed CC 19 events in order and
   publishes only the final Part value once at the block boundary.
4. `PublishPartParameterTargets` converts no new unit and walks the fixed eight
   slots once through a typed Phasine route.
5. A current voice is updated only when both its Part and physical Structure
   tag match. A current donor and pending recipient are considered separately;
   neither borrows the other's Part or Structure meaning.
6. A matching pending Phasine snapshot receives both initial and target mix so
   it begins at the final held value after commit. It remains silent and
   uninitialized while the donor fades.
7. A fresh inactive slot likewise starts directly at the held raw target. The
   smoother is only for an already sounding physical voice.
8. NoteOff, CC 123, inaudible-voice reclamation, same-Part reuse, cross-Part
   stealing, the 48-sample exact-zero replacement seam, and all four allocator
   policies remain unchanged.
9. Structure selection remains future-note state. A later live publication
   never retags a sounding voice.

CC 19 becomes conservatively high-cost in the backend event classifier because
its Phasine meaning can publish to eight voices. The canonical engine-controller
predicate already accepts CC 19 and must remain the single USB/analog decode
authority. The controller number is shared across typed Machines; diagnostics
must describe the conservative union rather than infer cost from a stale
selected-Structure guess.

## Compact representation

No fixed object may grow.

- Replace `PreparedPhasineVoice`'s redundant `resonant` and `valid` booleans
  plus their two padding bytes with one `float resonance_mix_target`.
- Retain the existing `resonance_mix` float as the physical current after the
  prepared snapshot is copied into a voice. A prepared or pending snapshot
  stores current and target equal.
- Replace the stored validity flag with a total
  `IsValidPreparedPhasineVoice` predicate. The default zero phase increment is
  the invalid sentinel; every public float and envelope field is checked for a
  finite, bounded representation.
- Replace the stored render-branch boolean with the exact physical current and
  target test. Once both are zero, the branch is off. While returning to zero,
  the branch remains active until the convergence snap.
- Reuse the existing prepared live-control coefficient for brightness and
  resonance amount. Do not add a coefficient, Part smoother, pending runtime
  object, packed float bit field, heap allocation, or external history.

This retains `PreparedPhasineVoice` at 56 bytes and host `PhasineVoice` at 112
bytes. Explicit host and Arm assertions must prove the unchanged public sizes
rather than infer them from one ABI. `Program`, `PreparedVoiceStart`,
`VoiceSlot`, `Engine`, and `EngineStorage` must retain the entry identities.

## Implementation boundary

Allowed source changes are limited to:

- Phasine prepared validation and current/target resonance-mix state;
- one bounded stable-or-moving mix update in `PhasineVoice::Process`;
- one typed current/pending route through `VoiceSlot`;
- CC 19 live publication for Phasine only and conservative event-cost
  classification;
- focused host tests, a deterministic resonance probe/listener artifact,
  render/callback benchmark rows, and current control/architecture docs.

No other Phasine parameter becomes live. CC 20 resonance ratio, phase and
resonance increments, brightness, distortion envelope, amplitude ADSR, output
filter, common level/pan, pressure mapping, and all other Machine control laws
stay outside the edit.

## Predicted invariants and gates

### Mapping, identity, and ownership

- CC 19 values 0 and 127 map exactly to `0.0f` and `1.0f`; all 128 values are
  monotonic and finite. Invalid Part/value or invalid prepared state fails
  closed.
- Reset/default whole-engine output, the existing default control trajectory,
  and every non-Phasine fixture remain byte-identical to entry.
- A fresh note at a stable available resonance amount remains sample-identical
  to entry source at the same Program value; only mid-note target changes add
  new behavior.
- Active Phasine moves measurably in the commanded direction, converges
  monotonically to exact target, and returns to exact zero branch state.
- Fresh and newly committed pending Phasine voices begin at the latest target
  without an extra attack. Current/pending same-Part and cross-Part ownership
  is exact under updates during both halves of replacement.
- Modaline, Stringline, and Glassine current, pending, and future renders stay
  bit-exact under matched streams except for each Machine's already accepted
  next-strike CC 19 meaning.
- CC 20 remains next-strike and cannot retune a sounding resonant partial.
- Immediate and staged CC 19 transactions leave identical Programs, pending
  snapshots, targets, and rendered samples.
- NoteOff, CC 123, missing note-off reclamation, release, steal, cancellation,
  and final zero retain their existing results.

### Numeric, alias, level, and listener

- Current and target amount remain finite in `[0, 1]`; the convex output mix
  cannot exceed the larger instantaneous endpoint magnitude.
- Available partials remain below Nyquist. Every unavailable-partial row is
  bit-identical to its resonance-zero control at static and live maximum.
- Low/high note, ratio, amount, velocity, envelope, pressure, filter, and
  replacement extremes produce only finite normal state and bounded samples.
- One- and eight-voice rows at amount 0, 0.25, 0.5, 0.75, and 1.0, plus moving
  0-to-1-to-0 rows, are deterministic, reach the requested voice count, record
  limiter engagement, and return to exact zero. Eight voices are the level
  authority; this experiment does not recalibrate Phasine.
- No event-local output step exceeds `0.10` or the unchanged matched-control
  maximum, whichever is larger. Naturally bright sample derivatives away from
  events are reported separately rather than mislabeled as clicks.
- The focused host probe emits one exact Float32 listener comparison with an
  unmodulated control and a matched held/short Phasine phrase whose available
  resonance amount moves `0 -> 1 -> 0`. The listener question is: does the
  gesture add and remove a coherent metallic synchronized accent without a
  click, zipper, unintended pitch shift, collapse toward silence, or loss of
  Phasine identity? Listening is required before host acceptance.

### Real-time, callback, representation, and build

- No allocation, deletion, I/O, USB call, lock, exception, division,
  transcendental, coefficient preparation, unbounded loop, or graph work
  enters `Engine::Render` or a render-reachable start.
- Stable exact-zero eight-Phasine render is at most `1.03` times entry across
  seven alternating entry/candidate pairs. Stable available maximum resonance
  is at most `1.03` times its matched entry row.
- Moving eight-Phasine resonance is at most `1.03` times stable maximum
  candidate resonance across seven candidate pairs.
- The existing moving-brightness row remains at most `1.03` times its paired
  entry result.
- A capacity-matched staged CC 19 batch is at most `1.10` times the current
  accepted Phasine CC 16 live-publication control. The candidate's unchanged CC
  16 row is at most `1.03` times entry. The callback retains at most 40 total
  and 16 high-cost events, one final publication per dirty Part, and visits no
  more than eight slots per publication.
- `PreparedPhasineVoice` remains 56 bytes; host `PhasineVoice` remains 112;
  `Program`, `PreparedVoiceStart`, host/Arm `VoiceSlot`, `Engine`, and
  `EngineStorage` remain exactly 176, 496, 1,400/1,384, 20,360, and 36,864
  bytes. Fixed snapshots remain trivially copyable.
- Release and separate ASan/UBSan suites pass. The focused probe self-test,
  control trajectory, render benchmark, callback benchmark, and catalog level
  rows pass their frozen gates.
- `make firmware-usb-boot-sram` and `make firmware-analog` pass reproducible
  QSPI-stored/SRAM-executed placement and resolved render/callback inspection.
  `make firmware-usb-direct` is recorded as the non-gating D-036 compatibility
  result and cannot reject the feature by overflow alone.

## Stop and rollback

The first failed identity, ownership, unavailable-partial, finite-state, output
step, limiter, fixed-size, paired-cost, callback, sanitizer, placement, or
listener gate stops acceptance. Correct the bounded representation or revert
the candidate; do not widen the Engine ceiling, weaken a threshold after seeing
the result, turn the route into a generic matrix, add hardware, or move work to
Seed 2.

If every host/static and listener gate passes, retain the source as an
uninstalled host/static capability and reconcile this record, `HANDOFF.md`, the
dated handoff, implementation plan, journal, architecture, and MIDI reference.
Hardware remains a separately declared future checkpoint.

## Five-millisecond candidate result — rejected

Candidate `9c18ac3` implements the declared normalized current/target mix,
typed active and pending publication, exact unavailable-partial no-op, total
prepared-state validation, conservative CC 19 event classification, and fixed
representation. Its focused functional, identity, layout, paired-cost,
callback, sanitizer, firmware, and placement gates passed. Those results do
not override the required listener gate.

The ignored Float32 stereo artifact
`artifacts/phasine-live-resonance-20260803.wav` contains 408,000 frames at
48 kHz, or 8.5 seconds, and has SHA-256
`e95178a404a1a23794a05bb577eacc1cf3d54dd19331a858c7fe5fbe42adbbce`.
It presents an unchanged held Phasine control first, then a matched held chord
whose CC 19 value moves `0 -> 1 -> 0`. The artifact was rendered on the host,
normalized only after rendering, and replayed unchanged with `afplay` through
the Mac's default `828` output. Bitwig and both Seeds were outside the path.

**Observed:** after requesting an exact replay, the listener reported: **“no,
it was abrupt like a sample-and-hold switch.”** The declared requirement for a
coherent accent without abrupt or zipper-like switching therefore failed.

**Control result:** the default catalog render and existing control-trajectory
render remained byte-identical to frozen entry, and the moving row was finite,
limiter-clean, responsive, deterministic, and below the declared output-step
limit. Those controls rule out a general identity regression, non-finite
failure, limiter event, or literal large sample discontinuity in this fixture;
they do not make the timbral transition perceptually continuous.

**Inference:** the five-millisecond one-pole coefficient moves through its
audible 10–90% interval in `10.986123 ms`; it reaches 99% in `23.025851 ms`
and only the low-level exact snap extends to `54.098891 ms`. The listener
result is consistent with a bounded but perceptually too-fast crossfade between
two distinct spectra. This is not evidence that the synchronized partial,
frequency, phase law, or normalized mix itself is defective.

**Unresolved:** this run does not select the slowest or fastest acceptable
trajectory. A slower path must still suit Variasynth's short, sequenced voice
identity, reach exact stable state, and preserve the passed render and callback
limits.

**Decision:** reject the five-millisecond motion and do not reconcile it into
the accepted architecture or MIDI contract. Preserve the passing implementation
and evidence as the comparison control while testing one slower, bounded,
resonance-only trajectory. Keep pitch, ratio, phase, window, level, envelope,
controller mapping, ownership, fixed layouts, and both connected boards
unchanged.

## Revised trajectory declaration — 40 ms candidate

The next candidate changes one causal variable. During resonance motion only,
multiply the existing prepared five-millisecond Phasine live-control
coefficient by exact binary32 `0.125f`. Do not change the brightness update.
At 48 kHz the resulting coefficient is approximately `0.000519749769`, with an
effective time constant of `40.072974 ms`, a 10–90% traverse of
`88.049323 ms`, 99% at `184.542863 ms`, and exact `2e-5` convergence snap by
`433.580690 ms` for a full-range move.

This reuses the existing prepared sample-rate-dependent value, adds one scalar
multiply only while resonance is moving, and adds no state, division,
transcendental, callback work, branch, controller, or representation growth.
Stable zero and stable nonzero rendering stay exact. Fresh and pending voices
still start directly at the held target; only an already sounding voice takes
the slower path.

The revised artifact is
`artifacts/phasine-live-resonance-40ms-20260803.wav`. It retains the exact
control, chord, MIDI values, event times, post-render normalization, delivery
path, and order of the rejected artifact. The only allowed sample difference
is the live resonance trajectory in the second cell.

The revised listener question is: does the second chord now acquire and shed
its metallic synchronized accent as a clearly continuous musical morph rather
than a sample-and-hold-like switch, without click, zipper, pitch movement,
collapse, loss of Phasine identity, or a response so slow that either direction
is obscured in the one-second gesture?

Before replay, require the focused Release tests and probe, exact default and
existing-trajectory entry identity, monotonic convergence, unavailable-partial
identity, one/eight-voice level and limiter rows, fixed sizes, and the frozen
moving/stable render-cost ratio. Callback publication is unchanged but its
focused control row must remain within the frozen limit. A passing listener
result then permits the final sanitizer and reproducible firmware/placement
confirmation. A second listener failure rejects this exponential trajectory;
do not keep shortening or lengthening it without declaring a different motion
law and comparison.

### Binary32 convergence correction before audition

The first focused test of the 40 ms coefficient correctly failed before any
new listener render. At exact target one, binary32 addition stopped changing
after 18,564 frames with current `0.9999427`, leaving residual
`5.7280064e-5`. The five-millisecond candidate's `2e-5` convergence threshold
therefore could not snap the slower rising trajectory, even though the same
mathematical recurrence converges in real arithmetic. Leaving that state would
charge every active voice a permanent moving-path update.

This is the numerical reason permitted by the original declaration to revise
the threshold. Freeze the 40 ms candidate's exact snap at `1e-4`, still 80 dB
below a full-scale normalized mix move and above the observed host floor by a
factor of 1.75. Direct binary32 simulation predicts exact rising and falling
snap after 17,847 and 17,717 frames (`371.8125` and `369.1042 ms`). The focused
voice test must reproduce bounded monotonic motion, a 4,000–4,500-frame
10–90% traverse, and exact stable endpoints within 17,500–18,500 frames before
the listener artifact may be rendered.

### 40 ms exponential result — rejected before listening

With the corrected `1e-4` snap, the focused voice test passed monotonic rising
and falling convergence, exact stable endpoints, and the declared 10–90%
window. The resonance probe retained every static hash, exact unavailable-
partial identity, deterministic motion, zero limiter and non-finite samples,
and final zero. The default catalog WAV remained byte-identical to entry at
SHA-256
`aa680a6ec1e0fb5ba7161d9aadd8b1401f7d86cd9750d06d9ca444cac0e48026`;
the existing control-trajectory WAV likewise remained byte-identical at
`dadfb522ecf368066f9d8633bfd618b87b902c92eaaf69d8bc144a97065d7a4a`.

Seven adjacent alternating pairs put moving 40 ms resonance over stable
maximum resonance at median ratio `1.037931397`, above the frozen `1.03`
limit. Individual ratios were `1.023819`, `1.046048`, `1.043613`, `1.032041`,
`1.037931`, `1.037399`, and `1.048030`. The focused CC 19/CC 16 callback
publication control remained inside its separate limit at median
`1.097972404` against `1.10`.

**Observed:** the slower exponential fixed the binary32 convergence failure
but failed the objective moving-render gate. No revised listener artifact was
rendered or played, and sanitizers and firmware were not rerun after this early
failure.

**Inference:** multiplying the existing coefficient extends the period during
which every sounding Phasine pays the moving recurrence, while retaining the
multiply-driven asymptotic tail. The result does not establish that a slower
audible transition is unaffordable; it rejects this evaluation law under its
declared cost.

**Decision:** reject the 40 ms exponential source before commit. Preserve its
focused results here, then test a separately declared fixed-time slew that
targets comparable audible duration without a quantization threshold or long
tail.

## Revised motion-law declaration — 100 ms full-scale linear slew

At the fixed 48 kHz Engine rate, move an active Phasine resonance mix toward
its target by at most `1 / 4800` per sample. A full-range change therefore
reaches exact target in 100 ms, and its 10–90% traverse is 80 ms, close to the
rejected 40 ms exponential's 88 ms audible traverse. A smaller MIDI move takes
proportionally less time. When the remaining distance is no larger than one
step, assign the exact target.

The moving path is one target subtraction, one absolute-distance comparison,
one direction comparison, and one signed add. It has no coefficient multiply,
division, transcendental, counter, epsilon, asymptotic tail, new field, or
sample-rate preparation. The division in the source constant must fold at
compile time. Stable current-equals-target state still bypasses all motion
work; fresh and pending starts still begin directly at the held value.

The focused test must show monotonic exact full-range arrival within
4,790–4,810 samples in both directions and a 3,830–3,850-frame 10–90% traverse.
Every preceding identity, ownership, alias, level, limiter, callback, layout,
and lifecycle gate remains unchanged. Seven adjacent alternating moving/stable
pairs must return to at most `1.03` before the revised listener WAV may be
rendered. The listener question and one-second gesture remain exactly as
declared for the 40 ms candidate.

If the linear slew passes those objective gates but still sounds switched or
sounds mechanically ramped, reject it at the listener gate. Do not retain
either failed exponential candidate as accepted source, and do not move the
work to hardware to decide a host-audible failure.

### 100 ms linear-slew result — rejected before listening

The focused voice and resonance probes passed the declared 4,790–4,810-frame
full-range arrival, 3,830–3,850-frame 10–90% traverse, monotonic endpoints,
determinism, static hashes, unavailable-partial identity, limiter, finite, and
cleanup gates. Seven adjacent alternating moving/stable pairs nevertheless
produced median ratio `1.071056461` against `1.03`; the individual ratios were
`0.936892`, `1.060997`, `1.071056`, `1.072334`, `1.064850`, `1.092354`, and
`1.073691`. The first pair contains the expected process warm-up outlier; the
median remains an unambiguous failure. Callback publication, which the motion
law does not change, passed at median `1.036030341` against `1.10`.

**Decision:** reject the branch-heavy linear slew before source commit,
listener render, sanitizer, or firmware work. Removing coefficient multiplies
does not help if direction and arrival branches cost more in the true moving
path.

## Evaluation-only declaration — constant 40 ms coefficient

The fixed Engine rate is 48 kHz. The rejected 40 ms exponential evaluates
`0.125f * brightness_coefficient` to exact binary32
`0.00051975250244140625f` (`0x3a084000`) at that rate. Replace only that
runtime product with the constant. Retain the corrected exact snap at `1e-4`,
the same target/current state, and the same update order.

This candidate removes one moving-path multiply without changing any computed
mix sample from the corrected 40 ms exponential control. A deterministic
trajectory regression must prove current and target equality against an
independent recurrence using the exact constant. The fixed-rate constant is
allowed only because 48 kHz is a load-bearing whole-Engine invariant; it is not
permission for a second sample rate or a hidden rate-dependent Machine mode.

Run the focused functional and seven-pair moving/stable gates first. Acceptance
still requires ratio at most `1.03`. If cost passes, prove default and existing
trajectory identity, render the declared revised listener comparison, and ask
the same continuous-morph question. If cost fails, reject live CC 19 rather
than weakening the gate or adding packed state tricks.

### Constant-coefficient 40 ms result — rejected by listening

The exact constant reproduced the corrected 40 ms exponential's moving sample
hash `0x59ddfb4ea167d431`, while removing its extra coefficient multiply. The
focused voice and resonance probes, 18/18 Release suite, exact default catalog
WAV, exact existing control-trajectory WAV, unavailable-partial identity,
finite, limiter, output-step, cleanup, and fixed-layout checks passed. Seven
adjacent alternating moving/stable pairs produced median ratio `1.021765220`
against `1.03`. The evaluation optimization therefore passed without changing
the sound under test.

The ignored revised Float32 listener artifact
`artifacts/phasine-live-resonance-40ms-20260803.wav` contains 408,000 frames at
48 kHz and has SHA-256
`4b05874dc0ba3cc05fcb4314ca33f3cc04c50781912f6e26891dcea717f8522d`.
It retained the exact control, chord, event times, `0 -> 1 -> 0` values,
post-render normalization, order, and default `828` delivery path of the
rejected five-millisecond artifact. It was played twice unchanged.

**Observed:** after the exact replay, the listener reported: **“the transition
between the resonances was slightly smoother but still very much a binary
change. not a crossfade if that's what you are intending.”** The required
continuous musical morph therefore failed a second time. Final sanitizers and
firmware were not run after that failure.

**Control result:** slowing the audible 10–90% traverse from about 11 ms to
about 88 ms made the change only slightly smoother. Static eight-voice RMS
falls from `0.067867673` at resonance zero to `0.030117111` at maximum, a
`7.056993 dB` reduction; peak falls `4.004636 dB`. The current law is
`lerp(phase_warp, resonant_burst, amount)`, so it removes the Machine's core as
it introduces a substantially quieter component.

**Inference:** the listener result and level surface weaken transition time as
the primary explanation. The stronger hypothesis is that a replacement
crossfade between two unequal spectra is categorically perceived even when its
coefficient trajectory is continuous. This experiment's stated musical intent
was to acquire and shed a metallic accent while preserving Phasine identity;
the replacement law itself works against that intent.

**Decision:** reject live CC 19 under the existing replacement-crossfade law.
Do not make it slower again, weaken the listener question, accept the passed
cost in its place, or install it on hardware. Reconcile the product source back
to next-strike CC 19 unless a separately declared Structure experiment earns a
different static resonance law. The smallest credible new thesis is additive:
retain the phase-warp core and introduce a bounded resonant accent. That would
change static Phasine sound and eight-voice level, so it is not a correction
inside this experiment and must begin with its own mathematical, level,
provenance, cost, and listener declaration.

## Source restoration and closeout

Commit `60d0581` removes the rejected live publication route, per-voice moving
state, experimental probe, and benchmark modes without rewriting the candidate
history. Product, CMake, and benchmark source in that commit is exact against
accepted source `1cd4f53`. Two focused regressions remain: all 128 CC 19 values
map monotonically without requesting live publication, and a pending Phasine
start retains its immutable prepared resonance value across the replacement
boundary.

The restored Release suite passes 17/17. The combined ASan/UBSan suite passes
17/17. Frozen default and existing control-trajectory renders are byte-exact at
SHA-256
`aa680a6ec1e0fb5ba7161d9aadd8b1401f7d86cd9750d06d9ca444cac0e48026`
and
`dadfb522ecf368066f9d8633bfd618b87b902c92eaaf69d8bc144a97065d7a4a`.
The restored 138,212-byte USB and 151,924-byte analog feature-capacity images
pass `BOOT_SRAM` placement at their entry hashes. Direct compatibility still
overflows by 5,924 bytes, the unchanged non-gating D-036 result.

This closes the experiment as a negative result with accepted behavior
restored. CC 19 is next-strike state. The alias-unavailable correction was part
of the rejected representation and is not silently retained. Any additive
resonant accent is a new Phasine Structure experiment, not unfinished work in
this record. Neither connected Seed was enumerated, reset, sent MIDI, captured,
placed in DFU, written, or otherwise contacted.
