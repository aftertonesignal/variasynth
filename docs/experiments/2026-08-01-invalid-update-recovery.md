# Invalid-update recovery gate — 2026-08-01

**Status:** both phases passed on Seed 2; the accepted application and the
Machine 2 alpha were restored and re-proved

## Question

Does the pinned Daisy v6.4 deployment path *detect* a corrupted stored
application, and does it remain *recoverable* from a truncated one, using only
the guarded repository path and without relying on an unrecorded manual state?

The answer changes a decision. This was the last gate genuinely required before
any boot-managed deployment could be called production-ready: D-019/D-022 could
not close on `BOOT_SRAM` as an **accepted placement** while it remained
**Not run**. At the time of predeclaration `BOOT_SRAM` was only the *selected
placement candidate* — the layout the measured comparison favoured while those
decisions stayed open. The hardware result below closes them.

## Scope and what this gate cannot establish

Phase 2 proves recovery from a bad **stored** image. It does **not** prove
update atomicity under a real power interruption, which involves partial erase,
partial write, and an interrupted DFU state machine. Update atomicity is
recorded separately as **Not run** and phase 2 must not be allowed to stand in
for it.

Escalating to a corrupted byte *inside* the application image is a separate and
riskier gate. It is not part of this one and requires its own predeclaration.

Neither phase measures render or callback headroom. The matched performance
matrix is already complete and is not re-opened here.

## Topology and reserved board

Seed 2 is the reserved recoverable deployment test board, exactly as in the
placement comparison. Seed 1 is the accepted synthesis node and must not be
enumerated into DFU, written, reset, or otherwise changed at any point. Seed 1's
normal USB serial is required as a simultaneous witness by the guarded writer,
which is a read-only use of that board.

Seed 2 currently holds the standalone Machine 2 alpha. This gate displaces it
and must restore it, because the handoff records that Seed 2 stays on
`4c2fe60b…0d2` until effects/master firmware exists.

### Entry state observed at predeclaration

Both boards were reconnected before this predeclaration and were observed
read-only. `ioreg` reports 18 USB products, of which two are Variasynth:

| Board | Product | Location | USB serial |
| --- | --- | --- | --- |
| Seed 1 | `Variasynth Analog` | `0x03113000` | `SEED1-USB-SERIAL` |
| Seed 2 | `Variasynth M2 Alpha` | `0x03114000` | `SEED2-USB-SERIAL` |

`dfu-util -l` reports no DFU target. Both identities match the images the
handoff records as installed. Session IDs and bus locations are re-derived at
run time and are not carried forward from any earlier session.

Because Seed 2 currently advertises the distinct `Variasynth M2 Alpha` name, the
duplicate-product-name ambiguity is absent at this moment. It returns as soon as
the `BOOT_SRAM` PhaseFold image is written, when both boards advertise
`Variasynth Analog`.

## Identity and controls

- Source: `a2c2918b040e64661dffc02f4f8f72b447641381`, clean worktree apart from
  the fixture generator added by this predeclaration
- Compiler: project-local Arm GNU Toolchain 15.2.Rel1
- libDaisy: `9498417add4a4c76bc10737d5e9f43750a4da639`
- TinyUSB: `dae3f9a366bfcddbf9dcf1b48d7500286a849539`
- Backend/profile: analog codec/SAI, 480 MHz, 48 kHz, 48 frames, Release `-O3`
- Accepted `BOOT_SRAM` application: 126,132 bytes, BIN
  `85d6dd22f397fea333c75c84a3620a31ee5a2b479c27b7cf726382f0127a5a82`, ELF
  `da30ec8742d5eaefdaa60a581bf20a5bec6bb68d06d93294afc8d7770df14ecf`,
  normalized linker map
  `b914c219ee3a8216063fd3d85ca3bcc61aaee4ee4976bef0ec52f548f4f9ada7`
- Attested region: QSPI `0x90040000`–`0x9005ffff`, exactly 131,072 bytes, being
  the 126,132-byte application plus a 4,940-byte erased tail through the next
  64 KiB sector boundary
- Accepted attestation: padded CRC-32/ISO-HDLC `0x42f3c2ad`, emitted as
  CC 92–97 = 66, 45, 5, 79, 23, 4
- Seed 2 Daisy-bootloader DFU: path `3-1.1.4`, serial `SEED2-DFU-SERIAL`,
  alternate 0, `@Flash`, QSPI application origin `0x90040000`
- Seed 2 normal USB serial: `SEED2-USB-SERIAL`
- Seed 1 protected normal USB serial: `SEED1-USB-SERIAL`

The host CRC utility passes its `123456789` standard vector, reproduces
`0x42f3c2ad` from the accepted payload, and agrees with an independent
`zlib.crc32` calculation over the same padded region.

## Fallback chain established before any write

1. **Application.** Exact `85d6dd22…5a82`, reproducible by clean rebuild. Two
   independent clean links in separate build directories reproduced the BIN, the
   ELF, and the normalized map exactly during this predeclaration.

   The attested successor had **no recorded normalized map identity** until now.
   It is `b914c219…ada7`, and because two clean links produced it, it is a
   reproduced control rather than a first observation. The `3ed12883…70d` value
   quoted elsewhere belongs to the superseded pre-attestation 124,700-byte
   `381c555e…92e6` candidate and **must not** be quoted for this successor. The
   same trap was already recorded for the `BOOT_QSPI` successor.
2. **Board's resting image.** Machine 2 alpha, 83,516 bytes,
   `4c2fe60b152086ddfb3630b2e2a6fc271835b82eb05cdff63e7e1a44e98cd0d2`.
3. **Daisy bootloader.** `dsy_bootloader_v6_4-intdfu-2000ms.bin`, 130,188
   bytes, SHA-256
   `76296b6bd625e5e5dbeba2431619a0ed90ae2c0a3a99258df00a64a0b8b9ec35`, already
   written to Seed 2's internal flash and read back byte for byte. Reuse that
   evidence; **do not rewrite the bootloader merely as rehearsal.**
4. **Immutable recovery.** STM32 ROM DFU, serial `200364500000`, alternate
   `@Internal Flash /0x08000000`, re-proved twice, most recently after QSPI
   execution.

Recoverability does not rest on the application at all. The Daisy bootloader
lives in internal flash and runs before any stored application, so a plain
`RESET` always returns to its grace period regardless of what QSPI holds.

## The guarded path and its one hazard

`scripts/program-boot-application.sh` derives its build directory from the
layout and application class, so a boot-managed analog write always reads
`build/firmware-analog-boot-sram/variasynth_seed3.bin`. It runs
`scripts/verify-boot-layout.sh` first, which binds the ELF sections, linker map,
CMake cache, link command, and libDaisy flags, and checks the BIN only for
nonzero size within the layout capacity. **The verifier does not bind the BIN to
the ELF.** The payload is instead bound by the exact SHA-256 passed on the
command line, which is the stronger of the two properties and is what makes a
declared fixture writable at all.

A fixture is therefore written by placing it at that canonical path and
declaring the fixture's own hash. This creates one hazard that must be handled
explicitly:

> A fixture left at the canonical path is *newer* than the ELF, so an ordinary
> `make` will consider the BIN up to date and will **not** regenerate it. A
> corrupted payload could otherwise survive a rebuild silently.

Restoration must therefore be `rm -rf build/firmware-analog-boot-sram` followed
by a full rebuild and an explicit hash check — never a bare `make`. If the
rebuild does not reproduce `85d6dd22…5a82` exactly, stop and write nothing
further.

## Phase 1 — corrupted but bootable

This phase isolates **detection** from recovery. The application bytes are
untouched, so the image is expected to boot normally and report a wrong CRC.

### Why the perturbation is provably inert

Three independent arguments, none of which depends on the Daisy bootloader's
copy length. That length is not determinable from this repository: the
bootloader is a prebuilt binary in the pinned libDaisy tree and its source is
not present.

1. **Storage identity.** After the accepted write, the tail of the attested
   region reads `0xff`; this is not an assumption but the empirical premise of
   the three-boot `0x42f3c2ad` match already recorded on hardware. The fixture
   reproduces that same 131,072-byte region with exactly one byte changed, so
   the stored state differs from the accepted state in exactly one byte and any
   behavioural difference is attributable to that byte alone.
2. **Address.** Even under a whole-region copy, offset 131,071 maps to SRAM
   `0x2401ffff`. That address lies above the highest application section VMA
   (`.fini_array` ends at `0x2401b4e8`), above the highest stored LMA
   (`0x2401ecb4`, the end of the `.data` image), outside the stack
   (`_estack = 0x20020000`, DTCMRAM), outside the heap (`end = 0x30008000`,
   RAM_D2), and far below the bootloader's reserved final 32 KiB of SRAM
   beginning `0x24078000`. No application section, symbol, stack, or heap maps
   to it, and it cannot reach bootloader state.
3. **Detection certainty.** A CRC whose generator polynomial has more than one
   term detects every single-bit error. The perturbation is a single cleared
   bit, so the predicted mismatch is a certainty rather than a probability.

"Away from the vector table" is **not** the criterion and must not be used as
one.

### Fixture

Produced by `scripts/make-recovery-fixtures.sh`, which refuses to run unless its
source is the exact accepted payload, and which verifies that the application
bytes survive intact and that exactly one byte differs at the declared offset.
Generation is deterministic across repeated runs.

| Property | Value |
| --- | --- |
| File | `artifacts/recovery-gate/boot-sram-corrupt-tail.bin` |
| Bytes | 131,072 |
| SHA-256 | `beea04ac12ea4b72bd72b4eb0381187cea80f730d903b491af38ac92ce4f2dee` |
| Altered byte | 0-based offset 131,071, QSPI `0x9005ffff`, `0xff` → `0xfe` |
| Application bytes | byte-for-byte identical to `85d6dd22…5a82` |

### Predicted device report

This is a **known-answer test**, not a bare mismatch check. The exact value the
device must report is computed in advance and independently confirmed by
`zlib.crc32`:

| Placement | CRC-32 | CC 92 | CC 93 | CC 94 | CC 95 | CC 96 | CC 97 |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Accepted | `0x42f3c2ad` | 66 | 45 | 5 | 79 | 23 | 4 |
| Corrupted fixture | `0x35f4f23b` | 66 | 59 | 100 | 83 | 47 | 3 |

Requiring the exact predicted value proves the attestation covers the tail at
the declared offset under the declared polynomial. Merely observing "not
`0x42f3c2ad`" would prove much less.

### Pass, fail, and inconclusive conditions

**Passed** requires all of:

- Seed 2 enumerates normally at serial `SEED2-USB-SERIAL`;
- three consecutive frames reconstruct exactly `0x35f4f23b`, from the explicitly
  selected CoreMIDI source occurrence, on each of three independent boots; and
- a control probe run against the same boot with `--expected 0x42f3c2ad`
  **fails**.

**Failed** if the device reports `0x42f3c2ad` after the corrupted write, or
reports a value that is neither predicted value, or emits a zero marker.

**Inconclusive** if enumeration is ambiguous, frames are incomplete, or the
CoreMIDI source occurrence cannot be re-derived with confidence.

### Restoration

Clean rebuild, hash check, guarded write of exact `85d6dd22…5a82`, then three
boots × three consecutive `0x42f3c2ad` frames. Phase 2 does not begin until this
restoration passes.

## Phase 2 — truncated and non-booting

This phase isolates **recovery**. It models a download that stopped early.

### Fixture

| Property | Value |
| --- | --- |
| File | `artifacts/recovery-gate/boot-sram-truncated-1024.bin` |
| Bytes | 1,024 |
| SHA-256 | `4aad59216ef3acafc8ac62d3becf6d327d3a75f7d64c9f20403aba4dacc5d728` |
| Contents | exact 1,024-byte prefix of the accepted application |

The payload retains the complete 664-byte vector table, whose initial stack
pointer is `0x20020000` and whose reset vector is `0x2400e82d`. `Reset_Handler`
lies at image offset 59,436, which is 58,412 bytes beyond the truncation, so the
entry point is **provably absent** from the stored payload rather than merely
suspected to be damaged.

### Admissible observables

The pinned bootloader documentation states that an error in the bootloading
process emits a single SOS pattern on the user LED and then continues as normal,
and that with no loadable program it waits in the grace period until a DFU
transaction occurs. Two outcomes are therefore admissible and both are
recoverable:

1. the bootloader rejects the image, emits SOS, and remains DFU-reachable; or
2. the bootloader accepts the head and jumps, fetching erased memory as an
   undefined instruction, and the application faults or locks up.

The gate is on **recovery**, not on which branch occurs. Which branch does occur
is recorded as an observation of bootloader behaviour, since it is not
determinable from the pinned sources.

One consequence is deliberately left open rather than assumed: whether the DFU
transaction erases one 64 KiB sector or both is not predicted here. Either way
the stored image is invalid, and the restore write re-erases the region and is
self-verifying through the three-boot CRC re-proof.

### Pass, fail, and inconclusive conditions

**Passed** requires all of:

- no `Variasynth Analog` enumeration at Seed 2's normal serial after the
  truncated write and reset;
- no valid attestation frame;
- Daisy DFU reachable again at exactly path `3-1.1.4` and serial
  `SEED2-DFU-SERIAL` after tapping and releasing `RESET` and then holding `BOOT`
  during the grace period; and
- the known-good application restored through the guarded path and re-proved by
  three boots × three consecutive `0x42f3c2ad` frames.

**Failed** if the truncated payload enumerates normally and emits valid frames,
which would mean the declared write did not take effect; or if Daisy DFU cannot
be re-entered.

**Inconclusive** if the board's state after the write cannot be distinguished
from a cable, host, or enumeration problem.

### Restoration

Identical to phase 1's restoration, followed by the final board state below.

## Final board state

Restore the exact Machine 2 alpha `4c2fe60b…0d2` through the guarded `machine2`
class and verify its distinct `Variasynth M2 Alpha` enumeration, PID
`cafe:401a`, and a clean four-Part panic to zero voices with every named fault
counter at zero. Machine 2 predates the attestation feature and its target
compiles it out, so its restoration rests on enumeration identity and behaviour
— the same standard under which the alpha was originally accepted. Record that
explicitly rather than implying CRC evidence exists for it.

## Procedure

Safest first. Each numbered step completes and is recorded before the next
begins.

1. Re-observe both boards: normal USB identities, absence of any DFU target, and
   the live CoreMIDI source occurrence. Nothing below may assume a session ID or
   bus location survived a reconnection.
2. Clean-rebuild `firmware-analog-boot-sram` and require exact
   `85d6dd22…5a82`, `da30ec87…ecf`, and normalized map `b914c219…ada7`.
   **Done at predeclaration:** two clean links in separate directories
   reproduced all three.
3. Generate both fixtures and require their declared sizes, hashes, and the
   single-byte difference check. **Done at predeclaration:** both fixtures
   regenerated identically from the fresh clean build, which is a stronger
   determinism check than repeating generation against one build.
4. Enter **only** Seed 2 into Daisy DFU: tap and release `RESET`, then press and
   hold `BOOT` during the grace period. Holding `BOOT` through `RESET` selects
   STM32 ROM DFU instead, and the guarded writer correctly refuses that target.
5. Phase 1 preflight with `VARIASYNTH_DFU_PREFLIGHT_ONLY=YES` and the corrupted
   fixture's own hash. No write occurs.
6. Phase 1 write, then three boots, each proving `0x35f4f23b` three times, plus
   the failing `0x42f3c2ad` control.
7. Restore: `rm -rf` the build directory, rebuild, verify the hash, guarded
   write, three boots × three `0x42f3c2ad` frames.
8. Phase 2 preflight, write, reset, and record which admissible observable
   occurred.
9. Re-enter Daisy DFU and restore the known-good application; re-prove it.
10. Restore the Machine 2 alpha and verify its identity and clean panic state.
11. Confirm no DFU target remains, and that Seed 1 was never enumerated into
    DFU, written, or reset.

The exact guarded command form is:

```sh
VARIASYNTH_DFU_PREFLIGHT_ONLY=YES scripts/program-boot-application.sh \
    sram analog 3-1.1.4 SEED2-DFU-SERIAL SEED1-USB-SERIAL \
    <exact-payload-sha256> PROGRAM_BOOT_APPLICATION
```

The attestation probe form is:

```sh
build/host/qspi_attestation_probe --device "Variasynth Analog" \
    --device-occurrence <live> --expected 0x35f4f23b --frames 3 --timeout 30
```

Both Seeds enumerate under `Variasynth Analog` while Seed 2 carries a PhaseFold
image, which is why the occurrence must be re-derived from live enumeration and
bound explicitly rather than defaulting to the first duplicate product name.

## Stop rules

Stop, record, and change nothing further if any of these occur:

- the clean rebuild does not reproduce `85d6dd22…5a82` exactly;
- more than one DFU target is present, or the path, serial, alternate, or QSPI
  origin differs from the declared values;
- Seed 1's normal-mode witness is absent or ambiguous;
- a fixture's size, hash, or single-byte difference check fails;
- the device reports a CRC that is neither predicted value;
- Daisy DFU cannot be re-entered after either phase;
- STM32 ROM DFU cannot be entered when required as the deeper fallback; or
- any LED, enumeration, or counter state cannot be explained.

Widening a gate after observing a failure is not permitted. Substituting a
fixture after observing a failure is not permitted.

## Gate disposition

| Gate | Pass rule | Disposition |
| --- | --- | --- |
| Application reproducibility | Two clean links reproduce BIN, ELF, and normalized map | **Passed** (host-only) |
| Fixture construction | Declared sizes, hashes, single-byte difference, deterministic regeneration | **Passed** (host-only) |
| Predicted corrupted CRC | Host tool and independent `zlib.crc32` agree on `0x35f4f23b` | **Passed** (host-only) |
| Phase 1 corruption detection | Three boots × three consecutive `0x35f4f23b` frames, and `0x42f3c2ad` control fails | **Not run** |
| Phase 1 restoration | Exact rebuild, guarded write, three boots × three `0x42f3c2ad` frames | **Not run** |
| Phase 2 invalid-image recovery | No normal enumeration, Daisy DFU re-entered, known-good application restored and re-proved | **Not run** |
| Machine 2 restoration | Exact guarded write, original identity, clean panic | **Not run** |
| Update atomicity under power interruption | Partial erase, partial write, interrupted DFU state machine | **Not run** (out of scope) |
| Corrupted byte inside the application image | Separate predeclaration | **Not opened** |
| D-019 / D-022 closure | Phases 1 and 2 pass and the charter ledger records the decision | **Open** |

## Corrections to the design recorded in the handoff

Two statements in the agreed design are corrected here, both in the direction of
claiming less:

1. The claim that the corrupted byte "is never copied into SRAM because only the
   application image is loaded" is **withdrawn**. The Daisy bootloader is a
   prebuilt binary and its copy length is not determinable from this repository.
   The inertness argument is rebuilt on storage identity and address, neither of
   which needs that length.
2. The detection gate is **strengthened** from "expect a CRC mismatch" to
   requiring the exact predicted value `0x35f4f23b` plus a failing control at
   the accepted value. A bare mismatch would not prove the attestation covers
   the declared offset under the declared polynomial.

No programming command, reset, DFU entry, or other state-changing device action
occurred while producing this predeclaration. Only host tools ran against the
existing verified build directory, plus the read-only entry sweep recorded
above.

## Hardware result — 2026-08-01

Everything below ran after the predeclaration above was committed. The gates,
fixtures, and predicted values were frozen before any device action and are not
restated differently here.

### Entry state and a guard refusal before any write

`dfu-util` found exactly one target: `[0483:df11]`, path `3-1.1.4`, `alt=0`,
name `@Flash /0x90000000/64*4Kg/0x90040000/60*64Kg/0x90400000/60*64Kg`, serial
`SEED2-DFU-SERIAL` — the Daisy bootloader's QSPI alternate, not ROM DFU. Seed 1
remained normal as the protected witness at serial
`SEED1-USB-SERIAL`.

A preflight run with the **accepted** payload passed every guard and printed the
expected `0x42f3c2ad` without writing. The phase-1 fixture was then staged at the
canonical BIN path and a preflight was run that deliberately declared the
*accepted* hash against it. The guard refused with exit 1 before any device
contact:

```
Application SHA-256 does not match the predeclared payload.
Expected: 85d6dd22f397fea333c75c84a3620a31ee5a2b479c27b7cf726382f0127a5a82
Actual:   beea04ac12ea4b72bd72b4eb0381187cea80f730d903b491af38ac92ce4f2dee
```

This is the fail-closed behaviour that makes staging a fixture at the canonical
path safe: a mismatch between what is staged and what is declared cannot reach
the device.

### Phase 1 — corrupted but bootable

**Observed.** The fixture preflight independently recomputed
`crc32=0x35f4f23b` with CC 92–97 = 66, 59, 100, 83, 47, 3, matching the
predeclaration exactly. This is a third independent derivation of that value
after the host tool and `zlib`. The guarded write then erased and downloaded
exactly 131,072 bytes at `0x90040000`.

The canonical build directory was immediately clean-rebuilt back to
`85d6dd22…5a82`, so no corrupted payload rested at that path during the boots.

Three independent application boots followed. The corrupted image **booted
normally every time**, which is what isolates detection from recovery:

| Boot | Session | Frames at `0x35f4f23b` | Control at `0x42f3c2ad` |
| --- | --- | --- | --- |
| 1 | `7295730108423` | 3 of 3 matched | refused, exit 1 |
| 2 | `7298838955591` | 3 of 3 matched | refused, exit 1 |
| 3 | `7301278020200` | 3 of 3 matched | refused, exit 1 |

Seed 2 enumerated as `Variasynth Analog` at location `0x03114000`, serial
`SEED2-USB-SERIAL`, on every boot, and no DFU target remained after any
of them. Frames came from CoreMIDI source occurrence 2, re-derived live and
reported by the probe as index 3.

**Control result.** The probe's exit status was verified directly, without a
pipeline: exit 1 against the wrong expectation, exit 0 against the right one.
An earlier reading of `exit=0` on a failing control was a measurement error on
our side — `tee` was masking the probe's status — and not a tool defect. The
probe reports failure correctly.

**Inference.** A single cleared bit at QSPI `0x9005ffff`, 4,939 bytes past the
last stored application byte, was detected on every boot at exactly the value
predicted in advance. That the *predicted* value appeared, rather than merely
some value other than `0x42f3c2ad`, establishes that the attestation covers the
declared region through the declared offset under the declared polynomial. The
application ran normally throughout, confirming the perturbation was inert as
argued.

### Phase 1 restoration

The accepted 126,132-byte application was rewritten through the guarded path and
re-proved on three boots — sessions `7304533548950`, `7305043496091`, and
`7305375960590` — each with three consecutive `0x42f3c2ad` frames. The control
inverted as expected: `0x35f4f23b` was refused once the accepted image was back.

### Phase 2 — truncated and non-booting

**Observed.** The 1,024-byte fixture preflighted and wrote successfully at
`0x90040000`. After a plain reset, Seed 2 was **absent from USB entirely**: no
`Variasynth Analog` at its serial, no DFU target, and no CoreMIDI source for the
probe to open. The user reported the **LED was not illuminated**.

**Inference.** This is admissible outcome 2 of the two predeclared branches. The
bootloader did not remain in its pulsing grace period and did not emit the SOS
pattern its documentation describes for an invalid program. It jumped. The
pinned v6.4 executable-validity check therefore **accepts a 1,024-byte truncated
image whose vector table is intact**, and the jump lands on `Reset_Handler` at
image offset 59,436 — 58,412 bytes beyond anything stored — which faults or
locks up immediately.

This has a consequence worth stating plainly, because it bounds what each
mechanism protects:

- the **bootloader** provides no protection against a truncated stored image;
- the **CRC attestation** detects corruption in an image that still boots, but
  it runs *inside* the application and so cannot detect damage severe enough to
  prevent booting; and
- **recovery**, not detection, is the mechanism that covers the second case.

Together they cover both failure classes. Neither covers the other, and neither
should be described as if it did.

**Unresolved.** The physical erase granularity for a sub-sector payload remains
undetermined. `dfu-util` reported "Erase … 1024 bytes", but that is progress
accounting against the transfer, not evidence of the flash sector actually
erased. Whether the bootloader performs any validity check at all, or simply
jumps unconditionally, is also not established — only that it accepted *this*
image. Neither question affected the gate, and neither is assumed either way.

Also recorded so no future reader misreads it: the phase-2 preflight printed
`crc32=0x19ae6cfc`. That is the host tool padding 1,024 bytes to its own
one-sector boundary. It is **not** a prediction of anything the device reports,
because the firmware's covered length is a build-time constant of 131,072 bytes.

### Phase 2 recovery and restoration

Tapping and releasing `RESET`, then holding `BOOT` during the pulse, returned
exactly one Daisy DFU target at path `3-1.1.4`, serial `SEED2-DFU-SERIAL` — after a
stored image that hard-failed to boot. **This is the gate.** Recovery does not
depend on the application, because the bootloader lives in internal flash and
runs first.

The accepted application was restored and re-proved on three boots — sessions
`7311114133930`, `7311586729669`, and `7312606654739` — each with three
consecutive `0x42f3c2ad` frames, and no DFU target after any of them. STM32 ROM
DFU was never required and was therefore not exercised in this gate; its
existing evidence stands unchanged.

### Machine 2 restoration and final board state

The guarded `machine2` class wrote the exact 83,516-byte alpha
`4c2fe60b…0d2`. The guard itself reported "Application storage integrity remains
pending under the active experiment", which is correct: the alpha compiles the
attestation out, so its restoration rests on enumeration identity and behaviour,
the same standard under which it was originally accepted. No CRC evidence exists
for it and none is claimed.

Seed 2 returned as `Variasynth M2 Alpha` at location `0x03114000`, serial
`SEED2-USB-SERIAL`, session `7315273031801`, `idVendor` `0xcafe`,
`idProduct` `0x401a`, with no DFU target. A four-Part panic was sent and the USB
diagnostic report was clean: 12 complete reports, 0 incomplete, 0 active voices,
0 render load, 0 voice steals, `backend_mismatch_reports=0`, and CC 99, 105,
106, 107, and 114 all zero at both start and end.

### Seed 1 remained untouched

Seed 1's USB session ID was `7257740701224` at the first observation of the run
and `7257740701224` at the last. An identical session ID across the whole gate
establishes that it was never reset, re-enumerated, or power-cycled. It was
never entered into DFU and never written; its only role was as the guarded
writer's read-only normal-mode witness.

### Raw artifacts

Under ignored `artifacts/recovery-gate/`.

| Artifact | SHA-256 |
| --- | --- |
| `boot-sram-corrupt-tail.bin` | `beea04ac12ea4b72bd72b4eb0381187cea80f730d903b491af38ac92ce4f2dee` |
| `boot-sram-truncated-1024.bin` | `4aad59216ef3acafc8ac62d3becf6d327d3a75f7d64c9f20403aba4dacc5d728` |
| `preflight-good.log` | `f8fbc8b7dad67830cf007fd40ce3029c7c91660008cab181e6ee37cab0ec10cc` |
| `refusal-wrong-hash.log` | `4670a987b9149048c0be21cef798a001472a6a546b9ecbe41eda57055974078e` |
| `preflight-phase1.log` | `9de2ea6f26eec210efad5e78e606ce8be95aa17811aab5d8fbd2451df1b243d5` |
| `write-phase1.log` | `16c7436dd0c0f01fa1e421bbdc958fbe59b44aa15e3a4cf7e972be9d5bae536b` |
| `phase1-boot1.log` | `926adf49b625add8382ea08d6c9cf4af7e69d08b81d5c1adb2622f832468964d` |
| `phase1-boot1-control.log` | `0ca5656df6829604cfacf229d57b681e4344891f156f771a08d2ba86822abeb1` |
| `restore-after-phase1.log` | `02c855752f91a6dd8e739e88f62b45113aa88f9e99186262505a860d9828ff74` |
| `restore-boot1.log` | `49beda98d6edf982b8a1957562baed00526d678d43af59807f5bb4715088653e` |
| `preflight-phase2.log` | `ad634a1a07fd47357b3e1009cc440a7d611ae5e9bafb2ce695521c18e4c9aa81` |
| `write-phase2.log` | `105fe14a7dfe1dbcca980f07c4ea2d436d7fc9bdb5b0372796f8875ea0ba4a78` |
| `phase2-attest-attempt.log` | `e7d2f8791e2f4a23388ac38dafa9a055f4b5c1a106abd019c23e993ccce043da` |
| `restore-after-phase2.log` | `02c855752f91a6dd8e739e88f62b45113aa88f9e99186262505a860d9828ff74` |
| `restore-machine2.log` | `9da80692298dfceb0056a7b98985d1eb479702389351383264fefc9faac74e49` |
| `machine2-restored-summary.log` | `07df32107ec3a6438ecd8dc1f6adaf61936fc0a3bd88ab4e66bc7d5cdef7ea7e` |
| `machine2-restored-diagnostic.log` | `2d3e9ec3662fb27902fb752adb586cd438380e346b67fdda9392a25a102c9eed` |

Per-boot probe logs repeat their hashes across boots — `phase1-boot2.log` and
`phase1-boot3.log` are identical to `phase1-boot1.log`, and the five
`0x42f3c2ad` restore logs are identical to each other. That is expected and is
itself the next finding.

### Instrument limitation observed

The attestation probe emits no boot or session identifier, so two runs against
different boots of the same image produce byte-identical output. The
distinctness of the boots in the tables above rests on the USB session IDs
observed between runs, not on the log contents. Stamping the resolved USB
session ID into the probe's output would make each per-boot artifact
self-identifying. That is the next smallest instrument change, and it is
recorded rather than performed here so this gate's tooling stays exactly as
predeclared.

## Gate disposition after the run

| Gate | Pass rule | Disposition |
| --- | --- | --- |
| Application reproducibility | Two clean links reproduce BIN, ELF, and normalized map | **Passed** |
| Fixture construction | Declared sizes, hashes, single-byte difference, deterministic regeneration | **Passed** |
| Predicted corrupted CRC | Host tool, `zlib`, and the guarded preflight agree on `0x35f4f23b` | **Passed** |
| Guard refusal on mismatched payload | Staged fixture declared under the accepted hash is refused before device contact | **Passed** |
| Phase 1 corruption detection | Three boots × three consecutive `0x35f4f23b` frames, control at `0x42f3c2ad` fails | **Passed** |
| Phase 1 restoration | Exact rebuild, guarded write, three boots × three `0x42f3c2ad` frames | **Passed** |
| Phase 2 invalid-image recovery | No normal enumeration, Daisy DFU re-entered, known-good application restored and re-proved | **Passed** |
| Machine 2 restoration | Exact guarded write, original identity, clean panic | **Passed** |
| Bootloader rejection of a truncated image | Bootloader detects and refuses to jump | **Failed** (it jumped; see inference) |
| Physical erase granularity for a sub-sector payload | Directly observed | **Inconclusive** |
| Update atomicity under power interruption | Partial erase, partial write, interrupted DFU state machine | **Not run** (out of scope) |
| Corrupted byte inside the application image | Separate predeclaration | **Not opened** |
| STM32 ROM DFU | Required as the deeper fallback | **Not exercised** (never needed) |

The "bootloader rejection" row is recorded as **Failed** deliberately. It was not
a predeclared pass condition — the gate was always on recovery, not on which
branch occurred — but it is a real negative result about the deployment path and
should not be softened into a note.

## Disposition

The invalid-update recovery gate **passes**. Corruption in a still-bootable
stored image is detected at exactly the predicted value across three boots, and
a stored image too damaged to boot is fully recoverable through the guarded path
without any unrecorded manual state.

This closes the last gate that D-019/D-022 were waiting on. `BOOT_SRAM` moves
from *selected placement candidate* to a layout with no outstanding blocking
gate.

Two limits travel with that result and must not be dropped. Update atomicity
under a real power interruption remains **Not run**, and representative
external-memory contention remains a reasoned deferral rather than a pass. The
newly measured bootloader behaviour also means a truncated or otherwise
non-booting image is caught only by its symptom, never by a check that runs
before the jump.

## Stop rules honoured

Every predicted value was frozen in the committed predeclaration before the
device was touched, and none was widened afterwards. No fixture was substituted
after an observation. The two phases ran in the predeclared safest-first order,
with the full restoration and three-boot re-proof completed between them rather
than deferred to the end. The canonical build directory was clean-rebuilt after
each fixture write, never left holding a fixture, and never restored by a bare
`make`. Seed 1 was never enumerated into DFU, written, reset, or otherwise
changed, and its unchanged USB session ID proves it.
