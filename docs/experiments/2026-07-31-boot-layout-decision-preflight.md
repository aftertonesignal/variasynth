# Boot-layout decision refresh — 2026-07-31

**Status:** CRC-attested `BOOT_SRAM` hardware matrix passed; matched
`BOOT_QSPI` phase pending; full D-019/D-022 decision remains open

## Question

After the standalone Machine 2 alpha and two host-only architecture slices,
do the exact 480 MHz direct, `BOOT_SRAM`, and `BOOT_QSPI` PhaseFold controls
still reproduce their accepted placement identities and normalized hot-path
code, and what is the smallest remaining hardware evidence needed to close
D-019/D-022 without displacing Seed 2's accepted Machine 2 alpha prematurely?

This is a read-only/build-only decision preflight. It does not enumerate,
reset, enter DFU, erase, program, drive, capture, or otherwise change either
Seed3. It cannot accept a layout by itself.

## Identity and controls

- Source parent: `e289a9c5d33cd70ba76699e70cdfde60eaac4fdd`
- Worktree: the documented boot-layout checkpoint, standalone Machine 2 alpha,
  typed seam, four-Part routing, and atomic four-Program host publication
- Compiler: project-local Arm GNU Toolchain 15.2.Rel1
- libDaisy: `9498417add4a4c76bc10737d5e9f43750a4da639`
- TinyUSB: `dae3f9a366bfcddbf9dcf1b48d7500286a849539`
- Backend/profile: analog codec/SAI, 480 MHz, 48 kHz, 48 frames, Release `-O3`
- Direct control: 124,820-byte BIN `8a52f10e…e7ad`, ELF `35b0d40e…26c4`
- `BOOT_SRAM` control: 124,700-byte BIN `381c555e…92e6`, ELF
  `0b572a0a…e06`
- `BOOT_QSPI` control: 124,700-byte BIN `1931b3ba…859`, ELF
  `50411f3e…e6d`
- Seed 1 remains normal on exact analog image `8a52f10e…e7ad`
- Seed 2 remains normal on exact standalone Machine 2 image `4c2fe60b…0d2`

## Build-only fixtures

1. Run the repository aggregate `firmware-boot-layout` target.
2. Require direct vector/text in internal flash, `BOOT_SRAM` vector/text in
   the 480 KiB execution region beginning `0x24000000`, and `BOOT_QSPI`
   vector/text in QSPI beginning `0x90040000`.
3. Require no boot-managed LOAD segment in internal flash, correct DTCMRAM or
   SRAM writable placement, 16 KiB DMA placement at `0x30000000`, stack at
   `0x20020000`, and no named overlap.
4. Require exact sizes and SHA-256 identities above. Any change stops the
   decision refresh for explanation.
5. Require normalized instruction/literal identity for
   `PhaseFoldVoice::Process`, `Engine::Render`, and analog `AudioCallback`.
6. Re-run `git diff --check` and confirm no device-facing command occurred.

### Rejected raw map identity and successor

The first aggregate build reproduced every BIN and ELF exactly and passed both
static layout verifiers plus all three normalized code comparisons. The raw
map hashes did not reproduce. A clean rebuild changed all three raw map hashes
again while leaving every BIN, ELF, placement value, and normalized code hash
unchanged.

Inspection identifies the cause: GCC LTO writes randomized temporary object
paths such as `/var/folders/.../T//cc4Tn3xZ.ltrans0.ltrans.o` throughout the
linker map. Those paths change on every clean link and are not present in the
final ELF identity. Therefore the raw map SHA gate is rejected as
non-reproducible metadata; it cannot serve as an exact artifact control.

Before another clean build, the successor is declared. Normalize only each
absolute randomized LTO temporary path and stem to
`<lto>/ltransN.o`, preserving its LTRANS partition number and all section,
symbol, address, size, archive, memory, and cross-reference text. Require the
normalized maps from two clean builds to match exactly for all three layouts.
The ELF-based verifier and exact BIN/ELF hashes remain the authoritative
placement and payload gates. Any normalized difference stops the refresh.

## Remaining decision evidence

Static identity can only preserve the candidates. Closing D-019/D-022 still
requires a separately authorized Seed 2 hardware comparison with a restorable
exact Machine 2 image:

1. preserve exact current Seed 2 normal identity and Machine 2 payload;
2. demonstrate Daisy-DFU and immutable ROM-DFU entry again;
3. program the exact `BOOT_SRAM` PhaseFold control, boot it, and run the full
   stable, dense, isolated CC 17/18, broad-automation, and return-to-zero
   matrix at the accepted analog 70% peak gates, using a declared audio route
   or recording that audible comparison remains unavailable;
4. run a bounded QSPI/SDRAM contention fixture outside rendering;
5. restore Daisy DFU, program the exact `BOOT_QSPI` control, and repeat the
   identical matrix including cold/warm boots and contention;
6. demonstrate one predeclared invalid or interrupted update recovery without
   relying on Daisy v6.4 QSPI upload as readback;
7. restore the exact Machine 2 alpha and re-prove its normal identity; and
8. choose `BOOT_SRAM` if it preserves the full headroom gate and its 480 KiB
   capacity plus remaining runtime memory are adequate. Choose `BOOT_QSPI`
   only if execute-in-place and contention also pass. Open a hybrid only if a
   measured QSPI failure identifies specific hot sections worth its added
   linker and recovery complexity.

The application-integrity mechanism must be declared before the next write.
The known Daisy v6.4 upload defect prevents calling either application byte-
for-byte read-back-verified. The previously predeclared cold-start CRC remains
available, but its value and cost must be weighed explicitly against the
operational recovery evidence rather than silently reinstated.

## Matched unchanged-image hardware phase predeclaration

This phase gathers the placement evidence that the current exact PhaseFold
images can provide without changing their source. It does not silently add the
previously rejected cold-start CRC, claim Daisy v6.4 QSPI upload as readback,
or force a destructive invalid-image experiment into the same session.

### Entry inventory

- Host: macOS 26.5.2 build 25F84
- Source parent: `e289a9c5d33cd70ba76699e70cdfde60eaac4fdd`
- Dirty worktree: the documented boot-layout, standalone Machine 2, typed
  seam, routing, and Performance-publication work; no commit or clean-tree
  claim
- Compiler: Arm GNU 15.2.1, project-local 15.2.Rel1 toolchain
- libDaisy: `9498417add4a4c76bc10737d5e9f43750a4da639`
- TinyUSB: `dae3f9a366bfcddbf9dcf1b48d7500286a849539`
- Daisy bootloader: v6.4 `dsy_bootloader_v6_4-intdfu-2000ms.bin`, 130,188
  bytes, SHA-256 `76296b6bd625e5e5dbeba2431619a0ed90ae2c0a3a99258df00a64a0b8b9ec35`
- Seed 1 protected witness: `Variasynth Analog`, USB serial
  `SEED1-USB-SERIAL`, macOS location `0x03113000`
- Seed 2 experiment board at entry: `Variasynth M2 Alpha`, USB serial
  `SEED2-USB-SERIAL`, macOS location `0x03114000`
- Seed 2 Daisy-DFU identity from the prior verified install: physical
  `dfu-util` path `3-1.1.4`, serial `SEED2-DFU-SERIAL`, QSPI application origin
  `0x90040000`; all three facts must be re-observed live before a write
- Entry inventory finds both Seeds in normal application mode and no DFU
  target.

The exact restorable Machine 2 image is
`build/firmware-machine2-boot-sram/variasynth_seed3.bin`, 83,516 bytes,
SHA-256 `4c2fe60b152086ddfb3630b2e2a6fc271835b82eb05cdff63e7e1a44e98cd0d2`.
It must reproduce immediately before its restore write.

### Weaker named application-integrity mechanism

The mechanism for this phase is **guarded-download operational attestation**:

1. immediately rebuild and statically verify the selected layout;
2. require the exact local BIN size and SHA-256 declared above;
3. bind the guarded writer to Seed 2's exact physical Daisy-DFU path and
   serial, QSPI origin `0x90040000`, selected layout, and Seed 1's live
   normal-mode serial witness;
4. require `dfu-util` to report a complete download and manifestation;
5. require one cold and two warm application boots to enumerate Seed 2 at
   normal serial `SEED2-USB-SERIAL` and location `0x03114000`; and
6. require the full matched MIDI matrix below, complete diagnostic frames,
   deterministic lifecycle counts, final zero voices, and no named fault-
   counter movement.

This is intentionally weaker than byte-for-byte readback or an application-
reported CRC. Passing it supports operational placement comparison only. The
installed-byte integrity gate remains **Inconclusive**, and neither image may
be called read-back-verified. Any incomplete download, wrong identity, failed
boot, missing diagnostic report, reset, non-finite behavior, or changed fault
counter stops the phase before the next layout.

### Fixed physical and programming sequence

Only Seed 2 changes state. Seed 1 stays connected and normal throughout.

1. From the running application, tap Seed 2 `RESET`; after releasing `RESET`,
   immediately press and hold Seed 2 `BOOT` during the Daisy bootloader grace
   period. Do not hold `BOOT` through `RESET`, which would select STM32 ROM
   DFU instead. Release `BOOT` only after live enumeration confirms `Daisy
   Bootloader` at the exact path and serial.
2. Run the repository guarded target for the selected exact image. A bare
   `dfu-util -D`, direct-internal writer, erase, or alternate address is not an
   allowed substitute.
3. Tap `RESET` without holding `BOOT`, observe normal enumeration, and perform
   the declared boot and MIDI fixtures.
4. Re-enter Daisy DFU through the same grace-period sequence before changing
   layout or restoring Machine 2.
5. After both candidates, deliberately hold `BOOT` through a Seed 2 reset and
   verify immutable STM32 ROM DFU at the same physical path with internal
   flash origin `0x08000000`. Plain-reset back to Daisy DFU, restore the exact
   Machine 2 `BOOT_SRAM` image through its guarded target, then verify the
   original normal product, serial, location, and clean panic response.

### Identical performance fixture

Both layouts use the same loose Seed 2, USB cable and port, analog codec/SAI
backend, 480 MHz clock, 48 kHz rate, 48-frame quantum, CoreMIDI product
`Variasynth Analog`, and command order. Seed 2 has no physical codec route in
this topology, so direct audio capture and listener comparison are recorded
as unavailable rather than inferred from MIDI telemetry.

After an indexed panic, run and retain separate raw logs for:

```sh
build/host/midi_probe --device "Variasynth Analog" --hold-seconds 15 --held-voices 1
build/host/midi_probe --device "Variasynth Analog" --hold-seconds 15 --held-voices 4
build/host/midi_probe --device "Variasynth Analog" --hold-seconds 15 --held-voices 6
build/host/midi_probe --device "Variasynth Analog" --hold-seconds 15 --held-voices 8
build/host/midi_probe --device "Variasynth Analog"
build/host/midi_probe --device "Variasynth Analog" --soak-seconds 15 --soak-controller 17
build/host/midi_probe --device "Variasynth Analog" --soak-seconds 15 --soak-controller 18
build/host/midi_probe --device "Variasynth Analog" --soak-seconds 60
build/host/midi_probe --device "Variasynth Analog" --panic
```

For each layout, record boot enumeration, active-slot and lifecycle results,
`CC 103` peak render, `CC 100` peak complete callback, `CC 98` complementary
non-render work, `CC 107` event-service evidence, and the starting and ending
values of `CC 99`, `CC 105`, `CC 106`, `CC 107`, and `CC 114`. Pass requires
at most 70% peak render and complete callback load, exact requested slot
counts, deterministic dense replacement, all releases observed, final zero
voices, and no fault-counter advance. Compare maxima and boot behavior; do
not compare averages alone.

### Explicitly deferred gates

The unchanged PhaseFold application initializes neither external QSPI as a
resource store nor external SDRAM, so it cannot generate representative
resource-read, sample-cache, or SDRAM traffic outside rendering. `BOOT_QSPI`
instruction fetch is measured by the matrix, but it is not a substitute for
that future contention condition. Representative external-memory contention
therefore remains **Not run** until a separately reviewed, identically built
fixture predeclares safe addresses, initialization, bounded background
traffic, and diagnostics.

Likewise, this phase proves deliberate entry to both DFU systems but does not
erase QSPI, write an invalid vector, or interrupt a live update. The invalid-
or-interrupted-update recovery gate remains **Not run** until a dedicated
guard and exact restore procedure are reviewed. No production layout choice
or Machine 2 integration follows from this phase alone.

## Gates

| Gate | Pass rule | Initial disposition |
| --- | --- | --- |
| Current-source static identity | All three accepted analog BIN/ELF identities and normalized map identities reproduce | **Passed** |
| Placement | Both boot layouts pass all section, LOAD, stack, DMA, and capacity checks | **Passed** |
| Hot-path identity | Three named normalized code bodies match across placements | **Passed** |
| Device isolation | No device enumeration or state-changing command occurs | **Passed** |
| D-019 placement decision | Full BOOT_SRAM/BOOT_QSPI performance, contention, integrity, and recovery evidence supports one choice | **Not run; cannot pass in this build-only slice** |
| Hybrid | A measured failure identifies exact hot sections and justifies custom placement | **Not opened** |

## Results

Two clean aggregate builds reproduce the exact accepted payload and ELF
controls:

| Placement | BIN bytes | BIN SHA-256 | ELF SHA-256 |
| --- | ---: | --- | --- |
| Direct internal | 124,820 | `8a52f10eacf41e2fc1d65f74a248c5968b7f138f707a1b9981732564599e7ad9` | `35b0d40eeb96efe52b1d1a748c3a80b12783edaf46ec501dd88f9d9b79b126c4` |
| `BOOT_SRAM` | 124,700 | `381c555ea73995627ed8e2fee483f3bfe74b8e0d47742e043500e423bb9092e6` | `0b572a0acca13488998a3afe075e47aa23b6fb8c981132eb64904c65a8470e06` |
| `BOOT_QSPI` | 124,700 | `1931b3ba59aeb2738ad6c424b9d7d9994890de0338c9a5bdecb7c85db0730859` | `50411f3e39116e873f12d965c873b8e67e6fcd35561ddcf431ec4a6864715e6d` |

The normalized maps also reproduce across both clean links: direct internal
`898ff893…9622`, `BOOT_SRAM` `3ed12883…70d`, and `BOOT_QSPI`
`2fa2f71b…9fc`. The verifier now reports that normalized identity rather than
the volatile raw-map SHA. Machine 2's current normalized map identity is
`e8a5e53a…3a0`; its BIN and ELF remain exact.

Both boot-managed static verifiers pass. `BOOT_SRAM` retains vector/text at
`0x24000000`/`0x24000298`, 28,276 writable bytes in DTCMRAM, and 16,384 DMA
bytes at `0x30000000`. `BOOT_QSPI` retains vector/text at
`0x90040000`/`0x90040298`, 28,276 writable bytes in SRAM, and the same DMA
placement. Neither contains an internal-flash application LOAD segment.

All three normalized code controls remain exact: PhaseFold process
`2fea85b6…3c6`, Engine render `91fe713e…d5b`, and analog callback
`36faf53f…5b7`. No device-facing command occurred. Static candidate identity
is therefore refreshed, but D-019/D-022 remains open exactly at the hardware
performance, contention, integrity, and recovery matrix declared above.

## Stop rules

Stop on any artifact drift, wrong linker/cache identity, internal-flash LOAD
segment, placement overlap, capacity failure, or normalized hot-path change.
Do not convert a static pass into a placement decision, and do not touch Seed
2 until the exact restore artifact, integrity method, fixture, and user-visible
physical sequence are predeclared.

## CRC-attested successor amendment

The user subsequently directed us to close the recurring application-integrity
uncertainty and establish stable deployment infrastructure. This amendment
supersedes the weaker guarded-download mechanism above for the next hardware
comparison. It does not rewrite the earlier build-only result or claim that a
device run has occurred.

### Topology and purpose

- Seed 1 remains the sole synthesis node and continues to host all four Parts
  and, after D-022 closes, the integrated Machine 2 Structure.
- Seed 2 is temporarily the recoverable boot-layout test board so Seed 1 stays
  untouched. Its eventual architectural role is the deferred effects/master
  node and sole final analog output, not a second synthesis node.
- Seed 2's current standalone Machine 2 alpha is a restorable audition and
  rollback image. The boot-layout comparison temporarily displaces it, then
  restores it until effects/master firmware exists.

### Integrity mechanism

Each analog boot-managed successor computes CRC-32/ISO-HDLC once after
`DaisySeed::Init` establishes memory-mapped QSPI and before `StartAudio`. The
covered range begins at QSPI application origin `0x90040000` and ends at the
next 64 KiB erase-sector boundary after the exact BIN. Both current candidates
therefore cover exactly 131,072 bytes: the complete image plus the expected
erased `0xff` tail of the second touched sector. Parameters are reflected
polynomial `0xedb88320`, initial value `0xffffffff`, and final XOR
`0xffffffff`.

The result is emitted repeatedly on MIDI channel 16 as marker CC 92 value 66,
then CRC chunks on CC 93--97. A host probe reconstructs the value and requires
three consecutive matching frames from an explicitly selected one-based
CoreMIDI source occurrence. The performance driver uses the same explicit
destination occurrence; it never silently selects the first duplicate product
name. Seed 1 emits no controller below CC 98, so it cannot create a valid
attestation frame. USB serial
`SEED2-USB-SERIAL` and location `0x03114000` must still identify Seed
2 in normal mode before a frame is accepted as device evidence.

The cold path lives in a separate `-fno-lto` platform translation unit with
16 bytes of explicitly initialized DTCMRAM `NOLOAD` state. Its only callers
are `main`: initialization immediately after `hardware.Init`, and a bounded
six-message pump after `tud_task` and the ordinary diagnostic pump. Neither
function is reachable from `AudioCallback` or `Engine::Render`. Direct-flash
builds compile the feature out and retain their exact accepted identity.

This is still not byte-for-byte readback. A match establishes the declared
131,072-byte region with 32-bit CRC error-detection strength. A marker of zero,
mismatch, incomplete frame, missing frame, wrong USB identity, failed boot, or
loss of Daisy or immutable ROM DFU recovery stops the run.

### Exact successor controls

Two independent clean links reproduce these identities exactly:

| Placement | BIN bytes | BIN SHA-256 | ELF SHA-256 | Padded CRC-32 |
| --- | ---: | --- | --- | --- |
| Direct internal control | 124,820 | `8a52f10eacf41e2fc1d65f74a248c5968b7f138f707a1b9981732564599e7ad9` | `35b0d40eeb96efe52b1d1a748c3a80b12783edaf46ec501dd88f9d9b79b126c4` | not instrumented |
| `BOOT_SRAM` successor | 126,132 | `85d6dd22f397fea333c75c84a3620a31ee5a2b479c27b7cf726382f0127a5a82` | `da30ec8742d5eaefdaa60a581bf20a5bec6bb68d06d93294afc8d7770df14ecf` | `42f3c2ad` |
| `BOOT_QSPI` successor | 126,124 | `603cf5bd625362c49ad8dc2cf8d60c2abe5068d3da08454f809c4028fb116cc8` | `f1718a582fa7abed2dbc07d10beeb4df2d7b32f036b0f271c08402d6875fbf80` | `419f395f` |

The expected MIDI values are:

| Placement | CC 92 | CC 93 | CC 94 | CC 95 | CC 96 | CC 97 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `BOOT_SRAM` | 66 | 45 | 5 | 79 | 23 | 4 |
| `BOOT_QSPI` | 66 | 95 | 114 | 124 | 12 | 4 |

The host CRC tool passes the `123456789` standard vector and agrees with an
independent `zlib.crc32` calculation for both padded payloads. Release and
ASan/UBSan host suites pass all nine tests; the DSP probe and `git diff
--check` pass. Both layout verifiers pass, including the new 16-byte DTCMRAM
section and its non-overlap. Normalized hot-path identities remain exactly the
accepted controls: PhaseFold `2fea85b6…3c6`, Engine render `91fe713e…d5b`, and
analog callback `36faf53f…5b7`.

Static placement is:

| Property | `BOOT_SRAM` | `BOOT_QSPI` |
| --- | --- | --- |
| application storage | QSPI `0x90040000` | QSPI `0x90040000` |
| vector/text execution | SRAM `0x24000000` / `0x24000298` | QSPI `0x90040000` / `0x90040298` |
| ordinary writable data | DTCMRAM `0x20000000` | SRAM `0x24000000` |
| attestation state | DTCMRAM `0x20006e74`, 16 bytes | DTCMRAM `0x20000000`, 16 bytes |
| audio DMA | RAM_D2 `0x30000000`, 16,384 bytes | RAM_D2 `0x30000000`, 16,384 bytes |
| internal-flash application LOAD | none | none |

No device-facing command occurred while implementing or verifying this
successor. Both boards remain in their entry normal modes.

### Next bounded hardware phase

1. Re-observe both normal USB identities and absence of DFU.
2. Enter only Seed 2 into Daisy DFU through its post-reset grace period and
   verify path `3-1.1.4`, serial `SEED2-DFU-SERIAL`, QSPI alternate 0, and Seed 1's
   simultaneous normal witness.
3. Run the guarded `BOOT_SRAM` preflight and exact write for
   `85d6dd22…5a82`; plain-reset and verify Seed 2's normal USB identity plus
   three consecutive `42f3c2ad` frames on each of three boots.
4. Run the matched PhaseFold MIDI/headroom matrix against Seed 2 only.
5. Re-enter Daisy DFU, program exact `BOOT_QSPI` `603cf5bd…6cc8`, and repeat
   the same three-boot attestation and performance matrix for `419f395f`.
6. Deliberately re-prove immutable ROM DFU, return to Daisy DFU, restore exact
   Machine 2 `4c2fe60b…0d2`, and verify its original normal identity and clean
   panic state.

The first physical request is only the Seed 2 Daisy-DFU grace sequence. No
erase, direct-internal writer, bare `dfu-util` command, or Seed 1 state change
is part of this phase.

## CRC-attested BOOT_SRAM hardware result

The guarded preflight re-established exactly one Daisy DFU target at path
`3-1.1.4`, serial `SEED2-DFU-SERIAL`, alternate 0 with QSPI application origin
`0x90040000`, while Seed 1 remained normal at serial
`SEED1-USB-SERIAL` and unchanged session `5858252788474`. Preflight-
only mode rebuilt and reverified exact payload `85d6dd22…5a82`, printed
expected CRC `42f3c2ad`, and performed no write. The subsequent guarded command
erased and downloaded exactly 126,132 bytes at `0x90040000` and left Seed 2 in
Daisy DFU until the declared reset.

Three independent application boots returned Seed 2 as `Variasynth Analog`
at exact normal serial `SEED2-USB-SERIAL` and location `0x03114000`.
Their session IDs were `6369382773952`, `6370857914601`, and
`6371336386535`. On every boot, three consecutive frames from matching
CoreMIDI source occurrence 2 reconstructed exact CRC `42f3c2ad`. No DFU target
remained after any application boot. This passes the declared 131,072-byte
QSPI application-region integrity check and repeatable BOOT_SRAM startup gate;
it remains CRC attestation rather than byte-for-byte readback.

The repository gained an explicit one-based duplicate-device selector in both
the MIDI sender and receivers. The analog diagnostic receiver binds Seed 2's
second source, retains every raw CC 98--127 frame, rejects incomplete reports,
and summarizes the named maxima and fault-counter start/end values. An idle
screen produced six complete reports, no incomplete report, zero voices, 1%
render and callback, and zero fault counters.

The matched BOOT_SRAM performance result is:

| Fixture | Complete reports | Voices | CC 103 render | CC 100 callback | CC 98 non-render | Queue / batch | Fault movement |
| --- | ---: | ---: | ---: | ---: | ---: | --- | --- |
| held 1 | 22 | 1 | 8% | 8% | 0% | 4 / 4 | none |
| held 4 | 22 | 4 | 28% | 28% | 0% | 4 / 4 | none |
| held 6 | 22 | 6 | 40% | 41% | 1% | 6 / 6 | none |
| held 8 | 22 | 8 | 53% | 54% | 1% | 8 / 8 | none |
| dense replacement | 11 | 8 | 56% | 56% | 1% | 8 / 4 | none |
| isolated CC 17, 15 s | 22 | 8 | 59% | 60% | 2% | 12 / 12 | none |
| isolated CC 18, 15 s | 21 | 8 | 57% | 59% | 3% | 12 / 12 | none |
| broad CC 17--23, 60 s | 66 | 8 | 64% | 67% | 3% | 32 / 32 | none |
| final panic/zero | 5 | 0 | 1% | 2% | 0% | 32 / 4 | none |

Every fixture selected destination occurrence 2, produced zero incomplete
diagnostic reports, released to zero voices, and retained CC 99, 105, 106,
107, and 114 at zero. The broad worst case remains below both 70% gates with
3% complete-callback margin beyond its 67% peak. Seed 2 has no codec wiring in
this temporary topology, so direct audio capture and listening remain
unavailable rather than inferred from telemetry.

Raw ignored artifacts and SHA-256 identities are:

| Artifact | SHA-256 |
| --- | --- |
| `artifacts/boot-sram-attested-idle-midi.log` | `e1928d5b15bccd522b2861c6a0863e44a02fa65174900f9d84ff0fd884aa9a04` |
| `artifacts/boot-sram-attested-hold1-midi.log` | `6855966b5ba0346e88b72d4eb35c36fa6718e66d7d032f3d119d47cdb5170bdd` |
| `artifacts/boot-sram-attested-hold4-midi.log` | `82e303fd2725329ef0e05c648fba9ee11240a991e478c928be3d449400fa9b42` |
| `artifacts/boot-sram-attested-hold6-midi.log` | `15e707ff38aa7c6de71c4a79ab376b30d66639cb968bb5cb7affd01bc41b816f` |
| `artifacts/boot-sram-attested-hold8-midi.log` | `65f32c1ad2941da8162c2ff48b09dd5dc027cbf3543339a5d3857c7b401c937b` |
| `artifacts/boot-sram-attested-dense-midi.log` | `53ef0a8e71e6d1d5282a2d30a35ee72cb7713dbe0fda03cfaf50c70de1c7618a` |
| `artifacts/boot-sram-attested-cc17-midi.log` | `b9c839b18a7fa78fdd26c634ce0ccc5a2b53aa0aa7eb4ed3473ff9d6dc292e55` |
| `artifacts/boot-sram-attested-cc18-midi.log` | `67f3e6ba0f458258ffde75edefd6b71c7da5b143e3ed6a21fe71e931bad13e1e` |
| `artifacts/boot-sram-attested-broad60-midi.log` | `6cb35dcc9f7d7ace1a7a0a8b3fe29985e0f8f075c5d41aa2c2fafe66f53258c2` |
| `artifacts/boot-sram-attested-final-zero-midi.log` | `12adb234d9abedef72c45f63d951cd58f02aaed8de528c1b00484836a631b379` |

`BOOT_SRAM` therefore passes this phase's storage, boot, lifecycle, hot-path,
and performance gates. It is the leading selection but is not chosen until
the identically instrumented `BOOT_QSPI` matrix supplies the direct comparison
and recovery is re-proved. Seed 2 currently remains normal on the attested
BOOT_SRAM image; Seed 1 remains normal and untouched.

## CRC-attested BOOT_QSPI hardware result

### Entry state and unrecorded successor identity

Entry inventory found both Seeds in normal application mode with no DFU
target. Seed 1 was `Variasynth Analog` at serial
`SEED1-USB-SERIAL`, present exactly once. Seed 2 was `Variasynth
Analog` at serial `SEED2-USB-SERIAL`, location `0x03114000`, running
the attested `BOOT_SRAM` successor.

Before any device action, a third independent clean link reproduced the exact
`BOOT_QSPI` successor: 126,124 bytes, BIN `603cf5bd…16cc8`, ELF
`f1718a58…5fbf80`, host-computed padded CRC `0x419f395f` over 131,072 bytes,
and the predeclared frames CC 92=66, 93=95, 94=114, 95=124, 96=12, 97=4. The
placement verifier reported vector `0x90040000`, text `0x90040298`, writable
`.data` in SRAM `0x24000000`, 16-byte DTCMRAM attestation state, 16,384 DMA
bytes at `0x30000000`, and no internal-flash application LOAD segment. Release
host suites passed all nine tests.

**Observed:** the successor table earlier in this record fixes BIN, ELF, and
CRC but never recorded a normalized map identity, so no prior value existed to
compare. This link produced `BOOT_QSPI` normalized map
`af2de1b28af3209cbcf2a9ee6bdc1078b18126d75ac50335bd340d56c7910f8d`. It is
recorded here as a first observation, not as a reproduced control. The
`2fa2f71b…9fc` value earlier in this record belongs to the superseded
pre-attestation `1931b3ba…859` candidate and must not be quoted for the
successor.

### Two guard refusals observed before the write

Both were no-write and left the board untouched.

1. **Wrong payload hash.** A deliberately zeroed `APPLICATION_SHA256` was
   refused with "Application SHA-256 does not match the predeclared payload."
   The refusal occurred after the rebuild and layout verification but before
   the `ioreg` witness check and before any DFU enumeration.
2. **Wrong DFU mode.** The first grace-period attempt landed in immutable
   STM32 ROM DFU rather than the Daisy bootloader: serial `200364500000`,
   `alt=0 @Internal Flash /0x08000000/16*128Kg`, plus the `@Option Bytes`
   alternate. With the correct payload hash supplied, the guard still refused
   with "Expected exactly one physical Daisy-bootloader DFU device and one
   QSPI target at 3-1.1.4."

**Inference:** refusal 2 is the live counterpart of the previously recorded
synthetic absent-Daisy-target check. It matters because the payload is linked
for execution at `0x90040000`; an unguarded write to the offered internal-flash
alternate would have destroyed the Daisy bootloader and installed an image that
cannot execute where it landed. The hardcoded per-script destination and the
target-class proof from the listing text are what prevent that.

### Programming and three-boot attestation

The retried grace-period sequence produced exactly one DFU target: path
`3-1.1.4`, serial `SEED2-DFU-SERIAL`, `alt=0`,
`@Flash /0x90000000/64*4Kg/0x90040000/60*64Kg/0x90400000/60*64Kg`, with no ROM
serial and no internal-flash alternate present, while Seed 1 remained normal
and present exactly once. The guarded preflight then passed with no write.

The guarded command erased and downloaded exactly 126,124 bytes at
`0x90040000` and reported `File downloaded successfully`. As with `BOOT_SRAM`,
`dfu-util` printed no explicit manifestation line; complete erase plus complete
download is the same evidence level accepted for the `BOOT_SRAM` write.

Three independent plain-reset application boots each returned Seed 2 as
`Variasynth Analog` at serial `SEED2-USB-SERIAL` and location
`0x03114000`, with no DFU target remaining:

| Boot | session ID | Attestation frames |
| --- | --- | --- |
| 1 | `6485817971458` | 3 × `0x419f395f` |
| 2 | `6487520099240` | 3 × `0x419f395f` |
| 3 | `6488594559390` | 3 × `0x419f395f` |

Distinct session IDs establish three genuine power-on cycles rather than one
boot sampled three times. On every boot the Seed 1 occurrence timed out with
zero matching frames, confirming the protected board cannot forge an
attestation frame. The device occurrence was re-derived from the attestation
on each boot rather than carried forward.

**Observed:** the declared 131,072-byte QSPI application-region integrity check
and the repeatable `BOOT_QSPI` startup gate both pass. **Unresolved:** this
remains CRC attestation, not byte-for-byte readback; the Daisy v6.4 upload
defect is unchanged.

### Matched performance matrix

Identical board, USB cable and port, analog codec/SAI backend, 480 MHz clock,
48 kHz rate, 48-frame quantum, destination occurrence, and command order as the
`BOOT_SRAM` matrix. Seed 2 has no codec route in this topology, so direct audio
capture and listener comparison remain **unavailable** rather than inferred
from telemetry.

| Fixture | Reports | Voices | CC 103 render | CC 100 callback | CC 98 non-render | Queue / batch | Fault movement |
| --- | ---: | ---: | ---: | ---: | ---: | --- | --- |
| idle | 10 | 0 | 2% | 5% | 3% | 4 / 4 | none |
| held 1 | 24 | 1 | 12% | 18% | 6% | 4 / 4 | none |
| held 4 | 22 | 4 | 30% | 37% | 7% | 4 / 4 | none |
| held 6 | 22 | 6 | 42% | 49% | 6% | 6 / 6 | none |
| held 8 | 22 | 8 | 55% | 62% | 6% | 8 / 8 | none |
| dense replacement | 18 | 8 | 58% | **76%** | 17% | 8 / 4 | none |
| isolated CC 17, 15 s | 22 | 8 | 61% | **73%** | 11% | 12 / 12 | none |
| isolated CC 18, 15 s | 22 | 8 | 59% | **73%** | 13% | 12 / 12 | none |
| broad CC 17--23, 60 s | 70 | 8 | 68% | **85%** | 17% | 32 / 32 | none |
| final panic/zero | 10 | 0 | 2% | 4% | 2% | 32 / 4 | none |

Every fixture produced zero incomplete diagnostic reports, the exact requested
slot count, a clean return to zero voices, and `CC 99`, `CC 105`, `CC 106`,
`CC 107`, and `CC 114` at zero on both the first and last complete report.

### Direct comparison against the BOOT_SRAM matrix

| Fixture | SRAM render | QSPI render | SRAM callback | QSPI callback | SRAM non-render | QSPI non-render |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| held 1 | 8% | 12% | 8% | 18% | 0% | 6% |
| held 4 | 28% | 30% | 28% | 37% | 0% | 7% |
| held 6 | 40% | 42% | 41% | 49% | 1% | 6% |
| held 8 | 53% | 55% | 54% | 62% | 1% | 6% |
| dense replacement | 56% | 58% | 56% | 76% | 1% | 17% |
| isolated CC 17 | 59% | 61% | 60% | 73% | 2% | 11% |
| isolated CC 18 | 57% | 59% | 59% | 73% | 3% | 13% |
| broad CC 17--23, 60 s | 64% | 68% | 67% | 85% | 3% | 17% |

**Observed:** four `BOOT_QSPI` fixtures exceed the 70% complete-callback gate.
The declared worst case misses by 15 points. Render load remained below 70% in
every fixture and `CC 106` never advanced.

**Inference:** the cost is not distributed evenly. Render grew by 2--4 points
while complementary non-render callback work grew from 3% to 17%, roughly a
factor of 5.7. The render loop is small, hot, and remains effectively resident
under execute-in-place; the cold periphery serviced once per callback -- USB
service, diagnostic snapshot publication, and output copying -- pays QSPI
instruction fetch on every block. `BOOT_SRAM` executes from SRAM and pays
neither cost.

**Inference:** this also argues against opening a hybrid on present evidence. A
hybrid is normally justified when a small hot region can be pinned to fast
memory. Here the hot region is already adequate and the expensive surface is the
cold periphery, which is a larger and less maintainable set to pin.

**Unresolved and load-bearing:** `CC 103` peaked at 68% and `CC 106` never
advanced, so a render-only reading of this matrix would have scored
`BOOT_QSPI` a pass. Only `CC 100` exposes the failure. This is the concrete
case for the `AGENTS.md` rule that analog mode requires both the render and the
complete-callback gate, and it should be cited whenever a future placement,
backend, or Structure change is judged.

### Recovery and restoration

Immutable STM32 ROM DFU was deliberately re-proved after QSPI execution at the
same physical path `3-1.1.4`, with `alt=0 @Internal Flash /0x08000000` and the
`@Option Bytes` alternate present, ROM serial `200364500000`, and no Daisy
serial. A plain reset then returned the board to Daisy DFU at the expected QSPI
alternate. Seed 1 remained normal and present exactly once throughout both
transitions.

The Machine 2 alpha rebuilt to its exact accepted identity immediately before
its restore write: 83,516 bytes, BIN `4c2fe60b…d0d2`, ELF `08016add…a5e0`,
normalized map `e8a5e53a…3a0`, vector `0x24000000`, text `0x24000298`, entry
`0x2400c961`. The `machine2` target does not pass `VARIASYNTH_QSPI_ATTESTATION`,
so the attestation feature compiles out and the accepted alpha identity is
unchanged by its presence in the tree.

The guarded restore erased and downloaded exactly 83,516 bytes at
`0x90040000`. A plain reset returned Seed 2 as `Variasynth M2 Alpha`, PID
`0x401A`, VID `0xCAFE`, location `0x03114000`, session `6506098707381`, with no
DFU target remaining. A four-Part panic left `CC 102` at zero voices with every
named fault counter at zero.

**Unresolved:** Machine 2 predates the attestation feature and its target
compiles it out, so its installed bytes carry no CRC evidence. Its restoration
rests on enumeration identity and behaviour only, which is the same standard
under which the alpha was originally accepted but weaker than the evidence
available for either PhaseFold candidate.

### Diagnostic tooling correction found during closure

The closing Machine 2 panic capture failed the analog receiver's gate. The raw
log shows controllers 99--127 with no CC 98: Machine 2 runs the USB-audio
backend and emits the 29-message report, so the analog-only receiver correctly
rejected the frame shape. This was a receiver limitation, not a device fault;
the required evidence (`CC 102` = 0 voices, all fault counters zero) was present
in the raw log.

The receiver was subsequently generalized to accept both report shapes behind a
required `--backend usb|analog` selector and renamed `diagnostic_probe`. The
selector is required because the two reports overlap in controller number but
not in meaning -- `CC 100` is complete-callback load in analog mode and audio
FIFO depth in USB mode. Observing `CC 98` while USB is selected now fails the
capture, because the remaining 99--127 would otherwise form a structurally
complete report with silently mislabelled fields; the opposite mismatch already
failed safely by never starting a report. All fixtures in the matrices above ran
under the former `analog_diagnostic_probe`, which is equivalent to
`diagnostic_probe --backend analog`.

### Raw artifacts

| Artifact | SHA-256 |
| --- | --- |
| `artifacts/boot-qspi-attested-idle-midi.log` | `54aab69a6358317bd06e56f7535fb1cde2dc5bd2ce7d08cec287587aea2060c9` |
| `artifacts/boot-qspi-attested-hold1-midi.log` | `63f60af51fb378056ed9b2ba35de4ac6012a356d29a4db6a21bb765a1087056c` |
| `artifacts/boot-qspi-attested-hold4-midi.log` | `15a5462eb0dcd8958e13fc8593e7116e1e3313e36603325903fb5698d414d1ce` |
| `artifacts/boot-qspi-attested-hold6-midi.log` | `ca2b2aec660d99c3c1fb97086444b7132100bdfd6d3597f5ce18dac533af84fb` |
| `artifacts/boot-qspi-attested-hold8-midi.log` | `1924f3639c405ee611dcf73b89b59632033b127c0772a7d0522c2edf7affcb04` |
| `artifacts/boot-qspi-attested-dense-midi.log` | `4fc611670b4afa5ca6dc2e1a0ea71a625a33408bf1c54e973a738f9336a0e2f3` |
| `artifacts/boot-qspi-attested-cc17-midi.log` | `d48bcf3b4c1d5fe9c07398041fcfad0fcdc40b08deb184fb3108e991923894f8` |
| `artifacts/boot-qspi-attested-cc18-midi.log` | `e744efd6245f61d81fea33ea9a401947c51fcef10571abdf1bcf81bd7142638f` |
| `artifacts/boot-qspi-attested-broad60-midi.log` | `42c3862ce3a4993a5e4f502daa7b3919acbd8e19124291ee972b00af16c98e16` |
| `artifacts/boot-qspi-attested-final-zero-midi.log` | `872db2467682c3adc11423d467871da4c47411d04e9d0ec33e3f66a404cda60d` |

## Matched-comparison gate disposition

| Gate | Pass rule | Disposition |
| --- | --- | --- |
| `BOOT_QSPI` payload identity | Exact BIN/ELF and host CRC reproduce before the write | **Passed** |
| `BOOT_QSPI` storage integrity | Three boots × three consecutive `0x419f395f` frames | **Passed** |
| `BOOT_QSPI` repeatable startup | Three distinct sessions at the exact serial and location | **Passed** |
| `BOOT_QSPI` render load | `CC 103` at most 70% in every fixture | **Passed** (peak 68%) |
| `BOOT_QSPI` complete-callback load | `CC 100` at most 70% in every fixture | **Failed** (76/73/73/85%) |
| `BOOT_QSPI` lifecycle and faults | Exact slot counts, return to zero, no counter movement | **Passed** |
| `BOOT_SRAM` / `BOOT_QSPI` matched comparison | Identical fixture set run on both layouts | **Passed** |
| Audible comparison | Direct capture and listening on both layouts | **Not run** (Seed 2 has no codec route) |
| ROM-DFU recovery after QSPI execution | Immutable ROM DFU re-entered at the exact path | **Passed** |
| Machine 2 restoration | Exact rebuild, guarded write, original identity, clean panic | **Passed** |
| Representative external-memory contention | Separately reviewed fixture with declared safe addresses | **Not run** |
| Invalid or interrupted update recovery | Dedicated guard and exact restore procedure | **Not run** |
| D-019 placement decision | Full evidence supports one choice | **Open** (see below) |
| Hybrid | Measured failure identifies exact hot sections | **Not opened** |

## Disposition

`BOOT_QSPI` is **rejected** as the application execution placement. It failed
the predeclared 70% complete-callback gate on four of eight performance
fixtures, including the declared worst case by 15 points, under a fixture set
identical to the one `BOOT_SRAM` passed with 3 points of margin.

`BOOT_SRAM` is the **selected placement candidate**. It passes every gate in
its matched matrix, retains the exact normalized hot-path code identities, and
executes from SRAM without paying QSPI instruction fetch on the cold callback
periphery.

D-019 and D-022 are **not closed** by this result. Two predeclared gates remain
**Not run**: representative external-memory contention, and invalid or
interrupted update recovery. Contention is no longer decision-relevant between
these two candidates, because it can only add cost to the layout that already
failed and `BOOT_SRAM` does not fetch instructions across QSPI at all; that is
a reasoned deferral and not a pass. Invalid-update recovery remains a genuine
prerequisite for calling any boot-managed deployment production-ready, and the
Machine 2 restoration performed here is a routine guarded write rather than a
recovery from a corrupted or interrupted state.

The hybrid path remains **not opened**, and this result weakens rather than
strengthens the case for it.

## Stop rules honoured

The 70% gates were frozen before the run and are not widened after it. The
failing `BOOT_QSPI` fixtures are recorded at their measured values. No fixture
was substituted after observing a failure, the full declared matrix was
completed rather than abandoned at first failure so the comparison would be
symmetric, and the exact Machine 2 alpha was restored as predeclared. Seed 1
was never enumerated into DFU, written, reset, or otherwise changed at any
point in this phase.
