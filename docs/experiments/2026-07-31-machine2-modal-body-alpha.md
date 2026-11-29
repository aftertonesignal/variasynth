# Machine 2 modal-body alpha — 2026-07-31

**Status:** Seed 2 hardware and listener alpha passed; strict USB lifecycle-
counter gate open

## Question

Can a fixed eight-mode, exciter-to-resonator voice produce a musically distinct
Machine 2 alpha while remaining finite, strictly dissipative when unforced,
spectrally predictable, fixed-cost, independently developed, and small enough
to justify a separately identified Seed 2 hardware image?

This is an isolated Structure experiment. It does not integrate Machine 2
into the accepted four-Part PhaseFold engine, close the production D-019 boot-
layout decision, adopt a shipping Machine name or surface, or claim that a
single-voice alpha has passed the common eight-slot hardware budget.

## Authority and identity at predeclaration

- Source parent: `e289a9c5d33cd70ba76699e70cdfde60eaac4fdd`
- Branch: `main`, tracking `origin/main`
- Worktree: contains the already predeclared boot-layout checkpoint changes;
  no Machine 2 DSP, test, tool, or firmware source exists at predeclaration
- libDaisy: tag `v8.1.0`, commit
  `9498417add4a4c76bc10737d5e9f43750a4da639`
- TinyUSB: tag `0.21.0`, commit
  `dae3f9a366bfcddbf9dcf1b48d7500286a849539`
- Host language boundary: portable C++14
- Reference sample rate: 48 kHz
- Future experimental firmware clock: 480 MHz development profile only
- Accepted control board: Seed 1, normal on read-back-verified analog image
  `8a52f10eacf41e2fc1d65f74a248c5968b7f138f707a1b9981732564599e7ad9`;
  it is excluded from this experiment
- Experiment board: loose USB-only Seed 2, currently normal on the operational
  BOOT_SRAM PhaseFold image
  `381c555ea73995627ed8e2fee483f3bfe74b8e0d47742e043500e423bb9092e6`
- Deployment boundary: Seed 2's image is stored in QSPI at `0x90040000` and
  copied to SRAM for execution; storage byte integrity and the full placement
  comparison remain open

## Mathematical and musical thesis

The alpha models an abstract struck body as a finite superposition of eight
damped modes. It should cover short wooden or ceramic knocks, pitched metallic
tails, hollow low bodies, and long inharmonic resonances without samples or a
subtractive oscillator/filter chain.

The fixed modal indices are:

```text
(1,1) (2,1) (1,2) (2,2) (3,1) (1,3) (3,2) (2,3)
```

For aspect ratio `a`, rigidity control `b`, and integer pair `(m,n)`, define

```text
q(m,n) = (m / a)^2 + n^2
w(m,n) = sqrt(q(m,n) + b * q(m,n)^2)
ratio(m,n) = w(m,n) / w(1,1)
```

The played note sets the `(1,1)` frequency. Modes above 0.45 times the sample
rate are disabled at coefficient preparation, but the render loop still visits
all eight fixed slots. Each enabled mode is a real two-state rotation with
complex poles `r * exp(+-j theta)`:

```text
x' = r * (cos(theta) * x - sin(theta) * y) + input
y' = r * (sin(theta) * x + cos(theta) * y)
```

`theta` is the modal radian frequency per sample. The radius is derived from a
bounded T60 decay and is always strictly below one. In the absence of input,
each mode's squared state magnitude therefore falls by exactly `r^2` per
sample, apart from floating-point rounding.

Excitation is a deterministic impulse/noise blend under the compact polynomial
window `16 t^2 (1-t)^2`, with a declared finite duration. Modal input and output
weights are independently derived from rectangular sine mode shapes at a
moving contact point and a fixed observation point. The reference uses no
recorded response, extracted mode table, sample, or competitor preset.

## Provisional alpha surface and domains

Names are descriptive research labels, not adopted product controls.

| Control | Domain | Role |
| --- | ---: | --- |
| MIDI note | 24–96 in the primary test grid | fundamental frequency |
| velocity | 1–127 | bounded strike energy |
| `aspect` | 0.65–1.85 | rectangular modal spacing |
| `rigidity` | 0–0.12 | progressively stretches upper modes |
| `decay_seconds` | 0.08–6.0 | fundamental amplitude T60 |
| `damping_tilt` | 0–1 | shortens high-mode T60 |
| `contact_position` | 0.05–0.95 | changes modal excitation weights |
| `contact_seconds` | 0.00025–0.012 | impulse-to-soft-contact duration |
| `noise_mix` | 0–1 | deterministic impulse/noise excitation blend |
| `level` | 0–1 | output gain |
| `pan` | -1–1 | equal-power stereo position |

Continuous retuning of active modes is excluded from the first reference.
Parameters are prepared before note start. A fresh strike resets the isolated
reference voice. Later same-Part retarget, release, steal, and incompatible
Structure-change behavior remain integration questions and may not be inferred
from this alpha.

## Provenance boundary

The source register in `docs/provenance.md` records the limited consultation
of Julius O. Smith III's public modal-representation text and the DAFx-23
rectangular resonator paper by Ducceschi, Bilbao, and Webb. Their mathematical
and functional ideas inform this independent derivation. No source code,
measured response, mode table, plugin design, preset, sample, parameter layout,
diagram, or prose is imported. Nonlinear coupling is deliberately deferred.

## Controlled sequence

1. Write a double-precision host-only reference with fixed arrays and no heap
   work in its sample loop.
2. Render a deterministic demonstration and machine-readable metrics.
3. Sweep declared parameter corners and MIDI notes for finite state, bounded
   output, sub-unit pole radii, modal-frequency bounds, and post-contact energy
   decay.
4. Compare measured spectral peaks with the prepared modal frequencies.
5. Implement a separate float, firmware-shaped candidate only if the reference
   passes, then compare its waveform and state envelope with the double model.
6. Benchmark one, four, and eight candidate voices against the PhaseFold host
   control without treating host timing as Cortex acceptance.
7. Build a separately named USB-audio/MIDI BOOT_SRAM image only after the host
   gate passes and the exact image, device path, rollback, and capture fixture
   are added to this record.
8. Program Seed 2 only through the guarded QSPI application path. Seed 1 remains
   normal and untouched.

## Evidence and artifacts

The host tool will write only ignored files under `artifacts/`. Record hashes
after generation.

- deterministic stereo demonstration WAV:
  `artifacts/machine2-modal-body-reference.wav`, SHA-256
  `e81deea7f0333d1e4882676db5e5eb4c388be9e66ec5cdb66d44489f365a267f`
- machine-readable reference metrics:
  `artifacts/machine2-modal-body-reference-metrics.csv`, SHA-256
  `4adc7c36703020aebd50fcadfcec7c96ddabe15404dfa4db5262f3c5adb2ac26`
- parameter-corner sweep: 1,536 cases and 1,238,016 rendered samples passed;
  maximum mode-state magnitude 2.261587, maximum absolute stereo sample
  0.352985, and maximum post-contact double-state energy growth zero
- spectral check: all eight modes passed; maximum error 0.456146 of one
  65,536-point FFT bin
- deterministic repeat: WAV and metrics hashes reproduced exactly
- float/reference comparison: the initial one-second fixture failed at
  `4.40012392530e-4` normalized RMS versus the predeclared `2e-4` ceiling;
  exact float-quantized inputs did not change the disposition, and a bounded
  FMA trial reached `4.41100647068e-4` and was reverted
- successor float/reference comparison: all 1,536 float corner cases passed;
  maximum 250 ms normalized RMS error `1.47364976108e-4`, maximum pole-angle
  error `1.24866892428e-4` of one 65,536-point FFT bin, maximum pole-radius
  error `5.38933739858e-8`, maximum float state magnitude 2.261591, and
  maximum absolute float output 0.352986
- host one/four/eight-voice benchmark: two steady repetitions measured
  8.093--8.098, 19.919--19.964, and 39.636--39.749 ns/frame medians. The
  same-session PhaseFold control measured 22.806, 75.504, and 147.065
  ns/frame at one, four, and eight voices; host timing is screening evidence,
  not Cortex acceptance
- release suite: all five tests passed, including the Machine 2 reference and
  isolated experimental-engine lifecycle tests
- ASan/UBSan suite: all five tests passed
- firmware BIN: 83,516 bytes, SHA-256
  `4c2fe60b152086ddfb3630b2e2a6fc271835b82eb05cdff63e7e1a44e98cd0d2`
- firmware ELF: SHA-256
  `08016add16d049f616a0321205ed26761c7b9ab7ed0f9c3ea92a7868b218a5e0`
- firmware normalized map: SHA-256
  `e8a5e53a19309630754764459793a67e39cd07555e17a697d842ae1d289aa3a0`
  after removing only volatile GNU LTO temporary paths; the originally
  recorded raw map hash `bffa2a45…36a` is a historical run observation
- Seed 2 normal enumeration: `Variasynth M2 Alpha`, PID `cafe:401a`, USB
  serial `SEED2-USB-SERIAL`, bus location `0x03114000`, session ID
  `6216225905777`, with `M2 Alpha Stereo` and `Variasynth M2 Alpha` MIDI
- first direct capture: `artifacts/machine2-hardware-smoke-4c2fe60b.wav`,
  SHA-256
  `08199d3215b455015713ac70bf09e28eff88e082912c69e03eb81df8109bc596`,
  and callback log SHA-256
  `dfdcee15e11586af9ba1e76bdc980a26c3cef712a1b093d6503cb09d219ba2af`
- steady eight-slot direct capture:
  `artifacts/machine2-steady-8voice-4c2fe60b.wav`, SHA-256
  `b418db6e7b26c24cb05e7cf10dead14a22a3e8a836f8ecaae1775c6100d3512b`,
  and callback log SHA-256
  `20f3cfbb4441586445657449534351ae7969668ee54699588b1f2e75d8fb8d79`
- filtered steady-run MIDI diagnostics:
  `artifacts/machine2-steady-diagnostics-4c2fe60b.log`, SHA-256
  `66b23fb033e5250fb8e33bbdf81421011ba7a5db1a3fe204843c9bc136f54df2`

## Gates

| Gate | Pass rule | Initial disposition |
| --- | --- | --- |
| Thesis | Audible role and architectural contrast with PhaseFold are explicit | **Predeclared** |
| Provenance | Public sources, limited influence, license/status, and excluded material recorded before code | **Predeclared** |
| Fixed capacity | Exactly eight mode states; no allocation, I/O, lock, or unbounded loop in sample processing | **Passed for double and float candidates** |
| Coefficients | Every enabled frequency is in `(0, 0.45 fs]`; every radius is finite and in `(0,1)` | **Passed for double and float candidates** |
| Finite extremes | Declared grid produces only finite state/output, no state magnitude above 16, and no absolute raw output above 4 | **Passed:** double maxima 2.261587 and 0.352985; float maxima 2.261591 and 0.352986 |
| Dissipation | After finite excitation, total modal energy is non-increasing within `1e-10` relative double-precision tolerance | **Passed:** zero observed growth |
| Spectral identity | Each enabled mode below 12 kHz has a local spectral maximum within one 65,536-point FFT bin of its prepared frequency | **Passed:** 0.456146-bin maximum error |
| Determinism | Two identical renders have the same SHA-256 | **Passed:** WAV and metrics both reproduced exactly |
| Initial float agreement | One-second normalized RMS error is at most `2e-4` for four named fixtures | **Failed:** `4.40012392530e-4`; expected bounded phase accumulation is the leading inference, not a stability result |
| Successor float agreement | Over the first 250 ms, normalized RMS error is at most `2e-4`; for every enabled prepared mode, float pole angle differs from the requested modal frequency by at most one 65,536-point FFT bin and pole radius differs from the prepared T60 radius by at most `2e-7` | **Passed:** `1.47364976108e-4` RMS, `1.24866892428e-4` bin angle error, `5.38933739858e-8` radius error |
| Host cost | One/four/eight voices complete with fixed work and recorded median/peak timing; no acceptance threshold is inferred from host timing | **Passed as a screen:** steady eight-voice medians 39.636--39.749 ns/frame |
| Firmware static safety | Release and ASan/UBSan tests, firmware build, layout verifier, map, size, and render-path review pass | **Passed** |
| Hardware alpha | Exact Seed 2 image boots, enumerates, produces captured audio, responds to MIDI, returns to silence, and stays within the named diagnostic gate | **Synthesis and listener portions passed; strict transport gate remains open:** boot, identity, MIDI, audio, eight slots, 19% peak render, final zero voices, all deadline/fault counters, and listener quality passed. `CC 99` recorded two priming and two endpoint-close zero completions, so the literal lifecycle-wide zero rule did not pass. |

## Stop and pivot rules

Stop before firmware on any non-finite coefficient or sample, radius at or
above one, post-excitation energy increase beyond tolerance, unexplained
spectral peak, output/state bound violation, nondeterminism, unbounded sample
work, host sanitizer failure, or material loss of the intended resonant-body
identity. Reduce modal count or excitation complexity only through a recorded
comparison; do not hide a failed common budget behind the spare board.

Stop before hardware on ambiguous DFU identity, loss of Seed 1's normal-mode
witness, wrong bootloader alternate or address, image/hash mismatch, failure
to return deliberately to the Daisy bootloader, or inability to preserve ROM
DFU recovery. Do not use `flash-internal` on Seed 2 while the Daisy bootloader
occupies internal flash.

## First float-port disposition and successor

The first firmware-shaped float port kept eight fixed mode states and moved
all trigonometric, exponential, range, and modal-weight preparation outside
its sample loop. Its initial one-second exact-waveform comparison failed the
declared `2e-4` threshold, even after both paths received the same float-
quantized control inputs. The `4.40012392530e-4` normalized error is small and
finite but remains a literal gate failure. A trial using fused multiply-adds
did not improve it and is not retained.

Exact long-horizon sample identity is sensitive to the unavoidable rounding
of a float pole angle: a minute angle difference accumulates as phase while
the pole can remain correctly tuned, damped, bounded, and musically
equivalent. The successor therefore keeps the original `2e-4` ceiling over a
named 250 ms onset/body interval and separately measures the actual float pole
angle and radius against the requested frequency and T60. This successor was
declared before rerunning with the shorter interval. It does not erase the
failed one-second result or relax any finite, stability, spectral, cost, or
hardware gate.

## Experimental USB BOOT_SRAM image predeclaration

The host reference and successor float gate now justify a separately
identified hardware alpha on Seed 2. Before adding its firmware target, the
candidate is declared as follows:

- build target: `firmware-machine2-boot-sram`, in a new non-overlapping build
  directory;
- application storage: QSPI from `0x90040000` through the existing guarded
  Daisy-bootloader path;
- instruction execution: SRAM from `0x24000000` after the bootloader copy;
- backend: class-compliant stereo USB audio plus USB MIDI, 48 kHz, 48-frame
  render packets;
- clock: the existing 480 MHz performance-development profile, not a
  production clock claim;
- USB identity: prototype VID:PID `cafe:401a`, product `Variasynth M2 Alpha`,
  audio function `M2 Alpha Stereo`, MIDI function `M2 Alpha MIDI`, with the
  Seed's existing unique-ID-derived serial;
- synthesis boundary: one isolated eight-slot modal-body pool; it does not
  contain PhaseFold, `StructureId`, typed Programs, a shared two-Structure
  allocator, or an adopted catalog surface;
- allocation: first inactive slot, otherwise oldest slot; this experimental
  policy is not a proposed replacement for the accepted fair four-Part
  allocator;
- note lifecycle: note-on strikes one body, note-off leaves its natural tail,
  pitch bend affects later strikes only, and CC 123 immediately silences that
  Part;
- parameter publication: MIDI controls change the addressed Part's next-
  strike parameters only; active modal coefficients never mutate;
- controls: CC 1 aspect, CC 7 level, CC 10 pan, CC 16 rigidity, CC 17 decay,
  CC 18 damping tilt, CC 19 contact position, CC 20 contact duration, CC 21
  noise mix, and CC 123 panic;
- render boundary: fixed eight-mode float rotations per active slot, no
  allocation, I/O, locks, USB calls, coefficient preparation, transcendental
  functions, or unbounded loops in sample processing;
- programming class: the guard must name the Machine 2 build explicitly and
  continue to bind Seed 2's exact Daisy-DFU path/serial, Seed 1's normal USB
  serial witness, the QSPI origin, layout verifier, and exact application
  hash;
- rollback: deliberate Daisy-bootloader DFU remains the immediate update path;
  immutable ROM DFU and the recorded direct-internal recovery image remain the
  last-resort recovery path.

The host build must pass release, ASan/UBSan, the float/reference successor,
full float corners, deterministic artifacts, and one/four/eight cost before
this target is built. The firmware then must pass the BOOT_SRAM layout
verifier, map/size inspection, and Cortex render-path inspection. No hardware
write is authorized until the resulting BIN and ELF hashes and exact Seed 2
DFU identity are appended here.

## Host and static firmware disposition

The successor float fixture passed without erasing the failed one-second
identity result. Across all 1,536 float corner cases, the largest 250 ms
normalized RMS error is `1.47364976108e-4`, the largest recovered pole-angle
error is `1.24866892428e-4` of one FFT bin, and the largest pole-radius error
is `5.38933739858e-8`. Maximum float state and output remain far inside the
declared bounds. Two complete artifact generations are byte-identical at the
WAV and metrics hashes recorded above.

The isolated experimental engine passes release and sanitizer lifecycle
tests for four Parts, eight first-inactive slots, ninth-note oldest-slot
replacement, natural note-off tails, next-strike-only controls, per-Part
panic, finite rendering, and return to zero voices. These tests do not adopt
that allocator or lifecycle as the shared two-Structure product seam.

The exact reproducible `BOOT_SRAM` image uses 83,516 of 491,520 application
bytes. Its vector and text begin at `0x24000000` and `0x24000298`; initialized
data and BSS begin at `0x20000000` and `0x2000103c`; the entry point is
`0x2400c961`; and no application load segment occupies internal flash. The
linked USB identity contains prototype PID `0x401a` and the declared Machine 2
product, audio, and MIDI strings.

The Cortex disassembly inlines the engine and modal sample work into the
fixed USB audio service. The eight-mode recurrence is fully unrolled and has
no call, transcendental, or division. The complete service body retains only
three bounded `memcpy` calls near the USB-queue tail and four divisions in the
existing stereo output-limiter paths. Source bounds remain 48 frames per
packet, at most eight slots, and exactly eight modes per active slot.

The programming path requires an explicit `machine2` application class. It
rejects Machine 2 under `BOOT_QSPI` before inspecting any target and rejects a
wrong payload hash before USB enumeration or write. The live preflight and
write passed under the exact identity below.

The exact hardware preflight is bound to:

- payload SHA-256
  `4c2fe60b152086ddfb3630b2e2a6fc271835b82eb05cdff63e7e1a44e98cd0d2`;
- Seed 2 Daisy-bootloader DFU path `3-1.1.4` and serial `SEED2-DFU-SERIAL`;
- Seed 1 normal-mode witness serial `SEED1-USB-SERIAL`;
- QSPI storage origin `0x90040000`; and
- `BOOT_SRAM` execution origin `0x24000000`.

The guarded command was first run with `VARIASYNTH_DFU_PREFLIGHT_ONLY=YES`.
Only the exact one-device/one-target result, with Seed 1 still present in
normal mode, permitted removing that environment gate and programming Seed 2.
DaisyBootloader v6.4's invalid QSPI upload path still means the application
cannot be described as byte-readback-verified; the hardware result remains
operational evidence under the open storage-integrity limitation.

## Seed 2 hardware result

The guarded preflight matched exactly one Daisy-bootloader QSPI target at path
`3-1.1.4`, serial `SEED2-DFU-SERIAL`, while Seed 1 remained present under normal
serial `SEED1-USB-SERIAL`. The guarded write then erased and downloaded
the exact 83,516-byte payload at QSPI `0x90040000`. DaisyBootloader v6.4's
known-invalid QSPI upload path still prevents byte-for-byte storage readback,
so this is an operationally identified image rather than a read-back-verified
one.

After a plain reset, Seed 2 enumerated at its unchanged bus location as
`Variasynth M2 Alpha`, PID `cafe:401a`, USB serial
`SEED2-USB-SERIAL`, session ID `6216225905777`. CoreAudio exposed two
48 kHz input channels as `M2 Alpha Stereo`; CoreMIDI exposed the distinct
`Variasynth M2 Alpha` destination. Seed 1 remained normal as `Variasynth
Analog` at `0x03113000` and was not reset or programmed.

The first 35.072-second direct capture exercised one, four, and eight held
voices. All 3,288 callbacks contained 512 frames; there were no sample-time
gaps, null callbacks, or capture overflows. Maximum within-callback stereo
deltas were `0.007662 / 0.007836`; maximum callback-boundary deltas were
`0.003561 / 0.003617`, with no boundary above `0.02`. The WAV contains no
NaN, infinity, or denormal and peaks at -18.225 dBFS.

A controlled 25.045-second repeat retained one CoreAudio client and captured
an eight-slot strike plus natural tails. All 2,348 callbacks again contained
512 frames, with zero sample-time gaps, null callbacks, or capture overflows;
no callback boundary exceeded `0.02`. Diagnostics observed eight active slots,
then a deterministic decay through six, four, three, two, and zero. Peak
`CC 103` was 19%, leaving 81% measured render headroom. `CC 104`, `CC 105`,
`CC 106`, `CC 107`, and `CC 114` remained zero. The capture begins with
14.494 seconds below -90 dBFS and ends with 4.874 seconds below -90 dBFS.

The strict USB lifecycle-wide counter rule did not pass. `CC 99` reset at
stream start, reported 2 in the first active-stream diagnostic, remained
unchanged at 2 through the complete eight-slot interval and return to zero
voices, then became 4 only after CoreAudio closed the endpoint. The earlier
capture produced the same bounded shape: three start-side completions and two
close-side completions, with no capture gap. Source inspection shows that the
current diagnostic ignores exactly one priming zero but continues counting
zero completions before the first nonzero payload and after the streaming flag
has been cleared. This is evidence of a lifecycle-accounting defect, not proof
of an active-stream underrun; it nevertheless fails the literal current gate.
Do not call the USB transport accepted until the diagnostic is narrowed and a
long-form soak passes. The isolated playable-alpha, boot, cost, MIDI, finite-
output, and return-to-silence evidence remain valid.

## Listener observation and alpha disposition

**Observed:** After replaying the unprocessed 35.072-second direct capture over
the Mac's normal output, the listener described all three passages as short
chordal pulses resembling a Karplus–Strong physical-modeling sound. They
reported very high quality and said the result matched what they had expected
and anticipated from the synth engine. They did not report clicks, crackling,
dropouts, or harsh instability.

**Inference:** The fixed modal-body alpha has achieved a recognizable and
musically promising physical-model identity in this bounded default fixture.
The Karplus–Strong comparison is a listener description of audible family
resemblance, not a claim that the implementation uses a Karplus–Strong delay-
line algorithm; the implemented candidate remains the independently derived
eight-mode resonator documented above.

**Unresolved:** This replay was not a blind or level-matched comparison with
PhaseFold and did not sweep the provisional parameter surface or identify
useful and harsh corners. It does not close the strict `CC 99` transport gate,
the long USB soak, QSPI byte-integrity assurance, the shared two-Structure
allocator, or Machine 2 catalog acceptance.

**Decision:** The standalone playable-alpha musical gate passes. Preserve the
exact image and raw captures on Seed 2. Move the immediate development lane to
the host-only minimum typed PhaseFold/Machine 2 seam; treat USB diagnostic
narrowing and the long transport soak as separate follow-up work.
