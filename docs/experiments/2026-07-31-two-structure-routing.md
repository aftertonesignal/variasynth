# Four-Part two-Structure host routing — 2026-07-31

**Status:** Host routing passed; production Engine and hardware integration
not run

## Question

Can the accepted four-Part/eight-slot fairness policy be extracted once and
composed with the passed typed PhaseFold/Modal Body voice seam on the host,
while preserving exact production PhaseFold allocation behavior and firmware
identity, rejecting invalid Program snapshots atomically, and routing each
Part's future notes to its selected Structure?

This is a host routing harness, not embedded Machine 2 integration. It does not
publish a full Performance transaction, map continuous controls across two
Structures, adopt the standalone Machine 2 allocator, close the boot-layout
decision, build a unified firmware image, or touch either Seed3.

## Identity and fixed controls

- Source parent: `e289a9c5d33cd70ba76699e70cdfde60eaac4fdd`
- Worktree control: the passed boot-layout, standalone modal alpha, and minimum
  two-Structure host seam documented in `HANDOFF.md`
- C++ boundary: portable C++14; Apple clang 21.0.0 host control
- Sample rate: 48 kHz
- Part count: four
- Slot count: eight
- Replacement boundary: 48 samples, unchanged from the passed seam
- Production allocation control: the exact seven-step policy currently in
  `Engine::SelectVoice`
- Pre-refactor direct USB firmware: 110,900 bytes, SHA-256
  `89dfd735b1df30bf0c52bf786e0e5316c1d95ced9054b3e47858fcc40bd8ff81`
- Pre-refactor direct analog firmware: 124,820 bytes, SHA-256
  `9940cc0a4e299ec62024ed0c303478f90e3f88de43ae30ca1e112ccef5c458bd`
- Standalone Machine 2 `BOOT_SRAM` control: 83,516 bytes, SHA-256
  `4c2fe60b152086ddfb3630b2e2a6fc271835b82eb05cdff63e7e1a44e98cd0d2`
- Both connected Seeds remain normal under the identities in `HANDOFF.md`; no
  enumeration, DFU, reset, flash, MIDI, capture, or listening run is needed

## Candidate change

Compose the passed typed voice seam with the production allocation policy,
four complete typed Program snapshots, and fixed host diagnostics. The final
accepted allocator extraction is the exact-body successor below; the original
templated candidate remains recorded as rejected evidence.

### Rejected template extraction and successor

The first implementation moved the policy into a header function templated on
slot and Part capacities, then made `Engine::SelectVoice` call it. All six host
tests passed, but the predeclared firmware stop gate failed:

- direct USB changed from 110,900 bytes and `89dfd735…ff81` to 110,764 bytes
  and SHA-256
  `a6aeb1dea47ac1204a7757feeaf26d5eb9a923cb8613ae067e92b3a1995f914d`;
- direct analog changed from 124,820 bytes and `9940cc0a…58bd` to 124,724 bytes
  and SHA-256
  `622249f26a1c9af17762a3703917eb231d83bba1306f29c3886b1c14a7d956ca`.

The smaller binaries support a compiler inlining/specialization explanation,
but no semantic or performance conclusion is accepted from size alone. The
template candidate is rejected because it changes the exact accepted
PhaseFold controls and would expand this host slice into new embedded evidence.
No device was changed.

Before another build, the successor is declared: keep the original
`Engine::SelectVoice` signature and exact statement body, move that body
verbatim into one statement-only `.inl` source, and include it inside both the
production and host-harness `SelectVoice` methods. Both methods deliberately
use the same member and capacity names so no macro, lambda, wrapper call, or
template enters the production method's preprocessed body. This unusual local
source-inclusion pattern is acceptable only if it restores both exact firmware
hashes, leaves one policy body, and passes the same source and sanitizer audit.
Failure again stops the routing slice.

The host routing harness owns:

- four complete typed `Program` snapshots and pitch-bend states;
- eight passed `TwoStructureVoice` slots;
- the shared accepted allocator policy;
- one prepared start built before slot mutation;
- fixed diagnostics and voice snapshots; and
- a bounded stereo sum used only for finite/deterministic host evidence.

`SetProgram` validates the selected tag and every selected payload field for
finiteness before copying a complete snapshot. Out-of-range finite fields may
still be clamped by the concrete preparation boundary; NaN, infinity, unknown
tags, and invalid Part indices are rejected without changing the prior Program.
Changing a Program affects future notes only.

Pitch bend updates active or pending PhaseFold state and affects future Modal
Body strikes only. PhaseFold note-off retains its release behavior; modal note-
off retains its natural tail. Part all-notes-off releases PhaseFold voices and
stops Modal Body tails immediately, matching each concrete alpha's existing
contract without changing another Part.

## Fixtures

1. Run every existing production Engine test after allocator extraction.
2. Drive identical all-PhaseFold event sequences through production `Engine`
   and the host harness; require identical selected slot indices, Part/note/age,
   gated/releasing state, active counts, and compatible/incompatible counts.
3. Reproduce the busy-Part self-payment and underrepresented-Part donor
   fixtures exactly.
4. Assign alternating PhaseFold and Modal Body Programs to four Parts, start
   two notes per Part, and require two correctly tagged slots per Part.
5. Change a sounding PhaseFold Part to Modal Body and require its existing
   voices to remain PhaseFold until a new note selects one slot for an
   incompatible zero-boundary transition.
6. Reject invalid Part indices, unknown tags, NaN, and infinity while retaining
   the prior Program byte for byte.
7. Exercise repeated PhaseFold note-off, modal natural tails, Part all-notes-
   off, pitch bend, pending replacement, and final zero.
8. Run a deterministic mixed-Structure event/render sequence and legal corners;
   require finite, bit-identical repeated output.
9. Report the complete host harness size with a predeclared ceiling of 24,576
   bytes, including its resident sine table, Programs, slots, mixer, and
   diagnostics.

## Gates

| Gate | Pass rule | Initial disposition |
| --- | --- | --- |
| Single policy | One allocator source is used by production Engine and host harness; no duplicated fairness implementation | **Passed** — one statement body, two includes |
| Production parity | Existing Engine tests and explicit all-PhaseFold slot snapshots remain identical | **Passed** |
| Firmware identity | Direct USB and analog BIN sizes and SHA-256 remain exactly equal to the pre-refactor controls | **Passed** |
| Machine 2 isolation | Standalone Machine 2 BIN and layout identity remain exact | **Passed** |
| Typed routing | Each Part's future notes use its validated Program tag and no inactive payload is interpreted | **Passed** |
| Atomic rejection | Invalid Part, tag, NaN, or infinity leaves the complete prior Program unchanged | **Passed** |
| Allocation | Busy Part self-payment, donor growth, last-voice protection, eight-slot bound, and deterministic age selection pass | **Passed** |
| Lifecycle | PhaseFold release, modal tails, Part all-notes-off, pitch bend, pending transition, and final zero match the declared contracts | **Passed** |
| Render safety | Fixed loops only; no allocation, I/O, lock, exception, graph traversal, coefficient preparation, or dual-Structure replacement render in `Render` | **Passed by source audit and sanitizer** |
| Numeric | Mixed sequence and legal corners remain finite and deterministic | **Passed** |
| Storage | Complete host harness is at most 24,576 bytes | **Passed** — 16,832 bytes |
| Verification | Release and ASan/UBSan suites, `dsp_probe`, firmware builds, allocator source audit, and `git diff --check` pass | **Passed** |
| Provenance | Only existing project-owned allocator and typed Structure code is composed; no external source or presentation is added | **Passed** |

## Results

The exact-body allocator successor restored both production controls after the
rejected template candidate. The direct USB image remains 110,900 bytes at
SHA-256 `89dfd735b1df30bf0c52bf786e0e5316c1d95ced9054b3e47858fcc40bd8ff81`,
and the analog image remains 124,820 bytes at SHA-256
`9940cc0a4e299ec62024ed0c303478f90e3f88de43ae30ca1e112ccef5c458bd`.
The allocator exists as one statement-only source body included by the
unchanged production method and the host prototype method. Explicit all-
PhaseFold snapshots and counters match production after every allocation,
note-off, release-tail reuse, and Part panic event.

The host harness owns four Programs, four bend states, eight resident typed
voices, one sine table, stereo DC blockers, and fixed diagnostics. Its complete
object is 16,832 bytes. Program publication validates only the selected typed
payload and copies it only after the full validation succeeds. Unknown tags,
invalid Parts, selected-payload NaN, and selected-payload infinity retain the
previous Program byte for byte. A finite inactive payload is deliberately not
interpreted.

Alternating Programs route two notes per Part to the selected Structure.
Changing a sounding Part's Program does not mutate its active voices; the next
note alone enters the declared incompatible transition. PhaseFold bend updates
active and pending PhaseFold state. Modal bend affects future strikes only.
Repeated PhaseFold note-off, modal natural tails, immediate modal Part panic,
pending cross-Part panic, donor protection, deterministic mixed rendering,
finite out-of-range clamps, and final zero all pass.

Release and ASan/UBSan each pass all seven repository tests, and the existing
`dsp_probe` completes. Source audit finds no allocation, I/O, lock, exception,
logging, graph traversal, or coefficient preparation in the new render path.
The standalone Machine 2 `BOOT_SRAM` layout verifier passes and reproduces the
accepted 83,516-byte BIN SHA-256
`4c2fe60b152086ddfb3630b2e2a6fc271835b82eb05cdff63e7e1a44e98cd0d2`,
ELF `08016add…5e0`, and normalized map `e8a5e53a…3a0`.

No device was enumerated, reset, flashed, driven, captured, or otherwise
changed. This accepts the host four-Part/eight-slot routing composition. It
does not accept an embedded mixed-Structure Engine, a full Performance
transaction, Machine-specific continuous control maps, or the boot-layout
decision required by D-022.

## Stop and pivot rules

Stop if allocator extraction changes either PhaseFold firmware hash, any
production slot decision, callback-adjacent semantics, or accepted test. Do
not waive an unexplained binary change because host results sound plausible.

Reject the harness if it duplicates the fairness algorithm, mutates an active
voice on Program selection, accepts non-finite state, prepares modal
coefficients inside `Render`, exceeds eight slots or the storage ceiling,
renders two Structures concurrently during replacement, or weakens the passed
per-slot seam.

If allocator extraction alone changes code generation, compare exact map and
disassembly before deciding whether to retain it. If semantic parity passes but
the 24,576-byte resident harness ceiling fails, preserve the contracts and
predeclare a storage comparison; do not reduce the slot count or enter
firmware.

## Planned verification

```sh
make test
build/host/dsp_probe
cmake -S . -B build/host-sanitize \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"
cmake --build build/host-sanitize --parallel
ASAN_OPTIONS=detect_leaks=0 \
  ctest --test-dir build/host-sanitize --output-on-failure
make firmware
make firmware-analog
make firmware-machine2-boot-sram
git diff --check
```

No command in this experiment flashes, resets, or otherwise changes a device.
