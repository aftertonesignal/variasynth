# Program pressure depth and Glassine bow force — 2026-08-03

**Status:** accepted on the host/static surface at `1cd4f53`; deliberately
uninstalled

## Question

Can Variasynth extend its existing volatile Part Channel Pressure source into a
second typed destination—Glassine bow force—while making CC 31 one honest
Program-level pressure-depth relationship, preserving Phasine's accepted
brightness behavior, and avoiding a generic modulation matrix, new MIDI source,
fixed-state growth, or hardware work?

## Entry state

- Implementation entry and frozen declaration: `ed7c0a4`, clean and
  synchronized with `origin/main`; its synthesis source is unchanged from
  parent `c095f8e`.
- Accepted implementation: `1cd4f5315da3b57d18dafb01fe92d6e750e06a65`.
- Current host/static synthesis source before the rejected Shared Space history:
  `dd89239`.
- Release and separate ASan/UBSan suites: 17/17 at the last accepted synthesis
  checkpoint.
- `Program` is 176 bytes, `PreparedVoiceStart` 496 bytes, host `VoiceSlot`
  1,400 bytes, Arm `VoiceSlot` 1,384 bytes, `Engine` 20,360 bytes, and
  `EngineStorage` 36,864 bytes.
- Seed 1 still runs exact analog source `e34ebe0`, BIN
  `1261faa5b3007e7caed97b8fc08787f11b0963603b69e8a1628bcda836196222`,
  padded CRC `0x95acd9c7`, stored in QSPI and executed from SRAM. Seed 2 remains
  standalone Machine 2 Alpha.

This is a host-first synthesis slice. Neither Seed may be inventoried, reset,
sent MIDI, placed in DFU, written, captured, or used as evidence.

## Read-only inventory and selection

The existing performance sources are intentionally few:

- note, velocity, and future-strike pitch bend;
- one volatile seven-bit Channel Pressure value per Part;
- common live CC 7 level, CC 10 pan, and CC 24/25 output filtering;
- next-strike filter tracking, response, and contour; and
- Machine-specific CCs, of which only Phasine CC 16 and CC 31 currently publish
  into a sounding Structure.

The Machine lifecycles make most superficially common routes misleading.
Modaline and Stringline prepare a strike and then ring from immutable physical
coefficients. Retuning or reshaping them continuously would no longer be the
same struck object. Phasine already recomputes an alias-clamped brightness value
per sample. Glassine is the only continuously driven physical Structure: its
friction characteristic injects energy for as long as the bow gate remains
held, and programmed pressure already sets the force of that injection.

Channel Pressure to Glassine force is therefore selected. It is immediate for
sequenced or hand-played accents, exercises the continuously driven physical
axis of the catalog, and reuses a source and controller already present in every
backend. Common filter modulation, live physical-body retuning, an LFO, a
common ADSR, and a generic matrix are rejected as this next step.

## Frozen musical contract

### One source, one mapping, two typed destinations

- MIDI status `0xDn` remains one unsigned Part-owned source from 0 through 127.
  Channels 1–4 address Parts 1–4. It remains volatile, resets to zero, survives
  Program/Machine selection while the application runs, and is not serialized
  into a Program.
- CC 31 becomes one Program-level bipolar Channel Pressure depth. Value 0 maps
  exactly to `-0.75`, value 64 to exact zero, and value 127 to `+0.75`. The
  default remains `+0.35`.
- CC 31 is stored for any valid selected Machine, even when that Machine has no
  live pressure destination. This lets a Program retain its performance mapping
  across future Machine selection. It must not alter Modaline or Stringline
  output.
- A sounding or pending Phasine voice interprets the depth as its existing
  brightness offset. Its formula, five-millisecond smoother, alias ceiling,
  default, and audible result do not change.
- A sounding or pending Glassine voice interprets the same depth as an additive
  bow-pressure gesture. Its effective pressure is

```text
source             = channel_pressure / 127
pressure_offset    = pressure_depth * source
effective_pressure = clamp(programmed_pressure + pressure_offset, 0, 1)
friction_target    = 0.02 + 0.20 * effective_pressure * note_velocity
```

  The final target never leaves the friction range already reachable through
  Glassine CC 16. Pressure changes force, not pitch, modal frequencies, body
  shape, damping, bow speed, gain, pan, gate, or allocation.
- Glassine CC 16 becomes live because it owns the same programmed-pressure term.
  CC 16, CC 31, and Channel Pressure must compose into one target rather than
  three independent gains.

### Time, state, and lifecycle

- Phasine retains its one existing five-millisecond brightness trajectory.
- A live Glassine pressure target uses the already prepared 45-millisecond bow
  contact-acquisition coefficient. It is one monotonic physical-force
  trajectory, not a second envelope or a separately smoothed coefficient set.
  Once converged it snaps exactly to the target and stops updating, so the
  stable path cannot accumulate denormals.
- A fresh Glassine or Phasine note started while pressure is held begins
  directly at the current combined target. The pressure trajectory must not add
  an unintended onset. Glassine's existing bow engagement still performs its
  normal 45/90-millisecond gate attack/release.
- A pending cross-Structure start retains only the target appropriate to its
  tagged Structure. Later CC 16, CC 31, or pressure changes update a matching
  pending recipient without starting it early or leaking through its donor.
- Future Machine selection may not detach pressure from an already sounding
  Phasine or Glassine voice. The resident typed payloads and common Program
  depth remain the relationship authority; the physical slot's current tag
  remains the destination authority.
- Pressure never starts, gates, releases, terminates, reallocates, retunes, or
  restarts a voice. NoteOff, AllNotesOff, incompatible replacement, natural
  decay, and the 48-sample exact-zero transition retain their accepted meanings.

## Frozen representation

The Engine ceiling has only eight spare bytes, so representation is a gate, not
an optimization left for later.

- Move the existing four-byte Phasine pressure-depth value to the Program
  control-mapping layer; do not duplicate it in Glassine.
- Reuse the Part's existing seven-bit pressure byte and the pending start's one
  Structure-specific modulation scalar.
- Preserve `PreparedGlassineVoice` size by using its currently padded terminal
  validity cell for a finite friction target with an explicit invalid sentinel.
  Preserve the prepared note velocity needed to derive later absolute targets.
- Add only Glassine's moving current value and convergence flag. Current host
  and Arm record layouts each contain enough tail padding for that state while
  retaining the exact `VoiceSlot` sizes.
- No heap, external history, `EngineStorage` change, queue growth, event type,
  protocol packet, or persistence schema is allowed.

The implementation must prove these claims under both host and Arm layout
assertions. If the exact sizes move, revise or reject the representation; do not
widen the Engine ceiling.

## Implementation boundary

Allowed changes are limited to:

- the Program-owned pressure depth and unchanged CC 31 mapping;
- Phasine's references to that relocated value, with exact behavior retained;
- Glassine prepared/current/target pressure state and its one contact-time
  trajectory;
- current and pending VoiceSlot target propagation;
- Engine CC 16/31 publication and existing Channel Pressure dispatch;
- bounded host probes, render/callback rows, tests, and current control and
  architecture documentation.

No new MIDI source, CC, matrix, Expression, LFO, common amplitude envelope,
effect, sequencer, persistence format, allocator policy, Machine, storage pool,
boot-layout work, Seed role, or hardware checkpoint is in scope.

## Predicted invariants and gates

### Functional and ownership

- Every reset/default render at zero pressure remains byte-identical to entry.
- Pressure zero and CC 31 value 64 are exact neutral paths for both responsive
  Structures.
- The existing Phasine Channel Pressure fixture remains sample- and
  lifecycle-identical under the relocated Program mapping.
- Positive default depth makes a held Glassine voice respond measurably to
  pressure; negative depth moves in the opposite direction; returning pressure
  to zero converges to the current CC 16 base target.
- Held pressure affects the first rendered sample of a fresh or newly committed
  pending Glassine start, without adding another attack.
- Immediate and staged CC 16 + CC 31 + pressure sequences produce identical
  targets. Current, pending, future-selection, same-Part, and cross-Part cases
  retain deterministic ownership.
- Modaline and Stringline current and future renders remain bit-exact under the
  same pressure and CC 31 streams.
- All existing release, panic, inaudible-voice, allocator, and replacement
  regressions continue to pass.

### Numeric, transition, and level

- Every finite Program, note, velocity, base pressure, depth, and pressure
  extreme produces finite samples.
- Effective Glassine pressure remains in `[0, 1]`; friction current and target
  remain in `[0.02, 0.22]`; the existing six modal states remain in
  `[-8, 8]`.
- Glassine pressure trajectories are monotonic, terminate at exact target, and
  add no output or render-boundary step above `0.10` or beyond the unchanged
  control fixture.
- One- and eight-voice Glassine rows at negative, neutral, default-positive, and
  maximum-positive pressure remain deterministic, limiter-clean, and return to
  zero after release. The eight-voice row is the level authority.
- No division, transcendental, allocation, I/O, lock, unbounded loop, or
  coefficient preparation enters the sample loop. Stable Glassine adds only one
  bounded movement predicate; moving Glassine adds one scalar one-pole update.

### Cost, layout, and build

- Seven alternating entry/candidate pairs put stable zero-pressure
  eight-Glassine render at no more than `1.03` times entry.
- Seven candidate pairs put moving-pressure eight-Glassine render at no more
  than `1.03` times its stable candidate control. Existing moving-pressure
  eight-Phasine render remains at no more than `1.03` times its paired entry
  row.
- Channel Pressure and CC 16/31 remain conservatively high-cost. The analog
  callback still applies at most 16 high-cost and 40 total events, visits at
  most eight slots per event, and publishes at most once per dirty Part.
- Fresh-event and pressure-event callback medians add no more than `1.10` over
  their capacity-matched entry rows.
- `Program` remains 176 bytes, `PreparedVoiceStart` 496 bytes, host/Arm
  `VoiceSlot` 1,400/1,384 bytes, `Engine` at most 20,368 bytes with the expected
  20,360-byte identity, and `EngineStorage` exactly 36,864 bytes. Fixed snapshots
  remain trivially copyable.
- Release and separate ASan/UBSan suites pass. `make firmware-usb-boot-sram`
  and `make firmware-analog` pass placement and resolved render-path review.
  `make firmware-usb-direct` is recorded as a non-gating D-036 compatibility
  result.

### Listener artifact

The host probe must create one exact Float32 comparison containing:

1. default positive depth with pressure low, high, then returned low;
2. exact-neutral CC 31 under the same pressure sequence; and
3. negative depth under the same pressure sequence.

The listener question is narrow: does pressure sound like continuous bow-force
articulation in opposite directions at positive and negative depth, without a
click, zipper, unexpected pitch/body change, or loss of Glassine identity?
Listening is required before calling the audible route accepted, but it does
not authorize hardware installation.

## Stop and disposition

Reject or revise locally on any neutral/default drift, Phasine behavior change,
Modaline/Stringline sample change, Part or pending leak, lifecycle change,
non-finite or out-of-range state, step above `0.10`, limiter engagement, failed
listener question, cost ratio above its frozen limit, representation growth,
callback-bound violation, or accepted-placement build/path failure.

Passing accepts one Program-owned Channel Pressure mapping with two typed
Structure destinations on the host/static surface. It does not accept a generic
modulation architecture, hardware behavior, a new installed image, or any
additional feature in the same source commit.

## Implementation result

Commit `1cd4f53` implements the frozen route without adding a controller,
source, matrix, storage pool, or persistence format:

- `pressure_depth` moved from the Phasine payload to the common `Program`, with
  the exact `-0.75 / 0 / +0.75` mapping and `+0.35` default retained;
- Phasine keeps its existing brightness target and five-millisecond trajectory;
- Glassine derives one absolute friction-force target from programmed CC 16,
  Program depth, Part pressure, and prepared note velocity, then acquires it on
  the existing 45 ms contact coefficient;
- one Part dirty mask coalesces Channel Pressure updates, and the final stored
  byte is published once at the immediately following `Render` boundary before
  its first sample;
- current and pending destinations are selected from each resident voice tag,
  so a future Machine selection cannot retag a sounding voice or leak through
  its donor; and
- non-finite destination data fails closed at the typed receiver.

The compact representation required two explicit encodings. A negative
prepared friction target is Glassine's inactive sentinel. While active, the
sign of the nonzero friction current is the gate bit and its magnitude remains
the physical current value. This preserves the fixed Arm layout without moving
mutable physical evolution into shared Part state.

## Corrections made before acceptance

The failed intermediate forms remain part of the evidence:

1. Publishing every Channel Pressure message directly through all eight slots
   measured about `1.80` times the capacity-matched callback control, above the
   frozen `1.10` limit. Storing the final Part byte and publishing once at the
   next render boundary passed while preserving event order.
2. The first Arm compile exposed a 1,392-byte `VoiceSlot`, despite a host layout
   that appeared unchanged. Reusing the prepared target sentinel and the
   current-value sign restored the exact 1,384-byte Arm identity; host remains
   1,400 bytes.
3. A predicted `1e-7` convergence epsilon never reached stable state in
   binary32; the 45 ms recurrence stopped changing about `1.6e-5` from target.
   The accepted `2e-5` threshold snaps immediately beyond that quantization
   floor and is regression-tested for monotonic exact convergence.
4. An invalid inactive typed payload can make an irrelevant destination
   calculation non-finite after a Machine selection. Concrete receivers now
   validate their own destination arguments and leave resident state unchanged
   rather than propagating the unrelated value.

## Host evidence

The final run used macOS 26.5.2 (`25F84`), Apple clang 21.0.0 for host builds,
and Arm GNU Toolchain 15.2.Rel1 (`15.2.1 20251203`) for firmware. Submodules
were libDaisy `9498417add4a4c76bc10737d5e9f43750a4da639` and TinyUSB
`dae3f9a366bfcddbf9dcf1b48d7500286a849539`. The listener WAV was rendered by
the host probe and delivered unchanged with `afplay` through the Mac's default
`828` output; Bitwig was not in this path. Firmware identities below are build
artifacts only, not device-attested or installed images.

Release, separate ASan, and separate UBSan suites each pass 17/17. Focused
regressions cover mapping endpoints, exact neutral, zero-pressure default,
current and pending publication, held-pressure starts, future Machine
selection, same-Part and cross-Part replacement, staged/immediate parity,
invalid inputs, lifecycle invariance, monotonic convergence, exact cleanup, and
finite parameter extremes.

The deterministic pressure probe passes every one- and eight-voice row. Exact
neutral hashes equal their zero-pressure controls:

| Voices | Baseline and neutral hash | Maximum output step | Limiter/non-finite | Final state |
| ---: | --- | ---: | --- | --- |
| 1 | `0xae31cefc41530ddb` | `0.002323854` across the full surface | `0 / 0` | exact zero |
| 8 | `0x5182735591d9faa5` | `0.015144401` across the full surface | `0 / 0` | exact zero |

Default-positive, negative, and maximum-positive pressure all diverge in the
intended directions. The moving eight-voice row is deterministic, limiter-
clean, finite, returns to zero, and peaks at an output step of `0.011592900`,
well below `0.10`. Modaline and Stringline remain bit-exact under the same
streams. The accepted default render remains byte-identical to entry, SHA-256
`aa680a6ec1e0fb5ba7161d9aadd8b1401f7d86cd9750d06d9ca444cac0e48026`.

## Cost, layout, and firmware evidence

Seven interleaved pairs produced these final median ratios:

| Gate | Ratio | Limit | Result |
| --- | ---: | ---: | --- |
| stable eight-Glassine candidate / entry | `1.007661562` | `1.03` | passed |
| moving eight-Glassine / stable candidate | `1.005017447` | `1.03` | passed |
| moving eight-Phasine candidate / entry | `1.004674815` | `1.03` | passed |
| fresh callback candidate / entry | `1.015711896` | `1.10` | passed |
| pressure callback candidate / entry | `0.459066757` | `1.10` | passed |

`Program` is 176 bytes, `PreparedVoiceStart` 496 bytes, host/Arm `VoiceSlot`
1,400/1,384 bytes, `Engine` 20,360 bytes, and `EngineStorage` 36,864 bytes.
Fixed snapshots remain trivially copyable.

The accepted storage/execution builds reproduce exactly:

| Backend | Bytes | BIN SHA-256 | ELF SHA-256 | Padded CRC-32 |
| --- | ---: | --- | --- | --- |
| USB `BOOT_SRAM` | 138,212 | `35ff2d7f714d929edaa0f54e8d620cd7a701304cf82a5914969c62809ffbfbca` | `2ad564d0a24f81b11bde037c857d482f29e86b66229432afaa086e4a4334dbff` | `0x2b821f03` |
| analog `BOOT_SRAM` | 151,924 | `3adc27d32080428bfcdfc2d252fc27910658325c39c908977199ff6f0332d00d` | `a676e61239e92e9609343a3256ecc9a0b0d432673c7ce92b5dcc7ef3ff33304d` | `0xeeb0e94c` |

Normalized map hashes are
`23a08f3389c41a1669e5969cf40a97735aef19221eb685516a7f371b91bafdb2`
for USB and
`85a9c36a94512e1e6fe7c6f024e7e722347ed435e1abde56796a63c1cf6280bb`
for analog. Both pass `BOOT_SRAM` placement. Direct internal-flash
compatibility uses 136,996 of 131,072 bytes and fails by 5,924 bytes; under
D-036 this is recorded and non-gating, not confused with the accepted
QSPI-stored/SRAM-executed feature-capacity build.

Resolved Arm inspection places analog `AudioCallback` at `0x2400891c`, size
`0x32c0`, and `PublishPressureTargets` at `0x240011ac`, size `0x618`. The new
publication helper has one bounded four-Part loop containing one bounded
eight-slot loop, one `/127` float division outside the sample loop, and no
transcendental, allocation, I/O, lock, or unbounded call. Glassine's sample
path adds only a stable movement predicate or one scalar moving update.

## Listener result

The ignored Float32 stereo artifact
`artifacts/glassine-pressure-listener-20260803.wav` contains 816,000 frames at
48 kHz in the declared order: default-positive, exact neutral, then negative.
Its SHA-256 is
`713497f0bf264ad0a58da945be4c3b29b5bdbfff34b5f1dec69a5928998cea65`.
Each responsive cell moves pressure low to high to low. After an exact replay,
the listener's verdict was: **“seems fine.”** That passes the narrow question:
no click, zipper, unexpected pitch/body shift, or loss of Glassine identity was
reported, and the positive/negative comparison was acceptable.

## Gate disposition

| Gate | Disposition |
| --- | --- |
| Program mapping, defaults, and clamps | **Passed** |
| Phasine exact-neutral and accepted behavior | **Passed** |
| Modaline/Stringline bit identity | **Passed** |
| Glassine current, pending, held-start, and future-selection ownership | **Passed** |
| lifecycle and replacement invariance | **Passed** |
| finite bounds, monotonic convergence, exact stable state | **Passed** |
| one/eight-voice deterministic output, limiter, step, and cleanup | **Passed** |
| fixed host and Arm representation | **Passed** |
| stable and moving render cost | **Passed** |
| fresh and pressure callback cost | **Passed** |
| Release, ASan, and UBSan | **Passed — 17/17 each** |
| USB and analog `BOOT_SRAM` build, placement, and resolved path | **Passed** |
| direct internal-flash compatibility | **Failed — non-gating under D-036** |
| listener artifact | **Passed** |
| Seed3 hardware behavior or installation | **Not run — outside scope** |

## Decision

Accept one Program-owned Channel Pressure depth with typed Phasine brightness
and Glassine bow-force destinations on the host/static product surface. This
does not accept a general modulation matrix, does not establish Seed3 behavior,
and does not change either connected board. Seed 1 continues to run exact
source `e34ebe0`; the accepted route is deliberately uninstalled.

The next slice returns to a read-only product-surface inventory before another
implementation: choose one bounded synthesis relationship from actual Machine
gaps, freeze its musical purpose, ownership, smoothing, fixed storage,
eight-voice level/cost, and listener question, and keep hardware outside that
declaration.
