# Common Velocity Response

**Status:** rejected; candidate and temporary probe removed

**Repository entry:** `d5cda37`

**Accepted synthesis source at entry:** `dd89239`

**Rejected candidate:** `884ce3c`

**Candidate removal:** `4dc07fe`

**Submodules:** libDaisy `9498417`; TinyUSB `dae3f9a`

**Hardware:** out of scope; neither Seed may be contacted

## Question

Can one common next-strike Part control reshape MIDI velocity before the four
Machines consume it, while preserving each Machine's excitation identity,
lifecycle, default sound, bounded state, and full-polyphony safety?

This is not an amplitude-envelope proposal. Modaline and Stringline must remain
finite strikes with natural ring-out, Phasine must retain its own envelope, and
Glassine must remain a gated friction exciter with its intentional nonzero
contact floor. The decision is whether a player or sequencer can make an
existing velocity performance feel compressed or expanded without editing its
notes.

## Entry source audit

The following are observations from source `dd89239`:

| Consumer | Existing normalized-velocity relationship | Identity or lifecycle boundary |
| --- | --- | --- |
| Modaline | finite contact excitation is `0.5 * velocity / sqrt(contact_samples)` | its deterministic noise seed currently includes raw note velocity; response must not choose another burst |
| Stringline | finite excitation is `0.55 * velocity`; velocity also moves the accepted plectrum-hardness law from soft/long to full hard/short | the accepted seed is pitch-owned and must remain so |
| Phasine | oscillator output gain is `level * velocity * 0.5` | its ADSR, gate, brightness trajectory, and termination remain independent |
| Glassine | friction drive is `0.02 + 0.20 * pressure * velocity` | the `0.02` contact floor, bow attack/release, feedback bounds, and gate remain independent |
| Common filter contour | normalized velocity multiplies the prepared bipolar contour depth | it is already next-strike state and must consume the same transformed gesture as the selected Machine |

The cross-Machine meaning is therefore **normalized note-start performance
drive**. It includes each Machine's already documented velocity-dependent
amplitude, excitation, or physical-contact relationship and the common filter
contour. It does not claim identical acoustic peak or energy curves, and it
does not alter a deterministic excitation-identity tag, a gate, an envelope,
decay, release, termination threshold, allocation decision, or fixed catalog
calibration.

Modaline is the load-bearing exception. Its raw MIDI velocity currently helps
select a repeatable noise burst. The candidate must pass transformed velocity
to excitation amplitude while continuing to derive that seed from untransformed
raw velocity. A CC 13 change at fixed note and raw velocity must never select a
different Modaline or Stringline stochastic identity. Changing Modaline to a
pitch-only seed is a separate musical experiment and is forbidden here.

## Control contract

| Property | Declared behavior |
| --- | --- |
| Name | **Velocity Response** |
| Scope | common one-Layer `Program` state owned by each Part |
| Provisional MIDI control | CC 13 |
| Stored unit | signed Q7-like integer, legal range `[-64, +63]` |
| Reset/default | CC 64, stored zero, exact identity |
| CC 0 | compress lower velocities upward |
| CC 127 | expand lower velocities downward |
| Fresh note | transform raw MIDI velocity once during bounded preparation |
| Active voice | unchanged |
| Already pending replacement | unchanged; it retains its complete prepared start |
| Later Machine selection | retains the common Part value |
| Smoothing | none; the control affects only a later note boundary |
| Render cost | none; no transformed-velocity state reaches the per-sample path |

CC 13 is provisional because stable persisted Program or wire identities do not
yet exist. It must not be encoded as a future patch schema or UI order.

The MIDI-to-state mapping mirrors the accepted asymmetric bipolar controls:

```text
value 0..63   -> q = -64 * (64 - value) / 64
value 64      -> q = 0
value 65..127 -> q = 63 * (value - 64) / 63
```

Preparation converts `q` to `s` in `[-1, +1]` and evaluates

```text
x = raw MIDI velocity / 127
y = clamp(x - s*x*(1-x), 0, 1)
```

The neutral path must return the exact existing binary32 `x`, not an
algebraically equivalent re-evaluation. At the endpoints, `s = -1` gives
`2x - x^2`, `s = 0` gives `x`, and `s = +1` gives `x^2`. The derivative is
`1 - s + 2sx`, bounded in `[0, 2]` for legal `x` and `s`; the transform is
therefore monotonic and preserves exact velocity endpoints. MIDI note-on
velocity zero continues to decode as note-off before preparation.

## Representation and execution boundary

Store the signed response byte immediately after `Program::structure_id`, in
padding that already precedes the first float-aligned payload. `Program` must
remain 176 bytes, `PerformanceProgramAssignments` 704 bytes,
`PreparedVoiceStart` 496 bytes, `VoiceSlot` 1,400 bytes on the host and 1,384
bytes under Arm EABI, `Engine` 20,360 bytes, and `EngineStorage` 36,864 bytes.
The Program remains trivially copyable. Validation rejects signed values below
-64 or above +63 even though `int8_t` can represent them.

Evaluate the curve once inside `TryPrepareVoiceStart`. The resulting float
feeds the selected Structure and `TryPrepareOutputFilterContour`. Raw normalized
velocity separately feeds only Modaline's existing noise-seed derivation. No
new field is needed in prepared or physical voice state. A note that becomes a
pending replacement has already captured the transformed result; later CC 13
cannot mutate donor or recipient state.

`Engine::StageControlChange` maps CC 13 into the raw Program and returns false:
there is no live publication. Add CC 13 to the canonical product MIDI decoder
and diagnostic parameter classification, but not to the high-cost set. The
Machine 2 experimental decoder remains unchanged because that standalone alpha
does not implement the product Program contract.

## Controlled fixtures

### Exhaustive transform reference

For all 128 CC values and all 128 raw velocity bytes, compare the production
transform with an independent double-precision reference. Record maximum
absolute error and fail above `2e-7`. Also require:

- exact zero and one endpoints for every CC value;
- exact bit identity at CC 64 against the entry normalized float;
- nondecreasing output across raw velocity for every CC value;
- nonincreasing output as CC moves from 0 through 127 for every fixed interior
  velocity; and
- finite bounded output in `[0, 1]`.

### State, identity, and lifecycle

Host regressions must establish:

- CC 0/64/127 map exactly to stored -64/0/+63 and all 128 CC values are
  monotonic;
- invalid stored response values reject `Program` and atomic Performance
  publication;
- immediate and analog-staged control paths leave identical Programs while
  requesting no dirty-Part publication;
- changing CC 13 leaves an active voice bit-identical for every Machine;
- changing it after a recipient is pending changes neither donor fade nor the
  already prepared recipient;
- the following fresh note changes for every Machine at an interior velocity;
- Modaline and Stringline noise seeds remain identical across CC 13 values for
  the same pitch and raw MIDI velocity;
- common filter-contour peak ratio follows transformed rather than raw
  velocity when the filter and contour are enabled; and
- selection, note-off, CC 123, stealing, and exact-zero replacement semantics
  remain unchanged.

### Objective velocity surface

Extend `catalog_velocity_probe` to render CC 13 values 0, 64, and 127 across
the existing nine velocities, one/eight-voice fixtures, four reset Programs,
two-second windows, cleanup, and internal duplicate render. This produces 216
credited rows and 432 actual renders.

The candidate passes only if:

1. every row is deterministic, finite, limiter-clean, starts the requested
   slots, and reaches exact zero after cleanup;
2. CC 64 preserves all 72 entry sample hashes exactly;
3. velocity 127 preserves an exact sample hash across all three response values
   for every Machine and voice count;
4. Modaline, Stringline, and Phasine have zero peak, RMS, or integrated-energy
   reversals in each response curve;
5. Glassine has zero RMS or energy reversals, no more than its one accepted
   single-voice peak reversal, and zero eight-voice peak reversals;
6. for every interior raw velocity, compressed response has peak, RMS, and
   energy no lower than neutral, and neutral no lower than expanded, for every
   Machine and voice count; and
7. the accepted Stringline brightness relation remains orderly at every
   response value.

If the nonlinear Glassine output alone violates directional peak ordering
while prepared friction drive, RMS, energy, stability, and listening remain
ordered, record that clause as failed and reject rather than weakening it after
the run.

### Listener comparison

Add a reproducible host renderer that makes three level-related but otherwise
matched Float32 stereo files. Each file uses one response value and contains,
in announced Machine order, fresh isolated strikes at raw velocities 16, 48,
80, and 112. Each cell starts from a fresh Engine, receives note-off after 250
ms, renders 500 ms, fades only its final 20 ms offline, and is followed by 100
ms silence. Use one shared normalization gain derived from the largest sample
across all three files; never normalize a file or cell independently.

Randomize the A/B/C response order before playback. The listener question is
whether one file clearly compresses the lower and middle strikes upward, one
preserves the accepted neutral response, and one expands them downward, while
all retain each Machine's identity and avoid a random tonal jump, click,
unstable burst, or endpoint-level anomaly. Preference is not required. Failure
to distinguish the response, an artifact, or a broken Machine identity rejects
the control.

### Resource and embedded evidence

Run Release and separate ASan/UBSan suites. Preserve the accepted catalog-level
fixture at neutral and run all response extremes at eight voices. Add a
40-event cheap CC 13 callback batch and an eight-recipient response-plus-note
batch; compare seven alternating entry/candidate runs. Median candidate/entry
limits are 1.03 for stable render, 1.10 for fresh preparation/render and the
response-plus-note callback, and 1.10 against existing cheap CC 14 staging.
No new render call, division, allocation, I/O, lock, exception, or variable
loop is permitted.

Build reproducible `make firmware-usb-boot-sram` and `make firmware-analog`
images, record BIN/ELF/normalized-map hashes, verify QSPI storage and SRAM
execution placement, and compare resolved analog callback calls and division
instructions with entry. Run `make firmware-usb-direct` only as the explicit
D-036 compatibility result; its already known overflow is non-gating.

## Candidate implementation

Candidate `884ce3c` used the declared signed byte at offset one in `Program`,
leaving the host representation at 176 bytes. It evaluated the polynomial once
in `TryPrepareVoiceStart`, passed the transformed drive to all four Machines
and the filter contour, and passed raw normalized velocity separately to
Modaline's noise-seed derivation. The existing four-argument Modaline
preparation API remained an exact-identity wrapper. CC 13 entered the canonical
product decoder as a cheap next-strike control and did not enter the Machine 2
experimental decoder or the render path.

Focused host tests passed before the surface run. The exhaustive 128 by 128
comparison had maximum absolute error `8.1923e-08` against the independent
double reference. Exact endpoints, bit-exact neutral, both monotonic axes,
Program and Performance rejection, immediate/staged convergence, active and
pending ownership, next-strike change across all four Machines, seed identity,
filter-contour drive, Machine-selection retention, and the declared host sizes
all passed. The complete Release suite passed 17/17. These passes establish
that the implementation matched the declared control law; they do not rescue
the failed audible-output surface.

## Controlled response-surface result

A temporary extension of `catalog_velocity_probe` ran the three CC values,
nine velocities, four Machines, and one/eight-voice fixtures twice: 216
credited rows and 432 actual renders. The 249-line raw report is
`/tmp/variasynth-common-velocity-response-rejected-2026-08-03.txt`, 76,936
bytes, SHA-256
`56c60016a09ed2919e89fdaeab76f4c6d879a6137bcbf7ad78201896b20635b8`.
A second complete run produced the same SHA-256.

All 216 rows were deterministic, finite, limiter-clean, started their requested
voice count, and returned to exact zero. Every full-velocity row retained one
sample hash across all three response values. The candidate's no-argument
72-row report was byte-for-byte identical to the detached entry executable's
report, so exact neutral identity passed. Stringline and Phasine passed every
response curve, direction, endpoint, and Stringline-brightness clause.

Three predeclared clauses nevertheless failed:

- Modaline's one-voice compressed curve reversed once in all three measures.
  Velocity 112 measured peak `0.092992403`, RMS `0.012264223`, and energy
  `0.000601645`; velocity 127 fell to peak `0.089794807`, RMS `0.012051003`,
  and energy `0.000580907`.
- Glassine's one-voice velocity-112 directional peak failed: compressed peak
  `0.028490828` was below neutral `0.030385122`, even though compressed RMS
  and energy were correctly higher (`0.009697819` and `0.000376191` versus
  `0.007680618` and `0.000235968`).
- Glassine's eight-voice compressed curve had two peak reversals: velocity 80
  to 96 fell from `0.117429979` to `0.114127845`, and velocity 112 to 127 fell
  from `0.123425439` to `0.121201672`. RMS and energy remained ordered.

**Observation:** Modaline retained its raw-velocity-owned burst exactly as
required, but the compressed amplitude spacing was small enough for the
different deterministic bursts at adjacent raw velocities to reverse peak,
RMS, and energy at the top of the curve.

**Observation:** Glassine's nonlinear friction loop retained ordered RMS and
integrated energy but not ordered instantaneous peak.

**Inference:** one common pre-Machine velocity curve cannot satisfy the frozen
output contract without changing a Machine-specific identity or nonlinear
level relationship. Pitch-only Modaline identity, post-render normalization,
or Glassine-specific compensation would each be a different experiment and
were forbidden here.

## Final disposition

The candidate is **rejected**. The failure occurred before listener, paired
cost/callback, sanitizer, level-extreme, or firmware work, so those gates were
not run. This is the declared early stop, not an infrastructure failure and not
evidence against the already accepted Stringline velocity gesture.

Commit `4dc07fe` reverts `884ce3c` without rewriting pushed history. The
temporary response-probe source was removed uncommitted. Current source has no
CC 13 decoder, Program field, transform, or split Modaline preparation path.
The declaration and this negative evidence remain. Reopening a common Velocity
Response requires a new question and new predeclared contract; it may not
silently weaken the failed peak and monotonicity gates.

## Gate table

| Gate | Final status |
| --- | --- |
| One truthful common meaning | Passed; the common implementation still failed its output contract |
| CC 13 availability | Passed |
| Modaline raw-velocity identity preserved | Passed |
| Exhaustive transform reference | Passed; maximum error `8.1923e-08` |
| Exact neutral render identity | Passed; complete 72-row reports identical |
| 216-row response surface | **Failed** on the three clauses above |
| State and lifecycle ownership | Passed in focused host tests |
| Fixed representation sizes | Host sizes passed; Arm build not run |
| Release and ASan/UBSan | Release 17/17; sanitizers not run after early failure |
| Level, render, preparation, and callback cost | Not run after early failure |
| Reproducible USB/analog `BOOT_SRAM` placement | Not run |
| Three-way listener comparison | Not run |
| Hardware | Out of scope |

## Predeclared decision rule and rollback

The source audit is sufficient to open one candidate implementation. It does
not accept CC 13, change the MIDI reference, or establish an audible result.
Acceptance requires every objective gate plus the listener gate. If the common
meaning, Modaline identity separation, directional output, fixed-size state,
or cost gate fails, remove the candidate source and retain this record as a
negative result. If only the listener gate fails, likewise reject the control;
do not tune Machine calibration or envelope defaults inside this slice.

No source from a rejected candidate may remain. This rule was exercised by
`4dc07fe`. Neither Seed is inventoried, reset, sent MIDI, placed in DFU,
written, captured, or replayed in this
experiment. The polynomial mapping and representation are independently
derived from elementary bounded arithmetic; no dependency or external DSP
material is introduced.
