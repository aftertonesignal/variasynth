# Modal Body Machine surface — 2026-08-01

**Status:** proposal for review. Nothing here is adopted as a product contract,
no control map is accepted, and no code implements it yet.

## Question

The Modal Body *Structure* is validated. What should the performance-facing
*Machine* be: which controls are exposed, over what musical ranges, with what
defaults, and with what update semantics?

## The structural fact that shapes everything

`PrepareModalBodyVoice` derives the entire voice — mode frequencies, decay
radii, rotation coefficients, modeshape weights, excitation scale, pan, and
noise seed — once, at note start. `ModalBodyVoice::Process` then advances a
fixed recurrence and reads nothing else.

So **Modal Body is intrinsically a next-strike Machine.** Every parameter
affects the next note and no sounding voice. This is not a limitation to
apologise for; it matches how struck physical bodies behave, and it is the same
class of instrument gesture as changing a drum's tuning between hits.

It does have one uncomfortable consequence worth deciding deliberately rather
than inheriting: **`level` and `pan` are also next-strike**, because they are
baked into `output_gain`, `pan_left`, and `pan_right` at preparation. Those are
the two controls a performer will most expect to be continuous. Making them
continuous requires per-voice smoothers and a per-sample multiply the recurrence
does not currently pay. That is a real cost against a real expectation, and it
should be an explicit decision, not an accident of where the multiply happens to
live.

## Proposed control surface

Nine raw parameters exist. Exposing all nine as independent controls would be a
parameter list, not a Machine. The proposal is six performance controls, two of
them macros.

| Control | Drives | Range | Default | Character |
| --- | --- | --- | --- | --- |
| **Body** | `aspect` | 0.65–1.85 | 1.25 | inharmonicity and mode spacing; low is bar-like, high is plate-like |
| **Material** | `rigidity` + `damping_tilt` | macro | mid | stiffness and how fast highs shed relative to lows |
| **Ring** | `decay_seconds` | 0.08–6.0 s | 2.0 | how long the body sustains |
| **Strike** | `contact_position` | 0.05–0.95 | 0.31 | where the body is struck; timbre, not level |
| **Hardness** | `contact_seconds` + `noise_mix` | macro | mid | soft mallet through hard stick |
| **Level / Pan** | `level`, `pan` | — | 0.8 / centre | see the next-strike note above |

Two macro groupings are proposed because the underlying pairs are not
independently musical:

- **Material** couples `rigidity` and `damping_tilt`. Stiff bodies are both more
  inharmonic and shed high partials faster. Driving them independently mostly
  produces combinations that sound synthetic rather than physical.
- **Hardness** couples `contact_seconds` and `noise_mix`. A harder contact is
  both shorter and noisier. This is one gesture, not two.

`decay_seconds` stays a direct control because performers reach for ring time
independently of material.

## The open problem: perceptual level

The Structure already holds *injected* energy roughly constant. Contact duration
is compensated by `excitation_scale = 0.5·velocity / √contact_samples`, and both
modeshape weight vectors are L2-normalized, so strike position changes timbre
rather than level. That work should not be re-derived.

What has no compensation is **radiated** energy, which is what a listener hears.
Two mechanisms make it vary:

1. **Mode placement against the excitation spectrum.** The contact window is a
   raised parabola squared, whose spectrum rolls off with frequency. `Body` and
   the stiffness half of `Material` move mode frequencies. Modes pushed higher
   receive less excitation energy, so the voice gets quieter even though the
   injected impulse energy is unchanged.
2. **Ring time.** `Ring` and the damping half of `Material` change how long each
   mode radiates. A mode that rings twice as long delivers roughly twice the
   energy for the same initial amplitude.

### Proposed compensation

Both mechanisms are computable from the prepared mode set, so the entire fix is
**preparation-time work with zero render cost** — which is exactly where this
architecture wants it.

For each mode `i` with frequency `f_i`, input weight `a_i`, output weight `b_i`,
and pole radius `r_i`, estimate its energy contribution as

```
E_i  ∝  (a_i · b_i · W(f_i))²  ·  τ_i
```

where `W(f)` is the contact window's spectral magnitude at `f_i`, and `τ_i` is
the mode's energy time constant, obtainable from the radius already computed as
`τ_i = -1 / (2·ln r_i)` in samples. Then scale the existing `output_gain` by
`1/√(Σ E_i)`, normalized against the default patch so that today's sound is
unchanged at the defaults.

Three properties make this attractive:

- it reuses `radius` and the weights already computed, so it adds one bounded
  loop over eight modes at preparation and nothing per sample;
- it is derived from the Structure's own quantities rather than fitted by ear,
  so it is reproducible and reviewable; and
- it is independently testable on host — sweep each control and require measured
  RMS across a fixed window to stay inside a declared band.

`W(f)` needs care. The window is a discrete raised-parabola-squared of
`contact_samples` length, so its transform is known analytically, but a small
tabulated approximation may be cheaper and is equally reproducible. That choice
should be measured, not assumed.

### Suggested gate

Before adopting: sweep `Body`, `Material`, and `Ring` across their full ranges
at fixed velocity, measure RMS over a fixed window per setting, and require the
spread to fall within a predeclared band — a first proposal is ±3 dB, against
the currently unmeasured spread. Record the uncompensated spread first, so the
improvement is evidence rather than assertion.

## Explicitly not adopted

- **The name.** `ModalBody` remains a descriptive internal topology identifier.
  The performance-facing Machine name is unchosen. `StrikeGrid` was considered
  and explicitly not adopted; this document does not reopen it.
- **The standalone alpha's control map.** Its experimental CC assignments are
  not a product contract and are not carried forward here. Concrete CC numbers
  are deliberately absent from the table above; they belong to the Part control
  surface decision, not to this one.
- **Nonlinear modal coupling.** Outside current provenance approval. It needs a
  fresh derivation and a stability record before any code.
- **Continuous level and pan.** Raised above as a decision, not settled here.

## Disposition

| Item | Disposition |
| --- | --- |
| Six-control surface with two macros | **Proposed** |
| Next-strike semantics for all parameters | **Structural fact**, documented |
| Continuous `level` and `pan` | **Open decision**, cost identified |
| Radiated-energy compensation | **Proposed**, derivation given, unimplemented |
| Compensation gate and band | **Proposed**, not predeclared |
| Machine name | **Unchosen** |
| Nonlinear coupling | **Not opened** |

No code, control map, or product contract changed. This is host-only design work
produced without a board.
