# Seed 1 boot-managed transition — 2026-08-01

**Status:** **Phases A–D complete.** Seed 1 is boot-managed and running the
two-Structure engine on its analog outputs. The declared worst case measured
69% complete callback against a 70% gate. Phase E is undecided.

## Question

Can Seed 1 — the accepted synthesis node, and the only board with analog I/O
wired — be moved to the accepted `BOOT_SRAM` placement and run the
two-Structure engine, without losing the ability to restore its accepted direct
image?

This is the riskiest device operation attempted on this project. It overwrites
the internal flash of the board that carries the accepted analog image, and it
is the first device work on Seed 1 at all. Every prior hardware phase
deliberately protected it.

## Why it is now necessary rather than optional

The two-Structure engine with its control surface **does not fit internal
flash**. Measured:

| Build | FLASH used | Result |
| --- | ---: | --- |
| Two-Structure, no control surface | 129,028 / 131,072 | fits, 2,044 spare |
| Two-Structure with control surface | **131,876 / 131,072** | **overflows by 804 bytes** |

Seed 2 has no codec route, so every measurement so far has been telemetry with
nothing heard. Analog I/O is wired to Seed 1. Both facts point to the same
place: the boot-managed placement accepted under D-019/D-022 must now be used
on the board it was accepted for.

Chasing the 804 bytes is explicitly rejected as a goal. Machines 3 and 4 are
still to come and the margin would be consumed again immediately.

## Identity and controls

- Source: `e4ebc1a`
- Toolchain, libDaisy, and TinyUSB revisions unchanged from the placement work
- Backend/profile: analog codec/SAI, 480 MHz, 48 kHz, 48 frames, Release `-O3`

**Seed 1 recovery payload — the accepted direct image.** Reproducible from
committed source, verified this session by clean rebuild:

| Property | Value |
| --- | --- |
| Command | `make firmware-analog-boost` |
| Bytes | 124,820 |
| BIN SHA-256 | `8a52f10eacf41e2fc1d65f74a248c5968b7f138f707a1b9981732564599e7ad9` |
| ELF SHA-256 | `35b0d40eeb96efe52b1d1a748c3a80b12783edaf46ec501dd88f9d9b79b126c4` |
| Restore path | `make flash-internal` through STM32 ROM DFU |

A copy is also held at `artifacts/seed1-recovery/`, but the copy is a
convenience. **Source reproducibility is the guarantee**, because `artifacts/`
and `build/` are both ignored and can be deleted.

**Daisy bootloader**, already proved byte-for-byte on Seed 2:

| Property | Value |
| --- | --- |
| File | `dsy_bootloader_v6_4-intdfu-2000ms.bin` |
| Bytes | 130,188 |
| SHA-256 | `76296b6bd625e5e5dbeba2431619a0ed90ae2c0a3a99258df00a64a0b8b9ec35` |

**Candidate application — two-Structure `BOOT_SRAM` with the control surface:**

| Property | Value |
| --- | --- |
| Command | `make firmware-analog-boot-sram-two-structure` |
| Bytes | 133,188 |
| BIN SHA-256 | `0f0e15de7b5cbd7183ca727eb501eae2752a319974b8e2ad6a439cf4afcbef6e` |
| ELF SHA-256 | `954c7015dd752da09a5ae5920df88064e755c2eccf90550114ec191eed9fa32c` |
| Normalized map | `6a109d5b4b0aaaa1ce90ea1c283ae72d43a589c302b66bb962b762b11ba52ac4` |
| Attested region | **196,608 bytes — three sectors, not two** |
| Expected CRC | `0x3cc225a2`, CC 92–97 = 66, 34, 75, 8, 102, 3 |

The image now crosses the 131,072-byte boundary, so the attested region grew
from two sectors to three. Any earlier expectation of a two-sector region is
stale and must not be reused.

**Board identities.** Seed 1 normal USB serial
`SEED1-USB-SERIAL`; Seed 2 normal USB serial
`SEED2-USB-SERIAL`. Seed 1's ROM-DFU path and its eventual Daisy-DFU
path and serial are **unknown** and must be observed live, never assumed from
Seed 2's values.

## The witness relationship inverts

Every guarded write so far used Seed 2 as the target and required Seed 1 in
normal mode as the protected witness. **That relationship now reverses.** Seed 2
must be present in normal mode as the witness for every write to Seed 1.

This is a fail-closed property worth stating: if the wrong board is placed into
DFU, the witness it is supposed to provide is absent, and the guard refuses
before any write.

Seed 2 must therefore remain connected and running its Machine 2 alpha
throughout. It is never written during this gate.

## Phases

Strictly ordered, safest first, each recorded before the next begins.

### Phase A — prove ROM DFU on Seed 1, read-only

**No write of any kind.** This is the phase that makes the rest defensible.

STM32 ROM DFU is immutable code in system memory and cannot be erased, so it is
recoverable *in principle* on any board. It has never been *demonstrated* on
Seed 1. Until it is, the restore path is an assumption.

1. Observe both boards normal; record Seed 1's serial and session.
2. On Seed 1 only, hold `BOOT` while tapping and releasing `RESET`, and keep
   `BOOT` held. This selects STM32 ROM DFU — the opposite of the Daisy-DFU
   grace-period sequence used on Seed 2.
3. Require exactly one DFU device, alternate 0, `name="@Internal Flash"`,
   origin `0x08000000`. Record its path and serial.
4. Require Seed 2 present in normal mode as the witness.
5. Plain-reset Seed 1 and require it to return as `Variasynth Analog` at serial
   `SEED1-USB-SERIAL`, still running the accepted image.

**Pass:** ROM DFU entered, target identified, normal operation restored.
**Fail or inconclusive:** stop. Do not proceed to Phase B. Seed 1 stays on its
accepted image and the transition is abandoned rather than attempted blind.

### Phase B — install the Daisy bootloader on Seed 1

Only after Phase A passes.

1. Re-enter ROM DFU on Seed 1 by the same sequence.
2. Preflight the guarded bootloader writer with Seed 1's observed ROM-DFU path
   and serial and **Seed 2's** normal serial as the protected witness.
3. Write, and require the script's byte-for-byte readback to pass. Internal
   flash supports readback, so this is genuine verification, not attestation.
4. Reset and observe the bootloader's grace-period behaviour with no
   application present in QSPI: a pulsing LED, and a Daisy-DFU target while
   `BOOT` is held. Record Seed 1's Daisy-DFU path and serial.

**Pass:** readback identical, grace period observed, Daisy-DFU identity
recorded.
**Fail:** re-enter ROM DFU and restore the accepted direct image with
`make flash-internal`, then stop.

At the end of this phase Seed 1 has **no application**. That is expected and is
the documented no-application behaviour, not a fault.

### Phase C — install the two-Structure application

1. Enter Seed 1's Daisy DFU through the post-reset grace period: tap and
   release `RESET`, *then* press and hold `BOOT`.
2. Preflight the guarded application writer with the candidate's own hash and
   Seed 2 as witness.
3. Write, reset, and require three consecutive `0x3cc225a2` frames on each of
   three independent boots, from a live-derived CoreMIDI source occurrence.

**Pass:** three boots × three matching frames, normal enumeration.
**Fail:** restore per the rollback section.

### Phase D — measure the full matrix, including the worst case

Seed 1 has analog I/O, and the control surface now exists, so for the first time
the **declared worst case is runnable** and the result is audible.

Run against the recorded direct-flash control for this board:

| Fixture | Control render | Control callback |
| --- | ---: | ---: |
| held 1 / 4 / 6 / 8 | 8 / 28 / 40 / 53% | 8 / 28 / 41 / 54% |
| dense replacement | 56% | 56% |
| isolated CC 17, 15 s | 59% | 60% |
| isolated CC 18, 15 s | 57% | 59% |
| **broad CC 17–23, 60 s** | **64%** | **67%** |
| final panic/zero | 1% | 2% |

Then repeat the broad fixture with Parts switched to Modal Body via CC 119, and
record the mixed worst case — which has never been measured on hardware in any
form.

**Gate:** `CC 103` ≤ 70% and `CC 100` ≤ 70% on every fixture, zero fault-counter
movement, clean return to zero.

**Recorded regardless of outcome:** the delta against each control fixture, and
a listener note on the analog output for both Structures. Seed 2 could never
produce sound, so this is the first audible evidence for the two-Structure
engine.

### Phase E — decide the resting state

Seed 1 either stays boot-managed with the two-Structure image, or is restored to
the accepted direct image. That decision follows Phase D's result and the
listener note, and is not predetermined here.

## Rollback

Available at every point, in increasing order of intervention:

1. **Application bad or unwanted:** re-enter Daisy DFU, write a different
   application. The bootloader is untouched.
2. **Bootloader bad, or reverting entirely:** enter STM32 ROM DFU, run
   `make flash-internal` with the exact accepted image `8a52f10e…e7ad`. This
   overwrites the bootloader and returns Seed 1 to its current state.
3. **Anything ambiguous:** stop, record, and change nothing further.

ROM DFU is immutable and cannot be destroyed by any write in this gate, which is
what makes step 2 always available. Phase A exists to prove that claim on this
specific board before relying on it.

## Stop rules

Stop and change nothing further if:

- Phase A does not cleanly enter ROM DFU and return to normal operation;
- more than one DFU device is present at any write;
- Seed 2's normal-mode witness is absent or ambiguous;
- the bootloader readback differs by any byte;
- the application attestation does not match `0x3cc225a2`;
- Seed 1 does not re-enumerate at serial `SEED1-USB-SERIAL`; or
- any LED, enumeration, or counter state cannot be explained.

Gates are frozen here and are not widened after observation. Seed 2 is not
written at any point in this gate.

## Gate disposition

| Gate | Disposition |
| --- | --- |
| Direct-flash overflow establishes necessity | **Passed** (131,876 / 131,072) |
| Recovery payload reproducible from source | **Passed** (clean rebuild matched) |
| Candidate reproducibility | **Passed** (two clean links) |
| Phase A — ROM DFU proved on Seed 1 | **Not run** |
| Phase B — bootloader installed and read back | **Not run** |
| Phase C — application attested over three boots | **Not run** |
| Phase D — full matrix including the broad worst case | **Not run** |
| Phase D — mixed PhaseFold/Modal worst case | **Not run** |
| Phase D — listener note on analog output | **Not run** |
| Phase E — resting state | **Not decided** |

No programming command, reset, DFU entry, or other state-changing device action
occurred while producing this predeclaration.

## Result — 2026-08-01

### Phase A — ROM DFU proved on Seed 1

Entered at path `3-1.1.3`, alternate 0, `@Internal Flash /0x08000000/16*128Kg`,
serial `200364500000`, with Seed 2 present as witness. A plain reset returned
Seed 1 as `Variasynth Analog` at serial `SEED1-USB-SERIAL`, session
`7493215264257`, and a diagnostic read confirmed the engine actually running:
12 complete reports, zero voices, 1% render, every fault counter at zero.
Enumeration alone would not have established that.

**Safety finding.** Seed 1's ROM-DFU serial `200364500000` is *identical* to the
value recorded for Seed 2. The ROM-DFU serial is a generic STM32 value and
**does not identify the board**. Only the USB path distinguishes them, together
with the protected normal-mode witness. Never treat a ROM-DFU serial as a board
identity.

**Passed.**

### Phase B — bootloader installed

Written to `0x08000000` and **byte-for-byte readback passed**. Internal flash
supports upload, so this is genuine verification rather than attestation.

With no application present, a plain reset left the LED flashing quickly and a
Daisy-DFU target present *without* `BOOT` held — the documented
no-application behaviour, waiting rather than jumping.

**Seed 1's Daisy-DFU identity: path `3-1.1.3`, serial `SEED1-DFU-SERIAL`.** Unlike
ROM DFU, the Daisy bootloader serial *is* board-specific — Seed 2's is
`SEED2-DFU-SERIAL` — so the application guard can distinguish the boards by serial.

**Passed.**

### Phase C — application installed

Three independent boots each returned three consecutive matching attestation
frames at Seed 1's exact serial, with no DFU target remaining. Sessions
`7500299362597`, `7501491975486`, `7503617006296`.

**Passed.**

### Phase D — the declared worst case, measured at last

Controls are Seed 1's accepted direct-flash figures.

| Fixture | Render | Callback | Non-render |
| --- | --- | --- | --- |
| held 1 | 8 → **7** | 8 → 8 | 0 → 0 |
| held 4 | 28 → **25** | 28 → 28 | 0 → 3 |
| held 6 | 40 → **38** | 41 → 42 | 1 → 4 |
| held 8 | 53 → **50** | 54 → 56 | 1 → 6 |
| dense | 56 → **53** | 57 → **55** | 1 → 3 |
| isolated CC 17 | 59 → **57** | 60 → **65** | 2 → 8 |
| isolated CC 18 | 57 → **55** | 59 → **62** | 3 → 7 |
| **broad CC 17–23, 60 s** | **65 → 62** | **68 → 69** | **3 → 7** |
| panic/zero | 1 → 1 | 2 → 1 | 0 → 0 |

Zero incomplete reports, zero fault-counter movement, clean return to zero
throughout. Held and dense reproduced Seed 2's two-Structure figures almost
exactly, which is useful cross-board agreement.

**The gate passes at 69% against 70% — one point of margin.**

The pattern is consistent and now measured seven ways: **render improves,
callback worsens, because non-render work roughly doubles to triples.** It is
concentrated in the automation path, where isolated CC 17 took the worst hit at
+5 points of callback.

#### Mixed assignment — the question that was open from the start

| broad worst case | render | callback | non-render |
| --- | ---: | ---: | ---: |
| all PhaseFold | 62% | **69%** | 7% |
| mixed 2+2 | **41%** | **55%** | 15% |

**Mixing Structures is 14 points cheaper on the gate metric, not more
expensive.** All-PhaseFold is definitively the worst case, and assigning Parts
to Modal Body buys headroom rather than spending it. This closes a question that
had been carried as "the real unknown" since the placement work.

Non-render doubles again under mixing, consistent with modal note-starts:
`PrepareModalBodyVoice` performs eight modes of `sqrt`, `exp`, `cos`, and `sin`
in the start path, which lives outside rendering. **Modal voices are cheap to
render and expensive to start.** A dense percussive pattern could therefore be
non-render-bound rather than render-bound — nowhere near binding today, but it
is the mechanism to watch.

#### A defect that only a discriminator caught

The first mixed measurement returned figures *identical* to all-PhaseFold. Modal
Body is roughly 3× cheaper, so render should have fallen; it had not. A held-8
discriminator confirmed it: 51% where four modal voices should have produced
about 33%.

Cause: `midi_event.hpp` carries an allowlist of engine parameter controllers and
CC 119 was absent, so the platform dropped Structure selection before the engine
saw it. **Had the broad fixture been trusted, a "mixed" result that never mixed
would have entered the record.** After the fix, held-8 mixed measured 35%
against a predicted ~33%.

The allowlist entry is gated on the two-Structure build so every production
image stays byte-identical; both the accepted direct image and the production
`BOOT_SRAM` image were verified unchanged afterwards.

#### Listener result — first audible evidence

Seed 2 has no codec route, so nothing had ever been *heard*. Through headphones
in Bitwig the listener reported the instrument sounds good, and specifically
confirmed:

- the filter moving under a sustained PhaseFold chord — continuous control
  working audibly;
- a clean cross-Structure handover mid-arpeggio, described as sounding
  "awesome", with no click; and
- Modal Body **inaudible under a PhaseFold pad**, and reduced to an "extremely
  brief pluck".

That last item is a defect no counter would have shown. Measured on host, Modal
Body was **about 20 dB quieter** than PhaseFold for the same chord and velocity:
RMS −44.9 against −24.6 dBFS. The Structure's own scaling is correct in
principle — it holds injected energy constant as contact time changes — but its
absolute level had never been matched to the other Structure.

Calibration is 6×, chosen from measurement rather than taste. Full RMS parity
needs 10.4× and drives eight-voice peak to 1.26, which would sit on the limiter;
6× lands at 0.729 peak and within about 5 dB of PhaseFold. At the true worst
case — eight voices at velocity 127 — peak is 0.808 and **zero samples of 96,000
exceed the 0.92 limiter threshold**, so the level is clean rather than
compressed.

It is applied in the preparation path rather than inside the Structure so the
standalone Machine 2 alpha keeps its exact installed identity, verified still
reproducing `4c2fe60b…0d2`.

After recalibration the listener confirmed Modal Body is audible against a
layered PhaseFold pad and that the arpeggio has good gain. **The calibration
remains provisional**: it was assessed through a hot Bitwig mix with processing,
which is not a clean monitoring path, and it should be re-evaluated before being
treated as settled.

**Open and untouched:** whether Modal Body reads as a ringing body rather than a
brief strike is a question of `decay_seconds` and `damping_tilt` defaults, not
level, and neither has been changed.

**Also open:** stuck notes were reported twice while switching between MIDI
channels 1 and 2 with the Bitwig arpeggiator. A panic cleared them and no queue
overflow or Part resynchronization was recorded, so the firmware event path
stayed healthy. The likely explanation is note-offs arriving on a different
channel than their note-ons, which is correct MIDI behaviour rather than a
firmware fault — but this is **not investigated** and must not be assumed.

### Phase E — resting state, decided

**Decided on 2026-08-01: Seed 1 remains boot-managed**, recorded as charter
decision D-031. It is required rather than preferred — the two-Structure image
with its control surface exceeds internal flash, so the catalog cannot grow
without it. Reverting would only mean repeating this transition later.

Two consequences are accepted knowingly: the application carries CRC attestation
rather than byte-for-byte readback, and the bootloader does not validate an
application before jumping to it, as the recovery gate demonstrated. The 2000 ms
grace-period bootloader is retained for development because it gives a reliable
window to catch the board in DFU; the pinned 10 ms variant is the candidate for
a product boot time.

Seed 1 is left **boot-managed**, running the level-calibrated two-Structure
image, with Parts 1–2 on PhaseFold and Parts 3–4 on Modal Body. Its accepted
direct image remains reproducible from source and restorable through the proved
ROM-DFU path at any time. Seed 2 was never written during this gate and still
holds its Machine 2 alpha.
