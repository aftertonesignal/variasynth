# Variasynth controller-surface foundation

**Status:** complete Program editor plus host Patch/Performance library
candidate in the working tree; firmware safety/state seam and Standalone
authority transport accepted on Seed 1; full-surface hardware checkpoint and
VST3 device return remain open
**Product baseline:** Seed3, four MIDI Parts, one shared eight-slot engine
**Presentation status:** adopted code-native editorial/material system with an
original dark-glass library insert; owner interaction review remains open

## Purpose

The macOS/JUCE work is a controller and state-recall surface for the external
Variasynth instrument. It does not synthesize or return device audio.
The VST3 is a MIDI effect placed before the DAW's hardware-instrument device;
the same target also produces a JUCE Standalone application for host-side
testing.

The foundation establishes:

- one selected Target Part for editing and host MIDI routing;
- one authoritative receive channel per Part inside complete Performance state;
- note ownership retained on the Part where each note began;
- safe release of those notes before the Target Part changes;
- one unconditional global Panic action; and
- complete validation of the controller's own versioned session state;
- a complete canonical Program editor and four-Part Performance draft; and
- Factory, User, and Project Patch/Performance recall without introducing a
  second musical-state schema.

The adopted visual language and hierarchy are recorded separately in
[controller-visual-language.md](controller-visual-language.md).

Customer-facing navigation standardizes on Part, Machine, Patch, and
Performance. `Program` remains the canonical live state beneath a Patch, while
`Structure` remains the engine topology beneath a Machine; neither is presented
as a synonym beside the corresponding customer-facing control.

Current source implements this foundation in `controller/`. A JUCE-independent
C++14 routing core is part of the ordinary host suite. A separate JUCE 8.0.12
build produces `Variasynth Control Dev` as VST3 and Standalone and tests the
processor without opening its editor. The VST3 and application are local
development artifacts, not installed, notarized, or distribution-cleared
products.

## Global Panic contract

MIDI CC 120, the standard All Sound Off controller, is the Variasynth global
Panic message. Receiving CC 120 on any MIDI channel:

1. cancels every pending voice start;
2. rejects new note starts while the panic transition is active;
3. fades the complete engine output from its current gain to exact zero with
   the existing 48-sample smoothstep law;
4. stops every physical voice and clears residual stereo-motion and DC-blocker
   audio state at the zero boundary; and
5. preserves all Program assignments, the Performance generation, parameter
   state, and the selected stereo-motion target.

CC 123 remains the existing Part-local lifecycle All Notes Off. It is not
renamed or made cross-Part. The controller Panic action sends CC 120 followed
by CC 123 on MIDI channels 1--4. Those were the fixed Part channels of earlier
development images; they are not the Performance's current receive map. On the
current installed image, CC 120 owns the hard-silence guarantee on any channel
and the four following messages are harmless; retaining them also keeps the
controller effective with those earlier images.

## Route ownership

The controller maps incoming channel-voice MIDI to one selected destination
Part's current receive channel. It tracks at most eight outstanding instances
of each note, matching the device's complete physical-slot capacity. When the
Target Part or its mapped channel changes with owned notes active, it emits
Part-local CC 123 on the previous output channel before committing the new
route. Existing ownership tokens become canceled rather than being blindly
reassigned. Their later input note-offs are consumed in original order, so
they cannot release a new same-pitch note on the new route.

This fixes the controllable form of the Bitwig failure: route changes made
inside the Variasynth controller retain ownership information that Bitwig's
external track-channel selector does not expose. It does not make arbitrary
Bitwig channel changes safe. A track that bypasses the controller must still
stop and clean up its old channel before remapping.

No inactivity timeout, cross-Part note-off, or inferred route change is added.
MIDI transport-stop behavior remains an independent product decision.

Complete Performance state owns one receive channel from 1--16 per Part. Reset
defaults are 1--4; duplicates are legal and layer Parts. There is no second UI
or host-only map. The editor's vintage display switches between Patch Library
and MIDI Map pages, and the MIDI page presents all four Part/channel/Machine/
Patch rows in one place. Editing a row stages one complete Performance
proposal. The title/header remains identity and status only.

In Bitwig, the recommended four-Part setup remains one controller instance per
track before Hardware Instrument. Each instance selects a **Target Part**;
the router reads that Part's channel from its local Project Performance. The
unchanged parameter ID is `route_part`, displayed as `Target Part` with choices
`Part 1`--`Part 4`. It is an editing/routing target, not the device map itself.
The VST3 cannot yet apply its Project Performance to hardware, so configure the
live map once through the Standalone until VST device duplex is accepted.

## State and protocol boundary

JUCE controller state schema 2 contains the selected Target Part and one exact
canonical 708-byte Project Performance. The Performance carries its own
payload-schema declaration and CRC-32 in the host state. A chunk is accepted
only when its root, lexical schema, complete known parameter set, payload size,
CRC, and decoded musical ranges all pass. Invalid, unsupported, corrupt, or
partial state leaves both the current route and current Performance untouched.
Route-only schema 1 remains readable and migrates to the factory Performance.

Host project recall is distinct from device authority. Reopening a VST3 project
restores a local four-Part draft; it does not silently send anything to the
instrument or pretend that Bitwig returned device state. Ordinary MIDI note,
CC, bend, and pressure messages remain the live performance adapter. Atomic
device query, update, acknowledgement, and reconnect reconciliation continue
to use the separately versioned typed Program/Performance protocol.

Portable User artifacts wrap the same canonical payload in the `VSL1`
container. A Patch holds one 173-byte Program; a current Performance holds one
708-byte four-Part state. Legacy 704-byte schema-1 Performance artifacts migrate
to the default 1--4 map. Both add bounded UTF-8 identifier/name/author metadata and a
container CRC. Future container or payload schemas fail closed rather than
being guessed. The exact collection and persistence contract is in
[patch-library.md](patch-library.md).

## Current user interface

The 1240 x 820 editor now presents:

- one restrained identity/status header with no Part, channel, Machine, or
  library controls;
- one raised four-card catalog showing Modaline, Stringline, Phasine, and
  Glassine by name and original geometry;
- the complete active Program surface: twenty-nine Machine fields plus ten
  common output/filter fields, grouped as Excitation, Resonance, and
  Output/Filter;
- exact lifecycle labels distinguishing live, next-strike, and mapping
  behavior;
- one working Performance with explicit Revert and an acknowledgement-gated,
  general-purpose Apply inside the multifunction display;
- a compact vintage display in the former diagnostic void, switching between
  Patch Library and MIDI Map pages. Patch mode opens the dark-glass
  Factory/User/Project browser; MIDI mode opens four compact receive-map rows
  with wide arrow/wheel targets. Both page keys remain available in the
  compact and expanded states; the expanded Close key uses the same geometry.
  Both pages have explicit close and click-away dismissal that consumes the
  first outside click;
- eight immutable Factory Patches, two per Machine, plus the original Factory
  Performance and the alternate Counterform Performance, explicit User Save As
  and guarded overwrite actions, and the current DAW Project Performance;
- device-authority, transaction, reconnect, and global Panic state in the
  utility footer; and
- the adopted mineral-paper, terrazzo, editorial-type, and materially relieved
  card language recorded in [controller-visual-language.md](controller-visual-language.md).

Every displayed value is read from or written to the canonical typed Program;
the UI does not maintain a parallel parameter schema. Decimal controls are
canonicalized onto exact binary32 device grids, while the fixed-point filter
fields round through their exact Q15/Q7 representation. Changing Machine
changes only the Structure tag and preserves all four resident payloads.
Every complete parameter row is a relative horizontal drag target, so the
small drawn handle is not the required hit area and a press never springs the
value toward the pointer. Logarithmic controls divide travel around their
declared musical midpoint instead of collapsing wide low-end time ranges into
a power-skew dead zone.

When device authority is absent, the parameter and Machine controls remain
interactive as a local project draft. Those edits are revertible within the
editor session and are staged into the plug-in's Project Performance for DAW
recall, but cannot enable Apply or emit a device transaction. A later successful
Standalone query replaces the preview with complete device truth; it never
silently pushes the preview. This keeps project recall and device authority
separate.

User storage is created only by an explicit Save action at
`~/Library/Application Support/Aftertone & Signal/Variasynth/Library`.
Writes use a temporary sibling that carries no library extension, readback
verification of that temporary before it atomically replaces the target, a
second decode after replacement, and reload. Overwrite writes to the file the
entry was loaded from, so a file renamed outside the controller is updated in
place. A failed save names its reason in the footer. Browsing never creates
the directory. Malformed, oversized, wrong-extension, corrupt, or unsupported
artifacts, files that are not regular files, and files claiming a Factory or
Project identifier are rejected without hiding other valid entries. Every file
in a duplicate-identifier set is withheld until the duplicate is removed. Names
carrying C1, line-separator, or bidirectional control characters are refused.

The loaded library name is identity, not a live summary of draft bytes.
Editing a parameter or changing Machine keeps that name and lights a small
superscript drift lens beside it. Save As creates a new User identity;
Overwrite retains the current User identifier, name, and author while replacing
only its validated musical payload. Factory and Project overwrite attempts fail
closed. Device dirty/synced state remains independent, so a draft can be synced
to Seed 1 and still show drift from its loaded preset.

The processor, route model, canonical editor model, and state validation are
testable without opening hardware. The Standalone wrapper sends produced MIDI
to the default MIDI output selected in its Options dialog.

## Build boundary

The ordinary firmware/engine suite does not fetch or compile JUCE. It always
builds and tests the dependency-free routing core:

```sh
make test
```

The controller is an explicit build. Omitting `JUCE_SOURCE_DIR` lets CMake
fetch the pinned revision; supplying an existing checkout keeps the build
offline:

```sh
make controller JUCE_SOURCE_DIR=/absolute/path/to/JUCE
```

On macOS the development VST3 and Standalone bundles are ad-hoc signed after
JUCE generates their resource metadata. That is only local build hygiene; it
is not Developer ID signing or notarization.

## Acceptance gates

- CC 120 decodes from every MIDI channel without entering a Part parameter
  path.
- Panic cancels active and pending voices and reaches exact zero in 48 samples.
- Programs, Performance generation, and stereo-motion target survive Panic.
- Fresh notes work after the transition completes.
- A route change performs old-Part lifecycle cleanup before new-route events,
  and late old-route note-offs cannot affect the new Part.
- Performance publication validates four channels in the 1--16 range,
  defaults to 1--4 for legacy state, permits duplicates for layers, and rejects
  an invalid map without partial mutation. Changing one Part's assignment
  releases only that Part's old ownership and resets its volatile bend and
  pressure before the new map becomes active.
- The title/header carries no functional routing controls. One integrated
  vintage display owns Patch and MIDI Map pages; the map shows all four Parts,
  updates Machine/Patch context, and stages a complete Performance proposal.
- The host Target Part router follows the mapped channel, cleans its previous
  channel before route changes, and consumes late old-route note-offs.
- Panic output is bounded and clears the controller's note ownership.
- JUCE schema-2 session state round-trips the exact Performance, migrates
  schema 1, and rejects wrong-version, partial, or CRC-damaged state.
- Library artifacts round-trip exact Patch/Performance bytes; malformed files
  fail closed; User Save As and overwrite are atomic and verified before
  becoming visible; Factory/Project overwrite fails closed.
- The hardware-scale global aperture sits above the selected Part context and
  opens into a bounded dark overlay. It leaves the Part and parameter surfaces
  at fixed coordinates underneath, exposes a dedicated close cell, and never
  becomes a full-width replacement. Collection, scope, three-row catalog,
  selected context, naming, Load, Save As, and guarded Overwrite remain inside
  that single surface. Loaded names survive edits and a superscript lens tracks
  exact artifact drift independently of device synchronization.
  The first outside click is consumed while collapsing the surface; display
  interior pixels remain interactive and never trigger click-away.
  Fixed-height row selection, viewport movement, Page/Home/End navigation, and
  activation work without a device.
- The VST3 and Standalone targets build with pinned JUCE and only original,
  code-native visual material.
- Standalone requires one unique device pair and reacquires the complete
  authoritative Performance before reporting Ready. The schema-2 sender's
  packetization self-test freezes the 848-byte outbound frame; live Ready
  against matching schema-2 firmware remains unproved.
- VST3/test instances do not open the hardware state transport.
- Existing host, sanitizer, accepted-placement firmware, and render/callback
  gates remain green before any hardware installation is proposed.

The accepted foundation gates pass. Release and combined ASan/UBSan suites
passed 24/24; the current JUCE artifact, library, protocol-session, processor,
complete-editor, project-recall, disclosure-interaction, and render suite passes
4/4; both Release bundles build and pass strict ad-hoc signature verification.
The current 164,380-byte USB and 189,200-byte persistent analog `BOOT_SRAM`
feature-capacity candidates pass. They are not flashed; Seed 1 remains on the
separate accepted 179,668-byte schema-2 analog image. The eight-Glassine plus
active-motion Panic
fixture reaches exact zero in its first 48-frame block. A separate complete-
state publication row, including deferred pressure on all four Parts, measures
354.492 ns median for the event and 7,275.230 ns for the following eight-
Glassine render. That source was subsequently installed and accepted on Seed 1.
The Standalone CoreMIDI path is accepted separately. Schema-2 project recall is
host-regression evidence; the rebuilt bundles have not been reopened in Bitwig,
so no new VST3/DAW acceptance or VST3 device duplex is claimed.

The direct internal-flash compatibility build is now 32,564 bytes over its 128
KiB region. D-036 makes that informative but non-gating; the accepted
application remains stored in QSPI and executed from SRAM.

## Continuation after this foundation

The typed, versioned Program/Performance codec, reconciliation state machines,
and bounded firmware publication seam now exist beside this JUCE shell. USB
publishes in its main-loop Engine owner; analog uses one ordered high-cost
callback token and commits protocol authority only after Engine success.

The shared CoreMIDI duplex now serves both `state_protocol_probe` and the
Standalone controller. It constructs 255-byte SysEx packets, opens one unique
`Variasynth Analog` source/destination pair, performs capability discovery and
a complete authoritative query. The accepted schema-1 live path proved its
843-byte maximum with a non-mutating typed error before displaying `Ready`;
current schema-2 source expands that bounded frame to 848 bytes and passes host
packetization tests only. The connected legacy run returned revision `3`,
fingerprint `0xf98e377b`, and zero rejected transfers. Endpoint identity is polled after Ready so stale state is cleared
when the selected device disappears or changes. The exact evidence is in the
[Standalone transport record](experiments/2026-08-04-standalone-state-transport.md)
and [state-protocol.md](state-protocol.md).

The live authority path exists only in the Standalone wrapper. The VST3
processor still does not open hardware state I/O, and a Bitwig chain must not
be assumed to return device replies. The full Program surface is now wired to
one complete proposal derived from the queried snapshot, pending until
acknowledgement and reconciled by full query on conflict or timeout. Its
canonicalization and simulated-endpoint coverage pass on the host; the useful
next live gate is one consolidated schema-2 Standalone checkpoint including
one non-default channel map, layered routing, cleanup, and ordinary Program
editing rather than one hardware experiment per knob.

VST3 device duplex, native Novation mappings, library search/filtering,
rename/delete/import/export, non-destructive audition, transport-stop panic,
installer/notarization, and public distribution remain separate later slices.
Every such surface must consume the same canonical payloads and typed authority
rather than introducing a competing schema.
