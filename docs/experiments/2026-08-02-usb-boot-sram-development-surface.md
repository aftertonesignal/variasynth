# USB BOOT_SRAM development surface — 2026-08-02

**Status:** accepted on the host/static surface; hardware not run

## Question

Can Variasynth add one explicit boot-managed USB-audio/MIDI build of the exact
common product engine, stored in QSPI and executed from SRAM, so the direct
internal-flash USB image remains a useful bounded compatibility surface rather
than the catalog's 128 KiB feature ceiling?

This is a host/static deployment-tooling experiment. It does not authorize
device inventory, MIDI transmission, reset, DFU entry, programming, capture,
listening, rewiring, a new image on either Seed, or a new synthesis/effect
candidate. It does not reopen the rejected stereo-motion implementation.

## Entry identity and operational boundary

- Predeclaration commit:
  `78f59026f7527347c1e7b7c074f596f0cf1594dc`.
- Product implementation source:
  `13e8d9a656270f66c7cba38bf8f9c7036d7ca7f9`.
- Development-surface implementation commit:
  `da171cde5e19eae56a3e09e40d9504e76b8c18be`.
- Sample rate: 48 kHz.
- USB direct clock profile: 400 MHz, `VARIASYNTH_CPU_BOOST=OFF`.
- Analog product clock profile: accepted 480 MHz,
  `VARIASYNTH_CPU_BOOST=ON`.
- USB render quantum: one 48-frame UAC2 packet.
- libDaisy: `9498417add4a4c76bc10737d5e9f43750a4da639`.
- TinyUSB: `dae3f9a366bfcddbf9dcf1b48d7500286a849539`.
- Toolchain: repository-local Arm GNU 15.2.Rel1, GCC 15.2.1.
- Host baseline: Release and Debug ASan/UBSan 15/15.
- Direct USB entry: 129,572 of 131,072 bytes; BIN SHA-256
  `0c57f4abacb95e2f6602e0ae8747036e4b3e9459e4c1067d32d00d8b9bce78b7`;
  ELF SHA-256
  `c3d526cf8e73f551a06fe2c1a87659cca82fd467bd3d98e7a3d4e2696e56a8c6`.
- Analog `BOOT_SRAM` entry: 144,236 bytes; BIN SHA-256
  `89c91c12a5fa30744bc17e2ea02d389ab533ea027df337c02eab7b8c391184cd`;
  ELF SHA-256
  `2e404a1d1b2385db6ebbc960f863f4c16512e3bad571192ad949537dc355943f`;
  normalized map SHA-256
  `e4bccd1cec7890771d5371fa117033e8ac882b79222af3823e41caf3c7dcf323`.

Seed 1 remains on the retained 140,284-byte product bundle
`8c20191d…e82c8`, source `4f6e603`, CRC `0xc87ab269`. Seed 2 remains on
standalone Machine 2 Alpha `4c2fe60b…0d2`. Neither device state is inferred
from current source.

The standing recovery route remains immutable STM32 ROM DFU to reinstall the
pinned Daisy bootloader, followed by Daisy DFU to write a boot-managed
application. It does not depend on any direct Variasynth image.

## Pinned bootloader and storage identity

No new bootloader or linker dependency is introduced:

- Daisy bootloader file:
  `third_party/libDaisy/core/dsy_bootloader_v6_4-intdfu-2000ms.bin`;
- size: 130,188 bytes;
- SHA-256:
  `76296b6bd625e5dbeba2431619a0ed90ae2c0a3a99258df00a64a0b8b9ec35`;
- packaged in libDaisy v8.1.0 under its retained MIT license;
- compatibility basis: the documented Seed3 pin/QSPI compatibility plus the
  already completed Seed 1 and Seed 2 install, ROM-DFU recovery, invalid-image,
  three-boot attestation, and restore evidence; and
- application storage origin: QSPI `0x90040000`, after the four reserved
  64 KiB sectors.

The candidate uses libDaisy's pinned `STM32H750IB_sram.lds`: vectors and code
begin at `0x24000000`, initialized data and ordinary BSS use DTCM, the final
32 KiB of the 512 KiB SRAM execution region remains reserved for the
bootloader, and the application BIN may not exceed 480 KiB. Storage is QSPI;
instruction execution is SRAM. These statements must never be collapsed into
“USB runs from QSPI.”

## Existing-target preservation

No existing target changes meaning in this experiment:

- `make firmware` remains the 400 MHz direct internal-flash USB build;
- `make flash-internal` remains its guarded byte-for-byte direct writer and
  never becomes a boot-managed writer;
- `make firmware-analog` remains the accepted 480 MHz analog `BOOT_SRAM`
  product build;
- `make program-boot-sram` remains the guarded analog product transaction; and
- all existing content-addressed bundle classes and historical recovery
  profiles remain valid.

The candidate adds explicit, non-overlapping names:

```text
make firmware-usb-boot-sram
make package-usb-boot-sram APPLICATION_SHA256=<exact candidate SHA-256>
make usb-boot-pipeline-self-test APPLICATION_SHA256=<exact candidate SHA-256>
make program-usb-boot-sram ... CONFIRM_BOOT_APPLICATION=YES
```

The programming target is implemented and fake-device-tested in this slice but
is not invoked. A later hardware experiment must still bind one exact Daisy-
DFU path and serial plus the other board's simultaneous normal-mode witness.

## Candidate build contract

1. The candidate uses `VARIASYNTH_FIRMWARE_MODE=usb`, the exact common Engine,
   TinyUSB audio and MIDI sources, `DAISY_STORAGE=sram`, 400 MHz, and QSPI CRC
   attestation. No Structure, control, allocator, render, descriptor, USB queue,
   or diagnostic mapping may fork from the direct USB source.
2. `VARIASYNTH_QSPI_ATTESTATION` becomes legal for boot-managed USB and analog
   product modes only. USB startup computes the same padded 64 KiB-sector CRC
   already accepted by analog and emits CC 92–97 through the existing
   non-render MIDI pump.
3. The static verifier accepts an explicit `usb` mode, requires the exact
   mode-specific clock and attestation flags, rejects any application load in
   internal flash, and retains all vector, entry, DTCM, DMA, backup, overlap,
   image-capacity, and normalized-map checks.
4. The bundle manifest retains format v1 and the existing `product` application
   class/build profile. `firmware_mode=usb` distinguishes it from the analog
   product; recovery remains analog-only and Machine 2 retains its separate
   class. Every product bundle, whether USB or analog, carries a computed
   padded-region CRC.
5. The generic bundle verifier, programming guard, and fake-device refusal
   suite accept the new verified USB product combination without weakening
   wrong-hash, replaced-BIN, ELF/BIN mismatch, duplicate-DFU, wrong-target, or
   absent-witness refusals.
6. No target writes, resets, enumerates, or queries a board during ordinary
   build, package, verification, or self-test.

## Host, identity, and regression gates

The candidate stops before any hardware proposal unless all of these pass:

1. `make test` and a separate Debug ASan/UBSan suite remain 15/15.
2. Default `render_demo` and the unchanged control-trajectory fixture retain
   their accepted byte identities; build tooling may not change DSP output.
3. `make firmware` reproduces the direct entry BIN and ELF exactly. Candidate-
   only attestation code must compile completely away from the direct image.
4. `make firmware-analog` reproduces its entry BIN, ELF, and normalized map
   exactly. Generalizing mode validation must not change the accepted product
   image.
5. Two clean candidate build directories reproduce the USB `BOOT_SRAM` BIN,
   ELF, and normalized map. Raw maps may differ only in the already normalized
   GNU LTO temporary paths.
6. The candidate verifier proves vectors at `0x24000000`, code wholly below
   `0x24078000`, no internal-flash load, writable state within DTCM, DMA and
   backup sections in their named regions, entry within executable SRAM, and
   an image no larger than 491,520 bytes.
7. `qspi_crc32` computes a valid padded byte count and CRC for the exact
   candidate; the bundle records both and independently reproduces its BIN
   from its ELF.
8. The USB bundle passes the complete fake-device self-test, including the
   preflight-only success and every existing refusal. The fake writer receives
   exactly one `0x90040000` download command for the verified bundle and no
   refusal path reaches it.
9. Source and resolved-image inspection find no attestation call from
   `Engine::Render`, `RenderUsbPacket`, or PCM conversion. CRC calculation
   occurs once before USB audio starts; later CC emission is bounded main-loop
   work and never runs in the audio render owner.
10. `git diff --check` passes and one logical change is committed separately
    from its disposition documentation.

## Stop rules

Reject or revise the candidate rather than weakening a gate if it:

- changes either entry image, DSP WAV identity, USB descriptors, controller
  meaning, or clock profile;
- places any boot-managed application byte in internal flash;
- exceeds the 480 KiB bootloader copy limit or overlaps reserved SRAM;
- loses CRC attestation, exact ELF/BIN binding, source/submodule/toolchain
  identity, or any programming refusal;
- requires a backend-specific Engine or effect omission;
- calls QSPI, USB, I/O, allocation, or unbounded work from rendering; or
- requires contact with a Seed to claim host/static acceptance.

## Acceptance boundary

Passing accepts one explicit, reproducible, guarded **USB `BOOT_SRAM` build and
bundle surface**. It does not prove USB boot, enumeration, streaming, latency,
queue behavior, callback headroom, attestation reception, audio quality, or
recovery on hardware. It does not change `make firmware`, install anything,
select a new product image, waive later hardware gates, or authorize the old
effect candidate.

After a host/static pass, a separate decision may replace the direct build as
the feature-capacity gate while retaining it as an explicit compatibility
target. That decision must update `AGENTS.md`, the baseline commands, the
architecture, bring-up instructions, and guarded target names together. A
later effect still receives its own predeclaration, fresh implementation, full
host gates, and one accumulated musical hardware checkpoint.

## Execution

Implementation commit `da171cd` added only explicit USB `BOOT_SRAM` targets
and generalized the already guarded build, bundle, verification, programming,
and fake-device paths. Existing target meanings did not change. No command in
this experiment enumerated, reset, programmed, captured from, sent MIDI to, or
otherwise contacted a Seed.

The new surface is:

```text
make firmware-usb-boot-sram
make package-usb-boot-sram APPLICATION_SHA256=<exact SHA-256>
make usb-boot-pipeline-self-test APPLICATION_SHA256=<exact SHA-256>
make program-usb-boot-sram ... CONFIRM_BOOT_APPLICATION=YES
```

The first three were exercised. The programming target was exercised only
through the fake-device self-test; it was not invoked against hardware.

## Observations

### Regression and output identity

- Release host suite: 15/15 passed.
- separate Debug ASan/UBSan suite: 15/15 passed.
- default `render_demo` WAV SHA-256 remained
  `f6a4e69640938f3d7f691e1fd1b1e05cb493a0c06cb132fed17bf712c5ee40df`;
- unchanged control-trajectory WAV SHA-256 remained
  `dadfb522ecf368066f9d8633bfd618b87b902c92eaaf69d8bc144a97065d7a4a`;
- direct USB BIN and ELF reproduced the entry identities exactly; and
- accepted analog `BOOT_SRAM` BIN, ELF, and normalized map reproduced the
  entry identities exactly.

The direct and candidate USB device descriptor bytes were also compared from
their resolved images. Their 18-byte device descriptors were exact, SHA-256
`29a435e82db9257df9d7f9670f41c50769d833e02577ecf7873e8003ab8bde5c`,
and their 219-byte configuration descriptors were exact, SHA-256
`715001b72beb1a78811e429ae5f9616e4502d49602096c3beb13780d8cd5dd21`.

### Candidate identity and placement

Three independently configured candidate build directories produced the same
BIN, ELF, and normalized map:

| Artifact | Identity |
| --- | --- |
| image bytes | 130,780 of 491,520 |
| BIN SHA-256 | `1b5750cbf0f7ee70a1ed3754706295ce34ff2af80bfe0a2c0bbf59a1b65907c7` |
| ELF SHA-256 | `f873562c0ec2f50385fc9d452926bb468d01813032888237379464854479c272` |
| normalized map SHA-256 | `8be214501f68721e0dd7d79f40190becb7d8c90713128505e8ed4d45f39fe10f` |

The resolved layout was:

| Object | Address / extent |
| --- | --- |
| vectors | `0x24000000` |
| text | `0x24000298`, wholly below `0x24078000` |
| initialized data | `0x20000000` |
| ordinary BSS | `0x200053c0` |
| attestation state | `0x20010b64`, 16 bytes |
| DMA section | `0x30000000`, zero bytes in USB mode |
| backup section | `0x38800000`, zero bytes in USB mode |
| entry | `0x2400f255` |

No application load segment occupied internal flash. USB direct-flash with
attestation, USB `BOOT_QSPI`, a USB-QSPI package request, and a USB verifier
input claiming the wrong 480 MHz clock profile all failed closed.

### Attestation and bundle

The exact image pads to 131,072 attested QSPI bytes and has CRC
`0xbd2f0ce3`, encoded as marker/controller frame CC 92–97 values
`66, 99, 25, 60, 105, 11`.

The content-addressed bundle is
`build/boot-bundles/1b5750cbf0f7ee70a1ed3754706295ce34ff2af80bfe0a2c0bbf59a1b65907c7`.
The implementation-stage manifest initially bound source `da171cd`. After
D-036 named the build baseline, the ignored reproducible directory was removed
and regenerated around the identical payload. Its current manifest binds
source `b28cdcf`, the pinned libDaisy and TinyUSB commits, Arm GNU 15.2.Rel1,
the exact BIN/ELF/map/build metadata, 131,072 attested bytes, and CRC
`0xbd2f0ce3`. Independent verification reproduced the BIN from the ELF byte
for byte in both runs.

The complete fake-device pipeline passed. Preflight touched no writer; the
positive path issued exactly one write of the verified bundle at QSPI
`0x90040000`; and replaced-BIN, wrong-hash, duplicate-DFU, wrong-target, and
absent-protected-board-witness cases all refused before writing. The same
generalized verifier accepted the three retained analog product/recovery
bundles, and the retained analog product bundle passed the generalized
fake-device pipeline.

### Render separation

Source and resolved-image inspection place `VariasynthQspiAttestationInit`
once in `main`, after system initialization and before Engine/USB startup, and
place `VariasynthQspiAttestationPump` only in the bounded main loop. The map
cross-reference gives both functions only the USB `main.cpp` caller. Neither
is called by `Engine::Render`, the USB packet-render region, or PCM conversion.
The direct build compiles both calls and the implementation completely away,
as confirmed by its unchanged BIN and ELF.

## Gate disposition

| Gate | Result |
| --- | --- |
| Release and ASan/UBSan suites | Pass — 15/15 each |
| DSP WAV identity | Pass — both exact |
| direct USB entry identity | Pass — exact BIN and ELF |
| analog `BOOT_SRAM` entry identity | Pass — exact BIN, ELF, normalized map |
| clean candidate reproducibility | Pass — three exact BIN/ELF/normalized-map builds |
| static placement and capacity | Pass |
| descriptor identity | Pass — exact device and configuration bytes |
| CRC and content-addressed bundle | Pass |
| fake-device positive and refusal paths | Pass |
| retained bundle compatibility | Pass |
| render-path separation | Pass |
| hardware boot, streaming, load, sound, and attestation | Not run — outside this experiment |

## Inference

The repository now has a reproducible, guarded USB build surface with the same
catalog Engine and USB contract as the direct image but without the accidental
128 KiB feature ceiling. This is sufficient to accept the build-and-bundle
surface. It is not evidence that this exact image has booted, enumerated,
streamed, met its hardware load gates, emitted the expected attestation, or
produced acceptable audio.

## Disposition

**Accepted for host/static development.** USB `BOOT_SRAM` is now an explicit
build, placement, bundle, and guarded-programming surface. Existing target
meanings, recovery, and retained bundles remain intact. Both Seeds remained
untouched.

This acceptance closes the direct-flash-capacity prerequisite for further
source work and installs no image. D-036 at `b28cdcf` subsequently adopts the QSPI-stored,
SRAM-executed target `make firmware-usb-boot-sram` as the feature-capacity
gate. `make firmware-usb-direct` is the explicitly named 128 KiB compatibility
check, `make firmware` remains its legacy alias, and `make flash-internal`
builds only that direct target. A new stereo-motion implementation still
requires a fresh declaration.
