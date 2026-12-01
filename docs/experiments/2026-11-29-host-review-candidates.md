# Source review: host-verified candidates

**Date:** 2026-11-29
**Status:** host candidate passed; **nothing installed on hardware**; every
firmware change below is unverified on a Seed

This source was installed on Seed 1 on 2026-11-30. What that established, and
what it did not, is in
[the installation record](2026-11-30-seed1-candidate-install.md).

Stringline's loop was redesigned later the same day. The built images, test
counts, and `render_demo` hash below describe the tree before that; the
current ones, and everything about Stringline, are in
[the redesign record](2026-11-29-stringline-loop-redesign.md).

## Question

Which correctness, safety, and robustness defects can be found by reading and
host-testing the source, and which of them can be corrected with a regression
that fails on the reviewed revision and passes on the candidate?

No Seed was connected. This record therefore establishes host behavior only.
It makes no claim about render headroom, callback load, level, or sound on
hardware.

## Fixture and gates

- **Source state:** `main` at `05bd62cb2b50` plus the dirty worktree recorded
  by `git status --short` (the owner's in-progress controller and
  documentation edits, and this review's changes).
- **Submodules:** libDaisy `9498417add4a`; TinyUSB `dae3f9a366bf`. Neither was
  modified.
- **Compilers:** Apple clang 21.0.0 for host and controller; Arm GNU Toolchain
  15.2.Rel1 for firmware. JUCE at the pinned revision `29396c22c933`.
- **Method:** each correction carries a host regression. Where the regression
  can be compiled against the reviewed revision it was, and it failed there.
- **Pass:** `make test`, the combined ASan/UBSan host suite, `make
  controller-test`, `make firmware-usb-boot-sram`, `make firmware-analog`, and
  `git diff --check` all succeed with no warning from project source.
- **Not attempted:** any flash, DFU, capture, or listening step.

## Observed

Host and build gates on the candidate:

| Gate | Result |
|---|---|
| `make test` | 24/24 pass |
| ASan + UBSan host suite | 24/24 pass, no report |
| `make controller-test` | 4/4 pass, no project warning |
| `make controller` | VST3 and Standalone bundles build |
| `git diff --check` | clean |

Firmware images, **built only**, never written to a device:

| Target | Bytes | BIN SHA-256 | Reviewed revision |
|---|---:|---|---:|
| `firmware-usb-boot-sram` | 167,652 | `3a305125e21bfe95282c61d4c706890957a7bc4425f1ac99c935700a6bc61eb7` | 164,380 |
| `firmware-analog` (`BOOT_SRAM`) | 192,576 | `54c364066da900032bbdd593a6228dd1eb39e6f17e20cc0393535707168a7ea4` | 189,200 |
| `firmware-machine2-boot-sram` | 86,516 | `eb339b01501aeb292b6acaaef06350742cae1ba57e991e20148ccef683f9c984` | identical |

`make firmware-usb-direct` and `make firmware-standalone` do not link: the
image overflows the 128 KiB internal-flash region by 36,180 and 3,204 bytes.
Both already overflowed at the reviewed revision.

`render_demo` output changed once, at the Stringline tuning correction, to
SHA-256 `b71e2910552635bc0e62f406111800618c8abe989e5b7265cd004fada0468917`.
No later change in this record altered it.

## Corrections

Audible on the instrument once installed:

- **Stringline tuning.** The loop-length calculation ignored the phase delay
  of the damping and dispersion filters, so the string sounded flat by an
  amount that grew with pitch: on the factory Program, −11.5 cents at note 48,
  −22.8 at 60, −44.7 at 72, and −85 at 84. The loop is now shortened by the
  filters' delay at the fundamental. The regression holds every tested
  control corner within 3 cents. Consequence: CC 17 inharmonicity is now close
  to inaudible, because the all-pass that implemented it moved partials by
  less than a cent once the fundamental was corrected.
- **Phasine** resonance above Nyquist no longer silences the voice. A high
  note whose requested brightness exceeded its alias ceiling no longer reads
  each republication of an unchanged control as a brighter gesture.
- **Envelope** slow attacks now run to completion.
- **Glassine** ignores pressure on a stopped voice.
- **Pan** bounds the drift of an interrupted move.
- **Engine** republishes only the live targets a control actually staged, so
  a voice still ringing from a previously selected Machine is not moved to the
  newly selected Machine's level and pan. A non-finite sample, which no
  validated input is known to produce, is dropped before the DC blocker so it
  cannot latch in recursive state.

State protocol and persistence:

- **One-Part publication.** A `ProgramUpdateRequest` now republishes only the
  Part it names. Previously every Program update republished the complete
  Performance, which reverted control changes made on the other three Parts.
  See [state-protocol.md](../state-protocol.md#publication-scope-and-live-controls).
- **Error frames are never answered.** A reflected reply previously drew an
  `ErrorResponse`, which drew another.
- **Journal.** The commit marker is programmed only after the record body
  reads back correctly, and a save that failed after becoming durable can no
  longer tie with a later acknowledged one.
- **USB MIDI.** A single-byte SysEx continuation packet (CIN `0xF`) is
  decoded instead of rejected.

Guarded programming scripts (stub-tested with a substitute `dfu-util`; never
run against a device):

- `flash-internal.sh` refuses an image whose vector table is not a direct
  internal-flash image, and no longer collapses two boards that report the
  same serial into one.
- `program-boot-application.sh` refuses a protected witness that is the DFU
  target.

Controller:

- **Apply** sends every changed Part, one acknowledged Program update at a
  time. It previously sent only the Part on screen and then discarded the
  unapplied edits on the others.
- **Library saves.** Overwrite writes to the file the entry was loaded from;
  the temporary carries no library extension and is verified before it
  replaces the target; a failed save states its reason. Files that are not
  regular files, that claim a Factory or Project identifier, or whose names
  carry display-control characters are refused.
- A `Busy` reply to a pending discovery or query is retried inside the
  original deadline instead of being ignored until timeout.
- `processBlock` no longer allocates for long messages and no longer forwards
  device replies toward the device.
- The editor repaints on change instead of eight times a second.

## Inference

- The Stringline, Phasine, envelope, Glassine, pan, and Engine changes alter
  rendered samples or their timing. Host renders stay finite and bounded and
  the host benchmark shows no eight-voice case slower, but a host benchmark is
  not a device load measurement and says nothing about `CC 103` or `CC 100`.
- The Stringline change raises per-note preparation cost (two `atan2`, one
  `sin`, one `cos`). Preparation is outside sample processing; whether it is
  material on the Cortex-M7 at high note rates is unmeasured.
- Output level was not re-calibrated. The tuning correction changes loop
  length and therefore, slightly, loop energy; D-035 requires an eight-voice
  check before any level is called settled.

## Unresolved

Findings recorded but not changed, because host evidence cannot settle them:

- USB audio: a model of the feedback path predicts a rate error near
  +1,894 ppm. Unconfirmed without a capture.
- QSPI attestation initialization order on the USB boot image.
- Analog resynchronization leaving pitch bend and Channel Pressure at their
  pre-overflow values.
- Stringline CC 17 needs a stiffness model that moves partials without
  detuning the fundamental, or a different assignment. Addressed in source by
  [the loop redesign](2026-11-29-stringline-loop-redesign.md).
- Modaline CC 21 hardness is not level-neutral (about 7 dB at note 36 and
  26 dB at note 72, one voice, host).

## Decision

The candidate is accepted as **source**. It is not an accepted image. Before
any of the firmware changes is called a fix, the next hardware session must:

1. build and install through the guarded targets and record the installed
   identity;
2. hold `CC 103` and `CC 106` at the named eight-voice worst case with 30%
   headroom, and `CC 100` at or below 70% in analog mode;
3. confirm Stringline pitch against a reference across the keyboard and
   listen to CC 17;
4. check limiter engagement and listen at eight voices for every Machine;
5. apply a Program update to one Part while another Part holds a control
   gesture, and confirm the gesture survives; and
6. interrupt a save by removing power and confirm the previous Performance
   returns.
