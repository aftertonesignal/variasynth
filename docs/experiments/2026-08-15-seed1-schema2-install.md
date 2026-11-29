# Seed 1 Performance-schema-2 installation

**Date:** 2026-08-15
**Status:** installation and schema gates passed; preset-workflow gate failed;
host correction built, live retest pending

## Question

Does the current analog `BOOT_SRAM` product image install on Seed 1, attest as
the exact QSPI-stored image, expose Performance schema 2 to the rebuilt
Standalone, accept the host-verified Counterform Performance once, and remain
usable through the newly installed VST3 in a four-Part Bitwig session?

## Entry and independent variable

- **Entry device:** Seed 1 normal as `Variasynth Analog`, protected serial
  `SEED1-USB-SERIAL`, running the accepted schema-1 analog image.
- **Identity guard:** Seed 2 was absent. The writer's explicit single-Seed mode
  bound Daisy DFU path `3-1.1.3`, Daisy serial `SEED1-DFU-SERIAL`, IOKit location
  `0x03113000`, and prior normal serial `SEED1-USB-SERIAL`, while still
  requiring exactly one physical QSPI DFU target.
- **Independent variable:** replace only Seed 1's QSPI-stored application with
  the current schema-2 analog `BOOT_SRAM` product image. The pinned Daisy
  bootloader in internal flash is not rewritten.
- **Storage/execution:** application stored from QSPI `0x90040000`, copied to
  SRAM and executed there.
- **Recovery:** immutable STM32 ROM DFU can reinstall the pinned Daisy
  bootloader; Daisy DFU can then restore the previously accepted application.
- **Bus:** Bitwig and the Standalone remain closed until installation and
  attestation finish.

Source commit, image size, BIN/ELF/map hashes, padded attestation CRC, Daisy-DFU
path/serial, and final device revision/fingerprint will be filled from the
actual run rather than inferred before the build.

## Ordered gates

1. Release host suite, analog `BOOT_SRAM`, USB `BOOT_SRAM`, layout verification,
   exact bundle packaging, and fake-device boot-pipeline refusal suite pass.
2. Exactly one Seed 1 Daisy-DFU target exposes the QSPI alternate containing
   `0x90040000`, and the declared single-Seed identity tuple matches exactly.
3. The guarded writer consumes only the content-addressed bundle and writes
   only the declared QSPI application origin. QSPI upload is not called
   readback verification.
4. After reset, Seed 1 re-enumerates as the exact analog product and emits
   three matching cold-start CRC attestations for the built image.
5. The read-only state probe and rebuilt Standalone reach Ready with
   Performance schema 2 and zero rejected transfers.
6. Counterform is loaded into the editor and accepted once as a complete
   Performance transaction; the returned revision and fingerprint reconcile.
7. The installed VST3 is discovered by Bitwig and four fixed controller tracks
   address Parts 1--4 without raw live-channel changes.
8. Owner listening distinguishes the alternate Programs, with no clipping,
   discontinuity, stuck note, or obviously unusable level.

Any identity, layout, bundle, witness, DFU-target, write, attestation, protocol,
or audible failure stops the sequence before the next mutation. A matching CRC
proves installed bytes, not musical behavior.

## Gate disposition

| Gate | Result |
|---|---|
| Host/build/layout | Passed |
| Bundle and fake-device pipeline | Passed, including single-Seed refusal paths |
| Daisy-DFU identity | Passed through exact single-Seed continuity guard |
| Guarded QSPI application write | Passed once at `0x90040000` |
| Cold-start CRC attestation | Passed, 3/3 at `0x9a84a86b` |
| Schema-2 protocol Ready | Passed; revision 1, fingerprint `0x77c2ade6`, zero rejected |
| Counterform acknowledgement | Not run; preset workflow stopped on controller defects |
| Bitwig discovery and four-Part listening | Not run |

## Installation evidence

The accepted application is the analog product `BOOT_SRAM` image stored in
QSPI and executed from SRAM. Its exact identities are:

- source/guard commit: `2b30876229476c57368e7a29827c3b423bb30fe1`;
- BIN: 179,668 bytes,
  `a1f38f70d67e17613e790be459b3b58cf5245327c10454f57c36c12397fb9c82`;
- ELF: `68e23b6c71e411fffc1594f248f668aff75d0933e1c96debd465d54afbaeb7b8`;
- normalized map:
  `8bce404c7d87efe015f74819af1fd23eaeb14bb611674cf364bcb950a5f81cbf`;
- padded attestation length: 196,608 bytes; and
- CRC-32: `0x9a84a86b`.

The layout verifier placed the vector at `0x24000000`, text at `0x24000298`,
and entry at `0x2401ce7d`, with zero application load in internal flash. The
fake-device pipeline passed bundle integrity, ELF/BIN reproduction, exact
targeting, the existing protected-witness mode, the new single-Seed mode, and
all declared refusal paths. Live preflight then passed before the one QSPI
write. After reset, Seed 1 returned at the same protected normal identity and
all three CRC frames matched.

## Preset-workflow failure and bounded correction

The owner assigned Part 1 to MIDI channel 13, then loaded a Part Patch and
pressed Apply. Part 1 returned to channel 1. Source inspection found an exact
cause in `LoadSelectedLibraryEntry`: Patch loading restored the last
authoritative Performance whenever any Performance-level proposal was pending,
then replaced the selected Program. The restore discarded the pending MIDI map.

The corrected host implementation preserves the complete working Performance
when loading a Patch and replaces only the selected Part's Program. A focused
regression assigns channel 13, selects and loads a different Patch, then reads
the stored working Performance and requires channel 13 to remain exact. It
passes with the complete controller suite at 4/4. The same slice moves one
general-purpose `APPLY` action into the multifunction display and replaces the
musician-facing `DRAFT` terminology with `LOAD PATCH` and
`LOAD PERFORMANCE`. Performance rows explicitly state `4 PARTS + MIDI` because
loading one intentionally replaces both.

The corrected signed VST3 executable is
`b515e63519a2691ac6c299af7a74e254098b7ee46e32d8b1738153cd96f83227`
and was installed while Bitwig was closed. The corrected signed Standalone
executable is
`fc5b88bd568fb278434a1dab64b9cfe1cf1118d6803f685d160394c789d94dda`.
Neither application was relaunched, no corrected Apply was attempted, and Seed
1's final live Patch/channel state was not queried after the owner stopped.
