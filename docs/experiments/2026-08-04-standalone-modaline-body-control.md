# Standalone Modaline Body control

**Date:** 2026-08-04

**Status:** Failed — candidate update passed, exact restore failed

**Candidate source:**
`b9fc909a2d7be354c2af4eadb40c679693c17f18`

## Question

Can the plain JUCE Standalone edit one existing Modaline Machine parameter as
an acknowledgement-gated typed Program transaction, keep the prior device
snapshot authoritative while the request is pending, and restore the exact
entry Performance without adding a new MIDI or firmware parameter path?

## Control contract

- **Name:** Modaline Body.
- **Purpose:** changes rectangular-body aspect ratio and therefore modal
  spacing, from bar-like to plate-like.
- **Owner:** the active Modaline payload in the selected Part's Program.
  Resident inactive Modaline payloads are not presented as another Machine's
  control surface.
- **Unit and range:** dimensionless aspect ratio, linear `0.65–1.85`.
- **Entry value:** Part 1 / Rainplate `0.92`, read from the complete device
  snapshot rather than a controller default.
- **Update law:** next strike. Sounding voices and already prepared pending
  starts retain their original body; the first later start uses the
  acknowledged Program.
- **MIDI relationship:** existing Modaline CC 16 already maps linearly onto the
  same physical field. This work adds no CC, provisional alias, firmware field,
  smoothing route, render cost, diagnostic classification, or persistence
  schema.
- **Transaction:** one complete Program proposal based on the current complete
  Performance revision. The slider is a local draft behind an explicit Apply
  action. It is not JUCE plug-in state and does not become local authority
  before the device acknowledgement and whole-Performance fingerprint return.

## Entry identity to re-establish

Before the first update:

1. Bitwig must be absent.
2. Seed 1 must be normal as the unique `Variasynth Analog` endpoint. No STM32
   ROM DFU or Daisy bootloader DFU target may be present.
3. A read-only query must return revision `3`, fingerprint `0xf98e377b`, and
   zero rejected transfers.
4. The Standalone must report the same revision/fingerprint and show Body
   `0.92` on selected Part 1. Parts 2–4 must disable this first Modaline-only
   control.

The installed firmware remains the accepted 179,452-byte analog application,
BIN SHA-256
`a2e469fd2484ec1d8d450e12e261d17dd915725f05187ddf280ba803eeca6a18`,
stored in QSPI and executed from SRAM under `BOOT_SRAM`, with attested
application CRC `0x1672aa48`. This experiment does not authorize a firmware
build, DFU entry, reset, QSPI write, internal-flash write, or Seed 2 action.

## Static evidence already passed

- Release host suite: 23/23.
- Combined ASan/UBSan host suite: 23/23.
- Release JUCE protocol/processor suite: 2/2.
- ASan/UBSan JUCE protocol/processor suite: 2/2.
- USB and analog `BOOT_SRAM` builds reproduce their unchanged accepted source
  hashes, confirming that the candidate adds no firmware payload.
- Both Release controller bundles build and pass strict ad-hoc signature
  verification.
- The exact opened Standalone executable SHA-256 is
  `a6f01bcac28c35b17bbea96d2c0620620534e981d7ee61c3d83c7ff97808d672`;
  the sibling VST3 executable SHA-256 is
  `094aa9ab896f079f6739b893a04c11357f170a4d0ac956d88fca14913ce19275`.
- Host regressions prove active-Machine selection, finite validation, lower and
  upper physical clamps, immutable authoritative input, complete Program
  proposal, no local publication while pending, and exact acknowledged
  revision/fingerprint publication.
- VST3/test processors expose no device Body state and cannot request its
  mutation.

## Live sequence

The live gate has one candidate edit and one mandatory restore:

1. Query the entry authority read-only.
2. Open the exact candidate Standalone and confirm Part 1 Body `0.92` at
   revision `3` / fingerprint `0xf98e377b`.
3. Set the local draft to `1.70` and press **Apply Body** once.
4. Require a visible pending state followed by Ready at revision `4`, a changed
   fingerprint, and authoritative Body `1.70`. A timeout must become complete-
   Performance reconciliation and must not retry the write.
5. Optionally strike Part 1 before and after to confirm the already accepted
   next-strike musical law. This listening observation is useful but is not a
   new DSP acceptance gate.
6. Set the draft back to exact `0.92` and press **Apply Body** once.
7. Require Ready at revision `5`, fingerprint `0xf98e377b`, and Body `0.92`.
8. Close Standalone and run an independent read-only query. It must return the
   same revision `5`, restored fingerprint, and zero rejected transfers.

No other slider, Part, Machine field, Program, global state, performance MIDI,
or audio fixture belongs to the transaction.

## Failure and restore procedure

- If Apply is rejected locally, make no retry; inspect the selected Part and
  current authority.
- If the update times out, let the wrapper issue its one complete query. Do not
  press Apply again until Ready returns and the actual device value is known.
- If the candidate committed but the wrapper cannot perform the primary exact
  `0.92` restore, close it and query with `state_protocol_probe` to establish
  authority. The ultimate bounded restore is one Seed 1 reset: Program edits
  are volatile, so reset reloads the exact factory Performance including Body
  `0.92`. Query again before declaring recovery.
- Do not flash firmware, enter DFU, reset Seed 2, or use CC 16 as an approximate
  substitute for the exact typed restore.

## Acceptance gates

| Gate | Required disposition |
|---|---|
| Entry identity | Exact revision/fingerprint/Body; no DFU target; zero rejected transfers |
| UI authority | Body derives from queried Part 1 Program; Parts 2–4 disable it |
| Pending state | Prior snapshot remains authority and Apply is unavailable while awaiting the device |
| Candidate acknowledgement | Revision advances once; Body is exactly `1.70`; fingerprint changes |
| No blind retry | Timeout/conflict leads to one complete query |
| Restore acknowledgement | Revision advances once; Body is exactly `0.92`; fingerprint returns to `0xf98e377b` |
| Independent closeout | CLI query matches restored authority with zero rejection |
| Scope | No firmware, DFU, reset, Seed 2, render, or unrelated state change |

## Live evidence

Bitwig was absent and the exact candidate Standalone was the only matching
control process. The ordinary read-only diagnostic command was:

```sh
build/host/state_protocol_probe --device "Variasynth Analog" \
  --device-occurrence 1 --timeout 5
```

It returned:

```text
protocol_ready=1
revision=3
performance_fingerprint=0xf98e377b
rejected_transfers=0
```

The Standalone independently reached the same authority, displayed Part 1
Body `0.92`, and disabled the Modaline-only control on Parts 2–4. The user then
performed exactly one candidate Apply at displayed Body `1.70`. The window
returned Ready at revision `4`, fingerprint `0x954b675e`, and authoritative
Body `1.70`.

The user next performed exactly one restore Apply at displayed Body `0.92`.
The window returned Ready at revision `5`, fingerprint `0x9ef1eefb`, and Body
`0.92`. After acknowledgement, the controller republished the returned
authoritative snapshot into the slider and disabled Apply. The user provided
`Screenshot 2026-08-04 at 23.05.25.png` showing those three values; the Desktop
screenshot was inspected but was not copied into the repository.

The candidate Standalone was closed after its exact PID and executable were
verified. With the controller and Bitwig absent, the independent read-only
diagnostic returned:

```text
protocol_ready=1
revision=5
performance_fingerprint=0x9ef1eefb
rejected_transfers=0
```

No retry, reset, panic, performance note, audio fixture, firmware source
change, DFU entry, flash write, bootloader action, or Seed 2 action occurred.
The installed application therefore remains the declared accepted analog
image. Seed 1's volatile Performance remains at revision `5` / fingerprint
`0x9ef1eefb` at the end of the day.

## Gate disposition

| Gate | Result | Evidence |
|---|---|---|
| Entry identity | **Passed** | Revision `3`, fingerprint `0xf98e377b`, Body `0.92`, zero rejection, Bitwig absent |
| UI authority | **Passed** | Queried Part 1 value shown; Parts 2–4 disabled the Modaline-only control |
| Pending state | **Not run** | Host regression passed, but the transient live pending label was not independently recorded |
| Candidate acknowledgement | **Passed** | One Apply reached revision `4`, fingerprint `0x954b675e`, Body `1.70` |
| No blind retry | **Not run** | Neither update timed out or conflicted |
| Restore acknowledgement | **Failed** | Revision advanced once and displayed Body returned to `0.92`, but fingerprint became `0x9ef1eefb` rather than `0xf98e377b` |
| Independent closeout | **Failed** | CLI confirmed the unrecovered revision `5` / `0x9ef1eefb` authority with zero rejection |
| Scope | **Passed** | Only the two declared Program updates occurred; no firmware, DFU, reset, Seed 2, render, or unrelated state action |

## Conclusion and recovery

The live result supports the acknowledgement-gated transport and device
authority: each Apply advanced the revision exactly once, returned Ready, and
reported zero rejected transfers. It does **not** pass the complete experiment
because the visually restored value did not reproduce the entry Performance.

A host-side numeric canonicalization error beneath the slider's two-decimal
display is the leading hypothesis. It is not yet a confirmed root cause, and
the differing serialized field/value was intentionally not reverse-engineered
on the live device after the user stopped the day's work. The result does not
support a hardware-instability or synthesis-defect claim.

The next hardware action is one Seed 1 RESET with Bitwig and the controller
closed, followed by the ordinary read-only query. Require factory fingerprint
`0xf98e377b` and zero rejected transfers; observe rather than assume the reboot
revision. Do not flash or enter DFU. After recovery, reproduce and fix the
numeric round trip on the host, add a canonical `0.92f` regression, and fold
the correction into a broader functional Machine-editor tranche before the
next consolidated hardware checkpoint.
