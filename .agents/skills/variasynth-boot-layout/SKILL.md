---
name: variasynth-boot-layout
description: >
  Design, implement, and evaluate Variasynth bootloader-managed application
  placement across direct internal flash, BOOT_SRAM, BOOT_QSPI, or a measured
  hybrid while preserving ROM-DFU recovery, exact image identity, real-time
  headroom, and storage isolation. Use for "bootloader", "BOOT_SRAM",
  "BOOT_QSPI", "QSPI execution", "move firmware out of internal flash",
  "flash is full", "linker script", "application placement", "boot recovery",
  "program-dfu", or any change to where the application is stored or executed.
---

# Boot layout

Treat deployment as a recoverability and real-time experiment, not merely a
way to make the linker accept a larger image. The accepted deployment is the
control: the one named in `HANDOFF.md`, or in the latest
installation record under `docs/experiments/` when those notes are absent. A
candidate layout must preserve its musical behavior and bounded callback
performance.

## Read the authority and pinned implementation

Read:

1. `HANDOFF.md` and its dated target, when present, for the
   exact source, running image, recovery image, board state, and next action;
2. decisions D-018, D-019, D-022, and D-028 in `docs/decisions.md`;
3. the memory and current-constraints sections of `docs/architecture.md`;
4. `third_party/libDaisy/doc/md/_a7_Getting-Started-Daisy-Bootloader.md`;
5. the pinned `third_party/libDaisy/core/Makefile` and its flash, SRAM, and
   QSPI linker scripts; and
6. the provenance-review and experiment-record skills.

Do not assume a bundled Daisy bootloader binary is Seed3-compatible merely
because it is present in the pinned libDaisy revision. Establish compatibility
for the exact board revision and binary before programming it.

## Keep the two bootloaders distinct

The STM32 ROM bootloader and the optional Daisy bootloader are different:

- STM32 ROM DFU is immutable recovery code in system memory.
- The Daisy bootloader is an application programmed into internal flash at
  `0x08000000`.
- A boot-managed Variasynth application is stored from `0x90040000` in QSPI;
  `BOOT_SRAM` copies it into SRAM before execution, while `BOOT_QSPI` executes
  it from QSPI.
- A direct-internal application path commonly writes at `0x08000000`, where a
  Daisy bootloader also resides. Inspect the repository script and resolved
  address; never run a direct-app writer after bootloader installation.

Never describe a board as recoverable without demonstrating how to re-enter
STM32 ROM DFU and restore a known image.

Always report image storage and instruction execution separately. Both
boot-managed candidates store the application in QSPI. `BOOT_SRAM` is not
execute-in-place: the bootloader copies the bounded image into SRAM before
jumping to it. Do not shorten either outcome to "the firmware runs from QSPI"
unless the measured layout actually uses QSPI execution.

## Predeclare exact identities and gates

Before changing build files or hardware, record:

- the accepted source commit, deployment mode, and dirty-worktree state;
- the exact accepted performance control and recovery images from the
  handoff or the latest installation record;
- compiler, libDaisy revision, CPU profile, backend, and render quantum;
- the exact bootloader binary filename, version, hash, license/provenance, and
  verified Seed3 compatibility basis;
- the board reserved for destructive deployment work;
- candidate application placement, linker script, vector address, text/data
  regions, and QSPI partition boundaries;
- build, install, update, readback or alternative attestation, rollback, and
  interrupted-update procedures;
- boot-time, memory, render, callback, and contention metrics; and
- pass, fail, inconclusive, and recovery conditions.

Use a spare Seed3 for initial bootloader, invalid-image, interrupted-update,
and recovery trials. Do not consume a board reserved as a known-good transport
or performance regression target merely because it is physically available.

## Build candidates without touching hardware

Inspect whether the repository exposes guarded bootloader and application
targets. If it does not, add explicit, non-overlapping build directories and
named storage choices before any device work. Do not silently change the
meaning of an existing build or flash target.

For each candidate, verify from ELF sections and the linker map that:

- internal `FLASH` contains no boot-managed application section;
- `.isr_vector` and `.text` reside in the location accepted by the Daisy
  bootloader;
- `BOOT_SRAM` reserves the bootloader's 32 KiB SRAM region and fits its copy
  limit;
- `BOOT_QSPI` places executable and read-only data in QSPI while writable state
  remains in intended internal memory;
- audio DMA buffers retain suitable RAM_D2 placement and alignment;
- stack, DTCM, SRAM, RAM_D2, and any SDRAM regions do not overlap; and
- generated `.bin`, `.elf`, and map identities are recorded separately.

Run host tests and compare the candidate's Cortex call graph with the accepted
source. A placement experiment must not smuggle in a DSP or lifecycle change.

## Create guarded programming paths first

Do not invoke libDaisy's generic `program-boot` or `program-dfu` recipes as an
unreviewed shortcut. Add repository guards that resolve and verify:

- one immutable, content-addressed boot bundle rather than a mutable canonical
  build directory;
- the declared application class, build profile, source commit, pinned
  submodules, compiler, layout, and firmware mode in that bundle;
- byte-for-byte reproduction of the bundled BIN from the bundled ELF;
- exactly one intended STM32 ROM-DFU or Daisy-bootloader target;
- the expected board identity and DFU alternate;
- whether the payload is a bootloader, direct application, SRAM application,
  or QSPI application;
- the exact destination address and byte range;
- the payload hash before writing; and
- byte-for-byte readback where the target supports it.

Build profile is part of image identity. A historical source commit alone is
not a recovery specification: name the profile that selected its CMake source
surface, and require the recorded image hash. Package a current or historical
payload with the repository target, verify the resulting
`build/boot-bundles/<image-sha256>` directory, and give only that directory to
the programming guard. Never restore an older payload by copying its files
over `build/firmware-*`, and never let an ordinary rebuild choose what the
programmer reads.

Run `make boot-pipeline-self-test APPLICATION_SHA256=<sha256>` before the first
live use of a changed packaging or programming path. The self-test must use
fake USB and DFU tools and prove the stale/replaced-BIN, wrong-hash,
wrong-target, duplicate-DFU, and absent-witness refusals without touching a
board.

If QSPI application readback is unavailable through the chosen update path,
record that limitation and require an explicit alternative integrity check.
Do not call such an image read-back-verified.

## Exercise recovery before performance

Use the predeclared spare board and proceed in bounded phases:

1. prove entry to STM32 ROM DFU and preserve the exact recovery command;
2. install and verify the exact Daisy bootloader;
3. reset and observe its grace-period and no-application behavior;
4. program one identified application through the guarded application path;
5. verify normal Variasynth enumeration and application identity;
6. return deliberately to both Daisy bootloader and STM32 ROM DFU; and
7. perform the declared invalid or interrupted update and recover without
   relying on an unrecorded manual state.

Stop on ambiguous DFU identity, an unexpected alternate or address, failed
readback, inability to enter ROM DFU, unexplained LED state, or a bootloader
binary whose Seed3 basis remains uncertain.

## Compare real-time behavior

Keep source, firmware backend, clock, MIDI fixture, audio route, and board
conditions fixed. Compare direct flash, `BOOT_SRAM`, and `BOOT_QSPI` using:

- boot-to-enumeration time and repeatability;
- code capacity and every runtime-memory region;
- stable one-, four-, and eight-slot load;
- dense replacement, isolated CC 17/18, and exact broad automation;
- analog `CC 103` render and `CC 100` complete-callback maxima;
- `CC 99`, `CC 105`, `CC 106`, `CC 107`, and `CC 114` integrity counters;
- direct analog capture and exact lifecycle return to zero; and
- representative QSPI reads, SDRAM traffic, and any sample-cache activity
  outside rendering.

Require at least 30% measured peak render and complete-callback headroom for
the named analog worst case. Report cold-cache, warm-cache, and contention
conditions when they can differ; an average without the peak is insufficient.

## Protect firmware and resource storage

Do not treat unused QSPI addresses as an informal user filesystem. Record
erase-sector boundaries, application maximum size, bootloader-reserved space,
factory-resource space, update staging, and power-loss behavior. Keep mutable
Projects, presets, sequences, and user samples in a separately selected
authoritative store; no render callback may synchronously fetch a file or a
cross-node resource.

## Decide or pivot explicitly

Prefer `BOOT_SRAM` when it preserves the accepted timing and leaves adequate
runtime memory. Prefer `BOOT_QSPI` only when execute-in-place cost and
contention remain inside the full gate. Consider a hybrid only after profiles
identify specific hot sections and the custom linker remains recoverable and
maintainable.

Always record the result in `docs/experiments/`. When the local notes
are present, narrate it in `JOURNAL.md` and leave accurate operational truth
in `HANDOFF.md`. Update `docs/architecture.md`, `docs/decisions.md`, and the
charter decision ledger only for an accepted contract or an explicit product
decision.

The placement decision is **closed**: `BOOT_SRAM` is accepted under D-019,
D-022, and D-031, `BOOT_QSPI` is rejected on measured complete-callback load,
and a hybrid is unopened and weakened rather than supported by that
measurement. Reopen it only with new measured evidence, not on intuition about
capacity. Note also that the bootloader does **not** validate an application
before jumping to it; it was measured accepting a truncated image and jumping
into it, so recovery rather than detection is what covers a non-booting
image.
