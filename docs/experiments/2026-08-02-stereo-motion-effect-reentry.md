# Shared stereo motion re-entry — 2026-08-02

**Status:** host/static accepted at `e34ebe0`; later hardware/listener accepted

## Question

Can one global, feed-forward stereo microdelay add slow motion and width after
the four-Part mix while preserving Variasynth's struck/decaying identity,
exact dry output, deterministic lifecycle, bounded state, and measured
single-Seed headroom?

This is a host/static musical slice. It does not authorize USB inventory,
MIDI transmission, reset, DFU entry, programming, capture, listening,
rewiring, or any claim about the image installed on either Seed.

## Entry identity and prior-result boundary

- Entry source:
  `945093e448f33e12db67c8f711c84a5599f94a88`.
- Frozen declaration:
  `9141c20114cce5c13b0666a8dadfbd22632b2fb0`.
- Accepted implementation:
  `e34ebe0934affcd432ae338bc49c740484c625b8`.
- Entry musical Engine source:
  `13e8d9a656270f66c7cba38bf8f9c7036d7ca7f9`.
- QSPI-stored, SRAM-executed USB surface implementation:
  `da171cde5e19eae56a3e09e40d9504e76b8c18be`.
- Feature-capacity build policy D-036:
  `b28cdcf5895d5c55b42a6476c9065745f2255505`.
- Branch: `main`, clean and synchronized with `origin/main`.
- Sample rate: 48 kHz.
- Engine: four Parts, eight shared physical slots, Modaline, Stringline,
  Phasine, and Glassine.
- Accepted output path: four-Part sum, fixed `0.24` headroom gain, 5 Hz
  stereo DC block, and bounded soft limiter.
- Host baseline: Release and Debug ASan/UBSan 15/15.
- Default WAV SHA-256:
  `f6a4e69640938f3d7f691e1fd1b1e05cb493a0c06cb132fed17bf712c5ee40df`.
- Existing control-trajectory WAV SHA-256:
  `dadfb522ecf368066f9d8633bfd618b87b902c92eaaf69d8bc144a97065d7a4a`.
- Feature-capacity USB entry: 130,780 bytes; BIN
  `1b5750cbf0f7ee70a1ed3754706295ce34ff2af80bfe0a2c0bbf59a1b65907c7`;
  ELF
  `f873562c0ec2f50385fc9d452926bb468d01813032888237379464854479c272`;
  normalized map
  `8be214501f68721e0dd7d79f40190becb7d8c90713128505e8ed4d45f39fe10f`.
- Analog entry: 144,236 bytes; BIN
  `89c91c12a5fa30744bc17e2ea02d389ab533ea027df337c02eab7b8c391184cd`;
  ELF
  `2e404a1d1b2385db6ebbc960f863f4c16512e3bad571192ad949537dc355943f`.
- Direct compatibility entry: 129,572 of 131,072 bytes; BIN
  `0c57f4abacb95e2f6602e0ae8747036e4b3e9459e4c1067d32d00d8b9bce78b7`.

The earlier [stereo-motion record](2026-08-02-stereo-motion-effect.md) is
prior evidence, not accepted source. Warm-history Candidate A failed exact-dry
cost. Primed-dry Candidate B passed every reached host DSP, lifecycle, output,
callback, sanitizer, and cost gate, then failed the former direct-image gate
and was removed uncommitted. No rejected file is recovered, no Git object is
treated as an implementation, and no prior numerical result is inherited as a
new pass. The candidate below is re-derived against current source and reruns
every gate.

## Product and routing boundary

The performance-facing descriptive name is **Stereo motion** and the internal
Block name is `StereoMotion`. It is one global master facility after the
four-Part sum and fixed `0.24` gain, before the accepted DC blockers and
limiter.

It is not a Structure, Machine, voice Block, insert, Part send, independent
wet bus, echo, reverb, generic rack, second render owner, or justification for
moving synthesis to Seed 2. MIDI channels 1–4 address one ordered master state;
the last event in the existing total order wins. Different automation on
different Part tracks is a deterministic conflict, not four instances.

## Frozen topology

The candidate owns two 512-sample binary32 delay rings. At 48 kHz the centre
tap is 6 ms or 288 samples. Player depth spans 0–3 ms or 0–144 samples, so all
legal taps remain between 144 and 432 samples with one older interpolation
neighbor inside the fixed power-of-two rings.

For the post-headroom stereo mix `xL[n]`, `xR[n]`, Q0.32 phase `p`, rate `r`,
depth `a`, and wet mix `m`:

```text
pL = p
pR = p + 0.25 cycles modulo one cycle
dL = 288 + a * sin(pL)
dR = 288 + a * sin(pR)
zL = fractional_delay(left_ring, dL)
zR = fractional_delay(right_ring, dR)
yL = xL + m * (zL - xL)
yR = xR + m * (zR - xR)
p' = p + round((r / fs) * 2^32) modulo 2^32
```

For `d = i + f`, linear interpolation is:

```text
z = ring[(write - i) & 511] * (1 - f)
  + ring[(write - i - 1) & 511] * f
```

The accepted engine sine table gains a bounded Q0.32 lookup that derives the
table index from the high 11 bits and interpolation fraction from the remaining
21 bits. This prevents a binary32 unit-phase conversion from rounding the
largest Q0.32 value to 1.0 and indexing past the duplicated endpoint. There is
no audio-rate transcendental, division, allocation, I/O, input-dependent loop,
or feedback.

Wet mix is clamped to 0–0.5. Each output is therefore a convex combination of
one current and one delayed input sample. Rate is at most 2 Hz. At maximum
depth, peak delay movement is about 0.0377 samples per sample; combined with
the catalog's 0.45-times-sample-rate construction bound, the upper first-order
time-warp sideband remains below Nyquist. This bounds the chosen use; it is not
a claim of ideal fractional-delay response.

## Controls and ownership

| CC | Control | Mapping | Reset default | Ownership |
| ---: | --- | --- | --- | --- |
| 28 | Motion mix | linear 0–0.5 | 0, exact dry | global master |
| 29 | Motion rate | exponential 0.05–2 Hz | 0.35 Hz | global master |
| 30 | Motion depth | linear 0–3 ms | 1.5 ms | global master |

CC 29 performs exponential preparation and joins the conservative high-cost
event union. CC 28 and CC 30 are linear. The canonical parameter predicate
must expose all three identically to product USB and analog decoding while the
historical Machine 2 alpha remains untouched.

One engine-owned raw `StereoMotionProgram` holds player values. One immutable
prepared target holds mix, Q0.32 phase increment, and depth samples. Mutable
phase, priming state, write index, trajectory state, and ring bindings belong
to one physical `StereoMotion` Block. The rings belong to caller-owned BSS.
No effect state enters a Part, Program, voice, pending replacement, or
Structure.

Staging a global control marks one engine-owned global dirty flag. The analog
callback's existing final publication point must drain that flag at most once
after all ordered events, including when no Part is dirty. The immediate USB
path must reach the same final raw/prepared state. No global update may trigger
four Part publications or visit the eight voice slots.

## Exact dry, priming, smoothing, reset, and tail

Stable exact dry:

- returns input bits unchanged;
- performs no ring write or delayed read;
- performs no sine-table lookup;
- leaves write position and ring contents unchanged; and
- advances Q0.32 phase once per render block by the exact modulo product of
  phase increment and frame count.

Rate and depth changes while stable dry publish directly because they are
inaudible. A nonzero mix target starts a fixed 433-frame priming state. During
priming the Block returns exact dry, captures the post-headroom stereo stream,
advances phase, and performs no delayed read. The 433 frames cover the maximum
432-sample tap plus its older interpolation neighbor. The wet trajectory begins
on frame 434, so retained or sentinel-filled ring contents cannot leak.

A zero mix target during priming cancels immediately. Nonzero mix/rate/depth
retargets during priming do not restart or shorten its fixed completion point;
the final target wins. Every re-engagement after stable dry primes again.

One shared exponential trajectory moves mix, rate increment, and depth. Its
coefficient traverses 60 dB in 20 ms and snaps at a 0.001 residual. On dry
engagement, selected rate and depth initialize immediately and only mix rises.
Disengagement follows the same trajectory; stable exact dry begins only after
mix reaches exact zero. Stable targets skip trajectory work.

The effect has no feedback. With wet held and exact-zero input, output becomes
exact zero within 433 frames of the final nonzero input. Voice telemetry may
reach zero before this bounded master tail. Note-off, CC 123, natural voice
termination, and allocator replacement never clear global history. Engine
initialization clears both rings, restores defaults, resets phase and priming,
and produces deterministic exact silence. Values below `1e-20` may be flushed
only when written into delay memory; exact-dry returned samples are untouched.

## Functional and numerical gates

The candidate stops if any row fails:

1. Preparation rejects null output, non-finite raw state, invalid sample rate,
   non-finite prepared state, or a tap range outside fixed storage. Finite raw
   values clamp to the declared ranges.
2. Existing default demo, all Machine/lifecycle fixtures, scalar/block paths,
   and the unchanged control trajectory remain bit-identical at reset dry.
3. Binary32 tap output and Q0.32 phase agree with an independent double
   reference within `2e-5` for at least ten seconds at minimum, midpoint, and
   maximum settings.
4. Impulse fixtures locate minimum, centre, and maximum taps within the
   declared interpolation samples and prove every ring index is bounded.
5. Centered mono input at nonzero depth yields finite, nonidentical stereo,
   correlation below `0.999`, and less than `0.25 dB` whole-cycle RMS
   imbalance.
6. Finite inputs in `[-1, 1]` remain in `[-1, 1]` before the DC blocker for
   every stable setting and transition.
7. Silence, impulse, DC, alternating full scale, maximum controls, rapid
   retargeting, and at least 30 seconds of recurrence produce no NaN, infinity,
   retained subnormal, index fault, or growth.
8. Exact-zero input produces exact-zero wet output no later than 433 frames
   after the last nonzero input.
9. Enable, disable, rate, depth, cancellation, and repeated priming retargets
   are deterministic; constant-input and representative mixed-catalog maximum
   adjacent-sample step stays below `0.10`.
10. Stable dry leaves ring/write state unchanged and advances phase by the
    exact modulo block increment. Frames 1–433 of engagement remain bit-exact
    dry, frame 434 begins wet motion, sentinel history never leaks,
    cancellation has no delayed onset, and re-engagement primes again.
11. Note-off, panic, natural termination, pending cancellation, same-Part and
    cross-Part replacement, allocator counters, and active-voice state remain
    unchanged. The master tail is observed separately.
12. Immediate and staged control paths reach the same final raw and prepared
    global state. Multi-Part/repeated events are last-event-wins and analog
    publishes exactly once.
13. Two separately initialized Blocks and Engines render bit-identically;
    reset clears rings, priming, trajectory, phase, and comparison state.

Release and separate Debug ASan/UBSan suites must pass in full. Every defect
receives an exact regression.

## Output, storage, cost, callback, and build gates

At dry, midpoint, and maximum motion, eight-voice fixtures for every Machine
and the mixed catalog must stay finite, preserve voice identity and cleanup,
and show no limiter engagement. Listening remains a later accumulated musical
checkpoint; host amplitude alone cannot settle the default.

Fixed effect storage is exactly 4,096 bytes: two 512-sample binary32 rings in
caller-owned BSS. The existing eight Stringline lines remain 32,768 bytes and
distinct. `EngineStorage` becomes exactly 36,864 bytes, remains 32-byte aligned,
and contains no initialized effect buffer. `Engine` must not exceed 20,368
bytes. Record DTCM, SRAM, SRAM1, backup, and image sizes.

Run at least seven interleaved entry/candidate timing pairs and compare medians
of reported medians:

- every reset-dry row is at most 1.03 times entry;
- one-voice stable maximum motion is at most 1.35 times candidate dry;
- mixed eight-voice stable maximum motion is at most 1.15 times candidate dry;
  and
- moving mix/rate/depth is at most 1.20 times candidate dry mixed-catalog cost.

The analog callback fixture applies four CC 28, four CC 29, four CC 30, and
eight note-ons: 20 events total, 12 high-cost. It must apply all events in
order, publish one final global target, retain eight correctly selected voices,
and remain within 40 total and 16 high-cost events. This is causality evidence,
not hardware load evidence.

Required embedded gates are:

1. `make firmware-usb-boot-sram` passes the QSPI-stored, SRAM-executed
   feature-capacity layout and 491,520-byte copy bound;
2. `make firmware-analog` passes the accepted QSPI-stored, SRAM-executed
   analog layout;
3. two clean feature-capacity builds reproduce BIN, ELF, and normalized map;
4. source/resolved-image inspection finds one global effect processing pass
   over every performance frame after the master gain and before DC/limiting,
   with no
   allocation, lock, exception, logging, USB/I/O call, division,
   transcendental, input-dependent loop, invalid index, or second render
   owner; and
5. `make firmware-usb-direct` is run only as a compatibility observation.
   Fit is recorded if it still fits; overflow is recorded but is not a
   candidate failure under D-036. No backend-specific omission is permitted.

The direct compatibility result may not be used to reduce the effect, split
the common Engine, or reopen application placement. The feature-capacity and
analog images carry the exact same effect source.

## Provenance boundary

The topology and contract remain an original Variasynth derivation. The only
external material previously consulted was Julius O. Smith III's public
*Physical Audio Signal Processing* sections on time-varying delay and
delay-line interpolation, for the general equations and interpolation
tradeoffs. The exact source boundary and links remain recorded in
`docs/provenance.md`.

No new external source, implementation example, code, table, preset, panel,
effect name, parameter order, competitor manual, firmware, asset, or
restricted material is authorized. The new implementation uses only the
frozen mathematics above, current project primitives, and tests written from
this declaration.

## Implementation identity and observed behavior

Fresh source `e34ebe0` implements the declared Block in
`firmware/src/dsp/stereo_motion.hpp` and integrates it once in the common
`Engine`. It adds the canonical CC 28–30 decode path to both product backends,
one raw global master Program, one dirty flag, one prepared target, and one
physical Block. No effect field was added to a Part, Machine Program, prepared
voice start, `VoiceSlot`, allocator, or replacement seam.

The reset-dry path retains the existing single final-output pass. When the
effect is priming or wet, `StereoMotion::ProcessBlock` applies the fixed `0.24`
headroom gain while processing the one global block; the following DC and
limiter pass therefore still receives post-headroom samples exactly once. The
stable exact-dry path skips ring access and sine lookup, preserves the existing
default and control-trajectory WAV bytes, and advances only the Q0.32 phase by
one exact block product.

The fresh implementation reproduced the frozen lifecycle:

- all 433 priming frames are bit-exact dry and frame 434 is the first wet
  frame;
- cancellation during priming has no delayed onset, later nonzero retargets do
  not restart priming, and every re-engagement primes again;
- stable dry leaves both rings and the write position unchanged;
- a wet impulse has exact-zero output no later than 433 frames after its final
  nonzero input;
- reset clears rings, phase, trajectory, priming, publication count, and
  comparison state; and
- panic, note-off, natural decay, pending cancellation, and replacement retain
  their prior physical-voice and allocator semantics while the independent
  master tail remains bounded.

## Numerical, output, and control results

Release and a separately configured Debug ASan/UBSan suite pass 16/16. The
default demo SHA-256 remains
`f6a4e69640938f3d7f691e1fd1b1e05cb493a0c06cb132fed17bf712c5ee40df`,
and the existing control-trajectory SHA-256 remains
`dadfb522ecf368066f9d8633bfd618b87b902c92eaaf69d8bc144a97065d7a4a`.

The independent DSP fixtures measured:

| Measurement | Observed | Gate |
| --- | ---: | ---: |
| Q0.32 sine lookup maximum error | `0.000001251` | `<= 0.000020000` |
| Ten-second binary32/reference maximum error | `0.000000983` | `<= 0.000020000` |
| Centered-mono stereo correlation | `0.597960954` | `< 0.999` |
| Whole-cycle RMS imbalance | `-0.041049804 dB` | magnitude `< 0.25 dB` |
| Representative transition maximum step | `0.011169951` | `< 0.10` |
| Engine trajectory event-boundary step | `0.00409691` | `< 0.10` |
| Engine trajectory maximum other step | `0.027491` | `< 0.10` |
| Non-finite samples / steps above gate | `0 / 0` | `0 / 0` |

Minimum, centre, maximum, and fractional impulse reads landed at 144, 288,
432, and 288.25 samples under the declared interpolation law. Silence, DC,
alternating full scale, maximum controls, rapid retargeting, and a deterministic
30-second recurrence stayed finite and bounded without retained subnormals or
index faults.

Every Machine and the mixed catalog reached eight selected voices at dry,
midpoint, and maximum motion, cleaned up to zero, preserved Structure identity,
and produced no non-finite sample or limiter engagement. Fifteen relevant
full-polyphony rows passed. Host amplitude does not settle the musical default;
that remains a later listening observation.

Immediate and staged control paths reached the same final raw and prepared
global state. The exact callback fixture applied 20 ordered events—four each
of CC 28, CC 29, and CC 30 plus eight note-ons—classified 12 as high-cost,
published the global target once, and retained all eight correctly selected
voices. The final callback benchmark's `motion+notes` row measured event p50
`1437.340 ns`, render p50 `5812.012 ns`, and checksum `0.313064`.

## Timing failure, correction, and final cost

The first common-Engine integration added a second full-buffer headroom-gain
loop even at reset dry. The declared paired timing gate caught it: Stringline
at one, four, and eight voices reached entry ratios `1.1003`, `1.0548`, and
`1.0427`. The gate was not relaxed and that integration was not accepted.

The correction preserved the old single output loop for stable exact dry and
moved the `0.24` multiply into the already-required effect pass only while
priming or wet. The DSP topology, controls, state, smoothing, and output order
did not change. Seven new interleaved entry/candidate pairs then passed every
row. Median-of-reported-median reset-dry ratios were:

| Fixture | Entry ns/frame | Candidate ns/frame | Ratio |
| --- | ---: | ---: | ---: |
| Modaline 1 | 10.856 | 10.961 | 1.009672 |
| Phasine 1 | 7.191 | 7.255 | 1.008900 |
| Stringline 1 | 6.395 | 6.416 | 1.003284 |
| Glassine 1 | 17.923 | 17.971 | 1.002678 |
| Stringline 8 | 19.657 | 19.701 | 1.002238 |
| Modaline 8 | 64.768 | 64.881 | 1.001745 |
| Mixed 8, filters/contours | 94.831 | 94.858 | 1.000285 |
| Glassine 8 | 119.718 | 119.742 | 1.000200 |
| Glassine 4 | 61.521 | 61.516 | 0.999919 |
| Phasine 8 | 35.262 | 35.200 | 0.998242 |
| Mixed catalog 8 | 62.455 | 62.233 | 0.996445 |
| Modaline 4 | 34.040 | 33.910 | 0.996181 |
| Phasine 4 | 19.162 | 18.877 | 0.985127 |
| Stringline 4 | 11.405 | 11.040 | 0.967996 |

The largest ratio is `1.009672`, below the `1.03` dry limit. In the final wet
run, one-voice Glassine rose from `17.729` to `20.354 ns/frame`
(`1.148062`, limit `1.35`); mixed eight-voice maximum motion rose from `60.396`
to `63.000 ns/frame` (`1.043115`, limit `1.15`); and moving all three motion
controls measured `62.604 ns/frame` (`1.036559`, limit `1.20`).

## Storage, embedded builds, and resolved path

`EngineStorage` is exactly 36,864 bytes and 32-byte aligned: the existing eight
distinct Stringline delay lines occupy the first 32,768 bytes and the two
stereo-motion rings occupy the following 4,096 bytes. `Engine` is 20,344 bytes,
below the declared 20,368-byte limit.

The QSPI-stored, SRAM-executed USB feature-capacity build passes at 133,156 of
491,520 bytes. Two clean links reproduce:

- BIN `d89ae1ffd59ae5e69be5ecb65f4b0aa08a817b311001958bcbf73ae5c8b0c3c0`;
- ELF `66d5ead249aece47092f99aed2972327b969d99beb63b0e20c769a4712d0aa45`;
- normalized map
  `953ad10de5ca54c5be762ccfeedf4ec2607c806b1b6590e303056b03d92dba3d`;
- `.text` 110,960 bytes, `.data` 21,508 bytes, `.bss` 51,108 bytes, and
  72,660 total DTCM bytes including linker alignment; and
- vectors at `0x24000000`, text at `0x24000298`, data at `0x20000000`, BSS at
  `0x20005420`, 16-byte attestation BSS at `0x20011bc4`, and entry
  `0x2400f885`.

Its padded attestation covers 196,608 bytes with CRC `0x8aa54287`; startup
bytes CC 92–97 are `66, 7, 5, 21, 85, 8`. This is build-time identity only,
not a received hardware attestation.

The accepted QSPI-stored, SRAM-executed analog build passes at 146,636 of
491,520 bytes:

- BIN `1261faa5b3007e7caed97b8fc08787f11b0963603b69e8a1628bcda836196222`;
- ELF `2ad4e0f351b9586edf0845c4a385dc9918565cf5f6e1356e76eacb5e0ef8951a`;
- normalized map
  `03450c3a2a8795a1f526927bf5c3121dd8afb7739eac8333b6d0ba708b88563d`;
- `.text` 123,928 bytes, `.data` 22,020 bytes, `.bss` 50,884 bytes, and
  72,948 total DTCM bytes; and
- vectors at `0x24000000`, text at `0x24000298`, data at `0x20000000`, BSS at
  `0x20005620`, 16-byte attestation BSS at `0x20011ce4`, 16,384-byte codec DMA
  storage at `0x30000000`, 12 backup bytes at `0x38800000`, and entry
  `0x24019a65`.

Its padded attestation covers 196,608 bytes with CRC `0x95acd9c7`; startup
bytes CC 92–97 are `66, 71, 51, 51, 45, 9`. The explicit direct compatibility
build fails only at link: 131,956 of 131,072 FLASH bytes, an 884-byte overflow.
Under D-036 that is recorded compatibility loss, not a candidate failure and
not a reason to reopen application placement.

Source and resolved Cortex inspection find one global processing pass after
the fixed master gain and before DC/limiting. The stable dry route retains the
original final loop. The active sample path contains bounded fixed loops,
table/interpolation arithmetic, and no allocation, lock, exception, logging,
USB/I/O call, division, transcendental, input-dependent loop, invalid index, or
second render owner. CC 29's expected `powf` remains in bounded high-cost event
preparation outside the render region.

## Raw artifacts

Raw logs remain outside Git as required. Their recorded SHA-256 identities are:

| Artifact | SHA-256 |
| --- | --- |
| `variasynth-motion-final-release-tests.log` | `5ace42b97587b760672d2bb82ee0b17643693f0ebebc53815efff3d6031f50c8` |
| `variasynth-motion-final-sanitize-build.log` | `bf0cd719917953a95c908c3cb0409f140877fa9eb38b530af2eaa2c166696e09` |
| `variasynth-motion-final-sanitize-tests.log` | `a7ac4e89ed36b67802cfb8018262d8c153820039ebf2578ef9bca422f8fe4ce1` |
| `variasynth-motion-final-dsp.log` | `86f56865341990feb77aa9263b86f9eb214a3e6f1b0a4ac5191972d0129ac01e` |
| `variasynth-motion-final-trajectory.log` | `330783ad164dc7f6ce9feeb90a84fb6678241039662e4e8c7836f05a48576f36` |
| `variasynth-motion-final-level.log` | `0bc32f3a7f62bc37ee5f7531a6df9702a3c73a461e139a336083dd2150f7c7d3` |
| `variasynth-motion-final-callback.log` | `f67e57c0adb3baa8039a506ab60774f9398106c774c1e61e70a01f84b118dac2` |
| `variasynth-motion-final-entry-paired.log` | `1c196ec26f74f8945b730bca256fdc6271ac86a30fa60fa566133bfaed931407` |
| `variasynth-motion-final-candidate-paired.log` | `4248c01dfeec03d8cda557dd944d89fe687878380346aabc87105da4bade23f3` |
| `variasynth-motion-final-render.log` | `a609c63b93168f14938ed9b03083fa90ddc9e9faba02ace8052a15868a004ef3` |
| `variasynth-motion-final-direct.log` | `5a0c412a71ec6088b8b380e5e7a9c9f9cfbcfa800fabd94e2f5576d0ce577e31` |
| `variasynth-motion-final-usb-clean-1.log` | `0a7f6e37a4210c1c928b12223ef13d3ff1f66ba33683f7e6d93147bb63461f91` |
| `variasynth-motion-final-usb-clean-2.log` | `9ead4d3292ee28db84d94137cc917ad3f8ec84d124007b84eb4335a1658fca61` |
| `variasynth-motion-final-analog.log` | `fd0f699a0b41a147e35a0b4cf3f5ded59ee226e54afe2185733253ad7b3eed06` |

## Gate disposition

| Gate | Disposition |
| --- | --- |
| Fresh-source and provenance boundary | Pass |
| Preparation fail-closed and finite domains | Pass |
| Reset exact-dry identity and existing regressions | Pass |
| Double reference, impulse placement, and Q0.32 indexing | Pass |
| Stereo decorrelation and RMS balance | Pass |
| Convex bound, transition step, finite recurrence, and tail | Pass |
| Priming, cancellation, re-engagement, reset, and determinism | Pass |
| Voice lifecycle, allocator, and replacement isolation | Pass |
| Immediate/staged global ownership and backend decode parity | Pass |
| Eight-voice output, identity, cleanup, and limiter | Pass |
| Fixed storage and memory placement | Pass |
| Reset-dry paired host cost | Pass after the failed integration was corrected and rerun |
| Wet stable/moving host cost and callback bounds | Pass |
| USB/analog feature-capacity builds, reproducibility, and resolved render path | Pass |
| Direct internal-flash compatibility | Overflow recorded; non-gating under D-036 |
| Hardware boot, telemetry, audio, and listening | Not run; outside this experiment |

## Observation, inference, and unresolved work

**Observed:** the exact declared host/static source capability passes every
gating numerical, lifecycle, ownership, output, memory, timing, callback,
reproducibility, placement, and render-path row after the reset-dry integration
correction. Neither Seed was inventoried, reset, programmed, sent MIDI,
captured, or listened to.

**Inference:** one shared feed-forward motion Block fits the selected one-Seed
feature-capacity and analog layouts with substantial static and host timing
margin. Because the embedded hardware load counters have not run for this exact
image, the host ratios and resolved path do not become a `CC 100` or `CC 103`
pass by inference.

**Unresolved:** the effect's audible usefulness, default/range judgment,
hardware load, codec behavior, and interaction with a real four-Part
Performance remain open for one later accumulated checkpoint. Persistence,
Part sends, another effect, and any role for Seed 2 remain separate product and
architecture decisions.

## Acceptance boundary and stop rules

Passing accepts an uninstalled source capability: one global post-mix stereo
motion effect with exact dry bypass and bounded priming/tail. It does not
establish its musical default by listening, hardware `CC 100`/`CC 103`
headroom, codec quality, persisted Performance state, Part sends, independent
wet buses, a second effect, or an effects/master role for Seed 2.

Reject rather than weaken the candidate for exact-dry, priming, stale-history,
index, finite, convex-bound, lifecycle, output, callback, feature-capacity,
placement, render-path, or cost failure. A stereo/correlation miss permits one
bounded topology revision or rejection; it does not authorize feedback,
larger rings, relaxed gates, or more hardware without a new declaration.

**Disposition:** accepted at `e34ebe0` on the declared host/static boundary.
At this record's closure the capability remained deliberately uninstalled and
unheard. The 884-byte direct-image overflow is a compatibility observation
under D-036; the accepted application remains stored in QSPI and executed from
SRAM.

The later
[accumulated musical checkpoint](2026-08-02-accumulated-musical-checkpoint.md)
installed that exact source and supplied the intentionally separate embedded
and listener evidence. Its audition peaked at 46% complete-callback and 37%
render load; its eight-Glassine moving row peaked at 66% and 51%, respectively,
with clean transport, finite output, final zero, and post-reset attestation.
The user judged stereo motion fine in the exact captured audition. That later
result closes the hardware/listener questions without changing this record's
host/static acceptance boundary.
