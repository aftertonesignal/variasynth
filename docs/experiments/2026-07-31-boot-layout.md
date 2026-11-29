# Boot-managed application placement — 2026-07-31

**Status:** Operational BOOT_SRAM development checkpoint passed; storage integrity remains inconclusive

## Question

Can the unchanged accepted 480 MHz analog PhaseFold application reach a
recoverable `BOOT_SRAM` development checkpoint on a spare Seed3 without
weakening its fixed-cost audio contract, while also producing a correctly
placed build-only `BOOT_QSPI` comparison for the later full placement gate?

This experiment does not choose the production application layout. Its first
decision is narrower: whether a recoverable `BOOT_SRAM` development image is
safe enough to unblock a separately identified standalone Machine 2
exploration on the spare board. `BOOT_QSPI`, a hybrid linker, interrupted
updates, contention, and long-run assurance remain open unless every named
gate for them is actually run.

## Authority and predeclaration identity

- Predeclaration parent: `e289a9c5d33cd70ba76699e70cdfde60eaac4fdd`
- Worktree before this record: clean
- Accepted Part-prepared-state implementation:
  `654fa818112a0ae49eede9a904a118a12de795fa`
- Current source: the predeclaration parent above; its changes after
  `654fa81` are agent, handoff, charter, and implementation-plan documents,
  not firmware, DSP, lifecycle, or test code
- libDaisy: tag `v8.1.0`, commit
  `9498417add4a4c76bc10737d5e9f43750a4da639`
- TinyUSB: tag `0.21.0`, commit
  `dae3f9a366bfcddbf9dcf1b48d7500286a849539`
- Compiler: project-local Arm GNU Toolchain `15.2.Rel1`, GCC
  `15.2.1 20251203`
- Host at predeclaration: macOS `26.5.2` build `25F84`
- Firmware backend: codec/SAI analog output plus USB MIDI
- Clock and audio contract: 480 MHz, 48 kHz, 48-frame callback, stereo,
  four Parts, eight shared slots
- Optimization: CMake `Release`, libDaisy `-O3` plus LTO

The accepted direct-internal performance control is the locally preserved,
read-back-verified 124,820-byte image
`8a52f10eacf41e2fc1d65f74a248c5968b7f138f707a1b9981732564599e7ad9`.
Its ELF is
`35b0d40eeb96efe52b1d1a748c3a80b12783edaf46ec501dd88f9d9b79b126c4`.
The accepted exact 400 MHz recovery image is 127,868 bytes with SHA-256
`105f3bfc0ab096cc4c57aafda0a0ece206f5fa4a20bbfa3a9ae33e3b5f274318`.

The accepted breadboarded performance board previously exposed STM32 ROM-DFU
serial `200364500000`. The experiment board is the loose module designated by
the user as synthesis Seed 2. Live enumeration proved that Seed 2 exposes the
same ROM serial, so that value is not a unique board identity. Before any
write, bind Seed 2's unchanged physical USB location to its exact `dfu-util`
path and require the accepted Seed 1 normal-mode USB serial to remain present.
No script may infer the spare from the ROM serial or from there being only one
connected device.

## Bootloader provenance and compatibility basis

The candidate is the pinned libDaisy binary:

- file: `third_party/libDaisy/core/dsy_bootloader_v6_4-intdfu-2000ms.bin`
- role: Daisy bootloader in STM32 internal flash, using the Seed's built-in
  USB connector for DFU and a nominal two-second grace period
- version: `6.4`
- size: 130,188 bytes
- SHA-256:
  `76296b6bd625e5e5dbeba2431619a0ed90ae2c0a3a99258df00a64a0b8b9ec35`
- packaged source: pinned libDaisy `v8.1.0`; its root license is MIT
- upstream source tag: Electrosmith `DaisyBootloader` `v6.4.0`, commit
  `a8900076ca547f3b2d9922285ddbf15a307015df`
- upstream distributed binary: `dist/dsy_bootloader_v6_4-intdfu-2000ms.bin`,
  exactly the same size and SHA-256 as the pinned libDaisy copy

The public Seed3 description states pin-to-pin compatibility with the original
Seed and identifies the required 8 MB flash capacity. Electrosmith's current
Daisy bootloader documentation distributes the official variants through
libDaisy and documents the same STM32H750/QSPI application layout used here.
That establishes a documented compatibility basis for a controlled spare-
board trial, not proof that this exact binary has already run on this Seed3.
The first hardware phase must therefore demonstrate immutable ROM-DFU entry,
bootloader installation readback, expected grace/no-application behavior, and
return to ROM DFU before an application is written.

No DaisyBootloader source or binary is copied into Variasynth. The repository
continues to consume only the exact binary and linker files already present in
the pinned libDaisy submodule.

## Storage and execution map

Keep application storage distinct from instruction execution:

| Item | Stored at | Executes at | Declared bound |
| --- | --- | --- | --- |
| Daisy bootloader | internal flash `0x08000000` | internal flash | exact candidate bytes end at `0x0801fc8b`; 884 internal-flash bytes remain |
| Bootloader-reserved QSPI prefix | `0x90000000`–`0x9003ffff` | not application code | four 64 KiB erase sectors |
| `BOOT_SRAM` application | QSPI from `0x90040000` | SRAM from `0x24000000` after copy | executable image must fit `0x24000000`–`0x24077fff` (480 KiB) |
| `BOOT_QSPI` application | QSPI from `0x90040000` | QSPI from `0x90040000` | linker region ends at `0x907fffff` (7,936 KiB) |

The first application write address is `0x90040000` in both boot-managed
modes. The initial 256 KiB QSPI prefix is reserved. No factory resource,
mutable Project, preset, sequence, sample, update-staging area, or user
filesystem is allocated by this experiment. Space beyond the application
remains unassigned; a later partition decision must respect 64 KiB erase
boundaries and update power-loss behavior.

The pinned `BOOT_SRAM` linker places vector, code, and read-only data in the
480 KiB SRAM execution region; initialized and zeroed ordinary data use
DTCMRAM; DMA-marked state uses the 32 KiB `RAM_D2_DMA` region; the general
heap region is the following 256 KiB of RAM_D2. The pinned `BOOT_QSPI` linker
places vector, code, and read-only data in QSPI; ordinary writable state uses
SRAM; DMA-marked state remains in `RAM_D2_DMA`; the stack remains in DTCMRAM.

## Independent variable and fixed controls

The independent variable is application placement:

1. accepted direct internal-flash execution as the performance control;
2. application stored in QSPI and copied to SRAM for execution
   (`BOOT_SRAM`); and
3. application stored and executed in QSPI (`BOOT_QSPI`), build-only during
   the first checkpoint unless completing it cannot displace the playable
   Machine 2 priority.

Source, compiler, optimization, backend, clock, sample rate, callback size,
MIDI mapping, allocator, prepared-state ownership, diagnostic definitions,
PhaseFold processing, and test fixtures remain fixed. Build-system and guard
scripts may change; firmware/DSP source may not.

## Build and static-inspection sequence

Before hardware:

1. add explicit `firmware-analog-boot-sram` and
   `firmware-analog-boot-qspi` targets with separate build directories;
2. keep `firmware`, `firmware-analog`, `firmware-standalone`, and
   `flash-internal` meanings unchanged;
3. generate a linker map for each boot-managed candidate;
4. run Release host tests and rebuild the exact direct-flash 480 MHz control;
5. build both boot-managed candidates from the same source and flags;
6. record `.bin`, `.elf`, and map identities separately;
7. inspect ELF headers, program headers, sections, symbols, and linker maps;
8. require no allocated boot-managed application section in internal
   `FLASH`;
9. require `.isr_vector` and `.text` in SRAM for `BOOT_SRAM` and QSPI for
   `BOOT_QSPI`;
10. require the `BOOT_SRAM` loadable image to fit 480 KiB;
11. require audio DMA state to remain within the 32 KiB `RAM_D2_DMA` region;
12. require all writable and stack regions to remain within their linker
    bounds without overlap; and
13. compare render-reachable disassembly and explain placement-only address
    differences without accepting a DSP or lifecycle change.

Any internal-flash application section, wrong vector address, oversized SRAM
image, RAM overlap, missing DMA placement, unexplained code change, or host
regression stops before device work.

## Guarded programming paths

Repository programming scripts must be explicit about payload class and must
never reuse `flash-internal` for a boot-managed board.

### Daisy bootloader installation

- input: only the exact pinned bootloader path and SHA-256 above
- target state: immutable STM32 ROM DFU
- required target: exactly one alternate 0 named `@Internal Flash`, beginning
  at `0x08000000`
- required identity: caller-supplied spare-board `dfu-util` path and observed
  ROM serial, plus the accepted board's exact normal-mode USB serial as a
  live witness
- destination: exactly `0x08000000` through `0x0801fc8b`
- verification: byte-for-byte readback of all 130,188 bytes
- postcondition: leave in DFU; user resets only after the readback passes

### Boot-managed application installation

- input: only the image from the named `BOOT_SRAM` or `BOOT_QSPI` build
- target state: Daisy bootloader DFU, distinguished from STM32 ROM DFU by the
  expected QSPI alternate and address
- required serial: the same caller-supplied spare-board serial or an exact
  documented Daisy-bootloader serial mapping established during the run
- destination: exactly `0x90040000`
- range: payload must be nonempty, must fit its declared linker/copy bound,
  and must not overlap the reserved QSPI prefix
- pre-write checks: candidate static-layout verifier, file size, payload
  class, path, and SHA-256
- verification: attempt exact QSPI-range readback through the selected DFU
  path; if that interface cannot read back, stop and predeclare a named
  alternative integrity mechanism before calling any application verified

Scripts stop on multiple DFU devices, absent expected serial, ambiguous
alternate, unexpected address, payload/hash mismatch, unavailable readback,
or an attempt to use the accepted performance-board serial.

## Hardware checkpoint

The first hardware run uses only the uniquely identified spare board:

1. record normal identity, enter and confirm STM32 ROM DFU, and preserve the
   exact direct-flash recovery command;
2. install and read back the exact Daisy bootloader;
3. reset and record grace-period LED behavior with no application;
4. re-enter STM32 ROM DFU to prove immutable recovery after installation;
5. return to the Daisy bootloader and program only the `BOOT_SRAM` candidate;
6. verify application integrity by the predeclared mechanism;
7. reset three times and record boot-to-enumeration time and exact
   `Variasynth Analog` identity on every run;
8. return deliberately to both Daisy bootloader DFU and STM32 ROM DFU;
9. perform one declared missing-application recovery check by erasing only
   the exact application range through a separately reviewed guard, or stop
   if no safe bounded erase/readback path has been established;
10. restore the `BOOT_SRAM` application and repeat enumeration;
11. run panic, one-voice sound, four-Part routing, eight-slot hold, and one
    bounded broad-automation smoke fixture; and
12. finish in a recorded normal or ROM-DFU state with exact recovery commands.

Do not improvise an interrupted write during this development checkpoint.
The full interrupted-update matrix remains not run unless separately
predeclared after the no/missing-application recovery path is safe.

## Metrics and gates

Hardware performance uses the accepted analog diagnostic mapping. Record
boot time, `CC 103` render peak, `CC 100` complete-callback peak, `CC 98`
non-render peak, `CC 101` queue high-water, `CC 122` applied batch, and all
changes in `CC 99`, `CC 105`, `CC 106`, `CC 107`, and `CC 114`. Every fixture
must return to zero voices.

The minimum development checkpoint requires a bounded smoke run at no more
than 70% peak render and complete-callback load. It does not replace the full
stable, dense, isolated-controller, sustained broad-automation, contention,
power, thermal, and lifetime gates required for a production layout.

| Gate | Pass rule | Initial disposition |
| --- | --- | --- |
| Source identity | Exact commits, clean predeclaration state, compiler, backend, and clock recorded | **Passed** |
| Bootloader provenance | Exact tag, bundled path, size, hash, distribution identity, and license basis recorded | **Passed for controlled reuse** |
| Spare identity | Exact non-performance-board normal and ROM-DFU identities recorded | **Passed:** location continuity and protected-board witness distinguish Seed 2 despite a colliding ROM serial |
| Host regressions | Release tests and deterministic probes pass without firmware/DSP edits | **Passed** |
| Direct control | Exact accepted 480 MHz `.bin` and ELF reproduce | **Passed** |
| `BOOT_SRAM` static layout | Correct vector/text/data/DMA/stack placement, no internal-flash app section, 480 KiB fit | **Passed** |
| `BOOT_QSPI` static layout | Correct vector/text/data/DMA/stack placement and no internal-flash app section | **Passed** |
| Programming guards | Wrong identity, target class, alternate, address, range, path, or hash fails closed | **Partial:** live ROM and Daisy target/path/witness checks passed; the v6.4 Daisy upload path is unusable for readback and malformed-address cases remain |
| ROM recovery | ROM DFU entered before and after bootloader installation | **Passed:** exact path and internal-flash alternate verified both times |
| No-application behavior | Declared grace/wait state observed and recoverable | **Passed:** plain reset remains in Daisy bootloader DFU with the expected QSPI map |
| `BOOT_SRAM` boot | Three repeatable boots enumerate the exact application | **Passed operationally:** three distinct Seed 2 USB sessions returned at the exact serial and location with clean diagnostics |
| Application integrity | Readback or a separately predeclared alternative verifies installed bytes | **Inconclusive:** the v6.4 Daisy bootloader upload path cannot return QSPI bytes correctly; the application-reported CRC alternative below is predeclared but not run |
| Missing-application recovery | One bounded missing/invalid application condition recovers without hidden state | Not run |
| Functional smoke | Panic, sound, four-Part routing, eight slots, zero-voice return | **Partial:** indexed panic, four-Part MIDI, eight slots, automation, and zero-voice return passed; sound was not run because Seed 2 has no audio route |
| Headroom smoke | Named smoke fixture stays at or below 70% render and callback, integrity counters unchanged | **Passed:** 63% render, 64% complete callback, 1% non-render, and every named fault counter unchanged at zero |
| Full `BOOT_QSPI` comparison | Boot, full performance, contention, and recovery matrix passes | Not run |
| Hybrid decision | Profile proves a need and full custom-linker/recovery gate passes | Not run |

## Stop and pivot rules

Stop immediately on ambiguous DFU identity, an unexpected USB path, absence
of the accepted board's normal-mode witness, a target without the expected
memory alternate, failed readback, inability to re-enter ROM DFU, unexplained
LED or enumeration state, wrong vector/section placement, memory overlap,
non-finite output, reset, callback deadline, integrity-counter movement, or
more than 70% peak load in the smoke fixture.

If the safe `BOOT_SRAM` development checkpoint does not unblock promptly,
record the exact failed or inconclusive gate and move to a separately
identified standalone Machine 2 research image on the spare board. Do not
weaken recovery, integrate Machine 2 into the direct-flash accepted image, or
turn a provisional development layout into the D-019 placement decision.

## Results

### Pre-hardware implementation and verification

No firmware or DSP source changed. The build layer now has separate Release
targets for the exact 480 MHz direct control, `BOOT_SRAM`, and `BOOT_QSPI`.
Each boot-managed build runs a static verifier that binds its CMake cache,
linker script, `BOOT_APP` definition, ELF, map, placement, memory spans, and
image capacity. The aggregate target additionally compares normalized
disassembly for PhaseFold processing, the full Engine render, and the analog
callback. Direct-internal programming remains on the existing
`flash-internal` path; bootloader and boot-managed application programming
have separate explicit-confirmation paths.

Release tests passed 3/3. The same suite passed under AddressSanitizer and
UndefinedBehaviorSanitizer with Apple leak detection disabled. The USB,
analog, standalone, direct 480 MHz control, `BOOT_SRAM`, and `BOOT_QSPI`
firmware builds all completed. The standard five-second render and complete
DSP probe retained their accepted SHA-256 identities:

| Artifact | SHA-256 |
| --- | --- |
| Standard float render | `6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f` |
| Complete DSP probe text | `64d705ea371095eed15f917a8316821d81857e8be397605900b16d34ea09da3d` |

The explicit direct control reproduced both accepted identities exactly:

| Placement | BIN bytes | BIN SHA-256 | ELF SHA-256 | Raw map SHA-256 observed in this run |
| --- | ---: | --- | --- | --- |
| Direct internal | 124,820 | `8a52f10eacf41e2fc1d65f74a248c5968b7f138f707a1b9981732564599e7ad9` | `35b0d40eeb96efe52b1d1a748c3a80b12783edaf46ec501dd88f9d9b79b126c4` | `cc7803053316abdfdd581d2788477b6d053a263f23c5bc4519a68a237048135e` |
| `BOOT_SRAM` | 124,700 | `381c555ea73995627ed8e2fee483f3bfe74b8e0d47742e043500e423bb9092e6` | `0b572a0acca13488998a3afe075e47aa23b6fb8c981132eb64904c65a8470e06` | `34a59b53249c6a8f1ca5695b5d074e503a6bb30e885417b6c4dccd12c8707341` |
| `BOOT_QSPI` | 124,700 | `1931b3ba59aeb2738ad6c424b9d7d9994890de0338c9a5bdecb7c85db0730859` | `50411f3e39116e873f12d965c873b8e67e6fcd35561ddcf431ec4a6864715e6d` | `857cd9ac96793e83f42178e5aeae60c9360bc6ad58e8d2f5f947145d7fc45fef` |

A later clean-build audit found that GNU LTO embeds randomized temporary
`cc*.ltrans*.o` paths throughout raw linker maps, so the three raw map hashes
above are historical run observations, not reproducible artifact identities.
After normalizing only those volatile paths, two clean builds match exactly:
direct `898ff893…9622`, `BOOT_SRAM` `3ed12883…70d`, and `BOOT_QSPI`
`2fa2f71b…9fc`. BIN, ELF, static placement, and normalized hot-path identities
remain unchanged. The verifier now reports normalized map hashes.

Static placement is:

| Item | Direct internal | `BOOT_SRAM` | `BOOT_QSPI` |
| --- | --- | --- | --- |
| `.isr_vector` | internal `0x08000000` | SRAM `0x24000000` | QSPI `0x90040000` |
| `.text` start | `0x08000298` | `0x24000298` | `0x90040298` |
| executable bytes | 109,848 | 109,728 | 109,728 |
| ordinary writable use | SRAM, 28,276 bytes | DTCMRAM, 28,276 bytes | SRAM, 28,276 bytes |
| `.sram1_bss` | `0x30000000`, 16,384 bytes | `0x30000000`, 16,384 bytes | `0x30000000`, 16,384 bytes |
| `.backup_sram` | `0x38800000`, 12 bytes | `0x38800000`, 12 bytes | `0x38800000`, 12 bytes |
| ELF entry | internal `0x0800e46d` | SRAM `0x2400e46d` | QSPI `0x9004e46d` |
| internal-flash application LOAD | yes, direct control | none | none |

Every complete loadable-segment span was checked against internal flash;
every named section span was checked against its declared code, writable, or
DMA bound; `_estack` resolved to `0x20020000`; and the 124,700-byte
`BOOT_SRAM` image is below the 491,520-byte copy ceiling. The boot-managed
`.text` is 120 bytes smaller because pinned libDaisy compiles a different
`BOOT_APP` startup path. This is not a render change: after normalizing only
placement addresses, all three builds produced identical instruction and
literal streams for the named application functions:

| Function | Normalized lines | SHA-256 in all placements |
| --- | ---: | --- |
| `PhaseFoldVoice::Process` | 479 | `2fea85b615db09a3545660b3644c1a52a277784daefc6b64b9c14e15540453c6` |
| `Engine::Render` | 1,088 | `91fe713efca1fff0093147b1410f308a38059dd6fcac7ce330ed35dd336cd7b5` |
| analog `AudioCallback` | 4,925 | `36faf53f7a8778dae74c9871ad48dcada59b2e07824ff924e94c2a3bafe055b7` |

The pre-hardware refusal suite exercised six cases. A swapped SRAM/QSPI build,
both programming attempts using the then-assumed protected serial
`200364500000`, a wrong application hash, an absent ROM-DFU target, and an
absent Daisy-bootloader target all exited nonzero before a write. Live entry
later showed that the ROM serial collides across the two boards, invalidating
serial-only identity. The guard now binds the exact USB path and requires Seed
1's normal-mode serial as a live witness. Live preflight passed; wrong-path,
missing-witness, and missing-path cases failed before a write. Wrong
alternate/address, byte readback, and reset paths remain hardware gates.

### Recovery artifact restoration

The live-session entry check found that the documented exact 400 MHz recovery
image was no longer present locally. The ordinary current-source 400 MHz
analog build was not substituted: it is 124,820 bytes with SHA-256
`9940cc0a4e299ec62024ed0c303478f90e3f88de43ae30ca1e112ccef5c458bd`,
which is a different prepared-state application.

A clean detached build of exact accepted same-boundary publication commit
`1839199f7c8e90e9401f7f92d7e94be428a50221`, with the pinned submodules and
compiler recorded above, reproduced the documented recovery identities:

| Local ignored artifact | Bytes | SHA-256 |
| --- | ---: | --- |
| `artifacts/variasynth-recovery-400-105f3bfc.bin` | 127,868 | `105f3bfc0ab096cc4c57aafda0a0ece206f5fa4a20bbfa3a9ae33e3b5f274318` |
| `artifacts/variasynth-recovery-400-105f3bfc.elf` | 167,996 | `55638861629607102b6c679fdef25bb1c56ec447a2ae4383373642e9ad170757` |

The exact direct-internal rollback command, usable only after confirming that
the intended spare is the sole STM32 ROM-DFU target, is:

```sh
make flash-internal \
  FLASH_VARIANT=external \
  FLASH_IMAGE=artifacts/variasynth-recovery-400-105f3bfc.bin
```

This deliberately overwrites a Daisy bootloader at `0x08000000`; it is a
recovery-to-known-direct-application command, not an application update path.

### Live normal-mode identity

The user connected the loose synthesis Seed 2 over an additional USB cable
while leaving synthesis Seed 1 on the same bus. Read-only inventory observed:

| Physical role | Product | VID:PID | Normal USB serial | Bus location | USB address |
| --- | --- | --- | --- | --- | ---: |
| Seed 1, accepted breadboarded control | `Variasynth Analog` | `cafe:4019` | `SEED1-USB-SERIAL` | `0x03113000` | 4 |
| Seed 2, loose boot-layout spare | `Variasynth USB` | `cafe:4018` | `SEED2-USB-SERIAL` | `0x03114000` | 13 |

Both exact CoreMIDI destinations were present. Seed 2 additionally exposed the
two-channel 48 kHz `Variasynth Stereo` CoreAudio input; Seed 1 did not expose a
Seed audio endpoint, as expected for its analog backend. `dfu-util -l` found
no DFU target, so both modules were in normal application mode.

Seed 2's pre-existing application bytes and source identity are unknown and
must not be inferred from its product string. The user physically identifies
that loose module as Seed 2. Because Seed 2 is not on the breadboard, the later
analog sound and interface-return gates are unavailable in the present
physical state and will remain not run unless an audio path is added.

### Live immutable ROM-DFU identity

The user held `BOOT`, tapped `RESET`, and released `BOOT` on the loose Seed 2
without moving either USB cable. Read-only enumeration then observed:

- Seed 1 still normal as `Variasynth Analog`, normal USB serial
  `SEED1-USB-SERIAL`, at macOS location `0x03113000`;
- Seed 2's normal endpoint absent and `DFU in FS Mode` present at the same
  macOS location `0x03114000`, USB address 13;
- one physical `0483:df11` DFU device at `dfu-util` path `3-1.1.4`;
- alternate 0 named `@Internal Flash`, beginning at `0x08000000`, plus the
  expected option-byte alternate; and
- ROM-DFU serial `200364500000`.

The ROM serial is identical to the value previously observed from Seed 1 and
therefore cannot identify either physical module. Location continuity from
Seed 2's normal endpoint, exact `dfu-util` path selection, and the simultaneous
normal-mode Seed 1 witness establish the target. The corrected live preflight
passed with no write. Wrong-path `3-1.1.3`, absent normal witness, and omitted
path cases all failed closed.

### Daisy bootloader installation and readback

The guarded install selected only path `3-1.1.4`, re-proved Seed 1's normal
USB serial, and wrote the exact pinned 130,188-byte Daisy bootloader at
`0x08000000`. The payload SHA-256 was
`76296b6bd625e5e5dbeba2431619a0ed90ae2c0a3a99258df00a64a0b8b9ec35`.
An immediate upload of the complete programmed range compared byte-for-byte
equal to that payload. Post-write enumeration still shows Seed 2 in immutable
ROM DFU at `3-1.1.4` and Seed 1 normal at `0x03113000`. No reset has occurred
since installation, and no QSPI application bytes have been written.

A subsequent plain reset, without holding `BOOT`, enumerated `Daisy
Bootloader` at the unchanged macOS location `0x03114000` and `dfu-util` path
`3-1.1.4`. Its serial is `SEED2-DFU-SERIAL`. Alternate 0 reports the expected
QSPI map `@Flash /0x90000000/64*4Kg/0x90040000/60*64Kg/0x90400000/60*64Kg`.
The board remained in that no-application wait state beyond the nominal grace
period, while Seed 1 remained normal. This passes the declared no-application
behavior; no QSPI bytes have been written.

The user then deliberately held `BOOT`, tapped `RESET`, and released `BOOT` on
Seed 2. It returned to immutable STM32 ROM DFU at the unchanged path
`3-1.1.4`, serial `200364500000`, with alternate 0 again reporting `@Internal
Flash` from `0x08000000` and the expected option-byte alternate. Seed 1
remained normal. This passes post-install ROM recovery and proves that the
verified direct-internal rollback route remains reachable.

### BOOT_SRAM write and failed Daisy-DFU upload

After a plain reset returned Seed 2 to `Daisy Bootloader` DFU, the guarded
application path re-proved exact path `3-1.1.4`, serial `SEED2-DFU-SERIAL`, the
QSPI alternate containing `0x90040000`, and Seed 1's normal-mode USB-serial
witness. The static layout verifier and exact 124,700-byte candidate identity
also passed immediately before the write.

**Observed:** `dfu-util` erased and programmed the exact BOOT_SRAM candidate
from QSPI address `0x90040000`. The payload SHA-256 was
`381c555ea73995627ed8e2fee483f3bfe74b8e0d47742e043500e423bb9092e6`.
The immediately requested 124,700-byte upload completed but produced SHA-256
`794712c86112afc5d1d527c19c18e5e2d5fccb0a51c31e054b8619a0a736a8da`
rather than the payload hash, so the programming script stopped nonzero
before reset. A separate read-only repeat upload produced the same size and
same `794712c8…a8da` hash. It differs from the candidate at 123,990 byte
positions. The repeated raw upload is preserved locally as
`artifacts/boot-sram-daisy-v6.4-upload-124700-794712c8.bin`.

**Observed device state:** Seed 2 remains in Daisy-bootloader DFU at path
`3-1.1.4`. It has not been reset or allowed to boot since this QSPI write.
Seed 1 remains connected in normal `Variasynth Analog` mode. No further write,
erase, reset, or probe followed the mismatch.

**Upstream source finding:** the exact DaisyBootloader v6.4.0 source declares
`DFUHandle::Impl::MemoryRead` as returning a status `Result`, fills `dest`, and
then returns `Result::OK`. The USB media callback `MEM_If_Read_FS`, whose
contract returns a byte pointer, casts that status result to `uint8_t*` and
returns it. The same read loop addresses QSPI using `QSPI_BASE + *src + i`
rather than the source address or its QSPI-relative offset. The DFU upload
therefore cannot be used as an image-integrity readback for this bootloader.
The narrow source reference is the official
[DaisyBootloader v6.4.0 `shared/dfu.cpp`](https://github.com/electro-smith/DaisyBootloader/blob/v6.4.0/shared/dfu.cpp).

**Inference:** the deterministic upload mismatch is explained by the
bootloader's upload implementation and is not evidence that the QSPI download
failed. It also is not evidence that the download succeeded byte for byte.
The dual-Seed USB topology remains ruled against as the cause: exact DFU path
selection, target serial, alternate, and the simultaneous Seed 1 witness all
passed, and only Seed 2 exposed DFU.

The application-integrity gate remains open. The written candidate is not
called read-back-verified, installed-byte-verified, or running.

### Protocol amendment: BOOT_SRAM QSPI CRC attestation

The original protocol required a separately predeclared alternative if the
chosen update interface could not read back QSPI. The failed upload above
triggered that stop. The following named mechanism is therefore declared
before resetting or performing another QSPI write.

**Name:** BOOT_SRAM QSPI CRC attestation.

The experimental BOOT_SRAM application will compute CRC-32/ISO-HDLC once,
after `DaisySeed::Init` has configured QSPI memory-mapped access and before
audio starts. The covered storage range is exactly two 64 KiB erase sectors,
`0x90040000` through `0x9005ffff` inclusive (131,072 bytes). This covers the
complete candidate plus the erased `0xff` tail of its final touched sector.
The parameters are reflected polynomial `0xedb88320`, initial value
`0xffffffff`, and final XOR `0xffffffff`.

The host will independently compute the expected value from the exact raw BIN
followed by `0xff` bytes through 131,072 bytes. The application will report
the measured 32-bit value repeatedly over otherwise unused MIDI channel 16
controllers:

| Controller | Value |
| ---: | --- |
| CC 92 | frame marker `66` |
| CC 93 | CRC bits 0–6 |
| CC 94 | CRC bits 7–13 |
| CC 95 | CRC bits 14–20 |
| CC 96 | CRC bits 21–27 |
| CC 97 | CRC bits 28–31 |

The host reconstructs `CC93 | (CC94 << 7) | (CC95 << 14) | (CC96 << 21) |
(CC97 << 28)`. Seed 1's accepted image emits diagnostics only at CC 98–127,
so a complete marker and CC 93–97 frame cannot originate from Seed 1 even if
macOS presents duplicate product names. Normal USB enumeration must still be
bound to Seed 2's known normal-mode USB serial
`SEED2-USB-SERIAL` before the frame is accepted.

This is an experiment-only cold-start platform addition enabled solely for
the analog BOOT_SRAM build. Direct-internal, BOOT_QSPI, USB, standalone,
engine, render, and audio-callback behavior remain unchanged. The CRC loop is
fixed at 131,072 iterations, runs before `StartAudio`, performs no write, and
is never render-reachable. The new code changes the BOOT_SRAM image identity;
the already written `381c555e…92e6` candidate will not be booted or accepted.
The successor BIN, ELF, map, size, hash, normalized render/callback identities,
and expected padded-region CRC must be recorded before it is programmed.

The integrity gate passes only when a freshly programmed successor boots and
reports the exact host-computed CRC in three complete consecutive frames.
Each of the three required application boots must report the same value.
A mismatch, incomplete frame, report absent ten seconds after enumeration,
unexpected Seed 2 USB identity, non-finite startup behavior, or loss of ROM or
Daisy-DFU recovery fails or makes the run inconclusive as appropriate. A CRC
match establishes the 131,072-byte QSPI region with 32-bit error-detection
strength; it does not become byte-for-byte readback and does not prove bytes
outside that range.

### User-directed time-boxed operational branch

Before the CRC addition was implemented, the user challenged whether that
work was proportionate for a brand-new spare with no retained application
data. The fixture already had exact target-path guards, an untouched accepted
Seed 1, verified bootloader bytes, and demonstrated immutable ROM recovery
both before and after bootloader installation. We therefore changed the next
question from installed-byte integrity to the narrower operational question:
does the already written candidate boot repeatedly and preserve the declared
MIDI, lifecycle, and headroom behavior?

This explicitly superseded the CRC amendment's planned prohibition on booting
`381c555e…92e6`. No CRC source was added and no successor image was built or
written. The CRC mechanism remains available as a later assurance instrument;
its gate is not passed, and the current image remains non-read-back-verified.

**Observed boot identity:** three consecutive normal boots returned Seed 2 as
`Variasynth Analog`, VID:PID `cafe:4019`, at unchanged location `0x03114000`,
USB address 13, and exact serial `SEED2-USB-SERIAL`. The distinct
Seed 2 USB session IDs were `6123733418284`, `6129270090387`, and
`6131038751849`. Seed 1 retained session `5858252788474`, location
`0x03113000`, and serial `SEED1-USB-SERIAL`. No DFU target remained
after any application boot.

The first boot produced seven complete idle diagnostic frames. The indexed
four-Part panic reached only Seed 2, raised its queue high-water and applied
batch to 4 for one report, and left active voices and all named fault counters
at zero. Boots two and three each produced six complete idle reports at 1%
render and 1% complete-callback load, with every named fault counter zero.

**Observed smoke result:** a CoreMIDI-indexed Seed-2-only fixture sent initial
four-Part panic, eight notes distributed across all four Parts, twenty
100-millisecond groups of CC 17–23 on every Part (28 events per group), eight
matching note-offs, and final panic. Telemetry reached eight active voices,
queue high-water 28, applied batch 28, 63% peak render, 64% peak complete
callback, and 1% peak complementary non-render work. Eight note-ons and eight
note-offs were observed; the 560 recognized parameter events ended at 48
modulo 128 as expected. The last three reports held zero active voices. `CC
99`, `CC 105`, `CC 106`, `CC 107`, and `CC 114` remained zero throughout.

Raw local logs and SHA-256 identities are:

| Artifact | SHA-256 |
| --- | --- |
| `artifacts/boot-sram-first-boot-seed2-midi.log` | `6cfccba1a445e4689b88685b5863eec803e7375fe8afcf9b7cff0216d478b8dc` |
| `artifacts/boot-sram-second-boot-seed2-midi.log` | `386f1e52a0f8ce762beae78b1c53fe3f6a61d0685b59787c48d34dcfc7530c2b` |
| `artifacts/boot-sram-third-boot-seed2-midi.log` | `386f1e52a0f8ce762beae78b1c53fe3f6a61d0685b59787c48d34dcfc7530c2b` |
| `artifacts/boot-sram-seed2-eight-slot-smoke-midi.log` | `76f838dd9da83a8db41663cb5b3170fba1876414ab0f47251e2d0ebb678816d5` |

The duplicate CoreMIDI display names were resolved without renaming either
device: Seed 1 is the first Variasynth endpoint pair and Seed 2, attached
later and re-created on each reset, is the second. Seed 2's destination index
3 and source index 3 were bound together by their shared CoreMIDI entity and
used for the panic and smoke. This operational routing does not replace the
USB-serial checks used for programming or enumeration claims.

### Bounded inference and next boundary

The unchanged PhaseFold application now passes the operational, recoverable
`BOOT_SRAM` spare-board development checkpoint: verified bootloader install,
no-application behavior, immutable-ROM recovery, three application boots,
four-Part/eight-slot MIDI lifecycle, bounded automation, final zero voices,
and headroom smoke all pass. The result is strong enough to unblock a
separately identified standalone Machine 2 exploration on this spare.

It does not establish byte-for-byte QSPI contents, audible output, a safe
missing-application erase procedure, interrupted-update behavior, full
BOOT_SRAM production performance, BOOT_QSPI behavior, contention, or the D-019
production placement decision. Those gates remain inconclusive or not run.
Seed 2 currently remains in normal `Variasynth Analog` mode on the operational
124,700-byte `381c555e…92e6` BOOT_SRAM image; Seed 1 remains unchanged.
