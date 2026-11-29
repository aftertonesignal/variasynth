# Firmware state-publication adapter — 2026-08-04

**Status:** host/static adapter, ordering, failure, bounded-cost, sanitizer,
controller, and accepted-placement build gates passed. The firmware images are
built but uninstalled. Live CoreMIDI round-trip, embedded callback telemetry,
audio continuity, and listener gates are **Not run** because no Seed3 endpoint
was connected.

## Question

Can schema-one complete Program and Performance transactions reach both
production firmware backends without parsing or CRC work in rendering,
without weakening the analog callback's sole-writer contract, and without an
acknowledgement advancing authority before the live `Engine` accepts the
candidate?

## Entry state and boundary

- Local `main` entered at `c864221`, four commits ahead of `origin/main`, with
  the August 4 controller and transport-independent state-protocol work still
  uncommitted in the working tree.
- Program schema 1 was 173 bytes, Performance schema 1 was 704 bytes, and the
  bounded private-development SysEx envelope was already host-tested.
- `protocol::DeviceEndpoint` modeled authority and revision behavior, but no
  platform main loop or callback could publish its candidate into `Engine`.
- `controller::ProtocolSession` modeled reconnect and reconciliation, but no
  CoreMIDI transport existed.
- Seed 1's last documented installed source remained `f396b83`; this slice was
  not authorized to infer or change either board's volatile state.

This slice could add one complete in-memory Performance type, a two-phase
device endpoint, one fixed-capacity request/result handoff, a firmware adapter,
strict USB-MIDI SysEx packet decoding, response arbitration, a diagnostic
CoreMIDI probe, focused host tests, and the minimal firmware wiring needed to
compile both backends. It could not add editor parameters, change any sound,
alter the state schema, flash hardware, install a controller bundle, or claim
live transport merely from a successful build.

## Declared transaction and ownership contract

1. SysEx assembly, frame CRC, schema decoding, validation, capability/query
   handling, and response encoding stay outside `Engine::Render`.
2. Only one host transaction may be outstanding. A request presented while the
   publication slot is occupied receives typed `Busy` and cannot replace the
   staged candidate; a later frame arriving while response bytes are already
   in flight is discarded rather than interleaved.
3. A complete candidate is prepared without mutation. The authority revision
   advances only after `Engine::PublishPerformance` succeeds.
4. USB mode may publish in the same main-loop owner that applies ordinary MIDI.
5. Analog mode must put one `StatePublication` token into the existing SPSC
   event stream. The callback flushes older staged controls before that token,
   publishes exactly there, and applies later notes against the new state.
6. The callback consumes a prepared fixed-size object and reports only one
   success/failure result. It performs no parsing, CRC, USB I/O,
   response encoding, allocation, retry, or unbounded loop.
7. A canceled token, rejected queue push, callback resynchronization, Engine
   failure, disconnect, or malformed packet must leave authority unchanged and
   produce either a typed error or no trusted response as appropriate.
8. A response already in flight owns the MIDI output stream until its full
   bounded SysEx message is written. Diagnostic CC and QSPI-attestation output
   wait rather than interleave bytes.

## Objective gates

1. Complete-Performance publication validates every Program and global motion
   field before mutating Engine state, increments generation once, and does not
   rebuild sounding voices.
2. Tests cover delayed acknowledgement, `Busy`, failed publication,
   cancellation, old-note/publication/new-note ordering, malformed USB-MIDI
   CIN/status/padding, partial response writes, and mailbox ownership.
3. The state-publication event is classified high-cost and preserves the
   analog limits of 40 total and 16 high-cost events per 48-frame callback.
4. A host callback fixture with eight Glassine voices demonstrates bounded
   publication and following render work. This is a causality/cost screen, not
   embedded-load acceptance.
5. Release and combined ASan/UBSan suites pass. The CoreMIDI probe passes its
   loopback self-test.
6. The JUCE controller still passes its two tests, rebuilds both wrappers, and
   retains valid strict ad-hoc signatures.
7. `make firmware-usb-boot-sram` and `make firmware-analog` pass placement and
   resolved-path checks. `make firmware-usb-direct` is recorded as the
   non-gating D-036 compatibility result.
8. A later live run must discover and query one explicitly selected Seed,
   optionally republish only the identical queried Performance behind an exact
   confirmation token, verify the acknowledgement/revision/fingerprint,
   capture backend-specific diagnostics under simultaneous performance MIDI,
   and listen for discontinuity. Until then, hardware status is Not run.

## Implementation result

`engine::PerformanceState` is now the shared complete in-memory state, while
the canonical wire representation remains 704 bytes. `Engine` can validate,
capture, and publish that complete state as one transaction. The endpoint now
separates request preparation from authority commitment. A one-slot lock-free
mailbox has explicit idle, request-ready, consumer-owned, and result-ready
states; it uses no retry loop and holds its result until the producer releases
it.

`FirmwareStateAdapter` joins those two boundaries. USB firmware applies a
completed state frame in its existing main-loop Engine owner. Analog firmware
stages one token in the ordinary ordered event queue; the callback remains the
sole live-Engine writer and the main loop creates the response only after the
callback result returns. One publication counts against the existing high-cost
budget. Both backends limit each main-loop USB-MIDI service to 16 event packets,
retain partial SysEx-output progress, reset protocol transport on MIDI
unmount, and pause diagnostic/attestation output while a state response is
active.

The closeout source review caught one ordering defect before hardware: Channel
Pressure deliberately waits for the next render, while complete publication
clears its deferred mask. A pressure event immediately before the state token
would therefore have been stored but not delivered to sounding voices. The
adapter now publishes only that already-ordered volatile pressure first. A
bit-exact regression compares this path with ordinary render publication and
also proves the pressure gesture is observably different from the untouched
control. The callback benchmark includes deferred pressure on all four Parts.

The CoreMIDI `state_protocol_probe` requires an explicit device-name fragment
and occurrence. Its default operation is discovery plus a complete read-only
Performance query. The only write mode republishes the exact queried state and
requires `--no-op-update CONFIRM_IDENTICAL_STATE`. If that request times out,
the probe queries authoritative state instead of retrying the write.

## Evidence

| Gate | Result | Evidence |
| --- | --- | --- |
| Release host suite | Passed | 23/23 tests, including `firmware_state_adapter_tests` and `state_protocol_probe_self_test` |
| Combined ASan/UBSan | Passed | same 23/23 tests; no sanitizer report; 143.23 s |
| CoreMIDI probe self-test | Passed | `state_protocol_probe self-test: pass` |
| Ordered publication | Passed | note before token renders the old Machine; note after token renders the new Machine; acknowledgement remains delayed until callback result |
| Failure/concurrency | Passed | Engine rejection returns `Internal`; queue cancellation and `Busy` preserve authority and revision |
| Host callback screen | Passed | eight-Glassine state-publication with deferred pressure on all four Parts: event median 354.492 ns; immediately following render median 7,275.230 ns |
| JUCE controller | Passed | 2/2; VST3 executable `55b1329eab86e51a26bc1d42fdaf03cf92f85cf66d53fbbe7425f1d2010e2022`; Standalone executable `a28c635439a7610b66fc5a4f0a924f9a80f6dd012c2b6b17d7875923ad70acf3`; both strict signatures valid |
| USB feature-capacity build | Passed, uninstalled | 165,436-byte BIN `fedd06591d83c49b374e98e937d03d73c3bcfab27e5017430629d2bbfe61b536`; ELF `5360997132c1aba367a459f4a908a6c2c0e0484cdc21ceefe4d1fe19f051556c`; normalized map `00574eb17873e7a9f334a27ffb1f36bbe711486de064235cb29e725a1d61761d` |
| Analog accepted-placement build | Passed, uninstalled | 179,452-byte BIN `a2e469fd2484ec1d8d450e12e261d17dd915725f05187ddf280ba803eeca6a18`; ELF `8280e293924b21d297b9746956ecc7cbd75720db88fe57cef235baa05981bdc0`; normalized map `cfdd0b18bbb16a2ed8cff9822c8a8fcebf50df68e703e28e2d57430a2ec943f0` |
| USB direct compatibility | Failed, non-gating | 164,532 bytes in a 131,072-byte region; overflow 33,460 bytes under D-036 |
| Machine 2 BOOT_SRAM compile | Passed, uninstalled | product-only Panic was guarded out of the shared main; 85,028-byte BIN `ea83e2d6990259b4aa054a5ab81f6316ee162d278dfecec53ed23bbd78f2ca78`; ELF `0fbc46cc280e6e06e8543f67656f8f3ef403aaa6d7279db6ec83e98073a11517`; normalized map `a63ee998fb8500d344c5f82ba547791573a374a19baa113bed5e0aed97464b91` |
| Standalone direct isolation fixture | Failed, informational | no protocol source is compiled into this target; its existing internal-flash layout uses 133,084 bytes and overflows by 2,012 bytes. A boot-managed replacement is unopened. |
| Live endpoint inventory | No target present | no STM32 DFU, Daisy, Variasynth, or Machine 2 USB endpoint; only dormant macOS aggregate-device records were visible |
| Live state round-trip | **Not run** | no Seed endpoint connected |
| Embedded diagnostics/audio/listener | **Not run** | requires the same exact built image to be installed through a separately declared guarded session |

The firmware candidates were built only. They were not packaged, flashed,
CRC-attested on a board, played, or compared with the installed image.

## Observation, inference, and unresolved work

**Observed:** complete state can cross the implemented host, endpoint, mailbox,
Engine, response, and backend compile boundaries while focused regressions keep
mutation and acknowledgement ordered. Both accepted-placement firmware targets
link with the adapter. Machine 2 still compiles without product protocol code.
The direct USB compatibility image and autonomous direct-flash isolation
fixture no longer fit internal flash.

**Inference:** the ownership design is suitable for a live hardware gate. The
bounded host callback measurement and resolved code paths make an embedded
deadline regression unlikely, but they cannot substitute for `CC 103`, `CC
106`, analog `CC 100`, event-service `CC 107`, audio continuity, or listener
evidence on Seed3.

**Unresolved:** live capability/query/update exchange, disconnect behavior on
the actual TinyUSB endpoint, response arbitration under diagnostics, callback
load, note continuity, and the Standalone application's use of this CoreMIDI
transport all remain open. Bitwig's VST3 MIDI return path remains an explicit
capability question rather than an assumed duplex route.

## Disposition and next gate

The **firmware publication adapter is accepted for host/static integration**.
It is not accepted as a hardware transport, installed feature, or audible
change. Do not add editor sound parameters against simulated authority alone.

At the next connected-hardware checkpoint, first inventory Seed 1 in normal
mode and reconcile its installed identity. Build and install one exact guarded
analog candidate only through the Seed3-session procedure, then run the
read-only probe query. If discovery, full-state identity, diagnostics, and
ordinary MIDI remain clean, run the explicitly confirmed identical-state
republish and capture the resulting revision/fingerprint and active-load
telemetry. Only that live gate unlocks Standalone transport integration and
the first typed Machine controls.
