# Variasynth

## A four-Part physical-synthesis melody machine, built to be sequenced hard

Variasynth is an original multitimbral digital instrument running at 48 kHz on
one Daisy Seed3. It is for players who like the immediacy of a Eurorack voice,
the repeatability of a hardware sequencer, and synthesis methods that feel like
objects rather than oscillator recipes.
It is a four-Part, eight-voice instrument organized around four genuinely
different Machines: struck metal and wood, plucked strings, synthetic phase
warp, and continuously rubbed resonators.

This is not a workstation disguised as a module, and it is not trying to win a
pad contest. Variasynth is deliberately strongest at notes with edges:
interlocking sequences, tuned percussion, animated bass figures, brittle
chords, mallet lines, plucks, friction tones, and parameter-locked phrases.
Physical controls are allowed to behave physically. A struck plate keeps the
body it had when it was struck; a plucked string rings out; a bowed body keeps
taking energy while the note is held. That difference is the instrument.

> **Development status:** this brief describes the implemented four-Machine
> engine and its current accepted source architecture. Variasynth is an active
> instrument-development project, not a retail availability announcement.
> Hardware UI, preset persistence, CV/gate interfacing, and an internal
> sequencer are not claimed here.

## Four Machines, not four oscillator modes

| Machine | Synthesis architecture | What it feels like |
| --- | --- | --- |
| **Modaline** | Eight damped rotational modal resonators excited by a finite contact | Plates, bars, ceramic knocks, gongs, pitched wood, compact metallic chords |
| **Stringline** | Fractional delay-loop string with filtered excitation, damping, pickup comb, and stiffness dispersion | Plucks, koto-like attacks, taut basses, prepared-string colors, bright sequenced ostinati |
| **Phasine** | Band-limited phase-distortion oscillator with a dedicated brightness decay and synced resonant partial | Synthetic mallets, glassy digital transients, metallic chirps, sharp animated leads |
| **Glassine** | Continuously excited friction loop driving a six-mode body | Bowed metal, rubbed glass, singing resonators, unstable-but-bounded sustained tones |

### Modaline — strike the body, then let it speak

Modaline models a two-dimensional rectangular body rather than stacking eight
harmonics. Its modes are derived from plate shapes; **Body** changes aspect and
reorders the partials, while **Rigidity** stretches upper modes sharp without
detuning the fundamental. **Ring** sets decay time, **Damping Tilt** determines
how quickly high modes disappear, and **Strike Position** moves across real
nodes and antinodes. A short, smoothly windowed contact blends impulse and
noise, with duration compensation so **Hardness** changes timbre without
quietly becoming a level control.

The important behavioral detail is that Modaline is struck, not gated. Note-off
does not amputate the body; the voice ends when the injected modal energy has
actually decayed. It is excellent for patterns in which every hit can be a
different object.

### Stringline — a string that remembers the pluck

Stringline closes a filtered delay loop around a finite excitation burst. A
fractional delay keeps tuning intact where a single sample would otherwise
become a large pitch error. **Decay** sets the loss every harmonic shares,
**Damping** sheds each harmonic at a rate set by its own frequency whichever
note it belongs to, **Inharmonicity** adds bending stiffness through an
all-pass cascade that stretches the upper partials while the fundamental stays
on the note, and **Pickup Position** moves the comb coloration without
high-passing away the body of the sound. **Hardness** and **Noise Mix**
shape the plectrum itself. Velocity does more than turn that plectrum up: soft
notes make a longer, darker contact, while hard notes move continuously toward
the Program's full short, bright strike. Repeated notes retain a stable
excitation identity, so dynamics feel intentional rather than borrowing tone
from a different pseudo-random burst at each velocity.

Like Modaline, Stringline is a natural-tail voice. It is designed for fast
velocity patterns and short phrases because the sequence excites a field of
overlapping strings instead of repeatedly opening and closing an amplifier.

### Phasine — the deliberately synthetic contrast

Phasine is the one Machine that announces itself as digital. Its oscillator
reads a sine table through a two-segment phase warp, producing a bright,
controllable spectrum without running a general wavefolder. The available warp
is reduced automatically on high notes so the generated harmonics remain
bounded. A separate brightness trajectory moves from **Distortion** to
**Distortion Floor**, while a hard-synced and windowed resonant partial adds
metallic emphasis without a discontinuity at the cycle boundary.

Phasine carries its own amplitude attack, decay, sustain, and release. The
default sustain is zero, keeping it inside Variasynth's struck melody-machine
character, but it can be opened into a gated voice when a phrase needs it.
Channel Pressure can hold the phase warp brighter or damp it through a bipolar
depth control, giving the catalog one direct aftertouch relationship without a
generic modulation matrix.

### Glassine — friction as an oscillator

Glassine does not play noise through a resonator. A bounded falling friction
curve listens to the body's own motion and feeds energy back at the contact
point, creating a true self-excited loop. **Bow Pressure** controls how hard the
friction bites, **Bow Speed** changes the drive regime, and **Contact Point**
selects which modes accept energy. **Body**, **Rigidity**, **Damping Tilt**, and
**Decay** shape the six-mode resonator around it.

The bow takes hold over roughly 45 ms and lets go over roughly 90 ms, so the
onset and release feel rubbed rather than switched. Glassine sustains while
held, then leaves the body to decay. Explicit state bounds keep the feedback
finite even at extreme settings. Channel Pressure can push or pull directly on
the bow through the same bipolar performance depth used by Phasine. Programmed
Bow Pressure remains the base; the live gesture changes friction force without
retuning or reshaping the body.

## One per-voice filter, three views of the same state

Every Machine feeds the same two-pole state-variable output filter. It is one
filter core—not parallel low-pass, band-pass, and high-pass circuits—with one
continuous **Low–Band–High Response** coordinate selecting among signals the
core already computes. The exact anchors are low-pass, band-pass, and
high-pass, with linear intermediate blends and no hidden loudness
normalization.

The filter surface is unusually complete for a compact embedded voice:

- **Cutoff:** exponential 40 Hz to 18 kHz, plus exact dry bypass.
- **Resonance:** approximately Q 0.707 to Q 2.
- **Key tracking:** bipolar -100% to +100% around C4; reversed tracking is as
  available as conventional positive tracking.
- **Velocity contour:** bipolar -4 to +4 octaves, decaying from 5 ms to 4 s.
  Positive strikes begin brighter and fall; negative strikes begin darker and
  rise. Note velocity scales the programmed depth.
- **Response:** exact low-pass, band-pass, and high-pass anchors with bounded
  intermediate morphs.

Cutoff and resonance are live and move through one coherent five-millisecond
trajectory. Key tracking, contour, and response belong to the next strike,
which lets a sequencer articulate consecutive notes without rewriting a body
that is already ringing. Exact bypass is genuinely dry and keeps dormant
filter state from leaking into the signal.

## A complete four-Part Performance at power-on

Variasynth does not wake up as four copies of the same init patch. Its current
factory Performance gives every MIDI channel a separate role immediately:

| Channel | Program | Role |
| ---: | --- | --- |
| 1 | **Rainplate / Modaline** | Bright, clustered plate strikes spread left, with a hard contact and long low-mode ring |
| 2 | **Tautwire / Stringline** | Grounded, near-bridge plucks with a hard plectrum, bounded stiffness, and a rightward seat |
| 3 | **Prism Knock / Phasine** | Short synthetic phase-warp knocks with an audible release ledge and pressure-sensitive brightness |
| 4 | **Frostbow / Glassine** | Held, pressure-responsive friction tones from an elongated body on the opposite side of the field |

One sequence can therefore behave like an ensemble without any setup pass:
percussion on channel 1, bass or ostinato on 2, digital punctuation on 3, and a
rubbed counterline on 4. The four Programs use one shared output gain for their
accepted audition rather than independent normalization, preserving the actual
balance the instrument produces. These names remain provisional development
descriptors; preset storage and a retail factory bank are not claimed yet.

## Four Parts sharing eight physical voices

MIDI channels 1–4 address Parts 1–4 directly. The eight physical slots are
shared across the whole instrument rather than reserved two per Part: an idle
Part lends its capacity, while deterministic fairness prevents one busy Part
from casually consuming another Part's established voices. Cross-Machine
replacement fades the donor to exact zero over 48 samples before the new source
begins, avoiding a click even when a modal tail is replaced by a completely
different topology.

The common performance layer supplies live level, equal-power pan, live filter
cutoff and resonance, future-strike pitch bend, and Part-qualified note
ownership. Machine selection and most physical controls affect future notes.
Phasine exposes live
brightness and Glassine exposes live bow force because those states already
evolve continuously inside their topologies; one Program depth gives Channel
Pressure a typed destination in each. The result is intentionally smaller and
more legible than a modulation matrix: controls are placed where the synthesis
method can honor them coherently.

## Stereo motion without a chorus rack

After the four Parts mix, one global feed-forward quadrature microdelay can
open the stereo field. **Mix** reaches 50% wet, **Rate** spans 0.05–2 Hz, and
**Depth** moves up to 3 ms around a 6 ms center tap. There is no feedback and no
effect tail to destabilize. The zero-mix path is exact dry; engaging the effect
primes its bounded delay before wet sound appears, and returning to zero closes
cleanly.

## Technical profile

| | Current engine specification |
| --- | --- |
| Audio rate | 48 kHz throughout the engine |
| Multitimbrality | Four MIDI Parts on channels 1–4 |
| Polyphony | Eight preallocated voices, dynamically shared |
| Machines | Modaline, Stringline, Phasine, Glassine |
| Output stage | Per-voice multimode filter, common level and equal-power pan, DC blocking, bounded soft limiting |
| Performance input | USB MIDI note, note-off, CC, pitch bend, Channel Pressure, and all-notes-off |
| Audio output | Stereo codec/line-output backend in the accepted instrument topology; a separate USB-audio development backend also exists |
| Assets | No samples, recorded excitations, external wavetable sets, or filesystem; one internal sine lookup table serves Phasine and stereo modulation |
| Real-time model | Fixed storage; no allocation, I/O, locks, logging, or unbounded work in audio rendering |
| Determinism | Repeatable host rendering and deterministic shared-slot allocation |
| Deployment | Boot-managed application stored in QSPI and executed from SRAM |

Variasynth's catalog is already the whole thesis in miniature: impulse into a
mode bank, impulse into a delay loop, synthetic phase deformation, and
continuous friction into a resonant body. It is compact not because the DSP is
generic, but because every Machine earns its place—and because eight voices of
the most expensive Machine, not the sum of four catalogs, determines the
real-time cost.
