# Standalone device-authority transport

**Date:** 2026-08-04

**Status:** Passed for connected Standalone read-only authority; VST3 return
path and live hot-unplug observation remain open

**Implementation:**
`6841626969eb3ad12266a946dffe11831fc02fa7`

## Question

Can the intentionally plain JUCE Standalone controller consume the accepted
typed Performance protocol through CoreMIDI, prove the maximum 843-byte
Mac-to-device frame without mutating the instrument, publish only complete
device-authoritative state to its UI, and keep that transport out of the VST3
and audio-render paths?

## Declared boundary

- Seed 1 remained in normal analog mode on its already accepted application.
  No firmware build, DFU entry, reset, QSPI write, internal-flash write, audio
  fixture, or synthesis change belonged to this experiment.
- Bitwig was absent for the final live checks.
- The Standalone wrapper was allowed to open exactly one matching CoreMIDI
  source and destination named `Variasynth Analog`. Ambiguity had to fail
  closed.
- Connection had to perform capability discovery and a complete Performance
  query before displaying authority.
- The maximum outbound proof had to use the same non-mutating unsupported-
  message fixture as the accepted diagnostic: 712 payload bytes, 843 encoded
  SysEx bytes, and the exact `255 / 255 / 255 / 78` CoreMIDI packet layout.
- `Ready` was permitted only after the device returned the expected typed
  `UnsupportedMessage` response at the queried revision with zero rejected
  transfers.
- VST3/test processor instances had to leave the hardware return path closed.
  Ordinary Standalone performance MIDI remained on JUCE's selected default
  output and separate from the typed-state endpoint.
- The work was host/message-thread only and could not enter
  `AudioProcessor::processBlock` or firmware rendering.

## Entry state

Seed 1's accepted state authority was revision `3`, complete-Performance
fingerprint `0xf98e377b`. The installed 179,452-byte analog application has BIN
SHA-256
`a2e469fd2484ec1d8d450e12e261d17dd915725f05187ddf280ba803eeca6a18`,
is stored in QSPI at `0x90040000`, and executes from SRAM under `BOOT_SRAM`.
Its accepted application CRC is `0x1672aa48`.

The CLI diagnostic already proved both directions after replacing CoreMIDI's
unsafe 256-byte split with 255-byte packet boundaries. The JUCE wrappers did
not yet consume that implementation. Pinned JUCE 8.0.12's macOS MIDI-output
implementation still uses a 256-byte SysEx packet size, so routing typed state
through the ordinary JUCE output would have repeated the measured failure.

## Candidate

The accepted CoreMIDI duplex implementation was extracted into one shared
host-only component. It owns one source/destination pair, a fixed four-frame
SPSC receive queue, bounded SysEx decoding, and explicit 255-byte output
packetization. The diagnostic probe and Standalone client now use the same
code rather than maintaining two senders.

Only `JUCEApplicationBase::isStandaloneApp()` creates the state client. On the
JUCE message thread it:

1. opens one unique `Variasynth Analog` source/destination pair;
2. performs capability discovery and a complete authoritative query;
3. sends the maximum read-only inbound probe;
4. publishes revision and complete-Performance fingerprint only after the
   exact typed response arrives with no rejected transfer; and
5. polls endpoint identity every 500 ms after `Ready`, invalidating its local
   revision/fingerprint and returning to bounded discovery if the endpoint
   disappears or changes.

The plain editor adds only device status and a reconnect button. ASCII
punctuation replaced the first build's misrendered Unicode separators. The
VST3 status explicitly says that its device return path is not enabled.

## Objective evidence

Environment:

- macOS 26.5.2, build `25F84`;
- Apple clang 21.0.0; and
- CMake 4.1.2.

Host and wrapper gates:

| Gate | Result |
|---|---|
| Release host suite | 23/23 passed |
| Combined ASan/UBSan host suite | 23/23 passed |
| Release JUCE protocol/processor suite | 2/2 passed |
| ASan/UBSan JUCE protocol/processor suite | 2/2 passed |
| Maximum-frame packetization self-test | 843 bytes as `255 / 255 / 255 / 78` passed |
| Non-Standalone boundary | test/VST processor opened no CoreMIDI state client |
| Release Standalone bundle | built; strict ad-hoc signature passed |
| Release VST3 bundle | built; strict ad-hoc signature passed |
| Source hygiene | `git diff --check` passed; controller source contains no non-ASCII byte |

Release artifact SHA-256 values:

- shared `state_protocol_probe` executable:
  `19cfe6317ebe48ef2a9942b72396b2d02841c9e5eeed33534b5c96470fa6ad4f`;
- Standalone executable:
  `d2f8e98015fd98cc70cda5b6c5c817af53f3e1243e550cfd2af77350105b9ca9`;
- VST3 executable:
  `aeb35b4882566db572916aee2fd75be64fe87cf34b263d955d70910fca7f92be`.

The Standalone UI reached `Ready`, revision `3`, fingerprint `0xf98e377b` in
the connected run. The user inspected the functional stock-JUCE surface,
identified only the Unicode rendering defect in the first presentation, and
accepted the corrected ASCII presentation as fine. After endpoint-presence
polling was added without changing the connection or UI path, the final
Standalone executable remained alive across repeated 500 ms Ready polls and
quit cleanly.

The final shared-transport live probe returned:

```text
MIDI source: Variasynth Analog (CoreMIDI index 2)
MIDI destination: Variasynth Analog (CoreMIDI index 2)
inbound_payload_probe=pass
payload_bytes=712
encoded_sysex_bytes=843
revision=3
performance_fingerprint=0xf98e377b
rejected_transfers=0
```

Revision and fingerprint were unchanged, which is the expected observation
for this non-mutating fixture.

## Disposition

**Passed:** the connected Standalone wrapper now has a real read-only typed-
state transport. It reacquires device authority, proves the maximum outbound
frame before publishing `Ready`, displays only the returned revision and
fingerprint, and shares the already accepted sender with the diagnostic tool.
This closes the prerequisite for beginning the first typed Machine control.

**Inference:** unchanged revision/fingerprint plus the exact typed
unsupported-message response show that the maximum-frame proof did not mutate
Performance state. The implementation boundary and processor regression show
that no state transport is created in VST/test instances and no new code is
render-reachable.

**Unresolved:** bidirectional device responses through Bitwig's VST3 routing
remain unproved and disabled. A physical unplug/replug was not requested in
this run, so live UI observation of the new endpoint-invalidation loop remains
Not run even though the wrapper now polls and clears stale authority in source.
The private SysEx identity, public distribution licence, Developer ID signing,
notarization, installation, styling, preset browsing, and native Novation
mappings remain outside this result.

## Next slice

Expose one existing Machine parameter through the typed Program/Performance
transaction rather than through a new CC-only authority. The Standalone must
derive its control from the queried snapshot, stage a complete candidate,
remain visibly pending until acknowledgement, publish only the acknowledged
revision/fingerprint, and reconcile by complete query after conflict, timeout,
or disconnect. Select and declare the first parameter's audible-transition
law before implementing its widget. Keep the VST3 return path disabled until
its own duplex capability test passes.
