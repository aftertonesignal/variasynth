---
name: variasynth-render-path-review
description: >
  Audit Variasynth audio rendering and real-time-adjacent changes for bounded
  execution, allocation and I/O safety, numerical stability, discontinuities,
  smoothing coherence, flash and CPU cost, and adequate host and Seed3
  evidence. Use for "render path", "audio glitch", "crackle", "click",
  "dropout", "DSP review", "real-time safe", "RT-safe", "Engine::Render",
  "VoiceSlot", "Machine voice", "filter change", "oscillator change", "CPU
  headroom", or any code reachable during a 1 ms render quantum.
---

# Render-path review

Review both deadline safety and signal correctness. Passing native tests does
not prove that an eight-slot release image meets the Seed3 deadline, and a low
CPU reading does not prove that its waveform is correct.

## Identify the backend and timed boundaries

The USB-audio chain is main-loop scheduled:

```text
TinyUSB service and MIDI application
  RenderUsbPacket
    Engine::Render(48 frames)
    FloatToPcm24In32
    bounded USB audio FIFO write
```

The analog chain is codec-callback scheduled:

```text
SAI DMA callback
  bounded MIDI event drain and ordered raw Part staging
  bounded dirty-Part preparation and final publication
  Engine::Render(48 frames)
  output copy and coherent diagnostic snapshot
```

Within `Engine::Render`, each active `VoiceSlot::ProcessBlockInto` reaches the
selected Structure, with a sample-accurate fallback to `VoiceSlot::Process`
during replacement. Stereo sum, DC blockers, and limiting follow. Everything
reachable from `Engine::Render` is the strict render path.

The surrounding scheduler differs by backend. USB MIDI application, packet
conversion, FIFO writes, diagnostics, and USB service share the main loop. In
analog mode, event application, raw Program staging, live-target publication,
note preparation, output copy, and snapshot publication are callback-adjacent
and contribute to the complete callback even though they are outside CC 103.
Audit and measure both regions.

A pending cross-Part start can commit while processing a render block. It may
consume an already prepared snapshot but must not perform parameter
transcendentals, allocation, I/O, or unbounded setup there.

## Audit fixed cost

Reject the change if the strict render path introduces:

- `new`, `delete`, `malloc`, owning container growth, string construction, or
  hidden allocation;
- file, console, USB, network, or debug-print I/O;
- a mutex, semaphore, wait, sleep, or retry-until-success loop;
- exceptions, `throw`, or a failure path that unwinds;
- recursion or work bounded by untrusted input rather than fixed capacities;
- graph construction, parsing, patch validation, or dependency initialization;
- undefined behavior from object lifetime, strict aliasing, signed overflow,
  alignment, out-of-range shifts, or unchecked index arithmetic; or
- a ninth concurrently rendered Structure during voice replacement.

Prefer fixed arrays and preinitialized state. Put structural preparation
outside rendering and publish only a complete, validated bounded state.

Check event paths for hidden hot work. Preserve ordered raw Part state, fixed
prepared snapshots, per-voice physical evolution, and the analog callback's
declared total-event, high-cost-event, and dirty-Part bounds. A controller
gesture may update all eight active voices; a note can trigger selection and
transition work. Bound that cost explicitly and include it in complete-
callback evidence.

## Audit DSP cost

For each new per-sample operation, ask:

- Does it run once, twice because of oversampling, per voice, or per channel?
- Can a note- or parameter-invariant term be cached?
- Can a stable smoother bypass its update math?
- Is a transcendental required at audio rate, or can a measured table or
  recurrence preserve quality?
- Does the optimization change the mathematical transfer or only its
  evaluation?
- What flash increase accompanies the speed change?

Do not trade away the musical premise silently. If a cheaper approximation
changes the sound, evaluate it as a design alternative with listening and
spectral evidence.

## Audit numeric safety

Exercise:

- every public parameter minimum, maximum, and midpoint;
- low and high MIDI notes plus full pitch bend;
- zero or near-zero denominators;
- phase wrapping and increment bounds;
- maximum feedback, fold, resonance, and gain combinations;
- silence and long release tails;
- NaN and infinity propagation;
- DC accumulation and subnormal state; and
- left/right gain and pan symmetry.

Clamp at the owning boundary. Guard invalid mathematical domains before they
reach the limiter. The limiter is not a substitute for stable upstream DSP.

For coupled state such as the topology-preserving filter, smooth physical
frequency and damping terms and recompute dependent normalization coherently.
Do not interpolate several derived coefficients independently unless the
intermediate system is proven stable.

## Audit discontinuities and lifecycle

Preserve the distinction:

- a fresh inactive slot initializes immediately behind a zero-level attack;
- same-Part release-tail reuse and cross-Part stealing follow different
  allocator priorities and note ownership; and
- every active-slot replacement in the product catalog reaches exact zero
  before starting fresh state, then fades in. No product Machine currently
  uses the retained compatible-retarget diagnostic counter.

Test note-on, repeated note-on, note-off, panic, release-tail steal, same-Part
steal, cross-Part steal, pending replacement, parameter change during a
transition, and all-notes-off while a replacement is pending.

Use adjacent-sample deltas as locators, not universal click definitions.
Naturally bright nonlinear waveforms can have large legitimate derivatives.
Tie an anomaly to event context, repetition cadence, and listening.

## Verify on the host

Run:

```sh
make test
build/host/control_trajectory_probe --self-test
build/host/render_benchmark
```

Add or update a deterministic regression in `tests/engine_tests.cpp` or
`tests/voice_slot_tests.cpp` for the specific property changed. Use
`tools/control_trajectory_probe.cpp` for live-control trajectories,
`tools/catalog_callback_benchmark.cpp` and
`tools/catalog_activation_breakdown_benchmark.cpp` when moving or caching
control-boundary work, and `tools/render_benchmark.cpp` for stable and moving
render controls. Freeze controls, repetition count, aggregation, and
tolerances before reading the candidate result.

For sanitizer coverage:

```sh
cmake -S . -B build/host-sanitize \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"
cmake --build build/host-sanitize --parallel
ASAN_OPTIONS=detect_leaks=0 \
  ctest --test-dir build/host-sanitize --output-on-failure
```

## Verify the embedded artifact

Run:

```sh
make firmware
make firmware-analog
shasum -a 256 build/firmware/variasynth_seed3.bin
```

Record the exact backend/profile build command, ELF and binary hashes, every
memory region, and comparison control. Ordinary targets do not prove the
profile running on a board. Inspect Cortex call targets, backward branches,
and section placement when the optimization depends on compiler layout or
moving work across the strict/adjacent boundary. Do not accept the change from
compilation alone.

Interpret load telemetry precisely: CC 103 times `Engine::Render` plus the
adjacent step-event bookkeeping before its cycle sample, and CC 106 applies
the 70% threshold to that region. It is not total MCU load. In analog mode,
CC 100 measures the complete callback and CC 98 its complementary non-render
work; require both the render and complete-callback gates. Read CC 99, CC 101,
CC 105, CC 107, CC 114, and CC 122 from the backend-specific architecture
table rather than carrying USB meanings into an analog run.

Use the Seed3-session and experiment-record skills for a controlled live run.
At minimum, measure one, four, and eight active slots, isolated moving
controls, broad multi-Part automation, stealing, release, and silence. Require
zero relevant deadline, overflow, exact-threshold, service-limit, and
resynchronization increments plus at least 30% measured peak render headroom;
analog mode also requires 30% complete-callback headroom.

For a claimed audio correction, replay the exact failing MIDI fixture. Capture
the USB backend directly from `Variasynth Stereo`; capture the physical analog
backend from the named audio interface input. A different probe can isolate
mechanisms but cannot establish that the reported symptom is fixed.

## Report the review

State:

1. the strict and adjacent paths inspected;
2. allocation, I/O, lock, loop, and exception findings;
3. numeric and lifecycle risks;
4. host verification;
5. firmware size and hash;
6. live headroom and capture evidence, if run; and
7. what remains unproven.
