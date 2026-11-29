# Atomic four-Part Program assignment publication — 2026-07-31

**Status:** Host Program-assignment publication passed; complete Performance
model and firmware integration not run

## Question

Can the passed host routing prototype validate and publish all four typed
Program assignments as one bounded Performance boundary, with no partially
applied invalid snapshot, no mutation of sounding voices, deterministic
restore, and no change to any firmware artifact?

This is the minimum host evidence for section 7's atomic Performance state
step. It is not yet the charter's complete future Performance object: Part
mix levels, pans, mutes, sends, allocation options, effects, tempo, transport,
and Pattern assignment remain unimplemented and must not be implied by the
four-Program prototype.

## Identity and fixed controls

- Source parent: `e289a9c5d33cd70ba76699e70cdfde60eaac4fdd`
- Input state: passed typed seam and passed 16,832-byte four-Part/eight-slot
  routing prototype
- C++ boundary: portable C++14; Apple clang 21.0.0 host control
- Sample rate: 48 kHz
- Part count: four; slot count: eight
- Program selection: future notes only
- Direct USB control: 110,900 bytes, SHA-256
  `89dfd735b1df30bf0c52bf786e0e5316c1d95ced9054b3e47858fcc40bd8ff81`
- Direct analog control: 124,820 bytes, SHA-256
  `9940cc0a4e299ec62024ed0c303478f90e3f88de43ae30ca1e112ccef5c458bd`
- Standalone Machine 2 control: 83,516 bytes, SHA-256
  `4c2fe60b152086ddfb3630b2e2a6fc271835b82eb05cdff63e7e1a44e98cd0d2`
- Both Seeds remain normal under `HANDOFF.md`; no hardware action is needed

## Candidate

Add one fixed four-Program assignment snapshot and one explicit
`PublishPerformance` boundary to the host routing engine. The method first
validates every selected typed payload without changing engine state. Only
after all four pass does one fixed four-iteration copy publish the complete
assignment set, followed by one generation/counter update.

Publication does not touch active or pending voices, bend state, allocator
age, or renderer state. It affects only later note preparation. The existing
single-Part `SetProgram` remains a host setup/probe operation and is not a
substitute for whole-Performance publication.

The snapshot is intentionally a plain fixed-capacity value. No persistence
schema, metadata, dynamic allocation, graph traversal, cross-thread mailbox,
or firmware callback integration enters this slice.

## Fixtures

1. Publish four valid alternating Programs and require one generation and one
   publication count with byte-exact assignment copies.
2. Put an unknown tag, NaN, or infinity in each Part position in turn; require
   rejection before any Part changes, no generation advance, and one rejection
   count per failed whole snapshot.
3. Accept non-finite bytes only in an inactive typed payload, proving the tag
   boundary does not interpret it.
4. Start one PhaseFold voice per Part, publish alternating assignments, and
   require all sounding snapshots to remain unchanged while each next note
   uses the newly assigned tag.
5. Restore the same complete assignment snapshot into engines with different
   prior Program assignments; drive the same notes and renders and require
   exact output, voice state, and allocation diagnostics.
6. Interleave publication, bend, note-off, pending replacement, and panic;
   require bounded deterministic state and final zero.
7. Report snapshot and complete engine sizes. Predeclare ceilings of 512 bytes
   and 24,576 bytes respectively.

## Gates

| Gate | Pass rule | Initial disposition |
| --- | --- | --- |
| Whole validation | Every selected payload validates before the first assignment changes | **Passed** |
| One publication | Four assignments update in one explicit bounded method and generation advances once | **Passed** |
| Atomic rejection | Any invalid Part assignment preserves all four prior Programs byte for byte | **Passed** |
| Future-note policy | Sounding and pending voices remain unchanged; later starts select the new tag | **Passed** |
| Deterministic restore | Equal complete snapshots plus equal later events produce bit-identical state and audio despite different prior assignments | **Passed** |
| Render safety | Publication is outside `Render`; the existing fixed render body remains unchanged | **Passed** |
| Storage | Assignment snapshot <=512 bytes and complete engine <=24,576 bytes | **Passed** — 400 and 16,848 bytes |
| Firmware isolation | Direct USB, analog, and standalone Machine 2 artifacts retain exact size/hash controls | **Passed** |
| Verification | Release and ASan/UBSan suites, DSP probe, source audit, and `git diff --check` pass | **Passed** |
| Provenance | Only existing project-owned typed state and routing code is extended | **Passed** |

## Results

`PerformanceProgramAssignments` is a trivially copyable 400-byte value. The
host engine first validates all four selected typed payloads, then copies the
four assignments in one fixed loop and advances its publication count and
generation once. The complete engine is 16,848 bytes. The method is outside
`Render` and the existing render body did not change.

Twelve whole-snapshot failures cover an unknown tag, selected-payload NaN, and
selected-payload infinity in each of the four Part positions. Every rejection
preserves all four prior Programs byte for byte and leaves publication count
and generation unchanged. Non-finite bytes in an inactive typed payload remain
uninterpreted and are accepted, matching the Program tag contract.

Publishing while four PhaseFold voices sound leaves every slot snapshot
unchanged; the next note on each Part uses its newly assigned tag. Publication
during a mixed pending-replacement fixture likewise leaves all eight pending
and rendering snapshots unchanged. Two engines with different prior Program
assignments become bit-identical after the same complete publication and stay
exact through notes, a second publication, replacement, bend, note-off, panic,
288,000 rendered frames, and final zero.

Release and ASan/UBSan each pass all eight repository tests, and `dsp_probe`
completes. The direct USB image remains 110,900 bytes at `89dfd735…ff81`, the
analog image remains 124,820 bytes at `9940cc0a…58bd`, and standalone Machine
2 remains 83,516 bytes at `4c2fe60b…0d2`; its SRAM layout, exact ELF, and
normalized map identities also pass. `git diff --check` passes.

No device was enumerated, reset, flashed, driven, captured, or otherwise
changed. This accepts only the host atomic four-Program assignment boundary.
The future complete Performance still needs mixer/routing state, a real
single-writer handoff, persistence/versioning, and embedded evidence.

## Stop and pivot rules

Stop if an invalid snapshot changes any Part, publication mutates a sounding
or pending voice, the render body changes, restore depends on prior assignment
state, storage exceeds a ceiling, or any firmware identity changes. Do not add
the still-undefined mixer, effects, transport, persistence, or Machine-control
fields merely to make the prototype's type look complete.

No command in this experiment flashes, resets, enumerates, drives, or captures
a connected device.
