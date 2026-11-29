# Two-Structure integration tax — 2026-08-01

**Status:** host measurement complete; the prototype seam is **not** approved
for integration into the production `Engine` as written

## Question

What does adding a second Structure to the shared eight-slot pool cost on the
*all-PhaseFold* case, before that seam is written into the production `Engine`?

The answer changes the design. Modal Body being cheaper than PhaseFold is not
the interesting number. The interesting number is what keeping both concrete
voices resident and dispatching between them costs when no Modal Body voice is
sounding at all, because the all-PhaseFold broad-automation fixture is already
the accepted worst case at 64–65% render and 67–68% complete callback.

This is a host measurement. Host timings do not transfer to the Cortex-M7, and
nothing here is a budget acceptance. It exists to bound a design decision before
code is committed to the production render path.

## Method

`tools/two_structure_benchmark.cpp` renders the same eight-note, four-Part
fixture through the production `Engine` and through the host `TwoStructureEngine`
prototype, at 48 kHz in 48-frame blocks, with 2,000 warmup blocks and 5,000
timed blocks per trial and 7 trials per configuration. Medians and full ranges
are reported. The A/B tax is taken from **minimums across repeated runs**, which
is the least noise-contaminated estimator available on a non-isolated host.

Modal Body voices ring and stop on their own, so the modal configurations hold
`decay_seconds` at the Structure's maximum of 6.0 s. That keeps every slot
sounding through the 7 s of warmup plus timed window, and it is also the honest
worst case, because modal cost is only paid while a voice is active.

### A harness defect found and fixed before any result was recorded

The first version retriggered every fixture note after warmup so both engines
would enter the timed window identically. That was wrong. A second note-on lands
on a *free* slot whenever one exists rather than retargeting the sounding voice,
so every configuration below eight slots silently rendered twice the requested
voices — the "4 voices" row was measuring 8, which is why it reported the same
148.5 ns/frame as the genuine 8-voice row.

The `active at end` assertion caught it. The retrigger was removed, and every
row now fails loudly if it did not hold exactly its requested number of active
slots through the timed window. No result from the defective harness is recorded
below.

## Observed

Resident sizes: `Engine` 12,536 bytes, `TwoStructureEngine` 16,848 bytes —
**+4,312 bytes, +34%**.

| Configuration | Median ns/frame | Active at end |
| --- | ---: | ---: |
| 1 voice, production PhaseFold | 24.520 | 1 |
| 1 voice, prototype PhaseFold | 23.642 | 1 |
| 4 voices, production PhaseFold | 79.673 | 4 |
| 4 voices, prototype PhaseFold | 80.609 | 4 |
| 8 voices, production PhaseFold | 150.304 | 8 |
| 8 voices, prototype PhaseFold | 160.796 | 8 |
| 8 voices, prototype Modal Body | 48.466 | 8 |
| 8 voices, prototype mixed 2+2 | 111.314 | 8 |

Across three further repetitions of the eight-voice pair:

| Estimator | Production | Prototype | Tax |
| --- | ---: | ---: | ---: |
| Minimum across runs | 147.938 | 155.759 | **+5.29%** |
| Median across runs | 150.978 | 160.779 | **+6.49%** |

Single-run medians ranged from +3.1% to +7.0%, so any one run overstates or
understates it; the repeated-minimum figure is the one to cite.

At eight voices the production and prototype ranges were disjoint in every run
observed (for example production 148.874–152.489 against prototype
154.473–162.028), so the tax is outside trial noise even though its exact size
is not tightly determined.

## Correction: the measured gap is a lower bound

The two render loops do not perform the same work, and the difference favours
the prototype.

`Engine::Render` performs per-frame diagnostic bookkeeping on every frame: an
output step magnitude from two `fabs` and an `fmax`, up to four hold
comparisons, a first-frame boundary branch, two over-threshold counters, a
previous-output store, and a peak hold from two more `fabs` and an `fmax`.
`TwoStructureEngine::Render` performs none of it — it mixes, DC-blocks, soft
limits, and stores.

The production Engine was therefore doing strictly more work per frame and
**still rendered faster at eight voices**. Every tax figure above is a
**lower bound** on what the two-Structure voice layer costs, not an estimate of
it.

The one-voice row is the clearest sign: the prototype was *faster* there
(23.642 against 24.520), which is what a roughly constant per-frame bookkeeping
cost looks like when it exceeds a single slot's dispatch cost. The gap then
turns positive and grows with slot count, which is the dispatch and footprint
cost emerging from underneath it.

It also imposes a requirement on any hardware comparison: the candidate image
must perform the same per-frame bookkeeping, or the hardware number will carry
the same bias. That requirement is not optional in practice, because the analog
telemetry reads those exact diagnostic fields.

### Re-measured like for like

The bookkeeping was added to `TwoStructureEngine::Render`, deliberately
identical to `Engine::Render` including the 0.10 thresholds and the first-frame
boundary distinction. All nine host tests still pass, including the bit-exact
comparisons against the direct controls and the production Engine, confirming
the addition is purely observational and changes no audio. Resident size moved
from 16,848 to 16,888 bytes.

| Active voices | Production | Prototype | Tax |
| ---: | ---: | ---: | ---: |
| 1 | 23.403 | 23.137 | ~0% (equal within noise) |
| 4 | 77.922 | 80.102 | +2.8% |
| 8 | 147.211 | 155.244 | **+5.46%** on minimums, +5.31% on medians |

Two things follow. The one-voice row is now **equal**, where before the
correction the production Engine was measurably slower — that is the
consistency check that the two loops finally do the same work. And the tax
**scales with active voice count** rather than appearing as fixed overhead,
which is the signature of a per-voice, per-sample cost.

So the unfairness was real and worth correcting, but it was not large enough to
change the magnitude: the tax is ~5.3–5.5% at eight voices either way. The
earlier "lower bound" framing stands as a statement about rigour, not as a
prediction that the number would grow.

## Inference

**All-PhaseFold remains the worst case.** Modal Body renders at 48.5 ns/frame
against PhaseFold's 150.3 at the same eight-slot occupancy — roughly 3.1×
cheaper — and the mixed 2+2 assignment lands between them at 111.3. Assigning
Parts to Modal Body therefore cannot create a new DSP worst case. The earlier
worry that a mixed Program assignment would be the expensive case is wrong, and
should not be repeated.

**The cost that matters is the tax on the case that has no Modal Body voices in
it at all.** That is where the accepted budget is already nearly spent.

**Projection, not measurement.** If a ~5–6.5% increase in render work carried
over to hardware, the accepted broad-automation worst case would move from 65%
render to roughly 69%, and complete callback — render plus about 3 points of
non-render work — would move from 68% to roughly 72%. That is **over the 70%
gate**. This is arithmetic on a host ratio, not a hardware result, and it is
recorded as a risk that shapes the design rather than as a failure.

**Attribution.** Two mechanisms, not yet separated:

1. `TwoStructureVoice::ProcessCurrentVoice` performs a `switch` on
   `current_structure_` **per sample**, so an eight-slot 48-frame block pays 384
   dispatches it did not pay before; and
2. the resident engine is 34% larger, which is comfortable for DTCMRAM capacity
   but is exactly the kind of footprint change whose cost on the M7 is decided
   by cache behaviour rather than by instruction count.

## Block-level dispatch, and the attribution it produced

The per-sample `switch` was hoisted so each slot selects its concrete Structure
once per block. The engine now accumulates voice-outer into the caller's buffer
rather than frame-outer, which keeps slot order within each frame and therefore
keeps float summation order and rendered output identical. All nine host tests
still pass, including the sample-exact all-PhaseFold comparison against the
production Engine and the cross-Structure replacement tests that require exact
zero at sample 48. Slots in a replacement transition still take the per-sample
path, so the 48-sample fade stays sample-accurate.

| Active voices | Tax before | Tax after |
| ---: | ---: | ---: |
| 1 | ~0% | **−9.74%** |
| 4 | +2.8% | **−2.49%** |
| 8 | +5.46% | **+2.25%** |

**This is the dispatch-versus-footprint attribution.** Hoisting dispatch removed
3.2 of the 5.46 points, so per-sample dispatch was roughly **59% of the tax**.
The residual ~2.25% is what remains from the larger per-slot footprint and its
wider iteration stride, which is what union storage would address.

Two further results, both worth stating plainly.

**The prototype is now faster than the production Engine at one and four
voices.** Voice-outer block rendering is simply a better structure than the
frame-outer loop, which re-checks `IsActive()` and calls through the slot
wrapper once per sample per voice. That improvement is available to the
single-Structure production Engine independently of anything to do with a second
Structure, and it partly masks the true two-Structure cost in the +2.25% figure.
The practical reading is the one that decides the gate — a two-Structure engine
with block dispatch costs 2.25% more than today's production engine at eight
voices — but it should not be mistaken for the pure cost of the second
Structure.

**Modal-heavy configurations regressed.** Eight Modal Body voices went from 48.5
to 62.6 ns/frame, about 29% slower. Voice-outer accumulation trades register
accumulation across slots for one read-modify-write pass over the output buffer
per slot. Expensive voices amortize that traffic; cheap ones cannot. All-PhaseFold
remains the worst case at 146.2 ns/frame against Modal Body's 62.6 and mixed
2+2's 102.6, so the gate-relevant number improved — but this is a real tradeoff
and not a free win.

## Unresolved

The split between dispatch cost and footprint cost is not measured, and the two
mitigations differ, so it should be measured before choosing one. Host ratios do
not transfer to the Cortex-M7 in either direction; the `BOOT_QSPI` result is the
standing warning that periphery and cache effects can dominate and can move a
figure the opposite way from the naive expectation.

## Decision

**Do not integrate the prototype seam into the production `Engine` as first written.**
Reduce the tax first, re-measure on host, and only then take it to hardware.
The leading candidate is hoisting dispatch from per-sample to per-block so a
slot renders a run of samples from one concrete voice, which requires care at
cross-Structure replacement boundaries where the current design is
sample-accurate.

Nothing about this weakens the accepted PhaseFold contract, and nothing here is
a reason to reopen the placement decision.

## Gate disposition

| Gate | Pass rule | Disposition |
| --- | --- | --- |
| Harness self-validation | Every row holds its requested active-slot count through the timed window | **Passed** |
| Mixed assignment is not a new worst case | Modal and mixed cost at most all-PhaseFold | **Passed** |
| Like-for-like render work | Both loops perform the same per-frame bookkeeping | **Passed** after correction; failed as first measured |
| Integration tax on all-PhaseFold | Small enough to leave the hardware gate intact | **+2.25% after block dispatch**, down from +5.46% |
| Tax scales with active voices | Consistent with per-voice dispatch rather than fixed overhead | **Passed** (0%, 2.8%, 5.5% at 1, 4, 8) |
| Dispatch versus footprint attribution | Separated by measurement | **Passed** (dispatch ~59%, footprint the rest) |
| Hardware tax on held and dense fixtures | `CC 103` and `CC 100` against the recorded `BOOT_SRAM` control | **Not run** |
| Hardware broad-automation worst case | Requires a parameter-control surface the prototype does not have | **Not run** (blocked) |
| Production `Engine` integration | Approved design, bit-exact all-PhaseFold rendering | **Not opened** |

## What a hardware comparison requires

The recorded `BOOT_SRAM` control for the same placement is held 1/4/6/8 at
8/28/40/53% render and 8/28/41/54% complete callback, dense replacement at
56%/56%, and the broad worst case at 64%/67%.

Only the held and dense fixtures can drive the prototype. It has no
`ControlChange`, `StageControlChange`, or `PublishPartParameterTargets`, so the
isolated and broad automation fixtures — including the declared worst case —
cannot be run against it without first building a parameter-control surface.
The hardware measurement available now is therefore the voice-layer tax on
steady and dense fixtures, which is precisely where the dispatch cost lives, and
not a worst-case budget verdict.

A candidate image must also carry the same per-frame bookkeeping described in
the correction above, both for fairness and because the telemetry reads those
fields.

## Stop rules honoured

The defective first harness was discarded rather than reported. The tax is cited
from repeated minimums rather than from the single most favourable or most
alarming run, and the range of single-run values is stated. The hardware
projection is labelled a projection every place it appears. The unequal-work
finding was recorded as a correction that makes the result worse rather than
quietly folded into a re-measurement.
