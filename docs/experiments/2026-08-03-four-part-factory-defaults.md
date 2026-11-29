# Four-Part factory defaults — 2026-08-03

**Status:** objective host/static, shared-gain listener, guarded installation,
cold-start CRC identity, and idle analog diagnostic gates passed. The four
Programs below are installed as the current Seed 1 boot defaults. A live
four-channel hardware audition and active-load capture remain pending. This is
not a persisted Performance format or clearance of the provisional names.

## Question

Can Variasynth boot into one musically distinctive, immediately playable
Program per MIDI Part—one Modaline, one Stringline, one Phasine, and one
Glassine—while preserving the accepted engine, lifecycle, layout, level,
limiter, real-time, and provenance contracts?

## Entry state and boundary

- Repository entry: clean `main` at `ae7aa6c`, synchronized with
  `origin/main`.
- Current synthesis/tool source: accepted `4d26ef8`; Release passes 17/17.
- All four `Engine::Init` Part Programs currently value-initialize to the same
  centered, bypassed Modaline default.
- `tools/render_demo` manually replaces those Programs with the four catalog
  Machines, changing only their pans. That is a demonstration fixture, not a
  canonical boot Performance.
- Seed 1 retains installed source `e34ebe0`; the newer current-source
  relationships remain deliberately uninstalled. Seed 2 retains its
  standalone alpha. These are handoff facts, not a fresh inventory.

This slice may add one canonical factory-default constructor, initialize the
four Parts from it, update the demo to consume the same authority, add focused
host tests and one probe/listener renderer, and reconcile current
documentation. It may not change any Structure algorithm, parameter map or
range, voice lifecycle, allocator, smoothing law, common filter recurrence,
effect, MIDI protocol, Program layout, persistence schema, editor contract,
Seed role, or installed image.

Neither Seed may be enumerated, reset, sent MIDI, captured, placed in DFU,
written, or otherwise contacted by this host-first experiment.

## Original candidate Programs

Names are provisional original descriptors for the future editor. They are
not yet serialized in `Program`, presented over MIDI, or claimed as cleared
product marks.

### Part 1 / MIDI channel 1 — Rainplate / Modaline

Rainplate is the bright, clustered struck voice: a near-square plate, firm
stiffness, hard short contact, restrained noise, and a long enough low-order
ring to carry melodic overlap.

| Field | Exact value |
| --- | ---: |
| aspect | `0.92` |
| rigidity | `0.078` |
| decay | `2.65 s` |
| damping tilt | `0.30` |
| contact position | `0.18` |
| contact duration | `0.00080 s` |
| noise mix | `0.22` |
| level | `0.80` |
| pan | `-0.42` |
| pressure depth | `0.0` |
| filter | low-pass, `11,800 Hz`, resonance `0.12`, `+0.65` octave / `0.18 s` contour, Q1.15 key tracking `8192`, engaged |

### Part 2 / MIDI channel 2 — Tautwire / Stringline

Tautwire is the grounded plucked voice: shorter decay, moderately damped
loop, hard plectrum, near-bridge pickup, controlled noise, and audible but
bounded stiffness.

| Field | Exact value |
| --- | ---: |
| decay | `1.55 s` |
| damping | `0.48` |
| hardness | `0.74` |
| pickup position | `0.12` |
| noise mix | `0.72` |
| inharmonicity | `0.11` |
| level | `0.82` |
| pan | `0.30` |
| pressure depth | `0.0` |
| filter | low–band response Q1.7 `-108`, `5,200 Hz`, resonance `0.18`, `+1.15` octave / `0.24 s` contour, Q1.15 key tracking `12288`, engaged |

### Part 3 / MIDI channel 3 — Prism Knock / Phasine

Prism Knock is the synthetic transient: a bright phase-warp peak falling to a
nonzero floor, a restrained synchronized accent, near-instant attack, short
amplitude decay, and a small sustain ledge so note-off remains audible.

| Field | Exact value |
| --- | ---: |
| distortion peak | `0.82` |
| distortion floor | `0.20` |
| distortion decay | `0.19 s` |
| resonance amount | `0.24` |
| resonance ratio | `4.5` |
| attack | `0.0008 s` |
| amplitude decay | `0.38 s` |
| sustain | `0.08` |
| release | `0.14 s` |
| level | `0.78` |
| pan | `-0.12` |
| pressure depth | `0.30` |
| filter | low–band response Q1.7 `-64`, `7,200 Hz`, resonance `0.24`, `+0.75` octave / `0.16 s` contour, Q1.15 key tracking `16384`, engaged |

### Part 4 / MIDI channel 4 — Frostbow / Glassine

Frostbow is the sustained physical contrast: elongated body, moderate
stiffness, lighter pressure and faster bow, off-centre contact, faster high-mode
damping, and positive pressure depth for an immediately expressive held note.

| Field | Exact value |
| --- | ---: |
| aspect | `1.67` |
| rigidity | `0.046` |
| bow pressure | `0.36` |
| bow speed | `0.58` |
| contact point | `0.43` |
| damping tilt | `0.64` |
| decay | `0.95 s` |
| level | `0.72` |
| pan | `0.42` |
| pressure depth | `0.28` |
| filter | low–band response Q1.7 `-96`, `8,600 Hz`, resonance `0.10`, no contour, Q1.15 key tracking `4096`, engaged |

## Ownership and implementation contract

- One factory-default function is the sole authority for the four boot
  Programs. `Engine::Init`, host fixtures, and the listener renderer consume
  it rather than reproducing values.
- `Engine::Init` still resets pitch bend, Channel Pressure, diagnostics,
  voices, filters, and global stereo motion exactly. Only each Part's initial
  `Program` differs.
- The four assignments use the existing typed `Program` and
  `PerformanceProgramAssignments`; no name pointer, dynamic object, preset
  index, persistence field, or additional resident byte enters `Engine`.
- Later CC 119 selection retains its current behavior and accepted Machine
  defaults. Selecting a new Machine is not required to restore that Part's
  boot factory Program.
- A future editor or persisted Performance may serialize names and metadata,
  but this slice does not predeclare that format.

## Objective gates

The objective renderer uses 48 kHz, 48-frame blocks, a 250 ms silent lead,
three measured seconds, NoteOff at one second after entry, then AllNotesOff and
up to ten seconds of cleanup. The one-voice notes are Part/note/velocity
`0/60/112`, `1/43/118`, `2/67/108`, and `3/72/104` for the four Programs. Each
eight-voice row installs that one Program on every Part and uses
`0/48/104`, `1/36/107`, `2/67/110`, `3/72/113`, `0/60/104`, `1/43/107`,
`2/74/110`, and `3/79/113`. The mixed row uses those same eight events against
the canonical boot Performance. RMS is measured over the complete three-second
window, both channels together. Exact final zero means zero active voices and
one additional all-zero 48-frame block after cleanup.

1. The four factory Programs validate, select Modaline/Stringline/Phasine/
   Glassine in Part order, remain pairwise distinct by typed identity and
   parameters, and reproduce exactly after two independent Engine
   initializations.
2. `Engine::Init` publishes no Performance generation, starts no voice, and
   retains zero diagnostics while installing the four Programs.
3. Fresh notes on Parts 1–4 render the declared Structures; natural and gated
   note-off behavior, all-notes-off, replacement, pending ownership, and CC 119
   future-selection regressions remain exact.
4. One-voice and eight-voice rows for each Program plus a two-notes-per-Part
   mixed row are deterministic and finite, contain no sample at or above
   `0.92`, report no limiter engagement or output step above `0.10`, and return
   to exact zero. Every Program must have a distinct stereo Float32 hash.
5. The mixed row may not let one Part contribute less than `-18 dB` or more
   than `+12 dB` RMS relative to the median solo contribution under the exact
   fixture. This is a gross audibility/dominance screen, not loudness
   calibration.
6. Seven alternating entry/candidate Release pairs must keep the existing
   mixed-catalog render fixture at or below `1.03` times entry. Object sizes,
   render call graph, and fixed storage remain exact.
7. Release and combined ASan/UBSan suites pass. Reproducible
   `make firmware-usb-boot-sram` and `make firmware-analog` pass placement and
   resolved render/callback inspection. Direct USB remains a recorded
   non-gating compatibility result under D-036.

Any failed objective gate stops listener and hardware work. A fixture defect
must be recorded and corrected without moving its threshold.

## Listener fixture and gate

Only after objective acceptance, render one exact Float32 48 kHz WAV from the
canonical defaults. Use one shared post-render gain selected from the largest
peak. The fixed order is:

1. Rainplate solo melodic strikes;
2. Tautwire solo bass and mid-register plucks;
3. Prism Knock solo syncopated notes with explicit releases;
4. Frostbow solo held notes with pressure motion and release; and
5. an eight-voice two-notes-per-Part combined phrase.

The listener question is: do the four Parts sound immediately and unmistakably
different, individually high quality, useful together, and free of clipping,
clicks, unexpected level collapse, or one Program masking the others? A pass
accepts these four original host/static boot defaults only. A requested
parameter change is a new candidate and must rerun the affected objective and
listener rows.

## Provenance declaration

No external preset, sample, waveform, competitor parameter page, factory bank,
commercial firmware, prior-project content, or third-party controller template
was
consulted. The four names, musical roles, parameter combinations, stereo
positions, and filter relationships were independently composed for
Variasynth from its already accepted Structures and parameter domains.

This is AI-assisted original preset design and therefore remains an untrusted
candidate until source review, deterministic tests, objective rendering, and
listener acceptance pass. **Disposition before source:** independent original
factory-content candidate authorized for bounded host evaluation; not legal,
trademark, product, firmware, or hardware acceptance.

## Sequence and rollback

1. Commit or otherwise preserve this declaration before credited source work.
2. Add the canonical factory-default authority and initialize all four Parts.
3. Add identity, lifecycle, level, safety, cost, sanitizer, firmware, and
   resolved-path evidence in that order.
4. Render and play the listener fixture only after objective acceptance.
5. On failure, restore the prior all-Modaline boot state while preserving this
   record. On listener approval, update architecture, MIDI reference, product
   brief, handoff, plan, journal, and provenance before any hardware proposal.

No hardware action is authorized by this declaration.

## Objective result

One canonical `MakeFactoryDefaultProgram(part)` authority now initializes the
Engine and supplies every host fixture. `render_demo` no longer installs an
independent four-Machine approximation. `Program`, `Engine`, and
`EngineStorage` remain 176, 20,360, and 36,864 bytes. Two independent Engine
initializations reproduce all fields exactly, publish generation zero, start
no voice, and retain zero diagnostics. Fresh Part starts select the declared
four Structures, and all existing lifecycle, allocator, selection, control,
and publication regressions pass.

The first unchanged objective run discovered the separately recorded master
DC-blocker subnormal fixed point. It was not waived: the bounded prerequisite
in
[`2026-08-03-dc-blocker-subnormal-tail.md`](2026-08-03-dc-blocker-subnormal-tail.md)
passed its own gates, after which this exact probe passed unchanged.

| Program row | Voices | Peak | RMS | Maximum step | Float32 stereo hash |
| --- | ---: | ---: | ---: | ---: | --- |
| Rainplate | 1 | 0.112478413 | 0.006915817 | 0.006821588 | `f99574b6c743dfc3` |
| Tautwire | 1 | 0.054570463 | 0.001642211 | 0.020907383 | `654b7bf572ef4510` |
| Prism Knock | 1 | 0.030252893 | 0.001598937 | 0.007757949 | `169b0f755131aeff` |
| Frostbow | 1 | 0.023416951 | 0.006823912 | 0.004772834 | `fa73654844356c6f` |
| Rainplate | 8 | 0.339118153 | 0.017412694 | 0.026860133 | `72cc3a028f935c83` |
| Tautwire | 8 | 0.155076742 | 0.003780778 | 0.064076893 | `bf53fac31acc4cba` |
| Prism Knock | 8 | 0.142781645 | 0.006893833 | 0.033804219 | `ea7c9c323705199b` |
| Frostbow | 8 | 0.137485683 | 0.016708788 | 0.025509778 | `56821f18337ab60b` |
| boot Performance | 8 | 0.164773971 | 0.015101507 | 0.021549452 | `381e582f39595570` |

Every row is bit-deterministic across two runs, finite, below 0.92, free of
limiter samples, below the 0.10 step gate, correctly typed, and exact-zero after
cleanup. Both the one- and eight-voice hashes are pairwise distinct. The two-
voice-per-Part contribution rows sit at `+3.963`, `-8.719`, `-7.496`, and
`+5.708 dB` relative to their median, all within the declared `-18..+12 dB`
gross screen.

The common render-path prerequisite's seven-pair comparison measured entry and
candidate medians of 63.1098 and 63.6802 ns/frame, ratio `1.009038216`. Release
and combined ASan/UBSan each pass 18/18. The complete native render benchmark
passes.

The combined USB BOOT_SRAM build passes SRAM placement at 139,892 bytes, BIN
SHA-256
`c022b492dd1edccdc3c7f9cea9d4a899d4b64a730cc65a827130effa6c1c9e61`.
Analog BOOT_SRAM passes at 153,676 bytes, BIN SHA-256
`cf58e89417b305ee6ee1d7206290bf82622975ab88d642e6d92b080ff0f02510`.
The direct compatibility link uses 138,676 bytes and overflows its 128 KiB
region by 7,604 bytes, compared with the 5,924-byte entry overflow. This is the
declared non-gating D-036 observation, not a BOOT_SRAM failure.

## Listener result

The exact 20.5-second Float32 48 kHz listener artifact has SHA-256
`ce467163497253bc8bf3de90bb2b37e04704accb109c4b6ff6d29258fa1f5a46`.
It contains 984,000 stereo frames. One shared gain of `4.36947` raises the raw
`0.164780` maximum to `0.72`; no Program was normalized independently.

After hearing the complete declared sequence, the user accepted it: “yes
fine, although frostblow resembles most other glassine patches we've heard.
that's ok for now”. This passes the four-Part boot-default listener gate with
one explicit qualification: Frostbow is useful and distinct from the other
three boot Parts, but this audition did not establish a uniquely recognizable
identity within the wider Glassine family. No retuning was requested. The
provisional names remain unserialized and are not trademark-cleared.

**Disposition:** accept Rainplate, Tautwire, Prism Knock, and Frostbow as the
current boot Performance. The guarded deployment, exact image identity, and
idle health gates pass. Seed 1 is ready for Bitwig on MIDI channels 1–4, but no
post-install performance MIDI was sent during this checkpoint; live sound and
active-load evidence remain deliberately uncredited.

## Guarded Seed 1 installation result

At `2026-08-03T22:16:22-0700`, the committed analog BOOT_SRAM build reproduced
153,676 bytes with source `f396b83a255242a672f1ece5cfb8d8d7430bd26c`, BIN
SHA-256
`cf58e89417b305ee6ee1d7206290bf82622975ab88d642e6d92b080ff0f02510`,
ELF SHA-256
`ba724293ca905c6e9432debcc405b469e6b45406a61c22277726e3a474a06f0a`,
and normalized-map SHA-256
`2894dbaa128e5512e6de29cf7466f303ce42b2983dcdf54e069b6221cd3ab963`.
The content-addressed bundle and fake-device refusal suite passed. Its padded
196,608-byte QSPI region has expected CRC `0x16f222f8`.

The live inventory found exactly one Daisy-bootloader DFU device: Seed 1 at
path `3-1.1.3`, serial `SEED1-DFU-SERIAL`, location `0x03113000`. Seed 2 remained
normal and protected at location `0x03114000`, serial
`SEED2-USB-SERIAL`, session `12015835954741`. Preflight-only mode
passed, then the guard wrote only the 153,676-byte application at QSPI
`0x90040000`; the bootloader in internal flash was untouched. DaisyBootloader
v6.4.0 does not provide valid QSPI upload readback, so this operation is not
described as readback verification.

After one user reset, Seed 1 left DFU and enumerated as `Variasynth Analog`,
serial `SEED1-USB-SERIAL`, location `0x03113000`, session
`12589900240446`; Seed 2's identity and session were unchanged. Three passive
cold-start frames matched `0x16f222f8`. Fourteen complete analog idle reports
had zero mismatches, incomplete reports, non-render load, queue depth, applied
batch, active voices, and steals; maximum complete-callback and render load
were both 1%, and all named start/end fault counters remained zero. No MIDI
note, CC, pressure, bend, or cleanup message was sent after installation.
