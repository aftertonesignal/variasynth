# Live common output-filter response — 2026-08-03

**Status:** closed negative host result. Candidate B failed the frozen moving
cost gate; forward restoration `e022ea1` returns the synthesis, tests, and
tools exactly to accepted source `4d26ef8`. No listener acceptance, firmware
installation, or hardware action occurred.

## Question

Can the accepted common CC 15 low–band–high response coordinate become one
continuous live Part gesture across Modaline, Stringline, Phasine, and Glassine
without changing any static response sample, filter pole or integrator state,
Machine lifecycle, fixed object size, or the common eight-slot real-time
budget—and does the result actually sound like useful spectral motion rather
than another categorical switch?

## Entry state and boundary

- Repository entry: clean `main` at `4d43383`, synchronized with
  `origin/main`.
- Current synthesis and experiment-tool source: `4d26ef8`, exact against the
  accepted pre-additive Phasine tree.
- Release and combined ASan/UBSan suites pass 17/17.
- The current USB and analog feature-capacity BINs are 138,212 and 151,924
  bytes with SHA-256 values
  `35ff2d7f714d929edaa0f54e8d620cd7a701304cf82a5914969c62809ffbfbca`
  and
  `3adc27d32080428bfcdfc2d252fc27910658325c39c908977199ff6f0332d00d`;
  their padded CRCs are `0x2b821f03` and `0xeeb0e94c`.
- Direct compatibility overflows by 5,924 bytes, the current non-gating D-036
  result.
- `OutputFilterProgram`, `Program`, `PreparedVoiceStart`,
  `StereoOutputFilter`, host/Arm `VoiceSlot`, `Engine`, and `EngineStorage` are
  20, 176, 496, 112, 1,400/1,384, 20,360, and 36,864 bytes.
- Seed 1 retains installed source `e34ebe0`, bundle/BIN
  `1261faa5b3007e7caed97b8fc08787f11b0963603b69e8a1628bcda836196222`,
  and CRC `0x95acd9c7`. Seed 2 retains its standalone alpha. These are handoff
  facts, not a fresh inventory.

The completed
[catalog surface gap audit](2026-08-03-catalog-surface-gap-audit.md) selects
this experiment over live Phasine bend, another Structure control, another
effect, common ADSR, and generic modulation. The existing static response law
and CC mapping remain accepted under
[common output-filter response](2026-08-02-common-filter-response.md).

This slice may change only response timing, physical-voice selector state,
Part-qualified publication, conservative callback classification, focused
host tests/probes/benchmarks, one listener renderer, and the corresponding
current documentation. It may not change the response map, low/band/high
signals, cutoff, resonance, contour, tracking, Machine DSP, calibration,
allocator, stereo motion, controller number, Program representation,
persistence, effect graph, Seed role, or hardware topology.

Neither Seed may be inventoried, reset, sent MIDI, captured, placed in DFU,
written, or otherwise contacted.

## Existing law retained exactly

CC 15 already maps MIDI 0/64/127 to signed Q1.7 `-127/0/+127`, with every
intermediate value monotonic. The filter already computes one low and one band
output from its accepted state-variable recurrence and derives high as:

```text
high = input - damping * band - low
```

The stable selector remains:

```text
r = -1: response = low
-1 < r < 0: response = lerp(low, band, r + 1)
r = 0: response = band
0 < r < 1: response = lerp(band, high, r)
r = +1: response = high
```

No gain compensation or alternate response topology is introduced. A note
started at any of the 128 CC values must produce the exact same binary32 sample
stream as entry. The experiment changes only whether the selector coordinate
may move after note start.

## Frozen motion law

Each physical filter owns one finite normalized selector `current` in
`[-1, +1]` and one signed Q1.7 target. On a live target publication:

```text
target = float(response_q7) * (1 / 127)
c      = 1 - exp(-ln(1000) / (0.005 * sample_rate))

while moving:
    current = current + c * (target - current)
    if abs(target - current) <= 0.00002:
        current = target
        moving  = false
```

At 48 kHz, `c` is binary32 `0.02837204933`. The coefficient is the common
filter's existing five-millisecond/60 dB trajectory convention; the explicit
epsilon is the exact-termination contract, not a second time constant. A
read-only binary32 calculation over every endpoint distance established a
worst-case 400-frame convergence, 8.333 milliseconds at 48 kHz. The
implementation probe must reproduce or improve that bound before acceptance.

The recurrence is monotonic and cannot overshoot because `0 < c < 1`.
Retargeting starts from the current physical coordinate, not the prior origin.
Repeated identical targets are no-ops. Multiple CC 15 events staged before one
audio boundary coalesce to the final Part value and begin no intermediate
trajectory.

This fixed first candidate must not change the coefficient or epsilon after
listening. A slower, faster, linear, equal-power, or level-compensated law is a
new experiment rather than a repair hidden inside this one.

## Physical ownership and publication

- Raw Q1.7 response remains in each Part's `OutputFilterProgram`.
- A fresh voice starts with `current == target` and no movement. This preserves
  all static response samples and avoids adding a note-on onset.
- CC 15 stages raw Part state and marks one internal four-bit response dirty
  mask. It does not request the generic Part publication path, because a
  selector change needs no pan preparation, filter trigonometry, tracking
  preparation, or unrelated active-voice target update.
- The existing once-per-block `PublishPartParameterTargets` boundary invokes a
  separate bounded response publisher after generic Part target publication.
  It visits at most four Parts and eight slots, and clears only the response
  mask it consumed. Immediate `ControlChange` uses the same boundary.
- A matching current voice receives the new target. A matching pending
  recipient has only its immutable `PreparedVoiceStart` response updated; it
  does not begin DSP or inherit the donor's trajectory.
- Another Part, a donor belonging to another Part, and current voices whose
  resident Part or Structure differs from future raw selection remain exact.
- If CC 15 and CC 24/25 are in one staged batch, the prepared base-filter
  target is published first and the independent selector target second. Both
  trajectories begin at the same render boundary, but no pole, damping,
  integrator, contour, key ratio, or selector state is shared.
- NoteOff, AllNotesOff, natural termination, same-Part retargeting, cross-Part
  replacement, allocation, and the 48-sample exact-zero seam retain their
  accepted meanings.

CC 15 enters the conservative high-cost event union because live publication
may visit all eight slots. The 16-high-cost/40-total analog callback bounds do
not change.

## Bypass composition

Stable exact bypass remains bit-exact dry and skips the complete filter. A
response target received while stably bypassed sets both current and target
immediately and performs no audio-rate motion. Re-engaging the filter therefore
reveals the latest response without a hidden selector onset.

If the filter is already moving to or from bypass, the response may move while
the wet trajectory is active. Reaching exact bypass snaps the response to its
latest target, clears response movement, cancels the existing contour, clears
the existing integrators, and returns exact dry. Response motion must never
keep an otherwise stable bypass on the processed path.

## Frozen representation

The layout audit found a truthful fixed-size representation; implementation
must use it or stop for a new declaration.

`StereoOutputFilter` is 112 bytes. Its stored
`OutputFilterContourConfiguration` currently occupies 16 bytes, but
`duration_samples` is copied into `contour_remaining_samples_` during `Start`
and is never again read as contour configuration. Replace the stored object
with three explicit floats—contour `g_ratio`, `decay_ratio`, and `key_ratio`—
and use the fourth word for `response_current_`. Keep the terminal target
`response_q7_` byte and use the existing last padding byte for
`response_moving_`. The following coefficient and state offsets must remain
unchanged.

`Engine` has five tail-padding bytes after its current pressure mask. Add one
`response_dirty_part_mask_` byte there. Preserve exact host and Arm sizes; do
not widen the Engine ceiling, encode mutable state into float bits, put
physical selector evolution in shared Part state, or add external storage.

The implementation must prove:

- `StereoOutputFilter` exactly 112 bytes;
- `Program` 176 and `PreparedVoiceStart` 496 bytes;
- host/Arm `VoiceSlot` exactly 1,400/1,384 bytes;
- `Engine` exactly 20,360 bytes;
- `EngineStorage` exactly 36,864 bytes and aligned to 32; and
- fixed publication snapshots remain trivially copyable.

## Render and numerical contract

- Static response uses the exact entry endpoint branches and interpolation
  arithmetic. Stable response adds no scalar update.
- Moving response adds one bounded predicate and one multiply/add per active,
  engaged physical filter before the unchanged selector algebra.
- Stable bypass performs neither response recurrence nor selector algebra.
- Response current and target remain finite and in `[-1, +1]`, movement is
  monotonic, and exact termination occurs within 400 frames at 48 kHz for
  every legal start/target pair and rapid retarget sequence.
- No division, transcendental, coefficient preparation, allocation,
  deallocation, I/O, USB call, lock, exception, logging, graph mutation, or
  unbounded loop enters the sample path.
- Existing finite-state, denormal flushing, output step threshold `0.10`,
  limiter threshold `0.92`, and one-render-per-performance-frame contracts
  remain unchanged.

## Required host fixtures

### Scalar and filter-state probe

Add an independent double reference cast at the declared binary32 boundary.
Sweep all 128 MIDI targets from every one of the 128 static starts, both full
endpoint directions, at least 100,000 deterministic rapid retarget sequences,
stable bypass, bypass engagement/disengagement, and simultaneous cutoff and
resonance motion. Record maximum coordinate error, convergence frames,
overshoot, non-finite state, and exact target termination.

Every static start must remain bit-identical to entry. Endpoint branches must
still return the exact low, band, and derived high values. Moving output must
agree with the independent selector/reference state within `2e-5`.

### Lifecycle and ownership

Cover all four Machines, four Parts, one and eight current voices, same-Part
and cross-Part replacement, all eight pending recipients, future Structure
selection, CC coalescing, live CC 24/25 composition, contours, key tracking,
bypass, release, panic, natural termination, and allocator churn. The final
staged CC 15 value must be the only target published at the boundary. Pending
state may change; donor audio and another Part must not.

### Level, step, and limiter surface

For each Machine, render one and eight voices at CC 15 values 0, 32, 64, 96,
and 127, at reset and maximum resonance, both stable and during full-range
motion. Record peak, RMS, integrated energy, maximum output/boundary/interior
step, limiter engagement, finite state, active/final-zero state, and a
deterministic sample hash.

The static rows are comparison authority; the experiment does not normalize
low, band, or high responses. Every moving row must remain finite and
deterministic, contain no sample at or above `0.92`, report no limiter
engagement, add no step above `0.10`, and return to exact zero. A large level
change may still fail listening even when mathematically expected.

## Cost, callback, build, and path gates

1. Seven alternating entry/candidate Release pairs must put stable default
   low-pass eight-voice render at no more than `1.03` times entry. Its complete
   Float32 output remains byte-identical.
2. Seven candidate pairs must put full-range moving response at no more than
   `1.03` times the matched stable response for each eight-voice Machine. The
   worst Machine is the gate.
3. A 16-event live CC 15 batch is high-cost, coalesces per Part, publishes at
   most once per dirty Part, and measures no more than `1.10` times a matched
   16-event live CC 24 batch. A 40-event CC 14 batch remains the cheap control.
4. Existing callback capacity, event ordering, pressure, common publication,
   and diagnostics regressions remain exact. The response path may visit at
   most eight slots per dirty Part and may not prepare filter coefficients.
5. Release and combined ASan/UBSan suites pass in full.
6. `make firmware-usb-boot-sram` and `make firmware-analog` pass reproducible
   feature-capacity, `BOOT_SRAM` placement, and resolved render/callback path
   inspection. `make firmware-usb-direct` is recorded but remains non-gating
   under D-036.

Any failed objective gate stops before listener acceptance unless the failure
is proven to be only a fixture defect and both the defect and corrected
evidence are recorded.

## Listener fixtures and gate

Only after every objective gate passes, create exact Float32 artifacts at 48
kHz with one shared post-render gain chosen from the largest peak across all
compared files. Do not normalize variants or response positions separately.
Play through the Mac's default `828` output with Bitwig inactive.

The sustained fixture holds a clearly audible Phasine source and then a
Glassine source while CC 15 traverses low to band to high and back in two
forms: discrete endpoint changes and a dense monotonic 128-step MIDI ramp.
The struck fixture uses overlapping Modaline and Stringline tails under the
same dense ramp. Timing, notes, velocities, filter cutoff/resonance, and gain
are fixed and disclosed in the completed record.

The question is narrow: is there an audible continuous low–band–high spectral
gesture with useful internal motion, including across the band-pass center,
rather than a static sequence or binary/sample-and-hold switch? Reject on a
click, zipper, categorical level collapse, unexpected pitch/body/envelope
change, or an inaudibly weak control. Passing accepts this one host/static live
response route only; it does not authorize hardware installation or a generic
modulation system.

## Provenance declaration

No new external paper, code, table, preset, manual, panel, asset, parameter
range, or competitor implementation was consulted. The low/band/high signals,
static interpolation, Q1.7 representation, and Zavalishin/Simper foundation
are already accepted and recorded. This experiment adds only an independently
specified scalar one-pole trajectory using Variasynth's existing
five-millisecond/60 dB convention, explicit exact termination, internal state
repacking, and bounded Part publication.

No commercial firmware, prior-project material, waveform, preset, control
surface, or
product behavior informed this declaration. **Disposition before code:**
independently specified candidate authorized only for bounded host evaluation;
not product acceptance or legal clearance.

## Sequence and rollback

1. Commit this declaration and matching handoff, plan, journal, MIDI, and
   provenance updates before source.
2. Implement only the frozen state, motion, selective publication, callback
   classification, probes, tests, benchmarks, and listener renderer.
3. Run reference, identity, ownership, bypass, level, step, limiter, layout,
   cost, callback, Release, sanitizer, firmware, placement, and resolved-path
   gates in that order.
4. Render and replay the listener fixtures only after objective acceptance.
5. If the listener gate passes, record host/static acceptance in a separate
   commit. If any gate fails, restore exact `4d26ef8` synthesis behavior in a
   forward commit and preserve the negative evidence.

No hardware checkpoint is authorized by this declaration.

## Candidate A provisional screen — low-pass denominator was not matched

Candidate A implemented the frozen byte-target representation without changing
the declared motion, ownership, bypass, callback, or fixed-size contracts. It
was never committed, installed, or played. Neither Seed was contacted.

The work reached the cost gate with the following credited evidence:

- Release and combined ASan/UBSan passed 18/18;
- all 16,384 static/target pairs and 100,000 deterministic rapid retargets
  stayed finite, monotonic, bounded, and exact, with maximum binary32/double
  coordinate error `0.000000272` and worst-case convergence of 400 frames;
- `OutputFilterProgram`, `Program`, `PreparedVoiceStart`,
  `StereoOutputFilter`, host `VoiceSlot`, `Engine`, and `EngineStorage`
  remained exactly 20, 176, 496, 112, 1,400, 20,360, and 36,864 bytes;
- all 160 one/eight-voice Machine, response, resonance, and stable/moving
  surface rows were deterministic, finite, limiter-clean, step-clean, and
  returned to exact zero;
- a separately compiled entry/candidate catalog surface, now carrying exact
  per-channel Float32 hashes, was byte-for-byte identical at all static rows;
  both reports have SHA-256
  `1fe031ddb722a6f3005bfec6270dfdc8db267078cd20684d2061d387735835dd`;
- the 16-event live CC 15 batch was correctly high-cost, coalesced by Part,
  validated all eight pending recipients, and measured far below the matched
  live CC 24 batch; and
- the stable candidate/entry median paired ratios were `1.010298` Modaline,
  `1.007979` Phasine, `1.023776` Stringline, and `1.008667` Glassine, all below
  `1.03`.

The first seven alternating candidate moving/stable screen appeared to fail
only Modaline. Median paired ratios against a static exact low-pass were:

| Machine | Moving / low-pass stable | Provisional screen |
| --- | ---: | ---: |
| Modaline | `1.057540` | Above `1.03` |
| Phasine | `1.028296` | At or below `1.03` |
| Stringline | `0.984414` | At or below `1.03` |
| Glassine | `1.018139` | At or below `1.03` |

The raw timing report is
`build/live-response-render-timing-seven-pairs.txt`, SHA-256
`bc567e61904c6dfff5a6ea7faabda1dd2c04a857b6811dfc0ed1b28d39004873`.
The checksum was identical across every stable entry/candidate run and changed
deterministically for the moving fixture. One uncredited branch-only code-shape
check left Modaline near `1.06`; it was removed rather than substituted for the
seven-pair result.

This correctly stopped firmware, placement, resolved-path, and listener work,
but an audit before Candidate B's credited timing found that it was not gate 2.
Gate 1 explicitly names stable default low-pass for the entry/candidate
identity comparison. Gate 2 instead names a **matched stable response** for the
moving comparison. The tool had reused gate 1's exact low-pass endpoint, whose
selector returns `low` without either interpolation branch. The moving sweep
necessarily spends most frames in low-to-band or band-to-high interpolation.
The provisional ratio therefore combined selector-topology cost with motion
cost and cannot reject Candidate A or credit Candidate B. The raw observation
is retained; its gate attribution is withdrawn.

The listener renderer was accidentally exercised as a tool check before the
cost gate completed; those generated WAVs were not played, are not acceptance
evidence, and must be regenerated only after a later candidate passes every
objective gate.

### Corrected matched-stable fixture

Before any Candidate B timing is credited, gate 2 is fixed as follows:

- the static side renders 50,000 timed blocks at signed response Q1.7 `-64`
  and 50,000 at `+64`, using the same 1 kHz, maximum-resonance filter, eight
  notes, Machine Program, 100-block warmup, 1,000-block activation segments,
  process clock, and total 100,000 timed blocks as the moving side;
- `-64` exercises stable low-to-band interpolation and `+64` exercises stable
  band-to-high interpolation. Equal duration mirrors the moving schedule's
  negative/positive distribution while conservatively replacing its cheaper
  exact zero and endpoint samples with interpolation work;
- the two elapsed times and checksums combine into one static trial before the
  seven-pair median is calculated; and
- gate 1 retains its separate exact-low-pass entry/candidate fixture.

The moving side, seven-pair order, `1.03` limit, source, notes, filter,
activation segmentation, and timing clock do not change. This correction makes
“matched” concrete; it does not raise the limit or subtract measured work.

## Candidate B declaration — direct Float32 target, derived flags

Candidate A spends a signed-byte-to-Float32 conversion and normalization in
every moving physical filter on every sample. Candidate B was declared before
the matched-fixture defect was found; its representation remains independently
bounded, but it must not be credited as a repair for the provisional low-pass
ratio. Candidate B may change only that representation and the redundant state
predicates. All musical math,
coefficient, epsilon, target timing, publication, callback classification,
listener fixture, exact sizes, and gates above remain unchanged.

The final four-byte cell of `StereoOutputFilter` currently holds filter-moving,
contour-active, signed-Q1.7 response target, and response-moving bytes. Replace
that cell with one normalized binary32 `response_target_` in `[-1, +1]`:

- `SetResponseTarget` performs the accepted signed-Q1.7-to-normalized
  conversion once at publication and stores the exact target float;
- response movement is exactly `response_current_ != response_target_`, because
  the snap law already makes stable state bit-identical;
- filter movement is exactly `trajectory_ != 1.0f`, because every stable and
  snap path already writes exact one;
- contour activity is exactly `contour_remaining_samples_ != 0`; a disabled
  contour therefore stores zero remaining samples at reset/start/cancel;
- stable endpoint branches compare the exact normalized target to `-1`, `0`,
  and `+1`; intermediate static selection continues to use the exact current
  target and must remain bit-identical to entry; and
- diagnostic Q1.7 reconstruction rounds the stored target to its nearest legal
  signed value outside the sample path. An exhaustive 255-value test must prove
  exact reconstruction before this representation is accepted.

This is ordinary typed state, not bit packing, type punning, or encoded float
flags. `StereoOutputFilter` must remain exactly 112 bytes and every surrounding
layout must remain exact. Contour, filter-trajectory, bypass, and rapid-retarget
tests must prove that the derived predicates are truthful at every transition.

Candidate B must rerun Candidate A's full scalar, static identity, lifecycle,
surface, callback, seven-pair entry/stable, seven-pair moving/stable, Release,
combined-sanitizer, firmware, placement, and resolved-path evidence from
scratch. The limits do not move. No listener artifact may be regenerated or
played until all of those objective gates pass. Failure restores exact
`4d26ef8` synthesis behavior in a forward commit. Neither Seed may be
contacted.

## Candidate B result — rejected on corrected moving cost

Commit `4d908ff` implemented only the declared direct-Float32 target and
derived-predicate representation together with its focused tests, probes, and
benchmark fixture. It retained the five-millisecond/60 dB recurrence,
`0.00002` snap, 400-frame bound, response map, publication boundary,
high-cost classification, and every fixed size.

The reached evidence was internally coherent:

- every one of the 255 legal signed-Q1.7 values reconstructed exactly from
  the stored normalized Float32 target;
- focused filter, Engine, publication, and probe tests passed;
- the complete Release suite passed 18/18; and
- the corrected seven-pair fixture used the predeclared equal-duration
  Q1.7 `-64` and `+64` stable interpolation baseline, not the withdrawn
  exact-low-pass denominator.

The corrected median paired ratios were:

| Machine | Moving / matched stable | `1.03` gate |
| --- | ---: | --- |
| Modaline | `1.026661` | Pass |
| Phasine | `1.039826` | **Fail** |
| Stringline | `1.036907` | **Fail** |
| Glassine | `1.005198` | Pass |

The raw ignored timing capture is
`build/live-response-candidate-b-corrected-timing-seven-pairs.txt`, SHA-256
`5e3c76633d17148e18dff86658da1a42db8dcddec6a2b4989406c2d077ac0d9c`.
Stable and moving checksums were invariant across all seven pairs at
`105.456154` and `478.440002` respectively.

Because Phasine and Stringline exceeded the unchanged maximum, the experiment
stopped at objective gate 2. Candidate B receives no combined-sanitizer,
firmware, placement, resolved-path, listener, or hardware credit. In
particular, no listener artifact was regenerated or played after this failure,
and neither Seed was contacted.

Forward restoration `e022ea1` reverses candidate `4d908ff`. A tree comparison
proves `CMakeLists.txt`, `firmware/src`, `tests`, and `tools` are exact against
both pre-candidate `8d7b8ac` and accepted synthesis source `4d26ef8`. A fresh
restored Release build passes 17/17.

## Final disposition

Reject this exact per-sample live CC 15 trajectory under the frozen common
eight-slot cost gate. CC 15 remains the accepted next-strike low–band–high
response control: static anchors, interpolation, pending ownership, and exact
bypass behavior are unchanged. Do not reopen this candidate by raising the
`1.03` limit or by presenting the unplayed listener files as evidence.

A future control-rate or block-rate response trajectory would be a new motion
law with new continuity, alias, step, cost, and listener gates; it is not an
optimization of Candidate B. The next work slice must first refresh the
catalog-surface ranking against this negative result rather than automatically
promote a previously deferred candidate into source.
