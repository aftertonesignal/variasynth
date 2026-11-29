# Variasynth controller visual language

**Status:** adopted and implemented design direction; Patch-library interaction
and final owner review remain in progress

**Reference:** repository-root
`9fbf3396-889a-445e-b51b-ab4468ded269.png`, 1536 × 2048 RGB PNG,
SHA-256 `a0c146eef63c90f8687e31c61b5b99530083d5a0191fffbecbff24eb5c744c06`

## Source and boundary

The project owner supplied the reference on 2026-08-07 and described it as an
image generated with OpenAI image generation. It is the visual-composition
brief for the Variasynth VST3 and macOS Standalone editor. This engineering
record is not legal clearance for opaque model output.

The implementation may carry forward the reference's visual system:

- mineral-paper ground and sparse terrazzo texture;
- forest, indigo, terracotta, sand, and sage color relationships;
- editorial typography and large statement/value contrast;
- measured negative space, hairline rules, softly elevated cards, restrained
  borders, and outlined selection states; and
- the header, editorial introduction, specification selector, family-card,
  and footer composition grammar.

The implementation does not copy or ship the source brand, cannabis subject,
logo, botanical/product illustrations, company copy, navigation wording,
contact information, or product data. Variasynth's code-native texture,
geometric Machine illustrations, controls, typography choices, labels, and
copy are independently implemented for the instrument.

## Measured source grammar

The reference canvas is portrait, but its relationships are systematic enough
to translate to a landscape plug-in window:

- the page frame uses approximately five percent side margins;
- the header ends at source row 139, 6.8 percent of total height, with one
  full-width dark hairline;
- the primary composition is a two-column editorial statement plus a softly
  elevated specification card;
- major sections begin with a tracked uppercase eyebrow and a short
  terracotta underline;
- the lower family area is an equal-width card grid with narrow, consistent
  gutters;
- cards use roughly 16–20 px source radii, a warm surface only slightly
  separated in hue from the page but materially lifted through layered light;
- selected choices use a thin indigo rounded rectangle with no filled
  background; and
- the footer returns to a full-width rule and a sparse three-part composition.

The landscape translation must preserve those proportions instead of merely
reusing individual colors:

1. one restrained header row for Variasynth identity and quiet status only;
2. one editorial hero for the active Part/Machine beside a persistent relieved
   card grouping all four Machines/Structures;
3. a `PARAMETER FAMILIES` section laid out as equal-width functional cards;
4. one quiet transaction footer for Revert, Apply, revision, and wrapper
   capability; and
5. no generic dark synthesizer chassis, faux hardware screws, skeuomorphic
   knobs, neon meters, or dense modulation-matrix styling.

## Color tokens

The following values are sampled or clustered from the supplied PNG and may be
tuned only by rendered comparison:

| Token | Initial value | Role |
|---|---:|---|
| Paper | `#F1ECE2` | dominant warm mineral ground |
| Paper light | `#F5F1E8` | header and quiet card lift |
| Card | `#F3EDE3` | softly elevated parameter surfaces |
| Forest | `#1F352B` | identity, primary heading, dark rules |
| Body ink | `#3D4741` | prose and secondary values |
| Indigo | `#222854` | navigation, selection, primary action |
| Terracotta | `#B06B45` | punctuation, section rule, dirty state |
| Sage | `#ACADA5` | terrazzo and disabled/supporting detail |
| Sand | `#CDC6B5` | terrazzo and subtle separators |
| Ochre | `#DDA25F` | sparse warm terrazzo accent |

Pure black and pure white are excluded. Disabled state is created through ink
alpha and paper contrast rather than generic grey controls.

## Material depth and relief

The central visual property is depth, not flat card styling. Every major card
must read as thick warm stock floating above a mineral slab. A single generic
drop shadow is insufficient. The renderer uses a consistent upper-left light
source and composes:

1. a wide, low-opacity ambient shadow extending below and to the right;
2. a tighter contact shadow immediately beneath the lower edge;
3. a warm vertical surface gradient rather than one flat fill;
4. a fine light stroke on the upper and left edge;
5. a faint warm-dark stroke on the lower and right edge;
6. a restrained inner highlight that suggests paper thickness without
   becoming a glossy software bevel; and
7. fine surface grain clipped independently to the page and each card.

Selected Machine options use the same material system. Their indigo outline
sits on a slightly lifted inner surface; it must not look like a flat HTML
border. Parameter-value wells may reverse the relief and appear gently inset,
but remain made from the same paper material.

Terrazzo fragments are surrounding physical details rather than background
confetti. Each fragment has an irregular polygon, small rotation, muted
material color, top-left highlight, and one-pixel lower-right shadow. Their
density rises around card edges and open page areas while staying out of text
and control hit regions. The original Machine illustrations similarly use
overlap, cast shadow, and paper/stone texture so their geometry participates in
the same depth field.

## Multifunction display insert

The Patch/Performance library and Performance MIDI map introduce one deliberately different
material: an emissive vintage-display insert mounted inside the existing
mineral-paper instrument. It augments the adopted visual system rather than
replacing it. Paper remains the chassis, relieved cards remain the structural
hierarchy, and the display appears only where compact catalog information and
selection benefit from it.

The original Variasynth display vocabulary is:

- deep forest-black glass rather than neutral black, seated in a materially
  inset paper bezel with a narrow upper reflection and lower inner shadow;
- a rounded two-stage exterior shadow--broad ambient falloff plus a tighter
  contact shadow--so the enclosure has the same directional relief as the
  paper cards without losing its darker inset-glass identity;
- a visible inactive-cell matrix at very low contrast, so characters and
  meters read as illuminated cells within a physical display rather than
  ordinary text printed on a dark rectangle;
- warm amber derived from Terracotta and Ochre for the active Patch cursor,
  bank identity, warnings, and primary selection;
- restrained sea-glass phosphor for Patch names, compact metadata, counts, and
  confirmed device/library state;
- code-drawn dot-matrix glyphs, cursors, meters, and separators with bounded
  bloom; no photographed screen, bitmap font, scan-line texture, or external
  display asset is shipped; and
- dense but calm alignment: fixed cell rhythm, short uppercase field labels,
  generous separation between information groups, and no generic terminal or
  cyberpunk styling.

The two phosphor colors communicate hierarchy, not two competing themes.
Amber identifies the navigational or selected object. Sea-glass carries the
content being browsed. Selection must also have a shape cue such as a bracket,
cell outline, or reverse field so state never depends on color alone.

The Patch page exposes:

1. `PATCH` or `PERFORMANCE` scope;
2. `FACTORY`, `USER`, or `PROJECT` collection;
3. selected Machine filtering without hiding the four-Machine catalog;
4. a compact fixed-row name/number list with one unmistakable selected row,
   visible range, wheel scrolling, and arrow/Page/Home/End navigation;
5. compact selected-Patch metadata and destination Part; and
6. naming, Load, and the context-appropriate Save action inside the display,
   with Revert and device-sync state remaining in the persistent footer.

The MIDI Map page uses the same glass, cell rhythm, and page keys. It presents
four compact rows containing Part, receive channel, Machine, and Patch name.
Wide decrement/increment cells, row selection, keyboard arrows, and mouse wheel
change a channel from 1--16. Duplicate channels are visibly permitted because
they layer Parts. The page stages one complete Performance proposal; it is not
a second host-only route table. Selection illuminates the entire active row as
one control: field, outline, Part, channel, Machine, Patch, arrow cells, and
arrow glyphs all intensify together while inactive rows remain deliberately
subdued.

The compact aperture is a global instrument above the selected Part's eyebrow,
statement, description, and parameter families. At rest it is a 480 by 104
pixel status display in the 1240 by 820 editor: large enough to read as a peer
to the deliberately tighter Machines card, but still subordinate to the Part
editor. Its upper edge aligns with the persistent Machines card. Patch mode
names the current Patch, Part, collection, scope, Machine, synchronization
state, and all four receive-channel assignments without opening another page;
MIDI mode uses a compact two-by-two summary of the four assignments. The 56 by
14 pixel `PATCH` and `MIDI MAP`
soft keys remain in the display's top row at rest and while expanded; their
combined footprint stays subordinate to the larger, brighter Patch name.
Content begins on its own row below them rather than painting behind the
controls.
Opening either key grows the same dark-glass instrument to a bounded 480 by
320 pixel floating surface. The
underlying Part surface remains fixed in place and visible around the overlay;
it does not reflow or disappear. This is not a full-width replacement
workspace, a temporary paper layer, a second section, or a browser beside a
management form. Patch collection, scope, catalog, selected context, naming,
Load, and the context-appropriate Save action occupy one continuous cell field.
The MIDI map reuses that field rather than opening an adjacent settings panel.
The persistent Machine card stays fully visible beside the expansion.

The catalog is a narrow fixed-cell column rather than a wide data table. Its
three-row viewport leaves room for the Load and Apply row inside the same
display; the Factory catalog and larger User and Project collections scroll in
that bounded window.
A compact two-line context strip below the rows names the selected Patch or
Performance, Machine/scope, collection mutability, and exact musical destination.
Load and the general-purpose Apply share one transaction row. The naming field,
Save As, and Overwrite cells form the final inline action row. Single click
selects, double click or Return loads, and Load remains
available as a separate illuminated action. Overwrite is dimmed unless the
loaded item is a writable User artifact with content drift. A dedicated amber
`CLOSE X` cell remains visible in the open header and uses the exact width and
height of both page keys; clicking the broader header also retains its
disclosure toggle behavior.

The loaded Patch or Performance name is stable under editing. Exact content
drift is shown by a tiny superscript lens immediately after that name: a warm
amber core, terracotta halo, and sea-glass ring. This is deliberately a second
state axis, not a replacement name such as `EDITED`; the lower status field may
still describe local/device synchronization independently. The ring supplies a
shape cue so drift is not encoded by color alone.

The current slice implements both display pages, scope, all three collections, exact selected-row
and range feedback, destination Part, musician-facing Load Patch/Load
Performance actions, a general Apply inside the display, Save As, guarded User
overwrite, stable loaded identity with a drift lens, Revert, and device-sync
state. It deliberately leaves Machine
filtering, search, and non-destructive audio audition open. Loading is an
explicit editor-state replacement, not an audition, and the persistent four-Machine
hero remains visible while the browser is open.

The dark glass must not expand into the application header or full-window
background. It may cover the selected Part context while open, but it must not
reflow or replace the parameter cards beneath it. It is an information
instrument inside the interface, not a new application skin. The photographed
products' window chrome, panel geometry, labels, fonts, glyph maps, control
arrangements, marks, and exact screen layouts are outside the implementation
boundary.

## Typography

The reference uses three deliberate voices:

- a heavy humanist/grotesk display face for the main statement;
- a condensed or tightly tracked uppercase sans for navigation, eyebrows,
  metadata, and calls to action; and
- a high-contrast serif for large selected numeric values.

The development build uses installed macOS faces with deterministic fallbacks:

- `Avenir Next` / system sans for display and body;
- `Avenir Next Condensed` / system sans for tracked labels; and
- `Iowan Old Style` / `Georgia` / system serif for values.

Typeface availability must be checked in the rendered application. Font size,
weight, line height, and tracking are independent tokens; substituting one
large bold font everywhere is not faithful.

## Spacing and geometry

The base landscape artboard is 1240 × 820, resizable only after the reference
composition holds at that size. The initial scale is:

- 44 px outer horizontal frame;
- 72 px header and one-pixel lower rule;
- 44 px section separation;
- 28 px major card padding;
- 20 px card gutter;
- 12 px compact control rhythm;
- 18 px card radius and 12 px selected-option radius; and
- a two-stage shadow: broad 8–12 px relief plus 2–3 px contact depth, both in
  low-opacity forest-grey rather than neutral black.

All later responsive behavior derives from these relationships. It must not
collapse into arbitrary widget packing at smaller sizes.

## Instrument mapping

The source composition maps to Variasynth without importing its subject matter:

| Reference role | Variasynth role |
|---|---|
| Brand/header | Variasynth identity and quiet status only |
| Product-library eyebrow | active Machine and synthesis-type context |
| Large editorial claim | active Machine statement |
| Dosage selector | persistent four-Machine card grouping |
| Formula-family cards | excitation, resonance, and output/filter families |
| Botanical/geometric still life | original code-drawn Machine geometry |
| Availability row | lifecycle, authority, dirty/pending state |
| Footer call to action | Revert/Apply and revision status |

The result remains a controller, not a static marketing page. Every active
visual state must have an exact interaction and device-authority meaning.

## Product vocabulary

The visible controller uses one stable hierarchy:

- a **Part** is one of the four independently addressable musical lanes;
- a **Machine** is Modaline, Stringline, Phasine, or Glassine--the playable
  synthesis identity assigned to a Part;
- a **Patch** is one saved sound for a Part;
- a **Performance** is the complete four-Part state, including its MIDI map;
- a **Program** remains the canonical live sound-state object beneath a Patch;
  it is not a competing primary navigation label; and
- a **Structure** remains the engineering topology beneath a Machine and does
  not appear in customer-facing selection copy.

This is not cosmetic synonym swapping. Part answers *where*, Machine answers
*what generates sound*, Patch answers *which saved sound*, and Performance
answers *which complete four-Part setup*.

## Navigation hierarchy

Part routing and Machine choice are different concepts and deserve visibly
different forms. The header carries neither. The multifunction display owns
the global Patch and MIDI Map pages; its MIDI rows choose the editing Part and
edit that Part's authoritative Performance channel. The larger raised card in
the hero owns Machine selection and illustrates all four resident Machines.
Clicking a map row chooses the Part context; clicking a
Machine card changes that selected Part's synthesis identity and refreshes the
same display row.

The header is intentionally not a command bar. Reconnect and Panic sit with
Revert, Apply, transaction state, and device status in the footer. Part,
channel, Machine, Patch, and library functions live in the instrument body,
leaving the top row focused on identity.

In the VST3 wrapper, the quiet footer replaces the development-only closed
return-path sentence with actionable Bitwig guidance: one plug-in per track,
before Hardware Instrument, and the exact outgoing Part/MIDI channel. The
Standalone keeps its authoritative device status in the same region.

The former underused authority row now holds the compact multifunction
aperture. Patch mode names collection, scope, Part, Patch, Machine, and
local/synced/edited/updating state; MIDI mode shows the four receive
assignments. Protocol detail remains in the quiet footer rather than occupying
the musical surface. A later copy pass may further compress the footer, but
labels such as `DEVICE-AUTHORITATIVE` do not return.

## Authority and preview states

Absence of device authority must not make the editor inert. Machine cards and
parameter sliders remain locally interactive; edits activate Revert and update
the controller's complete Project Performance. Schema-2 plug-in state recalls
that local sound design with the DAW. Apply retains its general label and
remains disabled. Host project recall is not device control and
does not silently send the restored Performance.

When the Standalone transport obtains a complete authoritative Performance,
device truth replaces any local preview. Controls then edit one complete
Program proposal, and Apply becomes available only when the working state
differs from device authority.
Pending publication temporarily locks the surface. Disconnect, conflict,
timeout, or mismatched acknowledgement returns through complete reconciliation
rather than visually pretending a speculative value is authoritative.

## Visual acceptance loop

The UI is not accepted when it first compiles. For each iteration:

1. build the exact Standalone bundle;
2. capture the complete window at the base artboard size;
3. compare margins, baselines, card geometry, text density, color, texture,
   relief, contact/ambient shadows, edge lighting, surrounding physical detail,
   and active-state contrast with the source;
4. correct code tokens rather than hand-adjusting one isolated coordinate;
5. repeat at least once with another Part/Machine and with disabled VST3
   authority state; and
6. preserve functional keyboard focus, readable values, and bounded host
   behavior while making visual corrections.

Raised slider handles must remain wholly inside their component clips. The
track geometry reserves enough lower and side clearance for the complete
circular rim and its contact shadow, including at zero/full scale in the
densest parameter rows. The numeric-value band must end above the lane by
geometry; paint order must never be relied upon to conceal a value/track
collision.

Every custom-drawn handle must use the same `NormalisableRange` transform as
JUCE's pointer interaction. A second visual-only linear or logarithmic mapping
is forbidden: it can place the drawn handle somewhere the mouse curve does not
recognize, especially on wide time ranges such as Phasine Attack. The declared
skew midpoint is therefore both the interaction midpoint and the painted
mid-lane position.

Parameter rows use relative horizontal dragging rather than jump-to-pointer
positioning. The full painted row, not only the nine-pixel circular handle, is
the practical hit target; pressing anywhere latches the current value and only
subsequent horizontal motion changes it. All rows use one 160-pixel full-scale
drag distance so the single- and two-column cards share the same gesture. A
left/right cursor exposes that affordance without adding another visual
control.

Logarithmic descriptors use a two-segment logarithmic transform around their
declared midpoint. The minimum-to-midpoint domain receives the first half of
travel and midpoint-to-maximum receives the second. This retains the musical
midpoint contract while avoiding the near-minimum dead zone produced by one
power-skew curve on Attack's 0.2--4000 ms span. Parameter values continue to
update during the drag; no release-only notification or parallel display curve
is permitted.

No first-pass screenshot, palette-only resemblance, flat card grid, or stock
JUCE control with a custom background qualifies as a faithful rendition.
