# PhaseFold transition and automation headroom — 2026-07-31

## Question

After the unit-phase endpoint candidate passes the stable eight-slot gate, does
the same read-back-verified 400 MHz image retain 30% peak render and complete-
callback headroom during the deterministic steal/transition fixture and a
sustained eight-slot, 280-CC-per-second automation soak?

This follow-up prevents a stable hold from being mislabeled as the complete
PhaseFold workload budget. It changes no firmware, sound, clock, topology,
voice count, or diagnostic definition.

## Predeclared fixture

### Identity and fixed conditions

- Source: commit `010446c2c1c6d444a7d7516f3ae58e68a6a3396b`
  (the exact DSP/test diff was committed after the hardware run; its flashed
  image identity below is the experiment's device authority)
- libDaisy:
  `9498417add4a4c76bc10737d5e9f43750a4da639` (`v8.1.0`)
- TinyUSB:
  `dae3f9a366bfcddbf9dcf1b48d7500286a849539` (`0.21.0`)
- Device: Seed3 serial `200364500000`
- Read-back-verified analog image:
  `884b8f81d5955cd993526fa3878d61d020e76a0c8f919e20d1e461ef588944f3`,
  126,404 bytes
- Profile: 400 MHz, 48 kHz codec/SAI, 48-frame callback
- MIDI-only USB product: `Variasynth Analog`
- Same breadboard, analog route, host connection, and firmware session as the
  passing stable-slot experiment
- Bitwig stopped; no audio capture or listener action is required
- Pre-run state: stable eight-slot maximum 62–63%, `CC 106 = 0`, final panic,
  five complete zero-voice reports with all named faults zero

`CC 103` and `CC 106` measure `Engine::Render` plus adjacent step-event
bookkeeping. They exclude MIDI-event application, output copying, diagnostic
snapshot publication, and the rest of the callback. Analog `CC 100` reports
the complete callback and is gated separately.

### Workloads

1. **Dense transition fixture:** run `build/host/midi_probe --device
   "Variasynth Analog"`. It begins with panic, fills four then eight slots,
   forces one deterministic compatible steal with a ninth note, automates
   selected controls, releases all Parts, and preserves two seconds of tails.
2. **Sustained automation fixture:** run `build/host/midi_probe --device
   "Variasynth Analog" --soak-seconds 60`. It holds two notes on each Part and
   sends CC 17–23 on every Part once per 100 ms: 28 recognized changes per
   step, or 280 per second, for 60 seconds before release.
3. Send a final four-Part panic and retain at least three complete zero-voice
   reports.

Capture complete channel-16 reports with `receivemidi`; raw logs remain under
ignored `artifacts/`.

### Gates

| Condition | Pass condition |
| --- | --- |
| Identity | Exact running image, source basis, commands, durations, and raw-log hashes recorded |
| Voice lifecycle | Eight voices observed where expected; deterministic fixture steal occurs; both workloads and final panic return to zero |
| Render headroom | Maximum `CC 103` is at most 70% in both workloads |
| Exact threshold | `CC 106` does not advance from zero in either workload |
| Callback headroom | Maximum analog `CC 100` is at most 70% in both workloads |
| Deadline and handoff | `CC 99`, `CC 105`, `CC 107`, and `CC 114` remain zero |
| Queue bound | `CC 101` remains below 128 |

Any `CC 106` advance fails render headroom even when the rounded one-second
peak is 70. A missing or incomplete report around a counter change makes the
affected workload inconclusive. Failure does not revoke the stable-slot
result; it keeps transition/automation optimization open and prevents broad
compute closure. No rollback is required for a load-only failure because the
candidate already passed signal, lifecycle, stable-cost, and device-integrity
gates; a deadline, handoff, non-finite, stuck-note, or enumeration failure does
require panic and device-state review.

## Results

### Dense transition fixture

The deterministic fixture produced 11 complete reports. It reached eight
voices, advanced the steal count exactly once, automated the named controls,
released through two voices, and held zero. Its maxima were:

- `CC 103 = 67%` render load;
- `CC 100 = 69%` complete-callback load;
- `CC 101 = 8` maximum event-queue depth; and
- `CC 106 = 0` throughout.

`CC 99`, `CC 105`, `CC 107`, and `CC 114` remained zero. This workload passes
all predeclared gates.

Raw log:
`artifacts/seed3-analog-dense-884b8f81-midi.log`, SHA-256
`404420702e953771dc574070c4bbacc876dffca1c8b607fae9d23d6f4d053082`.

### Sustained automation fixture

The 60-second soak produced 68 complete reports: 60 at eight voices and seven
at zero around the fixture. It returned to zero without queue overflow or
resynchronization, but failed both cost gates:

- maximum `CC 103 = 78%`;
- most eight-voice reports held `CC 103 = 75–76%`;
- maximum `CC 100 = 86%`;
- most eight-voice reports held `CC 100 = 81–83%`; and
- maximum `CC 101 = 28`, still below the 128-event queue capacity.

The exact over-70 counter changed from zero to 54 in the first eight-voice
report and wrapped repeatedly before ending at 1. The event-service-limit
counter likewise advanced and wrapped repeatedly, ending at 95. No exact
event count is inferred from either modulo-128 value. `CC 99`, `CC 105`, and
`CC 114` remained zero.

Raw log:
`artifacts/seed3-analog-soak-60s-884b8f81-midi.log`, SHA-256
`97b221da42e3f2f0099b0ab7444f7fa02cc9841128203375bfc7965dfef004ba`.

The service-limit behavior follows the fixture's intentional delivery of 28
controller events in each 100 ms burst while the callback applies at most 16
per boundary. The absence of queue overflow and resynchronization shows that
the bounded handoff caught up, but the gate correctly rejects repeated
service-limit hits.

### Final state and attribution boundary

A final panic was followed by five complete zero-voice reports at 2% render
and callback load. The cumulative `CC 106 = 1` and `CC 107 = 95` values stayed
unchanged through those reports; deadline misses, queue overflows, and
resynchronizations remained zero. The closing log is
`artifacts/seed3-analog-stress-final-zero-884b8f81-midi.log`, SHA-256
`639928a97b02d0f7377e585c55f622779eead44affd0abb97cdece3ac020388f`.
The board remains in normal mode on read-back-verified image `884b8f81…44f3`.

Because `CC 103` excludes event application, the sustained render increase is
state-dependent DSP work triggered by automation rather than the callback's
MIDI dequeue cost. Static inspection makes per-sample filter-coefficient
smoothing the strongest current hypothesis: cutoff or resonance movement
smooths physical `g` and `k` for each voice and recomputes their coupled
normalization with a division on every moving sample. Other continuously
smoothed PhaseFold values use bounded multiply/add recurrences. This is an
inference from the workload contrast and source, not yet isolated cycle
evidence.

## Gate disposition

| Condition | Disposition |
| --- | --- |
| Identity | **Passed** |
| Voice lifecycle | **Passed** |
| Render headroom | **Passed** for dense at 67%; **Failed** for soak at 78% |
| Exact threshold | **Passed** for dense; **Failed** for soak with repeated wraps |
| Callback headroom | **Passed** for dense at 69%; **Failed** for soak at 86% |
| Deadline and handoff | **Passed** for deadline, overflow, and resync; **Failed** for repeated bounded service-limit hits in soak |
| Queue bound | **Passed** at 28 of 128 maximum |

## Conclusion and next pivot

The unit-phase endpoint image resolves stable eight-slot cost and the short
steal/transition fixture at 400 MHz. It does not close PhaseFold's sustained
automation budget. Therefore eight slots remain the target and the accepted
bit-identical lookup work remains useful, but broad compute closure and
Machine 2 integration stay gated.

The next smallest discriminating experiment should isolate filter movement
from the other six automated controls using eight held voices and one
controller family at a time. If cutoff/resonance alone reproduces the load,
prototype a bounded normalization update that derives `a1` coherently from
the smoothed physical state—never independent coefficient interpolation—and
compare numeric, audible, host, and Seed3 cost against this exact fixture.
Separately, the host probe should eventually pace or batch automation in a way
that tests realistic control traffic without making the declared 16-event
callback bound meaningless; the present burst remains valid overload evidence
and must not be reinterpreted after the fact.

## Follow-up disposition

The predeclared controller-family comparison is complete in
[`2026-07-31-phasefold-controller-isolation.md`](2026-07-31-phasefold-controller-isolation.md).
Cutoff and resonance individually pass at 68% without advancing `CC 106`.
Generic parameter movement instead activates all ten generic smoothers per
voice during one shared window and reaches the threshold region. The next
candidate therefore targets selective generic smoothing, not filter
coefficient interpolation.
