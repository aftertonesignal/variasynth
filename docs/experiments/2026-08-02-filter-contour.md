# Velocity-shaped filter contour — 2026-08-02

**Status:** accepted on the host/static source surface at
`9fda2d40eb325dd31c74190d259c6960e6b06511`; later hardware/listener accepted

## Question

Can Variasynth give every Machine a note-triggered, velocity-shaped spectral
contour through the accepted common output filter without adding a generic
amplitude lifecycle, changing natural ring-out or note-off semantics, weakening
exact dry behavior, introducing audio-rate transcendental work, or spending a
material fraction of the eight-slot budget?

This is a host/static synthesis slice. It does not authorize MIDI transmission,
device inventory, reset, DFU entry, flash, audio capture, rewiring, or a claim
about either Seed. Seed 1 and Seed 2 remain exactly as stated in `HANDOFF.md`.

## Entry identity and boundary

- Entry source: `fae4cb09d318eb94b9ccf80096a33207db0864c8`.
- Branch: `main`.
- Sample rate: 48 kHz throughout the engine.
- Catalog: Modaline, Stringline, Phasine, and Glassine through the common
  four-Part/eight-slot engine.
- Existing Block: the accepted linear two-pole per-voice output filter at
  source `35caf6c6813abfde66b2a3a6cb65deb714ea63d5`.
- Installed Seed 1 and Seed 2 images are not inferred from source and do not
  participate in this slice.

The contour is modulation of the existing common filter, not a fifth Machine,
an amplitude envelope, a new filter topology, an effect, or a general-purpose
modulation graph. It cannot gate, extend, sustain, release, or terminate a
voice. The four concrete Structures retain their own excitation, resonator,
amplitude evolution, note-off policy, and physical termination.

## Musical purpose and player contract

The audible job is strike-relative spectral articulation:

- a positive contour begins brighter than the selected base cutoff and settles
  downward;
- a negative contour begins darker and rises toward the selected base cutoff;
- velocity scales the programmed depth, so a harder strike traverses a larger
  spectral interval; and
- after the one-shot contour ends, the existing base cutoff and live CC 24/25
  behavior continue unchanged.

This reinforces the product's excitation-and-decay thesis. It does not make
Modaline or Stringline gated, and it does not add sustain to any Machine.

The performance-facing name is **Filter contour**. The controls are provisional
MIDI assignments because no stable persisted Program or wire schema exists:

| CC | Control | Mapping | Reset default | Sounding-voice policy |
| ---: | --- | --- | --- | --- |
| 26 | Filter contour | bipolar, value 64 = 0; 0 = -4 octaves; 127 = +4 octaves | 0 octaves | next strike |
| 27 | Contour decay | exponential 5 ms–4 s | 250 ms | next strike |

The bipolar conversion is piecewise so value 64 is exact neutral, value 0 is
exactly -4 octaves, and value 127 is exactly +4 octaves. Velocity is clamped to
0–1 and multiplies depth directly. A velocity-zero prepared fixture therefore
has no contour; ordinary MIDI note-on velocity zero remains note-off at the
platform boundary.

CC 26 and CC 27 changes after a note-on do not mutate that sounding voice or an
already prepared pending replacement. They affect the next note event. This is
the same immutable-start rule as the physical Machine controls, not a missing
live update. CC 24 cutoff/bypass, CC 25 resonance, CC 7 level, and Phasine CC 16
retain their already accepted live policies.

## Mathematical contract

Let `fc` be the clamped base cutoff, `d` the programmed bipolar depth in
octaves, `v` normalized velocity, and `T` the contour time:

```text
effective_depth = clamp(d, -4, +4) * clamp(v, 0, 1)
peak_fc         = clamp(fc * 2^effective_depth, 40 Hz, 18 kHz)
g_base          = tan(pi * fc      / sample_rate)
g_peak          = tan(pi * peak_fc / sample_rate)
g_ratio         = g_peak / g_base
decay_ratio     = exp(-ln(1000) / (T * sample_rate))
```

All exponentials, trigonometric work, contour-ratio division, and endpoint
clamping occur in bounded preparation before the voice starts. The embedded
implementation reuses the accepted `sin(angle) / cos(angle)` evaluation of
`tan(angle)` so it does not add a separate math-library dependency. The
accepted state-variable filter still requires one bounded division whenever
moving physical coefficients are reconstructed. The predeclaration's broader
phrase “all division” was therefore too strong; it described new contour
preparation correctly but contradicted the already documented filter path.

Preparation also rounds `T * sample_rate` to one bounded unsigned sample count.
The physical voice starts with contour state `e = 1`. For each rendered sample:

```text
g_effective = clamp(g_base_live * (1 + (g_ratio - 1) * e), g_min, g_max)
e_next      = e * decay_ratio
```

The current sample uses the current `e`; the first sample therefore lands at
the exact prepared peak. A per-voice remaining-sample counter reaches zero at
the rounded declared duration, at which point the state snaps to exact zero
and the cached coefficients return exactly to the live base configuration.
The prepared exponential reaches the theoretical `0.001` residual at that
same boundary; the counter prevents accumulated binary32 multiplication error
from moving the endpoint. Time retains the house 60 dB meaning. This is an
exponential decay of the prewarped-cutoff offset, with exact frequency-domain
start and end points at note start; it is not represented as an exact
exponential frequency path at every intermediate sample.

Dependent state-variable-filter coefficients are always recomputed coherently
from one effective `g` and the current physical damping. They are never
interpolated independently. Stable neutral or completed contour state returns
to the accepted cached filter path.

## Composition with existing live controls

The prepared `g_ratio` belongs to the note. While its contour is active, a live
CC 24 change moves the accepted base `g` trajectory and the note-owned ratio is
applied relative to that moving base, clamped to the accepted prewarped domain.
This preserves live cutoff without an audio-rate exponential. Live CC 25 moves
damping independently and the dependent coefficients remain coherent.

If the filter is in exact bypass when the note starts, the contour is disabled:
the note remains bit-exact dry and pays no invisible envelope cost. Engaging CC
24 later does not retroactively trigger it. If live bypass reaches exact dry
while a contour is active, that note's contour is cancelled and filter state is
cleared; re-engagement does not restart it. A new note is the only trigger.

## State ownership and lifecycle

1. Raw base cutoff, bypass, resonance, contour depth, and contour time belong
   once to common `Program` filter state.
2. `TryPrepareVoiceStart` converts note velocity and raw contour state into an
   immutable, validated ratio and decay coefficient outside rendering.
3. Each physical `VoiceSlot` filter owns mutable contour phase alongside its
   existing stereo integrators and live base trajectory.
4. A fresh voice starts at the exact prepared contour peak with zero filter
   integrator state. Neutral depth follows the entry implementation bit for
   bit.
5. A pending replacement retains the snapshot prepared at its note-on. Later
   CC 26/27 changes do not mutate it, start DSP early, or cross from the donor.
6. The existing 48-sample exact-zero replacement boundary, note-off, panic,
   natural termination, allocator, common level, and final output stage remain
   unchanged.

No mutable contour evolution enters Part state. No ninth voice, heap storage,
backend call, logging, unbounded loop, or audio-rate transcendental is allowed.

## Functional and numerical gates

The candidate stops before firmware if any gate fails:

1. **Preparation:** null output, non-finite input, invalid sample rate, or
   invalid prepared state fails closed. Finite depth, time, velocity, cutoff,
   and resonance clamp to the declared domains.
2. **Neutral identity:** reset-default dry output is bit-identical to entry
   source for every Machine. An engaged filter with zero contour is also
   bit-identical to entry source in scalar and block paths.
3. **Endpoint identity:** positive and negative contours begin at the exact
   prepared `g_peak`, reach exact base `g`, and deactivate within one sample of
   the declared 60 dB interval. Cutoff-bound clamping is exact.
4. **Reference agreement:** the binary32 contour state and effective `g` agree
   with an independent double recurrence within `2e-5` over representative
   positive, negative, minimum-time, maximum-time, and velocity cases.
5. **Spectral direction:** with deterministic 3 kHz sine input and a two-second
   contour, a 500 Hz base with +3 octaves has at least 6 dB more 3 kHz RMS in
   the early window than the late window; a 4 kHz base with -3 octaves has at
   least 6 dB more late-window than early-window RMS.
6. **Velocity:** otherwise identical high-velocity and low-velocity starts
   produce monotonically stronger and weaker prepared depth respectively;
   velocity zero is exact neutral.
7. **Finite extremes:** silence, impulse, DC, alternating full scale, both
   polarities, both time endpoints, both resonance endpoints, live cutoff and
   resonance during the contour, bypass during the contour, reset, and at
   least 30 seconds of recurrence produce no NaN, infinity, subnormal state,
   or unbounded growth.
8. **Lifecycle:** note-off, panic, natural termination, pending cancellation,
   same-Part replacement, and cross-Part replacement retain their accepted
   counters and exact-zero boundary. The contour never keeps a voice alive.
9. **Ownership:** CC 26/27 are next-strike only. They do not change active or
   already pending voices, another Part, or donor state. Fresh starts capture
   their own depth, time, velocity, and base filter target.
10. **Composition:** immediate and staged control paths leave identical raw
    Programs and next starts. Scalar and block output are bit-identical for
    neutral, active positive, active negative, completed, live-base-moving,
    and replacement states.
11. **Eight-voice output:** representative positive and negative contour
    fixtures for every Machine contain no non-finite sample or limiter
    engagement, retain correct identity and termination, and preserve exact
    dry control values.
12. **Storage:** `Program` remains trivially copyable; one `VoiceSlot` remains
    at or below 2,048 bytes, all eight slots remain at or below 16 KiB, and
    `EngineStorage` remains exactly 32 KiB.

Release and ASan/UBSan suites must pass in full. Any discovered defect gets an
exact regression; it is not explained away by a broader fixture.

## Cost, callback, and build gates

Run at least five interleaved entry/candidate render-benchmark pairs and use the
median of reported medians:

- every stable neutral/dry control remains within 3% of entry;
- an active positive and active negative eight-voice Glassine contour each
  remain at or below 1.25 times candidate stable-engaged Glassine cost; and
- live CC 24 and CC 25 during an active contour each remain at or below 1.35
  times candidate stable-engaged Glassine cost.

The callback fixture must stage four CC 26 and four CC 27 events plus eight
fresh contour note-ons without exceeding 40 total or 16 high-cost events,
retain eight correctly selected voices, and remain finite. Its event-
application and first-block cost are host causality evidence, not hardware
acceptance. Default and neutral note-start activation must not gain hidden
contour transcendental work.

Both `make firmware` and `make firmware-analog` must pass. Direct internal-
flash capacity and BOOT_SRAM placement must remain valid. Record exact BIN,
ELF, normalized-map, section, `Program`, prepared-start, slot, engine, and
storage sizes. Source and resolved-image review must find no forbidden render-
reachable operation or new unbounded branch structure.

## Acceptance boundary and stop rules

Passing the host, sanitizer, storage, build, and static gates accepts only the
source capability and its uninstalled candidate image. It does not prove the
contour's musical defaults by listening, supersede Seed 1's installed image, or
establish Seed3 `CC 100`, `CC 103`, `CC 106`, capture, or subjective quality.
Those remain for a later named multi-feature hardware checkpoint.

Failure of neutral identity, endpoint/reference agreement, lifecycle ownership,
finite bounds, direct image fit, or a real-time invariant rejects the candidate
without weakening the gate. A spectral-direction or cost failure permits a
bounded design revision or rejection; it does not authorize a generic ADSR,
more hardware, or higher load limits.

## Implementation identity

- Accepted source: `9fda2d40eb325dd31c74190d259c6960e6b06511`.
- Contract/provenance predeclaration:
  `e5450d235d0b277d23da8971d6b7ab8ab4b6d89e`.
- Entry executable source for paired host controls: `e5450d2`; its engine code
  is identical to the declared `fae4cb0` entry because the intervening commit
  changes documentation only.
- Build profile: repository Release host build and pinned Arm GNU Toolchain
  15.2.Rel1 firmware builds.
- Hardware: not inventoried, contacted, reset, programmed, captured, or
  listened to.

The implementation adds raw `contour_octaves` and `contour_seconds` fields to
the common Program filter state. Preparation converts those fields, note
velocity, and the note's base filter target into one validated immutable
contour ratio, decay ratio, duration count, and enable bit. The physical slot
owns the evolving level, remaining count, and active bit. No concrete
Structure owns or duplicates the facility.

CC 26 uses the declared exact-centre piecewise mapping. CC 27 uses the declared
exponential 5 ms–4 s mapping and is conservatively classified high-cost;
CC 26 is linear and remains cheap. The analog callback control fixture applies
four CC 26 events, four CC 27 events, and eight note-ons: 16 events total, 12
high-cost events, eight selected voices.

## Observed host and static results

### Functional, lifecycle, and numerical behavior

- Release: 14/14 tests passed.
- Debug ASan/UBSan: 14/14 tests passed.
- Default `render_demo` output is byte-identical to entry over 240,000 frames:
  both WAVs hash to
  `f6a4e69640938f3d7f691e1fd1b1e05cb493a0c06cb132fed17bf712c5ee40df`.
- The accepted filter's pre-existing binary32/double maximum error remains
  `0.000000610`. The moving contour's effective-`g` maximum binary32/double
  error is `0.000013780`, below the declared `0.000020000` limit.
- With the declared 3 kHz probe, the positive contour's early window exceeds
  its late window by `29.211023460 dB`; the negative contour's late window
  exceeds its early window by `15.927890091 dB`. Both exceed 6 dB in the
  required direction.
- The maximum constant-input automation step is `0.050878376`, below the
  `0.10` fault threshold.
- The 30-second extreme recurrence remains finite and normal with peak
  `1.342770100` inside the bounded test state.
- Exact endpoint, cutoff-clamp, velocity monotonicity/neutrality, live-base
  composition, bypass cancellation, pending immutability, same-Part and
  cross-Part replacement, note-off, panic, natural termination, scalar/block
  parity, staged/immediate composition, and reset regressions pass.

The numerical raw report is
`/tmp/variasynth-contour-output-filter-final-20260802.txt`, SHA-256
`edeec4348e569cbff1d98502d148b2861ade5a6ef59e877b01e2413fb77f68c3`.
Temporary paths identify the exact local evidence from this run; generated
reports are not committed as source artifacts.

### Eight-voice output

The final level probe covers dry, stable-engaged, positive-contour, and
negative-contour rows for every Machine. All 16 rows are finite, retain the
selected eight voices, contain zero samples above the limiter threshold, and
return to zero. The raw report is
`/tmp/variasynth-contour-level-final-20260802.txt`, SHA-256
`11a1846f8ff4612155daeb0c9d460a0131c6ab49ecfc24c90af3245f32c5485f`.

Representative positive-contour peaks are `0.410593599` Modaline,
`0.087531812` Stringline, `0.367078930` Phasine, and `0.108766943` Glassine.
Representative negative-contour peaks are `0.434580088`, `0.054723166`,
`0.347757906`, and `0.111871026` respectively. These are objective host
controls, not perceived-loudness acceptance or hardware listening.

### Storage and firmware surfaces

Fixed storage remains within every declared ceiling:

| Object | Accepted size |
| --- | ---: |
| `Program` | 172 bytes |
| `PreparedVoiceStart` | 516 bytes |
| `VoiceSlot` | 1,408 bytes |
| eight `VoiceSlot`s | 11,264 bytes |
| `Engine` | 20,312 bytes |
| `EngineStorage` | 32,768 bytes |

`Program` remains trivially copyable. Both firmware surfaces build, and two
rebuilds reproduce their BIN, ELF, and normalized-map identities. Raw LTO map
files differ only in volatile temporary object paths and are not treated as
identities.

| Surface | BIN bytes | BIN SHA-256 | ELF SHA-256 | normalized map SHA-256 |
| --- | ---: | --- | --- | --- |
| direct USB | 128,836 / 131,072 | `a0c6c5bd1f05fb2a45346e5f000b6bc88c19c4bdf46dc3d75d4e7c8ebfcad7bd` | `622e83b4efb67054c0af62fc82e56107bf25c583af24625dea071b28150139cb` | `34fd0a8079fbc20c4c10b50ec7e26d15db07ef64f8c981759240fd6a3f0d3ed7` |
| analog `BOOT_SRAM` | 143,924 / 491,520 | `1011376138a49ebd60879e4089cd680050d38076135debc80d749af60a9d5a71` | `6d8ff90d481b170dd4a6569ded9d4cfc7c5d047d4caea6c2938d93178d18f0a3` | `80d968d9cd5a03499c0e98955ea1aee6e2924d9031754869b8814c35636ea156` |

The direct image leaves 2,236 bytes. Its `.text`, `.data`, and `.bss` sizes are
106,600, 21,548, and 47,036 bytes. The analog image's are 121,176, 22,060,
and 46,788 bytes, with 16 bytes of DTCM BSS, 16,384 bytes of SRAM1 BSS, and 12
bytes of backup state. Placement resolves vectors at `0x24000000`, text at
`0x24000298`, initialized data at `0x20000000`, ordinary BSS at `0x20005640`,
and entry at `0x240199a5`; the repository verifier accepts `BOOT_SRAM`.

### Host render and callback cost

Seventeen interleaved entry/candidate pairs were run. The manifest for
`/tmp/variasynth-contour-bench-final-20260802` hashes to
`5ace0675e1ba96f1823b1a3435d3c37e04aa0b9347c183c400465306a82ff2aa`.
Every stable neutral/dry row remains inside the declared 3% screen; the largest
is Stringline at eight voices, `+2.406%`. Existing live CC 24 and CC 25 rows
are moving-state controls rather than stable-neutral rows and measured about
`+5.7%` against entry after the added physical slot state.

Against candidate stable-engaged eight-voice Glassine cost:

| Candidate row | Ratio | Limit |
| --- | ---: | ---: |
| positive contour | 1.0284 | 1.25 |
| negative contour | 1.0287 | 1.25 |
| positive contour + live CC 24 | 1.0974 | 1.35 |
| negative contour + live CC 25 | 1.1013 | 1.35 |

The callback control was repeated three times. Its manifest at
`/tmp/variasynth-contour-callback-final-20260802` hashes to
`5175ddcba734521ca2d4736c781603ac80e6cbaecb609d703767bd58818e162d`.
The median reported contour row is `1491.863 ns` per engine for event
application and `6455.891 ns` per 48-frame render. It applies exactly 16 total
and 12 high-cost events, retains eight finite voices, and produces checksum
`0.267207`.

### Resolved render-path review

The accepted image resolves CC 27's exponential-range `powf` through bounded
event staging and resolves the enabled note's `powf`, `expf`, `sinf`, and
`cosf` through bounded note-start preparation. No contour transcendental is
reachable from `Engine::Render`, `VoiceSlot::StartFresh`, or the analog sample
loop. The new recurrence contains fixed arithmetic, a bounded sample counter,
and the accepted coherent filter update. Source and image inspection find no
new heap operation, lock, I/O, logging, exception, unbounded loop, or `roundf`
symbol.

## Gate disposition

| Gate | Result | Evidence boundary |
| --- | --- | --- |
| preparation and finite validation | pass | Release + sanitizer regressions |
| neutral/default bit identity | pass | exact WAV hash + scalar/block regressions |
| endpoint and clamp identity | pass | prepared/physical-state regressions |
| double-reference agreement | pass | max error `1.3780e-5` |
| spectral direction | pass | `+29.2110 dB` / `-15.9279 dB` directional controls |
| velocity relation | pass | neutral and monotonic prepared-depth regressions |
| finite extremes and step | pass | 30-second recurrence, max step `0.050878376` |
| lifecycle and ownership | pass | active, pending, replacement, panic, reset regressions |
| staged/immediate and scalar/block composition | pass | exact host regressions |
| eight-voice output | pass | 16 finite, limiter-clean rows |
| storage | pass | fixed sizes above |
| paired host render cost | pass | 17-pair manifest above |
| callback causality/bounds | pass | three-run manifest above |
| direct and `BOOT_SRAM` builds/placement | pass | reproducible image identities above |
| resolved real-time/static review | pass | no forbidden new render-reachable operation |
| hardware load, capture, and listening | not run | deliberately outside this slice |

## Inference and accepted disposition

The host/static evidence supports the narrow inference that the common filter
can carry a velocity-shaped note contour without changing Machine lifecycle,
breaking exact dry behavior, exceeding fixed storage, or spending a material
fraction of the host eight-slot budget. It does not establish subjective
defaults, Seed3 callback load, codec output quality, or installed-image
identity.

The source capability is **accepted** at `9fda2d4` within that boundary. CC 26
and CC 27 are now part of the current uninstalled source surface. No rollback
is required. Any later hardware use must be a named multi-feature checkpoint
that begins from the installed state in `HANDOFF.md`; this record supplies no
authority to contact or program either Seed.

## Later accumulated checkpoint and unresolved

The later
[accumulated musical checkpoint](2026-08-02-accumulated-musical-checkpoint.md)
installed exact descendant source `e34ebe0` containing this unchanged CC 26/27
facility. Its focused audition, eight-voice moving load, exact-capture listener
gate, cleanup, and final attestation passed. The contour has therefore been
heard through Seed 1 and the MOTU path.

- Its reset default is exact neutral, so accepting source does not select an
  audible factory contour preset.
- Perceived level across the full amount/time/base-cutoff space is not inferred
  from the representative host rows.
- The direct-flash image still fits, but only 2,236 bytes remain; future direct
  features must continue to enforce that separate capacity gate.
