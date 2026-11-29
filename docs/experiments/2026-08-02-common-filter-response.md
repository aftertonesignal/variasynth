# Common output-filter response — 2026-08-02

**Status:** accepted on the host/static surface at `0a5a57d`; deliberately
uninstalled; no hardware action

## Question

Can Variasynth turn the common state-variable output filter's already computed
low-, band-, and high-pass signals into one per-strike response axis without
changing the accepted low-pass default, live cutoff/resonance behavior, key
tracking, velocity contour, bypass, fixed representation sizes, or eight-slot
real-time budget?

## Entry state and boundary

- Entry source: `86a5102101fa07f528707b4e6a863f43c125d016` on
  `main`, clean and synchronized with `origin/main`.
- Current Engine implementation: `12bb256`.
- Release and separate ASan/UBSan suites: 16/16.
- `OutputFilterProgram` 20 bytes; `Program` 176;
  `PreparedVoiceStart` 496; `StereoOutputFilter` 112; host `VoiceSlot` 1,400;
  host `Engine` 20,360; `EngineStorage` 36,864 aligned to 32. The later Arm
  ABI correction is recorded below.
- Current uninstalled feature-capacity builds: USB 135,164 bytes, BIN
  `d3bb816e649e00ab6859cce8ae5618babdf7231651352749ecfda7f1cd168e3f`,
  CRC `0xdcc50abf`; analog 149,012 bytes, BIN
  `e6872263148a56998ae328b60d0798b93a10b17fdeefc9399adc29f7c59e6e89`,
  CRC `0xabedfa08`.
- Seed 1 retains accepted source `e34ebe0`, BIN
  `1261faa5b3007e7caed97b8fc08787f11b0963603b69e8a1628bcda836196222`,
  CRC `0x95acd9c7`, QSPI-stored and SRAM-executed. Seed 2 remains the
  standalone alpha recorded in `HANDOFF.md`.

This is one host-first common synthesis-Block slice. Neither Seed is
inventoried, reset, sent MIDI, placed in DFU, written, captured, or heard. It
does not add another filter, common amplitude envelope, effect, LFO, generic
matrix, Expression, persistence format, Program Change, zone system, or Seed
role.

## Audit result and musical purpose

The accepted linear trapezoidal state-variable recurrence already computes the
band state `v1` and low state `v2` for each channel. Its matching high-pass
signal is one bounded algebraic output:

```text
low  = v2
band = v1
high = input - damping * band - low
```

No second filter, state, feedback path, coefficient set, division, or
transcendental is required. All three responses share the same accepted poles,
cutoff trajectory, resonance, contour, key tracking, integrator state, and
finite-domain proof.

The musical surface is one continuous **Filter response** axis from low-pass
through band-pass to high-pass. It is deliberately next-strike state. A
sequenced Part can give each excitation a different spectral window, while an
already ringing body retains the response with which it was struck. This fits
the melody-machine thesis better than adding a continuously swept generic
filter-mode control or a common amplitude ADSR.

## Frozen control and response contract

CC 15 is provisional. It is unused by the current Variasynth map and remains
outside the channel-16 diagnostic controller range.

| CC | Range | Reset/default | Sounding-voice policy |
| ---: | --- | --- | --- |
| 15 | value 0 = low-pass, 64 = band-pass, 127 = high-pass; intermediate values morph linearly | 0 / exact low-pass | next strike |

Program state stores a controller-independent signed Q1.7 response coordinate
`r_q7` in `[-127, +127]`. The piecewise MIDI conversion reaches exact low,
band, and high values:

```text
value < 64: r_q7 = -127 * (64 - value) / 64
otherwise:  r_q7 = +127 * (value - 64) / 63
r = r_q7 / 127
```

The per-channel output is:

```text
r = -1: response = low                         // exact default path
-1 < r < 0: response = lerp(low, band, r + 1)
r = 0: response = band
0 < r < 1: response = lerp(band, high, r)
r = +1: response = high
```

The interpolation weights are nonnegative and sum to one. No hidden gain
compensation is added. Consequently the magnitude of an intermediate response
cannot exceed the larger adjacent component magnitude at that frequency. The
entry audit over cutoff 40 Hz–18 kHz and damping `sqrt(2)`–`0.5` found the
existing low/high maximum approximately `2.0656`, the raw band maximum `2.0`,
and no linear morph above the low/high endpoint. At reset resonance, low and
high peak at unity and band at `1/sqrt(2)`. These are mathematical/numerical
design facts, not a perceptual loudness acceptance; eight-voice output and later
listening remain separate gates.

Pure low-pass must execute the existing `v2` return bit for bit. Pure band-pass
returns `v1`. Pure high-pass evaluates the equation above without changing
state. Intermediate morph performs only bounded multiply/add work after the
unchanged recurrence. Bypass remains the existing dry/wet trajectory around
the selected response.

## Ownership, smoothing, and lifecycle

1. Raw response belongs once to common `OutputFilterProgram` state and has the
   same meaning for all four Machines.
2. CC 15 is next-strike state. It mutates only the raw Part Program and is not a
   live publication. No smoother is required because no sounding or already
   pending voice changes response.
3. Every fresh or pending start captures one signed response coordinate. The
   physical filter retains it until that voice ends or is replaced.
4. A later CC 15 cannot alter a current response, a pending recipient, donor
   fade, filter state, contour state, or output sample.
5. Live CC 24/25 continue to publish one common prepared base target for
   neutral key tracking and per-note targets only where CC 14 already requires
   them. Response is separate from that target, so it cannot widen the current
   one-target callback path or disappear on live publication.
6. CC 14 key tracking and CC 26/27 contour continue to affect cutoff only. The
   captured response selects the output of the same tracked and contoured
   filter state.
7. A note begun in exact bypass retains its response. Later CC 24 engagement
   reveals that response without retro-triggering a contour. Returning to
   bypass clears integrator and contour state under the accepted contract but
   retains response until the voice ends.
8. Same-Part and cross-Part replacement retain the 48-sample exact-zero
   boundary. The recipient cannot render or inherit the donor's response before
   commit.
9. NoteOff, CC 123, natural decay, gated release, allocation, level, pan,
   Phasine pressure, stereo motion, and final output safety keep their accepted
   meanings.

The parameter is audible but not live. Its smoothing decision is therefore
explicitly **none**: response changes are captured only at the already bounded
note/replacement boundary. A future live response gesture would be a different
contract requiring coherent smoothing and new cost evidence.

## Compact representation and real-time boundary

The layout audit found exactly one usable byte at every ownership layer:

- `OutputFilterProgram` has one tail byte after tracking and bypass;
- `PreparedVoiceStart` has three tail bytes after its validity flag; and
- `StereoOutputFilter` has two tail bytes after its physical activity flags.

Store one signed Q1.7 coordinate in each of those existing gaps. Add explicit
size assertions and reject `-128`. Do not pack fields into float bits, depend on
object padding as data, widen a public object, move mutable response into Part
state, or recompute it from the MIDI byte during rendering.

Stable exact bypass still skips the entire filter. Stable engaged low-pass adds
at most the fixed response check and returns the existing low value exactly.
Band, high, and intermediate responses reuse `v1`/`v2`; only the selected
post-recurrence algebra is new. There is no new loop, state update, division,
transcendental, allocation, I/O, lock, exception, logging, backend call, or
coefficient preparation in the sample path.

CC 15 is a recognized cheap next-strike controller. CC 24/25 remain high-cost,
and note-on is already high-cost. The analog callback retains 40 total and 16
high-cost events, ordered staging, and at most one final publication per dirty
Part.

## Functional, numerical, and lifecycle gates

The candidate stops before firmware if any gate fails:

1. **Mapping and validation:** CC 15 values 0, 64, and 127 map exactly to
   `-127`, `0`, and `+127`. Every MIDI value is monotonic. Invalid Part/value,
   `-128`, invalid filter configuration, or null output fails closed without
   changing state or output.
2. **Exact default identity:** reset/default whole-engine render, the existing
   control trajectory, scalar/block parity, and stable engaged low-pass output
   remain bit-identical to entry. Stable bypass remains bit-exact dry.
3. **Independent transfer reference:** binary32 low, band, high, and at least
   seven intermediate coordinates agree with an independently derived double
   state-space reference within `2e-5` over cutoff, damping, frequency, and
   both channels.
4. **Spectral direction:** low passes DC and rejects high frequency; band
   rejects DC/high frequency and peaks around the prewarped cutoff; high rejects
   DC and approaches unity at Nyquist. Intermediate responses move in the
   declared order without reversing endpoints.
5. **Gain bound:** a dense double sweep across the full cutoff/resonance domain
   records no component or morph magnitude above `2.08`; binary32 agrees within
   the reference tolerance. This is a filter-transfer gate, not a claim about
   complete-voice peak level.
6. **Next-strike policy:** CC 15 leaves active and pending voices bit-identical;
   a later note captures the new response on its first filtered sample.
7. **Part and Machine ownership:** every Machine captures the common response;
   another Part is exact-isolated; future Machine selection cannot detach the
   response from a current voice.
8. **Live-base composition:** cutoff, resonance, bypass, and re-engagement
   preserve each current/pending response and the accepted CC 14 ratio. The
   neutral one-target publication path remains unchanged.
9. **Contour composition:** positive, negative, completed, cancelled, and
   clamped contours drive the same response without changing endpoint,
   duration, response ownership, or key ratio.
10. **Replacement and lifecycle:** same-Part/cross-Part pending replacement,
    cancellation, NoteOff, panic, natural termination, gated release, and
    allocation retain their exact accepted outcomes with different donor and
    recipient responses.
11. **Immediate/staged parity:** ordered CC 14/15/24/25/26/27 streams leave
    identical Programs, pending snapshots, physical state, and rendered output.
12. **Diagnostics:** CC 15 is recognized, counted, and retained as the latest
    controller/value but remains cheap and creates no dirty publication.
13. **Finite/deterministic output:** endpoint/intermediate responses, cutoff and
    resonance extremes, contours, tracking, rapid live-base motion, bypass,
    and at least 30 seconds of recurrence produce deterministic finite normal
    state, no full-scale sample, and no new step-fault crossing above `0.10`.
14. **Eight-voice level:** all four Machines at low, two intermediate, band,
    and high responses—at reset and maximum resonance—reach eight selected
    voices, remain finite, record limiter engagement, and cleanly return to
    zero. Do not change Structure calibration from this host-only comparison.
15. **Representation:** `OutputFilterProgram` (20), `Program` (176),
    `PreparedVoiceStart` (496), `StereoOutputFilter` (112), host `VoiceSlot`
    (1,400), eight host slots (11,200), host `Engine` (20,360), and
    `EngineStorage` (36,864 aligned 32) remain exact and the publication
    snapshots remain trivially copyable. The Arm entry/candidate identity is
    measured separately rather than inferred from the host ABI.

Release and separate ASan/UBSan suites must pass in full. A discovered defect
gets its own exact regression; it is not explained away by a broad fixture.

## Cost, callback, tooling, and build gates

- At least seven alternating entry/candidate pairs compare stable engaged
  default low-pass. Its median ratio is at most `1.03`.
- Stable band, high, and both half-morph eight-voice rows are each at most
  `1.25` times the matched candidate low-pass row. Moving CC 24, moving CC 25,
  and positive/negative contour rows at non-low responses use the same `1.25`
  limit.
- A full 40-event CC 15 callback batch remains cheap, produces no dirty Part,
  retains eight active slots, and is at most `1.25` times a matched CC 14 batch.
- Fresh-note low/band/high callback medians for every Machine are each at most
  `1.15` times matched entry. An all-pending response fixture proves eight
  current plus eight distinct pending coordinates without early recipient DSP.
- Extend the output-filter unit reference, engine/control decoding, voice and
  pending ownership, deterministic trajectory, full-polyphony level,
  render-cost, and callback tools. Do not use an unrelated broad soak as the
  response fixture.
- Both QSPI-stored, SRAM-executed USB and analog feature-capacity builds pass
  placement and reproduce twice. Resolved callback/render review must show only
  the declared fixed response algebra; no preparation call may enter the
  sample loop.
- Direct internal-flash compatibility is recorded but remains non-gating under
  D-036. No gate may be weakened to recover it.

Host timing establishes causality, not Seed deadline acceptance. A later
hardware checkpoint, if separately justified, must still require analog CC 100
and CC 103 at or below 70%, no CC 106 increment, bounded CC 107, exact image
attestation, finite transport, eight-voice level evidence, and listener review
of the response range.

## Provenance and stop rule

The accepted public Zavalishin and Simper references in `docs/provenance.md`
remain relevant only to the existing linear state-variable mathematics. This
slice derives the high output algebraically from Variasynth's accepted
recurrence and independently specifies the morph law, controller, ownership,
compact representation, tests, and presentation. No new external source, code,
table, preset, manual, panel, competitor mapping, or restricted material is
approved or needed.

Reject or revise locally on default drift, non-monotonic mapping, response or
Part leakage, live-base/key/contour/bypass regression, non-finite state,
transfer-bound or step failure, representation growth, callback-bound or timing
failure, feature-capacity placement failure, or an unexpected render-reachable
operation.

Passing accepts one common next-strike output-filter response on the
host/static surface. It does not accept hardware behavior, settle perceptual
level or factory settings by ear, create a generic modulation system, authorize
another parameter in the same implementation commit, or change either Seed.

## Implementation identity

- Accepted implementation source:
  `0a5a57d740c20ed70f7fe6d2691940d439eeab5d`.
- Frozen declaration: `826dee1`; its engine code is identical to accepted
  key-tracking source `12bb256` because it changes documentation only.
- Declared entry checkout: `86a5102`, clean and synchronized before the
  declaration commit.
- Build profiles: repository Release host build, separate Debug ASan/UBSan,
  and pinned Arm GNU Toolchain 15.2.Rel1.
- Hardware: neither Seed was inventoried, reset, sent MIDI, placed in DFU,
  written, captured, or heard.

The implementation stores one signed response coordinate in existing tail
padding at all three ownership layers. `OutputFilterProgram` owns the future
Part value, `PreparedVoiceStart` captures it for a fresh or pending note, and
`StereoOutputFilter` retains it as physical-voice state. The accepted low-pass
recurrence is unchanged. Its already computed band and low values are selected
directly, and high-pass is the declared algebraic balance after the same state
update. CC 15 stages no live publication.

## Discovered ABI correction and guard responses

The first Arm compile correctly rejected the declaration's unqualified
`VoiceSlot == 1,400` assertion: the same class occupies 1,400 bytes under the
host ABI and 1,384 bytes under Arm EABI in both entry and candidate.
Independent compilation of the entry and candidate headers confirmed 1,384
bytes for both. The final
source therefore asserts the two ABI-specific identities explicitly. This is
an evidence correction, not accepted growth: the response field occupies
existing padding on both targets, and the candidate does not add one byte to
either physical voice.

After that correction, the first complete image was deliberately built under
`/private/tmp`. The repository placement guard refused to measure it because
it was outside the project build tree. No hash or capacity result from that
refused build was accepted. Four subsequent clean builds used distinct ignored
directories under `build/`, and every layout guard passed before their
identities were recorded.

The callback comparison also received one measurement-only correction. The
entry benchmark's 32-event queue was too small to be a matched harness for the
candidate's declared 40-event CC batch. The temporary detached entry worktree
changed only that benchmark capacity to 64, retained entry engine source
exactly, rebuilt the tool, and then ran seven alternating entry/candidate
pairs. No measured pair was discarded.

## Observed host results

### Functional, numerical, ownership, and representation gates

Release and separate Debug ASan/UBSan suites pass 16/16. The regressions cover
all 128 controller values, exact low/band/high anchors, rejection of reserved
`-128`, direct and staged control parity, all four Machines, current/pending
response observability, donor/recipient separation, live cutoff and bypass
composition, finite adversarial Programs, and scalar/physical-voice parity at
endpoint and intermediate responses.

The independent double state-space reference swept both channels across three
cutoffs, both resonance endpoints, low/band/high, and six intermediate
coordinates. Maximum binary32 error was `0.000001929`, below `0.00002`. A dense
double transfer sweep over every signed response coordinate, three cutoff
anchors spanning 40 Hz through 18 kHz, and damping `sqrt(2)` through `0.5`
found maximum magnitude
`2.065591004`, below `2.08`. Low passes DC exactly, band rejects DC and reaches
`1/sqrt(2)` at reset-resonance cutoff, and high rejects DC and approaches unity
at the top of band.

Default and existing live-filter behavior remain byte-for-byte entry-identical:

| Fixture | Entry SHA-256 | Candidate SHA-256 |
| --- | --- | --- |
| 240,000-frame `render_demo` | `f6a4e69640938f3d7f691e1fd1b1e05cb493a0c06cb132fed17bf712c5ee40df` | `f6a4e69640938f3d7f691e1fd1b1e05cb493a0c06cb132fed17bf712c5ee40df` |
| 153,600-frame control trajectory | `dadfb522ecf368066f9d8633bfd618b87b902c92eaaf69d8bc144a97065d7a4a` | `dadfb522ecf368066f9d8633bfd618b87b902c92eaaf69d8bc144a97065d7a4a` |

The second fixture includes engaged and moving low-pass CC 24/25 behavior, so
the identity covers more than reset bypass. Active CC 15 automation changed
zero sample bits because response is next-strike state. Two separately rendered
band-pass fixtures were bit-identical, while low/band and band/high were each
distinct. The response trajectory peak was `0.143006`, maximum event-boundary
delta `0.0029935`, and threshold crossings above `0.10` were zero.

Forty response/resonance full-polyphony rows cover all four Machines at CC 15
values 0, 32, 64, 96, and 127 with reset and maximum resonance. Every row
reached eight selected voices, remained finite, produced no sample above
`0.92`, and returned to zero. Maximum response-matrix peak was `0.412293106`.
These measurements do not settle perceptual response loudness or alter any
Structure calibration.

Every compact representation gate holds:

| Representation | Host | Arm |
| --- | ---: | ---: |
| `OutputFilterProgram` | 20 bytes | 20 bytes |
| `Program` | 176 bytes | 176 bytes |
| `PreparedVoiceStart` | 496 bytes | 496 bytes |
| `StereoOutputFilter` | 112 bytes | 112 bytes |
| `VoiceSlot` | 1,400 bytes | 1,384 bytes |
| eight `VoiceSlot`s | 11,200 bytes | 11,072 bytes |
| `Engine` | 20,360 bytes | unchanged in the accepted images |
| `EngineStorage` | 36,864 bytes, alignment 32 | 36,864 bytes, alignment 32 |

The Program and prepared snapshots remain trivially copyable. CC 15 decodes
through the shared product-controller predicate, remains cheap, changes no
dirty-Part mask, and is retained by the existing backend parameter diagnostics.

### Paired render cost

Seven alternating-order entry/candidate process-CPU benchmark pairs were run;
none was discarded. Default low compares candidate with entry. The other rows
compare each candidate response workload with the matched candidate low-pass
control, as declared.

| Candidate / matched control | Median ratio | Individual range | Limit |
| --- | ---: | ---: | ---: |
| default low / entry low | `1.005899210` | `0.997862318..1.020642797` | `1.03` |
| band / low | `1.011311886` | `0.979625392..1.015701646` | `1.25` |
| high / low | `1.013102208` | `0.981216566..1.027017063` | `1.25` |
| negative-half / low | `1.015152427` | `0.999416569..1.026403398` | `1.25` |
| positive-half / low | `1.027239453` | `1.011127329..1.074876116` | `1.25` |
| band response + moving CC 24 / low CC 24 | `1.014238782` | `0.999252023..1.039551525` | `1.25` |
| high response + moving CC 25 / low CC 25 | `1.025125320` | `0.996753781..1.038292924` | `1.25` |
| negative contour/response / low contour | `1.045291394` | `1.014600506..1.055668194` | `1.25` |
| positive contour/response / low contour | `1.053426702` | `1.028262286..1.062980724` | `1.25` |

The worst median is `1.053426702`. This is fixed response-selection work after
the unchanged recurrence, not another filter or state evolution.

### Callback cost and pending ownership

Each full callback benchmark execution uses 256 independent engines, two
warmups, and seven measured trials per row. Seven alternating whole-execution
pairs used the capacity-matched temporary entry harness described above.

| Candidate / matched control | Median ratio | Individual range | Limit |
| --- | ---: | ---: | ---: |
| 40 cheap CC 15 / 40 cheap CC 14 | `0.992659919` | `0.976134863..1.025786669` | `1.25` |
| fresh low Modaline / entry | `0.995461877` | `0.985836382..1.018231550` | `1.15` |
| fresh band Modaline / entry | `1.000114360` | `0.989109480..1.014806368` | `1.15` |
| fresh high Modaline / entry | `0.995811563` | `0.977315853..1.014574303` | `1.15` |
| fresh low Phasine / entry | `0.987407144` | `0.960893327..1.007086825` | `1.15` |
| fresh band Phasine / entry | `0.979233467` | `0.929494904..1.027342231` | `1.15` |
| fresh high Phasine / entry | `0.983185670` | `0.965989829..1.018416452` | `1.15` |
| fresh low Stringline / entry | `1.004776294` | `0.954064413..1.070664362` | `1.15` |
| fresh band Stringline / entry | `1.004760436` | `0.968742224..1.035251304` | `1.15` |
| fresh high Stringline / entry | `1.011435183` | `0.960451407..1.061341400` | `1.15` |
| fresh low Glassine / entry | `1.000112696` | `0.965939798..1.010032229` | `1.15` |
| fresh band Glassine / entry | `1.000225751` | `0.972824376..1.012719482` | `1.15` |
| fresh high Glassine / entry | `0.991091933` | `0.964040333..1.004012011` | `1.15` |

One earlier isolated whole-tool report put CC 15/CC 14 at `1.743` while its
individual CC 15 trials ranged from `179.035` to `378.418 ns`; it was not used
as the acceptance result. Rather than discard that report silently, the run
expanded to the seven non-discarded alternating matched pairs above. Their CC
15/CC 14 maximum ratio is `1.025786669`, consistent with the resolved
equal-cost linear controller mappings.

The all-pending fixture fills eight low-pass Modaline donors, then queues eight
Glassine recipients with eight distinct response coordinates. Before commit,
each snapshot reports the recipient coordinate separately from the donor's
rendering low-pass coordinate. After the exact 48-sample boundary, selected and
rendering coordinates agree for all eight recipients. The fixture applies 16
ordered events, exactly eight high-cost note-ons, no dirty publication, finite
output, and no early recipient DSP.

## Firmware capacity and resolved render path

Two clean builds reproduce both accepted-placement feature-capacity images.
Neither image was bundled or installed.

| Backend | Bytes | BIN SHA-256 | ELF SHA-256 | Normalized map SHA-256 | Padded CRC |
| --- | ---: | --- | --- | --- | --- |
| USB `BOOT_SRAM` | 135,588 | `1df8ff892f8c5104b7f8ab0ca3f70994d4c3a4ab46c3b5cfb051fc41443b1a72` | `0e23efef51b9bcc9545f319c1f99c6db31cea8c201d6da9b4fc49022aca100aa` | `e1ddd262907d22ae76efbfcc0161a050791db615588c12fd1698a5ac8be93900` | `0xcdbc4a78` |
| analog `BOOT_SRAM` | 149,228 | `62d00fb6784913a9fbb5b81e495d765c62c798aef1506d95ec848e0417b3252f` | `9dfcc7583fd40d0e4dddf11d0e65ba26189928bb7dbe18da2904feed3287b749` | `0e0fb1224ef3a08f3ca2175e0245f589c9d34ca2684db9e0ddf68d2e3b2ec039` | `0xa1489a5e` |

Both CRCs cover 196,608 padded bytes. USB DTCM is 72,660 bytes. Analog DTCM
is 72,948 bytes with the existing 16 KiB DMA region and 12-byte backup region.
The legacy direct compatibility target uses 134,380 of 131,072 FLASH bytes and
fails by 3,308 bytes, recorded as non-gating under D-036.

The entry analog image resolves `AudioCallback` at `0x24007fa8`, size `0x3052`;
the candidate resolves it at `0x24007fb4`, size `0x3120`. Both contain exactly
22 existing `vdiv` instructions and the same four call targets: bounded
`ApplyPendingMidiEvents`, `memset`, `Engine::RefreshDiagnostics`, and
`VoiceSlot::StartFresh`. `StartFresh` grows from `0x894` to `0x8b2` bytes to
capture/start the response. No preparation call, new division,
transcendental, allocation, I/O, lock, logging, backend call, or unbounded loop
enters the resolved callback/render region.

## Evidence artifacts

| Artifact | SHA-256 |
| --- | --- |
| `/tmp/variasynth-filter-response-release-final-20260802.txt` | `1aa42624ddc59a1bc364928415557c900b6056bb1427ae1ecf974a5218efa43d` |
| `/tmp/variasynth-filter-response-sanitize-20260802.txt` | `ab96454915b7c89d47a2e66ab75a16dd85d7d0aac12c83bf62a5f286c3e9167f` |
| `/tmp/variasynth-filter-response-output-filter-20260802.txt` | `dd62cb40c2947db9d873e6049baa6ea6fd843d20ed66168a9d36d12b1771e9d6` |
| `/tmp/variasynth-filter-response-trajectory-self-test-20260802.txt` | `c7c4c731cb5270c12c234a4692be2304a7146ac9614e4fa989e8d399b31d959b` |
| `/tmp/variasynth-filter-response-level-20260802.txt` | `5a091bc5a5942e2b4a159677ad163182855239c8ac060c62d7040a46fa4f4e7c` |
| `/tmp/variasynth-filter-response-paired-ratios-20260802.tsv` | `3f0cc50d75de78935a78c1136abf44176a38a3f1830fbc7918c19002cf789c53` |
| `/tmp/variasynth-filter-response-paired-summary-20260802.tsv` | `8deb0176bffb31f7e537efa3358d856224f1e61eabef853dcd6e32892435361a` |
| `/tmp/variasynth-filter-response-paired-20260802/SHA256SUMS` | `c39fc1fcbe4800bc53eebe9d10911670c10881c8a22c5b4e6af436c20fc1d7d2` |
| `/tmp/variasynth-filter-response-callback-matched-ratios-20260802.tsv` | `2e8583493ab1fc9198f11d8de1029d93c63e4a649f8b71ff46e008edaed7e5f5` |
| `/tmp/variasynth-filter-response-callback-matched-summary-20260802.tsv` | `bcde85ea567589567255699b49f8ef96e77eb1a814f1a33243b049f0669340f2` |
| `/tmp/variasynth-filter-response-callback-paired-matched-20260802/SHA256SUMS` | `3cd7885a7859367e82ef5aba4692586986205434f01a8b8215ba28452d7dab3e` |
| `/tmp/variasynth-filter-response-firmware-usb-a-20260802.txt` | `1760a34314a2e04f968b37fb030892984859c7cd4ed4ce1d60333b57f55ab1d7` |
| `/tmp/variasynth-filter-response-firmware-final-usb-a-20260802.txt` | `f4a03aa3f5bf99bf5997562b7e15129434214dfaa6a76826b0d34d345a7fe5f1` |
| `/tmp/variasynth-filter-response-firmware-usb-a-final-20260802.txt` | `626553e88e835a03a064ed6cc3530279446c62a880b1dde864d8aa4e0b5b2441` |
| `/tmp/variasynth-filter-response-firmware-usb-b-final-20260802.txt` | `dcbb07583cc2bd55cc80788c62886c40ec15094732e0dc9dd6bb3411da806afb` |
| `/tmp/variasynth-filter-response-firmware-analog-a-final-20260802.txt` | `436bc84d9774c57203fe9af49b952111b9edb6957136ddc9335003c26cad6d5e` |
| `/tmp/variasynth-filter-response-firmware-analog-b-final-20260802.txt` | `25b4c906b5c5ee2d5269b752812844933d54097f4d6b3f18eea54718a35ae0d0` |
| `/tmp/variasynth-filter-response-direct-20260802.txt` | `acdde18f6f32a1e6d2ec266c35b74892362e1e4175b6fbd302b20c34fa373138` |
| `/tmp/variasynth-filter-response-entry-analog-callback-disassembly-20260802.txt` | `e23193722bde80a71a529d5c80bf87855d434bf75c2bd564f249bf3962cda088` |
| `/tmp/variasynth-filter-response-analog-callback-disassembly-20260802.txt` | `0e8d534dc01357634116b41c18b0ca7bd7ca36526fd26c30ae0dea7152c9256e` |

Temporary paths identify exact local evidence from this run; generated reports
and builds remain outside Git.

## Gate disposition

| Gate | Result |
| --- | --- |
| CC 15 mapping, validation, and cheap classification | Pass |
| exact default/low-pass identity | Pass — two byte-identical entry/candidate fixtures |
| independent binary32/double response reference | Pass — maximum error `0.000001929` |
| spectral direction and transfer-gain bound | Pass — maximum magnitude `2.065591004` |
| active and pending next-strike ownership | Pass |
| Part/Machine, replacement, and lifecycle regressions | Pass |
| live base, bypass, key tracking, and contour composition | Pass |
| immediate/staged composition and diagnostics | Pass |
| finite output, deterministic trajectory, limiter, and step bounds | Pass |
| full-polyphony response/resonance matrix | Pass — 40 rows, maximum peak `0.412293106` |
| fixed representation identities | Pass with documented host/Arm ABI correction; zero entry-to-candidate growth |
| Release and ASan/UBSan | Pass — 16/16 each |
| paired render cost | Pass — maximum median ratio `1.053426702` |
| 40-event cheap callback cost | Pass — median ratio `0.992659919` |
| fresh-note callback cost | Pass — maximum median ratio `1.011435183` |
| all-pending response ownership | Pass — eight distinct recipients, no early DSP |
| USB and analog `BOOT_SRAM` capacity/placement | Pass, reproducible twice |
| resolved real-time path | Pass |
| direct internal-flash compatibility | Recorded non-gating 3,308-byte overflow |
| hardware behavior, listening, and perceptual range | Not run; outside this slice |

## Accepted disposition

Accept source `0a5a57d` as the common output filter's next-strike response axis
on the host/static surface. CC 15 now belongs to current source: 0 is exact
low-pass, 64 exact band-pass, 127 exact high-pass, and intermediate values are
the declared bounded linear morph. Each fresh or pending voice owns its
response; current voices, donor fades, and already prepared recipients cannot
be rewritten by a later CC 15.

This does not accept a generic modulation matrix, factory response setting,
hardware behavior, perceived response balance, another filter, or another
parameter. Seed 1 retains installed source `e34ebe0`, BIN
`1261faa5…6222`, and CRC `0x95acd9c7`, QSPI-stored and SRAM-executed. Seed 2
is unchanged. A later accumulated hardware checkpoint, if separately
justified, must begin from that retained state rather than treating this
candidate as installed.
