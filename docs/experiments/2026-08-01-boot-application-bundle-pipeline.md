# Boot-application bundle pipeline — 2026-08-01

**Status:** host pipeline passed and accepted for the next predeclared hardware
checkpoint; no board was queried, reset, placed in DFU, or written

## Question

Can a current or historical boot-managed Variasynth application be rebuilt,
identified, verified, and handed to the programmer without depending on mutable
canonical build files, while failing closed on a stale or replaced BIN, an
incomplete recovery specification, or the wrong physical target?

This is an infrastructure gate, not a synthesis or hardware-performance gate.
Its purpose is to make an ordinary product checkpoint and an exact rollback
repeatable enough that deployment stops interrupting Structure development.

## Entry state and hardware boundary

- Entry branch: local `main`, ahead of `origin/main` after the accepted
  four-Machine production-engine convergence.
- Pipeline implementation: `06de2b920f02a9285b5fa3d2d015bf4cfa4492e7`
  (`tools: make boot programming bundle-based`).
- Durable agent procedure: `486c5f4` (`agents: require verified boot bundles`).
- libDaisy: `9498417add4a4c76bc10737d5e9f43750a4da639`.
- TinyUSB: `dae3f9a366bfcddbf9dcf1b48d7500286a849539`.
- Compiler: project-local Arm GNU 15.2.Rel1; compiler SHA-256
  `87163a5e5d1cb93b07aa05d49a6fe290529f897642c6dd6ce5225085a2301e6e`.
- Accepted placement: analog `BOOT_SRAM`, 480 MHz, application stored from
  QSPI `0x90040000` and executed from SRAM `0x24000000`.

The last recorded device state remains authoritative: Seed 1 is on rollback
BIN `be505da2…6700`; Seed 2 is on Machine 2 Alpha `4c2fe60b…0d2`. This slice
used fake `ioreg` and `dfu-util` executables for programming-path tests. It did
not inspect or change either board.

## Defects this gate closes

The invalid-update recovery record had already identified the first defect.
The guarded application programmer derived its input from
`build/firmware-analog-boot-sram/variasynth_seed3.bin`. A deliberately staged
fixture newer than the ELF could survive an ordinary incremental build, and
the layout verifier did not prove that the BIN came from that ELF. The command-
line image hash prevented an undeclared write, but restoration still required
manual replacement or deletion of files inside the canonical build directory.

Testing the replacement exposed a second defect in the recovery specification.
The installed rollback source commit
`eccc98dd4e6c73f2983399c3c560192e2bcb0300` does not identify its build by
itself. Building the ordinary analog engine at that source produced the
126,132-byte `85d6dd22…5a82` image, not the installed 191,276-byte
`be505da2…6700` image. The installed image also requires the historical CMake
selection `VARIASYNTH_TWO_STRUCTURE_ANALOG=ON`.

The resulting rule is explicit:

> A boot-managed payload is identified by source, build profile, layout,
> firmware mode, and exact image hash. Source commit alone is insufficient.

## Implemented boundary

### Packaging

`scripts/package-boot-application.sh` accepts the declared layout, firmware
mode, application class, build profile, build directory, source commit, and
expected image SHA-256. It then:

1. verifies the resolved linker layout, CMake settings, link command, libDaisy
   `BOOT_APP` flags, memory regions, entry point, and capacity;
2. rejects a profile/CMake mismatch, including a missing or unexpected legacy
   two-Structure selection;
3. regenerates a temporary BIN from the ELF with the pinned `objcopy` and
   requires byte-for-byte equality with the build BIN;
4. requires the declared image SHA-256 and computes the padded application CRC;
5. copies the BIN, ELF, map, CMake cache, link command, and libDaisy flags into
   `build/boot-bundles/<image-sha256>`; and
6. writes a strict manifest binding source and submodule commits, toolchain,
   mode, class, profile, layout, bytes, every artifact hash, normalized map,
   attested length, and CRC.

The bundle files are read-only. If the content-addressed directory already
exists, packaging verifies it and rejects conflicting provenance metadata.

### Verification and programming

`scripts/verify-boot-bundle.sh` accepts only regular, non-symlink bundle files,
requires the exact manifest schema and value domains, recomputes every hash,
re-runs the layout verifier, regenerates the BIN from the bundled ELF, and
recomputes the padded CRC.

`scripts/program-boot-application.sh` now accepts only a verified bundle. It
does not derive or read a canonical firmware build directory. After bundle
verification it retains the existing physical guards: exact Daisy-DFU USB
path and serial, exactly one physical DFU device, the QSPI alternate and
`0x90040000` origin, the protected board's simultaneous normal-mode witness,
the independently supplied expected payload hash, and explicit confirmation.

`scripts/build-historical-boot-bundle.sh` archives the declared commit into a
deterministic workspace keyed by commit, build profile, firmware mode, and
layout. It uses the exact checked-out pinned submodules and toolchain, applies
the declared historical profile, builds from an empty directory, and refuses
unless the result matches the recorded payload hash.

The Make interface exposes current, historical, verify, generic-program, and
fake-device self-test targets. `BOOT_BUNDLE_ROOT` is one explicit variable
shared by packaging, testing, and current-image programming.

## Host results

### Current product bundle

| Field | Result |
| --- | --- |
| Bundle | `build/boot-bundles/293a1dfb6908ae32ee0ff4a7ff31aabb1907c2cdcb14215ad9e278ce183cb94c` |
| Class / profile | `product` / `product` |
| Firmware source | `06de2b920f02a9285b5fa3d2d015bf4cfa4492e7` |
| Image | 140,284 bytes |
| BIN | `293a1dfb6908ae32ee0ff4a7ff31aabb1907c2cdcb14215ad9e278ce183cb94c` |
| ELF | `cbc9f8e099d88f56748ed3b25813645ff3408dbf6af45abf55429a9bb08ed59c` |
| Normalized map | `e3a3a840190701359f16ed7752a8e90eba4c9111c9a3b1d85ecd7cfba1f0e3c2` |
| Attested bytes / CRC | 196,608 / `0xae1f3125` |

The operator-facing command
`make boot-pipeline-self-test APPLICATION_SHA256=293a…94c` rebuilt the current
product, packaged it at the default content address, verified it, and passed
the fake-device suite. The image, ELF, normalized map, and CRC are unchanged
from the production-engine convergence control.

### Historical rollback bundle

| Field | Result |
| --- | --- |
| Bundle | `build/boot-bundles/be505da26a82b834634807b8c5caea025a97eec1c5ba62e13fd505ed892d6700` |
| Class / profile | `recovery` / `legacy-two-structure` |
| Firmware source | `eccc98dd4e6c73f2983399c3c560192e2bcb0300` |
| Image | 191,276 bytes |
| BIN | `be505da26a82b834634807b8c5caea025a97eec1c5ba62e13fd505ed892d6700` |
| ELF | `9c47f724d0df49492a396f6ca61c598254016021309f10f553819cda729cb153` |
| Bundle normalized map | `e5f097f7c95461a30692053f738ce897b0104252f6590c7e6ad45407ba82cbfd` |
| Attested bytes / CRC | 196,608 / `0x230235d2` |

Two independent clean historical reconstructions agreed on the BIN, ELF,
normalized map, CMake cache, link command, and libDaisy flags. The deterministic
workspace removed the randomized source-root text observed in the first two
prototype runs.

The original rollback experiment's normalized-map identity
`002514dd…009be` remains valid evidence for its original canonical build. The
new bundle's `e5f097f7…cbfd` is not claimed to equal it: the historical archive
is built under a separate source root, and the legacy map normalization removes
GNU LTO temporary names but not CMake's source-root-dependent object labels.
The executable identities are stronger here and match exactly: both the BIN
and ELF reproduce byte for byte, as does the CRC of the stored application
region.

### Fake-device and refusal matrix

The same suite passed against product and rollback bundles:

| Test | Result |
| --- | --- |
| Verify untouched bundle and all manifest hashes | Pass |
| Append one byte, update its manifest hash/length/CRC and content address | Refused because BIN no longer reproduces from ELF |
| Preflight with exact fake target and witness | Pass; writer not invoked |
| Program with exact fake target and witness | One invocation, exact bundle BIN at `0x90040000` |
| Wrong independently supplied image hash | Refused before writer |
| Wrong Daisy-DFU serial | Refused before writer |
| Two physical DFU devices | Refused before writer |
| Missing protected-board normal witness | Refused before writer |
| Any refusal path reached fake writer | No |

The Release host suite also passes 9/9, shell syntax checks pass, and
`git diff --check` passes. The current analog `BOOT_SRAM` firmware build and
layout verifier pass as part of the public Make self-test.

## Disposition

**Passed for host deployment infrastructure.** The programmer's payload is now
an independently verified immutable bundle rather than whatever file happens
to occupy a canonical build path. Historical recovery has an exact, tested,
single-command reconstruction and cannot silently omit its build variant.

The earlier manual-staging instructions in the invalid-update recovery record
remain accurate history of that experiment, but they are obsolete procedure.
Do not repeat them. Use the current bundle commands in `docs/bring-up.md`.

## Observation, inference, and unresolved work

**Observed:** both known executable controls reproduce exactly; repeated
historical builds produce stable supporting identities; all simulated write
and refusal cases behave as declared; no hardware tool was given access to a
real device.

**Inference:** the stale/replaced-BIN family can no longer produce a silent
write, because both packaging and programming regenerate and compare the BIN
from the ELF. A missing historical profile can no longer produce a plausible
substitute, because the profile and expected payload hash are independent
hard gates.

**Unresolved:** the changed bundle-based programmer has not yet completed a
real Daisy-DFU transaction. Its first hardware use belongs inside the already
required Seed 1 product checkpoint, with preflight, exact live target identity,
three cold-start CRC frames, synchronized performance/audio evidence, and the
verified rollback bundle ready. Passing this host gate does not identify a
running board image and does not accept the product image on Seed 1.
