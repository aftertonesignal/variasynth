# Part-prepared derived state — 2026-07-31

## Question

Can Variasynth derive immutable PhaseFold parameter math once per Part and
copy those prepared targets into voices, instead of repeating transcendental
setup per voice, while preserving exact signal and lifecycle behavior and
bringing the first 36-event callback safely below the 70% gate at 480 MHz?

The preceding
[conditional-skip candidate](2026-07-31-redundant-derived-configuration.md)
was correct but improved the frozen host setup benchmark only 8.196%, below
its 20% candidate-worth gate. It was fully reverted before firmware. This
successor changes ownership of immutable derived values rather than adding
more local branches.

## Identity and controls

- Predeclaration parent:
  `847cf02d7904e4545338cfc60b0561c6127467b3`
- Worktree before this record: clean
- Accepted publication implementation:
  `1839199f7c8e90e9401f7f92d7e94be428a50221`
- Accepted PhaseFold DSP basis:
  `010446c2c1c6d444a7d7516f3ae58e68a6a3396b`
- libDaisy:
  `9498417add4a4c76bc10737d5e9f43750a4da639` (`v8.1.0`)
- TinyUSB:
  `dae3f9a366bfcddbf9dcf1b48d7500286a849539` (`0.21.0`)
- Arm compiler: GNU 15.2.1, project-local pinned toolchain
- Device: Seed3 serial `200364500000`, currently in STM32 ROM DFU
- Programmed recovery bytes: exact read-back-verified 400 MHz image
  `105f3bfc0ab096cc4c57aafda0a0ece206f5fa4a20bbfa3a9ae33e3b5f274318`,
  not booted
- Rejected 480 MHz control image:
  `388d3ce05366723de6341b51ee5a3cddee2f07241e659552bc55d7a986a79fce`,
  127,868 bytes
- Fixed runtime: 480 MHz development profile, 48 kHz, 48-frame analog
  callback, four Parts, eight shared slots, USB MIDI

The exact first broad control measured 65% render, 6% non-render, and 71%
complete callback load with a batch of 36. The next 59 eight-voice reports
held 63–65% render and 65–67% callback load with batches of 28. `CC 106`,
`CC 107`, deadline misses, queue overflows, and resynchronizations remained
zero.

Frozen host controls:

| Control | Value |
| --- | ---: |
| Initial 36-event engine-setup outer median | 415.039 ns/boundary |
| Eight stable render outer median | 147.641 ns/frame |
| Moving CC 17 outer median | 165.655 ns/frame |
| Moving CC 18 outer median | 151.421 ns/frame |

The setup control checksum is `14336.000976562`; the render checksum is
`108.529350281`. Raw control hashes are
`abbf89e0ef95a5ee529d34fb92991028a52ab4044cff19b07b85c55b7e786214`
and `f9a0f518bb819f2d3a39e96305301114c7d02ea793c9c80daf8173a29ba305df`.

Required signal hashes remain:

| Signal | SHA-256 |
| --- | --- |
| Standard float WAV | `6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f` |
| Complete DSP probe | `64d705ea371095eed15f917a8316821d81857e8be397605900b16d34ea09da3d` |
| Raw automation WAV | `636e7b223fde15f2a34c5a18132d2b01db3747c3383f0a9b8b399ba838b4aac6` |

## Ownership contract

Each Engine Part retains its raw `StructureParameters` and owns one prepared,
immutable PhaseFold target snapshot. Preparation may contain clamped generic
targets, derived fold/warp/pan gains, envelope configuration, and TPT filter
target coefficients. It performs the existing formulas with the same float
operations and no new approximation. The prepared object owns no evolving
state.

Every voice remains the sole owner of oscillator phases, envelope stage and
level, filter integrators and coefficient smoothing, generic smoother currents
and counters, velocity and pitch smoothing, oversampling memories, ADAA
history, transition gain, and pending-note lifecycle. A pending cross-Part
start stores a value snapshot of its prepared targets; authoritative raw
state remains in the owning Part, and the pending copy cannot alias later
Part changes.

This differs from the rejected Part-owned trajectory experiments: no current
value, recurrence, filter state, envelope state, or time-varying physical
state is shared. Only immutable targets and coefficients derived from shared
Part parameters are prepared once.

### Pre-embedded layout clarification

Implementation review found that retaining both complete raw and prepared
objects in every pending slot would enlarge `VoiceSlot`, contradicting the
separate requirement that the accepted render layout remain exact. The final
candidate therefore keeps raw parameters only in their authoritative Part and
stores a value copy of the prepared targets in a pending slot. That prepared
copy is all the slot consumes; it cannot alias later Part changes, and final
publication still replaces it in event order.

`PreparedStructureParameters` is statically required to have the same size as
`StructureParameters`. Pan preparation stores the bounded lookup phase rather
than two table results, so the two equal-power table lookups remain cheap
per-voice target application while the envelope and filter transcendentals
move to Part preparation. The otherwise-unused raw field in `PhaseFoldVoice`
is retained as layout reserve for this candidate. These clarifications were
made before the final host gate sequence; no numerical threshold, fixture, or
signal requirement changed.

## Event-order contract

Each Part has one fixed validity flag:

1. Engine initialization prepares all four presets outside audio rendering.
2. A recognized staged CC mutates raw Part parameters and invalidates its
   prepared snapshot.
3. `NoteOn` prepares that Part first if invalid, then starts or retargets the
   selected slot with the resulting value snapshot.
4. `PublishPartParameterTargets` prepares each dirty Part if invalid, then
   applies its final snapshot to every matching active or pending slot.
5. Immediate `ControlChange` remains stage followed by publish.

This must preserve the accepted mixed ordering:

| Event order before one render | Required result |
| --- | --- |
| CC then note | Note starts from the staged target; existing voices receive it at final publication |
| Note then CC | Note starts from the prior target and receives the new target with its peers at publication |
| Several CCs, note, then CC | Note sees values staged before it; final publication applies the last values |
| Replacement then pending-Part CC | Pending start receives the final snapshot; old waveform remains independent |
| CC, panic, CC | Publication cannot regate or resurrect released or cancelled state |

Queue order, the 40-total/16-high-cost callback bounds, dirty-Part mask,
same-boundary publication, allocation, and diagnostics do not change.

## Allowed implementation

The candidate may:

- add plain-value envelope and TPT-filter configuration types and exact
  prepare/apply functions;
- add a `PreparedStructureParameters` value and one validity flag per Part;
- make `Engine::NoteOn` and publication ensure the latest Part snapshot;
- pass prepared values through `VoiceSlot`, including pending replacement;
- compute the sample-rate-only oversampling coefficient once in voice `Init`;
  and
- remove placeholder filter configuration from inactive reset when every
  active start applies a valid prepared snapshot before rendering.

It may not change parameter mapping, formulas, clamping, smoothing, note or
replacement allocation, DSP equations, event limits, diagnostics, sample
rate, block size, Part count, slot count, or the headroom threshold.

## Host and static gates

Stop and fully revert before firmware on any failure:

1. exact tests cover prepare equivalence, reset/reuse, repeated targets, mixed
   CC/note order, pending replacement, panic, and finite extremes;
2. Release and ASan/UBSan pass;
3. standard WAV, DSP probe, and raw automation hashes remain exact;
4. after one unrecorded warm-up, five setup processes retain the exact
   checksum and have an outer median at most **311.279 ns/boundary**, a 25%
   reduction from control;
5. three render passes stay at or below 149.117 ns/frame stable,
   167.312 ns/frame for CC 17, and 152.935 ns/frame for CC 18;
6. USB, 480 MHz analog, and standalone images build; exact flash/SRAM use and
   hashes are recorded; the analog image fits the 131,072-byte direct region;
7. `PhaseFoldVoice::Process` and `Engine::Render` Cortex bytes remain exact;
8. the callback contains no envelope or oversampling `expf` work, performs
   filter preparation at most once per invalid Part, and adds no allocation,
   I/O, lock, exception, retry, virtual dispatch, or data-dependent loop; and
9. every live and pending slot holds a valid prepared snapshot from the
   correct Part and event point.

Host nanoseconds are a candidate-worth screen, not a Cortex-cycle prediction.

## Hardware sequence and acceptance

Only after all preceding gates pass:

1. require exactly one internal-flash DFU target with serial
   `200364500000`;
2. flash the identified 480 MHz image once through the guarded external-image
   path and require byte-for-byte readback;
3. reset normally, verify `Variasynth Analog`, panic, and capture at least
   five zero-voice reports;
4. run unchanged 15-second one-, four-, six-, and eight-slot holds;
5. run the standard dense transition fixture;
6. run unchanged 15-second isolated CC 17 and CC 18 fixtures;
7. run the exact 60-second broad fixture including the first 36-event report
   and all sustained 28-event reports; and
8. panic and retain at least five final zero-voice reports.

Every requested count must occur and return to zero. All render and complete-
callback reports must be at most 70%. `CC 99`, `CC 105`, `CC 106`, `CC 107`,
and `CC 114` must remain zero. The first 36-event report has the stronger
candidate gate of at most **68% complete callback** and at most **3%
non-render work**; its batch remains 36, and sustained maxima remain 28 with
no backlog at the following group.

If the candidate passes, keep it running as the active 480 MHz development
baseline. A clean performance-only miss is recorded without automatic clock
alternation. Any signal, numeric, lifecycle, deadline, overflow,
resynchronization, enumeration, reset, or stuck-voice failure requires the
exact 400 MHz recovery image.

Acceptance does not select a production clock. Extended power/thermal work,
boot-layout expansion, analog ground isolation, and later Structures remain
separate gates.

## Results

The layout-corrected candidate passed Release and ASan/UBSan tests, including
exact prepare formulas, prepared-versus-direct primitive application, voice
reset/reuse, mixed same-boundary ordering, pending replacement, panic, and
finite adversarial transitions. Its three required signal artifacts retained
their frozen hashes exactly.

The final five-process setup screen retained checksum `14336.000976562` and
reported medians of 269.855, 289.062, 296.551, 295.246, and 295.086
ns/boundary. The outer median was **295.086 ns/boundary**, 28.901% below the
415.039 control and below the 311.279 gate.

The final registered render screen was:

| Run | Eight stable | CC 17 moving | CC 18 moving |
| ---: | ---: | ---: | ---: |
| 1 | 144.316 | 162.623 | 148.139 |
| 2 | 144.937 | 164.332 | **153.004** |
| 3 | 145.712 | 163.523 | 150.070 |

All values are ns/frame. Run 2 exceeded the predeclared 152.935 CC 18 ceiling
by 0.069 ns/frame, or 0.045%. The checksum remained `108.529350281`, the
other eight conditions passed, and a prior complete layout-corrected set had
passed all ceilings. None of those facts can convert this registered set into
a pass because the gate required every run to remain below its absolute
ceiling.

No firmware was built or flashed under this experiment after the miss.

## Disposition

**Rejected at the absolute host render gate.** The 28.901% setup improvement
is sufficiently material to justify a separately predeclared replication,
but this experiment does not authorize embedded or hardware work. The
replication freezes the source diff and replaces the thermally fragile
absolute render screen with paired control/candidate measurements plus exact
Cortex render-path identity; it does not relax any signal, lifecycle,
sanitizer, setup-worth, embedded, or Seed3 acceptance threshold.
