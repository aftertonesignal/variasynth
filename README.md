# Variasynth

<p align="center">
  <img src="docs/images/controller.png" width="640" alt="The Variasynth controller editing one Part: the Program display, the four Machines, and the Excitation, Resonance, and Output/Filter parameter families">
  <br>
  <em>The companion controller, editing one of the instrument's four Parts.</em>
</p>

Variasynth is a four-Part melody machine for one Daisy Seed3, built to be
sequenced and hyper-played. Four MIDI Parts share eight fixed voice slots at
48 kHz. Its catalog is four Machines:

- **Modaline** — an eight-mode struck body;
- **Stringline** — a plucked delay-loop string;
- **Phasine** — a synthetic phase-warp contrast; and
- **Glassine** — a continuously excited friction body.

The instrument is deliberately centered on excitation and decay rather than
pads, drones, and slow sweeps. V.A.S.T. and machine-oriented instrument
workflows are acknowledged functional inspirations, but the DSP, runtime, and
control surfaces are independently developed.

## Status

Variasynth is an unfinished project that produces a working instrument. The
source is here for people who want to read it, build it, or build on it. It is
not a product, and there is no prebuilt image and no installer.

- **What exists.** All four Machines, four Parts over one shared voice pool, a
  common output filter, pan and stereo motion, a typed Program and Performance
  state protocol over MIDI, restoration of the last applied Performance after
  power loss, and a JUCE controller with a patch library.
- **What has run on hardware.** The current source was installed on a board
  on 2026-11-30 and is **not yet accepted**. It boots, attests, and restores a
  stored Performance. On the heaviest declared test it exceeded the
  complete-callback load limit, 72% against 70%, and its pitch, level, and
  listening checks have not been run. See
  [the installation record](docs/experiments/2026-11-30-seed1-candidate-install.md).
  That source carries a
  [source review](docs/experiments/2026-11-29-host-review-candidates.md)
  and a
  [redesigned Stringline loop](docs/experiments/2026-11-29-stringline-loop-redesign.md),
  neither proven on hardware beyond that record. Nothing in this README
  describes the current state of any device.
- **Where it was developed.** Apple-silicon macOS. The toolchain bootstrap
  supports only that host, and the controller and the audio and MIDI tools use
  CoreAudio and CoreMIDI. Other hosts are untested.

## How it plays

- Each Part has one MIDI receive channel from 1 to 16. The factory defaults
  are Part 1 on channel 1 through Part 4 on channel 4, and assigning two Parts
  to one channel layers them.
- The factory Programs are Rainplate on Modaline, Tautwire on Stringline,
  Prism Knock on Phasine, and Frostbow on Glassine. They are the fallback when
  no saved Performance exists.
- All Parts borrow from one shared pool of eight voices.
- CC 119 selects the Machine for a Part's future notes.
- CC 120 on any channel is a global Panic. CC 123 is Part-local cleanup.
- Modaline and Stringline ring out naturally. Phasine and Glassine are gated.
- CC 7 and CC 10 change level and equal-power pan on sounding voices for every
  Machine. CC 24 and CC 25 change the common output filter's cutoff, bypass,
  and resonance live. CC 14, CC 15, CC 26, and CC 27 set that filter's key
  tracking, response, and velocity-shaped contour for the next strike. Global
  CC 28 to CC 30 control stereo-motion mix, rate, and depth.
- Phasine's CC 16 changes brightness live, and Channel Pressure is routed
  through bipolar CC 31 depth. Other Machine controls and pitch bend apply to
  the next strike.
- The last explicitly applied Performance is restored after reset or power
  loss ([D-039](docs/decisions.md)). Notes and live gestures are not.

The full control map is in
[docs/midi-control-reference.md](docs/midi-control-reference.md). The runtime
and deployment contracts are in [docs/architecture.md](docs/architecture.md),
and the state wire contract is in
[docs/state-protocol.md](docs/state-protocol.md).

## Build and test

```sh
git submodule update --init --recursive
make toolchain
make test
make firmware-usb-boot-sram
make firmware-analog
```

`make toolchain` downloads the pinned Arm GNU Toolchain and verifies its
digest. `make test` builds and runs the host suite. Neither firmware target
writes to hardware.

`make firmware-usb-boot-sram` is the feature-capacity USB build: audio and
MIDI over USB, the application stored in QSPI, copied into SRAM, and executed
there at 400 MHz. `make firmware-analog` builds the 480 MHz QSPI-stored,
SRAM-executed application that plays through the Seed's codec.

Two further targets place the whole application in the Seed's 128 KiB of
internal flash. **Neither links at present, and that is expected**: the common
image has outgrown that region.

- `make firmware-usb-direct` (legacy alias `make firmware`) is the
  internal-flash compatibility check. The current source overflows the region
  by roughly 37 KiB. Because `make flash-internal` rebuilds this target, that
  command cannot produce an image either.
- `make firmware-standalone` is the autonomous no-TinyUSB isolation fixture,
  not a product baseline. It overflows by roughly 5 KiB.

A feature is gated on the boot-managed builds above, not on these
([D-036](docs/decisions.md)).

## Putting it on a board

Building and programming are deliberately separate. The application is
boot-managed: the pinned Daisy bootloader lives in internal flash, the
application is written to QSPI through that bootloader, and the bootloader
copies it into SRAM and jumps to it.

Read [docs/bring-up.md](docs/bring-up.md) in full before connecting a board.

- Programming goes through guarded `make program-*` targets that check the
  exact DFU target and the image's identity before they write. They were
  written for the maintainer's bench and expect its conventions.
- A boot-managed application must never be sent through the direct
  internal-flash writer. A write to internal flash can overwrite the
  bootloader; recovery is through the STM32 ROM bootloader.
- The bootloader does not validate an application before jumping to it. The
  application attests its own CRC once it is running, which cannot detect
  damage severe enough to prevent booting.
- The firmware identifies itself with development identifiers: TinyUSB's
  example USB vendor ID `0xCAFE` and the non-commercial MIDI System Exclusive
  ID `0x7D`. Neither is an assigned identity.

## Controller

```sh
make controller JUCE_SOURCE_DIR=/absolute/path/to/JUCE
```

`make controller` builds and tests the `Variasynth Control Dev` VST3 MIDI
effect and Standalone application with JUCE 8.0.12. `JUCE_SOURCE_DIR` is
optional; omit it to fetch the exact pinned revision. The VST3 belongs before
the DAW device that sends MIDI to the hardware, and it has been used with
Bitwig. Bidirectional replies through the VST3 route are unproved and
disabled; the Standalone application talks to the device directly.

Bundles stay under `build/controller` and are not installed. JUCE is fetched,
not included here, and whoever builds the controller accepts JUCE's terms; see
[THIRD_PARTY.md](THIRD_PARTY.md) before distributing a built bundle.

## Host tools

On macOS, `make test` also builds:

- `build/host/midi_probe` for explicit four-Part workloads, cleanup, product
  rapid and isolated lifecycle fixtures, and no-device schedule validation;
- `build/host/diagnostic_probe` for backend-selected channel-16 telemetry;
- `build/host/coreaudio_capture` for callback-accurate audio capture;
- `build/host/render_benchmark` for one-, four-, and eight-voice render cost,
  filter response and contour, and global stereo-motion cost controls;
- `build/host/control_trajectory_probe` for deterministic Phasine CC 16 and
  mixed-catalog CC 7/10/15/24/25 plus global stereo-motion smoothing;
- `build/host/catalog_velocity_probe` for one- and eight-voice
  velocity-response measurement across all four Machines;
- `build/host/factory_program_probe` for identity, level, limiter, step, and
  exact-zero checks on the factory Performance;
- `build/host/stringline_reference` for an independent double-precision
  reference of the Stringline loop; and
- callback, activation, replacement, CRC, and attestation utilities used by
  the experiment records.

Generated builds, raw captures, and local toolchains stay out of Git.

## Repository map

```text
firmware/src/       DSP primitives, the engine, the four Machines, platform
controller/         JUCE controller and patch library
tests/              host-side engine and lifecycle regressions
tools/              benchmarks, probes, MIDI and audio capture
scripts/            pinned toolchain bootstrap and guarded programming
docs/               contracts, references, decisions, experiment records
third_party/        pinned libDaisy and TinyUSB submodules
.agents/skills/     procedures for coding agents; AGENTS.md is their index
```

## Documentation

- [Product brief](docs/product-brief.md)
- [Architecture](docs/architecture.md)
- [MIDI control reference](docs/midi-control-reference.md)
- [State protocol](docs/state-protocol.md)
- [Patch and Performance library](docs/patch-library.md)
- [Controller surface](docs/controller-surface.md) and its
  [visual language](docs/controller-visual-language.md)
- [Seed3 and Bitwig bring-up](docs/bring-up.md)
- [Dependency and DSP provenance](docs/provenance.md)
- [Decisions](docs/decisions.md)
- [Engineering experiment records](docs/experiments/)
- [Agent onboarding and workflow index](AGENTS.md)

Numbered decisions such as D-035 are listed in
[docs/decisions.md](docs/decisions.md).

## Contributing

The load-bearing rules are in [AGENTS.md](AGENTS.md), and they apply to people
as much as to agents: nothing reachable from rendering may allocate, block, or
run unbounded, and a change is not called a fix until the failing case passes
on hardware. Before proposing a change, run:

```sh
make test
make firmware-usb-boot-sram
git diff --check
```

Also run `make firmware-analog` when shared engine or analog callback code
changes. Say plainly what was and was not verified, and on what. A measured
claim belongs in a dated record under `docs/experiments/`.

## Licence and credits

Variasynth's source is released under the [MIT License](LICENSE). It builds
against libDaisy, TinyUSB, and JUCE, which carry their own terms; see
[THIRD_PARTY.md](THIRD_PARTY.md).

Variasynth is an independent project. It is not affiliated with or endorsed by
Electrosmith, Kurzweil, Elektron, or any other company whose products or
technologies are named here, and those names belong to their owners.
"Variasynth" is a working name and not a cleared mark.

Copyright © 2026 Greater Expanse LLC.
