# Common output-filter key tracking — 2026-08-02

**Status:** accepted on the host/static surface at `12bb256`; deliberately
uninstalled; no hardware action

## Question

Can Variasynth make the common output filter follow each note around a fixed
C4 reference while preserving exact-neutral output, the accepted live CC 24/25
trajectory, the note-owned velocity contour, pending replacement ownership,
fixed representation sizes, and the eight-slot real-time budget?

## Declared entry state and boundary

- Declaration source: `e49174181285e2d31c73f7cce1ede7b829c98223` on
  `main`, clean and synchronized with `origin/main`.
- Current Engine implementation: `4501734`.
- Release and separate ASan/UBSan suites: 16/16.
- `Program` 176 bytes; `PreparedVoiceStart` 496 bytes; `VoiceSlot` 1,400
  bytes; `Engine` 20,360 bytes; `EngineStorage` 36,864 bytes aligned to 32.
- Current uninstalled feature-capacity builds: USB 134,100 bytes, BIN
  `6d6e06af4d09fb561baef42197a32d990501dd1efdd91862a6ecdcc0dea5191d`,
  CRC `0x30f3fe8d`; analog 147,588 bytes, BIN
  `db655ddc95ac81e596595beec4b27c55735e185c2fd9867df15d71e074c8d519`,
  CRC `0x7c80023e`.
- Seed 1 retains accepted source `e34ebe0`, BIN
  `1261faa5b3007e7caed97b8fc08787f11b0963603b69e8a1628bcda836196222`,
  CRC `0x95acd9c7`, QSPI-stored and SRAM-executed. Seed 2 remains the
  standalone alpha in `HANDOFF.md`.

This is a host-first common synthesis-Block slice. Neither Seed is inventoried,
reset, sent MIDI, placed in DFU, written, captured, or heard. It does not add a
new filter, amplitude envelope, effect, LFO, generic matrix, Expression,
persistence format, Program Change, zone system, or Seed role.

## Musical purpose

The current common filter has one absolute cutoff per Part. A bass note and a
treble note therefore enter the same spectral window. Key tracking gives the
window a note-relative relationship:

- positive tracking opens the filter as notes rise and closes it as notes fall;
- negative tracking reverses that relationship for deliberately inverted
  melodic color; and
- exact neutral retains the existing absolute-cutoff instrument bit for bit.

This serves Variasynth's sequenced, excitation-and-decay character. It changes
the spectrum of each strike without adding pad-oriented sustain or a free-
running modulation source.

## Frozen control and mathematical contract

The performance-facing name is **Filter tracking**. CC 14 is a provisional
assignment because it is unused by the current Variasynth controller table and
does not enter the channel-16 diagnostic range.

| CC | Range | Reset/default | Sounding-voice policy |
| ---: | --- | --- | --- |
| 14 | bipolar: value 0 = -100%, 64 = exact neutral, 127 = +100% | 64 / 0% | next strike |

The piecewise mapping reaches both exact endpoints and exact zero. Program
state stores the normalized physical relationship in signed Q1.15 rather than
retaining a MIDI byte. This provides a controller-independent typed value while
using the existing padding in `OutputFilterProgram`; no representation ceiling
may be widened to add the parameter.

Let `n` be MIDI note, `r = 60` the fixed C4 reference, `k` the clamped tracking
depth in `[-1, +1]`, and `fc` the current raw CC 24 base cutoff:

```text
key_octaves = k * (n - r) / 12
key_ratio   = 2^key_octaves
tracked_fc  = clamp(fc * key_ratio, 40 Hz, min(18 kHz, 0.45 * sample_rate))
```

At `k = 0`, at note 60, or whenever cutoff clamping reaches the same endpoint,
the corresponding identity is exact. At +100%, an octave rise in note raises
unclamped cutoff by one octave; at -100% it lowers cutoff by one octave.

The velocity contour remains relative to the tracked base:

```text
effective_depth = clamp(contour_octaves, -4, +4) * clamp(velocity, 0, 1)
contour_peak_fc = clamp(tracked_fc * 2^effective_depth,
                        40 Hz,
                        min(18 kHz, 0.45 * sample_rate))
```

All note-dependent exponentials and all cutoff prewarping occur during bounded
note preparation. A non-neutral note caches one finite `key_ratio`; live base
updates reuse it and perform no new `pow`/`exp`. Neutral tracking and reference
note 60 must take an explicit exact-one path with no added transcendental.

## Ownership and lifecycle

1. Raw tracking depth belongs once to common `OutputFilterProgram` state and is
   shared in meaning across all four Machines.
2. CC 14 is next-strike state. Changing it does not mutate a sounding voice or
   an already prepared pending recipient.
3. Each fresh or pending note captures its own finite `key_ratio` beside its
   note-owned filter contour. The prepared representation remains trivially
   copyable.
4. The filter stores the captured ratio after its contour completes or is
   cancelled. Contour cancellation may not erase key tracking.
5. A live CC 24 or CC 25 publication starts from the current raw base target,
   reapplies each current or pending note's captured ratio in physical hertz,
   then prepares one coherent physical filter target. It may not publish one
   shared `g` value that silently removes note-relative tracking.
6. A pending recipient receives its latest live base target without starting
   DSP before the donor reaches exact zero. Its captured CC 14 value remains
   immutable; a cross-Part donor's note or ratio cannot leak into it.
7. A note begun in exact bypass retains its captured ratio. Engaging CC 24
   later applies the tracked cutoff but does not retro-trigger a cancelled or
   never-started velocity contour.
8. NoteOff, CC 123, natural decay, gated release, allocation, the 48-sample
   incompatible replacement boundary, level, pan, Phasine pressure, stereo
   motion, and final output safety retain their existing meanings.

No mutable note relationship enters Part state. No ninth voice, allocation,
lock, I/O, logging, exception, unbounded loop, or new per-sample branch,
division, or transcendental is allowed.

## Representation and callback boundary

The allowed compact representation is explicit:

- add one signed Q1.15 tracking field inside the existing tail padding of
  `OutputFilterProgram`;
- replace the prepared contour's redundant `enabled` byte plus padding with one
  float `key_ratio`, deriving contour activity canonically from its duration;
  and
- preserve the exact sizes of `OutputFilterProgram`, `Program`,
  `PreparedVoiceStart`, `VoiceSlot`, `Engine`, and `EngineStorage`.

The filter's current per-sample recurrence receives an already tracked
physical base target, so stable and moving render work remain unchanged. Live
CC 24/25 preparation is outside the sample loop. The neutral fast path prepares
the existing one common target and reuses it for every neutral current/pending
voice. With non-neutral tracking, at most sixteen logical targets exist across
eight slots (one current and one pending per slot); every loop remains fixed
and bounded.

CC 14 is a recognized cheap next-strike controller. CC 24 and CC 25 remain
conservatively high-cost. Note-on is already high-cost. The analog callback
retains 40 total and 16 high-cost events, ordered staging, and at most one final
publication per dirty Part.

## Functional and numerical gates

The candidate stops before firmware if any gate fails:

1. **Mapping:** CC 14 maps exactly to Q1.15 negative endpoint, zero, and
   positive endpoint at values 0, 64, and 127. Invalid Part/value input leaves
   state and output unchanged.
2. **Preparation:** null output and non-finite/invalid physical inputs fail
   closed. Every note, cutoff, tracking endpoint, sample-rate limit, and clamp
   produces a finite valid configuration and ratio within the declared range.
3. **Anchor and direction:** every tracking depth leaves note 60 at the exact
   base cutoff. Unclamped +100% notes 48/60/72 prepare exact octave-related
   cutoffs; -100% reverses that order. Physical endpoints clamp exactly.
4. **Neutral identity:** default CC 14 state preserves all existing
   `render_demo`, control-trajectory, scalar/block, per-Machine, and eight-voice
   outputs bit for bit. Reference note 60 is also exact under nonzero depth.
5. **Next-strike policy:** CC 14 leaves active and pending voices bit-identical;
   a later note captures the new relationship on its first sample.
6. **Live base preservation:** CC 24/25 move every current and pending target
   relative to its own captured note ratio. Two pitches remain distinct after
   repeated cutoff, resonance, bypass, and re-engagement changes.
7. **Contour composition:** positive, negative, neutral, clamped, completed,
   and cancelled velocity contours remain relative to tracked base and reach
   their existing exact endpoints and durations.
8. **Bypass:** reset/default bypass remains exact dry. A bypassed note retains
   tracking for later engagement without retro-triggering a contour; returning
   to bypass clears filter state but not the note relationship.
9. **Ownership/lifecycle:** Part isolation, same-Part and cross-Part pending
   replacement, pending cancellation, NoteOff, panic, natural termination,
   release, and allocation retain their exact accepted results.
10. **Composition:** immediate and staged CC 14/24/25/26/27 event streams leave
    identical Programs, pending snapshots, physical state, and rendered output.
11. **Finite output:** representative/adversarial notes, both tracking
    polarities, cutoff/resonance endpoints, rapid live base motion, contours,
    bypass, and at least 30 seconds of recurrence produce no NaN, infinity,
    subnormal state, limiter engagement, or new step-fault crossing above 0.10.
12. **Representation:** `OutputFilterProgram`, `Program` (176),
    `PreparedVoiceStart` (496), `VoiceSlot` (1,400), `Engine` (20,360), and
    `EngineStorage` (36,864 aligned 32) remain exact; publication types remain
    trivially copyable.

Release and separate ASan/UBSan suites must pass in full. A discovered defect
gets its own exact regression; it is not explained away by a broad fixture.

## Cost, callback, and build gates

- Seven alternating entry/candidate pairs: stable neutral and non-neutral
  eight-voice render medians, moving CC 24/25 medians, and active-contour
  medians are each at most `1.03` times their matched entry row.
- The exact neutral live-CC-24 callback row remains at most `1.03` times entry.
- Non-neutral active and all-pending CC 24/25 callback event medians are each at
  most `5.0` times the matched neutral row, retain eight slots, and prepare no
  more than the declared sixteen logical targets.
- Non-neutral fresh-note callback medians for every Machine are each at most
  `1.25` times their matched neutral-tracking row.
- Callback fixtures retain the 40-total/16-high-cost bounds, one final
  publication per dirty Part, finite output, correct ownership, and exact
  cleanup.
- Both QSPI-stored, SRAM-executed USB and analog feature-capacity builds pass
  placement. Resolved render-path review shows no new sample-loop work.
- Direct internal-flash compatibility is recorded but remains non-gating under
  D-036. No gate may be weakened to recover that surface.

Host timing establishes causality, not Seed deadline acceptance. A later
hardware checkpoint, if separately declared, must still require analog CC 100
at or below 70%, CC 103 at or below 70%, no CC 106 increment, bounded CC 107,
and the named transport/finite/listener evidence.

## Provenance and stop rule

The pitch-to-octave relationship, MIDI mapping, reference note, filter
composition, compact state, tests, and presentation are independently specified
for Variasynth. No external code, table, preset, manual, panel, competitor
mapping, or restricted source is approved. No external source is needed for
this slice.

Reject or revise locally on default drift, loss of note-relative live-base
tracking, pending/donor leakage, contour or bypass regression, non-finite state,
step-fault movement, representation growth, callback-bound violation, timing
ratio failure, feature-capacity placement failure, or new render-reachable
work.

Passing accepts one common next-strike filter relationship on the host/static
surface. It does not accept hardware behavior, settle the musical range by ear,
create a generic modulation system, authorize another parameter in the same
commit, or change either Seed.

## Implementation identity

- Accepted implementation source:
  `12bb256b3562ef2097b0f45f7af5f95e47f87870`.
- Frozen declaration: `3e8d8c9`; its engine code is identical to entry source
  `e491741` because it changes documentation only.
- Build profile: repository Release host build, separate Debug ASan/UBSan,
  and the pinned Arm GNU Toolchain 15.2.Rel1.
- Hardware: neither Seed was inventoried, reset, sent MIDI, placed in DFU,
  written, captured, or heard.

The implementation stores signed Q1.15 tracking in the existing
`OutputFilterProgram` tail padding. Fresh and pending preparation maps the
MIDI note around C4 to one finite physical-frequency ratio. The prepared
filter-contour record replaces its former enable byte and padding with that
ratio; contour activity is now derived canonically from nonzero duration.
The physical filter retains the ratio after contour completion or
cancellation. Live CC 24/25 publication re-prepares each non-neutral current
or pending physical target from its own captured ratio. Exact ratio one reuses
the one Part-wide prepared target.

## Observed host results

### Functional, numerical, ownership, and representation gates

Release and separate Debug ASan/UBSan suites pass 16/16. The regressions cover
the exact CC mapping, every MIDI note at both stored polarities, null and
invalid preparation, exact C4 anchoring, exact octave direction, finite cutoff
clamps without overflow, and equivalence between tracked and direct physical-
cutoff preparation.

Across all four Machines, CC 14 leaves current voices bit-identical and affects
the following strike. A CC 14 change after pending preparation leaves both the
donor fade and that recipient bit-identical; only a later strike captures the
new relationship. Separate low and high notes retain ratios `0.5` and `2.0`
through repeated cutoff, resonance, bypass, and re-engagement changes. Current
and pending live-base targets match independently prepared physical controls,
another Part is isolated, contour completion and cancellation retain tracking,
and re-engagement never restarts a contour.

Default rendering remains byte-for-byte entry-identical:

| Fixture | Entry SHA-256 | Candidate SHA-256 |
| --- | --- | --- |
| 240,000-frame `render_demo` | `f6a4e69640938f3d7f691e1fd1b1e05cb493a0c06cb132fed17bf712c5ee40df` | `f6a4e69640938f3d7f691e1fd1b1e05cb493a0c06cb132fed17bf712c5ee40df` |
| 153,600-frame control trajectory | `dadfb522ecf368066f9d8633bfd618b87b902c92eaaf69d8bc144a97065d7a4a` | `dadfb522ecf368066f9d8633bfd618b87b902c92eaaf69d8bc144a97065d7a4a` |

The tracked CC 24 trajectory peaks at `0.126735`, has maximum event-boundary
delta `0.00421589`, and records zero steps above `0.10`. Tracked CC 25 has the
same peak, event-boundary delta `0.00378341`, and zero threshold crossings.
Both are deterministic and finite. The existing filter numerical controls are
unchanged: maximum binary32/double recurrence error `0.000000610`, contour
`g` error `0.000013780`, maximum constant-input automation step
`0.050878376`, and finite 30-second extreme peak `1.342770100`.

Sixteen new full-polyphony tracked rows cover positive and negative tracking,
stable filtering, and both contour directions for every Machine. Every row
reaches the selected eight voices, contains no non-finite sample or sample over
`0.92`, and returns to zero. Their largest peak is `0.484211087` in the
negative-tracked Modaline contour row.

Every frozen representation identity holds:

| Representation | Final size |
| --- | ---: |
| `OutputFilterProgram` | 20 bytes |
| note-owned filter tracking/contour | 16 bytes |
| `Program` | 176 bytes |
| `PreparedVoiceStart` | 496 bytes |
| `VoiceSlot` | 1,400 bytes |
| eight `VoiceSlot`s | 11,200 bytes |
| `Engine` | 20,360 bytes |
| `EngineStorage` | 36,864 bytes, alignment 32 |

The Program and prepared snapshots remain trivially copyable. CC 14 decodes
through the common controller predicate and is explicitly cheap; CC 24/25
remain high-cost.

### Paired render cost

Seven alternating-order entry/candidate pairs used the existing process-CPU
benchmark. The entry rows carry the same stable or moving work class without
tracking; candidate rows use alternating positive/negative captured ratios.
No pair was discarded.

| Candidate / matched entry row | Median ratio | Individual range | Limit |
| --- | ---: | ---: | ---: |
| tracked filter stable | `1.004007925` | `0.993806024..1.009772511` | `1.03` |
| tracked positive contour stable | `1.001790913` | `0.993085623..1.014615140` | `1.03` |
| tracked negative contour stable | `1.004968579` | `0.994553698..1.013468716` | `1.03` |
| tracked CC 24 moving | `0.993983135` | `0.989609546..0.998055464` | `1.03` |
| tracked CC 25 moving | `0.993796591` | `0.990062718..0.999139853` | `1.03` |
| tracked positive contour + CC 24 | `0.997545641` | `0.990911140..0.999616824` | `1.03` |
| tracked negative contour + CC 25 | `0.998693524` | `0.996949118..1.001071229` | `1.03` |

The result is consistent with the resolved implementation: tracking changes
prepared coefficients but adds no stable or moving sample-loop work.

### Callback cost

The callback benchmark uses 256 independent engines, two warmups, and seven
measured trials per row. Fresh rows start eight filtered notes. The active row
applies four CC 24 and four CC 25 events to eight current voices. The pending
row holds eight neutral current donors plus eight non-neutral recipients and
therefore exercises the declared maximum sixteen logical targets.

| Row | Tracked event p50 | Neutral event p50 | Ratio | Limit |
| --- | ---: | ---: | ---: | ---: |
| fresh Modaline | `1443.195 ns` | `1444.012 ns` | `0.999434215` | `1.25` |
| fresh Phasine | `673.016 ns` | `662.922 ns` | `1.015226527` | `1.25` |
| fresh Stringline | `1131.023 ns` | `1116.047 ns` | `1.013418790` | `1.25` |
| fresh Glassine | `1504.883 ns` | `1465.496 ns` | `1.026876225` | `1.25` |
| live active CC 24/25 | `329.262 ns` | `302.410 ns` | `1.088793360` | `5.0` |
| live current + all pending CC 24/25 | `352.375 ns` | `309.898 ns` | `1.137067680` | `5.0` |

Every row applies exactly eight high-cost events where declared, retains eight
active slots, renders finite output, and cleans its queue. The pending tracked
and neutral checksums are identical because the timed 48-frame render still
contains the donor boundary; ownership regressions separately prove the
recipient's distinct prepared target after commit.

## Firmware capacity and resolved render path

Two clean builds reproduce both accepted-placement feature-capacity images.
Neither image was bundled or installed.

| Backend | Bytes | BIN SHA-256 | ELF SHA-256 | Normalized map SHA-256 | Padded CRC |
| --- | ---: | --- | --- | --- | --- |
| USB `BOOT_SRAM` | 135,164 | `d3bb816e649e00ab6859cce8ae5618babdf7231651352749ecfda7f1cd168e3f` | `72724c64fd6d3c7e005ef309be94aab29aa505546c0239e76e41170929209252` | `ac2f9e838203fcf9bf01a49c6813d6112a4a11187c3c3322710ab7b77e34535c` | `0xdcc50abf` |
| analog `BOOT_SRAM` | 149,012 | `e6872263148a56998ae328b60d0798b93a10b17fdeefc9399adc29f7c59e6e89` | `c54b876a91866b1633905fb2f437ac5cb5d77bfd2e35be0c6ad30d210fabdad5` | `df58609a8fe7a448bdc984cb478092b221ab11f013b8846b1d37589c881dc9c7` | `0xabedfa08` |

Both CRCs cover 196,608 padded bytes. USB DTCM use is 72,660 bytes. Analog
DTCM is 72,948 bytes, with the existing 16 KiB DMA region and 12-byte backup
region. The legacy direct compatibility target uses 133,964 of 131,072 FLASH
bytes and fails by 2,892 bytes. D-036 records that result without rejecting the
QSPI-stored, SRAM-executed feature-capacity build.

The analog ELF resolves `AudioCallback` at `0x24007fa8`, size `0x3052`. Its
only calls remain `memset`, `Engine::RefreshDiagnostics`, bounded
`ApplyPendingMidiEvents`, and `VoiceSlot::StartFresh`. `StartFresh` calls only
`memcpy`/`memset`. The new key-ratio `powf`, live target `sinf`/`cosf`, and
existing Structure/contour preparation calls resolve inside bounded event
application before rendering. No new transcendental, division, branch,
allocation, I/O, lock, logging, or function call enters the sample loop.

## Evidence artifacts

| Artifact | SHA-256 |
| --- | --- |
| `/tmp/variasynth-key-tracking-release-final-20260802.txt` | `63543a8fab1f33e94280cf77289e9f61090ca4082d10f101ab4c45aefac59392` |
| `/tmp/variasynth-key-tracking-sanitize-20260802.txt` | `15ae1409152720d44f6eba82cd395a5084e1ba54d53b5f83a5bcebc59c63641b` |
| `/tmp/variasynth-key-tracking-output-filter-final-20260802.txt` | `edeec4348e569cbff1d98502d148b2861ade5a6ef59e877b01e2413fb77f68c3` |
| `/tmp/variasynth-key-tracking-trajectory-self-test-20260802.txt` | `3aee0fd33c0763ee5959215a317ee627bc0e9db9cb1d77a39bdeaf3d096e02e0` |
| `/tmp/variasynth-key-tracking-level-final-20260802.txt` | `20443c8203396423533ceba8a77a5f046af4fe2cc32041722887269fcd672f01` |
| `/tmp/variasynth-key-tracking-paired-ratios-20260802.tsv` | `b9eb292d106450169fdf58bb20b96d183a5033d592ecec5530ae8f7a6cef628f` |
| `/tmp/variasynth-key-tracking-paired-summary-20260802.tsv` | `2cb93a8ba899a43003255c12bd2417ff53581a9f2b0c82f8e6993087c7a6f834` |
| `/tmp/variasynth-key-tracking-paired-20260802/SHA256SUMS` | `e47c95f84ab9b695c298455946d333c3deb47ea776056559c93956da11860d4b` |
| `/tmp/variasynth-key-tracking-callback-final-20260802.txt` | `9b3285ad7de9dda25d9cd33c8d6b804977483e55550282b2d4208801c663dae0` |
| `/tmp/variasynth-key-tracking-callback-ratios-20260802.tsv` | `99819d00d689340971129498e490d278c4b3a9a247989ec212ab2010c8b2eff7` |
| `/tmp/variasynth-key-tracking-direct-20260802.log` | `0f537dff94b16f2b88d4f729da5ad862450f13895eb902901ef660fec718f76f` |
| `/tmp/variasynth-key-tracking-audio-callback-disassembly.txt` | `e23193722bde80a71a529d5c80bf87855d434bf75c2bd564f249bf3962cda088` |
| `/tmp/variasynth-key-tracking-event-disassembly.txt` | `07dea983723074cc521a9867befadd6569cf397b065fded839e8864d3a46669b` |
| `/tmp/variasynth-key-tracking-start-fresh-disassembly.txt` | `04610f5685a640eaab4787ec52ed4f3056c48815dece9617b9abd10bebbe2fc9` |

Temporary paths identify the exact local evidence generated by this run;
generated reports and builds remain outside Git.

## Gate disposition

| Gate | Result |
| --- | --- |
| CC 14 mapping and invalid-input refusal | Pass |
| preparation, anchor, direction, and exact clamps | Pass |
| neutral/default and C4 identity | Pass — two byte-identical WAV fixtures |
| active and pending next-strike ownership | Pass |
| live CC 24/25 note-ratio preservation | Pass — current, pending, two pitches, repeated bypass/re-engagement |
| contour and bypass composition | Pass |
| Part, replacement, lifecycle, panic, and allocation regressions | Pass |
| immediate/staged composition | Pass |
| finite output, limiter, and step bounds | Pass |
| exact representation sizes | Pass |
| Release and ASan/UBSan | Pass — 16/16 each |
| paired render cost | Pass — maximum median ratio `1.004968579` |
| active/pending callback cost | Pass — maximum ratio `1.137067680` |
| fresh-note callback cost | Pass — maximum ratio `1.026876225` |
| USB and analog `BOOT_SRAM` capacity/placement | Pass, reproducible twice |
| resolved real-time path | Pass |
| direct internal-flash compatibility | Recorded non-gating 2,892-byte overflow |
| hardware behavior and listening | Not run; outside this slice |

## Accepted disposition

Accept source `12bb256` as the common output filter's next-strike key-tracking
relationship on the host/static surface. CC 14 is now part of current source;
its default and C4 anchor are exact, its note relationship survives every
accepted filter lifecycle, and it does not add sample-loop work or widen fixed
state.

This does not accept a generic modulation matrix, audible factory setting,
hardware behavior, or perceived range. Seed 1 retains installed source
`e34ebe0`, BIN `1261faa5…6222`, and CRC `0x95acd9c7`, QSPI-stored and
SRAM-executed. Seed 2 is unchanged. A later accumulated hardware checkpoint,
if separately justified, must begin from that retained state rather than
pretending this candidate is already installed.
