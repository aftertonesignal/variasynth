# Hyper-played note-rate gate — 2026-08-01

**Status:** run on Seed 1. Gates **passed**. The recorded hypothesis is
**contradicted**: non-render work never binds. Rate scaling is **inconclusive**
and the reason is itself the most useful finding.

## Question

Under a high note-start rate — the profile the proposed melody-machine thesis
targets — does the two-Structure engine stay inside the 70% render and
complete-callback gates, and **which** of the two actually binds?

Every accepted fixture measures sustained voices under continuous parameter
sweeps. That is a pad patch under modulation. A dense stream of note starts has
never been measured on this project, and it is arguably closer to what a
sequenced instrument produces in real use.

## Hypothesis, recorded before the run

The binding constraint will be **complementary non-render work (`CC 98`) and
complete callback (`CC 100`), not render load (`CC 103`)**, and Modal Body will
be *more* expensive than PhaseFold under this profile despite being roughly
three times cheaper to render.

Reasoning: `PrepareModalBodyVoice` performs eight modes of `sqrt`, `exp`, `cos`,
and `sin` per note start, in the note-start path, which lives outside rendering.
Observed non-render work already tracked modal presence — 1% with none, 6% at
eight PhaseFold voices, 13% at held-8 mixed, 15% under mixed broad automation.

If this is right, it **inverts the project's optimisation target**: the first
thing to optimise would be the note-start path, not the render loop.

Stating it in advance so the result can contradict it, as the two-Structure host
projection was contradicted earlier today.

## Identity

- Source: `b2b598c`
- Board: Seed 1, boot-managed, running the level-calibrated two-Structure image
  `0be8a4ea…9608`, attestation `0xd9195d8b`
- Analog codec/SAI, 480 MHz, 48 kHz, 48 frames

## Fixture

Four concurrent per-Part arpeggios, one per Part, driving all four Parts at
once. Each run is 20 s with a diagnostic capture over the same window.

| Rate | Interval per Part | Approx. total note starts/s | Musical equivalent |
| --- | ---: | ---: | --- |
| moderate | 80 ms | ~50 | 16ths at ~190 BPM |
| dense | 40 ms | ~100 | 32nds at ~190 BPM |

Each rate is run in three Structure assignments, selected by CC 119:

1. all four Parts PhaseFold;
2. all four Parts Modal Body;
3. mixed — Parts 1–2 PhaseFold, Parts 3–4 Modal Body.

Six runs, then a panic to zero.

Eight shared slots against ~50–100 note starts per second guarantees continuous
voice stealing and replacement, so this also exercises the allocator and the
48-sample replacement fade far harder than any existing fixture.

## Measured and recorded

`CC 103` render, `CC 100` complete callback, and **`CC 98` complementary
non-render work as a first-class result rather than a footnote**, plus voice
steals, MIDI queue high-water and applied batch, and the integrity counters
`CC 99`, `CC 105`, `CC 106`, `CC 107`, `CC 114`.

## Pass, fail, inconclusive

**Passed:** `CC 103` ≤ 70% and `CC 100` ≤ 70% in every run, no fault-counter
movement, no incomplete reports, and a clean return to zero after the panic.

**Failed:** either gate exceeded, or any of `CC 105` queue overflow, `CC 106`
render-over-budget, or `CC 114` Part resynchronisation advancing.

**Inconclusive:** incomplete reports, ambiguous enumeration, or a note rate the
driver cannot actually sustain — which must be checked rather than assumed,
since four concurrent host processes may not deliver the requested interval.

## Stop rules

Stop and record if a gate is exceeded rather than retrying at a lower rate. The
rates are frozen here. No fixture is substituted after observing a failure, and
the hypothesis above is reported as confirmed or contradicted either way.

Seed 2 is not touched. No image is written; this run uses the image already
installed.

## Gate disposition

| Gate | Disposition |
| --- | --- |
| Moderate rate, three assignments | **Passed** |
| Dense rate, three assignments | **Passed** |
| Non-render binds rather than render | **Contradicted** |
| Driver sustains the requested rate | **Inconclusive** |

## Result

All six runs: zero incomplete reports, zero movement in `CC 99`, `CC 105`,
`CC 106`, `CC 107`, or `CC 114`, and a clean return to zero voices.

| Rate | Assignment | `CC 103` render | `CC 100` callback | `CC 98` non-render | queue high-water |
| --- | --- | ---: | ---: | ---: | ---: |
| 80 ms | all PhaseFold | 51% | **56%** | 4% | 12 |
| 80 ms | all Modal Body | 23% | 34% | **11%** | 16 |
| 80 ms | mixed 2+2 | 37% | 43% | 6% | 16 |
| 40 ms | all PhaseFold | 51% | **54%** | 3% | 16 |
| 40 ms | all Modal Body | 22% | 31% | **10%** | 16 |
| 40 ms | mixed 2+2 | 38% | 45% | 8% | 16 |

### The hypothesis is contradicted

The predicted split is real: Modal Body's non-render work is roughly **three
times** PhaseFold's — 11% against 4% — while its render load is less than half.
`PrepareModalBodyVoice` is indeed the expensive part, exactly as reasoned.

But the conclusion drawn from it was wrong. **Non-render work never binds.** Even
with modal voices paying triple, the total complete-callback load for all-Modal
is 34% against all-PhaseFold's 56%. The note-start cost is real and it is simply
not large enough to overturn a 2.3× render advantage.

**All-PhaseFold remains the worst case under a dense note-start profile**, as it
was under sustained and automated profiles. That is now measured across three
distinct load shapes and should be treated as settled: the worst case is set by
PhaseFold's render cost, not by note starts, not by catalog size, and not by
Structure mixing.

The optimisation-target inversion proposed in the hypothesis does **not**
follow. Optimising the note-start path would be optimising a term that does not
bind.

### Rate scaling is inconclusive, and why that matters

Halving the interval from 80 ms to 40 ms changed essentially nothing: render
moved by at most 1 point, callback fell slightly, and queue high-water was
already saturated at 16 in five of six runs.

The queue depth is genuine — it is reported through `MidiValue` rather than a
mask — so the engine really did see bursts of 16 events. At 40 ms across four
Parts the *average* is about 0.1 events per 1 ms block, so a 16-event high-water
is not steady arrival. It is **host-side batching**: CoreMIDI and USB deliver
notes in bursts regardless of the spacing requested.

That yields the run's most useful finding, which was not what it set out to
measure:

> **Peak callback load is driven by MIDI burst size, not by average note rate.**

Burst size is a property of the host and transport, not of musical tempo. A
faster sequence does not necessarily stress the engine more; a host that packs
events more densely does. This has a direct product consequence — worst-case
behaviour depends on what is driving the instrument, and a DAW, a hardware
sequencer, and an internal sequencer will differ.

### Two counters are unusable as rates

`stolen_voice_count` and `midi_note_on_count` are transmitted as
`value & 0x7fU`, so they **wrap modulo 128** rather than saturating. The
119–127 steal figures observed are the low seven bits of a much larger number
and carry no absolute information. They were not used to draw any conclusion
here, and must not be used as rate evidence in future work. Widening or
rate-encoding them is a candidate instrument improvement.

### What this does not establish

The delivered note rate was never confirmed, so this does not measure a
genuinely doubled note-start load — only that two requested rates produced the
same observed load. A fixture that can *prove* its delivered rate, and one that
controls burst size deliberately, would be needed to push this further. Nothing
here measures an internal sequencer, which does not exist and would not batch
the way a host does.

## Real generative material, captured from Bitwig

The synthetic fixture could not prove its delivered rate, so the same question
was put to real material: four Bitwig tracks, each with an arpeggiator feeding a
Euclidean note-repeat device in burst mode under probability. That produces
irregular dense clusters rather than an even stream, which is what the burst
finding above says actually drives peak load.

Two captures of 120 s each, all four Parts on PhaseFold — the measured worst-case
assignment.

| Capture | `CC 103` render | `CC 100` callback | `CC 98` non-render | applied batch |
| --- | ---: | ---: | ---: | ---: |
| Notes only | 54% | 60% | 5% | 6 |
| Notes plus driven CC 18 automation on all four Parts | **57%** | **62%** | 6% | 9 |
| *synthetic broad-automation fixture, for comparison* | *62%* | *69%* | *7%* | *32* |

Both captures produced 120 complete reports, zero incomplete reports, and no
movement in `CC 99`, `CC 105`, `CC 106`, `CC 107`, or `CC 114`.

The automation was driven from the host at roughly 200 control changes per second
total, measured at about 53 per second per Part, which is comparable to ordinary
DAW automation density. It cost **two points** of complete-callback load.

### The gate is conservative, and that is the useful conclusion

Realistic generative material with automation reaches 62% complete callback,
**eight points inside the 70% gate**. The synthetic broad-automation fixture
reaches 69%, one point inside.

So the narrow margin that has shaped this project's anxiety belongs to a fixture
that is *harder than the instrument's actual use*. That is the correct direction
for a gate to be wrong, and the synthetic fixture should be retained as the
acceptance test precisely because it is harsher.

The reason it is harsher is now clear: it sweeps seven controllers across four
Parts against eight *sustained* voices, so every event lands on a saturated pool
with no note churn. Real generative material sweeps fewer controllers against
voices that are continuously being replaced, and its bursts drain across several
blocks — applied batch 9 against the fixture's 32.

### What this still does not cover

An internal sequencer, which does not exist and would not batch the way a host
does. Sustained pad material, which the proposed product thesis deliberately
excludes but which a user could still program. And a mixed-Structure assignment
under real generative material, which was not captured — only all-PhaseFold, on
the reasoning that it is the measured worst case.
