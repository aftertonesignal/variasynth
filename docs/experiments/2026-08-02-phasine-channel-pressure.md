# Phasine channel-pressure brightness — 2026-08-02

**Status:** host/static accepted at `4501734`; deliberately uninstalled

## Question

Can Variasynth add its first explicit live performance-modulation route—MIDI
Channel Pressure to Phasine brightness—without adding a generic matrix,
changing the three physical Machines, violating Phasine's alias ceiling, or
adding material eight-slot render/callback cost?

## Entry state

- Declaration entry base: `cb93335`; the frozen declaration was committed as
  `862156c` before implementation.
- Musical Engine source: `e34ebe0934affcd432ae338bc49c740484c625b8`.
- Release and separate ASan/UBSan suites: 16/16 at the accepted accumulated
  checkpoint.
- Seed 1 retains exact analog BIN
  `1261faa5b3007e7caed97b8fc08787f11b0963603b69e8a1628bcda836196222`,
  padded CRC `0x95acd9c7`, QSPI-stored and SRAM-executed.
- Seed 2 remains standalone Machine 2 Alpha and outside this slice.

This is host-first work. Neither Seed is inventoried, reset, sent MIDI, placed
in DFU, or written.

## Why this route

The four Machines already contain real envelope behavior: Modaline and
Stringline terminate from physical decay, Glassine gates a continuously
excited body, and Phasine carries a note envelope plus a decaying spectral
envelope. A common amplitude ADSR would erase those distinctions and contradict
D-030; it is rejected as the next step.

Three other useful routes remain later work:

- common filter key tracking must preserve each voice's note-relative cutoff
  when live CC 24/25 republishes the base coefficients;
- live Phasine pitch bend must move the fundamental, resonant partial, and
  dynamic alias ceiling coherently; and
- an internal LFO would add a new audio/control-rate state and pull the product
  toward slow sweeps before a direct performance source is proven.

Channel Pressure instead composes with an already accepted Structure-internal
destination. Phasine recomputes brightness each sample, clamps it to a
note-derived alias ceiling, and already smooths live CC 16 over five
milliseconds. Pressure can share that one target without another oscillator,
transcendental, filter state, or per-sample branch.

## Frozen musical contract

### Source and destination

- MIDI status `0xDn` is Channel Pressure. Channels 1–4 address Parts 1–4;
  other channels remain rejected at the platform boundary.
- Pressure is one unsigned Part performance source from 0 through 127. It is
  volatile, resets to zero, persists across Program/Machine selection while the
  application runs, and is not stored in the one-Layer Program.
- Only sounding or pending Phasine voices owned by that Part receive it.
  Modaline, Stringline, and Glassine remain bit-exact for both current and
  future notes.
- Phasine CC 31 is the bipolar pressure-to-brightness depth. Value 0 maps to
  `-0.75`, value 64 is exact zero, and value 127 maps to `+0.75` distortion
  units. The depth default is `+0.35`; zero pressure therefore preserves every
  reset render exactly while giving pressure a useful factory relationship.

The combined target is:

```text
base_offset     = live_CC16_peak - struck_peak
pressure_offset = pressure_depth * (channel_pressure / 127)
target_offset   = base_offset + pressure_offset
shaped          = clamp(spectral_envelope + smoothed(target_offset),
                        0, note_alias_ceiling)
```

Positive depth keeps a struck Phasine voice brighter as pressure rises;
negative depth damps it. The existing alias ceiling remains the final authority
at every sample, so pressure cannot expose an out-of-range warp.

### Time and ownership

- Pressure changes on a sounding Phasine voice use the existing five-
  millisecond brightness trajectory. No independent smoother may create a
  second, beating path to the same physical value.
- A Phasine note started while pressure is already held begins directly at the
  current combined target. It must not acquire an unintended five-millisecond
  attack.
- CC 16 and CC 31 changes update both the sounding donor and any matching
  pending Phasine start by Part. Cross-Part replacement may not leak either
  target between owners.
- Pressure never gates, releases, terminates, reallocates, retunes, restarts an
  envelope, or changes a physical Machine's prepared recurrence.
- AllNotesOff and note-off retain their existing lifecycle meanings. They do
  not reset the Part's pressure gesture; application reset does.

### Platform and diagnostics

- Add one fixed `MidiEventType::ChannelPressure`; preserve the one-SPSC event
  handoff and 40-total/16-high-cost callback bounds.
- Channel Pressure and live Phasine CC 31 are conservatively high-cost because
  either can visit the fixed eight-slot pool. No Structure-dependent callback
  classifier is allowed.
- Event-mask bit 32 identifies pressure for boundary/output-step attribution.
  CC 120 counts recognized CC and pressure modulation events; CC 123/124 remain
  the most recent actual CC controller/value and are not overwritten by
  pressure.
- A host sender must expose one explicit bounded Channel Pressure command and
  self-test its status, Part, value, and rejection paths before any future
  hardware use.

## Implementation boundary

Allowed source changes are limited to:

- Phasine raw depth, prepared initial target, and existing brightness target;
- Part-owned volatile pressure state;
- VoiceSlot current/pending Phasine target propagation;
- engine and USB/analog MIDI dispatch;
- conservative callback classification and event attribution;
- host sender, benchmarks, tests, and current architecture/control docs.

No generic modulation matrix, Expression, LFO, new amplitude envelope, new
effect, new controller for another Machine, persistence schema, protocol bulk
transfer, allocator change, storage layout experiment, or Seed role is in
scope.

## Predicted invariants and gates

### Functional and lifecycle

- Every existing reset/default render remains byte-identical at zero pressure.
- Pressure 0 and CC 31 value 64 are exact neutral paths.
- At nonzero depth, active Phasine pressure diverges audibly from a control;
  returning pressure to zero converges smoothly to the unpressured trajectory.
- Pressure held before note-on affects the first rendered Phasine sample and
  the same is true for a pending start after its 48-sample donor fade.
- CC 16 base brightness, CC 31 depth, pressure, common level/pan/filter, filter
  contour, release, Part panic, and replacement remain deterministic under
  immediate and callback-ordered paths.
- All non-Phasine Structures remain bit-exact under the same pressure stream.

### Numeric and audio

- Every depth/pressure/CC 16/note/velocity extreme remains finite.
- The final shaped brightness stays in `[0, note_alias_ceiling]` for every
  sample; no pressure path weakens the existing ceiling.
- Representative and adversarial pressure steps add no output or render-
  boundary step above 0.10 and no discontinuity beyond the unchanged control.
- No denormal, division, transcendental, allocation, I/O, lock, or unbounded
  work is added to the sample loop.

### Cost and storage

- Stable zero-pressure and moving-pressure eight-Phasine medians are each at
  most 1.03 times their paired entry row.
- The channel-pressure callback applies at most 16 high-cost events, visits at
  most eight slots per event, and preserves one final Part publication for a
  same-boundary CC 16/31 group.
- `EngineStorage` remains exactly 36 KiB. `Engine` remains within its declared
  ceiling, and every fixed representation remains trivially copyable.
- Release and separate ASan/UBSan suites pass; default and existing trajectory
  identities remain exact.
- QSPI-stored/SRAM-executed USB and analog feature-capacity builds pass
  placement and resolved render-path review. Direct internal-flash compatibility
  is recorded but remains non-gating under D-036.

The moving-pressure denominator is the candidate's unchanged moving-CC-16
row. Entry has no pressure API, while CC 16 already drives the exact same
five-millisecond brightness state; both controller calls remain outside the
timed render interval. The stable denominator is the exact declaration-base
Phasine eight-voice row. This distinguishes target-source dispatch from the
sample loop without inventing a pressure implementation in the entry tree.

## Stop and disposition

Reject or revise locally on default-output drift, effect on a physical Machine,
pending/cross-Part ownership leak, alias-ceiling violation, step above 0.10,
non-finite state, lifecycle change, callback-bound violation, render ratio above
1.03, storage-ceiling failure, or feature-capacity build/placement failure.

Passing accepts one direct Phasine performance-modulation route on the
host/static surface. It does not select a generic modulation architecture,
accept aftertouch hardware behavior, reopen the accumulated Seed checkpoint,
or authorize another feature in the same commit.

## Implementation

Source `4501734` implements the frozen route without a generic modulation
matrix:

- each Part stores one volatile seven-bit Channel Pressure value beside a
  compact 14-bit future-strike pitch-bend value;
- `PhasineParameters` stores the bipolar depth and CC 31 maps exactly through
  `-0.75`, zero, and `+0.75` at values 0, 64, and 127;
- the current and pending Phasine targets compose programmed CC 16 brightness
  with pressure before entering the one existing five-millisecond smoother;
- a fresh or newly committed pending Phasine starts directly at the held
  target, while the final shaped value remains clamped by the prepared
  note-specific alias ceiling;
- USB and analog paths decode MIDI status `0xDn`; analog mode retains the one
  SPSC queue, 40-total/16-high-cost callback bounds, and fixed eight-slot
  visit; and
- `midi_probe --channel-pressure PART VALUE` emits the correct two-byte MIDI
  message and rejects Part 0, Part 5, value 128, invalid channels, invalid
  values, and a null encoder destination.

Two implementation corrections were made before acceptance.

First, the initial straightforward representation duplicated enough prepared
and voice state to make `Engine` 20,568 bytes, 200 bytes above its declared
20,368-byte ceiling. The gate was not widened. Pitch bend was stored in its
original 14-bit MIDI representation and converted only at the already-
expensive note-start boundary; pressure stayed as one seven-bit Part value;
and the pending start retained only one combined Phasine offset. The final
representation is smaller than the ceiling.

Second, source review found that conditioning pressure lookup on the Part's
currently selected Structure detached pressure from a still-ringing Phasine
voice after CC 119 selected a future physical Machine. The condition was
removed: the resident typed Phasine payload supplies the relationship, and the
fixed slot visit filters on the actual current or pending voice type and Part.
An exact regression now covers this future-selection case. Program selection
still affects future notes only.

## Evidence

### Functional, lifecycle, and numerical coverage

Release and separate ASan/UBSan suites pass 16/16. The new regressions cover:

- the default `+0.35` depth, both endpoints, exact-neutral CC 31, invalid input,
  and finite parameter extremes;
- live pressure movement and smooth return through the existing trajectory,
  with no added render/output step fault above 0.10;
- held pressure on the first sample of fresh and pending Phasine starts;
- current and pending Part ownership, cross-Part donor isolation, and ordered
  immediate/staged CC 16 + CC 31 + pressure composition;
- pressure persistence across Machine selection, NoteOff, and AllNotesOff,
  with exact reset to zero on `Engine::Init`; and
- bit-exact current and future Modaline, Stringline, and Glassine output under
  the same pressure stream.

The final engine test reports `Engine=20360` bytes. The seam test reports:

| Representation | Final size |
| --- | ---: |
| `Program` | 176 bytes |
| `PreparedVoiceStart` | 496 bytes |
| `VoiceSlot` | 1,400 bytes |
| Eight `VoiceSlot`s | 11,200 bytes |
| `Engine` | 20,360 bytes |
| `EngineStorage` | 36,864 bytes, alignment 32 |

Every fixed representation remains within its declared ceiling and the
Program/prepared snapshots remain trivially copyable.

### Deterministic render identity

The declaration-base and final-candidate `render_demo` files are byte-for-byte
identical:

| Artifact | SHA-256 |
| --- | --- |
| `/tmp/variasynth-pressure-entry-20260802.wav` | `f6a4e69640938f3d7f691e1fd1b1e05cb493a0c06cb132fed17bf712c5ee40df` |
| `/tmp/variasynth-pressure-candidate-final-20260802.wav` | `f6a4e69640938f3d7f691e1fd1b1e05cb493a0c06cb132fed17bf712c5ee40df` |

This establishes the required zero-pressure default identity. The candidate
render remained finite, peaked at `0.346446`, and preserved the entry counts:
20 note-ons, seven steals, zero compatible retargets, and seven incompatible
replacements.

### Host cost

Seven alternating-order entry/candidate pairs produced these stable eight-
Phasine ratios:

| Pair | Candidate ns/frame | Entry ns/frame | Ratio |
| ---: | ---: | ---: | ---: |
| 1 | 36.052 | 36.133 | 0.997758 |
| 2 | 36.078 | 35.965 | 1.003142 |
| 3 | 35.964 | 35.977 | 0.999639 |
| 4 | 36.174 | 36.010 | 1.004554 |
| 5 | 36.190 | 35.924 | 1.007405 |
| 6 | 36.158 | 36.123 | 1.000969 |
| 7 | 36.014 | 36.180 | 0.995412 |

The median paired ratio is `1.000969`; the individual range is
`0.995412..1.007405`. The final candidate's full benchmark measured moving
Channel Pressure at `35.906 ns/frame` and the unchanged moving-CC-16 row at
`35.740 ns/frame`, ratio `1.004645`. Both declared ratios pass the `1.03`
limit.

The final callback benchmark's live-pressure row covered four high-cost events
across 256 engines per trial and seven trials:

```text
live pressure Phasine event p50 50.293 ns (44.434..59.734)
                      render p50 1767.902 ns (1735.188..1898.926)
                      checksum -37261.004433
```

The row retained eight active voices, finite samples, and the fixed event and
high-cost counts. It is host causality evidence, not a substitute for Seed
telemetry.

### Firmware capacity and resolved render path

Both accepted-placement feature-capacity builds pass the static layout
verifier. Neither was packaged or installed.

| Backend | Bytes | BIN SHA-256 | ELF SHA-256 | Normalized map SHA-256 | Padded CRC |
| --- | ---: | --- | --- | --- | --- |
| USB `BOOT_SRAM` | 134,100 | `6d6e06af4d09fb561baef42197a32d990501dd1efdd91862a6ecdcc0dea5191d` | `7df015023a3aea6c5c69686365d3e5f19abf0c2d249eddd19e95b420f5c3da7a` | `d6f7f0f0e011ed15f8b082c8673a412bcbdcb91e1f48541e24cb097855d6b7bb` | `0x30f3fe8d` |
| Analog `BOOT_SRAM` | 147,588 | `db655ddc95ac81e596595beec4b27c55735e185c2fd9867df15d71e074c8d519` | `9fa78a1e6eac52bef1f539e90f2e82879f47d7244dab57f0f4ad324d126588e5` | `07856e208aee073e4583825475a0a41ca42755d0bc8fbe703566afed457b905c` | `0x7c80023e` |

Both CRCs cover 196,608 padded bytes. USB DTCM is 72,660 bytes; analog DTCM is
72,948 bytes, with the existing 16 KiB DMA region and 12-byte backup region.

The final analog ELF resolves `AudioCallback` at `0x24007ac8`, size `0x305e`.
Its only calls are the existing `memset`, `Engine::RefreshDiagnostics`,
`ApplyPendingMidiEvents`, and `VoiceSlot::StartFresh` sites. The new pressure
route adds no call, division, transcendental, allocation, I/O, lock, or branch
to the per-sample Phasine loop. Event application remains a bounded fixed-slot
visit. Existing note/control preparation transcendentals remain outside the
sample loop.

The direct internal-flash compatibility target used 132,892 of 131,072 bytes
and failed its link by 1,820 bytes. Under D-036 this records loss of the small
compatibility surface; it is not a failure of the QSPI-stored, SRAM-executed
product placement and did not trigger feature removal or another layout study.

## Gate disposition

| Gate | Result |
| --- | --- |
| Zero-pressure/default identity | Pass — byte-identical WAV |
| CC 31 mapping and exact neutral | Pass |
| Active/fresh/pending pressure behavior | Pass |
| Part and replacement ownership | Pass |
| Future Machine-selection continuity | Pass after local correction |
| Physical-Machine isolation | Pass — bit-exact current and future output |
| Alias ceiling, finite extremes, step bound | Pass |
| Analog ordering and 40/16 event bounds | Pass |
| Diagnostics and two-byte host sender | Pass |
| Stable eight-Phasine cost | Pass — median ratio `1.000969` |
| Moving-pressure cost | Pass — ratio `1.004645` |
| Fixed storage and representation ceilings | Pass |
| Release and ASan/UBSan | Pass — 16/16 each |
| USB and analog `BOOT_SRAM` capacity/placement | Pass |
| Resolved render-path review | Pass |
| Direct internal-flash compatibility | Recorded non-gating overflow |
| Hardware behavior/listening | Not run; outside the declared slice |

## Disposition

Accept source `4501734` as Variasynth's first fixed direct performance-
modulation route on the host/static surface. It proves one Part-owned source,
one typed Phasine destination, coherent smoothing, bounded callback dispatch,
and fixed storage without selecting a general matrix or Expression model.

The accepted accumulated image on Seed 1 is unchanged: BIN
`1261faa5b3007e7caed97b8fc08787f11b0963603b69e8a1628bcda836196222`,
CRC `0x95acd9c7`, QSPI-stored and SRAM-executed. Seed 2 is unchanged. Neither
board was inventoried, reset, sent MIDI, placed in DFU, written, captured, or
heard during this slice. The feature is deliberately uninstalled and carries
no hardware or listener claim.
