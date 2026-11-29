# Live catalog level — 2026-08-02

**Status:** host/static slice passed; later hardware/listener accepted in the
accumulated checkpoint

## Question

Can the existing CC 7 level control become live for active and pending voices
on all four product Machines without changing their physical lifecycle,
breaking the exact replacement boundary, destabilizing output, or consuming a
material part of the render/callback budget?

This is the first musical-surface slice after closing the extended product
lifecycle checkpoint. It is not a hardware acceptance run and does not claim
that the new behavior is installed on Seed 1.

## Entry identity and boundary

- Entry source: `03d658f3e4cd464190d6dc3a0a0c381af78f3960`.
- Last product implementation source: `4f6e603ada98f167919eeefe402df12bc6077e1f`.
- Candidate implementation:
  `85ad1177f688da2959b480ac1aa84320747a445a`.
- Branch: `main`.
- Submodules: libDaisy
  `9498417add4a4c76bc10737d5e9f43750a4da639`; TinyUSB
  `dae3f9a366bfcddbf9dcf1b48d7500286a849539`.
- Embedded toolchain: repository-local ARM GNU 15.2.Rel1.
- Seed 1 retained installed BIN
  `8c20191d011ab48805f5efe466008b388c7eeff9fbcae463dedcec90a31e82c8`,
  source `4f6e603`, and CRC `0xc87ab269`.
- Seed 2 retained standalone Machine 2 Alpha `4c2fe60b…0d2`.
- No USB-MIDI send, reset, inventory, DFU entry, write, audio capture, or
  listening action occurred in this slice.

The observed Bitwig channel-remap stuck-note case remains an operational
Part-ownership edge: moving a transmitting track to a new channel can strand
the old Part's note-on. This slice does not change note ownership or claim to
repair that host sequence.

## Predeclared behavior

1. CC 7 remains normalized `0..1`, linear, with default `0.8` in each selected
   Machine payload.
2. The selected Program payload remains raw Part state. Note preparation
   captures its user level separately, prepares the concrete Structure at
   unity user level, and retains the Structure's fixed calibration.
3. One level smoother belongs to each physical `VoiceSlot`; no mutable level
   trajectory enters shared Part state or any concrete Structure.
4. A fresh voice starts at its current target immediately. CC 7 then traverses
   a full-scale 60 dB residual in five milliseconds at 48 kHz and snaps to the
   exact target within an absolute `0.001` convergence bound.
5. Level zero is gain, not lifecycle. A gated voice started at zero remains
   active and may become audible if raised while its physical state remains
   alive.
6. A pending replacement owns its captured level. A publication for its Part
   updates that pending snapshot before commit. The donor smoother cannot leak
   across Parts, and the recipient begins at its own target after the existing
   exact-zero boundary.
7. Immediate USB/standalone composition and staged analog publication must
   render bit-exactly for the same event sequence.
8. CC 7 becomes a conservative high-cost event because one dirty-Part
   publication visits the fixed eight-slot pool. The analog transaction stays
   at 40 total and 16 high-cost events per callback.

This does not create the future `Performance` mixer or a top-level persisted
Part fader. CC 7 is still stored in the selected typed Machine payload, then
published as the common gain target for that Part's active and pending voices.

## Implementation

`PreparedVoiceStart` now carries the clamped user level. Each concrete prepare
call receives a copy whose `level` is `1.0`, keeping Machine calibration inside
the concrete prepared output while moving only user gain to the shared seam.
Standalone concrete Structure APIs therefore keep their existing behavior.

`VoiceSlot` owns current level, target level, the prepared coefficient, and a
moving flag. Stable block rendering multiplies the selected concrete output by
the settled level directly. A moving level uses the already bounded scalar
path until convergence. Replacement gain remains a separate exact-zero
smoothstep; the two controls are composed rather than merged.

`Engine::StageControlChange` marks CC 7 dirty for every selected Structure.
`PublishPartParameterTargets` resolves the selected payload's final level once
per dirty Part and visits all eight slots. A matching current voice receives a
new target; a matching pending source receives the new value in its immutable
start snapshot. Phasine CC 16 publication remains unchanged and can share the
same final dirty-Part transaction.

## Host functional evidence

Release `make test` passed **13/13**. Debug ASan/UBSan passed **13/13** with
`ASAN_OPTIONS=detect_leaks=0`.

New direct regressions establish:

- exact fresh concrete/seam parity after applying the captured common level;
- rejection of a non-finite prepared level;
- exact silence at level zero without deactivating physical Glassine state;
- the declared per-sample five-millisecond trajectory against an independent
  coefficient recurrence;
- zero-to-audible recovery while the physical voice remains active;
- no effect from another Part's level;
- pending-recipient level changes leave the donor fade bit-identical;
- donor Part level cannot leak into a committed cross-Part recipient;
- scalar and stable/moving block paths remain bit-exact for all four Machines;
- all four Machines recover audibly and finitely from a zero-level start;
- immediate and staged CC 7 paths leave identical Programs and audio; and
- CC 7 is included in the platform's high-cost controller union.

`build/host/control_trajectory_probe --self-test` now renders both the existing
eight-voice Phasine CC 16 fixture and a mixed-catalog eight-voice CC 7 fixture.
Two in-process renders of each were bit-identical, finite, active through the
fixture, and within the existing output bound.

## Static output control

Moving the user multiply outside the concrete Structures changes some binary32
operation ordering. It is therefore not bit-identical to the entry source even
when CC 7 does not move. The fixed held-eight level control was run on an
isolated `03d658f` checkout and on the candidate:

| Machine | Entry peak | Candidate peak | Entry RMS | Candidate RMS |
| --- | ---: | ---: | ---: | ---: |
| Modaline | 0.410308033 | 0.410308033 | 0.016502017 | 0.016502017 |
| Stringline | 0.119677313 | 0.119677328 | 0.001759364 | 0.001759364 |
| Phasine | 0.361600786 | 0.361600846 | 0.011898941 | 0.011898942 |
| Glassine | 0.109477267 | 0.109477267 | 0.031041328 | 0.031041326 |

Both retained `11.475721359 dB` peak spread, zero limiter crossings, zero
non-finite samples, correct eight-voice identity, and final zero. The largest
printed peak delta was `0.000000060`. The five-second mixed render likewise
reported the same `0.346446` diagnostic peak and lifecycle counters; its WAV
hash changed, as expected from binary32 rounding order.

## Host cost controls

The exact entry source and candidate each ran three complete outer passes of
`render_benchmark`. Values below are the median of the three reported medians,
in ns/frame:

| Fixture | Entry | Candidate | Change |
| --- | ---: | ---: | ---: |
| Modaline, 8 stable | 80.486 | 65.603 | -18.49% |
| Phasine, 8 stable | 35.848 | 35.966 | +0.33% |
| Stringline, 8 stable | 20.192 | 20.310 | +0.58% |
| Glassine, 8 stable | 124.166 | 122.197 | -1.59% |
| Mixed catalog, 8 stable | 62.893 | 62.552 | -0.54% |
| Phasine, 8 with CC 16 moving | 35.763 | 36.059 | +0.83% |
| Glassine, 8 with CC 7 moving | not present | 123.523 | +1.09% vs candidate stable |

Host timing is screening evidence, not a Seed3 deadline measurement. The new
worst moving row remained close to the candidate's already-most-expensive
stable Structure. The checksum was stable across all candidate runs at
`92.427352905`.

The callback-boundary benchmark added four staged CC 7 events across four
Parts with eight held Glassine voices. Across three runs, the median reported
p50 was `48.828 ns` per engine for event application/publication and
`6111.656 ns` for the following 48-frame render. Every fixture applied four
events, classified all four high-cost, retained eight active voices, and
produced a finite checksum. This establishes bounded host causality only;
`CC 100`, `CC 103`, and `CC 106` remain the hardware gates for any later image.

## Embedded and render-path review

Both firmware surfaces built successfully:

- `make firmware`: passed, direct-flash image uses `123124 / 131072` bytes;
- `make firmware-analog`: passed; BOOT_SRAM placement verification passed.

The candidate analog artifacts are:

- BIN `03f1620d1f7e070962260843afeb5c599dcf0176d7822a1ac3bb300fa59b4a92`,
  138,732 bytes;
- ELF `263b465731f85f062fd37ef4079b75d61205f47c1c7aad4412accd67b288f58d`;
- normalized map
  `8f70fa48e2ff24d50f7b9a93d8aa1b2d18c8d430102b47f0b9b2ae51e5055ae7`;
- `.text` 117,216 bytes, `.data` 20,828 bytes, ordinary `.bss` 46,756
  bytes including the unchanged 32,768-byte Stringline pool, and the separate
  16,384-byte SRAM1 codec-DMA region; and
- verified entry point `0x240109b5`, with vectors and code in SRAM and no
  application load segment in internal flash.

The installed entry BIN is 140,284 bytes. The candidate is 1,552 bytes smaller:
`.text` fell by 1,680 bytes while initialized data grew by 128 bytes. The 128
bytes correspond to eight slots growing from 1,248 to 1,264 bytes; the
eight-slot total remains 10,112 bytes against its 16,384-byte ceiling.
`PreparedVoiceStart` grew from 484 to 488 bytes. Ordinary BSS did not grow.

Source and resolved-image review found no heap, lock, I/O, logging, unbounded
loop, division, or new runtime transcendental in the level render path. The
only new exponential computes one coefficient during `VoiceSlot::Init`.
Steady rendering adds two bounded multiplies per active slot/frame; motion adds
one bounded first-order update and comparison before the same multiplies. All
four concrete Structure loops, slot order, output stage, physical termination,
and 48-sample replacement boundary remain unchanged.

## Gate disposition

| Gate | Result |
| --- | --- |
| Raw/prepared/physical ownership retained | Passed |
| One smoother per physical slot | Passed |
| Active and pending Part ownership | Passed |
| Zero-level physical continuity and recovery | Passed |
| Five-millisecond bounded trajectory | Passed |
| Immediate/staged parity | Passed |
| Scalar/block bit determinism | Passed |
| Finite and bounded output | Passed |
| Existing level/limiter control retained | Passed |
| Release and ASan/UBSan suites | Passed, 13/13 each |
| USB/direct and analog/BOOT_SRAM builds | Passed |
| Placement and fixed-storage ceilings | Passed |
| Host render/callback cost screen | Passed |
| Seed 1 hardware load, audio, and listening | **Not run** |

## Disposition

The common live CC 7 implementation is accepted into source at `85ad117` as a
host/static product capability. It is not an accepted hardware image and does
not supersede Seed 1's installed `8c20191d…e82c8` bundle. No flash proposal is
opened merely to install this one control; it can travel with a later named
musical checkpoint after more synthesis work accumulates.

That later
[accumulated musical checkpoint](2026-08-02-accumulated-musical-checkpoint.md)
installed exact descendant source `e34ebe0` containing this unchanged CC 7
facility. Its focused audition, eight-voice moving load, exact-capture listener
gate, cleanup, and final attestation passed. This supplies the intentionally
deferred hardware evidence without changing this slice's host/static result.

The next musical slice should open a common per-voice output-filter design as
its own contract and experiment: define its audible role, controller range,
state ownership, coherent coefficient smoothing, bypass identity, numerical
corners, and eight-voice cost before implementation. A generic ADSR is not the
next step: forcing sustained-envelope behavior onto Modaline and Stringline
would contradict their physical ring-out lifecycles and Variasynth's
excitation-and-decay product thesis. Live pan, typed modulation, and the first
shared effect remain separate later slices.
