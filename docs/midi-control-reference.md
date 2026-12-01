# Variasynth MIDI control reference

**Installed Seed 1 application is the analog `BOOT_SRAM` candidate with BIN
SHA-256 `a2e469fd2484ec1d8d450e12e261d17dd915725f05187ddf280ba803eeca6a18`.**
Its product implementation source is `c252b54`; it includes global CC 120,
typed Channel Pressure routes, common filter key tracking and response,
corrected Stringline velocity gesture, four distinct reset Programs, and the
typed Performance publication adapter. The application is stored in QSPI,
executes from SRAM, and passed installation and closeout attestation at CRC
`0x1672aa48`, eight-voice diagnostics/audio, and the active state-publication
listener gate. Its authority closed at revision 3 and fingerprint
`0xf98e377b`. The prior 153,676-byte factory bundle `cf58e894…2510`, source
`f396b83`, CRC `0x16f222f8`, is the verified rollback. The exact earlier
`8c20191d…e82c8` product bundle and `be505da2…d6700` PhaseFold-era bundle remain
historical uninstalled artifacts. Derive live device state before
interpreting a hardware result.

The accepted application is stored in QSPI and executed from SRAM, the mode
libDaisy names `BOOT_SRAM`. Current source has no PhaseFold production path and
no direct-flash analog build. Recovery is ROM DFU to reinstall the pinned Daisy
bootloader, then Daisy DFU to write the boot-managed application.

## Channel to Part

MIDI channel maps directly to Part. Apart from global CC 120 in current source,
**channels 5–16 are ignored**: the firmware rejects any Part index of 4 or
above before the message reaches the engine.

| MIDI channel | Part | Current-source reset Program |
| ---: | ---: | --- |
| 1 | Part 1 | Rainplate / Modaline |
| 2 | Part 2 | Tautwire / Stringline |
| 3 | Part 3 | Prism Knock / Phasine |
| 4 | Part 4 | Frostbow / Glassine |

The Program names are provisional descriptors and are not transmitted or
persisted. CC 119 still loads that Machine's ordinary selection default for
future notes; selecting a Machine does not recall the corresponding factory
reset Program.

All four Parts draw from **one shared pool of eight voices**, not two each. An
idle Part lends its slots, so a single Part can hold all eight. Allocation
favours the Part that is under-represented relative to its demand, and a busy
Part pays for its own growth before taking from another.

Note pairing is channel-qualified. A note-on on channel 1 belongs to Part 1;
the same-note note-off on channel 2 belongs to Part 2 and cannot release it.
This preserves independent Parts when the same pitch sounds on more than one
channel. Consequently, changing a Bitwig track's MIDI channel while its clip is
active can orphan the notes that began on the old channel. Stop transport and
send CC 123 on the old channel, or send the probe panic below, before changing
the route:

```sh
build/host/midi_probe --device "Variasynth Analog" --panic
```

The current probe first sends global CC 120 and then sends CC 123 on Parts 1–4
for compatibility with verified older images. On Seed 1's accepted current
image, CC 120 supplies the bounded exact-zero cleanup; the four legacy messages
are harmless follow-up compatibility cleanup. Wait for active-voice telemetry
to return to zero before treating that route change as clean.

## Global panic

In the installed current source, **CC 120 on any MIDI channel is global All
Sound Off**. It cancels pending starts, refuses new starts during one bounded
48-sample smoothstep, fades the complete post-motion stereo output to exact
zero, stops all physical voices, and clears residual stereo-motion and
DC-blocker history at that boundary. Programs, Performance generation,
parameter state, and the selected stereo-motion target remain intact. A fresh
note may start after the transition completes.

CC 123 remains Part-local lifecycle All Notes Off. It is not redefined as hard
global mute. This separation keeps ordinary same-pitch note ownership between
Parts intact while providing one unconditional recovery message.

## Structure selection

| Controller | Value | Effect |
| ---: | --- | --- |
| **119** | 0–51 | **Modaline** |
| **119** | 52–77 | **Phasine** |
| **119** | 78–103 | **Stringline** |
| **119** | 104–127 | **Glassine** |

The retired low band folds into Modaline while the accepted representatives
remain stable: `38`, `64`, `90`, and `116`. The uninstalled recovery image
interprets values `0–25` as PhaseFold, which is why source and device identity
must never be inferred from each other.

Selection affects the **next note only**. Notes already sounding finish on the
Structure they were started with — no cut, no click. A note replaced across
Structures fades the old voice to exact zero over 48 samples before the new one
starts.

In current source, **CC 7 is live for every Machine**. It controls common user
gain after fixed Structure calibration, reaches active and pending voices owned
by the Part, and follows a five-millisecond 60 dB trajectory. Level zero does
not stop a voice: raising it can reveal the still-evolving physical state.
Fresh notes begin directly at the selected level, so the smoother does not add
an unintended attack. This behavior is present in Seed 1's installed image.

In current source, **CC 10 is live for every Machine**. Values 0–127 move from
hard left through centre to hard right with one common equal-power law. Active
voices traverse a coherent angular trajectory in exactly five milliseconds;
matching pending voices receive the latest target before they commit. A fresh
voice starts directly at its selected pan. Pan changes neither Machine
lifecycle nor voice allocation, and it is applied before the common output
filter. This behavior is present in Seed 1's installed image.

In current source, **CC 14 is common next-strike output-filter key tracking**
for every Machine:

| CC | Parameter | Range | Default |
| ---: | --- | --- | --- |
| 14 | Filter key tracking | bipolar: 0 = -100%, 64 = exact neutral, 127 = +100% | 64, neutral |

Reference note C4 (MIDI 60) is exact unity. At +100%, each octave upward doubles
the filter cutoff and each octave downward halves it; -100% reverses that
direction. The tracked physical cutoff is clamped to the accepted 40 Hz–18 kHz
and sample-rate domain. Each fresh or pending note captures its own ratio, so a
later CC 14 does not retune it. Live CC 24/25 changes preserve each captured
ratio, the CC 26 contour remains relative to the tracked base, and bypass
retains the ratio for later re-engagement. This behavior is present in Seed 1's
installed image.

In current source, **CC 15 is one common next-strike output-filter response**
for every Machine:

| CC | Parameter | Range | Default |
| ---: | --- | --- | --- |
| 15 | Filter response | 0 = exact low-pass, 64 = exact band-pass, 127 = exact high-pass; intermediate values morph linearly | 0, low-pass |

The same state-variable filter computes all three outputs from one set of poles
and integrators. Each fresh or pending note captures its response, so a later
CC 15 does not change it. Live CC 24/25 motion, CC 14 key tracking, and the CC
26 contour continue to move the same filter while preserving that response.
Exact bypass retains the selected response for later re-engagement. This is a
per-strike spectral articulation, not a live filter-mode sweep; it has no
response smoother. It is present in Seed 1's installed image.

A separate host-only
[live-response experiment](experiments/2026-08-03-live-output-filter-response.md)
is closed as a negative cost result. Its corrected candidate exceeded the
unchanged moving-cost ceiling on Phasine and Stringline and was removed in a
forward restoration. It received no listener or hardware credit. The paragraph
above remains the current behavior.

In current source, **CC 24 and CC 25 form one common live per-voice output
filter** after every concrete Machine and before common level:

| CC | Parameter | Range | Default |
| ---: | --- | --- | --- |
| 24 | Filter cutoff / bypass | 0–126 exponential 40 Hz → 18 kHz; 127 exact dry bypass | 127, bypass |
| 25 | Filter resonance | normalized 0–1; Q about 0.707 → 2 | 0 |

The filter is a two-pole state-variable Block; Seed 1's installed image exposes
its low-pass output only. Cutoff, resonance, and wet/bypass move on one coherent
five-millisecond trajectory for active and pending voices owned by the
addressed Part. Stable bypass is bit-exact dry and keeps filter state at zero.
Fresh notes start directly at the selected filter state. Filtering does not
change excitation, resonance topology, note-off policy, natural decay, or voice
allocation. These controls are present in Seed 1's installed image.

**CC 26 and CC 27 form one common next-strike filter contour** for every
Machine:

| CC | Parameter | Range | Default |
| ---: | --- | --- | --- |
| 26 | Filter contour | bipolar: 0 = -4 octaves, 64 = exact neutral, 127 = +4 octaves | 64, neutral |
| 27 | Contour decay | exponential 5 ms → 4 s | 250 ms |

Positive amount begins brighter than the live base cutoff and decays down;
negative amount begins darker and rises to the base. Note velocity multiplies
the programmed depth. CC 26/27 changes affect a later note only and do not
rewrite active or already pending voices. If the filter is bypassed when the
note starts, no contour starts; engaging it later does not retro-trigger one.
Returning to exact bypass cancels a running contour without changing the
voice's amplitude, gate, release, or natural termination. These controls are
present in Seed 1's installed image.

In current source, **CC 31 is one Program-owned Channel Pressure depth**:

| CC | Parameter | Range | Default |
| ---: | --- | --- | --- |
| 31 | Channel Pressure depth | bipolar: 0 = -0.75, 64 = exact neutral, 127 = +0.75 | +0.35 |

MIDI Channel Pressure (`0xDn`) remains one volatile unsigned value per Part.
Phasine interprets the relationship as brightness; Glassine interprets it as
bow force. Modaline and Stringline retain the stored Program mapping but ignore
the source bit for bit. A held value follows Machine selection and reaches a
fresh or pending typed recipient directly at its first sample. Live Phasine
movement uses five milliseconds; live Glassine movement uses the existing 45
ms bow-contact acquisition. CC 31 and Channel Pressure are present in Seed 1's
installed image.

## Global stereo motion

Current source has one post-mix stereo-motion Block shared by the whole
instrument:

| CC | Parameter | Range | Default |
| ---: | --- | --- | --- |
| 28 | Motion mix | 0–0.5 wet | 0, exact dry |
| 29 | Motion rate | exponential 0.05–2 Hz | 0.35 Hz |
| 30 | Motion depth | 0–3 ms around a 6 ms centre tap | 1.5 ms |

The Block is a feed-forward quadrature microdelay with no feedback. A nonzero
mix primes 433 exact-dry frames before delayed output can begin; mix, rate, and
depth then follow one coherent 20 ms trajectory. Returning to zero completes
the trajectory and enters exact dry. Its tail is independent of voice count
and reaches exact zero within 433 frames after exact-zero input.

This is one global master state, not four Part sends. CC 28–30 on MIDI channels
1–4 all address the same target, and the last event in the existing total order
wins. Avoid automating conflicting values from multiple Part tracks. These
controls are installed and passed the accumulated hardware/listener checkpoint.

## Legacy PhaseFold controls — uninstalled recovery image only

PhaseFold is absent from the current product engine and firmware builds under
D-033; its legacy source and build surface have been retired. This section is
retained only to interpret the exact verified recovery bundle if a separately
authorized rollback ever installs it.

A phase-shaping and folding synthesis voice with a state-variable filter.
Parameter changes are **heard live on sustained notes**.

| CC | Parameter | Range | Default |
| ---: | --- | --- | --- |
| 1 | Phase index | 0 → 0.65 | 0.0 |
| 7 | Level | 0 → 1 | 0.5 |
| 10 | Pan | left → right | centre |
| 16 | Oscillator ratio | ÷4 → ×3.9, 64 = unison | 1.0 |
| 17 | Fold | 0 → 1 | 0.0 |
| 18 / 74 | Filter cutoff | 35 Hz → 18 kHz, exponential | 6 kHz |
| 19 | Filter resonance | 0 → 1 | 0.2 |
| 20 | Filter morph | 0 → 1 | 0.0 |
| 21 | Phase warp | 0 → 1 | 0.0 |
| 22 | Edge mix | 0 → 1 | 0.0 |
| 23 | Ring mix | 0 → 1 | 0.0 |

Envelope defaults, not exposed to MIDI: attack 5 ms, decay 200 ms, sustain 0.7,
release 350 ms.

## Modaline

An eight-mode struck-plate resonator. It uses the catalog's shared controller
slots, so a single DAW template remains musical across Parts.

Physical/timbre changes take effect on the **next strike**. This is physical
rather than a limitation: the entire voice — mode frequencies, decay radii,
rotation coefficients, modeshape weights — is derived at the moment the note
starts, and a struck body's character is fixed once it has been hit. CC 7/10
and CC 24/25 are exceptions because they are common output Blocks rather than
body physics.

| CC | Parameter | Range | Default | Character |
| ---: | --- | --- | --- | --- |
| 7 | Level | 0 → 1 | 0.8 | shared catalog level |
| 10 | Pan | left → right | centre | shared catalog pan |
| 16 | Body / aspect | 0.65 → 1.85 | 1.25 | mode spacing; low is bar-like, high is plate-like |
| 17 | Rigidity | 0 → 0.12 | 0.035 | stiffness and inharmonicity |
| 18 / 74 | Ring / decay | 0.08 s → 6.0 s, exponential | 2.0 s | how long the body sustains |
| 19 | Damping tilt | 0 → 1 | 0.55 | how fast highs shed relative to lows |
| 20 | Strike position | 0.05 → 0.95 | 0.31 | timbre only — level is normalized out |
| 21 | Hardness | 0.25 ms → 12 ms, exponential | 2.5 ms | contact time: hard stick at low values through soft mallet at high |
| 22 | Noise mix | 0 → 1 | 0.35 | noise content of the excitation |
| 1, 23 | — | — | — | rejected |

Strike position changes timbre without changing level: both modeshape weight
vectors are L2-normalized. Hardness is only partly compensated.
`excitation_scale = 0.5·velocity / √contact_samples` holds the excitation's
energy constant, but a contact that outlasts a mode's period excites that mode
weakly, so soft settings also get quieter, and more so as pitch rises. One
voice in the host render spans about 7 dB of peak level across the control at
MIDI note 36, 21 dB at note 60, and 26 dB at note 72.

## Phasine

A phase-distortion voice: the oscillator reads a sine table through a warped
phase index rather than distorting its output. A distortion envelope drives
brightness downward through the note, which is the spectral gesture of a
struck object produced synthetically. In current source, CC 7/10 reach active
voices through common five-millisecond trajectories. CC 16 and Channel Pressure
compose into one separate five-millisecond brightness trajectory; its other
parameters affect the **next note**.

| CC | Parameter | Range | Default | Character |
| ---: | --- | --- | --- | --- |
| 1 | Attack | 0.5 ms → 1 s, exponential | 2 ms | |
| 7 | Level | 0 → 1 | 0.8 | identical meaning to the others |
| 10 | Pan | left → right | centre | identical meaning to the others |
| 16 | Distortion | 0 → 1 | 0.90 | peak brightness at the attack |
| 17 | Distortion floor | 0 → 1 | 0.12 | brightness it decays toward |
| 18 / 74 | Brightness decay | 5 ms → 4 s, exponential | 0.30 s | the main sweep |
| 19 | Resonance | 0 → 1 | 0.0 | synced sine burst; the metallic character |
| 20 | Resonance ratio | 1 → 12, continuous | 3.0 | non-integer values give inharmonic, bell-like tones |
| 21 | Amplitude decay | 10 ms → 6 s, exponential | 0.55 s | |
| 22 | Sustain | 0 → 1 | 0.0 | struck by default |
| 23 | Release | 5 ms → 4 s, exponential | 0.20 s | |
| 31 | Common Channel Pressure depth → brightness | bipolar: 0 = -0.75, 64 = exact neutral, 127 = +0.75 | +0.35 | Program relationship |

CC 19 remains next-strike state. Its existing replacement mix produces an
audibly dynamic progression across separate strikes, but it is rejected as a
live held-note transition. A separately tested half-scale additive law sounded
static across the same nine-value sequence and was removed. Do not infer a
live crossfade or an accepted additive mode from this table.

MIDI Channel Pressure (`0xDn`) is one volatile value per Part. It is not stored
in the Program. Positive depth holds a sounding Phasine brighter as pressure
rises; negative depth damps it; CC 31 value 64 makes pressure exactly inert.
Live changes share CC 16's existing smoother and remain inside the note-
specific alias ceiling. A note struck while pressure is held starts directly
at the combined target. Pressure survives future Machine selection, note-off,
and CC 123 while the application runs, and resets to zero on application reset.
Modaline and Stringline ignore it bit for bit; Glassine instead uses the same
Program relationship for bow force. The Phasine route begins at `4501734` and
remains sample-identical in current installed source `f396b83`. It is present
in Seed 1's CRC-attested image but was not exercised in the post-install idle
checkpoint.

Measured at eight voices on hardware: **10% render, 17% complete callback**,
and 18% under full broad automation — against PhaseFold's 50% and 56%.

## Stringline

A plucked and struck string on a delay-line resonator. Where Modaline resonates
through a bank of independent modes, this resonates through a closed loop, which
produces a harmonic series and a completely different character. Physical
parameters take effect on the **next note**; common CC 7/10 gain/pan and CC
24/25 output filtering are live.

| CC | Parameter | Range | Default | Character |
| ---: | --- | --- | --- | --- |
| 7 | Level | 0 → 1 | 0.8 | identical meaning to the others |
| 10 | Pan | left → right | centre | identical meaning to the others |
| 16 | Damping | 0 → 1 | 0.35 | how fast highs shed; low rings, high mutes |
| 17 | Inharmonicity | 0 → 1 | 0.0 | bending stiffness; a wire, then a piano string, then a struck bar |
| 18 / 74 | Decay | 0.05 s → 8 s, exponential | 2.0 s | the main sweep |
| 19 | Hardness | 0 → 1 | 0.55 | soft pad through hard plectrum |
| 20 | Pickup position | 0.02 → 0.5 | 0.22 | comb tap; near the bridge is thin and nasal |
| 22 | Noise mix | 0 → 1 | 0.85 | noise content of the pluck |
| 1, 23 | — | — | — | rejected |

Playable from G0 (MIDI 19, 24.5 Hz) to F♯9 (MIDI 126). Notes outside that
range are rejected. From G1 (MIDI 31) upward the loop runs at 48 kHz. Below
it one period no longer fits the 1024-sample line, so the loop runs at half
rate and that octave is band-limited to 12 kHz.

**Decay** is the loss every partial shares: the time for that loss alone to
take the string down 60 dB. **Damping** adds a loss that grows with the square
of a partial's frequency and does not depend on which note the partial belongs
to, so the two controls combine as

```text
decay rate of a partial at f Hz  =  6.91 / Decay  +  loss × f²   per second
loss  =  3e-7 × 1000^(CC 16 / 127)
```

At CC 16 = 0 a 5 kHz partial has about 0.9 s of its own; at the default a
2 kHz partial has about 0.5 s; at 127 a 500 Hz fundamental is gone in about a
tenth of a second. Because the loss is by frequency, a high note is shorter
than a low one at the same settings, as on an instrument: with the defaults
middle C rings 1.9 s and the C two octaves above it 1.0 s.

The loop filter is a single pole, so the square law holds while the loss on
each trip is small. Under heavy Damping a partial far above a low fundamental
outlasts it: at 127 the eighth partial of C2 lasts about twice what the law
asks.

**Inharmonicity** sets the stiffness coefficient `B = 0.01 × (CC 17 / 127)³`.
Partial `n` moves toward `n × f0 × √((1 + B n²) / (1 + B))`, the stiff-string
series with the fundamental held on the note at every setting. At full scale
the second partial is 23 cents sharp of the octave and the third 57 cents
sharp of the twelfth. The loop stays within a quarter of the stiff-string law
through the fifth partial at full scale and the eighth at a tenth of that
stiffness; above them the stretch levels off instead of growing without
bound. The cubic law keeps the lower third of the
control subtle: under five cents at the fourth partial.

These laws replace a damping filter that was fixed per trip round the loop,
which ended high notes within milliseconds whatever Decay asked for, and a
single all-pass that moved no partial audibly. Programs saved before the
change keep their values and do not keep their sound: at a given Damping,
high notes are brighter and longer than before and low notes darker. The
crossover rises with the control: near D2 at the default 0.35, A2 at 0.48,
and G3 at 0.72, and below the keyboard at zero. The evidence and the
comparison are in
[the redesign record](experiments/2026-11-29-stringline-loop-redesign.md).
The redesign was installed on a board on 2026-11-30 and is not yet accepted.
Its pitch and level have not been measured there and it has not been
auditioned; see
[the installation record](experiments/2026-11-30-seed1-candidate-install.md).

Introduced at source `dd89239` and retained at `f396b83`, each pitch owns one
repeatable excitation-noise identity.
Velocity retains its linear level law and also moves the existing plectrum
gesture continuously from a longer, darker contact toward the Program's full
short, bright Hardness setting. This accepted relationship has zero measured
peak, RMS, or energy reversals at one and eight voices; it is present in the
current Seed 1 image.

Measured at eight voices on hardware: **11% render, 19% complete callback**, and
20% under full broad automation. That is the installed image, which carries
the previous loop. The redesigned loop costs 43% more at eight voices in the
host benchmark and has no hardware measurement.

## Glassine

A continuously excited resonator: bowed and rubbed bodies. It shares Modaline's
mode bank and differs entirely in excitation, with a friction characteristic in
a feedback path around the resonator so the exciter responds to the resonator's
own motion. It is the catalog's defining continuously driven Machine. Phasine
is also gated and can sustain when CC 22 is above zero; its zero-sustain default
usually makes it behave like a short synthetic strike. In current source,
Glassine CC 16 is live and composes with Program CC 31 plus Channel Pressure
into one physical bow-force target.

| CC | Parameter | Range | Default | Character |
| ---: | --- | --- | --- | --- |
| 7 | Level | 0 → 1 | 0.8 | identical meaning to the others |
| 10 | Pan | left → right | centre | identical meaning to the others |
| 16 | Bow pressure | 0 → 1 | 0.45 | how hard the friction bites |
| 17 | Rigidity | 0 → 0.12 | 0.02 | stiffness and inharmonicity |
| 18 / 74 | Decay | 0.05 s → 6 s, exponential | 1.2 s | the main sweep |
| 19 | Bow speed | 0 → 1 | 0.35 | slow bites, fast sings |
| 20 | Contact point | 0.05 → 0.95 | 0.28 | where the bow sits |
| 21 | Body / aspect | 0.65 → 1.85 | 1.41 | mode spacing |
| 22 | Damping tilt | 0 → 1 | 0.40 | how fast highs shed |
| 31 | Common Channel Pressure depth → bow force | bipolar: 0 = -0.75, 64 = exact neutral, 127 = +0.75 | +0.35 | Program relationship |
| 1, 23 | — | — | — | rejected |

Gated: it sustains while held and stops about 1.3 s after release. Mode states
are clamped explicitly because a self-excited loop can run away if friction
supplies more energy than damping removes.

Effective pressure is `clamp(CC16 pressure + CC31 depth * pressure/127, 0, 1)`.
It changes friction force only: not pitch, modal frequencies, body shape,
damping, speed, gain, pan, gate, or allocation. Fresh and pending starts begin
at the held target; sounding voices move monotonically on the existing 45 ms
contact coefficient. Positive and negative depth were accepted in the exact
host listener comparison at `1cd4f53`; the route is present in Seed 1's
installed image.

Measured at eight voices: **1.22× Modaline's cost**, 184 bytes per voice.

## Other messages

| Message | Modaline | Stringline | Phasine | Glassine |
| --- | --- | --- | --- | --- |
| Note on | ✓ | ✓ | ✓ | ✓ |
| Note off | rings out | rings out | releases | releases the bow |
| CC 123 all notes off | ✓ | ✓ | ✓ | ✓ |
| CC 120 global panic | all Parts, exact zero in 48 samples | all Parts, exact zero in 48 samples | all Parts, exact zero in 48 samples | all Parts, exact zero in 48 samples |
| Channel Pressure | ignored | ignored | live brightness | live bow force |

Current source publishes **CC 7/10 and CC 24/25 for every Machine** and
**typed CC 16, Program CC 31, and Channel Pressure** to sounding or pending
Phasine and Glassine voices according to their resident tags. Channel Pressure
updates coalesce per Part and publish once at the immediately following render
boundary. Common **CC 14/15 and CC 26/27** and all other catalog controls take
effect on the next note. Global **CC 28–30** instead process the already mixed
stereo output and own no voice lifecycle. The next-strike boundary is a
property of the physical Machines rather than a limitation: a struck body's
character is fixed once it is hit.

Pitch bend is likewise **future-strike state** in current source. A bend does
not retune a sounding or pending voice; it changes the pitch prepared for the
following note. Live pitch behavior has not been accepted for any Machine.

Program Change is **not** implemented. The platform carries note on, note off,
control change, pitch bend, Channel Pressure, and all-notes-off only, which is
why Structure selection uses a controller.

## Notes for playing

**CC 18 is the main sweep on every Machine** — body decay on Modaline and
Glassine, brightness decay on Phasine, and loop decay on Stringline. The analog
callback conservatively classifies CC `1`, `7`, `10`, `16`, `18`, `21`, `23`,
`24`, `25`, `27`, `29`, `31`, and `74` as high-cost: that is the union of
catalog controls with expensive conversion plus live publications that can
visit the fixed eight-slot pool plus the exponential global motion-rate
conversion. Every Channel Pressure message is also conservatively high-cost
because it can visit all eight slots. CC 14, CC 15, CC 26, CC 28, and CC 30 are
cheap linear updates in current source; CC 14's ratio derivation occurs later
at bounded note start, while current next-strike CC 15 needs no expensive
derivation. The rejected live-response candidate temporarily classified CC 15
as high-cost because its bounded publication could visit all eight slots; that
classification is not present in restored current source. CC 119 is a cheap
next-note tag change.

**Modaline's 4× catalog calibration is intentional.** It was settled at eight
voices under D-035 after the uncalibrated Structure measured about 20 dB quiet.
The constant does not compensate perceptual level across every body, rigidity,
and damping combination; any future change must again be measured and heard at
full polyphony.

**Modaline may read as a brief pluck rather than a ringing body** at current
defaults. That is a question of decay and damping tilt, not level, and neither
default has been revisited.

## Hardware budget evidence

The exact installed `e34ebe0` product image passed its accumulated hardware
checkpoint. The moving load reached eight Glassine voices at 51% render and
66% complete-callback load, batch 11, with no deadline, transport, queue, step,
finite-output, clipping, or final-voice failure. Earlier per-Machine rows remain
useful context; the retired PhaseFold row explains why the catalog budget fell.

Per-engine at eight voices, measured on hardware:

| Engine | render | complete callback |
| --- | ---: | ---: |
| *PhaseFold (removed)* | *50%* | *56%* |
| Modaline | 19–23% | — |
| Phasine | 16% | 23% |
| **Stringline** | **11%** | **19%** |
| Glassine | 23–28% | — |

With PhaseFold removed the worst case is roughly 25% rather than 69%, leaving
about 45 points for effects, sequencing, and a UI on one board.

Phasine under *full broad automation* costs 18% complete callback, barely more
than idle, because it has no filter state to re-derive per publication.

Mixing Structures is **cheaper**, not more expensive. The same fixture with two
Parts on Modaline measures 41% render and 55% complete callback. Modaline
renders roughly three times cheaper than PhaseFold, so assigning Parts to it
buys headroom.

Modaline is, however, more expensive to *start* than to render:
`PrepareModalineVoice` performs eight modes of `sqrt`, `exp`, `cos`, and `sin`
in the note-start path. Dense percussive patterns load the non-render side of
the callback rather than the render side.
