# Variasynth architecture

**Status:** canonical four-Machine Performance, configurable four-Part MIDI
map, global Panic, typed state protocol, and firmware publication adapter are
installed on Seed 1; durable last-Performance storage passes host/static gates
and remains an uninstalled hardware candidate
**Initial implementation:** 2026-07-29
**Last updated:** 2026-08-15

## Evidence boundary

Variasynth is one 48 kHz, four-Part instrument for a Daisy Seed3. Four MIDI
Parts share eight preallocated physical voice slots. The catalog is complete
under D-034 and the canonical product `Engine` renders only Modaline,
Stringline, Phasine, and Glassine. PhaseFold was retired under D-033; it is not
a product identity, source dependency, controller path, test fixture, or build
target.

Seed 1 runs the accepted 179,668-byte analog Performance-schema-2 application,
BIN `a1f38f70…9c82`, stored in QSPI for SRAM execution. Its last verified boot
attested padded CRC `0x9a84a86b` and its read-only protocol state was revision
1 / fingerprint `0x77c2ade6` with no rejected transfer. The installed image
contains the four canonical Factory Programs, configurable MIDI receive map,
accumulated Channel Pressure, filter key-tracking and response, Stringline
velocity relationships, channel-independent global Panic, and complete state-
publication seam. It does not yet contain the persistent journal described
below. Seed 1's exact installed image and live-session boundary are
operational state, recorded in the dated installation records under
`docs/experiments/`. Derive live state before any later hardware claim.

The analog prototype proves codec output and a bounded DMA/MIDI execution
model. Its solderless, unbalanced signal path is not production analog-quality
evidence. Seed 2 remains a separate Machine 2 alpha and possible future
effects/master node; it does not replace synthesis on Seed 1.

## Product model

A **Structure** is the fixed synthesis topology and physical voice state. A
**Machine** is that Structure presented through a curated musical parameter
surface. Version-zero `Program` state contains one selected Structure tag and
one typed payload for each catalog member. All payloads are resident so the
C++14 object lifetime is ordinary and deterministic; only the tagged payload
is interpreted.

| ID | Machine | Topology | Lifecycle | Sounding-voice control |
| ---: | --- | --- | --- | --- |
| 1 | Modaline | eight-mode struck body | natural ring-out | live CC 7/10 and CC 24/25; next-strike CC 14/15 and CC 26/27 |
| 2 | Phasine | phase-warp oscillator and transient spectral envelope | gated | live CC 7/10, CC 16, Program CC 31 + Channel Pressure, and CC 24/25; next-strike CC 14/15 and CC 26/27 |
| 3 | Stringline | excited delay-loop string | natural ring-out | live CC 7/10 and CC 24/25; next-strike CC 14/15 and CC 26/27 |
| 4 | Glassine | friction-excited six-mode body | gated | live CC 7/10, CC 16, Program CC 31 + Channel Pressure, and CC 24/25; next-strike CC 14/15 and CC 26/27 |

Identity `0` is invalid and reserved. It cannot silently become another
Machine. The compiled Factory Performance is Rainplate/Modaline on Part 1,
Tautwire/Stringline on Part 2, Prism Knock/Phasine on Part 3, and
Frostbow/Glassine on Part 4. These provisional names are not serialized in
`Program`. CC 119 selects an ordinary Machine default for future notes; it does
not restore a Part's factory boot Program. The accepted representatives are
38, 64, 90, and 116. The full mapping and ranges live in
[midi-control-reference.md](midi-control-reference.md).

Phasine and Glassine are both gated. Phasine's default sustain is zero, so it
usually behaves as a short synthetic strike, but raising sustain makes its gate
observable. Glassine's defining behavior is continuous friction excitation
while held. Modaline and Stringline ignore ordinary note-off and free their
slots when modeled energy decays.

Stringline gives repeated strikes at one pitch one stable deterministic noise
identity. Velocity owns two coherent next-strike gestures instead: its existing
linear excitation amplitude and
`programmed_hardness * (0.35 + 0.65 * normalized_velocity)`. Maximum velocity
therefore preserves the Program's full hardness; softer strikes lengthen and
low-pass the bounded pluck contact. This relationship is prepared before the
slot starts and adds no work or mutable state to the per-sample delay loop.

## Host controller boundary

The first host surface is a pure MIDI controller, not a software copy of the
synthesizer. `Variasynth Control Dev` is built as a JUCE VST3 MIDI effect for
placement before Bitwig's Hardware Instrument and as a Standalone wrapper that
uses JUCE's selected default MIDI output. It maps channel-voice input to one
selected destination Part, owns repeated note instances in fixed storage, and
performs old-Part CC 123 cleanup before committing a live route change. Late
note-offs for the canceled route are consumed rather than reassigned.

The editor separates two different identities. The stable host parameter
`route_part`, displayed as **Target Part**, chooses which Program one plug-in
instance edits and which mapped channel that instance emits. The complete
Performance owns the actual device receive map: one channel from 1--16 for each
Part, with reset defaults 1--4 and duplicates allowed for intentional layers.
Changing the selected Part therefore does not edit the map.

Routing is not placed in the application header. The header carries product
identity and status only. The compact vintage display is a two-page Patch /
MIDI Map surface; opening MIDI Map presents all four Part, channel, Machine,
and Patch rows together. A map edit stages one complete Performance proposal.
The Standalone can commit that proposal through the acknowledged device path.
The VST3 can recall and route through its local Project Performance, but its
device-return/write path remains closed; it must not claim that one Bitwig
instance has changed the live instrument.

Its JUCE plug-in state schema 2 contains the target Part plus one exact
canonical 708-byte Project Performance with declared payload schema and CRC.
Route-only schema 1 migrates to the factory Performance. The host chunk remains
distinct from device authority: restoring it creates a local draft and never
implies a query, acknowledgement, or device write. The current editor is an
original code-native surface over the canonical Program model: a persistent
four-Machine catalog, three parameter-family cards, a Patch/Performance
library, and one complete acknowledgement-gated draft. It exposes all
twenty-nine Machine and ten common Program fields without turning JUCE state,
artifact metadata, or widget order into another musical-state schema.

With no device authority, the editor remains interactive as a local project
draft. Edits are recalled through host project state but cannot enable Apply or
emit a device transaction. A successful Standalone query replaces them with
complete device truth. The VST3 return path remains closed, so project recall
is never represented as device control or device-state return.

## Typed state-protocol boundary

Program schema 1 serializes a complete resident `Program` field by field in
173 bytes, independent of the 176-byte padded C++ layout. Performance schema 2
contains all four Programs, the global `StereoMotionProgram`, and four
zero-based MIDI receive-channel bytes in 708 bytes. Performance schema 1's
704-byte payload remains readable by host/project/library migration and gains
the default 1--4 map. Pitch bend, Channel Pressure, voices, pending
replacements, and rendered history remain volatile. A versioned binary frame
adds exact length, transaction identity, and CRC-32; its current private
carrier is bounded 7-bit MIDI SysEx.

The device is authoritative while connected. Every replacement names its
expected Performance revision and publishes only as one complete transaction.
A stale revision rejects without mutation. A valid acknowledgement returns the
new revision and a fingerprint of the complete 708-byte state. Disconnect,
conflict, a mismatched fingerprint, or an interrupted update causes a complete
Performance query; the controller never retries a blind stale write.

Under D-039, the analog `BOOT_SRAM` candidate extends that acknowledgement
contract to durable state. The complete acknowledged Performance—not names or
live gestures—is written fieldwise into a two-sector QSPI journal after Engine
publication and read back before the acknowledgement enters USB MIDI. On boot,
the highest valid generation becomes both Engine and protocol authority. An
empty journal selects the compiled Factory Performance; an interrupted or
corrupt newest record selects the preceding valid record. Host project recall
remains local and reconnect still queries this restored device truth.

Current source implements the host authority as two transport-independent
fixed-storage models, `protocol::DeviceEndpoint` and
`controller::ProtocolSession`, plus `FirmwareStateAdapter` at the Engine
boundary. The endpoint prepares a complete candidate without advancing its
revision. A one-slot lock-free request/result handoff transfers that prepared
candidate to the Engine owner; authority commits only after successful Engine
publication.

USB firmware publishes in its existing main-loop Engine owner. Analog firmware
places one `StatePublication` token into the ordinary ordered SPSC event stream,
so the callback remains the only live-Engine writer and notes on either side of
the token observe the correct old/new Program. Parsing, CRC, schema decoding,
USB I/O, and response encoding remain outside the callback. One publication is
high-cost and counts against the existing callback limit. Diagnostic and QSPI-
attestation output wait while a bounded state response is in flight.

The CoreMIDI `state_protocol_probe` provides read-only discovery and complete-
Performance query by default. Its explicitly confirmed write mode republishes
only the exact queried state and reconciles after timeout instead of retrying.
The installed schema-1 image accepted a maximum 843-byte host-to-device frame
with explicit `255 / 255 / 255 / 78` CoreMIDI packetization. The schema-2
candidate expands the maximum to 848 bytes and is host-verified at
`255 / 255 / 255 / 83`; it is not yet a live hardware result. The Standalone
wrapper uses the same bounded sender for complete Program and Performance
proposals plus full-query reconciliation. The VST3 wrapper does not open
hardware state I/O. The complete contract and acceptance boundary are in
[state-protocol.md](state-protocol.md).

## Runtime flow

```text
complete state SysEx
            |
            v
 main-loop assembly / CRC / schema validation / prepared request
            |
            +---- USB: publish in main-loop Engine owner
            |
            +---- analog: one ordered StatePublication token
                         callback publishes complete Performance
            |
            v
 callback/main-loop result -> endpoint revision commit
            |
            +---- accepted analog candidate: main-loop QSPI journal + readback
            |
            v
 bounded SysEx reply

Bitwig MIDI, or the JUCE controller's selected Target Part
            |
            v
all-channel MIDI decode and current Performance channel-to-Part mask
            |
            +---- USB/standalone: immediate ordered composition
            |
            +---- analog: bounded SPSC event queue
                         40 total / 16 high-cost per 48-frame block
            |
            v
 four raw Part Programs + volatile pressure + future-strike pitch bend
            |
            +---- staged controls, then at most one publication per dirty Part
            |
            v
 note-specific PreparedVoiceStart
            |
            v
 deterministic shared allocator ---- eight fixed VoiceSlots
                                            |
                                            v
                       one selected mono Structure per slot
                                            |
                                            v
                         common equal-power per-voice pan
                                            |
                                            v
                         common stereo per-voice output filter
                                            |
                                            v
                  stereo accumulation in stable slot order
                                            |
                                            v
                              fixed 0.24 headroom gain
                                            |
                                            v
                       one global exact-dry stereo-motion Block
                                            |
                                            v
                       5 Hz DC block + bounded soft limiter
                                            |
                      +---------------------+------------------+
                      |                                        |
                      v                                        v
              USB UAC2 packet queue                    codec/SAI DMA block
```

The backends own different clocks, but each performance frame is rendered
exactly once. A future simultaneous-output mode must fan out one render through
bounded buffering. Calling `Engine::Render` separately for USB and codec would
advance the performance twice and is prohibited.

## State ownership and preparation

Each Part owns:

- its raw typed `Program`;
- a future-strike 14-bit pitch-bend value;
- one volatile seven-bit Channel Pressure value; and
- no mutable oscillator, resonator, envelope, smoothing, or transition state.

`TryPrepareVoiceStart` validates the selected payload and derives immutable,
note-specific coefficients before a slot starts. Trigonometric, exponential,
square-root, and other expensive preparation belongs here. It captures the
selected payload's user level separately and prepares the concrete Structure
at unity user level, preserving fixed Structure calibration while giving the
physical slot one common gain target. It also prepares the Program's common
equal-power pan vector, the note's immutable filter key ratio and tracked
cutoff, damping, exact wet/bypass target, captured output response, and
velocity-shaped contour ratio, decay ratio, and duration count. Contour
activity is derived from nonzero duration rather than stored as a separate
flag. A prepared start is copied as a complete value into the slot boundary;
it is never gradually rebuilt from rendering.

Each `VoiceSlot` owns one resident instance of all four concrete voices but
processes only the selected one. Envelopes, resonator states, delay indices,
modal energy, the common level smoother, equal-power pan trajectory, stereo
output-filter integrators and coherent live trajectory, mutable filter-contour
state, and replacement state stay inside the physical slot. One Program-owned
pressure depth relates the Part's volatile source to typed destinations.
Phasine's brightness offset/target pair coherently combines live CC 16 with
that source and depth on its existing five-millisecond trajectory. Glassine
combines live CC 16 with the same source and depth into one clamped physical
friction-force target; its per-voice current moves on the existing 45 ms
contact-acquisition coefficient. Neither is a shared mutable Part trajectory.
A fresh start initializes level, pan, filter, and any held typed pressure
destination directly at target and, when enabled, starts its note-owned contour
at the exact prepared peak. Later CC 7, CC 10, and CC 24/25 changes traverse
their accepted five-millisecond trajectories; CC 14/15 and CC 26/27 changes
affect the next strike only. Level zero silences output without terminating the
physical voice, while exact filter bypass returns dry samples bit for bit,
cancels any running contour, and retains exact-zero filter state plus the
captured key ratio and response.
Stringline's bulk delay storage is caller-owned: `EngineStorage` contains eight
distinct 4 KiB, 32-byte-aligned zero-initialized lines, exactly 32 KiB in BSS.
The global stereo-motion Block follows them with two 512-sample rings, exactly
4 KiB. `EngineStorage` is therefore one 36 KiB, 32-byte-aligned BSS object.
This keeps all bulk all-zero delay storage out of initialized engine data.

`PerformanceProgramAssignments` is a trivially copyable four-Program snapshot.
`PerformanceState` adds the global `StereoMotionProgram` and one zero-based
MIDI receive channel per Part. It is the complete in-memory publication type
shared by Engine and protocol code. Publication validates every Program,
motion field, and channel before copying any state, so an invalid whole
assignment rejects atomically. One accepted complete publication increments
generation once and changes future starts, the global motion target, and the
receive map. A Part whose channel changes receives Part-local All Notes Off and
has bend/pressure reset before the new map becomes active, preventing old
ownership from surviving where later note-offs cannot reach it. Unchanged
Parts retain their active and pending voices.

## Allocation and note ownership

Every Part owns one receive channel from MIDI channels 1–16. Reset maps Parts
1–4 to channels 1–4. A channel may address no Part, one Part, or several layered
Parts; the lookup is one fixed four-Part mask. Note pairing remains
Part-qualified after routing: a note begun through one channel is not released
by a note-off on a different channel unless both channels resolve to the same
Part at their respective event boundaries. Global CC 120 remains independent
of the map.

The allocator is deterministic:

1. use the first inactive slot;
2. replace the requesting Part's oldest releasing slot;
3. replace the oldest releasing surplus slot from another Part;
4. let an underrepresented Part take the oldest slot from the most populated
   donor Part, provided that donor retains at least one;
5. otherwise make the requesting Part pay with its own oldest slot;
6. use the oldest remaining surplus slot; and
7. only as a final fallback, use the globally oldest slot.

This lets one Part borrow all eight voices while idle Parts are absent, yet
prevents a busy Part from casually erasing the last voice of every represented
Part. The canonical Engine contains one policy statement body, directly covered
by the host fairness and routing regressions.

Changing a Bitwig track's raw MIDI channel while notes are active can still
orphan ownership because later note-offs use the new channel. The controller's
Target Part router cleans its previous mapped channel before switching, but a
track that bypasses it must stop and send CC 123 on the old channel or use the
global/four-Part cleanup. Publishing a new device map separately releases each
Part whose assignment changed. Closing Bitwig did not reliably clear the
2026-08-03 reproduction; explicit cleanup did, confirming that the board was
responsive and that the fault was route ownership rather than allocator
corruption.

## Voice lifecycle and replacement

None of the four product Machines has a compatible state-continuous retarget.
Every occupied-slot replacement uses the same bounded seam:

1. retain only the newest pending start for the selected slot;
2. render the old source through a 48-sample smoothstep fade to exact zero;
3. stop the old concrete voice;
4. commit the pending source if its lifecycle still permits it; and
5. render the new source alone through a 48-sample fade-in.

The seam never renders a ninth voice and adds at most one millisecond on each
side of the exact-zero boundary. A pending natural-tail Modaline or Stringline
start commits even though it has no gate. A pending gated Phasine or Glassine
start cancelled by note-off or Part panic before commit does not sound.
A pending source also retains its own captured level, prepared pan vector, and
prepared filter target, including its immutable contour. Live publication for
that pending Part updates only the accepted live level/pan/filter target before
commit; later CC 26/27 changes do not rewrite the already prepared note. A
cross-Part donor's smoother, pan, filter, or contour state does not become
recipient state.

Ordinary note-off releases only the oldest matching active gated instance.
Repeated same-note instances therefore release in deterministic age order.
CC 123 is lifecycle all-notes-off for one Part: it immediately stops natural
tails and requests release from gated voices. It is not a global hard mute and
does not promise instant silence while a release tail remains.

CC 120 is the separate global hard-panic contract in current source. It is
decoded before the four-Part channel bound, cancels every pending start, rejects
new starts for one 48-sample smoothstep, and fades the complete post-motion
stereo result to exact zero. At that boundary it stops every physical voice and
clears the stereo-motion delay and DC histories. It preserves all Programs,
Performance generation, raw parameters, and the selected motion target. Its
fixed 4 KiB history clear is bounded render work and remains subject to the
normal callback gate before hardware acceptance.

Pitch bend affects future starts only for all four Machines. A ringing physical
voice keeps the coefficients prepared when it was struck.

## Rendering contract

`Engine::Render` clears the caller's fixed frame buffer, accumulates active
slots in stable slot order, applies the output stage once per frame, updates
diagnostics, and refreshes active-voice counts. The analog production callback
always requests 48 frames.

Everything reachable from rendering is bounded and allocation-free:

- at most eight physical slots;
- fixed 8-mode Modaline and 6-mode Glassine loops;
- fixed-size Stringline ring indexing and four fixed dispersion sections;
- no heap allocation or deletion;
- no locks, exceptions, logging, USB calls, filesystem access, or blocking I/O;
- no unbounded loop; and
- no runtime transcendental in a per-sample Structure loop.

The common level coefficient is prepared once during slot initialization.
Stable rendering adds one multiply per output channel. A moving target adds
one bounded first-order scalar update and comparison, then returns to the
stable block path at exact convergence. It adds no division, transcendental,
allocation, call into a backend, or change to physical voice termination.

Every concrete product Structure produces one duplicated mono sample. The
physical slot applies a common equal-power pan vector before the output filter,
level, and replacement gain. A fresh voice begins directly at its prepared
target. A live CC 10 change rotates the two gains coherently over exactly five
milliseconds: the target sine/cosine is prepared outside sample processing,
and the per-sample path contains only bounded multiply/add rotation plus one
fixed counter. It snaps to the exact prepared vector after 240 frames at
48 kHz. Independent left/right gain smoothing is prohibited because it would
lose the unit-power trajectory. Pan changes no excitation, amplitude envelope,
gate, release, natural termination, or allocator state.

The common output filter is a linear trapezoidal-integrated two-pole
state-variable Block after each concrete Structure and before common level and
replacement gain; its reset response is exact low-pass. Stable exact bypass
retains the original Structure-hoisted block loops and performs no filter
arithmetic. Stable engagement uses cached coefficients and no division. During
a five-millisecond live trajectory, one shared physical `g`/damping/wet
position is advanced and dependent coefficients are recomputed coherently with
one bounded division per active slot/sample. No transcendental is reachable
from its sample recurrence. Negligible integrator residue flushes to zero
before becoming subnormal.

Common CC 14 stores bipolar key tracking in the existing `OutputFilterProgram`
padding as Q1.15. Values 0, 64, and 127 mean -100%, exact neutral, and +100%.
At note start, the physical cutoff is the raw base cutoff multiplied by
`2^(tracking * (note - 60) / 12)` and then clamped to the accepted frequency
domain. Neutral tracking and reference note C4 take an exact-one path. Each
fresh or pending note captures that ratio in its existing prepared filter state;
active or already pending voices are immutable under later CC 14 changes. Live
CC 24/25 recompute the physical target for each current and pending note using
its captured ratio, at most sixteen logical targets across the fixed pool. Key
tracking therefore adds bounded note/event preparation but no sample-loop work.

Common CC 15 stores a signed Q1.7 response coordinate in the remaining
`OutputFilterProgram` padding. Values 0, 64, and 127 map to exact low-pass,
band-pass, and high-pass. The state-variable recurrence already computes band
and low for each channel; high is `input - damping * band - low`. Intermediate
values linearly interpolate low–band or band–high after that one unchanged
state update. Each fresh or pending note captures its response in existing
prepared and physical-filter padding. A later CC 15 cannot rewrite a sounding
voice, donor fade, or already prepared recipient. Live CC 24/25 and the
velocity contour continue to move the same poles and state, while response
selects the output. Exact bypass retains the coordinate for re-engagement.
Stable low-pass adds only the response check; band, high, and intermediate
responses add bounded post-recurrence arithmetic with no new state, division,
transcendental, allocation, or call.

The note-triggered filter contour multiplies the live prewarped-cutoff base by
one prepared, velocity-scaled bipolar ratio trajectory. Positive depth starts
bright and decays down; negative depth starts dark and rises to the base. Its
per-voice recurrence is fixed multiplication plus a bounded remaining-sample
counter. At the rounded declared 60 dB duration it snaps exactly to the base
and deactivates. While active it reuses the same coherent coefficient
reconstruction and bounded division as live cutoff motion. All `powf`, `expf`,
`sinf`, `cosf`, clamping, and contour-ratio division used to prepare an enabled
note occur in bounded note-start preparation. CC 27's exponential MIDI range
conversion performs its separate `powf` during bounded event staging. Neither
path enters the sample recurrence. The contour owns no amplitude, gate,
release, or termination state.

The resolved Cortex image in the convergence record inlines `Engine::Render`
into the analog callback and adds no steady-render function calls. Note-start
preparation can call `powf`, `expf`, `sinf`, `cosf`, and `sqrtf`, but it is
bounded high-cost event work outside the steady sample loop. Exponential CC
range conversion can call `powf` during ordered event staging. Output-filter
preparation can call `sinf` and `cosf` at note start or once per dirty Part;
neither call is inside its sample recurrence. The response selector is inlined
after that recurrence: the accepted entry and response candidate each contain
22 existing callback-region divisions and the same four call targets, so CC 15
adds neither a division nor a call.

Existing per-sample divisions are explicit and domain-bounded, not absent:

- Phasine's two phase-warp denominators stay positive because its shaped value
  is clamped below one;
- Glassine divides by `1 + relative_velocity²`;
- Stringline excitation divides by a prepared sample count clamped to at least
  one; and
- the output limiter divides only in its over-threshold branch by a positive
  `0.08 + excess` denominator.

Stringline clears, once at activation, the cells of its 4 KiB line that the
new loop can read before it has written them: as many as its delay, and never
more than the line. A fresh note can perform that bounded clear during event
application; a pending Stringline replacement can perform one at its exact
render-boundary commit. It is never a per-sample clear, and the activation and
replacement costs have dedicated host controls.

Stringline's loop coefficients are prepared once per note and never move while
the note sounds. Its all-pass sections have unit gain at every frequency and a
coefficient validated inside the unit interval, its one-pole has unit gain at
zero frequency, and its scalar gain is at most `0.99995`, so the loop gain is
below one at every note and setting.

The engine and every Structure's output run at 48 kHz. One Structure contains a
slower loop: Stringline runs its delay loop at 24 kHz for notes below G1
(MIDI 31), whose period does not fit the 1024-sample line, and rebuilds the
48 kHz output with a four-point cubic. The loop is linear, so the lower rate
creates no alias inside it; what the interpolation leaves above 12 kHz is
measured in
[the redesign record](experiments/2026-11-29-stringline-loop-redesign.md).
D-040 accepts a linear lower-rate loop inside a Structure as a permitted rate
change beside selective oversampling. That record is host evidence only; load
on a Seed and the sound of the octave are unmeasured.

After accumulation, each channel is multiplied by 0.24. One global
`StereoMotion` Block then processes the post-headroom stereo mix before the
5 Hz DC blocker and soft limiter above magnitude 0.92. Its two 512-sample
feed-forward rings use a 6 ms centre tap, 0–3 ms quadrature modulation, and at
most 50% wet with no feedback. Stable reset dry returns the post-headroom input
bits unchanged, skips ring and sine-table access, and advances phase once per
block. Engagement captures 433 exact-dry frames before the first delayed read;
one coherent 20 ms trajectory moves mix, rate, and depth. The fixed tail reaches
exact zero within 433 frames after exact-zero input. The effect owns no Part,
voice, gate, release, termination, allocator, or replacement state.

Output level is accepted at eight voices, never inferred from one. Limiter
engagement and listening are required alongside measurements because three
catalog Machines previously shipped with wrong relative level without changing
render telemetry. Stereo motion also passes its accumulated analog hardware,
eight-voice load, exact-capture listening, and final-reset gates.

## Controls and publication

CC 7 and CC 10 are common live level and equal-power pan across Machines. CC 14
is common next-strike output-filter key tracking; CC 15 is common next-strike
low–band–high response. CC 24/25 are common output-filter cutoff/bypass and
bounded resonance. CC 26/27 are common next-strike filter-contour depth and 60
dB decay time. CC 28/29/30
are global stereo-motion mix, rate, and depth. CC 31 is one Program-owned
bipolar depth from volatile Part Channel Pressure to typed Phasine brightness
and Glassine bow-force destinations. CC 18/74 is the main Machine-specific time
sweep. Other controller slots are analogous musical roles rather than a claim
that the underlying parameters are identical.

Outside analog batching, `ControlChange` composes the Part state immediately.
In analog mode, `StageControlChange` applies events in queue order, returns a
dirty-Part bit for common CC 7/10, common CC 24/25, typed CC 16, and Program CC
31, and the callback publishes each dirty Part once before rendering. Channel
Pressure itself is an ordered high-cost event that stores one Part byte and
marks one Engine mask. Multiple values for a Part coalesce; the final byte is
published through the fixed eight-slot pool once at the immediately following
`Render` boundary before its first sample. A same-boundary dirty-Part
publication may perform that work earlier and clears the mask, so it is still
at most once. The callback also marks
one separate global dirty flag for CC 28–30 and drains that flag once after all
ordered events. CC 7/10 and CC 24/25 reach every active and pending voice owned
by that Part; typed CC 16, Program CC 31, and pressure reach current and
pending Phasine or Glassine voices owned by that Part according to each
resident tag. CC 14/15 and CC 26/27 are complete when stored in the Program and
affect only a later prepared start, never an active or already pending voice.
CC 28–30 never visit a Part or voice: channels
1–4 address one shared target and the final ordered event wins. Immediate and
staged paths are regression-tested to converge on the same final Part/global
state and audio.

Channel Pressure is application-volatile state outside `Program`. It resets to
zero, persists across future Program/Machine selection, NoteOff, and CC 123,
and cannot gate, release, terminate, retune, allocate, or restart a voice. A
held value is applied directly when a fresh or pending Phasine or Glassine
start commits. Subsequent Phasine changes use the existing five-millisecond
brightness trajectory and retain the prepared alias ceiling. Subsequent
Glassine changes use the existing 45 ms contact-acquisition coefficient, stay
inside the prepared 0–1 pressure and friction-force bounds, and do not retune
or reshape the body. Modaline and Stringline are bit-exact under pressure.

CC 31 is stored once at the Program mapping layer. Values map piecewise from
-0.75 at zero through exact neutral at 64 to +0.75 at 127; its reset default is
+0.35. Selecting another Machine for future notes does not detach the
relationship from an already sounding Phasine or Glassine voice. Invalid
inactive payload data fails closed at its typed receiver rather than reaching
another Structure.

CC 7 remains stored in the selected typed Machine payload. This is a live
common gain publication, not yet a top-level persisted `Performance` mixer
fader. The distinction matters when future Performance state is designed.

CC 10 likewise remains stored in the selected typed Machine payload. Values
map from hard left through centre to hard right using the common sine/cosine
equal-power law. This is live physical-voice state, not a pan modulation route
or a top-level persisted Part mixer control.

The output filter is instead stored once as common `Program` state. CC 24
values 0–126 map exponentially from 40 Hz to 18 kHz; value 127 is exact dry
bypass. CC 25 maps damping from `sqrt(2)` to `0.5`, equivalent to Q about
0.707–2. Resonance remains stored while bypassed. This common Block does not
change a concrete Machine's oscillator, exciter, resonator, or note lifecycle.

CC 14 maps piecewise from -100% at value 0 through exact neutral at value 64
to +100% at value 127 around reference note C4. It is next-strike state: later
CC 14 does not retune a sounding or pending filter. Live cutoff, resonance, and
bypass changes preserve the ratio captured by each note, and a contour remains
relative to that tracked base. Bypass cancels contour activity but retains the
note's ratio for later live re-engagement.

CC 15 maps piecewise from exact low-pass at value 0 through exact band-pass at
64 to exact high-pass at 127. Intermediate values are a linear response morph
with no hidden gain normalization. It is next-strike state: later CC 15 does
not change a sounding or pending filter. Live cutoff, resonance, bypass, key
tracking, and contour changes preserve the response captured by each note.
Bypass clears filter integrators and contour activity but retains the response
for later live re-engagement.

CC 26 maps piecewise from -4 octaves at value 0 through exact neutral at value
64 to +4 octaves at value 127. Note velocity multiplies that depth. CC 27 maps
exponentially from 5 ms to 4 s with a reset default of 250 ms. A note beginning
in exact filter bypass captures no active contour; later filter engagement does
not retro-trigger it. Reaching exact bypass while it runs cancels it, and only
a new note can start another.

CC 28 maps linearly to motion mix 0–0.5 with exact-dry reset at zero. CC 29
maps exponentially from 0.05 to 2 Hz with a 0.35 Hz reset default. CC 30 maps
linearly from 0 to 3 ms depth with a 1.5 ms reset default. They are one global
master surface rather than four Part sends; automating them from multiple Part
tracks is a deterministic last-event-wins conflict.

CC 119 selection also affects only future notes. Program Change is not
implemented.

## Backends and clock ownership

### USB audio/MIDI

The feature-capacity USB build is stored in the Daisy bootloader's QSPI region,
copied to `0x24000000`, and executed from SRAM at the 400 MHz libDaisy baseline.
Its explicit target is `make firmware-usb-boot-sram`. The main loop services
TinyUSB, drains at most 16 USB-MIDI event packets per service, and maintains a
non-overwritable queue of complete 48-frame stereo UAC2 packets. Completed
state frames publish in that same main-loop Engine owner; response output is
partial-write aware and does not interleave with diagnostics or attestation.
Audio is stereo 48 kHz, 24-bit resolution in 32-bit subslots.

The QSPI-stored, SRAM-executed build adds startup QSPI CRC attestation and
bounded main-loop CC emission; neither operation is reachable from USB packet
rendering, `Engine::Render`, or PCM conversion. Its build surface has passed
static placement, reproducibility, bundle, and fake-device programming/refusal
gates, but has not yet booted or streamed on hardware.

`make firmware-usb-direct` builds the same USB Engine directly in the 128 KiB
internal-flash region as a compatibility check. The current channel-map
candidate uses 163,636 bytes and overflows that region by 32,564 bytes;
`make firmware` remains a legacy alias for the exact target. Direct overflow
alone is not a feature rejection under D-036. `make flash-internal` rebuilds
only the explicit direct target and cannot select the boot-managed image.

### Analog codec with USB MIDI

The product analog build runs at 480 MHz from `BOOT_SRAM`: the application is
stored in QSPI, copied into SRAM by the pinned Daisy bootloader, and executes
from SRAM. Codec/SAI DMA owns the audio clock while TinyUSB carries MIDI and
diagnostics only.

The main loop decodes at most 16 USB-MIDI packets per service pass into a
128-entry SPSC queue. Source channel is retained in the event, and the callback
resolves it against the map current at that exact ordered boundary. The
callback is the sole live-Engine writer. At each 48-frame boundary it applies
at most 40 events and at most 16 high-cost **Part units**, publishes at most one
final target set per dirty Part, renders once, and copies the completed block
to codec output. A high-cost event mapped to four Parts consumes four units;
consumer lookahead leaves an event queued rather than exceeding the bound.
Queue overflow requests a bounded discard and four-Part lifecycle
resynchronization. Diagnostics cross back through a separate two-entry
snapshot queue.

A complete validated state request occupies one fixed slot and contributes one
ordered `StatePublication` event to that same queue. The callback flushes
earlier dirty Part targets, publishes at the token, then continues with later
events. A Program update publishes only the Part it names, so the other Parts
keep the control changes made since their last publication; a Performance
update publishes the complete Performance
([state-protocol.md](state-protocol.md#publication-scope-and-live-controls)). Its fixed result returns to the main loop,
which alone advances the protocol revision and encodes the acknowledgement.
Queue-push failure or resynchronization cancels the request without committing
authority.

In the durable candidate, main-loop completion writes the acknowledged state
to the final separately owned QSPI block and verifies the exact record before
queuing the response. Program, erase, scan, and CRC work are absent from the
audio callback. If persistence fails after live publication, firmware sends no
success and resets so the next boot selects a complete journal record rather
than continuing with split volatile and durable authority. This is enabled
only for analog `BOOT_SRAM`; USB audio owns its clock in the main loop and has
not earned a blocking QSPI transaction, while direct `BOOT_QSPI` execution is
rejected and cannot write through libDaisy's driver.

The conservative high-cost union is CC 1, 7, 10, 16, 18, 21, 23, 24, 25, 27,
29, 31, and 74, plus every Channel Pressure and state-publication event. Live publication can visit
all eight slots, filter preparation
includes bounded trigonometric work, and CC 27/29 perform exponential range
conversion. CC 14, CC 15, CC 26, CC 28, and CC 30 are bounded linear updates
and remain cheap. CC 14's note-ratio `powf` occurs later at bounded note start,
not during its control event; CC 15 needs no later expensive derivation. The
classifier cannot inspect selected Structure or active ownership; it therefore
uses one fixed safe classification.

### Standalone and Machine 2

`make firmware-standalone` names the no-TinyUSB direct-flash isolation fixture,
but current source is 133,084 bytes and exceeds that 128 KiB experiment layout
by 2,012 bytes. No boot-managed replacement is adopted. The separate
`machine2` mode retains the standalone Modaline alpha used on Seed 2; it passes
its 85,028-byte `BOOT_SRAM` compile without product protocol code. It is an
experiment surface, not the product Engine and not evidence for moving Machine
synthesis off Seed 1.

## Diagnostic MIDI

Once per second the device emits a coherent report on MIDI channel 16. The
backend must be known before interpreting it: controller numbers overlap while
some meanings differ.

### Common product fields

| CC | Meaning |
| ---: | --- |
| 102 | Active voice count |
| 103 | Maximum timed render-region load in the preceding second, percent |
| 104 | Cumulative voice steals modulo 128 |
| 106 | Cumulative timed render regions above 70%, modulo 128 |
| 108 | Compatible retargets modulo 128; expected to remain zero in product fixtures |
| 109 | Incompatible replacements modulo 128 |
| 110 | Cumulative render-boundary steps above 0.10 modulo 128 |
| 111 | MIDI event mask associated with the largest boundary step |
| 112 | Largest boundary step, scaled by 127 |
| 113 | Largest within-block step, scaled by 127 |
| 115 | Source MIDI channel 1–16 of the associated event; zero means no event |
| 116 | Associated data byte one |
| 117 | Associated data byte two |
| 118 | Cumulative note-ons modulo 128 |
| 119 | Cumulative note-offs modulo 128 |
| 120 | Cumulative recognized parameter events modulo 128 |
| 121 | Cumulative pitch bends modulo 128 |
| 123 | Most recently recognized parameter controller |
| 124 | Most recently recognized parameter value |
| 125 | Cumulative output steps above 0.10 modulo 128 |
| 126 | Event mask associated with output steps in the report interval |
| 127 | Maximum output step, scaled by 127 |

Event-mask bits are note-on `1`, note-off `2`, parameter `4`, pitch bend `8`,
all-notes-off `16`, and Channel Pressure `32`. Several bits can be present
after a batch. CC 120 counts recognized CC and Channel Pressure events; CC
123/124 retain the most recent actual CC controller/value and pressure does not
overwrite them.

### Backend-specific fields

| CC | USB-audio backend | Analog backend |
| ---: | --- | --- |
| 98 | not sent | Maximum callback work outside the timed render region, percent |
| 99 | Zero-length audio completions after the ignored stream-start packet | Codec callback deadline misses |
| 100 | Current audio FIFO depth in stereo frames | Maximum complete callback load, percent |
| 101 | Maximum audio FIFO depth | Maximum MIDI event-queue depth |
| 105 | Rejected whole-packet audio writes | MIDI event-queue overflows |
| 107 | Bounded audio-service limit hits | Callback event-service limit hits |
| 114 | Unexpected nonzero audio packet sizes | Four-Part resynchronizations |
| 122 | Largest MIDI packet batch before a render | Largest MIDI event batch applied at a callback boundary |

All cumulative fields are modulo 128 and depth/load values saturate at 127.
`CC 103` and `CC 106` gate the timed render region. Analog acceptance also
requires `CC 100` at or below 70%; `CC 98` is complementary non-render work and
`CC 107` confirms the bounded event-service behavior. Render telemetry alone
cannot accept an analog image.

`diagnostic_probe` requires `--backend usb|analog` and fails closed on a
mismatch. Analog reports begin at CC 98; USB reports begin at CC 99.

## Deployment and recovery

The accepted application placement stores the image in QSPI and executes it
from SRAM; libDaisy names this `BOOT_SRAM` (D-019, D-022, D-031). The analog
backend is accepted on hardware. The USB backend has host/static build-and-
bundle acceptance at `da171cd`; USB boot, streaming, load, attestation
reception, and sound remain unmeasured. Direct execution from QSPI
(`BOOT_QSPI`) was rejected on measured analog complete-callback load. A hybrid
layout is unopened.

In the accepted path:

- the pinned Daisy bootloader occupies internal flash;
- the application payload begins at QSPI `0x90040000` and is statically capped
  before `0x907f0000`;
- the final aligned 64 KiB block at `0x907f0000`--`0x90800000` is separately
  owned by D-039 persistent control state, with only its first two 4 KiB
  sectors used by the initial journal;
- vectors and code execute from SRAM at `0x24000000`;
- initialized data and ordinary BSS reside in DTCM/SRAM;
- eight 4 KiB Stringline lines plus two 512-sample stereo-motion rings form one
  36 KiB aligned BSS object; and
- libDaisy's codec DMA buffers occupy a separate 16 KiB SRAM1 region.

The placement verifier rejects any application load segment in internal flash
or the persistent block, checks all section bounds and the entry point, and
prints BIN, ELF, and normalized-map identities. Host CRC packaging and firmware
attestation use the same reduced application ceiling. Raw LTO maps are not
stable identities because they contain randomized temporary object paths; only
those paths are normalized.

Only the persistent analog `BOOT_SRAM` build advertises protocol capability
bit 5. This makes durable acknowledgement discoverable without changing
Performance schema 2: older live-only images stay compatible, while controller
sessions and operator probes can refuse to describe them as power-loss-safe.

QSPI cannot be called read-back-verified with Daisy bootloader v6.4. The
application reports a padded-region CRC after boot. That detects a
corrupted-but-bootable payload but cannot detect damage severe enough to stop
the application before attestation. Recovery is independent: enter immutable
STM32 ROM DFU, reinstall the exact pinned Daisy bootloader in internal flash,
then use Daisy DFU to write the application to QSPI. The bootloader was measured
jumping into a truncated payload and does not validate an application first.

All writes go through guarded repository targets after verifying one intended
DFU path and the other board's simultaneous normal-mode witness. The direct
`flash-internal` target is never a substitute for analog application recovery.

## Provenance and constraints

The DSP is independently developed. Modal-body representation and plate
relations use the bounded sources recorded in `docs/provenance.md`; Stringline
acknowledges the Karplus–Strong lineage without copying an implementation;
PhaseFold history remains in dated experiments but is no longer product code.

Current product constraints include:

- no audio input, sequencer, or Program Change; the host/static persistent
  Performance candidate is not installed or hardware-accepted, and the plain
  controller remains routing/authority infrastructure rather than a software
  synthesizer;
- only one accepted and installed shared effect; no persisted effect state,
  Part sends, or second effect;
- prototype USB VID/PIDs unsuitable for distribution;
- no accepted simultaneous USB-and-codec audio mode;
- no production analog-quality claim from the breadboard;
- no claim that the deferred broad-control, sustained live-Phasine, or final
  inventory rows passed merely because the core lifecycle and listening rows
  did; and
- no expansion of Seed 2's role without a separately adopted effects/master
  topology and one authoritative audio-output owner.
