# Dependency and DSP provenance

**Recorded:** 2026-07-29

This record supports independent development. It is engineering provenance,
not a legal opinion or product clearance.

## Pinned source dependencies

| Dependency | Revision | License | Purpose |
| --- | --- | --- | --- |
| [libDaisy](https://github.com/electro-smith/libDaisy) | tag `v8.1.0`, commit `9498417add4a4c76bc10737d5e9f43750a4da639` | MIT | STM32H750 startup, system clock, HAL, and GPIO |
| [TinyUSB](https://github.com/hathach/tinyusb) | tag `0.21.0`, commit `dae3f9a366bfcddbf9dcf1b48d7500286a849539` | MIT | USB device core, STM32 DWC2 driver, UAC2, and USB MIDI |

Both are Git submodules. Their full license texts remain in
`third_party/libDaisy/LICENSE` and `third_party/tinyusb/LICENSE`.

## Seed3 analog integration boundary

On 2026-07-30 the public
[Seed3 hardware page](https://docs.daisy.audio/hardware/Seed3/) and
[Seed3 datasheet](https://daisy.nyc3.cdn.digitaloceanspaces.com/products/seed3/Daisy_Seed3_datasheet.pdf)
were reviewed to plan analog bring-up. They establish the public hardware
capabilities, physical audio-output pins, output level, and grounding
recommendations. [Daisy's product page](https://daisy.audio/) separately
identifies the Seed3 codec as the TI TAC5242 and states that existing Daisy
firmware remains compatible.

The pinned libDaisy `v8.1.0` source was inspected separately. Its generic
`DaisySeed::ConfigureAudio()` implementation has explicit cases for earlier
Seed codec variants but no explicit Seed3 board or codec case. No conclusion
was drawn from source inspection alone that physical pin compatibility makes
this initializer suitable or unsuitable for Seed3.

No Seed3 codec driver, register sequence, vendor example, or third-party audio
initialization code was copied or adopted beyond the already pinned libDaisy
dependency. The unmodified MIT-licensed `AudioOutput` reference at
`third_party/libDaisy/examples/AudioOutput/AudioOutput.cpp` was built with the
pinned toolchain and flashed as a separately identified compatibility
experiment. The 75,052-byte image was read back byte for byte with SHA-256
`e7a11c7ec190b121f411b40a46e97b4692c014e4635bb64f9a72c17ad8234a18`.
It produced correctly mapped, closely balanced 220 Hz stereo on the Seed3.

This result approves the pinned libDaisy initialization path for the next
bounded analog prototype; it does not establish how the Seed3 TAC5242
implements compatibility or approve unreviewed codec code. If Variasynth
later requires behavior outside this path, the public codec and SAI contract
must be identified, its source and license recorded here, and the resulting
platform code reviewed as an independent integration. Full measurements are
in [the analog reference experiment](experiments/2026-07-30-seed3-analog-reference.md).

For later control-path planning, the same official Seed3 documentation was
reviewed on 2026-07-30. It identifies two 12-bit DAC outputs on D22 and D23
with a nominal 0–3.3 V range, codec outputs specified at 0 dBFS = 1 Vrms, and
AC-coupled codec inputs at approximately ±1.8 V. These public hardware facts
support feasibility questions only; they do not approve a filter, CV buffer,
gain stage, feedback loop, or power circuit.

## AI analog-filter brainstorming input

The user supplied a Perplexity response titled by its prompt, “I'm building a
VAST-inspired synthesizer using up to 3 of these seed 3 devices. is there
potential to add analog filters to my breadboard setup?” A local Downloads
file named `could you create a markdown document of this respo.md` contained
only a summary stub; the user later supplied the full response in
conversation.

- **Publisher:** Perplexity AI; individual model and underlying sources not
  identified
- **Access date:** 2026-07-30
- **Status:** AI-generated, user-supplied brainstorming with no citations or
  established reuse license
- **Narrow purpose:** identify possible placement classes for a physical
  analog filter
- **Influence retained:** post-DAC master filtering, codec round-trip
  filtering/feedback, and future per-node filtering as questions to compare
- **Material not used:** wording, schematic, component values, code, tables,
  presets, assets, or claims that the named TL074/TL084, LM13700,
  SSI2140/SSI2144, or CD4069UBE examples are suitable

**Disposition: Approved as functional research only.** The option categories
were independently reframed. Electrical facts
were checked against the official Seed3 documentation; circuit selection
requires primary datasheets and a new provenance entry. No confidential,
restricted, reverse-engineered, or third-party implementation material was
imported.

## Pinned build toolchain

- Arm GNU Toolchain `15.2.Rel1`
- Apple-silicon macOS, AArch32 bare-metal `arm-none-eabi`
- compiler reports GCC `15.2.1 20251203`
- official archive:
  `arm-gnu-toolchain-15.2.rel1-darwin-arm64-arm-none-eabi.tar.xz`
- SHA-256:
  `1938a84b7105c192e3fb4fa5e893ba25f425f7ddab40515ae608cd40f68669a8`
- source: [Arm GNU Toolchain downloads](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads)

The bootstrap script downloads the official archive and verifies the digest
before extraction.

## Daisy bootloader and application placement

The recoverable boot-layout experiment uses only bootloader and linker
artifacts already distributed in the pinned libDaisy `v8.1.0` submodule. It
does not import a new dependency or copy bootloader source into Variasynth.

The exact candidate bootloader is:

- file:
  `third_party/libDaisy/core/dsy_bootloader_v6_4-intdfu-2000ms.bin`;
- size: 130,188 bytes;
- SHA-256:
  `76296b6bd625e5e5dbeba2431619a0ed90ae2c0a3a99258df00a64a0b8b9ec35`;
- packaged revision: libDaisy tag `v8.1.0`, commit
  `9498417add4a4c76bc10737d5e9f43750a4da639`;
- packaged license: libDaisy's root MIT license, retained at
  `third_party/libDaisy/LICENSE`; and
- role: an unmodified Electrosmith Daisy bootloader installed in STM32
  internal flash, using the Seed's built-in USB connection for DFU and a
  nominal two-second grace period.

The public [DaisyBootloader `v6.4.0` source
tag](https://github.com/electro-smith/DaisyBootloader/tree/v6.4.0), commit
`a8900076ca547f3b2d9922285ddbf15a307015df`, was inspected on 2026-07-31 for
the narrow questions of binary origin, application storage, execution
placement, and recovery behavior. Its distributed
`dist/dsy_bootloader_v6_4-intdfu-2000ms.bin` is exactly 130,188 bytes and has
the same SHA-256 as the pinned libDaisy copy. No source, build system, Cube
code, descriptor wording, or custom bootloader asset was imported from that
repository. The upstream tag has no separate root license file; Variasynth's
reuse is limited to the exact binary packaged under the already adopted
MIT-licensed libDaisy revision.

The same official `v6.4.0` source was inspected after a deterministic QSPI
upload mismatch, solely to determine whether upload could establish
installed-byte integrity. Its `shared/dfu.cpp` read path returns a status enum
cast to the byte pointer required by the USB DFU media callback and forms its
QSPI read address from the dereferenced source byte. Variasynth does not copy
or patch that code. The experiment records QSPI upload as unavailable and
keeps stronger storage attestation as a separate assurance gate.

Electrosmith's current public [Daisy bootloader
documentation](https://docs.daisy.audio/tutorials/_a7_Getting-Started-Daisy-Bootloader/)
and the pinned copy under `third_party/libDaisy/doc/md/` were reviewed on
2026-07-31. They establish the official `BOOT_SRAM` and `BOOT_QSPI` modes,
the QSPI application address `0x90040000`, the four reserved 64 KiB QSPI
sectors, the 480 KiB SRAM-copy bound, the 7,936 KiB execute-in-place region,
and the requirement that boot-managed applications leave internal flash for
the Daisy bootloader. The pinned MIT-licensed SRAM and QSPI linker scripts are
used unmodified as the first controlled candidates.

The public [Seed3 hardware
page](https://docs.daisy.audio/hardware/Seed3/) was reviewed on 2026-07-31 for
the narrow compatibility question. It identifies the Seed3 as pin-to-pin and
footprint compatible with the original Seed and records the relevant 8 MB
flash capacity. This, the official current bootloader documentation, and the
exact upstream distribution match support a controlled spare-board trial.
They do not prove that this exact v6.4 binary has already booted this Seed3 or
that its real-time behavior matches direct internal execution. The experiment
therefore requires bootloader readback, no-application behavior, immutable
ROM-DFU recovery, repeatable application boot, and measured PhaseFold
headroom before acceptance.

**Disposition: Approved for controlled reuse.** Approval is limited to the
exact packaged bootloader binary and pinned linker scripts above. It does not
approve an unpinned bootloader update, source fork, custom descriptor,
different DFU port, or production deployment claim. Full gates and identities
are in [the boot-layout experiment](experiments/2026-07-31-boot-layout.md).

The 2026-08-02 USB `BOOT_SRAM` development surface reuses that exact approved
bootloader binary, unmodified SRAM linker script, pinned libDaisy revision,
and existing original QSPI-attestation implementation. It adds no dependency,
upstream source, copied descriptor, example code, asset, preset, or product
claim. Host/static acceptance is recorded in
[the USB BOOT_SRAM experiment](experiments/2026-08-02-usb-boot-sram-development-surface.md);
hardware behavior remains outside that disposition.

## Persistent Performance QSPI boundary

The D-039 candidate reuses only the already pinned libDaisy `v8.1.0` QSPI
driver at `third_party/libDaisy/src/per/qspi.{h,cpp}` under the same retained
MIT licence. That source was inspected on 2026-08-15 for four narrow platform
facts: memory-mapped reads, indirect page programming, 4 KiB sector erasure,
and the driver's refusal to program while code executes directly from QSPI.
No new dependency, upstream revision, example, filesystem, wear-leveling
library, vendor storage format, preset, or asset was adopted.

Variasynth's two-sector Performance journal, record header, generation and
revision rules, canonical payload placement, CRC coverage, commit-marker-last
transaction, fallback policy, and host NOR fault fixture are original project
integration code derived from its predeclared atomicity and authority
requirements. They do not copy a commercial instrument's storage model or
serialize libDaisy structures. The already approved Daisy bootloader
documentation supplies only the QSPI application boundary; Variasynth narrows
that boundary by reserving its own final aligned 64 KiB block.

**Disposition: approved for the private host/static candidate under the pinned
libDaisy dependency.** Hardware acceptance, flash endurance under product use,
future bootloader/update preservation, and public distribution remain separate
engineering and licence gates. The evidence boundary is recorded in
[`2026-08-15-persistent-last-performance.md`](experiments/2026-08-15-persistent-last-performance.md).

## USB descriptor lineage

`firmware/src/platform/usb_descriptors.c` is original integration code composed
with TinyUSB's public descriptor macros and informed by TinyUSB's
MIT-licensed UAC2 examples. The file carries a TinyUSB attribution and SPDX
identifier. It does not copy a third-party commercial instrument descriptor.

The prototype uses TinyUSB's example-space VID `0xCAFE` and a local PID only
for bench testing. A legitimately assigned USB identity is required before
distribution.

## Acknowledged functional design lineage

Variasynth's motivating synthesis influence is
[Kurzweil's V.A.S.T.](https://kurzweil.com/k2061/): Programs and Layers derive
musical identity from configurable DSP algorithms and signal paths rather
than one fixed voice topology. The modern K2061 is the project's contemporary
functional reference for this architecture-depth axis. The project adopts
that high-level variable-architecture thesis, not Kurzweil's implementation,
algorithms, parameter presentation, presets, content, formats, or identity.

The four-Part device workflow draws separate functional inspiration from
[Elektron's Syntakt machine model](https://www.elektron.se/wp-content/uploads/2026/03/Syntakt-User-Manual_ENG_OS1.40_260304.pdf):
distinct synthesis identities expose tailored, immediately playable controls
within a track-oriented instrument. Variasynth's internal **Structure** and
performance-facing **Machine** distinction is original to this project and
remains independent of Elektron's code, hardware topology, UI, sequencer,
parameter pages, presets, and terminology system.

The intended synthesis catalog is four distinct original
Structure/Machine identities across a four-Part instrument. Current PhaseFold
firmware implements only the first Structure with four Part presets. Those
presets are not counted as four Machines.

These third-party names identify and bound design influences. Variasynth is
not affiliated with, endorsed by, compatible with, or presented as an
emulation of Kurzweil or Elektron products.

### K2061 and K20 Series functional-context review

- **Sources:** [Kurzweil K2061 product page](https://kurzweil.com/k2061/) and
  [K20 Series Musician's Guide, revision 004b](https://kurzweil.com/wp-content/uploads/2025/10/K2088-Musician_s-Guide_004b.pdf)
- **Publisher:** Kurzweil Music Systems
- **Access date:** 2026-07-30
- **Status:** Public competitor product information and manual; functional
  context only
- **Narrow question:** Which aspects of the current V.A.S.T. incarnation
  express the architectural motivation for a much smaller,
  machine-oriented Variasynth?
- **Influence retained:** Architecture and depth as the synthesis reference;
  variable serial and parallel DSP paths, layered processing, routing as a
  sound-design dimension, multi-timbral composition, and 48 kHz as a credible
  modern synthesis rate
- **Material not used:** Code, algorithms, wiring diagrams, manual wording or
  organization, parameter names or order, interface layouts, file formats,
  presets, samples, effect chains, factory content, assets, or compatibility
  behavior

**Disposition: Approved as functional research only.** The K2061's feature
counts establish scale context, not Variasynth requirements. The resulting
four-Part, small-pool, four-Structure translation and its prose were written
for this project. No confidential, restricted, reverse-engineered, or
third-party implementation material was consulted or imported.

## Original DSP implementation

The engine and PhaseFold Structure were written for Variasynth in this
repository. No commercial synthesizer source, firmware, preset data, samples,
disassembly, leaked material, or third-party parameter layout was used.

The implementation uses public signal-processing concepts:

- linear interpolation and wavetable lookup;
- PolyBLEP correction for a sawtooth discontinuity;
- first-order antiderivative antialiasing for a sine transfer function;
- selective two-times oversampling and low-pass decimation;
- topology-preserving state-variable filtering;
- exponential envelope segments;
- equal-power panning; and
- a first-order DC-blocking high-pass.

The antiderivative method is grounded in Julian D. Parker, Vadim Zavalishin,
and Efflam Le Bivic, “Reducing the Aliasing of Nonlinear Waveshaping Using
Continuous-Time Convolution,” DAFx-16:
https://www.dafx.de/paper-archive/2016/dafxpapers/20-DAFx-16_paper_41-PN.pdf

The current `AdaaSineFolder` independently specializes the public first-order
difference-quotient method to `f(x) = sin(x)`, whose antiderivative is
`F(x) = -cos(x)`, with a midpoint fallback near zero input difference.

## Prior-project crackle diagnosis

After the first Variasynth hardware listening test exposed intermittent
crackles during repeated voice stealing, the user identified the private,
history-preserving repository of an earlier instrument project of their own
as relevant prior work. The diagnostic review examined these user-controlled
GPL-3.0-only commits in that repository:

- `4831bcb`: an early held-output crossfade experiment;
- `bac4b43`: smoothed voice-count headroom;
- `c806c96`: asymmetric headroom smoothing; and
- `73dac67`: the final active-retrigger and velocity-smoothing fix.

No code from that project was copied into Variasynth. The behavioral lesson was
independently implemented in C++: preserve oscillator, nonlinear, decimator,
filter, and envelope state when an occupied slot is reassigned within a Part;
continue the envelope from its current level; and smooth a changed velocity.
Variasynth does not use the earlier project's per-Part voice-count gain law,
so its headroom fixes do not apply to this fixed-gain prototype. Regression tests
exercise both no-op retrigger continuity and a different-note same-Part steal.

Variasynth additionally requires a case the earlier project's fixed per-Part
pools did not: an occupied shared slot can change Part, Structure parameters,
level, and pan. That transition was designed for this platform rather than
derived from the earlier project. A fixed-cost slot wrapper renders the live old Structure through a
48-sample smoothstep fade, initializes the new Structure only after reaching
zero, and then applies a 48-sample fade-in. It uses no dynamic allocation,
trigonometric hot-path call, frozen sample, or concurrent ninth voice.

A later native CoreAudio capture showed that recurring audible bursts were
already encoded in continuous device samples at 48-frame event cadence.
Independent host stress then reproduced the same order of sample step with
Variasynth's unsmoothed level, pan, filter-cutoff, and filter-morph controls.
The resulting C++ implementation smooths active-voice pitch and audible
parameter targets while initializing fresh voices immediately behind a
zero-level attack. The state-variable filter smooths its physical frequency
and damping terms and recomputes the dependent normalization so intermediate
states preserve the topology. This diagnosis and implementation were
developed from Variasynth captures and tests; no smoothing code from the
earlier project was copied.

The live smoothing trial made transitions cleaner but did not remove the
exact Bitwig clip's recurring bursts. That result prevents the control-step
hypothesis from being promoted to a root-cause claim. A clean deterministic
Part 2 arpeggio also showed that sequential notes alone are insufficient to
reproduce the recorded waveform. The next instrumentation was therefore
designed from Variasynth's own captures: it distinguishes first-frame
render-boundary steps from within-block motion and records the immediately
preceding MIDI event context. This diagnostic pivot also contains no source
from the earlier project.

## Prior-project agent-workflow research

On 2026-07-29 the current checkout of the same earlier project, at commit
`d6f0ce8`, was reviewed specifically for its root `AGENTS.md` and
`.agents/skills/` system. Its history-preserving archive repository was not
inspected for this work.

Variasynth adopted the general documentation architecture:

- a concise, always-loaded root agent contract;
- intent-routed procedural skills under a provider-neutral `.agents/` home;
- an explicit index for agents that do not auto-discover skills; and
- provider-specific discovery shims kept local and ignored.

No skill text, Rust code, CM5 deployment procedure, Lua API, persisted schema,
or crate layout from that project was copied. The Variasynth playbooks were written for
its C++ bare-metal render path, verified ROM-DFU workflow, direct CoreAudio
capture, experiment-evidence discipline, Structure development, and
independent-development requirements. That project's Lua and schema skills
were deliberately not recreated because those subsystems do not exist here.

## Machine 2 modal-body research sources

The first Machine 2 research slice was predeclared on 2026-07-31 before its
offline reference was implemented. It consults public scientific material for
the limited purpose of deriving an original, fixed-capacity exciter-to-modal-
body Structure.

### Physical Audio Signal Processing modal representation

- **Source:** Julius O. Smith III, [Physical Audio Signal Processing: Modal
  Representation](https://www.dsprelated.com/freebooks/pasp/Modal_Representation.html)
  and [Modal Expansion](https://www.dsprelated.com/freebooks/pasp/Modal_Expansion.html)
- **Publisher/author:** Julius O. Smith III; public author textbook hosted by
  DSPRelated
- **Access date:** 2026-07-31
- **Status:** Public scientific/educational source; consulted as mathematics
  and functional background, not as imported source code
- **Narrow purpose:** establish the standard source-filter interpretation of
  modal synthesis, the parallel second-order resonator representation, and
  the relationship between a complex pole's angle/radius and modal frequency
  and damping
- **Influence retained:** an independently written fixed bank of stable modal
  rotations whose coefficients are prepared outside rendering
- **Material not used:** example code, measured instrument responses, mode
  tables, presets, parameter presentation, diagrams, prose, or assets

### DAFx-23 rectangular resonator model

- **Source:** Michele Ducceschi, Stefan Bilbao, and Craig J. Webb,
  [“Real-Time Modal Synthesis of Nonlinearly Interconnected
  Networks”](https://dafx.de/paper-archive/2023/DAFx23_paper_17.pdf),
  Proceedings of DAFx-23
- **Publisher/authors:** International Conference on Digital Audio Effects;
  Ducceschi, Bilbao, and Webb
- **Access date:** 2026-07-31
- **Status:** Public peer-reviewed paper, distributed under CC BY 4.0
- **Narrow purpose:** confirm the public rectangular-domain mode-shape and
  tension/rigidity frequency relationships, finite modal truncation, bounded
  strike excitation, and the dissipative unforced-energy requirement
- **Influence retained:** an independently derived normalized two-dimensional
  modal lattice with fixed integer mode pairs, bounded polynomial contact
  excitation, and strictly sub-unit pole radii
- **Material not used:** the paper's nonlinear connection model, solver,
  matrices, code, plugin architecture, parameter values, figures, wording, or
  audio examples

**Disposition: Approved for independent mathematical derivation.** The alpha
does not reproduce a measured or commercial instrument. Its fixed mode set,
normalized coefficient mapping, excitation polynomial, controls, code, tests,
and demonstration content are authored for Variasynth. No competitor manual,
firmware, preset, sample, extracted table, restricted material, or third-party
implementation is used. Nonlinear modal coupling remains outside this
approval and requires a new derivation and stability record if pursued.

## Minimum two-Structure host seam

The 2026-07-31 host seam composes only the existing independently implemented
PhaseFold and modal-body alpha. It introduces original fixed-capacity
`StructureId`, typed one-Layer Program, prepared note-start, resident voice
selection, and zero-boundary lifecycle code authored for Variasynth. No new
paper, textbook, manual, source repository, dependency, submodule revision,
preset, sample, parameter presentation, protocol, or external implementation
was consulted or imported for this composition.

The listener's Karplus–Strong comparison is retained only as a bounded audible-
family observation in the Machine 2 experiment. It did not inform the modal
algorithm or this seam and is not used as a Structure, Machine, parameter, or
implementation name. `ModalBody` remains a descriptive internal topology
identifier; `StrikeGrid` remains an unreviewed naming idea and is not adopted
by the source change.

**Disposition: Independent composition recorded.** The seam reuses project-
owned types under ordinary C++14 object lifetime and adds no third-party code
or licensing obligation. It is an engineering provenance record, not legal,
trademark, patent, or release clearance.

The subsequent four-Part/eight-slot host routing slice composes that same
project-owned seam with the existing Variasynth fairness policy. No external
algorithm, source repository, dependency, paper, preset, protocol,
presentation, or asset was consulted or added. The statement-only allocator
source is a verbatim extraction of Variasynth's own accepted
`Engine::SelectVoice` body; an initial generic template was rejected when it
changed firmware code generation.

**Disposition: Independent routing composition recorded.** This extends the
engineering provenance record only. It does not adopt `StrikeGrid` or any
other product-facing Machine name, nor does it provide legal, trademark,
patent, or release clearance.

The minimum host Performance publication adds only a fixed four-Program value,
full validation before mutation, and a bounded assignment-generation boundary
to project-owned routing code. No external state model, file format, protocol,
implementation, dependency, or product presentation was consulted or copied.

**Disposition: Independent state composition recorded.** The prototype is not
a persisted format and does not claim another instrument's kit, Performance,
or multitimbral storage compatibility.

## Common digital output-filter research sources

The 2026-08-02 common per-voice output-filter slice was predeclared before its
DSP implementation. It consults two public primary technical references only
to establish the mathematics of a linear trapezoidal-integrated state-variable
filter. The control law, bounds, lifecycle composition, C++ implementation,
tests, and musical presentation are authored independently for Variasynth.

### The Art of VA Filter Design

- **Source:** Vadim Zavalishin, [*The Art of VA Filter Design*, revision
  2.1.2](https://www.native-instruments.com/fileadmin/ni_media/downloads/pdf/VAFilterDesign_2.1.2.pdf),
  Native Instruments, 2020
- **Access date:** 2026-08-02
- **Status:** Public author textbook. Its notice permits redistribution only
  when the complete, unmodified book and notice are retained; Variasynth does
  not redistribute it or rely on that notice as a source-code license.
- **Narrow purpose:** confirm trapezoidal integration, bilinear-transform
  cutoff prewarping, the linear state-variable prototype, and the requirement
  to solve coupled feedback coherently rather than interpolate dependent
  coefficients independently
- **Material not used:** prose, diagrams, source code, example parameter
  values, nonlinear models, saturation designs, or product presentation

### Linear trapezoidal SVF technical paper

- **Source:** Andrew Simper, [“Linear Trapezoidal Integrated State Variable
  Filter With Low Noise
  Optimisation”](https://www.cytomic.com/files/dsp/SvfLinearTrapOptimised.pdf),
  Cytomic, 2011
- **Access date:** 2026-08-02
- **Status:** Public author technical paper bearing its author's copyright; no
  source-code license or permission to copy an implementation is asserted or
  relied upon
- **Narrow purpose:** independently check the closed-form linear solution and
  binary32 state-update conditioning against the ideal two-integrator circuit
- **Material not used:** notebook expressions, code, plots, wording, parameter
  ranges, nonlinear extensions, product behavior, presets, or assets

**Disposition: Approved for independent mathematical derivation.** The
Variasynth implementation starts from the ideal linear state equations,
derives one original fixed-capacity stereo low-pass Block, and records the
derived equations and controls in its experiment. No third-party source code,
competitor firmware, manual, preset, panel, sample, trademark, or restricted
material is used. This approval does not cover a nonlinear filter, saturation,
self-oscillation, a copied implementation, or the separately deferred physical
analog-filter path.

### Velocity-shaped filter-contour extension

The 2026-08-02 filter-contour slice adds no external source, dependency, code,
table, preset, panel, or parameter presentation. Its functional requirement was
written before implementation: a bipolar, note-triggered, velocity-scaled
one-shot contour modulates the already accepted common filter while leaving
amplitude lifecycle and Structure state untouched.

The contour is an **independent derivation** from the project's existing 60 dB
time convention and the accepted prewarped-cutoff representation documented
above. Preparation derives exact clamped frequency endpoints, one prewarped
ratio, and one exponential decay coefficient; the physical voice evolves that
fixed state through bounded multiplication and coherent filter-coefficient
reconstruction. No third-party envelope implementation or competitor control
surface was consulted or reproduced. The Zavalishin and Simper sources above
remain relevant only to the underlying linear filter mathematics and do not
supply this control law, ranges, naming, velocity behavior, or implementation.

**Disposition: Independent derivation implemented and accepted.** The contract
was predeclared at `e5450d2`; source `9fda2d4` implements it and passes the
host/static gates recorded in
[`experiments/2026-08-02-filter-contour.md`](experiments/2026-08-02-filter-contour.md).
No external source entered between declaration and implementation. Approval is
limited to this linear filter-contour facility. It does not approve a generic
modulation graph, nonlinear filter, amplitude envelope, copied preset behavior,
or a change to any Machine's lifecycle.

## Common live equal-power pan

The 2026-08-02 live-pan slice adds no external source, dependency, code, table,
preset, panel, manual, asset, or third-party parameter presentation. It
centralizes the equal-power sine/cosine law and CC 10 role that were already
present independently in all four Variasynth Structures.

The moving vector is an **independent derivation** from the standard angle-
addition identities. Target gains are prepared with the existing sine/cosine
law. Each audio frame then rotates that two-dimensional vector with fixed
multiply/add arithmetic; the bounded per-sample sine and cosine increments are
independently expressed finite Taylor polynomials. An exact sample counter
snaps to the prepared target after five milliseconds, so accumulated
binary32 error never defines the endpoint. Independent binary64, unit-power,
rapid-retarget, endpoint, lifecycle, and resolved-image checks bound the
implementation.

**Disposition: Independent derivation implemented and accepted.** The contract
was predeclared at `cd6513f`; source `13e8d9a` implements it and passes the
host/static gates recorded in
[`experiments/2026-08-02-live-pan.md`](experiments/2026-08-02-live-pan.md).
No external source entered between declaration and implementation. Approval is
limited to this common physical-voice pan law. It does not approve a pan
modulation source, width control, spatial effect, copied mixer design, or
persisted Performance surface.

## Shared stereo motion research sources

The 2026-08-02 shared stereo-motion effect was specified in original project
terms before these sources were consulted. External research is limited to the
standard mathematical foundation for time-varying fractional-delay reads and
the documented tradeoffs of linear interpolation. The topology, quadrature
stereo relationship, fixed delays, ranges, convex mix, smoothing, controls,
routing semantics, storage, tests, and name are independently authored for
Variasynth.

### Physical Audio Signal Processing — time-varying delay effects

- **Title:** [Time-Varying Delay Effects](https://www.dsprelated.com/freebooks/pasp/Time_Varying_Delay_Effects.html),
  from *Physical Audio Signal Processing*
- **Author:** Julius O. Smith III
- **Edition / access:** public online 2010-edition material; accessed
  2026-08-02
- **Status:** public scientific/educational source; copyright retained; no
  source-code reuse proposed
- **Narrow purpose:** confirm the general formulation `y(t) = x(t - D(t))`,
  the need for interpolated reads at fractional time-varying delays, and the
  relationship between delay motion and frequency shift
- **Influence retained:** mathematical and functional facts only
- **Material not used:** the page's example code, pointer layout, named effects,
  parameters, diagrams, tables, wording, linked implementations, or presets

### Physical Audio Signal Processing — delay-line interpolation

- **Title:** [Delay-Line Interpolation](https://www.dsprelated.com/freebooks/pasp/Delay_Line_Interpolation.html),
  from *Physical Audio Signal Processing*
- **Author:** Julius O. Smith III
- **Edition / access:** public online 2010-edition material; accessed
  2026-08-02
- **Status:** public scientific/educational source; copyright retained; no
  source-code reuse proposed
- **Narrow purpose:** confirm the two-neighbor linear interpolation equation,
  its one-zero FIR interpretation, its exact DC behavior, and its increasing
  high-frequency error
- **Influence retained:** the independently restated weighted-neighbor equation
  and the requirement to measure its finite-band behavior
- **Material not used:** source code, figures, tables, prose, higher-order or
  allpass implementations, library classes, or feedback-loop designs

The source notes that interpolation error matters especially inside nearly
lossless feedback loops. Variasynth's declared Block deliberately has no
feedback and uses a convex dry/delayed mix, so it does not import or require an
allpass feedback-delay design. Linear interpolation is accepted only if the
predeclared double-reference, stereo, output, transition, and spectral-bound
gates pass. Listening remains a separate requirement before the uninstalled
source capability receives musical or hardware acceptance.

**Disposition: Fresh independent derivation implemented and host/static
accepted.** Warm-history Candidate A and primed-dry Candidate B remain rejected
and removed uncommitted. The
[re-entry declaration](experiments/2026-08-02-stereo-motion-effect-reentry.md)
froze the project mathematics at `9141c20`; fresh source `e34ebe0` implements
that contract and reruns every gate without recovering rejected files or
inheriting an old test result. No new external source was consulted between
declaration and implementation. No external code, dependency, table, preset,
asset, panel, parameter presentation, competitor material, or restricted source
is approved. Acceptance is limited to the recorded uninstalled global Block;
it does not approve Part sends, another effect, a copied presentation, or an
effects/master topology. This record is engineering provenance, not legal
clearance.

## Shared Space feedback-network research sources

The 2026-08-03 Shared Space experiment was first bounded in Variasynth terms:
one short global post-mix decay, exact dry, a one-second ceiling, fixed external
history, no Part sends, and no generic effect rack. Public sources were then
consulted only for the feedback-network mathematics, stability proof, delay-
length design checks, and controller-number collision audit. The topology,
four line lengths, stereo vectors, control ranges, smoothing, tail clearing,
storage boundary, code, tests, listener fixture, and presentation are authored
for this project.

### Physical Audio Signal Processing — feedback delay networks

- **Source:** Julius O. Smith III, [FDN Reverberation](https://www.dsprelated.com/freebooks/pasp/FDN_Reverberation.html),
  [Householder Feedback Matrix](https://www.dsprelated.com/freebooks/pasp/Householder_Feedback_Matrix.html),
  [FDN Stability](https://www.dsprelated.com/freebooks/pasp/FDN_Stability.html),
  [Choice of Delay Lengths](https://www.dsprelated.com/freebooks/pasp/Choice_Delay_Lengths.html),
  and [Damping Filters for Reverberation Delay Lines](https://www.dsprelated.com/freebooks/pasp/Damping_Filters_Reverberation_Delay.html),
  from *Physical Audio Signal Processing*
- **Author/publisher:** Julius O. Smith III; public author textbook hosted by
  DSPRelated
- **Access date:** 2026-08-03
- **Status:** public scientific/educational source; copyright retained; no
  source-code reuse proposed
- **Narrow purpose:** confirm the standard cross-coupled delay-network form,
  the orthogonal four-dimensional Householder reflection, the sufficient
  sub-unit-gain stability condition, mutually prime delay guidance, the
  mode-density heuristic, and first-order per-line damping as a legitimate
  bounded approximation
- **Influence retained:** mathematical and functional facts only, independently
  restated and tested
- **Material not used:** source code, figures, diagrams, prose, example delay
  values, Faust or other library implementations, room models, presets,
  parameter ranges, names, UI, output matrices, tuning, or audio assets

The rejected candidate's lengths `[1399, 1777, 2069, 2539]` were independently chosen
primes nearest original 29/37/43/53 ms targets and total 7,784 samples. The
input/output sign vectors are the four normalized columns of an elementary
4x4 Hadamard matrix. Candidate `5ccb7cf` used the cited mathematical formula
`H(x) = x - 0.5*sum(x)` without recovering or translating example code from
the sources; revert `4c19535` removes it from current source.

### MIDI controller-number audit

- **Source:** MIDI Association, [MIDI 1.0 Control Change Messages (Data
  Bytes)](https://midi.org/midi-1-0-control-change-messages)
- **Publisher:** MIDI Association
- **Access date:** 2026-08-03
- **Status:** public protocol reference; no source code or proprietary detailed
  specification imported
- **Narrow purpose:** avoid assigning the candidate to Bank Select, Channel
  Mode, or an already standardized effect-depth controller
- **Influence retained:** CC 85, 86, and 87 are publicly listed as undefined
  and are used only as provisional Variasynth controls
- **Material not used:** wording, tables, diagrams, trademarks, profiles,
  registered parameters, compatibility claims, or a general MIDI behavior

**Disposition: Rejected candidate provenance retained.** The source review was
limited to the exact candidate frozen in
[`experiments/2026-08-03-shared-space-effect.md`](experiments/2026-08-03-shared-space-effect.md).
That candidate later failed its mixed-catalog host-cost gate and was reverted.
There is no current approval for a Shared Space implementation, CC 85–87, or
product name. This record does not approve copied reverb code, borrowed delay
constants, a Schroeder, Freeverb, Zita, Faust, commercial, or library
implementation, a hall model, clocked delay, modulation, Part-send graph,
preset, impulse response, or future revival. Passing host mathematics did not
substitute for the unrun external-SDRAM hardware evidence.

## Phasine additive resonant-accent declaration

The 2026-08-03 additive-accent experiment consults no new external paper,
source code, table, waveform, preset, product manual, control layout, asset, or
competitor implementation. It independently defines elementary linear
superposition over the two signals already implemented inside Phasine:
`signal = phase_warp + 0.5 * resonance_amount * resonant_burst`. The half-scale
constant is an original bounded engineering choice for evaluation, not a value
recovered from another instrument. Its purpose is to retain the phase-warp core
at exact unity while adding no more than one-half of the existing hard-synced,
windowed burst.

The existing bounded functional acknowledgment of mid-1980s Casio phase-
distortion instruments remains intact. No Casio waveform set, source,
algorithm text, patent expression, parameter naming, preset, panel, manual,
marketing language, or compatibility behavior was consulted or imported for
this change. No prior-project material or commercial synthesizer source
informed it.

**Disposition: independently derived candidate evaluated and rejected.**
Candidate `e5a483d` implemented only the declared elementary law and passed its
mathematical, identity, alias, level, safety, cost, layout, sanitizer, and
firmware gates. It failed the required shared-gain listener comparison because
the nine-value additive sequence sounded static rather than like a useful
resonance progression. Forward restoration `4d26ef8` removes the implementation
and its experiment tools. The exact contract and negative evidence are in
[`experiments/2026-08-03-phasine-additive-resonant-accent.md`](experiments/2026-08-03-phasine-additive-resonant-accent.md).
This record preserves independent-development provenance; it does not approve
the rejected sound law, a larger or nonlinear accent, a modified burst, live
modulation, product behavior, or legal clearance.

## Phasine Channel Pressure route

The 2026-08-02 Channel Pressure slice adds no external DSP source, dependency,
code, table, preset, panel, manual, asset, competitor mapping, or third-party
parameter presentation. MIDI Channel Pressure status `0xDn` is used only as a
standard protocol message. Variasynth's destination, bipolar CC 31 depth,
default relationship, five-millisecond composition rule, held-start behavior,
alias-ceiling ownership, diagnostics, tests, and host sender were specified in
project terms before implementation.

**Disposition: Original route implemented and host/static accepted.** The
contract was frozen at `862156c`; source `4501734` implements it and passes the
gates recorded in
[`experiments/2026-08-02-phasine-channel-pressure.md`](experiments/2026-08-02-phasine-channel-pressure.md).
No external source was consulted between declaration and implementation.
Acceptance is limited to this one direct Part-pressure-to-Phasine-brightness
relationship. It does not approve a generic matrix, Expression syntax, MIDI
Polyphonic Expression, copied controller surface, persisted modulation schema,
LFO, or route for another Machine.

## Common output-filter key tracking

The 2026-08-02 key-tracking slice adds no external DSP source, dependency,
code, table, preset, panel, manual, asset, competitor mapping, or third-party
parameter presentation. The pitch-to-octave relationship, C4 reference,
bipolar CC 14 mapping, per-note ownership, live-filter composition, compact
Q1.15 representation, clamps, tests, and presentation were independently
specified for Variasynth before implementation.

**Disposition: Original relationship implemented and host/static accepted.**
The contract was frozen at `3e8d8c9`; source `12bb256` implements it and passes
the gates recorded in
[`experiments/2026-08-02-common-filter-key-tracking.md`](experiments/2026-08-02-common-filter-key-tracking.md).
No external source was consulted between declaration and implementation.
Acceptance is limited to this one common next-strike output-filter relationship.
That slice did not itself approve a generic modulation matrix, copied
key-follow surface, common amplitude envelope, LFO, response morph,
persistence format, or another Machine route; the separately declared response
slice below has its own narrower disposition.

## Common output-filter response

The 2026-08-02 response slice adds no external DSP source, dependency, code,
table, preset, panel, manual, asset, competitor mapping, or third-party
parameter presentation. Its high-pass output is independently derived as the
algebraic balance of Variasynth's accepted state-variable recurrence; the
low–band–high interpolation law, bipolar Q1.7 representation, CC 15 mapping,
per-strike ownership, lifecycle composition, tests, and presentation were
specified for Variasynth before implementation.

The public Zavalishin and Simper references already recorded for the common
filter remain relevant only to the underlying accepted linear state-variable
mathematics. They did not supply this response mapping, controller surface,
storage design, code, or tests.

**Disposition: Original response relationship implemented and host/static
accepted.** The contract was frozen at `826dee1`; source `0a5a57d` implements
it and passes the gates recorded in
[`experiments/2026-08-02-common-filter-response.md`](experiments/2026-08-02-common-filter-response.md).
No external source was consulted between declaration and implementation.
Acceptance is limited to this one common next-strike output-filter response.
It does not approve a generic modulation matrix, copied filter-mode surface,
common amplitude envelope, LFO, another filter, persistence format, or another
Machine route.

### Live timing experiment

The 2026-08-03 live-response declaration adds no external DSP source,
dependency, code, table, preset, panel, manual, asset, competitor mapping, or
third-party parameter presentation. It retains the accepted low/band/high
signals, interpolation, Q1.7 representation, and CC 15 map. The only new
hypothesis is an independently specified scalar trajectory using Variasynth's
existing five-millisecond/60 dB smoothing convention, explicit exact
termination, fixed-size internal state repacking, and bounded Part-qualified
publication.

No external source was consulted for the declaration. The existing Zavalishin
and Simper references remain limited to the underlying accepted state-variable
mathematics and do not supply the live route, timing, storage, callback policy,
tests, listener fixture, or product behavior. No prior-project or commercial
synthesizer material informed it.

**Disposition: independently specified candidate evaluated and rejected on
host cost.** Candidate `4d908ff` implemented only the declared representation
and route. The corrected moving/stable gate failed on Phasine and Stringline;
forward restoration `e022ea1` removed the candidate exactly. No external
material was consulted during implementation, no listener or hardware gate
was credited, and the accepted next-strike response provenance above remains
unchanged. The exact contract and result are in
[`experiments/2026-08-03-live-output-filter-response.md`](experiments/2026-08-03-live-output-filter-response.md).
This result is not product acceptance, legal clearance, a generic modulation
route, or hardware authorization.

## Four-Part factory defaults

The 2026-08-03 factory-default declaration adds no external DSP source,
dependency, code, table, waveform, sample, competitor parameter page, factory
bank, commercial firmware, prior-project content, controller template, preset,
panel,
manual, asset, or third-party parameter presentation. The four provisional
names, musical roles, typed parameter combinations, stereo positions, common
filter relationships, fixture, and acceptance gates were independently
specified for Variasynth from its already accepted Structures and parameter
domains before implementation.

**Current disposition: independently composed factory defaults pass the
objective host/static and exact shared-gain listener gates and are installed in
the CRC-attested Seed 1 image.** Deployment identity and idle diagnostics pass;
later ordinary Bitwig play produced sound but did not add a captured active-load
fixture. The exact candidates, measurements, listener identity, and rollback
are frozen in
[`experiments/2026-08-03-four-part-factory-defaults.md`](experiments/2026-08-03-four-part-factory-defaults.md).
No external source was consulted between declaration and implementation. The
listener accepted the complete four-Part artifact while noting that Frostbow
resembles the wider Glassine family; no retuning was requested. This record is
not trademark clearance, serialized preset-format approval, or editor
behavior.

## Host Factory library contrast expansion

The 2026-08-15 Factory-library expansion is independently composed
Variasynth content. Its only design inputs were the project's own accepted
Modaline, Stringline, Phasine, and Glassine implementations; their existing
typed parameter domains; the four original Factory Programs above; and exact
host renders from the Variasynth Engine. No external synthesizer preset,
factory bank, manual, parameter page, sample, recording, patch sheet, source
code, model output trained or prompted from a named commercial sound, or
third-party content asset was consulted or adopted.

The four alternate musical purposes were declared before the frozen host run:
Clay Knock is a short damped broad-contact Modaline body; Low Loom is a soft,
dark, low-noise Stringline; Arc Bloom is a smoother, longer and more resonant
Phasine gesture; and Rosin Current is a slower, darker, higher-pressure
Glassine friction voice. `Counterform` groups those four original Programs as
one alternate four-Part Performance without adding a sound engine, sample,
dependency, protocol field, or device-resident catalog.

AI assistance proposed and checked parameter combinations, tests, working
names, and documentation against the repository-owned DSP. That assistance is
treated as untrusted creative and technical input: exact portable-state and
render gates are required, the owner listening checkpoint remains separate,
and the working names have not received trademark clearance.

**Current disposition: independently composed private-development Factory
content candidate.** The exact question, declared contrasts, objective host
gates, measurements, and still-open owner/Bitwig checkpoint are recorded in
[`experiments/2026-08-15-factory-library-expansion.md`](experiments/2026-08-15-factory-library-expansion.md).
This disposition does not approve public preset distribution, product naming,
device installation, or audible acceptance.

## Master DC-blocker subnormal termination

The 2026-08-03 master-tail correction adds no external source, dependency,
algorithm text, table, preset, panel, manual, asset, competitor mapping, or
third-party parameter presentation. It reuses the exact `1e-20` small-state
threshold already present in Variasynth's common output filter and stereo-motion
state, applying it to the independently identified master `DcBlocker` subnormal
fixed point.

**Disposition: host/static accepted prerequisite.** The binary32 reference,
exact-zero regression, fixed-state identity, alternating cost evidence,
sanitizers, and embedded placement checks pass as recorded in
[`experiments/2026-08-03-dc-blocker-subnormal-tail.md`](experiments/2026-08-03-dc-blocker-subnormal-tail.md).
Acceptance is limited to terminating master state strictly below `1e-20`; it is
not a general flush-to-zero policy, audible filter change, product feature, or
legal clearance. The source is installed in the attested image, while active
hardware cost remains uncredited.

## JUCE controller-surface dependency

- **Dependency:** [JUCE](https://github.com/juce-framework/JUCE)
- **Revision:** tag `8.0.12`, commit
  `29396c22c93392d6738e021b83196283d6e4d850`
- **License stated by the pinned source:** framework modules dual-licensed
  under AGPLv3 or the commercial JUCE 8 licence; bundled dependency licences
  remain in the JUCE tree
- **Purpose:** macOS VST3 MIDI-effect and Standalone wrappers, MIDI buffers,
  versioned plug-in state, and stock development controls
- **Build boundary:** fetched only by the explicit `controller/` CMake project;
  the firmware and ordinary host routing suite do not depend on JUCE
- **Status:** build-time dependency; distribution of a built bundle is not
  approved until the owner selects and records the applicable JUCE licensing
  path, signing, notarization, and bundled-notice obligations

A sibling plug-in project by the same author was inspected only to
establish the already used
JUCE revision and brand-level CMake metadata: company name, manufacturer code,
and existing VST3/Standalone convention. No sibling DSP, processor, parameter,
preset, state, editor, widget, layout, styling, asset, copy, or product behavior
was copied. The Variasynth routing model, panic transaction, schema validation,
processor, and editor were independently written for the four-Part hardware
contract. JUCE's stock controls are temporary functional scaffolding and do not
establish a derived visual design.

The Standalone typed-state sender uses Apple's public CoreMIDI/CoreFoundation
frameworks directly and shares Variasynth's independently written diagnostic
transport. The pinned JUCE macOS MIDI source was inspected only to confirm its
256-byte SysEx packet default after the measured 256/257-byte failure boundary;
no JUCE transport implementation was copied. Ordinary JUCE performance MIDI
and the direct typed-state endpoint remain separate paths.

**Disposition: approved as a build-time dependency of MIT-licensed source and
for local prototype builds.** JUCE is fetched from its upstream repository at
the pinned revision and is not redistributed here. Whoever builds the
controller accepts JUCE's terms, AGPLv3 or the commercial JUCE licence. No
distribution path for a built bundle has been selected: any installer, beta
distribution, public binary, or sale must reopen this record first, together
with signing, notarization, and bundled notices. Under JUCE's open-source
option a distributed bundle is subject to AGPLv3. This is not legal advice.

## Private-development state-protocol standards boundary

- **Sources:** The MIDI Association,
  [New MIDI Association SysEx ID Policies as of Oct 15, 2025](https://midi.org/new-midi-association-sysex-id-policies-as-of-oct-15-2025),
  and USB Implementers Forum,
  [Universal Serial Bus Device Class Definition for MIDI Devices, Release 1.0](https://www.usb.org/sites/default/files/midi10.pdf)
- **Access date:** 2026-08-04
- **Status:** public official policy and transport specification
- **Narrow purpose:** identify the bounded private-development SysEx identity
  and confirm the MIDI 1.0 byte-stream boundary carried by USB MIDI
- **Material not used:** third-party frame format, packing code, state schema,
  command set, CRC implementation, product identity, descriptor text, sample,
  preset, UI, or commercial protocol

The current local envelope uses the special ID `0x7d` only for private
development. It is not a public Variasynth manufacturer identity and is
blocked from any public hardware, plug-in, protocol publication, beta, or sale
until a permitted identity or different transport is selected and recorded.
The `VSP1` binary frame, 7-bit packing rule, complete Program/Performance
schemas, CRC coverage, transaction rules, and reconciliation state machines
were independently specified and implemented for Variasynth. Existing pinned
TinyUSB remains the only adopted USB MIDI implementation dependency.

**Disposition: official standards material approved for interoperability and
private-development framing only.** No external protocol or implementation
was copied. This record does not grant a public SysEx identity or constitute
legal, trademark, standards-compliance, or distribution clearance.

## Owner-supplied vintage-display visual references

- **Sources:** owner-supplied local JPEG references
  `Wyfb10_B-G4oYr10.jpeg` (1200 x 479, SHA-256
  `12cb26b23a9ee43cb9735383ef5839755dd67c1d2a1f9968c935a09989fd9200`)
  and `HO5oeZAacAAL8y7.jpeg` (3000 x 1688, SHA-256
  `64671261976d04d05fb738c29af9352e24f9a4d97bdf6e369488dfe8eb76040f`),
  plus the owner-supplied 2000 x 2000 U.D.O.-branded synthesizer product
  photograph `M25236000001000-00-2000x2000.jpg.webp` (SHA-256
  `369bc900cb0bcfe67bf4bebb0f46ee2fbc7507426b1ca765b5ea4222457e5006`)
- **Access date:** 2026-08-08
- **Status:** origin and asset licence not established; functional visual
  research only; neither image is admitted to the repository or product
- **Narrow purpose:** establish a general vintage LCD/LED display vocabulary
  for the future Patch and Performance library browser while preserving the
  already adopted Variasynth mineral-paper and material-relief system
- **Functional traits retained:** inset dark glass, emissive dot-matrix
  information, faint inactive cells, restrained phosphor bloom, compact bank
  and Patch hierarchy, strong selected-row legibility, and the general
  proportion of a small global preset display within a much larger instrument
  control surface
- **Material not used:** any supplied image, photographed panel or chassis,
  U.D.O. product identity, exact display dimensions or placement, product
  mark, window chrome, exact color sample, bitmap font or glyph map, control
  arrangement, labels, copy, screen composition, preset names, or other
  product-specific presentation

**Disposition: approved as functional visual research only.** Variasynth's
library display will be independently composed and code-drawn as a bounded
dark-glass insert inside its existing paper interface. Its amber and sea-glass
roles, cell geometry, typography, browser hierarchy, controls, and interaction
states are original project decisions recorded in
[`controller-visual-language.md`](controller-visual-language.md). This is an
engineering provenance boundary, not copyright, design-patent, trademark, or
freedom-to-operate clearance.

## Stringline stiff-string loop redesign

The 2026-11-29 redesign of Stringline's loop was written in this repository by
an AI coding agent working for the owner. **No external document, repository,
product, manual, or implementation was opened during the work**, and no
dependency was added. The functional requirement was written first, in the
[experiment record](experiments/2026-11-29-stringline-loop-redesign.md), from
the measured defects of the loop it replaces.

The techniques are public and long established. They are named here as
lineage, from general knowledge of the literature and not from a reading made
for this change; **the bibliographic details below have not been checked
against the sources and should be before they are relied on.**

- **The delay-loop string** and its loop filter: Kevin Karplus and Alex
  Strong, "Digital Synthesis of Plucked-String and Drum Timbres," *Computer
  Music Journal* 7(2), 1983; David A. Jaffe and Julius O. Smith, "Extensions of
  the Karplus-Strong Plucked-String Algorithm," same issue. The second also
  describes tuning a loop with an all-pass and placing an all-pass in the loop
  for stiffness. The Structure's source header acknowledged this lineage, in
  the manner of D-008 and D-016, before this change and still does.
- **The stiff-string partial series** `f_n = n f0 sqrt(1 + B n^2)`: Harvey
  Fletcher, "Normal Vibration Frequencies of a Stiff Piano String," *Journal of
  the Acoustical Society of America* 36(1), 1964.
- **A cascade of equal first-order all-passes as a dispersion model**: Scott
  A. Van Duyne and Julius O. Smith, "A Simplified Approach to Modeling
  Dispersion Caused by Stiffness in Strings and Plates," Proceedings of the
  International Computer Music Conference, 1994.
- **Decay rate as a constant plus a term in frequency squared**: Antoine
  Chaigne and Anders Askenfelt, "Numerical simulations of piano strings. I,"
  *Journal of the Acoustical Society of America* 95(2), 1994.
- **General background** on loop filters, dispersion filters, and all-pass
  fractional delay: Julius O. Smith III, *Physical Audio Signal Processing*,
  the public online edition already cited in this file.

**Influence retained:** the four ideas named above, as mathematical and
functional facts.

**Derived here:** the relation `k^3 - k = 12 B P^3 / (8 pi^2 stages)` between
stiffness and the sections' low-frequency delay, obtained by matching the
cubic term of the cascade's phase to that of a stiff string's loop; solving it
by a fixed number of Newton steps from above the root; returning the line's
rounding remainder to the same sections so that they also tune the loop; the
per-note damping pole from `D = loss * rate * period / (2 pi^2)`; both control
laws (`3e-7 * 1000^damping` and `0.01 * amount^3`) and their ranges; the
choice of four sections; and the half-rate octave with its boundary. The
interpolation weights `(-1, 9, 9, -1) / 16` are the four-point Lagrange
midpoint, which is textbook mathematics. The derivations are written out
beside the code in `firmware/src/structures/stringline.hpp`.

**Material not used:** no source code, coefficient table, fitted constant,
figure, preset, parameter layout, or wording from any of the above or from any
product. In particular, published closed-form dispersion-filter designs that
rest on fitted constants exist (for example Jukka Rauhala and Vesa Välimäki,
"Tunable Dispersion Filter Design for Piano Synthesis," *IEEE Signal
Processing Letters* 13(5), 2006); none was consulted and none of their
constants appears here.

**Naming and content:** no name, control, CC assignment, range, or factory
Program was added or changed. The Machine and its eight parameters keep
their existing names.

**Measurements:** spectral, decay, stability, level, cost, and size evidence
is in the experiment record, with an independent double-precision reference in
`tools/stringline_reference.cpp`.

**Disposition: independent derivation implemented and host-accepted as
source.** It was installed on a board on 2026-11-30, where eight voices
stayed within the load limits. Its pitch and level have not been measured on
hardware and it has not been auditioned. This record is engineering
provenance, not legal clearance.

## Required record for future Structures

Before a new Structure is accepted, record:

1. author and implementation date;
2. external papers, books, specifications, examples, and source reviewed;
3. code or asset license and exact revision for every reused component;
4. confirmation that no prohibited source or asset was used;
5. mathematical purpose and audible purpose;
6. spectral, stability, and real-time measurements; and
7. original naming and preset-content review.
