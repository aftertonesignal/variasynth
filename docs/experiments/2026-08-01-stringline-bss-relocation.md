# Stringline BSS relocation — 2026-08-01

**Status:** host and static-placement candidate passed; Seed 1 hardware gate Not run

## Question

Can the eight 1,024-float Stringline delay lines move out of the initialized
catalog-engine aggregate and into a separate zero-initialized BSS pool, reducing
the boot-managed application payload by roughly 32 KiB without changing DSP,
lifecycle, runtime-memory safety, or the accepted BOOT_SRAM placement?

This is an image-layout correction, not a claim that runtime memory disappears.
The same 32,768 bytes remain in internal DTCM and remain caller-owned for the
lifetime of the engine. The desired change is from bytes copied as part of the
boot application payload to zero-initialized `NOLOAD` storage.

## Identity and baseline

- Source control: `8ce52d8`
- Toolchain: project-local Arm GNU 15.2.Rel1
- Backend/profile: analog codec/SAI, 480 MHz, 48 kHz, 48 frames, BOOT_SRAM,
  QSPI CRC attestation enabled, catalog engine enabled
- Build command: `make firmware-analog-boot-sram-two-structure`
- BIN: 191,364 bytes, SHA-256 `5b926560…ceb9`
- ELF SHA-256: `79d1e3b8…7aaf2`
- Normalized map SHA-256: `6923c79b…55fe`
- Placement: vector `0x24000000`, text `0x24000298`, data `0x20000000`
- DTCMRAM total: 71,052 bytes
- `.data`: 57,036 bytes
- `.bss`: 13,996 bytes
- `.dtcmram_bss`: 16 bytes
- Catalog adapter global `_ZN12_GLOBAL__N_1L6engineE`: 55,224 bytes in
  initialized data
- Host `sizeof(TwoStructureEngine)`: 55,352 bytes
- Host `sizeof(TwoStructureVoice)`: 5,768 bytes
- Worktree: clean before this predeclaration
- Hardware: not touched; Seed 1 continues to run the pre-fix catalog image
  identified in `HANDOFF.md`

The catalog BIN is only 5,244 bytes below the next 64 KiB attestation boundary.
Crossing it would expand the CRC-covered range from 196,608 to 262,144 bytes.
Relocation is therefore required before unrelated catalog work grows the image.

## Candidate boundary

1. Introduce a fixed `TwoStructureEngineStorage` containing exactly eight
   `StringlineDelayLine` arrays. Keep it a separate object rather than a member
   of `TwoStructureEngine` or `TwoStructureAnalogAdapter`.
2. Require callers to pass that storage into `TwoStructureEngine::Init`.
   Each slot receives exactly one line and retains only a non-owning pointer.
   The storage must outlive the initialized engine.
3. Delete engine copying so a copied engine cannot retain pointers into another
   owner's pool.
4. Declare one independent, aligned storage object beside the catalog adapter
   in `analog_main.cpp`. The linker, not a source annotation alone, must prove
   that symbol resides in `.bss`.
5. Keep `StringlineVoice::Start()` as the only activation-time line clear and
   retain the independently accepted single-clear behavior from `2d4eee0`.

No heap allocation, dynamic ownership, linker-script modification, external
memory, new dependency, or submodule change is permitted.

## Predeclared gates

### Type and ownership

- `sizeof(StringlineDelayLine) == 4,096` and
  `sizeof(TwoStructureEngineStorage) == 32,768` on both host and Cortex.
- Every one of eight slots receives a distinct line address.
- A default-constructed storage object is all-zero storage; engine copying is
  rejected at compile time.
- No render-reachable allocation, I/O, lock, exception, or unbounded loop is
  introduced.

### Behavioral

- All 9 host tests and all 9 ASan/UBSan tests pass.
- The 25 donor/recipient lifecycle matrix, pending note-off, pending panic,
  deterministic mixed render, Stringline contaminated restart, and finite
  corners remain green.
- The Stringline replacement checksum remains `105415.510434` and the
  single-clear timing distribution does not regress materially.

### Embedded placement

- USB, analog, and catalog BOOT_SRAM builds pass.
- BOOT_SRAM vector, text, writable regions, DMA buffers, and 32 KiB bootloader
  reservation remain valid under `verify-boot-layout.sh`.
- The catalog adapter and delay pool appear as separate resolved symbols; the
  pool is exactly 32,768 bytes in `.bss`, never `.data`.
- Initialized `.data` falls by at least 32,000 bytes and BIN size falls by at
  least 32,000 bytes. `.bss` grows by the declared pool size plus only explained
  alignment, while total DTCMRAM remains below 128 KiB.
- Two clean catalog links reproduce BIN, ELF, and normalized map identities.

### Hardware

Hardware is deliberately **Not run** in this slice. The relocated pool and the
single-clear correction will share one later Seed 1 checkpoint covering
attestation, ordinary note-off, all incompatible replacements, more-than-eight
note churn, eight-voice level, limiter behavior, `CC 103`, `CC 100`, fault
counters, final zero, and listening.

## Pass, fail, and rollback

**Pass:** every host and placement gate above succeeds, the image reduction is
explained by the resolved sections and symbols, and no DSP output or lifecycle
contract moves.

**Fail:** any line aliases another slot, any storage byte remains in initialized
data, total DTCMRAM exceeds its region, an output changes, or a build becomes
non-reproducible. Roll back the candidate and retain the accepted single-clear
source; do not compensate by weakening the boot verifier or CRC range.

**Inconclusive:** compiler or linker output cannot distinguish the pool symbol
from the engine aggregate. Add bounded map/symbol instrumentation before making
a placement claim.

## Candidate identity

- Source control: `de07f0b` (`engine: externalize Stringline delay storage`)
- Host: macOS 26.5.2 (25F84), arm64, Apple clang 21.0.0
- Embedded toolchain/profile: unchanged from the baseline above
- Worktree: clean after the source commit
- Hardware: **not touched**; Seed 1 still runs the pre-fix catalog image named
  in `HANDOFF.md`

`StringlineVoice` now retains a non-owning pointer to caller-owned
`StringlineDelayLine` storage. `TwoStructureEngineStorage` owns eight such
lines, and `TwoStructureEngine::Init` binds line `n` to voice slot `n`.
`StringlineVoice`, `TwoStructureVoice`, and `TwoStructureEngine` are
non-copyable so a copied object cannot retain a pointer into another owner.
The embedded caller declares the pool as a global object separate from the
engine; tests use explicit test-only owners so the production boundary is not
weakened for convenience.

## Host and behavioral observation

The fixed-storage assertions and host measurements are:

- `sizeof(StringlineDelayLine)`: 4,096 bytes
- `sizeof(TwoStructureEngineStorage)`: 32,768 bytes
- `alignof(TwoStructureEngineStorage)`: 32 bytes
- `sizeof(TwoStructureVoice)`: 1,680 bytes, down from 5,768
- eight resident voices: 13,440 bytes, down from 46,144
- `sizeof(TwoStructureEngine)`: 22,648 bytes, down from 55,352
- all eight host pool addresses are distinct and every sample is zero after
  default construction
- engine and voice copy construction and assignment are rejected at compile
  time

All 9 ordinary host tests and all 9 ASan/UBSan tests pass. That includes the
25 donor/recipient lifecycle matrix, pending note-off and panic, the
contaminated Stringline stop/restart comparison, deterministic mixed render,
finite parameter corners, allocator parity, and Performance publication.

Five complete replacement-benchmark runs used the unchanged fixture. No
failed or partial run was discarded; the cold first run remains in the record.
Every row retained checksum `105415.510434`.

| Run | Donor | Recipient | min ns | p50 ns | p95 ns | p99 ns | max ns |
| ---: | --- | --- | ---: | ---: | ---: | ---: | ---: |
| 1 | Modaline | Modaline | 334 | 875 | 1,041 | 1,083 | 12,917 |
| 1 | Modaline | Stringline | 375 | 458 | 1,166 | 1,209 | 19,000 |
| 1 | Stringline | Modaline | 125 | 208 | 375 | 417 | 2,500 |
| 1 | Stringline | Stringline | 166 | 250 | 375 | 375 | 3,709 |
| 2 | Modaline | Modaline | 416 | 500 | 542 | 583 | 2,208 |
| 2 | Modaline | Stringline | 417 | 500 | 542 | 583 | 1,250 |
| 2 | Stringline | Modaline | 125 | 208 | 209 | 250 | 292 |
| 2 | Stringline | Stringline | 166 | 209 | 250 | 291 | 1,208 |
| 3 | Modaline | Modaline | 375 | 417 | 459 | 500 | 10,791 |
| 3 | Modaline | Stringline | 375 | 458 | 459 | 500 | 12,584 |
| 3 | Stringline | Modaline | 125 | 167 | 209 | 209 | 250 |
| 3 | Stringline | Stringline | 166 | 208 | 250 | 292 | 1,292 |
| 4 | Modaline | Modaline | 333 | 417 | 417 | 459 | 1,250 |
| 4 | Modaline | Stringline | 375 | 417 | 459 | 459 | 3,625 |
| 4 | Stringline | Modaline | 125 | 167 | 209 | 209 | 3,000 |
| 4 | Stringline | Stringline | 125 | 208 | 250 | 250 | 8,250 |
| 5 | Modaline | Modaline | 292 | 375 | 417 | 542 | 7,042 |
| 5 | Modaline | Stringline | 334 | 417 | 459 | 500 | 8,000 |
| 5 | Stringline | Modaline | 125 | 167 | 209 | 250 | 7,750 |
| 5 | Stringline | Stringline | 125 | 208 | 250 | 250 | 7,708 |

Across stabilized runs 2–5, Stringline-to-Modaline retains the accepted
single-clear medians of 167–208 ns and p95 of 209 ns.
Stringline-to-Stringline retains medians of 208–209 ns; its 250 ns p95 remains
inside the accepted candidate's 209–250 ns range and differs by at most one
host-clock quantum. External ownership therefore adds no material replacement
cost. Host nanoseconds remain causal comparison evidence, not a Cortex load
claim.

The candidate retains exactly one 4,096-byte `memset` in the resolved
`TwoStructureVoice::StartFresh` Stringline branch, at `0x240021fe`. The pointer
is checked before that clear. There is no delay-line clear in `Stop()`.

## Embedded placement and reproducibility

USB, analog, and catalog BOOT_SRAM firmware builds pass. Two new build
directories configured independently with the predeclared catalog command
produced exact matching artifacts:

- BIN: 158,132 bytes, SHA-256
  `3038ef228e0534b06df892137bf5470d79c0378047b25823858a25550999957f`
- ELF SHA-256:
  `121e423899bb59078480611cc1c3b2a516be4b7634e0915c8585df1b3fe33cc4`
- normalized map SHA-256:
  `e6f489d165e0224a5bc79065093db3cdc6e301b395603c19dc7750171eb8b42d`
- padded attestation region: 196,608 bytes; expected CRC-32/ISO-HDLC
  `0xd7d6adbd`, independently matched by the repository tool and Ruby zlib

Both links pass `verify-boot-layout.sh sram` with vector `0x24000000`, text
`0x24000298`, data `0x20000000`, BSS `0x20005ee0`, 16-byte
`.dtcmram_bss` at `0x200115a4`, and entry `0x2401ae25`. The resolved sections
are:

| Quantity | Baseline | Candidate | Change |
| --- | ---: | ---: | ---: |
| BIN/application payload | 191,364 | 158,132 | -33,232 |
| `.data` | 57,036 | 24,268 | -32,768 |
| `.bss` | 13,996 | 46,788 | +32,792 |
| linker-reported DTCMRAM use | 71,052 | 71,092 | +40 |
| embedded engine symbol | 55,224 | 22,456 | -32,768 |
| separate delay-pool symbol | 0 | 32,768 | +32,768 |

The engine resolves as a 22,456-byte local-data symbol at `0x20000230` in
`.data`. The independent pool resolves as a 32,768-byte local-BSS symbol at
`0x20006680` in `.bss`. The extra 24 BSS bytes and 40 linker-accounted DTCM
bytes are bounded alignment and pointer-layout overhead; the application
remains at 54.24% of the 128 KiB DTCM region. The payload is now 38,476 bytes
below the next 64 KiB attestation boundary instead of 5,244 bytes below it.

## Gate disposition

| Gate | Disposition |
| --- | --- |
| Fixed storage size and alignment | **Passed** on host and Cortex |
| Distinct, zero-initialized lines | **Passed** by source and host regression |
| Non-copyable bound owners | **Passed** at compile time |
| Complete lifecycle and deterministic render | **Passed**, ordinary 9/9 |
| ASan/UBSan | **Passed**, 9/9 |
| Replacement checksum | **Passed**, exact across all five runs |
| Replacement timing | **Passed**, no material single-clear regression |
| USB and analog firmware | **Passed** |
| BOOT_SRAM static placement | **Passed** in two clean links |
| Exact BIN, ELF, and normalized-map reproduction | **Passed** |
| Pool separate from engine and in `.bss` | **Passed** by resolved symbols |
| Initialized data and BIN reduction | **Passed**, both exceed 32,000 bytes |
| Total DTCM below 128 KiB | **Passed**, 71,092 bytes |
| Seed 1 attestation, load, final zero, and listening | **Not run** |

## Disposition

The BSS relocation is accepted at the source, host, sanitizer, and static
placement gates. It preserves the exact rendered checksum and the accepted
single-clear lifecycle while removing 33,232 bytes from the boot-managed
application payload. Runtime storage has not disappeared: the eight lines
remain resident in DTCM for the engine's lifetime, now under explicit caller
ownership.

This is not yet hardware acceptance. The next hardware slice combines this
relocation with the lifecycle and single-clear corrections in one controlled
Seed 1 checkpoint. Any attestation mismatch, final-zero failure, audio defect,
fault-counter movement, or load-gate regression rejects the combined candidate
without weakening the storage boundary.
