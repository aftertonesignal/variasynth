# Variasynth Patch and Performance library

**Status:** host implementation candidate; exact codec, Factory/User/Project
model, editor integration, and host project recall pass regression; owner and
Bitwig interaction checkpoints remain open

## Musical objects

A **Patch** is one canonical 173-byte `Program`: one Machine selection, all
resident Machine payloads, common output/filter state, and expression mapping
for one Part. Loading a Patch replaces only the selected Part in the working
four-Part state.

A **Performance** is one canonical 708-byte `PerformanceState`: all four Part
Programs, global stereo-motion state, and one MIDI receive channel from 1--16
for each Part. Duplicate channels intentionally layer Parts. Loading a
Performance replaces the complete working state atomically. A Patch never
changes the receive map. Neither object includes voices, sounding
notes, envelopes in flight, bend, Channel Pressure, device revision, or audio
history.

The musician-facing actions are **Load Patch** and **Load Performance**.
Loading stages the selection in the editor without changing the instrument by
itself. A single general-purpose **Apply** control inside the same display
sends every pending Patch, Performance, parameter, or MIDI-map change and
requires device acknowledgement. Changes on several Parts go as one Program
update per changed Part, each acknowledged before the next, so edits made on a
Part that is not on screen are delivered rather than dropped; a loaded
Performance or a MIDI-map change goes as one complete Performance. In the
VST3, the device return/write path remains closed.

## Collections

- **Factory** is immutable and compiled into the host. It contains two Patches
  per Machine: Rainplate and Clay Knock for Modaline; Tautwire and Low Loom for
  Stringline; Prism Knock and Arc Bloom for Phasine; and Frostbow and Rosin
  Current for Glassine. The original four Programs form Factory Performance;
  the four alternates form Counterform. Both Performances retain MIDI channels
  1--4.
- **User** contains explicit `.vspatch` and `.vsperformance` files under
  `~/Library/Application Support/Aftertone & Signal/Variasynth/Library`.
  Browsing does not create that directory; the first successful Save does.
- **Project** contains the current in-memory complete Performance. The VST3
  serializes the same exact value into the DAW project. It is not a second
  on-disk preset bank.

The global multifunction aperture sits above the selected Part context. Its collapsed
480 by 104 pixel form is intentionally closer to a small hardware display than
to another editorial card. It shares a top alignment with the
Machines/Structures card. Patch mode summarizes the current library identity;
MIDI mode summarizes all four receive assignments in a compact two-by-two
field. It opens into one bounded 480 by 320 pixel dark-glass overlay with
`PATCH` and `MIDI MAP` page keys inside the display; the Part context and parameter surface stay at fixed
coordinates underneath rather than being replaced or pushed down. Collection,
object scope, catalog, selected context, naming, Load, and Save are
self-contained within the overlay; there is no adjacent management layer or
full-width replacement workspace. The catalog uses a compact three-row
fixed-height viewport with pointer selection, wheel and arrow/Page/Home/End
navigation, and a visible row range. Larger User and Project collections
scroll without enlarging the instrument. Double click or Return activates the
selected entry; the separate context-labelled Load cell provides the same
deliberate action. Load and Apply occupy one inline transaction row; `Save As`
and `Overwrite` occupy distinct cells in the final inline
row, and a dedicated `CLOSE X` cell is always visible while open. A first click
anywhere outside the open display is consumed by a transparent dismissal layer
and collapses the browser; it never passes through to a Part, Machine,
parameter, or footer action. Empty pixels inside the display remain shielded
from that layer. Overwrite is enabled only when the currently loaded artifact
is a writable User item of the visible scope and its content has drifted.
The MIDI page replaces the catalog controls with four Part/channel/Machine/
Patch rows; arrows, wheel, and keyboard edit channels 1--16, and the result is
one complete working Performance rather than a second routing schema.
Search, Machine filtering,
rename/delete, import/export, favorites, tags, and non-destructive audio
audition are later product slices.

## Loaded identity and drift

Loading establishes a library identity separately from the working state's current
content. Parameter and Machine changes do not rename the Patch or Performance,
clear its identifier, or replace its collection label. Instead, exact canonical
comparison against the loaded artifact lights a small amber/sea-glass
superscript lens beside the stable name. The lens clears when the working state again
matches the artifact, after a successful overwrite, or after Save As establishes
a new User identity.

Device synchronization is a separate relationship. Applying edited state
may change `EDITED` to `SYNCED`, but it does not clear the library drift lens:
the device can match the editor while the editor still differs from the loaded
preset. Reconnect or unsolicited device truth has no attached library identity,
so it is rematched by exact content instead of inheriting a stale name.

## `VSL1` portable artifact

The portable container is independent of C++ object layout and JUCE widget
state. All integer fields are little-endian.

| Offset | Bytes | Field |
|---:|---:|---|
| 0 | 4 | ASCII magic `VSL1` |
| 4 | 2 | container version, currently 1 |
| 6 | 1 | kind: 1 Patch, 2 Performance |
| 7 | 1 | reserved zero |
| 8 | 2 | canonical payload schema |
| 10 | 2 | identifier byte count |
| 12 | 2 | name byte count |
| 14 | 2 | author byte count |
| 16 | 4 | payload byte count |
| 20 | 4 | CRC-32 of the complete container with this field zeroed |
| 24 | variable | identifier, name, author, then canonical payload |

Identifiers are 1–63 bytes and restricted to ASCII letters, digits, `.`, `-`,
and `_`; they therefore cannot become paths. Names are nonblank UTF-8 up to 96
bytes and authors are UTF-8 up to 64 bytes. Control characters, malformed or
overlong UTF-8, unknown kind/version/schema, nonzero reserved data, wrong exact
length, bad CRC, invalid musical values, and files larger than the declared
maximum fail closed.

The extension must agree with the decoded kind. Duplicate identifiers make
every file in that duplicate set unavailable; enumeration order never chooses
an arbitrary winner.

## User-write transaction

Save As performs this host-only sequence:

1. validate metadata and the complete canonical musical payload;
2. create the User directory only if the validated save requires it;
3. encode one new UUID-backed artifact into a temporary sibling file;
4. flush and close the file;
5. atomically replace the new target;
6. read, decode, CRC-check, and confirm the identifier from the target; and
7. reload the User collection before reporting success.

Factory and Project entries are read-only. A malformed User file increments the
rejected-file count but does not hide unrelated valid entries.

Overwrite uses the same validated temporary-file, atomic-replacement, decode,
CRC, identifier, and reload transaction. It accepts only an existing writable
User artifact of the matching kind and preserves that artifact's identifier,
name, and author while replacing its canonical musical payload. Factory,
Project, missing, and wrong-kind identifiers fail before any write.

## DAW project state

JUCE controller state schema 2 contains:

- the selected Target Part;
- Performance payload schema 2;
- one exact binary 708-byte Project Performance; and
- its CRC-32.

Root type, lexical schema, complete known route parameter, property set, payload
size, CRC, and decoded musical ranges must all pass before either target or sound
is replaced. Route-only schema 1 remains readable and supplies the Factory
Performance during migration. Corrupt, partial, future, or noncanonical state
leaves the current controller state untouched.

Legacy `VSL1` or JUCE schema-2 containers that explicitly declare Performance
payload schema 1 and contain exactly 704 bytes migrate to the default channel
map. Current saves always emit schema 2 and 708 bytes.

Project recall is local state, not a cached device-revision claim. A restored
VST3 instance can reopen its sound design even though it cannot receive device
replies. When a Standalone connection later obtains authoritative state, device
truth replaces the local draft; the host never pushes the restored Project
Performance implicitly.

Patch names are reconstructed by exact canonical-content matching against the
available Factory and User libraries. If a matching User file is absent, the
sound remains fully recalled but is labelled as a local/unsaved Program. The
current schema therefore preserves sound before catalog identity.

## Last-known operational state

There are two deliberately different recall layers:

- Bitwig stores each VST3 instance's Target Part and complete 708-byte Project
  Performance in the DAW project. JUCE's Standalone wrapper stores and reloads
  that same processor-state chunk across a clean application close/relaunch.
- Under D-039, the accepted analog `BOOT_SRAM` firmware candidate journals the
  last explicitly applied complete Performance on Seed 1: all four Programs,
  global stereo motion, and the four MIDI receive assignments.

Neither layer revives notes, voices, envelopes, bend, Channel Pressure,
transport, or audio history. The host copy is useful offline but is never
silently pushed. When the Standalone reconnects, a complete query replaces its
local working copy with the Seed's restored durable authority. Patch and
Performance names stay in the Mac library and are rematched only when the
canonical content is exact.

The Seed journal is not a Patch catalog. Factory and User collections remain
host-managed; the device stores one current playable Performance. The portable
journal and partition pass host/static gates, but the candidate is not in the
currently installed image and reset/power-cycle acceptance remains open in
[`2026-08-15-persistent-last-performance.md`](experiments/2026-08-15-persistent-last-performance.md).

## Verification

The controller suite covers exact Patch and Performance round trips, golden
payload sizes, corrupt/truncated/future/noncanonical rejection, lazy User-store
creation, atomic Save As/readback, identity-preserving User overwrite,
read-only overwrite rejection, malformed-file isolation, duplicate-ID
fail-closed behavior, Factory/Project enumeration, stable loaded name plus
drift indication, schema-1 migration, schema-2 Performance recall, CRC-damaged
project rejection, editor reopen recall, browser disclosure, fixed-row viewport
movement, Home/End/Page navigation, activation, and restoration of the Program
surface on explicit or click-away close. The disclosure regression also proves
that outside pixels resolve to the consuming dismissal layer while display
interior pixels do not.
