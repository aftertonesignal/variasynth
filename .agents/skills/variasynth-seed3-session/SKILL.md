---
name: variasynth-seed3-session
description: >
  Conduct a controlled Variasynth hardware session with a connected Daisy
  Seed3: establish source and device state, build and hash firmware, enter and
  verify ROM DFU, write through guarded direct or boot-managed paths, apply
  byte-for-byte readback or CRC attestation as appropriate, restore normal
  mode, confirm the selected USB or analog backend, run probes, capture direct
  or interface-return audio, collect diagnostic CCs, panic stuck notes, and
  write the handoff. Use for
  "flash the Seed3", "test on hardware", "DFU", "device connected", "Bitwig
  test", "capture Variasynth", "MIDI probe", "panic stuck notes", "USB
  enumeration", or "hardware session".
---

# Seed3 session

Treat every flash and capture as an identified experiment. Preserve the
distinction between repository source, a locally built binary, the image
verified on the board, and the audio produced by that image.

## Never send to a live bus, and never read one

Two rules earned by getting both wrong repeatedly in one session.

**Coordinate before sending anything.** Notes, control changes, panics, and
writes all change what the user hears and what their Parts are set to. Say what
will be sent and wait. Silently retriggering notes, or switching a Part's
Structure mid-session, turns an ordinary question into an hour of confusion
because the user is then playing into an instrument that was changed underneath
them.

**`max_queue_depth` does not prove MIDI is currently arriving.**
`maximum_event_queue_depth` is a boot-lifetime high-water mark, copied into
every snapshot and never reset, so a non-zero value means only that events
arrived at some point since boot. It was used as evidence of a live bus to
dismiss a user-reported stuck-note defect twice. The user was right and the
defect was real. Do not use that counter to argue a measurement is contaminated;
establish a quiet bus by stopping the transport and confirming with the user.

**When a user reports a fault, reproduce it on host before explaining it away.**
The stuck notes were reproducible in a few lines against the engine, with no
board involved. A host reproduction would have found the real defect in minutes
instead of producing two wrong diagnoses and a false correction in the
handoff.

To test whether voices are genuinely stuck: stop the transport, confirm the bus
is quiet, play a bounded fixture, then take **read-only** measurements at
intervals. Do not send a panic and infer from what follows.

## Attestation proves the image, not the behaviour

A matching CRC proves the intended bytes are installed. It proves nothing about
whether a change works. Do not report a fix as verified because its attestation
passed; verify the behaviour the fix was meant to produce.

## Establish intent and current state

Read:

1. `HANDOFF.md`, when present;
2. its dated handoff target;
3. the active file in `docs/experiments/`; and
4. `docs/bring-up.md`.

Without the local notes the state of a connected board is unknown.
Derive it live before any action, and treat no recorded image as installed.

Determine whether the task is inspection, build-only verification, a planned
flash, or a named live experiment. Do not flash merely because a board is
connected or a new image compiles.

Record:

```sh
git status --short --branch
git rev-parse HEAD
git submodule status
```

Inspect USB and DFU state without assuming a backend:

```sh
dfu-util -l
system_profiler SPUSBDataType SPAudioDataType
```

Normal Variasynth mode and STM32 ROM DFU are mutually exclusive. A missing
CoreAudio endpoint is expected both in ROM DFU and for the analog MIDI-only
USB backend; identify the product and declared firmware mode before judging
enumeration.

## Build without changing the device

Run:

```sh
make test
make firmware
shasum -a 256 build/firmware/variasynth_seed3.bin
```

When shared engine or analog callback code is in scope, also run:

```sh
make firmware-analog
```

Record the Git commit, backend, CPU profile, compiler, ELF and raw-image
hashes, flash bytes, and every SRAM region. Describe the image as **built but
unflashed** until the guarded write occurs. Direct-internal installation is
verified only after byte-for-byte readback; a boot-managed application has no
valid QSPI readback through DaisyBootloader v6.4 and is identified only after
its declared cold-start CRC attestation. Obtain the accepted control profile
and exact reproduction command from the active experiment; a generic build
target cannot silently replace it.

## Enter and verify ROM DFU

Have the user perform the physical sequence when needed:

1. hold `BOOT`;
2. tap and release `RESET`;
3. release `BOOT`; and
4. run `dfu-util -l`.

Require exactly one VID:PID `0483:df11` target with internal-flash alternate 0
at `0x08000000`. Stop if the count, alternate, address, or target identity
differs. Do not guess which of several attached STM32 devices is Variasynth.

The ROM bootloader is separate from the application and remains the recovery
path, but that recoverability is not permission for speculative flash cycles.

## Flash through the guarded path

First establish, from `HANDOFF.md` or by deriving it live,
whether the target uses direct internal deployment or a Daisy bootloader. This
section applies only to direct internal deployment. If a Daisy bootloader is
installed or under test, stop and use the
`variasynth-boot-layout` workflow; a direct write at `0x08000000` can overwrite
the bootloader. A boot-managed application must be programmed only from its
verified content-addressed bundle, never from mutable `build/firmware-*`
artifacts or a manually staged rollback.

Run only:

```sh
make flash-internal
```

The default selects and rebuilds the direct USB-audio image. For a predeclared
standalone direct-internal experiment, use the named variant:

```sh
make flash-internal FLASH_VARIANT=standalone
```

The accepted analog backend is boot-managed. `FLASH_VARIANT=analog` therefore
rejects and directs the operator to the guarded bundle-based `BOOT_SRAM` path.

Use `FLASH_VARIANT=external FLASH_IMAGE=<path>` only for a separately built
and identified experiment whose source, build, size, and hash have already
been recorded.

The target:

- rebuilds the selected repository image;
- requires exactly one internal-flash DFU target;
- writes the raw `.bin` at `0x08000000`;
- reads back exactly the programmed byte range;
- compares it byte for byte; and
- intentionally leaves the Seed3 in DFU after verification.

Do not substitute a bare `dfu-util -D`, pass the Intel HEX file, change the
address, or skip readback. Capture the verified hash from the command output.
Do not reuse this target for a QSPI- or SRAM-boot application.

After success, ask the user to tap `RESET` without holding `BOOT`. Do not call
the image running until normal enumeration returns.

## Confirm normal enumeration

Use the backend table in `docs/bring-up.md` and the identity declared by the
experiment. USB-audio mode must expose the expected stereo 48 kHz format and
MIDI endpoints. Analog mode must expose MIDI, no Seed CoreAudio endpoint, and
codec audio on the routed physical interface inputs.

Useful checks:

```sh
system_profiler SPUSBDataType SPAudioDataType
build/host/coreaudio_capture --list
build/host/midi_probe --device "<declared MIDI product>" --panic
```

When using an Aggregate Device with USB audio, clock from the stable monitoring
interface and enable drift correction for Variasynth. For causal diagnosis,
capture `Variasynth Stereo` directly rather than the aggregate. The analog
backend should normally use the plain interface device and its physical input
pair.

## Select a workload

Use one named fixture at a time:

```sh
build/host/midi_probe --help
build/host/midi_probe --device "<declared MIDI product>" <fixture arguments>
```

Use the exact dense, held-slot, isolated-controller, broad-soak, burst, or
arpeggio arguments predeclared by the experiment; do not substitute a more
convenient workload after observing a failure.

Use the exact product name reported by CoreMIDI. Use `--panic` before and after
an experiment when DAW route or channel changes could have lost note-offs. A
note-off on a different MIDI channel cannot release the original Part;
distinguish that valid pairing behavior from an allocator defect.

Keep an audio client actively consuming the USB stream during a streaming
test. State the exact Bitwig project, clip, loop length, MIDI channels, buffer
settings, and route when the DAW fixture is material.

## Capture direct audio and diagnostics

Select the backend's actual capture source:

```sh
build/host/coreaudio_capture \
  --device "<USB source or analog interface>" \
  --seconds 180 \
  --output artifacts/<descriptive-name>.wav
```

Capture USB audio directly from the Seed endpoint. Capture analog audio from
the declared physical interface return, not an obsolete Aggregate Device.

Use the `.callbacks.csv` sidecar to distinguish sample-time gaps, callback
wakeup jitter, within-callback steps, and callback-boundary steps. The
recorder preallocates callback storage and writes files only after stopping.

Collect complete channel-16 reports: CC 99–127 for USB audio and CC 98–127
for analog. Interpret them from `docs/architecture.md`; do not rely on a
remembered field mapping. Check at least:

- active voices and render load;
- steal and transition counts;
- backend-appropriate deadline/transport, overflow, over-70%, service-limit,
  and resynchronization counters;
- complete callback and complementary non-render work in analog mode;
- boundary and interior sample-step fields;
- associated event mask, Part, and data bytes; and
- MIDI batch and recognized-controller fields.

A clean transport counter does not prove clean DSP. A large sample delta does
not prove an audible fault. Correlate telemetry, waveform location, event
context, and listening.

## Handle listener timestamps

Record audible callouts immediately, but distinguish:

- the listener's musical position or wall-clock time;
- message delivery time;
- tool startup and capture time; and
- measured sample offset in the final WAV.

Do not align a chat timestamp to a waveform without accounting for known
delivery latency.

## Close the session

Before leaving:

1. stop the DAW or probe;
2. send four-Part panic;
3. confirm active voices return to zero;
4. identify which image remains on the Seed3;
5. preserve raw captures under ignored `artifacts/`;
6. record filenames and measurements in the experiment document;
7. update the journal with the narrative result, when the local notes are
   present; and
8. update `HANDOFF.md`, when present, with the exact next controlled action.

Use **passed**, **failed**, **inconclusive**, or **not run** for each gate.
Never convert a quieter or less frequent symptom into a fix claim without the
named acceptance run.
