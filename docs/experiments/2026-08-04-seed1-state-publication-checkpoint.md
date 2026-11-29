# Seed 1 state-publication hardware checkpoint — 2026-08-04

**Status:** **Passed.** The exact QSPI-stored, SRAM-executed analog candidate
was installed on Seed 1 through the guarded path, CRC-attested, queried, and
given one acknowledged identical-state publication while eight voices sounded.
Backend diagnostics, captured audio, exact-zero cleanup, final attestation, and
the listener gate passed. Two earlier active attempts are retained below: they
exposed and bounded a host CoreMIDI packetization defect, not a firmware or
Seed instability.

## Question

Can the exact analog product candidate containing bounded global panic and the
device-authoritative Performance adapter be packaged without false source
provenance, installed on the permanent breadboard Seed 1 through the guarded
`BOOT_SRAM` path, queried over CoreMIDI, and given one identical-state
publication while eight voices sound without a state error, lifecycle fault,
callback overload, audio discontinuity, or changed Performance fingerprint?

This is an accumulated infrastructure checkpoint. It does not add or retune a
Machine, parameter, factory Program, filter, effect, level, voice count, clock,
backend, boot placement, controller UI, or product-form decision. A pass
unlocks Standalone controller transport and the first typed Machine controls;
it does not itself accept either surface.

## Predeclared identities and entry state

### Repository and candidate

- Product implementation source:
  `c252b544e9c384e2c8bd453ca878dc8932082702`.
- Bounded global-panic source:
  `86c321dc8307ad1f246e6b7e2e0ce79709ddcd1e`.
- Boot-bundle provenance guard:
  `aaefddb46fd64a7dcc4afef8239737384d1d4026`.
- `origin/main` at predeclaration:
  `ae7aa6ca30c0eec3499d2d590572318b7dc74d19`.
- The worktree contains documentation work, but `Makefile`, `firmware/`, the
  boot package/verification/programming scripts, and both submodules are
  clean. A bundle may name only the last commit touching that exact input set.
- libDaisy:
  `9498417add4a4c76bc10737d5e9f43750a4da639`.
- TinyUSB:
  `dae3f9a366bfcddbf9dcf1b48d7500286a849539`.
- Host: macOS 26.5.2, build 25F84.
- Toolchain: repository-local Arm GNU 15.2.Rel1.
- Sample rate: 48 kHz; accepted analog clock: 480 MHz.
- Storage/execution: application stored in QSPI at `0x90040000` and executed
  from SRAM under libDaisy `BOOT_SRAM`. The pinned Daisy bootloader in internal
  flash is not part of this write.

The rebuilt analog candidate must reproduce all of these before packaging:

| Artifact | Declared identity |
| --- | --- |
| BIN bytes | `179452` |
| BIN SHA-256 | `a2e469fd2484ec1d8d450e12e261d17dd915725f05187ddf280ba803eeca6a18` |
| ELF SHA-256 | `8280e293924b21d297b9746956ecc7cbd75720db88fe57cef235baa05981bdc0` |
| normalized map SHA-256 | `cfdd0b18bbb16a2ed8cff9822c8a8fcebf50df68e703e28e2d57430a2ec943f0` |
| attested bytes | `196608` |
| padded-region CRC | `0x1672aa48` |

The bundle does not yet exist. `make boot-pipeline-self-test` must create it
content-addressed by the BIN hash, bind it to the exact committed source and
pinned submodules, reproduce BIN from ELF, and pass the fake preflight, exact
QSPI-address write, wrong-hash, replaced-BIN, duplicate-DFU, wrong-target,
absent-protected-witness, and new dirty-source refusal gates. These commands
must not contact a Seed.

### Live entry inventory

Read-only inventory on 2026-08-04 observed exactly one Seed endpoint:

- product `Variasynth Analog`, VID:PID `cafe:4019`;
- normal USB serial `SEED1-USB-SERIAL`;
- location `0x03113000`, session `13519566086460`;
- one CoreMIDI endpoint named `Variasynth Analog`; and
- no STM32 or Daisy DFU target.

The operator states that this is Seed 1, permanently mounted on the breadboard,
and that it will not move. Its physical identity is not open. Location,
session, endpoint occurrence, and mode remain volatile and are re-derived only
as programming guards, not as renewed board ambiguity.

The last documented installed application remains the factory Performance
bundle/BIN
`cf58e89417b305ee6ee1d7206290bf82622975ab88d642e6d92b080ff0f02510`,
source `f396b83a255242a672f1ece5cfb8d8d7430bd26c`, 153,676 bytes, padded CRC
`0x16f222f8`. Its local bundle passes verification and is the exact rollback
payload. Normal enumeration alone does not prove that installed identity; it
remains historical until the current image or rollback image is CRC-attested.

Seed 2 is absent from the live inventory. Before Seed 1 can be written, Seed 2
must be connected in normal mode as the simultaneous protected-board witness,
using normal USB serial `SEED2-USB-SERIAL`. Seed 2 is not reset, sent
MIDI, placed in DFU, or written during this checkpoint.

Bitwig/DAW activity and the MOTU capture endpoint have not yet been reconciled.
No state query or other MIDI is sent until the operator confirms the DAW is
inactive and the exact endpoint occurrence has been derived again.

## Gates and sequence

### 1. Host package boundary

1. Rebuild `make firmware-analog` and require the exact candidate identities
   above plus the accepted SRAM/DTCM/DMA/backup placement checks.
2. Require clean current firmware inputs and declared bundle source
   `aaefddb46fd64a7dcc4afef8239737384d1d4026`.
3. Run the full boot-pipeline self-test and independently verify the resulting
   content-addressed bundle and manifest.
4. Reverify the exact rollback bundle before any live write.

Any byte, CRC, source, submodule, placement, profile, or refusal mismatch stops
before DFU.

### 2. Guarded installation

1. Require Seed 2's exact normal serial as the protected witness and no other
   unexpected Seed endpoint.
2. The operator places only Seed 1 into Daisy DFU. Derive its live DFU path and
   require serial `SEED1-DFU-SERIAL`; require exactly one intended Daisy DFU target.
3. Run `program-boot-sram` once in preflight-only mode. It must name the exact
   bundle, `sram` layout, `analog` product mode, QSPI address `0x90040000`, live
   Seed 1 path/serial, and Seed 2 normal witness without invoking a writer.
4. Only after the preflight passes, run the same guarded transaction once with
   the exact confirmation token. No bootloader or internal-flash write is
   permitted.
5. The operator resets Seed 1 once into normal mode. Re-derive normal identity
   and require `Variasynth Analog`, `cafe:4019`, and Seed 1's normal serial.
6. Require three complete matching attestation frames for `0x1672aa48`. This is
   in-application CRC attestation, not QSPI readback verification.

Failure before a write leaves the installed application unchanged. Failure
after a write uses the verified factory bundle through the same guarded QSPI
path. If the application cannot enumerate, recovery is immutable ROM DFU to
restore the pinned Daisy bootloader followed by Daisy DFU to restore the
verified application; application CRC cannot replace that recovery route.

### 3. Passive backend and read-only state

With Bitwig inactive:

1. Capture at least six complete analog diagnostic reports over eight seconds.
   Require zero backend mismatches, incomplete reports, active voices, queue
   overflow, callback misses, numeric faults, and lifecycle faults. Analog
   `CC 100` and `CC 103` must remain at or below 70%; `CC 106` must not move.
2. Stop the diagnostic receiver before the state exchange.
3. Run one default `state_protocol_probe` query against the exact endpoint.
   Require `protocol_ready=1`, zero rejected transfers, and record the returned
   revision and complete-Performance fingerprint. The query may not mutate the
   device.

A query timeout, malformed response, nonzero rejected-transfer count, or
unexpected fingerprint/revision behavior stops before publication.

### 4. Ordinary active path

Run the accepted synchronized capture runner, never three independent terminal
commands, with analog diagnostics and the plain MOTU 828 input ready before
MIDI. The exact sender is `midi_probe --hold-seconds 8 --held-voices 8`, whose
fixed notes are channels/notes `1/48`, `2/36`, `3/67`, `4/72`, `1/60`, `2/43`,
`3/74`, and `4/79` at its fixed velocities. Capture for 12 seconds with at
least eight complete reports.

Require observable active voices, clean final panic/zero state, no diagnostic
fault movement or backend mismatch, `CC 100` and `CC 103` at or below 70%, no
`CC 106` movement, finite audio with no full-scale sample, and no unexpected
listener distortion, dropout, or lifecycle artifact. This confirms ordinary
MIDI and capture before state-output arbitration is added.

### 5. Active identical-state publication

Before this phase can send MIDI, add and host-test one synchronized fixture;
independent `midi_probe`, `state_protocol_probe`, diagnostic, and capture
commands are not accepted evidence. After diagnostic and audio readiness, the
fixture must:

1. query and retain one authoritative complete Performance;
2. send four-Part all-notes-off, wait 250 ms, and start the same eight fixed
   held voices as the ordinary fixture;
3. keep them active for 2.25 seconds;
4. publish exactly the queried Performance once, using an explicit active-test
   confirmation distinct from the idle no-op token;
5. require the acknowledgement before holding for another 3.0 seconds;
6. send bounded four-Part panic and allow 2.0 seconds for exact-zero cleanup;
   and
7. preserve complete diagnostic, state, MIDI, audio, and exact-command/hash
   artifacts from one 12-second run.

The authority revision must advance by exactly one, the complete-Performance
fingerprint must remain identical, and no timeout recovery or rejected
transfer is allowed. Diagnostic reports may be delayed while the bounded SysEx
response owns the output stream, but they may not be malformed, interleaved,
mislabelled, or fall below eight complete reports. Active voices must be
observed both before and after acknowledgement. The same load, fault, finite
audio, full-scale, cleanup, and listener gates from the ordinary fixture apply.
The listener question is narrow: was there any click, dropout, level/timbre
change, note restart, or other audible boundary at publication?

### 6. Closeout

After a pass, take a fresh receive-only passive diagnostic proving zero active
voices and no fault movement, then one three-frame CRC check. Record every raw
artifact SHA-256, observation, inference, unresolved item, and gate disposition
in this document. Do not call the adapter hardware-accepted if the active
publication phase is not run or is inconclusive.

## Stop rules and disposition vocabulary

- **Pass** requires the exact package, installation, three-frame CRC, passive
  diagnostic, read-only query, ordinary active capture, synchronized active
  identical publication, final zero/CRC, and listener gates.
- **Partial** may credit a completed earlier phase but does not unlock editor
  parameters or call the hardware transport accepted.
- **Inconclusive** retains the image only by an explicit operator decision and
  names the missing evidence.
- **Fail** stops on wrong identity, unguarded or ambiguous target, source or
  byte mismatch, state/protocol error, load above 70%, fault movement,
  incomplete cleanup, non-finite/full-scale audio, or a confirmed audible
  publication boundary.

No threshold is weakened after observation. An orchestration defect is fixed
and the exact failed fixture rerun; another fixture cannot attest it by proxy.

## Execution and evidence

### Host package phase — passed

The predeclaration was committed alone as
`f10f53b303ab2f5b2f5d823ff9edc6f51c627905`. With the declared firmware input
paths clean, this command passed:

```sh
make boot-pipeline-self-test \
  APPLICATION_SHA256=a2e469fd2484ec1d8d450e12e261d17dd915725f05187ddf280ba803eeca6a18
```

The rebuild reproduced 179,452 bytes, the declared BIN, ELF, and normalized-map
hashes, entry `0x2401cbfd`, vectors `0x24000000`, text `0x24000298`, data
`0x20000000`, BSS `0x20005c00`, 16-byte DTCM attestation state at `0x200128f4`,
16,384-byte DMA state at `0x30000000`, and 12-byte backup state at
`0x38800000`. The package manifest records firmware source
`aaefddb46fd64a7dcc4afef8239737384d1d4026`, the pinned submodules, 196,608
attested bytes, and CRC `0x1672aa48`.

The self-test passed content integrity, ELF/BIN binding, fake no-write
preflight, one exact fake `0x90040000` write, wrong-hash, replaced-BIN,
duplicate-DFU, wrong-target, absent-witness, and dirty-current-source refusal
paths. The candidate bundle then passed an independent verification. The exact
factory rollback bundle `cf58e894…2510` independently passed verification with
source `f396b83`, 153,676 bytes, and CRC `0x16f222f8`.

No command in this phase sent MIDI, reset a board, entered DFU, invoked a real
DFU writer, or changed either Seed. At this phase boundary Seed 1 therefore
remained in normal mode on its last documented factory image; the hardware
execution below begins only after this independently passed package boundary.

### Guarded installation — passed

Seed 2 was connected in normal mode as the protected-board witness:

- product `Variasynth M2 Alpha`, VID:PID `cafe:401a`;
- serial `SEED2-USB-SERIAL`;
- location `0x03114000`; and
- session `13772508767584`.

Only Seed 1 entered Daisy DFU. The live target resolved to path `3-1.1.3` and
serial `SEED1-DFU-SERIAL`, with exactly one intended Daisy DFU target and Seed 2's
normal-mode witness present. The no-write preflight named the exact
`a2e469fd…6a18` bundle, `analog` product mode, `sram` layout, and QSPI address
`0x90040000`. The guarded write then programmed exactly 179,452 bytes to that
address. It did not write the bootloader or internal flash.

After one operator reset without holding BOOT, Seed 1 returned as:

- product `Variasynth Analog`, VID:PID `cafe:4019`;
- serial `SEED1-USB-SERIAL`;
- location `0x03113000`; and
- installed-session `13787512513502`.

Three receive-only frames matched padded-region CRC `0x1672aa48`. This proves
the bootable application attested the QSPI-stored payload; it is not QSPI
readback verification. Seed 2's identity and session remained unchanged.

### Passive entry and authoritative query — passed

With Bitwig inactive, the analog receiver completed ten reports with zero
backend mismatch, incomplete report, active voice, queue activity, voice
steal, callback miss, numeric fault, or lifecycle fault. Peak complete-callback
and render load were both 1%. The first read-only state query then returned:

- `protocol_ready=1`;
- revision `1`;
- complete-Performance fingerprint `0xf98e377b`; and
- `rejected_transfers=0`.

The query did not mutate authority.

### Ordinary eight-held-voice control — passed

The synchronized ordinary fixture wrote
`artifacts/seed1-state-publication-a2e469fd/ordinary-eight-held`. Fourteen
complete analog reports observed all eight voices. Peak non-render,
complete-callback, and render load were 19%, 57%, and 37%; queue depth and
applied batch peaked at eight; voice steals and every fault counter remained
zero.

The MOTU capture contains exactly 576,000 frames in 1,125 512-frame callbacks.
It has zero timing gaps, null callbacks, capture overflows, non-finite samples,
or full-scale samples. Left/right peaks were `0.022462` / `0.011808`; maximum
callback-boundary deltas were `0.000944` / `0.001856`; no boundary exceeded
0.02, 0.05, or 0.10. The listener reported that the four Parts were difficult
to distinguish because some envelopes were fast, but that the result sounded
okay. This is a qualified ordinary-path listener pass, not a level or Program
retuning decision.

### Two failed active attempts — safely recovered and not credited

The first synchronized active fixture used tool source `91b1f2d` and timed out
before the identical Performance could be acknowledged. Bitwig was open and
continued to inject MIDI; the later diagnostic showed active traffic and
increasing steals. Bounded panic recovered the instrument, but the run is
contaminated and supplies no acceptance evidence.

Bitwig was then closed and a fresh passive diagnostic was clean. The exact
active fixture timed out again at the same point. Bounded panic again recovered
to zero voices with clean faults. A read-only reconciliation after both
failures still returned revision `1` and fingerprint `0xf98e377b`. The update
had therefore not reached device publication: this was not a lost
acknowledgement, callback rejection, mailbox failure, changed authority, or
unstable Seed state.

The runner terminated its capture children when the MIDI sender failed, so
both failed directories retain the command and cleanup transcript but contain
zero-byte diagnostic/audio summaries and no WAV. That is a separate
evidence-retention defect in the runner and remains open.

### CoreMIDI boundary diagnosis and correction — passed

A new read-only inbound probe sent a syntactically valid but semantically
unsupported message and required the typed `UnsupportedMessage` response. It
cannot alter Performance state. Boundary testing found:

| Probe payload | Encoded SysEx | Result |
| ---: | ---: | --- |
| 0 bytes | 29 bytes | response received |
| 64 bytes | 102 bytes | response received |
| 128 bytes | 176 bytes | response received |
| 192 bytes | 249 bytes | response received |
| 198 bytes | 256 bytes | response received |
| 199 bytes | 257 bytes | timeout |
| 256 bytes | 322 bytes | timeout |

A one-shot packet larger than 256 bytes and CoreMIDI's asynchronous SysEx API
both reproduced the failure. The transport boundary was host-to-device only:
the device's ordinary 843-byte query response had already proven the reverse
direction. CoreMIDI's 256-byte segmentation ends one byte into a three-byte
USB-MIDI SysEx event, so the Seed never receives a valid complete frame.

Commit `f9be89fa14e30d582a8bb92d557c183761f535c6` changes the probe sender to
construct packet lists in 255-byte chunks, preserving USB-MIDI's three-byte
event boundary. The exact maximum 843-byte frame is now `255 / 255 / 255 / 78`.
The self-test asserts that layout. Release remained 23/23; the focused and full
state-tool sanitizer runs passed with macOS leak detection disabled because
that sanitizer feature itself is unsupported on this host. The corrected
maximum read-only 712-byte payload / 843-byte SysEx probe returned in under one
second at revision `1`, fingerprint `0xf98e377b`, with zero rejected transfers.

An idle identical-state publication then passed, advancing revision `1` to
`2` while retaining fingerprint `0xf98e377b`, with no timeout recovery and no
rejected transfer. A follow-up read-only query confirmed revision `2`.

### Synchronized active identical publication — passed

The original declared active fixture was rerun, not replaced, with Bitwig
inactive and the corrected sender. Its artifacts are under
`artifacts/seed1-state-publication-a2e469fd/active-identical-publication-transport-fixed`.
The fixture:

- queried revision `2` and fingerprint `0xf98e377b`;
- started the declared eight notes and held them for 2,250 ms;
- published that exact Performance once and received its acknowledgement;
- retained all eight notes for another 3,000 ms;
- sent global panic and allowed 2,000 ms for cleanup; and
- completed at revision `3`, unchanged fingerprint `0xf98e377b`, zero timeout
  recovery, and zero rejected transfers.

A follow-up query independently confirmed revision `3`. Fourteen complete
analog reports had zero mismatch or incompleteness, observed eight active
voices, and measured 19% non-render, 57% complete-callback, and 37% render
load. Queue depth peaked at 13 and applied batch at eight. Every fault counter
started and ended at zero. The reported steal maximum of 82 was cumulative
entry history from the contaminated Bitwig attempt and did not move during the
accepted run.

The capture contains 576,512 frames across 1,126 512-frame callbacks
(12.010667 seconds). It has zero timing gaps, null callbacks, capture
overflows, non-finite samples, or full-scale samples. Left/right peak was
`0.022463` / `0.011802`, RMS was `0.001407` / `0.002353`, maximum within-
callback delta was `0.002292` / `0.002774`, and maximum callback-boundary
delta was `0.000959` / `0.001881`. No boundary exceeded 0.02, 0.05, or 0.10.
The operator replayed the exact WAV twice and concluded that it “sounded stable
and good.” No audible publication boundary was identified.

### Closeout — passed

The final receive-only diagnostic completed ten reports at zero active voices,
1% maximum callback/render load, zero non-render work, and no fault movement.
Queue-depth 13 and steal-count 82 remained cumulative historical maxima rather
than new activity. Three final receive-only frames matched CRC `0x1672aa48`.
Seed 1 remained normal on the accepted candidate and Seed 2 remained untouched.

## Artifact identities

The successful ordinary fixture records these SHA-256 values:

| Artifact | SHA-256 |
| --- | --- |
| `audio.wav` | `6b8f06e5d502f78e2524e5c0cb9f566cad16df3b86660ad32ac11b5ec9f78362` |
| `audio.wav.callbacks.csv` | `22373e668d5a1e3cfea1ddd8ef756c337308daa3ea7520d1698183172eb448cd` |
| `audio-summary.txt` | `b319bf627bc2db09342c2936cfd29368b9609e1faa641e58b4b825ba262ffad3` |
| `diagnostic-raw.log` | `2247be9d92ead749f06861c6e267aecfb51f092a03209c92355cc0848cefa79ba` |
| `diagnostic-summary.txt` | `c95ade6737b723ac2b14cb7b815462839e0512a83009c92355cc0848cefa79ba` |
| `midi-summary.txt` | `20f74def2eb0c46514350f05b7ead428ef948ff6ab96996e47128da8af6ec35c` |
| `run.txt` | `0b8c4b5f9f3020ff522092844748904baa66a797907003459de88b0444041419` |
| `sha256.txt` | `93d32f5813fc7520771344871a466a6a61cf01e00ff7bd4a97dcfa9dffd6d3dd` |

The accepted active fixture records:

| Artifact | SHA-256 |
| --- | --- |
| `audio.wav` | `0931d8c988ca883aecf5bb1be47dcefd5e823884976878ff22ad5db2c51c11c7` |
| `audio.wav.callbacks.csv` | `98f77c04565e61e338f6970acf1224ba1bb8f54140d136bf5a5c86bfc55ade91` |
| `audio-summary.txt` | `707f9365326d7fe88848b111ddc52fc6b8aa5d7f323508adbd68d68dde065494` |
| `diagnostic-raw.log` | `1d123d4d5ad17e0b0723e55520b5ae34bdbcd0338419b07f15dd712f054de1d2` |
| `diagnostic-summary.txt` | `eb6a1ea1056774ee5f599f8f09c8858b704f481bb1503d6e010020fd6917780e` |
| `midi-summary.txt` | `d184ab79c9e546ea479cfd9a982daebe40cf837c1eccc99afa633c7b10638d07` |
| `run.txt` | `f0e2569b4aac8d9cdc8575503e4470138825bfb8c1151bf1028b1f6f0fcf2fee` |
| `sha256.txt` | `bd917fc92e8056e1375fe61c928f7a8b564e1f889881c555d6d0d8b5a4a77632` |

Supporting and closeout artifacts are:

| Artifact | SHA-256 |
| --- | --- |
| `passive-entry-diagnostic.log` | `3568801971212dfd3e1a13e323b530ec2e43ac84b143b3072a9ba70ab3c4a67a` |
| `post-bitwig-passive-diagnostic.log` | `fcfd852225fd16b2a45cf25f18a62c53745d09d4d30520fbf36343fa2fbeeeb7` |
| `failed-active-post-panic-diagnostic.log` | `b5f9a2164f619f5f73f804e26c35da790a83a2e11986fb186ecddcfa9902029d` |
| `clean-rerun-post-panic-diagnostic.log` | `c28b6303e38aee2e6def05ed92e0fbb9d270ee6a4c9b0c4b446d21483b2d5a9c` |
| closeout `diagnostic-raw.log` | `905096a890c445e603fda4e98a222f7efe02c38a2a8d7cb94f667f22ea2cfed9` |
| closeout `diagnostic-summary.txt` | `b274ee292a68b1890414b3110356cfd9067ab27752f8d7f58f6be83929f9bce4` |
| closeout `qspi-attestation.txt` | `ed41677116ff4b96e404827cc5f0afbe083dc4f164a7a5408d39b9af0ac6b84b` |
| closeout `sha256.txt` | `c2863616f0f8e929ce27627efa55319ec8940c6c4006c5bcb82baab1c4a7d70e` |

## Gate disposition

| Gate | Result | Evidence |
| --- | --- | --- |
| Exact package and rollback | Pass | Reproduced candidate identities; both bundles independently verified |
| Guarded QSPI application write | Pass | One intended Daisy DFU target, protected Seed 2 witness, exact address and bytes |
| Installed identity and three-frame CRC | Pass | Seed 1 normal identity; three `0x1672aa48` frames |
| Passive analog backend | Pass | Ten complete reports, zero voices/faults, 1% callback/render |
| Read-only authority query | Pass | Revision 1, fingerprint `0xf98e377b`, zero rejection |
| Ordinary eight-voice path | Pass | 14 reports, 57% callback, 37% render, clean audio and qualified listener result |
| Synchronized active publication | Pass | Revision 2→3, identical fingerprint, acknowledgement, eight active voices |
| Active audio continuity | Pass | No gaps/faults/full-scale samples or objective boundary; listener pass |
| Panic and passive cleanup | Pass | Exact cleanup, zero final voices, no fault movement |
| Final application CRC | Pass | Three final `0x1672aa48` frames |
| Seed 2 isolation | Pass | Normal identity/session unchanged; never reset, sent MIDI, or written |

## Observation, inference, and unresolved work

**Observed:** the exact firmware state adapter published one identical complete
Performance under eight active voices, acknowledged revision `3`, preserved the
whole-state fingerprint, remained below the declared embedded limits, produced
continuous finite audio, cleaned up to zero, and retained the installed CRC.

**Inference:** the two earlier timeouts belonged to the host sender's 256-byte
CoreMIDI segmentation. The exact 256/257-byte boundary, unchanged device
revision after both failures, maximum-frame success after 255-byte alignment,
and subsequent pass of the original active fixture jointly exclude a continuing
firmware-publication or Seed-stability explanation for those failures.

**Unresolved:** the failed-fixture runner must retain receiver summaries and
audio when its sender exits unsuccessfully. The JUCE controller transport must
adopt and prove 255-byte-aligned CoreMIDI packetization or another tested
equivalent; a framework default may not be assumed safe. Bitwig's bidirectional
VST3 return route remains unproved. Private SysEx ID `0x7d` remains blocked from
public product use. The cumulative steal maximum of 82 belongs to the earlier
Bitwig-contaminated run; the accepted run showed no movement but did not erase
that diagnostic history.

## Final disposition

**Pass.** The Seed 1 state-publication hardware checkpoint is accepted. It
unlocks connecting the corrected duplex CoreMIDI transport to the Standalone
JUCE controller and then exposing the first typed Machine controls. This result
does not accept a controller UI, a Bitwig VST3 return path, a public SysEx
identity, a level change, a new synthesis feature, or a product-form pivot.
