# Render-layout-preserving Part preparation — 2026-07-31

## Question

Can the proven Part-prepared configuration path preserve the complete accepted
Cortex render image by moving its new immutable snapshots and validity mask to
the tail of `Engine`, after every legacy render-visible member?

The predecessor passed exact signal, sanitizer, setup-worth, paired host
render, fixed voice/slot size, and image-fit gates, but failed its literal
`Engine::Render` byte-identity gate. It was not flashed. This successor is
declared before changing storage layout or collecting new evidence.

## Frozen basis and allowed change

- Accepted control: `ff995bc5f88c6fd8014a9fcaf86b5f364ca0e19c`
- Proven predecessor implementation diff:
  `805368b80d22334f013517f61fc771bf15bc9bb1a4bedfe4b0fe307a650a7464`
- Toolchain and dependency identities remain those recorded in
  [the replication](2026-07-31-part-prepared-derived-state-replication.md).
- Device remains Seed3 serial `200364500000` in STM32 ROM DFU.

The sole implementation delta from the proven predecessor is:

1. restore `Engine::Part` to its control layout of raw parameters followed by
   pitch bend;
2. place four fixed `PreparedStructureParameters` values and one four-bit
   validity mask after `previous_output_valid_`, at the tail of `Engine`; and
3. redirect initialization, invalidation, ensure, note start, and publication
   to that tail storage without changing event order or formulas.

No render source, Structure source, primitive source, test fixture, prepared
value, smoothing behavior, pending snapshot, Part allocation, diagnostic, or
hardware threshold may change. Existing member offsets through
`previous_output_valid_`, `sizeof(PhaseFoldVoice)`, and `sizeof(VoiceSlot)`
must equal control.

## Gates

Before flashing:

1. the implementation diff is limited to the declared Engine storage
   relocation plus documentation and any layout assertion needed to prove it;
2. Release and ASan/UBSan pass, and standard WAV, DSP probe, and raw automation
   hashes remain the three accepted exact values;
3. the five-process setup outer median remains at most 311.279 ns/boundary
   with checksum `14336.000976562`;
4. a complete three-run host render screen retains checksum
   `108.529350281` and its three-run outer medians do not exceed the frozen
   controls by more than 1%;
5. control and candidate Cortex bytes for `PhaseFoldVoice::Process` and the
   constant-propagated `Engine::Render` match exactly after extracting each
   symbol by its own address and size; no new render call, allocation, I/O,
   lock, exception, retry, virtual dispatch, or loop appears;
6. the callback performs no envelope or oversampling `expf` and prepares a
   filter at most once per invalid Part; and
7. USB, 480 MHz analog, and standalone images build, fit, and have exact
   flash/SRAM use and hashes recorded.

## Hardware acceptance

Passing every gate authorizes the exact hardware sequence and thresholds in
the replication: one guarded byte-verified flash of the identified 480 MHz
analog image, normal reset and enumeration, zero reports, 15-second
one/four/six/eight holds, dense transitions, isolated CC 17 and CC 18, exact
60-second broad fixture, and final panic reports.

All render and complete-callback reports remain at most 70%; fault counters
remain unchanged at zero; the first 36-event report is at most 68% complete
callback and 3% non-render; batch counts remain 36 then at most 28 without
backlog. Failure follows the same recovery rules. Passing keeps 480 MHz only
as the active development baseline.

## Results

The declared tail relocation was the only implementation change from the
proven predecessor. Release and ASan/UBSan passed, and the standard WAV, DSP
probe, and raw automation hashes remained exact. `PhaseFoldVoice` and
`VoiceSlot` retained their control sizes of 360 and 464 bytes. `Engine` grew
from 12,296 to 12,536 bytes, exactly 240 bytes for four prepared snapshots;
the validity mask fit existing tail padding.

The setup process medians were 307.293, 311.523, 307.129, 308.430, and
309.082 ns/boundary. Their **308.430 ns/boundary** outer median passed the
311.279 gate and was 25.687% below control. Three render runs had outer
medians of 148.935 ns/frame stable, 166.972 for moving CC 17, and 152.351 for
moving CC 18. All passed their 1%-over-control ceilings and retained the exact
checksum.

The final embedded artifacts were:

| Variant | Flash | Primary SRAM | RAM_D2 | Binary SHA-256 |
| --- | ---: | ---: | ---: | --- |
| USB | 110,900 | 28,020 | 0 | `89dfd735b1df30bf0c52bf786e0e5316c1d95ced9054b3e47858fcc40bd8ff81` |
| 480 MHz analog | 124,820 | 28,276 | 16,384 | `8a52f10eacf41e2fc1d65f74a248c5968b7f138f707a1b9981732564599e7ad9` |
| Standalone | 106,052 | 26,456 | 16,384 | `32b7ce2f9054ecc82fe955e7dda8563a0f806c64841422e03997d4b87754a12a` |

The analog image fit with 6,252 bytes free. Its ELF SHA-256 was
`35b0d40eeb96efe52b1d1a748c3a80b12783edaf46ec501dd88f9d9b79b126c4`.

Literal Cortex identity still failed. `PhaseFoldVoice::Process` retained all
1,790 bytes exactly, but constant-propagated `Engine::Render` was 3,820 bytes
versus 6,160 in control. Call-target extraction explains the reduction:

| Render-reachable target | Control | Candidate |
| --- | ---: | ---: |
| `PhaseFoldVoice::Process` | 4 | 4 |
| `memcpy` | 8 | 8 |
| `powf` | 2 | 2 |
| `expf` | 10 | **0** |
| `tanf` | 4 | **0** |

Cross-Part pending starts commit from `VoiceSlot::Process`, so their
configuration path is genuinely reachable from `Engine::Render`. Moving
envelope/filter preparation out of each voice therefore must remove those
calls from the render symbol; exact byte identity was incompatible with the
optimization being tested. No new call target appeared.

No firmware was flashed.

## Disposition

**Rejected at the literal Cortex byte gate.** All other gates passed. A final
separately declared audit may freeze this exact source and image, accept only
the observed strict-subset render call graph, and retain every device
threshold. This experiment itself does not authorize flashing.
