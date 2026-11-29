# Two-Structure hardware tax — 2026-08-01

**Status:** **passed on Seed 2.** Render load fell in every fixture against the
control, contradicting the recorded prediction. The control and the Machine 2
alpha were restored and re-proved.

## Question

What does the two-Structure voice layer cost on the Cortex-M7, measured as
`CC 103` render and `CC 100` complete-callback load against the recorded
`BOOT_SRAM` PhaseFold control on the same board and placement?

The host measurement bounds the design but cannot settle the budget. This
project's own `BOOT_QSPI` result is the standing reason not to accept a
reasoned projection in place of a counter reading: a render-only reading scored
that layout a pass, and only `CC 100` exposed the failure.

## Scope, and what this gate cannot establish

**Only the held and dense fixtures can run.** The prototype has no
`ControlChange`, `StageControlChange`, or `PublishPartParameterTargets`, so the
isolated CC 17/18 and broad CC 17–23 automation fixtures — including the
declared worst case — cannot be driven against this image. The adapter rejects
control changes rather than silently accepting them, so an attempted automation
run shows zero staged parameters instead of plausible but meaningless numbers.

This gate therefore measures the **voice-layer tax**, which is exactly where the
dispatch and footprint costs live. It is **not** a worst-case budget verdict and
must not be reported as one. The broad-fixture number remains **Not run** and
stays blocked until a parameter-control surface exists.

It also does not integrate anything into the production `Engine`.

## Identity and controls

- Source: `89f941b` plus this predeclaration and its build option
- Toolchain: project-local Arm GNU 15.2.Rel1; libDaisy
  `9498417add4a4c76bc10737d5e9f43750a4da639`; TinyUSB
  `dae3f9a366bfcddbf9dcf1b48d7500286a849539`
- Backend/profile: analog codec/SAI, 480 MHz, 48 kHz, 48 frames, Release `-O3`

**Control — the accepted `BOOT_SRAM` PhaseFold image**, already measured on
Seed 2 at this exact placement:

| Fixture | Voices | `CC 103` render | `CC 100` callback | `CC 98` non-render |
| --- | ---: | ---: | ---: | ---: |
| held 1 | 1 | 8% | 8% | 0% |
| held 4 | 4 | 28% | 28% | 0% |
| held 6 | 6 | 40% | 41% | 1% |
| held 8 | 8 | 53% | 54% | 1% |
| dense replacement | 8 | 56% | 56% | 1% |
| final panic/zero | 0 | 1% | 2% | 0% |

Control image: 126,132 bytes, BIN
`85d6dd22f397fea333c75c84a3620a31ee5a2b479c27b7cf726382f0127a5a82`, padded CRC
`0x42f3c2ad`.

**Candidate — the two-Structure diagnostic image**, reproduced by two
independent clean links:

| Property | Value |
| --- | --- |
| Bytes | 130,340 (+4,208 over the control) |
| BIN SHA-256 | `06f9a13c6e99e026bdc53779898fe56d68d44a9b8feb33a588c94b34f209b288` |
| ELF SHA-256 | `0e5cf626f4829d3fd460d4e4a28e3efdda0574403f63fc3089d0983264dd5d3a` |
| Normalized map | `374bbda407ab8ee4d5455a9217811ebb41130bef19016dbf0b0839a4d477f2f5` |
| Attested region | 131,072 bytes, unchanged two sectors |
| Expected CRC | `0xd93ed900`, CC 92–97 = 66, 0, 50, 123, 73, 13 |
| Build | `make firmware-analog-boot-sram-two-structure` |

Static placement passes the layout verifier: vector `0x24000000`, text
`0x24000298`, writable `.data` in DTCMRAM `0x20000000`, 16-byte DTCMRAM
attestation state, 16,384 DMA bytes at `0x30000000`, no internal-flash
application segment, entry `0x2400e13d`.

### The build option is inert when off

`VARIASYNTH_TWO_STRUCTURE_ANALOG` defaults `OFF` and is rejected outside the
analog firmware mode. With it off, a clean rebuild of the accepted `BOOT_SRAM`
image reproduces BIN `85d6dd22…5a82`, ELF `da30ec87…ecf`, and normalized map
`b914c219…ada7` exactly. `make test` passes 9/9, and `make firmware` and
`make firmware-analog` build unchanged in scope.

## Predicted result

From host measurement, the two-Structure engine with block-level dispatch costs
**+2.25%** at eight PhaseFold voices, down from +5.46% before dispatch was
hoisted. Applied to the control's held-8 render of 53%, that predicts roughly
**54%** render and **55%** complete callback.

This prediction is recorded before the run so the result can contradict it. The
host-to-hardware ratio has held once already — the host benchmark put Modal Body
at about 3.1× cheaper than PhaseFold, implying roughly 17% at eight slots
against the 19% actually measured for the standalone Machine 2 alpha — but one
agreement is not a validated transfer function.

## Pass, fail, and inconclusive conditions

**Passed** requires all of:

- three consecutive frames reconstruct exactly `0xd93ed900` on each of three
  independent boots, at Seed 2's exact normal serial;
- every held and dense fixture returns a complete report set with zero
  incomplete reports;
- `CC 103` and `CC 100` are at or below 70% on every fixture;
- every fixture returns to zero voices; and
- `CC 99`, `CC 105`, `CC 106`, `CC 107`, and `CC 114` do not move.

**Failed** if any fixture exceeds either 70% gate, or a fault counter moves, or
the attestation does not match.

**Inconclusive** if reports are incomplete, the CoreMIDI occurrence cannot be
re-derived, or enumeration is ambiguous.

Recorded separately regardless of outcome: the measured delta against each
control fixture, which is the hardware answer to the integration-tax question.
A held-8 delta materially larger than the predicted ~1 point would mean the host
ratio does not transfer and the design conclusions drawn from it need revisiting.

## Procedure

Identical in shape to the recovery gate, and reusing its fallback chain
unchanged. Seed 1 is never enumerated into DFU, written, or reset.

1. Re-observe both boards and re-derive the live CoreMIDI occurrence.
2. Clean-rebuild both images and require the exact identities above.
3. Enter **only** Seed 2 into Daisy DFU: tap and release `RESET`, then press and
   hold `BOOT` during the grace period.
4. Stage the candidate at `build/firmware-analog-boot-sram/variasynth_seed3.bin`
   and preflight with **its own** hash `06f9a13c…b288`.
5. Write, then prove three boots × three `0xd93ed900` frames.
6. Run held 1/4/6/8, dense replacement, and the final panic to zero.
7. Restore: `rm -rf` the build directory, rebuild, verify `85d6dd22…5a82`,
   guarded write, three boots × three `0x42f3c2ad` frames.
8. Restore the Machine 2 alpha `4c2fe60b…0d2` and verify its identity and clean
   panic state.

The guarded writer always reads the canonical `firmware-analog-boot-sram` BIN
path, so step 4 stages the candidate there and step 7 must be a clean rebuild
with a hash check, never a bare `make`. That hazard is unchanged from the
recovery gate.

## Gate disposition

| Gate | Pass rule | Disposition |
| --- | --- | --- |
| Build option inert when off | Accepted `BOOT_SRAM` BIN, ELF, and map reproduce exactly | **Passed** |
| Candidate reproducibility | Two clean links reproduce BIN, ELF, and map | **Passed** |
| Candidate static placement | Layout verifier passes, no internal-flash segment | **Passed** |
| Candidate storage integrity | Three boots × three `0xd93ed900` frames | **Not run** |
| Held and dense render load | `CC 103` ≤ 70% on every fixture | **Not run** |
| Held and dense callback load | `CC 100` ≤ 70% on every fixture | **Not run** |
| Lifecycle and faults | Return to zero, no counter movement | **Not run** |
| Hardware integration tax | Delta against the recorded control, recorded either way | **Not run** |
| Broad-automation worst case | Requires a parameter-control surface | **Not run** (blocked) |
| Production `Engine` integration | Approved design and bit-exact all-PhaseFold rendering | **Not opened** |

## Stop rules

Stop and change nothing further if more than one DFU target is present, the path
or serial differs, Seed 1's witness is absent, the payload hash does not match,
the attestation does not match, or a rebuild does not reproduce
`85d6dd22…5a82`. Gates are not widened after observation and fixtures are not
substituted after a failure.

No programming command, reset, DFU entry, or other state-changing device action
occurred while producing this predeclaration.

## Hardware result — 2026-08-01

### Storage integrity

The guarded preflight recomputed `0xd93ed900` from the exact staged payload and
performed no write. The guarded write then downloaded 130,340 bytes at
`0x90040000`, and the canonical build directory was immediately clean-rebuilt
back to `85d6dd22…5a82`.

Three independent boots each returned three consecutive frames of exactly
`0xd93ed900` at Seed 2's normal serial `SEED2-USB-SERIAL`, sessions
`7432316200049`, `7432980052696`, and `7433275653035`. A control probe expecting
the *control* image's `0x42f3c2ad` failed on the same boot. No DFU target
remained after any boot.

### Performance matrix

Control values are the recorded `BOOT_SRAM` PhaseFold figures at this exact
placement. Candidate values are this run.

| Fixture | Reports | Voices | `CC 103` render | `CC 100` callback | `CC 98` non-render |
| --- | ---: | ---: | --- | --- | --- |
| held 1 | 20 | 1 | 8 → **7** | 8 → 8 | 0 → 0 |
| held 4 | 18 | 4 | 28 → **25** | 28 → 28 | 0 → 3 |
| held 6 | 18 | 6 | 40 → **38** | 41 → 42 | 1 → 4 |
| held 8 | 18 | 8 | 53 → **50** | 54 → **56** | 1 → 6 |
| dense replacement | 16 | 8 | 56 → **50** | 56 → **52** | 1 → 3 |
| final panic/zero | 10 | 0 | 1 → 0 | 2 → 1 | 0 → 0 |

Every fixture produced zero incomplete reports, returned to zero voices, and
left `CC 99`, `CC 105`, `CC 106`, `CC 107`, and `CC 114` unmoved from zero.
Every render and callback value is far inside both 70% gates.

### The prediction was wrong, and in the useful direction

The predeclaration predicted roughly **54%** render at held 8, from a host tax of
+2.25%. The measured value is **50%**, a 3-point *decrease* rather than a 1-point
increase. Render load fell in **every** fixture, by 1 to 6 points.

So the host-to-hardware ratio did not transfer, and it broke the opposite way
from the projection. The host said the two-Structure engine was 2.25% more
expensive at eight voices; the hardware says it is about 5.7% cheaper. The host
result that *did* transfer is the one nobody was relying on — that voice-outer
block rendering is a better structure than the frame-outer loop, which showed up
on host only at one and four voices and shows up on hardware at every count.

This is the second time on this project that a headroom conclusion reasoned from
one context failed to survive measurement in another. The lesson is not "host
measurements are useless"; it is that they bound a design decision and never
substitute for the counter.

### The cost moved outside rendering again

At held 8, complete callback still rose 2 points — 54% to 56% — **despite**
render falling 3 points, because complementary non-render work grew from 1% to
6%. The same inversion appeared at held 4 and 6, where render fell while
callback held level or rose.

This is the `BOOT_QSPI` shape repeating: the render loop got cheaper and the
cold periphery got more expensive. A render-only reading of this matrix would
report a clean 3-point win and miss that the gate-relevant number moved the
other way.

**Unresolved.** The mechanism is not established. The image is 4,208 bytes
larger and the engine object is bigger, so instruction and data cache pressure
on the once-per-block periphery is the leading candidate, but that is a
hypothesis and not a measurement. It is not a simple constant either: non-render
work reached 6% at held 8 but only 3% at dense with the same eight voices.
Separating it would need a dedicated fixture, and it is recorded here rather
than guessed at.

### Restoration

The accepted control was rewritten and re-proved on three boots — sessions
`7443407220950`, `7445120132475`, and `7446663048381` — each with three
consecutive `0x42f3c2ad` frames, with the candidate CRC correctly refused. The
Machine 2 alpha `4c2fe60b…0d2` was then restored and returned as
`Variasynth M2 Alpha`, PID `0x401a`, serial `SEED2-USB-SERIAL`, session
`7452198983988`, with 14 complete reports, zero voices, zero render load, and
every named fault counter at zero. No DFU target remains.

Seed 1 was never enumerated into DFU, written, or reset at any point.

### Raw artifacts

Under ignored `artifacts/recovery-gate/`, prefixed `ts-`, plus
`preflight-two-structure.log` and `write-two-structure.log`. The three
attestation logs share SHA-256 `49cfff13…`, and the three restore logs share
`49beda98…`, because the probe emits no session identifier; boot distinctness
rests on the USB session IDs recorded above. That instrument limitation was
already noted in the integration-tax record and is unchanged.

## Gate disposition after the run

| Gate | Disposition |
| --- | --- |
| Build option inert when off | **Passed** |
| Candidate reproducibility | **Passed** |
| Candidate static placement | **Passed** |
| Candidate storage integrity | **Passed** (3 boots × 3 × `0xd93ed900`) |
| Held and dense render load | **Passed** (peak 50%) |
| Held and dense callback load | **Passed** (peak 56%) |
| Lifecycle and faults | **Passed** |
| Hardware integration tax | **Passed and recorded**: render −1 to −6 points; callback −4 to +2 |
| Recorded prediction | **Contradicted** (predicted 54% render at held 8, measured 50%) |
| Broad-automation worst case | **Not run** (blocked, needs a control surface) |
| Non-render growth mechanism | **Unresolved** |
| Production `Engine` integration | **Not opened** |

## Disposition

The two-Structure voice layer with block-level dispatch **costs no render
headroom on hardware and returns some**. Nothing in the held or dense matrix
argues against integration on performance grounds.

Two limits travel with that. The declared worst case — broad automation at
64%/67% — **was not measured**, because the prototype has no parameter-control
surface; the largest observed callback increase was +2 points at held 8, and if
that carried to the broad fixture it would land near 69%, inside the gate but
thin. And the non-render growth is real, unexplained, and is the number to watch,
not the render figure.

## Stop rules honoured

The prediction was recorded before the run and is reported as contradicted
rather than quietly revised. The full declared matrix was completed. Fixtures
that could not drive the image were skipped as predeclared rather than
substituted, and the blocked worst case is still recorded as blocked. The
canonical build directory was clean-rebuilt immediately after the candidate
write and restored by rebuild rather than by a bare `make`.
