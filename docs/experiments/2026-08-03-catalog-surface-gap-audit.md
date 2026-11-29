# Catalog surface gap audit — 2026-08-03

**Status:** completed read-only audit. Its selected live common output-filter
response experiment was subsequently run and rejected on host cost. This
record preserves the historical ranking; it is not a current implementation
instruction.

## Question

After closing both Phasine resonance experiments, which bounded musical
capability is genuinely missing from the four-Machine instrument rather than
duplicating an accepted control, weakening a Machine's physical lifecycle, or
opening a generic modulation/effect system?

## Entry state and authority

- Repository entry: clean `main` at `74b89fe`, synchronized with
  `origin/main`.
- Current synthesis/tool source: `4d26ef8`, exact against the accepted
  pre-additive tree.
- Seed 1 retains installed source `e34ebe0`, bundle/BIN
  `1261faa5b3007e7caed97b8fc08787f11b0963603b69e8a1628bcda836196222`,
  and CRC `0x95acd9c7`. Seed 2 retains its standalone alpha. These are handoff
  facts, not a fresh inventory.
- D-030 requires a four-Part melody machine built around excitation and decay;
  D-034 closes the catalog at Modaline, Stringline, Phasine, and Glassine.
- The living charter, current source, architecture, MIDI reference, product
  brief, implementation plan, and accepted/rejected experiment records are the
  audit inputs. Historical brainstorming is not treated as a requirement.

Neither Seed was enumerated, reset, sent MIDI, captured, placed in DFU, written,
or otherwise contacted.

## Observed implemented surface

| Layer | Implemented capability | Timing and ownership |
| --- | --- | --- |
| Modaline | aspect, rigidity, decay, damping tilt, strike position, contact hardness, excitation noise | physical body and contact captured by each next strike; natural energy termination |
| Stringline | damping, stiffness dispersion, decay, plectrum hardness, pickup position, excitation noise | loop and pluck captured by each next strike; velocity also moves hardness; natural ring-out |
| Phasine | attack, amplitude decay, sustain, release, phase-warp peak/floor/decay, static resonance amount/ratio | amplitude gate and spectral envelope per voice; live brightness and typed Channel Pressure; CC 19 remains next-strike |
| Glassine | bow pressure/speed/contact, aspect, rigidity, body decay, damping tilt | gated friction excitation; live bow pressure and typed Channel Pressure; other physical state next-note |
| Common voice | level, equal-power pan, state-variable output-filter cutoff and resonance | live per Part over five milliseconds; matching pending starts receive the latest target |
| Common articulation | filter key tracking, velocity contour and decay, low–band–high response | immutable per-note prepared state; affects the next strike |
| Performance input | note, note-off, CC, pitch bend, Channel Pressure, all-notes-off | pitch bend is future-strike; pressure has typed live Phasine/Glassine destinations |
| Global output | exact-dry quadrature stereo motion | one bounded post-mix Block; no Part sends or second effect |

The common filter already computes low and band from one recurrence and derives
high as `input - damping * band - low`. CC 15 stores one signed Q1.7 response
coordinate with exact low-pass, band-pass, and high-pass anchors and linear
intermediate blends. No filter topology or pole set changes when the response
changes. The only missing capability is timing: a sounding or pending voice
keeps the response captured at note start.

## Candidate ranking

| Candidate | Musical value | Architectural cost/risk | Disposition |
| --- | --- | --- | --- |
| live common low–band–high response | one directly sequenceable spectral gesture across all four Machines; complements rather than duplicates live cutoff/resonance | reuse existing CC 15, response law, filter recurrence, and state; smooth only one selector coordinate; level and categorical-transition listening remain real risks | **selected for predeclaration** |
| live Phasine pitch bend | high-value melodic performance gesture using an existing MIDI source | must retune fundamental and synchronized partial together, move the alias ceiling coherently, and define what happens when the partial crosses availability; not a scalar-only change | defer until its frequency/alias contract is independently solved |
| live Glassine bow speed | physically coherent second friction gesture | one-Machine reach, new mutable physical target, and pressure already supplies the catalog's accepted live friction gesture | useful later, below the common response gap |
| second shared effect | could add phrase-scale space or repeats | stereo motion already fills the first role; Shared Space failed cost and a clocked delay lacks an accepted clock/transport contract | defer; do not revive the rejected topology |
| common amplitude ADSR | familiar envelope surface | contradicts Modaline/Stringline physical ring-out and duplicates Phasine's own gate | rejected as a catalog-wide facility |
| LFO, macro graph, or Expression | broad automation depth | opens source/routing/rate/persistence semantics before another direct route proves insufficient | deferred by the charter sequence |
| another Phasine resonance revision | focuses a known timbral control | live replacement and static addition already failed distinct listener gates | frozen; not the next slice |

## Selection rationale

Live response is the smallest candidate that materially expands playing rather
than catalog size. It exposes no new oscillator, resonator, envelope, filter,
effect, MIDI source, controller number, parameter range, or generic route. It
uses a signal relationship already accepted for static notes and gives a
sequencer one continuous output-color gesture while leaving each Machine's
excitation, decay, pitch, gate, and identity untouched.

This is not acceptance of a response morph. The additive Phasine experiment
demonstrated that numerical continuity and a spectral proxy can still produce
an audibly static control. The next declaration must therefore make listening
load-bearing and cannot infer a smooth morph merely from linear interpolation.

## Boundary for the next declaration

The next experiment may evaluate only the existing CC 15 response coordinate
as a live common-filter target:

- preserve values 0/64/127 as exact low/band/high anchors and preserve every
  current static response render bit for bit;
- keep one response trajectory per physical voice, with Part-qualified active
  and pending ownership and no shared mutable Part evolution;
- smooth only the output selector, never the mutually dependent filter poles,
  damping, integrators, key ratio, or contour state;
- retain exact stable bypass and avoid invisible response work while bypassed;
- retain Machine lifecycle, allocation, pitch, excitation, envelope, common
  level/pan, cutoff/resonance, contour, and stereo-motion behavior;
- make one fixed-duration or otherwise exactly convergent motion law explicit
  before code;
- preserve fixed storage if possible and treat any proposed growth as a
  separately measured exception, not padding folklore;
- prove static identity, monotonic target convergence, retargeting, pending and
  cross-Part ownership, bypass composition, finite output, step/level/limiter
  surfaces, eight-slot render/callback cost, sanitizers, and feature-capacity
  placement before listening; and
- use an exact shared-gain listener fixture that traverses low to band to high
  and back on sustained Phasine and Glassine sources, with struck Machines as a
  separate sequence rather than pretending their tails are held oscillators.

CC 15 must enter the conservative high-cost event union if live publication
visits the fixed slot pool. Hardware remains outside the first evaluation.

## Evidence classification

**Observed:** the catalog already contains four complete synthesis identities,
physical or gated lifecycles, a dedicated Phasine amplitude/spectral envelope,
a common velocity-shaped filter contour, live cutoff/resonance, typed pressure
destinations, and one accepted stereo effect. The low–band–high response is an
accepted continuous static law whose current limitation is note-start timing.

**Inference:** making that selector live has a higher ratio of audible reach to
new mechanism than the other candidates. It is common across the catalog yet
does not homogenize the Machines, because it acts after their defining
Structures and does not alter their lifecycles.

**Unresolved:** whether the response trajectory sounds continuous, whether
band-pass/high-pass level changes need a different presentation, and whether a
layout-preserving implementation can stay within the existing eight-voice cost
gate. Those questions belong to the next declared experiment, not this audit.

**Decision:** select live common output-filter response for predeclaration.
Freeze all other candidates above at their recorded dispositions. Do not change
source until the motion law, representation, fixtures, gates, provenance, and
rollback are committed.

## Subsequent outcome

The selected
[live common output-filter response experiment](2026-08-03-live-output-filter-response.md)
implemented two bounded representations. Candidate A's first cost screen was
withdrawn after a fixture audit found that its denominator was not the declared
matched stable response. Candidate B used the corrected fixture and failed the
unchanged `1.03` moving-cost gate on Phasine (`1.039826`) and Stringline
(`1.036907`). Its source was restored exactly in forward commit `e022ea1`; CC
15 remains next-strike, no listener evidence was taken, and neither Seed was
contacted.

This outcome exhausts the audit's selected candidate but does not automatically
promote the next table row. The next slice must refresh the ranking against the
negative evidence, with live Glassine bow speed and a separately coherent
Phasine pitch/partial/alias contract as comparisons and “neither advances” as
a valid result.
