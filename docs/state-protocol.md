# Variasynth state protocol

**Status:** protocol-one reconciliation, firmware publication, and Performance
schema 2 MIDI mapping are installed on Seed 1; durable acknowledgement passes
host/static gates and remains an uninstalled analog `BOOT_SRAM` candidate
**Transport status:** private-development MIDI 1.0 SysEx; the shared CoreMIDI
sender and Standalone read-only authority path are accepted with 255-byte-
aligned packets, while the Bitwig VST3 return path remains open and disabled
**Device status:** Seed 1's installed analog schema-2 image last verified at
revision 1 / fingerprint `0x77c2ade6`; it does not contain the persistent
journal candidate

## Purpose

This protocol is the single typed authority shared by the Standalone editor,
VST3 state-recall surface, future native controller mappings, diagnostic tools,
and the Seed3 application. It transfers complete Program or Performance state;
ordinary note, CC, bend, and pressure messages remain the low-latency
performance adapter.

Version one answers these questions before sound controls enter the editor:

- which protocol and state schema each peer understands;
- which complete resource a request reads or replaces;
- whether an update was based on current authoritative state;
- whether the device accepted the entire update;
- how reconnect obtains the device truth; and
- how malformed, truncated, duplicated, stale, or future data fails.

It does not define visual layout, preset browsing, storage media, host project
files, MIDI transport-stop policy, or a public manufacturer identity.

The host library and JUCE project state reuse the canonical 173-byte Program
and current 708-byte Performance payload codecs, but not the device transaction
frame. They can migrate legacy 704-byte Performance-schema-1 payloads by
supplying the default Part 1/channel 1 through Part 4/channel 4 mapping. `VSL1`
files add library metadata and their own container CRC; JUCE schema 2 stores
one Project Performance with a payload-schema declaration and CRC.
Neither carries a device revision or acknowledgement, and restoring either
forms a local draft rather than device authority.

## State ownership

The device is authoritative while connected. The host may retain a last-known
snapshot for display, but it becomes stale at disconnect and cannot become
current again until capability discovery and a complete Performance query
finish.

Every accepted Program or Performance update carries the Performance revision
on which it was based. The device compares that expected revision before
mutation. A mismatch rejects the whole request with `RevisionConflict`; the
host then queries the complete Performance instead of retrying a blind write.
One accepted Program or Performance replacement increments the revision once.

Program changes affect future starts under the existing Engine contract.
Sounding and pending voices are not serialized and are not rebuilt by a state
query. Pitch bend and Channel Pressure are volatile performance gestures and
are also absent from persisted state.

Under D-039, reset and power loss restore the last explicitly applied complete
Performance on the accepted analog `BOOT_SRAM` path. The application publishes
first at the existing ordered Engine boundary, then main-loop completion writes
and read-verifies one power-loss-safe journal record before sending the
acknowledgement. A host snapshot restored by JUCE remains a proposal: reconnect
still discovers and queries the device and never performs an implicit update.
Names remain host-library metadata and are recovered only by exact content
matching. The journal format and physical QSPI partition are storage concerns,
not additions to the wire schema.

## Canonical state schemas

All integer fields are unsigned little-endian unless explicitly signed. Every
floating-point field is one IEEE-754 binary32 value encoded by bits in
little-endian order. NaN, infinity, negative zero, noncanonical booleans, and
out-of-domain physical values are rejected. Encoding normalizes zero to
positive zero. C++ object padding, enum representation, host endianness, UI
ordering, and `sizeof(Program)` are never serialized.

### Program schema 1 — 173 bytes

The fixed field order is:

1. `structure_id` — one byte, stable values Modaline 1, Phasine 2,
   Stringline 3, Glassine 4;
2. Program `pressure_depth` — binary32;
3. Modaline binary32 fields: `aspect`, `rigidity`, `decay_seconds`,
   `damping_tilt`, `contact_position`, `contact_seconds`, `noise_mix`,
   `level`, `pan`;
4. Phasine binary32 fields: `distortion`, `distortion_floor`,
   `distortion_seconds`, `resonance`, `resonance_ratio`, `attack_seconds`,
   `decay_seconds`, `sustain_level`, `release_seconds`, `level`, `pan`;
5. Stringline binary32 fields: `decay_seconds`, `damping`, `hardness`,
   `pickup_position`, `noise_mix`, `inharmonicity`, `level`, `pan`;
6. Glassine binary32 fields: `aspect`, `rigidity`, `pressure`, `speed`,
   `contact_point`, `damping_tilt`, `decay_seconds`, `level`, `pan`;
7. common output-filter binary32 fields: `cutoff_hz`, `resonance`,
   `contour_octaves`, `contour_seconds`;
8. signed little-endian `key_tracking_q15` — two bytes;
9. signed `response_q7` — one byte in two's-complement representation; and
10. `bypass` — exactly zero or one.

All four Machine payloads are present even though `structure_id` selects only
one. That mirrors the resident Program model and preserves edits when the user
switches away from a Machine and back. Unknown or future fields are not
silently retained by schema 1; a different schema must migrate or reject them.

### Performance schema 2 — 708 bytes

Performance schema 2 contains, in order:

1. four complete Program-schema-1 records for Parts 1–4; and
2. global stereo-motion `mix`, `rate_hz`, and `depth_seconds` as three
   binary32 values; and
3. four one-byte, zero-based MIDI receive channels for Parts 1–4. Each must be
   0–15. Duplicates are valid and intentionally layer Parts.

This is the complete state the current product Engine can publish atomically.
It intentionally does not invent mixer mute, sends, effects, Pattern
assignments, or names that the runtime does not yet own. Adding any such field
requires a new Performance schema.

Performance schema 1 is the legacy 704-byte prefix containing items 1 and 2.
Host project/library decoders accept it only at a declared schema-1 boundary
and migrate its absent channels to 0, 1, 2, 3. Device transactions advertise
and require schema 2 in current source; schema mismatch fails closed rather
than silently guessing on the wire.

## Binary frame

Every logical message uses one bounded binary frame. The frame is independent
of MIDI and may later travel over another reliable byte transport unchanged.

| Offset | Bytes | Field |
| ---: | ---: | --- |
| 0 | 4 | ASCII magic `VSP1` |
| 4 | 1 | protocol major, currently 1 |
| 5 | 1 | protocol minor, currently 0 |
| 6 | 1 | message type |
| 7 | 1 | flags, exactly zero in version 1 |
| 8 | 2 | payload schema version |
| 10 | 2 | payload byte length |
| 12 | 4 | nonzero transaction identity |
| 16 | 4 | frame CRC-32 |
| 20 | 0–716 | payload |

The CRC uses initial and final XOR `0xffffffff`, reflected polynomial
`0xedb88320`, and covers header bytes 4–15 followed by the exact payload. It is
an integrity check for corruption and truncation, not authentication. The
maximum binary frame is 736 bytes.

Frame decoding requires exact length, known message type, zero version-one
flags, supported protocol major/minor, and a matching CRC before any payload is
interpreted. A valid frame with an unsupported state schema receives an error;
a frame whose own boundary cannot be trusted is dropped without state change.

## Message set

| Value | Message | Direction | Payload schema | Purpose |
| ---: | --- | --- | ---: | --- |
| 1 | `DiscoverRequest` | host → device | 0 | Request capabilities and current revision |
| 2 | `CapabilitiesResponse` | device → host | 0 | Declare Parts, voices, Structures, features, schemas, frame limit, revision |
| 3 | `QueryRequest` | host → device | 0 | Query one Program or the complete Performance |
| 4 | `ProgramStateResponse` | device → host | 1 | Return Part index, revision, and one complete Program |
| 5 | `PerformanceStateResponse` | device → host | 2 | Return revision and one complete Performance |
| 6 | `ProgramUpdateRequest` | host → device | 1 | Replace one Program against an expected revision |
| 7 | `PerformanceUpdateRequest` | host → device | 2 | Replace the complete Performance against an expected revision |
| 8 | `Acknowledgement` | device → host | 0 | Echo accepted type/resource and return new revision plus state fingerprint |
| 9 | `ErrorResponse` | device → host | 0 | Echo failed type/resource and return error plus current revision |

The 24-byte `CapabilitiesResponse` carries a feature bitmask. Bits 0--3 are
the required Program/Performance query and update operations; bit 4 advertises
global Panic. Bit 5, `PersistentPerformance`, is optional and means a successful
update acknowledgement is not merely live: the complete Performance has also
been written durably and read back. The controller accepts older schema-2
images without bit 5, retains the discovered bit for operator tooling, and
never represents those images as power-loss-safe. `state_protocol_probe`
reports the distinction as `persistent_performance=0|1`.

Program responses and updates carry one Part index, three zero reserved bytes,
one 64-bit revision, and one 173-byte Program. Current Performance responses
and updates carry one 64-bit revision and one 708-byte Performance. Query payloads
name `Program` or `Performance`; a Program query also names one Part. Reserved
bytes must be zero.

An acknowledgement's fingerprint is the CRC-32 of the complete canonical
708-byte Performance after the accepted update. On the durable analog
candidate it additionally means the same state has been committed to the
journal and read back; a storage failure sends no success and forces reboot
reconciliation. This lets a Program update prove the resulting whole state
without echoing it. Error codes distinguish
unsupported schema or message, invalid payload or resource, revision conflict,
busy, and internal failure. Errors never carry or imply a partial mutation.

## Capability and reconnect sequence

The minimum successful sequence is:

```text
connect
  host   DiscoverRequest(tx A)
  device CapabilitiesResponse(tx A, current revision)
  host   QueryRequest(tx B, complete Performance)
  device PerformanceStateResponse(tx B, authoritative state)
ready
```

The host accepts only responses matching its outstanding nonzero transaction.
Duplicate, delayed, unsolicited, or wrong-type responses cannot advance the
session. Disconnect invalidates every outstanding transaction. Reconnect
always repeats discovery and complete-Performance query, even when a saved host
snapshot has the same apparent revision.

For an edit, the host first constructs and validates a complete candidate,
then sends exactly one Program or Performance update with the authoritative
revision. It publishes the candidate locally only after a matching
acknowledgement and fingerprint. A conflict, mismatched fingerprint, or
interrupted transfer triggers a fresh complete-Performance query.

## Private MIDI 1.0 SysEx envelope

The current local-development carrier is:

```text
F0 7D 56 53 01 <7-bit-packed binary frame> F7
```

`7D` is the MIDI Association special SysEx ID usable for private development;
it is not adopted as a public Variasynth manufacturer identity. `56 53`
(`V`, `S`) isolates this development family, and `01` is the envelope version.
Before any public hardware, plug-in, protocol publication, beta, or sale, the
owner must select and record a permitted public SysEx identity or a different
transport.

Packing is independently specified here: each run of one to seven binary bytes
becomes one prefix byte containing their high bits followed by the same bytes
with bit 7 cleared. Unused high-bit positions in the last prefix must be zero.
Every byte between the envelope header and `F7` is therefore 7-bit clean. The
largest current message is at most 848 MIDI bytes including the envelope.

The macOS sender must preserve the USB-MIDI transport's three-byte event
boundary. CoreMIDI segmentation at 256 bytes was measured passing a 256-byte
SysEx frame and losing a 257-byte frame because the split lands one byte into
the next USB-MIDI event. The accepted sender therefore constructs 255-byte
MIDIPackets. A current maximum frame is packetized exactly as
`255 / 255 / 255 / 83`. Every new sender must prove this packetization or an
independently tested equivalent; successful device-to-host query response does
not prove the host-to-device direction. The accepted Standalone path bypasses
JUCE's 256-byte CoreMIDI SysEx default and uses the same explicit sender as the
diagnostic probe.

The stream decoder owns one fixed 736-byte binary buffer. A new `F0` restarts
assembly, MIDI real-time bytes may be ignored while assembly is active, and a
foreign identity, illegal status, overflow, noncanonical last group,
premature `F7`, CRC failure, or timeout/reset discards the candidate. No
partial frame reaches state validation.

## Publication scope and live controls

The stored Performance is the state this protocol reports and revises. A MIDI
control change is a performance gesture: it moves a Part's live state but
changes neither the stored Performance nor its revision, and a later query
returns the stored values, not the gestured ones.

The two update messages differ in what they publish to the Engine:

- A `ProgramUpdateRequest` republishes **only the Part it names**. The other
  three Parts, the MIDI channel map, and stereo motion keep their live state,
  including any control changes made since they were last published. Editing
  one Part from the controller therefore cannot undo a gesture on another.
- A `PerformanceUpdateRequest` is a load. It replaces all four Programs, the
  MIDI channel map, and stereo motion, and every Part returns to the stored
  values.

In both cases the stored Performance, the revision, and the acknowledgement
fingerprint describe the complete state after the update.

Two rules keep a mis-routed stream from feeding on itself:

- The device never answers an `ErrorResponse` frame, with an error or with
  `Busy`. A host that reflects the device's output back to it ends the
  exchange after one hop. The other device-to-host types still draw
  `UnsupportedMessage` when a device receives them; the controller's
  read-only transport probe depends on that reply.
- The controller plug-in drops device replies (types 2, 4, 5, 8, 9) that
  arrive at its MIDI input instead of forwarding them toward the device.
  Requests and foreign SysEx still pass through unchanged.

A discovery or query that draws `Busy` is repeated by the controller after
100 ms under a fresh transaction, inside the deadline of the first attempt. A
device that stays busy still ends in the ordinary timeout.

These rules are implemented in current source and covered by host
regressions. They are in the image installed on 2026-11-30, which accepted
one Program update from the controller. The rules themselves have not been
exercised on hardware.

## Firmware publication boundary

Parsing, CRC, SysEx assembly, capability handling, and response transmission
remain outside `Engine::Render`. `FirmwareStateAdapter` provides one
fixed-capacity prepared-request slot and one lock-free request/result handoff.
Only one publication may occupy that slot; a request presented while it is
busy receives `Busy`. The host contract still permits only one outstanding
transaction, so a later frame arriving while a response is already on the wire
is discarded rather than interleaved.
The endpoint does not advance its authority or revision while preparing a
candidate. It commits only after the owning Engine context reports successful
complete publication.

The USB backend already owns its Engine from the main loop, so it publishes a
completed frame there. The analog backend stages one `StatePublication` token
in the existing ordered SPSC MIDI stream. The callback flushes earlier staged
controls before the token, publishes the complete Performance or the one
Program a Program update names, and applies later events against the new
state. It remains the only live-Engine writer.
The callback performs no SysEx assembly, CRC, schema decode, response encoding,
USB I/O, allocation, retry, or unbounded loop. One publication counts against
the existing 16-high-cost-event limit.

Both backends retain partial SysEx-output progress and pause diagnostic CC and
QSPI-attestation output while a protocol response is active, so byte streams
cannot interleave. MIDI unmount resets partial receive state. USB-MIDI service
is bounded at 16 event packets per main-loop visit.

The schema-1 firmware implementation is accepted on the analog Seed 1 path.
Queue ownership and old-state/publication/new-state ordering pass host
regressions, and the guarded hardware checkpoint passed response arbitration,
callback load, simultaneous eight-voice MIDI, captured audio continuity,
cleanup, and listener gates. Current schema-2 source additionally passes host
routing, migration, fixed-cost callback, sanitizer, and embedded build gates;
those results do not substitute for a later live hardware checkpoint.

## Protocol acceptance gates

- Program and Performance golden fixtures have exact sizes and stable hashes.
- Every field round-trips without raw-struct serialization.
- Every legal boundary value round-trips; nonfinite, out-of-domain, negative-
  zero, noncanonical boolean, unknown identity, and reserved-byte inputs fail.
- Frame truncation, extension, corruption, wrong magic/version/type/flags, and
  length mismatch fail without mutation.
- SysEx fragmentation, real-time interleaving, foreign identity, restart,
  overflow, and partial transfer are deterministic and bounded.
- Program and Performance updates are whole, revision-checked transactions.
- Stale updates cannot overwrite newer state.
- Reconnect and conflict always reacquire the complete authoritative
  Performance.
- Controller and protocol code allocate no memory and perform no I/O.
- No protocol parser or transfer assembly is reachable from sample rendering.

The host/static implementation passes these gates in
`state_protocol_tests`, `firmware_state_adapter_tests`,
`performance_publication_tests`, `platform_tests`, and
`protocol_session_tests`. The D-039 candidate adds
`performance_journal_tests`, including exact NOR behavior, corruption fallback,
rollover, and every partial body/commit-marker write point. Program schema 1 is
exactly 173 bytes; its four canonical factory CRC-32 values are `c1300e74`,
`a2454d25`, `bdebc846`, and `ac914f4f`. The 708-byte schema-2 fixture with its
declared non-default channel map has fingerprint `b0020e5c`; legacy 704-byte
decode is separately frozen to the default 1--4 map. The tests cover legal field boundaries,
malformed scalar encodings, exact frame length and CRC behavior, 7-bit SysEx
fragmentation and restart, atomic replacement, stale-write rejection,
acknowledgement fingerprints, disconnect, delayed responses, and interrupted-
update reconciliation. They also cover `Busy`, failed Engine publication,
token cancellation, delayed acknowledgement, old/new event ordering, strict
USB-MIDI CIN and padding validation, mailbox ownership, and partial response
writes. Release and combined ASan/UBSan suites pass 24/24.

`state_protocol_probe` is the first duplex CoreMIDI diagnostic. Its default is
read-only discovery plus a complete Performance query against one explicitly
selected device name and occurrence. Its only write mode republishes the exact
queried state behind `--no-op-update CONFIRM_IDENTICAL_STATE`; a timeout causes
reconciliation rather than a blind retry. Its maximum non-mutating inbound
probe freezes the 848-byte request direction and its self-test asserts the
`255 / 255 / 255 / 83` packet layout.

The Standalone controller now consumes that exact duplex implementation on the
JUCE message thread. It requires one unique `Variasynth Analog` source and
destination, completes discovery plus an authoritative Performance query, and
then sends the same maximum non-mutating probe before publishing `Ready`.
Revision and complete-Performance fingerprint are cleared at disconnect and
are not restored until the whole sequence succeeds again. Once Ready, endpoint
identity is checked every 500 ms so a missing or replaced device cannot leave
stale authority displayed. Ordinary performance MIDI remains on the JUCE
Options-selected output and is not conflated with this direct state endpoint.
VST3/test instances do not create the transport.

Seed 1 now runs the exact 179,668-byte analog schema-2 image with BIN SHA-256
`a1f38f70…9c82` and padded CRC `0x9a84a86b`; its last read-only query returned
revision 1 / fingerprint `0x77c2ade6`. The uninstalled persistent analog
candidate compiles and passes placement at 189,200 bytes with BIN SHA-256
`32a9fb35…6c7d` and padded CRC `0xe0720115`. The USB `BOOT_SRAM` feature baseline
also passes at 164,380 bytes. A host eight-Glassine callback screen,
including deferred pressure on all four Parts, measured the state-publication
event at 354.492 ns median and the immediately following render at 7,275.230 ns
median. Those are host causality and bounded-
cost evidence. The live checkpoint then published the identical authoritative
Performance at revision 2→3 while eight voices sounded, retained fingerprint
`0xf98e377b`, measured 57% complete-callback and 37% render load with no fault
movement, and passed objective audio and listener gates. The exact result,
failed-attempt diagnosis, and artifact identities are recorded in the
[Seed 1 checkpoint](experiments/2026-08-04-seed1-state-publication-checkpoint.md).

The connected Standalone schema-1 gate passed historically at revision `3`,
fingerprint `0xf98e377b`, with an 843-byte maximum outbound frame and zero
rejected transfers. The current schema-2 installation and read-only query are
recorded separately in the current handoff. Neither proves durable restore.
The exact wrapper, bundle, sanitizer, and live evidence is recorded
in the [Standalone transport experiment](experiments/2026-08-04-standalone-state-transport.md).
The VST3 return path remains unproved and explicitly disabled. The next state-
authority gate installs the committed persistent candidate once, then requires
one non-default complete Performance and MIDI map to survive reset, USB-power
removal, and Standalone relaunch with identical revision and fingerprint.
