# Seed3 and Bitwig bring-up

The accepted deployment stores the application in QSPI and copies it into SRAM
for execution; libDaisy names this `BOOT_SRAM`. This procedure covers that
boot-managed USB/analog placement plus the bounded direct internal-flash
compatibility and standalone images. The pinned Daisy bootloader occupies
internal flash. The analog application is accepted on hardware. The USB
QSPI-stored, SRAM-executed surface is accepted only for host/static build and
bundle work until a named hardware experiment runs. Establish the current
state of the board live before any hardware action, because a successful
build does not identify either board.

## 1. Prepare the checkout

On Apple-silicon macOS:

```sh
git submodule update --init --recursive
brew install cmake dfu-util
make toolchain
make test
make firmware-usb-boot-sram
```

`make toolchain` downloads Arm GNU Toolchain 15.2.Rel1 from Arm, verifies its
pinned SHA-256 digest, and extracts it beneath the ignored `.toolchains/`
directory. It does not require a privileged installer.

`make firmware-usb-boot-sram` is the feature-capacity USB audio/MIDI build.
`make firmware-usb-direct` is the 128 KiB direct internal-flash compatibility
check, and `make firmware` remains its legacy alias. The current source
overflows that region by roughly 36 KiB, so the target stops at the linker and
`make flash-internal`, which rebuilds it, has no image to write. That is the
known state of the compatibility layout, not a broken checkout. The analog application
retains USB MIDI while the codec/SAI callback owns audio. Its normal build is
the accepted 480 MHz QSPI-stored, SRAM-executed layout and includes cold-start
QSPI CRC attestation:

```sh
make firmware-analog
```

The feature-capacity USB build retains the 400 MHz clock and the same TinyUSB
audio/MIDI path while adding application CRC attestation:

```sh
make firmware-usb-boot-sram
```

This target writes nothing. Its successful build and placement verification
do not establish that a board is running it.

The analog target also writes nothing. It builds
`build/firmware-analog-boot-sram/variasynth_seed3.bin` and runs the static
placement verifier. Deterministic analog controls replace the engine at build
time while retaining the same placement:

```sh
make firmware-analog ANALOG_FIXTURE=silence
make firmware-analog ANALOG_FIXTURE=left
make firmware-analog ANALOG_FIXTURE=right
make firmware-analog ANALOG_FIXTURE=stereo
```

`make firmware-standalone` names the autonomous no-TinyUSB direct-flash
isolation fixture. It is an experiment path, not a product mode, and the
current source exceeds that 128 KiB layout by roughly 3 KiB. Expect
the compatibility build to fail until a separately designed placement is
adopted; do not treat the missing artifact as a product-build failure.

## 2. Enter ROM DFU

1. Leave USB connected.
2. Hold the Seed3 `BOOT` button.
3. Tap and release `RESET`.
4. Release `BOOT`.
5. Confirm the immutable STM32 ROM target is visible:

```sh
dfu-util -l
```

The listing must contain VID:PID `0483:df11` and internal-flash alternate 0
starting at `0x08000000`. Do not flash if the target or address differs.

## 3. Flash

```sh
make flash-internal
```

That command rebuilds `firmware-usb-direct` and flashes only that direct USB
image. `FLASH_VARIANT=usb-direct` is the explicit default;
`FLASH_VARIANT=usb` remains a warning-producing legacy alias. The standalone
fixture is the only other repository build selectable through this direct
writer:

```sh
make flash-internal FLASH_VARIANT=standalone
```

`FLASH_VARIANT=analog` fails during Makefile evaluation. A boot-managed analog
payload must go through the guarded Daisy-bootloader target below and must
never be written at `0x08000000` as if it were a direct image.

A separately built, identified experiment may use
`FLASH_VARIANT=external FLASH_IMAGE=<path>`. That explicit escape hatch does
not rebuild the external image; record its source, build, size, and hash
before invoking it.

Every direct variant requires exactly one internal-flash DFU target, writes
only the selected raw `.bin` image at `0x08000000`, reads the same byte range
back, and requires an exact comparison. It intentionally leaves the board in
DFU after verification. Tap `RESET` without holding `BOOT` to run the verified
image. The Intel HEX artifact is retained for inspection but is never passed
to `dfu-util`.

Direct-image recovery is:

1. hold `BOOT`;
2. tap `RESET`;
3. release `BOOT`; and
4. flash a corrected direct image through the guarded `make flash-internal`
   target.

## Host-accepted QSPI-stored, SRAM-executed USB surface

The USB surface—libDaisy `BOOT_SRAM`—was implemented at `da171cd` and adopted
as the feature-capacity baseline at `b28cdcf`. Build it without hardware
contact:

```sh
make firmware-usb-boot-sram
```

After recording the exact printed BIN SHA-256, package and exercise the full
non-hardware guard pipeline:

```sh
make package-usb-boot-sram APPLICATION_SHA256=<exact-bin-sha256>
make usb-boot-pipeline-self-test APPLICATION_SHA256=<exact-bin-sha256>
```

The bundle is content-addressed beneath `build/boot-bundles/`. The verifier
recreates its BIN from its ELF, checks source/submodule/toolchain identity and
SRAM placement, and checks the padded QSPI CRC. The self-test uses fake DFU and
USB inventory tools; it performs no device write.

`make program-usb-boot-sram` exists so a later declared hardware experiment
can use the same exact-path, exact-serial, protected-board-witness, hash, and
confirmation guards as the analog path. Do not invoke it merely because the
host gate passed. Load the boot-layout and Seed3-session procedures, bind the
named board, and predeclare boot, enumeration, streaming, diagnostic, load,
attestation, listening, and restore gates first.

## Accepted QSPI-stored, SRAM-executed analog path

The analog application is stored in QSPI and executed from SRAM under D-019,
D-022, and D-031. Direct execution from QSPI (`BOOT_QSPI`) is rejected on
measured complete-callback load. The closed comparison and recovery evidence
live in the dated experiment records; the obsolete direct/QSPI aggregate
comparison is not a current build target.

Build and verify the current analog application without touching hardware:

```sh
make firmware-analog
```

The explicit `make firmware-analog-boot-sram` name resolves to the same build.
Both reject internal-flash application load segments, verify the SRAM and BSS
bounds, and print the BIN, ELF, and normalized-map hashes.

Every programming run still requires a predeclared experiment on one uniquely
identified Seed3 after loading the boot-layout and Seed3-session procedures.
STM32 ROM serials are not assumed unique. Both Seed modules have exposed the
same immutable ROM-DFU serial, so the scripts bind the declared `dfu-util` USB
path and require the protected board's normal-mode USB serial as a simultaneous
witness.

For a new or recovered boot-managed board, first record its normal and
immutable ROM-DFU identities, then install the exact pinned Daisy bootloader
with an explicit path, observed serial, protected-board witness, and
confirmation:

```sh
make program-daisy-bootloader \
  SEED_DFU_PATH=<spare-rom-dfu-path> \
  SEED_DFU_SERIAL=<spare-rom-dfu-serial> \
  PROTECTED_SEED_USB_SERIAL=<accepted-normal-usb-serial> \
  CONFIRM_BOOTLOADER_INSTALL=YES
```

The target accepts only the pinned v6.4 internal-DFU binary, requires one
matching ROM internal-flash alternate at `0x08000000`, and reads all written
bytes back before returning. It deliberately leaves the spare in ROM DFU.

Before the first live use of a changed boot pipeline, package the current image
and run the fake-device refusal suite. The expected hash comes from the
preceding `make firmware-analog` output:

```sh
make boot-pipeline-self-test \
  APPLICATION_SHA256=<current-boot-sram-bin-sha256>
```

This creates and verifies
`build/boot-bundles/<current-boot-sram-bin-sha256>`. The bundle contains the
BIN, ELF, linker map, CMake cache, link command, libDaisy flags, and a strict
manifest binding layout, firmware mode, application class, build profile,
source and submodule commits, toolchain, hashes, image length, and CRC. The
verifier also regenerates the BIN from the ELF and compares it byte for byte.

Enter Daisy-bootloader DFU and program the current product bundle:

```sh
make program-boot-sram \
  SEED_DFU_PATH=<spare-daisy-dfu-path> \
  SEED_DFU_SERIAL=<spare-daisy-dfu-serial> \
  PROTECTED_SEED_USB_SERIAL=<accepted-normal-usb-serial> \
  APPLICATION_SHA256=<current-boot-sram-bin-sha256> \
  CONFIRM_BOOT_APPLICATION=YES
```

`program-catalog-boot-sram` remains as a compatibility alias for the same
product artifact and guard. There is no longer a separate diagnostic catalog
build or a smaller PhaseFold analog application at current source.

For a recorded historical rollback, never copy old files into
`build/firmware-analog-boot-sram`. Reconstruct it from its source commit **and
build profile**, with its recorded image hash as an independent gate:

```sh
make package-historical-boot-sram \
  HISTORICAL_SOURCE_COMMIT=<recorded-source-commit> \
  HISTORICAL_BUILD_PROFILE=<recorded-build-profile> \
  APPLICATION_SHA256=<recorded-bin-sha256>

make verify-boot-bundle \
  BOOT_BUNDLE=build/boot-bundles/<recorded-bin-sha256>
```

Preflight that exact bundle against the re-derived live identities before the
declared write:

```sh
VARIASYNTH_DFU_PREFLIGHT_ONLY=YES make program-boot-bundle \
  BOOT_BUNDLE=build/boot-bundles/<recorded-bin-sha256> \
  SEED_DFU_PATH=<target-daisy-dfu-path> \
  SEED_DFU_SERIAL=<target-daisy-dfu-serial> \
  PROTECTED_SEED_USB_SERIAL=<protected-normal-usb-serial> \
  APPLICATION_SHA256=<recorded-bin-sha256> \
  CONFIRM_BOOT_APPLICATION=YES
```

Run the same command without `VARIASYNTH_DFU_PREFLIGHT_ONLY=YES` only inside
the predeclared hardware sequence. `program-boot-bundle` reads only the
verified content-addressed bundle; an ordinary firmware rebuild cannot change
its input.

This path requires the Daisy bootloader's QSPI alternate and writes only from
`0x90040000`. DaisyBootloader v6.4.0 cannot return a valid QSPI upload because
its media read callback violates the required pointer contract, so never call
the download read-back-verified. The application reports a cold-start CRC when
it boots; severe damage can prevent that code from running, so ROM DFU remains
the ultimate recovery path: reinstall the pinned Daisy bootloader in internal
flash, then write the application through Daisy DFU. Never substitute
`flash-internal` for application programming.

## 4. Confirm macOS enumeration

After reset, macOS should show one composite device:

- product: `Variasynth USB`;
- audio capture endpoint: `Variasynth Stereo`;
- MIDI destination: `Variasynth USB`;
- stereo input only;
- 48,000 Hz;
- 24-bit audio carried in 32-bit USB subslots.

The analog engine instead enumerates:

- product and MIDI destination: `Variasynth Analog`;
- prototype VID:PID `cafe:4019`; and
- no Seed CoreAudio endpoint.

Its stereo audio returns through the physical Seed3 outputs and the selected
capture interface.

Useful checks:

```sh
system_profiler SPUSBDataType SPAudioDataType
ffmpeg -f avfoundation -list_devices true -i ""
receivemidi dev list
```

The USB device is a source from the Mac's point of view, so macOS may describe
it with microphone/input language. It is the synthesizer's stereo output.

## 5. Route it in Bitwig

1. Keep the normal monitoring interface as Bitwig's output device.
2. Make `Variasynth Stereo` available as a stereo input pair.
3. Add or select `Variasynth USB` as a MIDI output destination.
4. For the lowest-friction four-Part setup, create one Bitwig track per Part.
   On each track, place `Variasynth Control Dev` immediately before Hardware
   Instrument and select one tile in its `MIDI / PART MAP`. Use channels/Parts
   1, 2, 3, and 4 once each. With the custom editor closed, Bitwig exposes the
   same choice as the plug-in parameter `MIDI Destination`.
5. The tile rewrites that track's incoming channel-voice MIDI to the selected
   fixed device channel, so the Bitwig track's raw MIDI channel does not need
   to be changed. It also selects the Program-editing context. The tile's
   Machine label updates when a Machine or Patch changes that Part.
6. Route Hardware Instrument to the Variasynth MIDI destination and monitor
   the stereo return. The controller is MIDI-only and does not carry audio.
7. Begin at a conservative monitor level; the prototype demo peaks near
   -11.7 dBFS, but parameter combinations can be louder.

For the analog engine, keep Bitwig on the plain MOTU `828` device, send MIDI
to `Variasynth Analog`, and monitor `Mic/Line/Inst In 1/2`. Do not infer USB
audio from an old Aggregate Device whose missing Seed constituent has
collapsed to the MOTU inputs.

The captured-fixture runner deliberately keeps Bitwig closed. Its CoreAudio
process records MOTU inputs 1/2 but does not route them to the MOTU headphone
output; making `828` the macOS default output does not create input monitoring.
For listener review after a controlled capture, play the exact captured WAV
through the `828`. Use Bitwig only when live monitoring is part of the declared
fixture and its MIDI output is proven inactive or intentionally scoped.

A current-source `f396b83` reset already loads one accepted factory Program per
Part:

- channel 1: Rainplate / Modaline;
- channel 2: Tautwire / Stringline;
- channel 3: Prism Knock / Phasine; and
- channel 4: Frostbow / Glassine.

For a predecessor image or an explicit generic catalog fixture, select all
four Machines before the first note:

- channel 1, CC 119 = 38: Modaline, C4/E4/G4;
- channel 2, CC 119 = 90: Stringline, C2;
- channel 3, CC 119 = 64: Phasine, G4 then B-flat4;
- channel 4, CC 119 = 116: Glassine, C5;
- automate CC 18 as the shared main-time gesture, then the Machine-specific
  controls in [midi-control-reference.md](midi-control-reference.md); and
- exceed eight simultaneous notes briefly to hear and inspect stealing.

Installed source `e34ebe0` also exposes one global stereo-motion Block: CC 28
is mix, CC 29 is rate, and CC 30 is depth. It is one last-event-wins master
state, not four Part sends, and passed its accumulated hardware/listener
checkpoint. Current installed source `f396b83` retains the behavior accepted
at `1cd4f53`: MIDI Channel Pressure routes through one Program CC 31 depth to
typed Phasine brightness and Glassine bow-force destinations, common next-
strike CC 14 provides output-filter key tracking around C4, common next-strike
CC 15 selects low–band–high filter response, and Stringline retains its
corrected velocity-to-hardness gesture. Phasine CC 19 also remains next-strike;
the rejected live replacement path is not present. Their exact behavior and
no-hardware boundaries are in the MIDI reference and experiment records.

For timing, transition, MIDI-event, output-step, and USB packet telemetry,
monitor MIDI channel 16. USB reports span CC 99–127; analog reports span
CC 98–127 as documented
in [architecture.md](architecture.md).

The macOS test utility built by `make test` can reproduce the short workload
used during bring-up:

```sh
build/host/midi_probe
```

For an exact matching source/image, one bounded Channel Pressure message can be
sent explicitly:

```sh
build/host/midi_probe \
  --device "Variasynth Analog" \
  --channel-pressure 1 96
```

`PART` is one-based 1–4 and `VALUE` is 0–127. The tool emits the standard
two-byte `0xDn` message and fails closed outside those bounds. This command is
an operator entry point, not authorization to send MIDI. Current Seed 1 source
`f396b83` implements the route, but any controlled probe still requires an
active hardware session and a freshly derived device identity.

It first selects Modaline, Stringline, Phasine, and Glassine across Parts 1–4,
then fills all eight slots, forces one deterministic steal, sweeps selected
controls, and releases every Part. A sustained eight-slot product-catalog
control-staging workload is also available:

```sh
build/host/midi_probe --soak-seconds 600
```

The soak also selects all four product Machines and always sends all-notes-off
at normal completion. Keep a USB audio client such as Bitwig or `ffmpeg`
actively reading `Variasynth Stereo` when the test is intended to cover
streaming transport.

To isolate the callback staging cost of one product control while retaining
the same eight started voices, select one controller from CC 17 through 27:

```sh
build/host/midi_probe \
  --device "Variasynth Analog" \
  --soak-seconds 15 \
  --soak-controller 18
```

The selected form first paces CC 17–27 to value 64 on every Part as a common
comparison state, then sends the chosen controller on all four Parts once per
100 ms, for 40 controller events per second. Most product controls are
next-note, so this isolates event conversion/publication rather than moving
voice state. Omitting `--soak-controller` sends CC 17–27 on all four Parts per
step. It emits one four-Part controller group at a time with two callback
periods of pacing, so the live high-cost CC 24/25 controls and exponential CC
27 conversion do not manufacture a burst above the 16-high-cost callback
boundary. CC 26 is a cheap linear next-strike control. Phasine CC 16
has its own host trajectory probe plus the `--burst-kind cc16` hardware stress
used only by a declared experiment. That burst mode selects Phasine on all four
Parts itself before starting its eight voices, so the captured MIDI fixture
does not depend on volatile preselection outside its transcript.
However, the current sender leaves Phasine at its default zero sustain. The
2026-08-02 hardware run therefore measured bounded CC 16 service after the
voices had decayed and did **not** establish a sustained audible trajectory.
Use it as a traffic fixture only. Any future live-audio declaration must set
nonzero sustain inside the captured transcript, prove active voices through the
burst, release them, and restore the default before claiming audible control.

The general soak currently begins at CC 17, so it does not exercise CC 14 key
tracking or CC 15 response; it also stops at CC 27 and does not exercise global
CC 28–30. It is not a key-tracking or response fixture. Do not silently widen
it for an evidence run: the accumulated musical checkpoint must name its
global-effect fixture, event count, high-cost count, listening order, and
cleanup before sending those controls. The completed reference fixture is the
[accumulated musical checkpoint](experiments/2026-08-02-accumulated-musical-checkpoint.md).

That checkpoint has two guarded, fixed-schedule probe modes:

```sh
build/host/midi_probe --device "Variasynth Analog" \
  --device-occurrence OCCURRENCE \
  --musical-checkpoint audition CONFIRM_SEND
build/host/midi_probe --device "Variasynth Analog" \
  --device-occurrence OCCURRENCE \
  --musical-checkpoint load CONFIRM_SEND
```

`audition` is the 50-second Modaline, Stringline, Phasine, Glassine listening
sequence. `load` is the 18.43-second eight-Glassine workload with 120 exact
11-event groups, of which nine events are conservatively high-cost. Both start
with four-Part cleanup, restore dry global motion and Modaline selection, and
finish at zero. Both reject a missing or altered `CONFIRM_SEND`; they are
evidence fixtures, not general performance modes. For a live checkpoint, run
them only through `run-captured-midi-fixture.sh` using the command and artifact
identity frozen in the active experiment record.

For a control with no note transitions or parameter traffic, hold any count
from one through eight voice slots:

```sh
build/host/midi_probe --hold-seconds 60 --held-voices 1
build/host/midi_probe --hold-seconds 60 --held-voices 4
build/host/midi_probe --hold-seconds 60 --held-voices 6
build/host/midi_probe --hold-seconds 60 --held-voices 8
```

The fixture fills one slot per Part before assigning any Part a second slot,
so the four-slot case exercises all four Parts. These controls send
all-notes-off before and after the hold.

For a deterministic one-gate-at-a-time arpeggio on one Part:

```sh
build/host/midi_probe \
  --arpeggio-seconds 60 \
  --arpeggio-part 2 \
  --arpeggio-interval-ms 125
```

This control also sends all-notes-off before and after the run. It is useful
for separating a generic sequential-note path from a DAW clip's exact MIDI
sequence.

For catalog lifecycle checkpoints, explicitly named fixtures separate ordinary
note-off, the archival rejected-candidate control, product rapid replacement,
product isolated semantics, same-boundary pending cancellation, and dense
mixed-Machine churn:

```sh
build/host/midi_probe --device "Variasynth Analog" \
  --catalog-lifecycle noteoff CONFIRM_SEND
build/host/midi_probe --device "Variasynth Analog" \
  --catalog-lifecycle matrix-rapid CONFIRM_SEND
build/host/midi_probe --device "Variasynth Analog" \
  --catalog-lifecycle product-rapid CONFIRM_SEND
build/host/midi_probe --device "Variasynth Analog" \
  --catalog-lifecycle product-isolated CONFIRM_SEND
build/host/midi_probe --device "Variasynth Analog" \
  --catalog-lifecycle pending CONFIRM_SEND
build/host/midi_probe --device "Variasynth Analog" \
  --catalog-lifecycle churn CONFIRM_SEND
```

Each mode begins and ends with four-Part all-notes-off. `CONFIRM_SEND` is a
literal safety token, not a placeholder. Do not run these against a live DAW
transport or without telling the listener: they select Structures and emit
notes on all four Parts. Capture each mode separately so its lifecycle-counter
delta remains attributable.

The bare `matrix` and obsolete `matrix-isolated` names are deliberately
rejected. `matrix-rapid` preserves the exact 19.25-second, 25-cell raw selection
order and pacing of the rejected five-Structure checkpoint. It is archival and
must not be reported as product acceptance; value 12 selects Modaline on the
product map.

`product-rapid` covers all 16 product donor/recipient pairs in 13.4 seconds with
the same 250 ms cleanup stress. `product-isolated` covers the same 16 pairs in
74.4 seconds and leaves four seconds after every four-Part CC 123. Its flushed
cell markers include elapsed milliseconds for alignment with a synchronized
analog diagnostic capture. It counts as semantic evidence only if every
cleanup window contains at least two consecutive complete reports with zero
active voices. CC 123 remains a lifecycle request, not a hard mute.

`pending` is a 9.9-second semantic fixture, not a rapid-stress fixture. Its two
same-boundary cancellation cases are separated by four seconds after four-Part
all-notes-off, and the second case also ends with that four-second settle. The
separation is load-bearing: Glassine all-notes-off enters a physical release
tail rather than hard-muting, so refilling after only one second can steal
those legitimate tails and contaminate the replacement delta. Capture
`pending` for at least 14 seconds and require a genuinely zero pool before the
second fill, final zero, and exactly two steals plus two incompatible
replacements across its two ninth notes.

The fixture's no-device map and schedule regression is part of the normal host
suite and can also be run directly:

```sh
build/host/midi_probe --self-test
```

Note-on/note-off pairing includes the MIDI channel. If a Bitwig track changes
from channel 1 to channel 2 while notes are active, later channel-2 note-offs
cannot release the Part-1 voices; making those note-offs global would break
independent Parts playing the same pitch. Stop transport before changing a
track's channel, send the old channel CC 123 or the four-Part cleanup below,
and wait for active-voice telemetry to reach zero:

```sh
build/host/midi_probe --device "Variasynth Analog" --panic
```

Current `midi_probe --panic` sends CC 120 once, followed by CC 123 on Parts
1–4. On Seed 1's current installed image, the first message owns the 48-sample
hard-silence transition and the four following messages are harmless. They are
retained to keep the command effective against earlier development images.
Wait for telemetry before assuming cleanup. The same historical channel-remap
sequence is covered on the host so an ordinary note-off repair cannot
accidentally be reported as fixing it.

For current-source control work, `Variasynth Control Dev` is a VST3 MIDI effect
placed before Bitwig Hardware Instrument. Its Part selector cleans its owned
old route before switching, and its Panic button emits the same five-message
transaction. The visible map is not a second configurable channel table:
Part 1/channel 1 through Part 4/channel 4 remain the device contract. Select a
tile to route and edit that Part, then choose its Machine or load its Patch.
Four simultaneous Bitwig Parts use four track instances, each recalling one
destination. The standalone wrapper uses the default MIDI output selected in
its Options dialog. Neither local development bundle is installed by the
build. Build and state details are in
[`controller-surface.md`](controller-surface.md).

The Standalone's typed state path is separate from that Options-selected
performance output. It opens one unique `Variasynth Analog` CoreMIDI source and
destination directly, queries the complete authoritative Performance, and
proves the maximum 843-byte outbound frame before reporting `Ready`. A healthy
connected display includes revision and fingerprint. The VST3 deliberately
reports that its device return path is not enabled; do not interpret that as a
device fault or silently substitute the Standalone result for a Bitwig duplex
test. Keep Bitwig inactive while running an independent state diagnostic.

Pass `--device "Variasynth Analog"` to any probe targeting the analog engine.
A single control change can be sent without starting a note fixture:

```sh
build/host/midi_probe \
  --device "Variasynth Analog" \
  --cc 1 10 64
```

For a callback-accurate macOS capture, use the native CoreAudio diagnostic
instead of FFmpeg's AVFoundation input:

```sh
build/host/coreaudio_capture --list
build/host/coreaudio_capture \
  --device "Variasynth Stereo" \
  --seconds 180 \
  --output artifacts/variasynth-native.wav
```

For the physical analog path, capture the MOTU instead:

```sh
build/host/coreaudio_capture \
  --device "828" \
  --seconds 180 \
  --output artifacts/variasynth-analog-native.wav
```

The recorder allocates its audio and event storage before starting the device
IOProc. It performs no allocation or file access in the callback, then writes
a stereo Float32 WAV and a `.callbacks.csv` sidecar after stopping. Its summary
separates sample-time gaps, callback wakeup jitter, within-callback sample
steps, and callback-boundary steps.

Host-only DSP and lifecycle coverage is part of `make test`.
`build/host/render_benchmark` provides stable one/four/eight-voice and mixed
catalog cost controls plus moving Phasine and Glassine Channel Pressure,
Glassine CC 7/10, low/band/high and intermediate response rows, moving CC
24/25, and tracked/contoured response compositions.
`build/host/catalog_callback_benchmark` includes bounded coalesced four-Part
pressure publication, neutral/tracked/response fresh-note rows, a 40-event
cheap CC 14/15 comparison, active-filter rows, and distinct all-pending
response ownership. `build/host/catalog_level_probe`
includes all four Machines at five CC 15 responses, both resonance endpoints,
and positive/negative CC 14 rows. The
`build/host/control_trajectory_probe --self-test` command owns deterministic
live Phasine CC 16, mixed-catalog CC 7/10/24/25, composed
pan/level/filter/contour trajectories, both tracked cutoff directions, and
next-strike CC 15 response ownership.

`build/host/pressure_modulation_probe` prints the deterministic one/eight-voice
Glassine pressure surface, including neutral identity, limiter, finite-output,
step, and cleanup checks. Its listener form writes the ignored exact Float32
comparison in default-positive, neutral, negative order:

```sh
build/host/pressure_modulation_probe render \
  artifacts/glassine-pressure-listener-20260803.wav
```

These host controls do not prove that a source candidate is installed or
accepted on Seed 1.

When using a macOS Aggregate Device with an external interface, select the
stable monitoring interface as Clock Source and enable Drift Correction for
Variasynth, not for the clock source. Apple documents those controls in its
[Aggregate Device settings guide](https://support.apple.com/guide/audio-midi-setup/set-aggregate-device-settings-ams094c7edb4/mac).

## 6. Acceptance run

Record the complete predeclared duration before treating the transport as
healthy. A general transport soak includes:

- silence before the first note;
- one note on each Part with all four Machines explicitly selected;
- eight active starts, and separately eight held gated voices;
- repeated ninth-note stealing from one busy Part;
- rapid note-on/off on all four channels;
- slow and fast sweeps of every mapped CC; and
- thirty seconds after all-notes-off;
- eight-voice level and listening checks for each Machine; and
- limiter-engagement and clipping counts from the unnormalized capture.

The pass conditions are:

- no macOS device disconnect;
- no stuck note;
- no NaN, infinite, or full-scale sample;
- no unexplained DC;
- no new zero-length packet, rejected whole-packet write, or bounded
  queue-service limit hit;
- no render block above 70%; and
- at least 30% peak render headroom; and
- in analog mode, no callback deadline miss and maximum complete-callback load
  at or below 70%.

Export the capture without normalization. Store the firmware hash, Bitwig
sample format, buffer size, test MIDI, telemetry, and observations together.

### Reading channel-16 telemetry without hand parsing

`build/host/diagnostic_probe` receives the once-per-second report, writes every
raw controller to a log, and summarizes the named maxima and the start and end
values of `CC 99`, `CC 105`, `CC 106`, `CC 107`, and `CC 114`. It fails if any
report is incomplete or if fewer than `--minimum-reports` complete reports
arrive.

```sh
build/host/diagnostic_probe --device "Variasynth Analog" --backend analog \
  --device-occurrence 1 --seconds 22 --output artifacts/<name>-midi.log \
  --minimum-reports 15

build/host/diagnostic_probe --device "Variasynth M2 Alpha" --backend usb \
  --device-occurrence 1 --seconds 8 --output artifacts/<name>-midi.log \
  --minimum-reports 3
```

`--backend` is required and must match the image actually running. The analog
backend sends `CC 98--127`; the USB-audio backend sends `CC 99--127` with no
`CC 98`. The two overlap in controller number but not in meaning — `CC 100` is
complete-callback load in analog mode and audio FIFO depth in USB mode — so a
wrong selector would relabel the fields rather than fail. Selecting `usb`
against an analog device is therefore refused explicitly; selecting `analog`
against a USB device fails by never completing a report.

`--device-occurrence` is one-based over CoreMIDI sources whose name contains
`--device`. Re-derive it whenever two boards can present the same product name,
and do not carry it across a re-enumeration. When a board runs a
CRC-attesting boot-managed image, `build/host/qspi_attestation_probe` gives a
known-answer way to identify it:

```sh
build/host/qspi_attestation_probe --device "Variasynth Analog" \
  --device-occurrence 2 --expected 0x<crc> --frames 3 --timeout 12
```

The occurrence that returns matching frames is the attesting board; the other
times out, because an image without the feature emits no controller below
`CC 98`. Compute the expected value from the exact payload with
`build/host/qspi_crc32 <image.bin>`, which also prints the `CC 92--97` frames.

### Querying the typed Performance protocol

`build/host/state_protocol_probe` is the direct CoreMIDI diagnostic for the
typed state path. It still sends SysEx, so coordinate the run, identify one
explicit endpoint occurrence, and keep DAW transport inactive. Its default
operation changes no state: capability discovery followed by one complete
authoritative Performance query.

```sh
build/host/state_protocol_probe --device "Variasynth Analog" \
  --device-occurrence 1 --timeout 5
```

Success prints `protocol_ready=1`, revision, complete-Performance fingerprint,
and rejected-transfer count. A firmware image predating the state adapter will
time out; that is not evidence that the new source is broken. Reconcile the
installed image identity first.

CoreMIDI output packetization is part of this transport contract. A maximum
schema-one state frame is 843 SysEx bytes. Do not let CoreMIDI or a wrapper split
it at 256-byte boundaries: USB-MIDI carries SysEx in three-byte event payloads,
and a 256-byte split ends one byte into the next event. The accepted diagnostic
sender constructs 255-byte MIDIPackets, so the maximum frame is exactly
`255 / 255 / 255 / 78`. Any new JUCE, native-controller, or diagnostic sender
must prove 255-byte-aligned packetization or an independently tested equivalent
before it sends a state update.

The non-mutating maximum inbound probe exercises that exact Mac-to-device
boundary and expects a typed unsupported-message response without touching
Performance state:

```sh
build/host/state_protocol_probe --device "Variasynth Analog" \
  --device-occurrence 1 --timeout 5 \
  --maximum-inbound-probe CONFIRM_READ_ONLY_MAXIMUM_FRAME
```

This complements rather than duplicates the default query: a query proves a
large device-to-Mac response, while the maximum inbound probe proves the large
Mac-to-device request direction.

The only update mode republishes the exact state just queried. It is a real
device mutation because the accepted transaction increments revision even
though every sound parameter is identical. Run it only inside a predeclared
hardware gate after the read-only query and ordinary diagnostics pass:

```sh
build/host/state_protocol_probe --device "Variasynth Analog" \
  --device-occurrence 1 --timeout 5 \
  --no-op-update CONFIRM_IDENTICAL_STATE
```

The confirmation spelling is exact. On timeout, the probe sends a complete
query to reconcile authority and never blindly retries the update. Do not run
an independent diagnostic probe at the same moment until the declared response-
arbitration fixture establishes how the two receivers share the endpoint.

### Running a synchronized captured MIDI fixture

Do not start `diagnostic_probe`, `coreaudio_capture`, and `midi_probe` as three
independent terminal commands for an acceptance fixture. Use the captured
fixture runner after re-deriving both CoreMIDI occurrences, confirming the DAW
transport is inactive, and predeclaring a capture duration longer than the
named MIDI fixture:

```sh
scripts/run-captured-midi-fixture.sh \
  --run seed1-product-293a1dfb/product-rapid \
  --midi-device "Variasynth Analog" --midi-occurrence 1 \
  --diagnostic-device "Variasynth Analog" --diagnostic-occurrence 1 \
  --audio-device "828" --capture-seconds 20 --minimum-reports 15 \
  CONFIRM_CAPTURED_MIDI -- \
  --catalog-lifecycle product-rapid CONFIRM_SEND
```

The run name is a safe relative directory beneath `artifacts/`; an existing
directory is never overwritten. The runner starts both receivers first and
waits for exclusive readiness markers created only after the diagnostic MIDI
source is connected and the CoreAudio input has started. It sends no MIDI if
either receiver fails or times out. If a capture dies or the sender fails
after MIDI begins, it terminates only its own child processes, attempts the
four-Part panic, retains the failed run directory, and returns failure.

Each successful directory contains the raw diagnostic stream, diagnostic
summary, unnormalized stereo Float32 WAV, callback CSV, audio summary, MIDI
transcript, exact commands and tool hashes, and a SHA-256 list. The audio
summary now includes finite/non-finite and exact-zero counts, peak, RMS, DC
mean, capture-domain samples above 0.92, and full-scale counts for each
channel. The 0.92 count is a capture-domain observation; an external analog
interface can rescale the signal, so it is not by itself an exact firmware
limiter-engagement counter.

The host suite exercises the orchestration with fake tools. It proves that
MIDI starts only after both receivers are ready, no receiver-refusal path sends
MIDI, early capture and sender failures propagate, an incomplete MIDI fixture
requests the cleanup panic, the complete output set exists, and its hashes
verify.

## 7. What this does not test

USB capture bypasses the Seed3 TAC5242 analog codec and the purchased breakout
hardware. It is suitable for judging the synthesis algorithm, digital noise,
voice behavior, and USB scheduling. The MOTU analog capture measures the
codec and prototype wiring as a system, but a solderless breadboard and
unbalanced breakout do not establish production noise, grounding, crosstalk,
or output-stage quality.
