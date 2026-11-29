# Prepared-state Cortex call-graph audit — 2026-07-31

## Question

Does the exact, already-screened Part-prepared candidate safely replace
render-reachable per-voice envelope/filter transcendental setup with bounded
per-Part preparation, and does that reduction close the first broad callback
gate on the Seed3 at 480 MHz?

Two predecessors rejected themselves rather than reinterpret frozen gates.
The latest showed that byte-identical `Engine::Render` is logically
incompatible with this optimization: a pending cross-Part start commits from
inside the render call graph, and the candidate intentionally removes its
envelope/filter setup calls. This final audit is declared before any candidate
flash or device evidence.

## Frozen identity

- Source diff over implementation and regression files:
  `f81a91963b5171e434fa2d64c06ee8d6f269052e662d3f6ad54b599912e63cc1`
- Source basis and dependency/toolchain identities are those in
  [the replication](2026-07-31-part-prepared-derived-state-replication.md).
- Exact 480 MHz analog binary: 124,820 bytes, SHA-256
  `8a52f10eacf41e2fc1d65f74a248c5968b7f138f707a1b9981732564599e7ad9`
- Exact analog ELF SHA-256:
  `35b0d40eeb96efe52b1d1a748c3a80b12783edaf46ec501dd88f9d9b79b126c4`
- Device: Seed3 serial `200364500000`, currently in STM32 ROM DFU
- Runtime: 480 MHz, 48 kHz, 48-frame analog callback, four Parts, eight
  shared slots, USB MIDI

No source or build change is permitted. A diff, binary, ELF, dependency, or
toolchain mismatch invalidates this declaration.

## Static acceptance

The following already-collected evidence is frozen and must reproduce before
flash:

1. Release and ASan/UBSan pass; all exact signal hashes remain accepted.
2. Initial setup outer median is 308.430 ns/boundary, 25.687% below control
   and below the 311.279 candidate-worth gate.
3. Three-run render outer medians are 148.935 stable, 166.972 for CC 17, and
   152.351 for CC 18, all within their frozen 1% ceilings.
4. `PhaseFoldVoice::Process` is byte-identical to control. Candidate
   `Engine::Render` has exactly four PhaseFold calls, eight fixed-size
   `memcpy` calls, and two pitch `powf` calls, matching control; its ten
   `expf` and four `tanf` calls are absent, and no new target appears.
5. The complete callback contains six statically emitted `expf` and two
   `tanf` sites for Part preparation. Source control flow guards them with a
   four-bit validity mask: one preparation per invalid Part before note start
   or final publication. There is no envelope or oversampling exponential in
   voice start/reset and no filter tangent in render-reachable pending commit.
6. No allocation, deallocation, I/O, lock, exception, retry, virtual dispatch,
   ninth voice, data-dependent loop, parameter formula, smoothing recurrence,
   DSP equation, event bound, or diagnostic definition changed.
7. The analog image leaves 6,252 bytes in the direct region and uses 28,276
   bytes of primary SRAM plus 16,384 bytes of RAM_D2.

Any mismatch stops before flash. Unlike the failed byte-identity gate, this
strict-subset audit evaluates the work deliberately removed and does not
permit an unreviewed compiler reorganization.

## Hardware acceptance

After verifying exactly one STM32 internal-flash DFU target with serial
`200364500000`, flash this exact image once through the guarded external-image
path and require byte-for-byte readback. Reset normally and verify
`Variasynth Analog`, panic, and at least five complete zero-voice reports.

Then run, unchanged:

1. 15-second one-, four-, six-, and eight-slot holds;
2. the dense transition fixture;
3. 15-second isolated CC 17 and CC 18 fixtures;
4. the exact 60-second broad fixture, including its first 36-event report and
   sustained 28-event reports; and
5. final panic with at least five zero-voice reports.

All requested counts must occur and return to zero. Every render and complete
callback report must be at most 70%. `CC 99`, `CC 105`, `CC 106`, `CC 107`,
and `CC 114` remain unchanged at zero. The first 36-event report must be at
most **68% complete callback** and **3% non-render**, retain batch 36, and
show no backlog at the next group; sustained batches remain at most 28.

A clean performance miss is recorded without clock alternation. Any signal,
numeric, lifecycle, deadline, overflow, resynchronization, enumeration,
reset, or stuck-voice failure requires the exact read-back-verified 400 MHz
recovery image. Passing keeps 480 MHz as the development baseline, not a
production clock decision.

## Results

The frozen static evidence reproduced without a source, binary, ELF,
dependency, or toolchain mismatch. The guarded flash path found exactly one
internal-flash DFU target, serial `200364500000`, programmed all 124,820
bytes, and read them back with the declared binary hash. After normal reset,
macOS enumerated `Variasynth Analog`, ROM DFU was absent, and the four-Part
panic succeeded.

Seventeen complete initial reports showed zero voices, 1% render and complete
callback load, and zero values for every named fault counter. Stable scaling
then passed at every requested voice count. The table excludes each fixture's
first requested-count report:

| Held slots | Evaluated reports | `CC 103` render | `CC 100` callback |
| ---: | ---: | ---: | ---: |
| 1 | 15 | 7–8% | 8% |
| 4 | 14 | 27–28% | 27–28% |
| 6 | 14 | 39–40% | 39–40% |
| 8 | 14 | 51–52% | 52% |

The dense fixture reached eight voices, made exactly one compatible retarget,
and returned to zero. Its three complete eight-voice reports reached at most
56% render and 57% complete callback load, with a maximum queue depth of 8
and maximum applied batch of 4.

Both isolated moving-control fixtures returned cleanly to zero. Across all
eight-voice reports, including each combined start boundary, CC 17 reached
57–60% render and 58–61% complete callback load; CC 18 reached 55–58% render
and 57–60% complete callback load. Their maximum queue depth and applied batch
were both 12. After the combined boundary, the recurring batch was 4.

The broad fixture supplied one combined and 60 sustained eight-voice reports.
The first applied all 36 events at one boundary and measured 65% render, 68%
complete callback, and 3% non-render work. The next report applied 28 events,
so there was no backlog. Every sustained report retained batch 28 and measured
62–65% render, 64–67% complete callback, and 2% non-render work. Queue
high-water was 36 of 128.

`CC 99`, `CC 105`, `CC 106`, `CC 107`, and `CC 114` remained zero in every
fixture. Every requested voice count occurred and returned to zero. Final
panic produced 20 complete zero-voice reports at 1% render and 1–2% complete
callback load, again with all named fault counters at zero. No reset,
enumeration loss, stuck voice, overflow, resynchronization, deadline miss, or
service-limit hit occurred during the run.

Generated builds and raw captures remain ignored locally. Their recorded
identities are:

| Fixture | Raw diagnostic log | SHA-256 |
| --- | --- | --- |
| Initial zero | `artifacts/prepared-state-480-initial-zero-midi.log` | `a954f5447bc8189fdfb0541db7c86fdacc822a432bee4c65cf01d6ae261b61b1` |
| Stable one | `artifacts/prepared-state-480-hold1-midi.log` | `f2c60ae7b04daf93e61ad2072e793b9f59765af5ad35f0287d572ba067c5fc87` |
| Stable four | `artifacts/prepared-state-480-hold4-midi.log` | `f740e29269e390ecae658cc9aa48b229004df047efb006a0b16f1d8ae029ecc6` |
| Stable six | `artifacts/prepared-state-480-hold6-midi.log` | `5b6cdc302bf08d0fd6be88b744cafda6cb8fbc2aebf7bb44a564cff76efa8f1e` |
| Stable eight | `artifacts/prepared-state-480-hold8-midi.log` | `7e6692fc143efbe567cf31b00593cd0e614fa4016095a130b870041edec63d23` |
| Dense | `artifacts/prepared-state-480-dense-midi.log` | `b2fc4b2edf2e6412ef86b7c45918de158b6aad024e6ed117aaed2b13ef684919` |
| Isolated CC 17 | `artifacts/prepared-state-480-cc17-midi.log` | `332e74a04b9a5bc33a2d9bf4873d982be86deb52de1b10a02e1ff4cf8addd60c` |
| Isolated CC 18 | `artifacts/prepared-state-480-cc18-midi.log` | `a043373dc6b2076bd16818c1d4ba05e029fa02a147905dc312bdd1a54192065f` |
| All controllers | `artifacts/prepared-state-480-allcc-midi.log` | `bf50f2151be95bdd435e5a1674301931b04bb57689d13f3dfae6aae86ae7c04a` |
| Final zero | `artifacts/prepared-state-480-final-zero-midi.log` | `9c9d633b04d46725bbbe9bccb856ea2c1c84f7e6b8155803f474c07720c72ad5` |

## Disposition

**Accepted.** Part-owned prepared state removes the render-reachable envelope
and filter transcendental setup without changing the accepted signal,
lifecycle, or smoothing behavior. It lowers the predecessor's failing first
broad complete-callback report from 71% to the declared 68% ceiling, while
the sustained broad path remains at or below 65% render and 67% callback.

This closes the prepared-state optimization and keeps 480 MHz as the
development baseline. It does not by itself establish production thermal,
power, lifetime, or clock suitability, and it does not relax the 30% peak
headroom gate for later Structures or effects.
