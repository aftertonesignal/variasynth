# Phase-distortion Structure prototype — 2026-08-01

**Status:** host prototype measured. **Recommends replacing PhaseFold** in the
catalog. No hardware action, no charter change, no production `Engine` change.

## Question

Can a phase-distortion oscillator deliver PhaseFold's role — the synthetic,
non-physical voice in the catalog — at a cost near Modal Body's rather than
three times it?

PhaseFold costs 53% render at eight voices against Modal Body's 19–23%, and it
is the sole reason the measured worst case is 69% complete callback rather than
something in the thirties. Its expense is **inherent, not sloppy**: it runs a 2×
oversampled inner loop because wavefolding manufactures unbounded harmonics that
alias without it. Six sine lookups, a PolyBLEP, a folder, and four one-pole
filter updates per output sample.

Phase distortion warps the *read pointer* into a sine table instead of
distorting the output. Every output sample remains a point on a sine, so
harmonic content is bounded by the warp's slope discontinuity rather than
generated without limit — which is why it can skip oversampling entirely.

## Result

Eight voices, all confirmed active at the end of every trial, minimum of seven
trials, 5,000 timed blocks of 48 frames.

| Structure | ns/frame | Relative to PhaseFold |
| --- | ---: | ---: |
| PhaseFold | 193.02 | 1.00× |
| Modal Body | 53.66 | 0.28× |
| **Phase distortion** | **10.74** | **0.06×** |
| Phase distortion with resonant partial | 10.81 | 0.06× |

**Phase distortion is about 18× cheaper than PhaseFold and 5× cheaper than
Modal Body.** The resonant partial — a sine at a multiple of the fundamental,
windowed once per cycle — costs essentially nothing on top.

Host ratios understate hardware slightly: this harness predicts 15% for Modal
Body where hardware measured 19–23%. Applying that same correction, phase
distortion projects to roughly **4% render at eight voices** against PhaseFold's
measured 53%.

### What that would do to the budget

The measured worst case is 62% render and 69% complete callback, of which
roughly 51 points are voice cost and roughly 11 are automation overhead.
Substituting a ~4% voice for a ~51% one leaves automation and non-render work
essentially unchanged and puts the worst case near **20%** rather than 69%.

That is the difference between needing a second board for effects and not.

## Verification that it is real audio

Brightness responds monotonically to the distortion control, measured as peak
sample-to-sample slope at note 48:

| Distortion | Max slope | Peak |
| ---: | ---: | ---: |
| 0.0 (pure sine) | 0.00387 | 0.2263 |
| 0.3 | 0.00546 | 0.2263 |
| 0.6 | 0.00927 | 0.2263 |
| 0.9 | 0.03042 | 0.2263 |

Two properties worth keeping:

**Peak level is invariant under distortion.** Brightness sweeps do not change
output level, so the DCW-style envelope produces a spectral gesture without a
level artefact. PhaseFold's folder does not have this property.

**The alias ceiling engages.** Distortion is clamped as a function of
fundamental frequency at preparation time, so notes 84 and 96 clamp to the same
maximum slope. One clamp replaces doubling the entire per-sample loop. The
trade is less brightness at the top of the keyboard, which is a deliberate and
recorded choice rather than an oversight.

## Two measurement errors made and corrected

Both are the same class of error — measuring something other than the thing
under test — and both are recorded because that class has recurred repeatedly.

**The first benchmark timed silence.** The Structure's default `sustain_level`
is 0.0, so with a 0.55 s decay the envelope reached Idle and `Process` returned
early for most of the run. It reported phase distortion at 0.05× PhaseFold. The
fix was an assertion that all eight voices are still active when timing ends,
the same guard already added to the two-Structure benchmark after an identical
mistake. The corrected figure, 0.06×, happens to be close — but the first
number was not evidence.

**The first verification used metrics blind to the effect.** RMS and
zero-crossing rate were chosen to confirm the distortion control worked. Both
are *invariant* under a monotonic phase warp: the amplitude distribution is
preserved and a monotonic warp still crosses zero twice per cycle. All three
distortion settings returned identical figures, which looked like a broken
control. Dumping raw samples showed clearly different waveforms. Peak slope was
then substituted as a metric that responds to what a phase warp actually
changes.

The lesson is worth keeping: **an invariant metric returns a confident,
identical, and meaningless answer.**

## Provenance

Phase distortion is a documented technique whose originating patents are long
expired. This implementation derives the two-segment warp from first principles
and is acknowledged as a bounded functional inspiration from mid-1980s Casio
instruments, in the same manner as V.A.S.T. and Elektron under D-008 and D-016.

No waveform set, parameter naming, preset content, control layout, or
presentation is taken from any product. The lineage is recorded rather than
erased, and it is not a compatibility, origin, or implementation claim.

## What this does not establish

This is a host measurement of a bare voice. It has not run on hardware, is not
integrated into any Engine or Structure seam, has no MIDI control surface, and
**has never been heard.** Modal Body's 20 dB level defect was invisible to every
counter and was found by listening, so no judgement about whether this Structure
is musically worth its slot can be made until it is played.

Nothing here justifies removing PhaseFold yet. It justifies building this far
enough to hear it, and deciding then.

## Recommendation

Take the prototype far enough to play: give it a Structure seam entry and a
control surface, put it on Seed 1 beside the other two, and listen. If it holds
up musically, PhaseFold's slot in the catalog is decided on both cost and sound
rather than on cost alone.
