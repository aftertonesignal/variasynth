# Master DC-blocker subnormal tail — 2026-08-03

**Status:** host/static accepted prerequisite installed with the parent image;
exact image identity and idle hardware health pass, while active hardware cost
remains pending. This is a bounded render-path hygiene
correction discovered by the Four-Part factory-default objective gate; it is
not a synthesis feature, preset change, audible effect, or hardware result.

## Question

Can the common master DC blocker terminate an otherwise silent Engine at exact
Float32 zero without changing any normal-range output or adding material render
cost?

## Entry observation

At repository entry `ae7aa6c` plus the unaccepted factory-default candidate,
all thirteen deterministic probe rows reach zero active voices and pass their
finite, peak, limiter, step, identity, and contribution screens, but none emits
an all-zero final block after ten seconds of silent cleanup. Every row settles
at the same `1.070592027e-42` absolute output, classified `FP_SUBNORMAL` on the
host. The only common state after all voices and per-voice filters are inactive
is the master `dsp::DcBlocker`; its recurrence stores every output without the
small-state flush already used by the common output filter and stereo-motion
delay.

**Inference:** Float32 rounding has trapped the asymptotic master state at a
nonzero subnormal fixed point. This is not audible signal, but it violates the
project's exact-zero and denormal hygiene contracts and can leave avoidable
slow-path arithmetic on hosts that do not flush subnormals in hardware.

## Exact candidate

In `DcBlocker::Process`, apply the existing Variasynth small-state law to the
newly computed output before storing and returning it:

```text
output = abs(raw_output) < 1e-20 ? 0 : raw_output
```

The comparison is strict. Values at exactly `1e-20` remain unchanged. The input
history is still updated exactly. No coefficient, cutoff, transfer law above
the threshold, API, layout, initialization, backend, or other DSP state may
change. The candidate adds one bounded absolute-value/compare/select per
channel per frame and no loop, allocation, I/O, lock, exception, division, or
transcendental to rendering.

## Gates

1. A direct deterministic reference proves bit-exact equality while the raw
   recurrence magnitude is at or above `1e-20`, exact zero below it, and no
   subnormal output over a long impulse-to-silence tail.
2. The existing steady-offset rejection remains below `1e-5`; a new platform
   regression reaches exact zero from a nonzero state.
3. The complete factory-default probe reruns unchanged and every row reaches
   an all-zero block, with its preexisting peak, limiter, step, deterministic,
   distinct-hash, and contribution gates still passing.
4. Release and combined ASan/UBSan suites pass. Seven alternating entry and
   candidate mixed-catalog Release trials keep candidate/entry median render
   time at or below `1.03`.
5. `make firmware-usb-boot-sram` and `make firmware-analog` pass with unchanged
   `Engine`, `EngineStorage`, and `DcBlocker` object sizes and correct resolved
   placement/call paths.
6. Any hardware write remains gated by the parent factory-default listener
   decision, a guarded BOOT_SRAM package, one intended DFU target, and the
   protected board's simultaneous normal-mode witness.

Failure restores the entry recurrence exactly. A pass accepts only denormal
termination in the common master DC blocker; it does not authorize threshold
changes elsewhere, noise injection, global flush-to-zero mode, a new filter,
or any audible synthesis change.

## Result

The candidate is implemented exactly in `firmware/src/dsp/primitives.hpp`.
`sizeof(dsp::DcBlocker)` remains 12 bytes; `Engine` remains 20,360 bytes and
`EngineStorage` remains 36,864 bytes. The direct platform regression matches a
binary32 reference exactly while the raw recurrence is at or above `1e-20`,
then reaches exact zero and emits no subnormal value over 200,000 samples. The
prior one-second steady-offset result remains below `1e-5`.

The unchanged factory probe that exposed the defect now passes every one-voice,
eight-voice, mixed, and contribution row. All normal-range peak, RMS, and
maximum-step values reproduce; zero active voices now leads to an exact
all-zero block. Rainplate's longest cleanup is 48,144 frames, rather than the
entry probe exhausting 480,000 frames at `1.070592027e-42`.

Seven alternating entry/candidate mixed-catalog Release pairs measured:

| Pair | Entry ns/frame | Candidate ns/frame |
| ---: | ---: | ---: |
| 1 | 63.1098 | 63.0790 |
| 2 | 63.3696 | 63.8531 |
| 3 | 62.1804 | 63.5996 |
| 4 | 63.1735 | 63.6802 |
| 5 | 62.7627 | 64.1227 |
| 6 | 62.4075 | 63.9185 |
| 7 | 63.3312 | 63.4560 |

The medians are 63.1098 and 63.6802 ns/frame, ratio `1.009038216`
(0.9038% overhead), passing the `1.03` gate. The full render benchmark remains
valid; candidate mixed-catalog stable render measures 63.802 ns/frame in that
separate seven-trial run. The linked USB image exposes no `fabs` call—the
absolute-value/compare/select remains inline—and no allocation, I/O, lock,
exception, unbounded loop, or new state enters the strict path.

Release and combined ASan/UBSan each pass 18/18. On the combined parent source,
the USB BOOT_SRAM image is 139,892 bytes, BIN SHA-256
`c022b492dd1edccdc3c7f9cea9d4a899d4b64a730cc65a827130effa6c1c9e61`;
analog BOOT_SRAM is 153,676 bytes, BIN SHA-256
`cf58e89417b305ee6ee1d7206290bf82622975ab88d642e6d92b080ff0f02510`.
Both placement verifiers pass. These combined image sizes are not attributed
to this four-line correction in isolation.

**Disposition:** accepted as the exact prerequisite for the parent factory-
default gate and installed in the CRC-attested Seed 1 image. No listening
credit is needed for a change confined below `1e-20`; the active hardware cost
remains attributed only to the host comparison until an active-load capture.

## Provenance

No external source was consulted. The candidate reuses the exact `1e-20`
small-state convention already present in Variasynth's common output filter and
stereo-motion state. This is independently specified engineering provenance,
not legal or hardware acceptance.
