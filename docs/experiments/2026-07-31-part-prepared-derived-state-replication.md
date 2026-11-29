# Part-prepared derived state replication — 2026-07-31

## Question

Does the unchanged Part-prepared candidate materially reduce first-boundary
configuration work at 480 MHz while preserving the accepted render path, when
render cost is screened with paired control/candidate evidence rather than
three absolute host timings that can be defeated by a 0.045% scheduling or
thermal excursion?

This is a new experiment, not a reinterpretation of the rejected predecessor.
The predecessor remains failed at its declared absolute CC 18 gate. This
replication was declared before collecting any new paired, embedded, Cortex,
or device evidence.

## Frozen identities

- Control source: `ff995bc5f88c6fd8014a9fcaf86b5f364ca0e19c`
- Candidate source diff over the six implementation and regression files:
  `805368b80d22334f013517f61fc771bf15bc9bb1a4bedfe4b0fe307a650a7464`
- Accepted publication implementation:
  `1839199f7c8e90e9401f7f92d7e94be428a50221`
- Accepted PhaseFold DSP basis:
  `010446c2c1c6d444a7d7516f3ae58e68a6a3396b`
- Arm compiler: project-local GNU 15.2.1
- libDaisy:
  `9498417add4a4c76bc10737d5e9f43750a4da639` (`v8.1.0`)
- TinyUSB:
  `dae3f9a366bfcddbf9dcf1b48d7500286a849539` (`0.21.0`)
- Device: Seed3 serial `200364500000`, currently in STM32 ROM DFU
- Runtime: 480 MHz development profile, 48 kHz, 48-frame analog callback,
  four Parts, eight shared slots, USB MIDI

No implementation change is permitted after this declaration. Documentation
may record results, and generated build or capture artifacts remain outside
Git. A source-diff mismatch requires a new declaration.

## Candidate contract

The ownership, event-order, fixed-slot-layout, prepared-target, signal, and
real-time contracts in
[the predecessor](2026-07-31-part-prepared-derived-state.md) remain binding.
Each invalid Part performs envelope and filter preparation once. Voices retain
all evolving state and copy fixed-size prepared targets. No render equation,
smoothing recurrence, allocation rule, event bound, diagnostic definition, or
audio fixture changes.

## Replication gates

All of these must pass before firmware can be flashed:

1. Release and ASan/UBSan suites pass, including exact preparation,
   reset/reuse, mixed event order, pending replacement, panic, repeated
   targets, and finite extremes.
2. The standard WAV, complete DSP probe, and raw automation WAV retain hashes
   `6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f`,
   `64d705ea371095eed15f917a8316821d81857e8be397605900b16d34ea09da3d`,
   and `636e7b223fde15f2a34c5a18132d2b01db3747c3383f0a9b8b399ba838b4aac6`.
3. After one warm-up, five candidate setup processes retain checksum
   `14336.000976562` and have an outer median no greater than 311.279
   ns/boundary.
4. Control and candidate Release builds run five paired complete render
   rounds on the same host. Order alternates control/candidate then
   candidate/control. For eight stable, moving CC 17, and moving CC 18, the
   median of the five candidate/control ratios must be no greater than 1.01;
   both checksums remain `108.529350281`. This criterion is frozen before the
   paired run and does not discard individual measurements.
5. `sizeof(PreparedStructureParameters) == sizeof(StructureParameters)`, and
   `sizeof(PhaseFoldVoice)` plus `sizeof(VoiceSlot)` match control. Cortex-M7
   symbol bytes for `PhaseFoldVoice::Process`, `VoiceSlot::Process`, and
   `Engine::Render` match control after excluding symbol addresses and
   relocation metadata. The callback contains no envelope or oversampling
   `expf`, prepares each invalid Part's filter at most once, and introduces no
   allocation, I/O, lock, exception, retry, virtual dispatch, or unbounded
   loop.
6. USB, 480 MHz analog, and standalone images build. Their exact flash/SRAM
   use and hashes are recorded, and analog remains within the 131,072-byte
   direct internal-flash region.

## Hardware acceptance

If every replication gate passes, use the predecessor's hardware sequence
unchanged: verify exactly one internal-flash DFU target with serial
`200364500000`; flash the identified 480 MHz analog image once through the
guarded external-image path with byte-for-byte readback; reset normally;
verify enumeration and zero state; then run the 15-second one-, four-, six-,
and eight-slot holds, dense transition fixture, isolated CC 17 and CC 18
fixtures, exact 60-second broad fixture, and final panic reports.

All requested counts must occur and return to zero. Every render and complete
callback report must be at most 70%. `CC 99`, `CC 105`, `CC 106`, `CC 107`,
and `CC 114` remain unchanged at zero. The first 36-event report must be at
most 68% complete callback and at most 3% non-render work; its batch remains
36, sustained maxima remain 28, and the next group shows no backlog.

A clean performance miss is recorded without clock alternation. Any signal,
numeric, lifecycle, deadline, overflow, resynchronization, enumeration,
reset, or stuck-voice failure requires the exact read-back-verified 400 MHz
recovery image. Passing keeps the 480 MHz image as the development baseline;
it does not select a production clock or settle thermal and power work.

## Results

Release and ASan/UBSan passed, and all three signal hashes remained exact.
The five setup medians were 299.805, 306.316, 293.785, 304.688, and 291.504
ns/boundary with the exact checksum. Their **299.805 ns/boundary** outer
median was 27.765% below control and passed the 311.279 gate.

Five alternating paired render rounds produced these candidate/control
ratios:

| Pair | Eight stable | CC 17 | CC 18 |
| ---: | ---: | ---: | ---: |
| 1 | 1.013580 | 1.024570 | 1.008580 |
| 2 | 0.997038 | 0.998147 | 1.002131 |
| 3 | 1.012399 | 0.992096 | 1.007572 |
| 4 | 0.992798 | 1.015230 | 1.002563 |
| 5 | 1.004289 | 0.995011 | 1.002636 |
| Median | **1.004289** | **0.998147** | **1.002636** |

All three medians passed 1.01 and every process retained checksum
`108.529350281`. Host layout evidence was also exact for the render-bearing
objects: control/candidate sizes were 360/360 bytes for `PhaseFoldVoice` and
464/464 bytes for `VoiceSlot`; raw and prepared parameter values were both 60
bytes.

All embedded variants built. The 480 MHz analog image used 124,068 bytes of
flash, 28,292 bytes of primary SRAM, and 16,384 bytes of RAM_D2; its binary
SHA-256 was
`47c49163e83a4b5c641b5e38d9cb8dfaa3ca80a2b196a489d246cb6291c3512d`.
It left 7,004 bytes in the direct region. USB used 110,628 bytes of flash and
28,036 bytes of primary SRAM with binary hash
`a6431638d28d0bf227baf26ca4aae8ba4ad102b3fdb0e6eeb4cd917e7135a8d1`.
Standalone used 105,820 bytes of flash, 26,472 bytes of primary SRAM, and
16,384 bytes of RAM_D2 with binary hash
`cf231ba8311edcdcbe7b4ec03018d314625abb44ca0a367c03de5a23f37e7d42`.

The Cortex gate nevertheless failed. `PhaseFoldVoice::Process` retained its
exact 1,790 bytes at a relocated address, but the constant-propagated
`Engine::Render` changed from 6,160 bytes (`0x1810`) in control to 3,692 bytes
(`0x0e6c`) in the candidate. The Part-local prepared storage had expanded the
`Part` array ahead of diagnostics, changing render-visible member offsets and
permitting different LTO organization. A smaller render symbol is not enough
to satisfy a byte-identity requirement.

No firmware was flashed.

## Disposition

**Rejected at the Cortex identity gate.** The independently successful host,
signal, sanitizer, setup, object-layout, and image-fit results remain useful
evidence. A new predeclared successor may move prepared snapshots out of
`Part` and append them after all existing Engine render state, restoring every
legacy render-visible offset while retaining the same ownership and event
semantics. This replication does not authorize that change or a device run.
