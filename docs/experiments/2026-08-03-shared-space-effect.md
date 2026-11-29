# Shared Space effect experiment

**Date declared:** 2026-08-03

**Status:** Rejected on the paired host render-cost gate; candidate reverted

**Entry source:** `2b8945cde96189078ff44ea29690d7e635152b79`

**Submodules:** libDaisy `9498417`; TinyUSB `dae3f9a`

**Hardware:** out of scope until every host, static, placement, and level gate
below passes; neither Seed may be contacted during declaration or initial
implementation

## Question

Can one compact, fixed-role post-mix space make the four-Machine catalog feel
coherent without smearing its excitation identities, obscuring note rhythm,
breaking exact dry output, exceeding the accepted single-Seed budget, or
opening a generic effect rack?

This is the first feedback DSP proposed after the four Parts have been mixed.
It must therefore establish stronger stability, tail, reset, storage, level,
and hardware-cost evidence than the accepted feed-forward Stereo Motion Block.
It is not a Part send, a Structure, an amplitude envelope, or evidence for a
second synthesis Seed.

## Read-only topology audit

The entry engine already supplies four differentiated excitation-and-decay
Machines, common per-voice filtering and pan, one post-mix Stereo Motion Block,
headroom gain, DC blocking, and output limiting. Two restrained time-domain
roles were compared before code:

| Candidate | Musical role | Dependencies and cost | Disposition in this slice |
| --- | --- | --- | --- |
| bounded stereo delay | exposes one or more rhythmic repeats with feedback | a musically complete version needs a declared clock or tempo relationship that Variasynth does not yet own; useful times require external history and sparse repeats can sit on top of rather than bind the four Machines | not selected; a clocked delay remains independently open later |
| compact feedback diffusion | gives every Part one short shared acoustic decay while leaving each dry transient explicit | fixed external history, four reads/writes per frame, one orthogonal feedback mix, first-order damping, and no transport dependency | selected as the only candidate |

The selected role is deliberately **short shared space**, not a general-purpose
reverb. Its one-second maximum is long enough to join a phrase but short enough
to preserve the sequenced, struck centre of D-030. No exposed size, predelay,
modulation, freeze, shimmer, early-reflection editor, Part send, insert slot,
algorithm selector, or routing matrix belongs to this experiment.

## Candidate identity and topology

The provisional player-facing name is **Shared Space** and the internal Block
name is `SharedSpace`. Neither is a product-name clearance.

The candidate is one four-line feedback delay network at exactly 48 kHz. Its
fixed delay lengths are:

```text
M = [1399, 1777, 2069, 2539] samples
  = [29.146, 37.021, 43.104, 52.896] ms at 48 kHz
sum(M) = 7784 samples
```

These are independently selected distinct primes nearest the original musical
targets 29, 37, 43, and 53 ms while making the total float storage 32-byte
aligned. They are not copied from a source, library, plug-in, or commercial
unit. The sum gives `7784 / 48000 = 0.16217` modes/Hz, above the cited
`0.15 * t60` heuristic through the declared one-second ceiling. That heuristic
is only a lower-bound design check; listening and impulse evidence still own
the musical disposition.

For delay outputs `d`, the lossless mixing core is the four-dimensional
Householder reflection

```text
H(d)_i = d_i - 0.5 * sum(d)
```

which is `I - (2/4)11^T`. It requires one sum and four subtracts rather than a
stored 4x4 multiply. Stereo enters through two normalized sign vectors and
leaves through the two remaining normalized Hadamard vectors:

```text
bL = 0.5 * [ 1,  1, -1, -1]
bR = 0.5 * [ 1, -1,  1, -1]
cL = 0.5 * [ 1, -1, -1,  1]
cR = 0.5 * [ 1,  1,  1,  1]
```

The four vectors are mutually orthonormal. Distinct line lengths break the
instantaneous symmetry; feedback then distributes energy among all four lines.
There is no random or time-varying coefficient, so reset renders are exactly
repeatable.

Each line output passes through one normalized first-order low-pass state
before feedback and wet pickup:

```text
filtered_i = (1 - a) * d_i + a * previous_filtered_i
0 <= a <= 0.82
```

The line feedback gains are prepared from the requested 60 dB decay time:

```text
g_i = 10 ^ (-3 * M_i / (t60 * 48000))
0.12 <= t60 <= 1.0 seconds
```

The feedback vector is `H(diag(g) * filtered)`. Every legal `g_i` is strictly
below one. `H` is orthogonal, the one-pole damping state has unit DC gain and
no gain above one, and `diag(g)` has spectral norm `max(g) < 1`; the unforced
feedback path is therefore strictly contractive. Linear interpolation between
two legal gain vectors and two legal damping coefficients remains inside those
bounds. No saturation or limiter is hidden inside the feedback loop.

The wet output is `cL/R dot filtered`. The output uses the same convex law as
Stereo Motion:

```text
output = dry + mix * (wet - dry)
0 <= mix <= 0.35
```

No post-hoc per-file normalization or adaptive gain belongs to the Block. If
the frozen matrix and mix law fail the polyphonic level or listener gates, the
candidate is rejected rather than quietly recalibrated inside this experiment.

## Control and ownership contract

| CC | Parameter | Mapping | Default |
| ---: | --- | --- | --- |
| 85 | Space Mix | linear 0–0.35 wet; zero is exact dry | 0 |
| 86 | Space Decay | exponential 0.12–1.0 s, 60 dB convention | 0.45 s |
| 87 | Space Damping | linear 0–1 mapped to one-pole coefficient 0–0.82 | 0.45 |

CC 85–87 are provisional product controls. The MIDI Association's public
MIDI 1.0 controller table lists all three as undefined; Variasynth does not
claim or create a general MIDI meaning for them.

This is one global master state. Messages on Parts/channels 1–4 all address the
same target and the last event in the existing total order wins, matching CC
28–30. There are no Part sends after the Parts have already been mixed.

All three target values form one immutable prepared configuration. Decay's
four powers and every other expensive derivation occur during bounded event
publication, never inside `Engine::Render`. A 960-frame exact-duration
trajectory moves mix, four feedback gains, and damping with one shared progress
value and snaps exactly to the target after 20 ms. Retargeting begins from the
current physical configuration. Because publication prepares the complete
configuration, CC 85–87 belong to the conservative high-cost event union.

## Exact dry, tail, and reset contract

The stable default is exact dry:

- the Block leaves every input bit unchanged;
- it performs no delay read, write, damping, feedback, or clear;
- it does not advance a hidden wet state; and
- the existing Stereo Motion/headroom composition remains byte-identical.

Engaging from stable dry begins from an all-zero network and ramps mix from
zero over exactly 960 frames. The dry input is written immediately, but wet
output cannot appear before the shortest physical delay. There is no copied
history and no artificial predelay.

With nonzero mix, the global tail continues after voices terminate or receive
CC 123. It owns no voice, Part, note, gate, allocator slot, or active-voice
diagnostic. `AllNotesOff` does not erase it. With zero input and the longest
legal decay, denormal flushing must make the tail exactly zero within eight
seconds.

Targeting mix zero ramps the audible wet contribution to exact zero over 960
frames. The Block then stops feedback and clears eight history floats per
rendered frame. Its 7,784 floats are therefore cleared in exactly 973 frames,
after which it enters stable no-access dry. Output is already exact dry during
that silent clear. A nonzero retarget received while clearing is retained but
does not reuse stale history; engagement waits for the same bounded clear and
then starts from zero. The maximum zero-target-to-stable-dry boundary is 1,933
frames, or 40.3 ms at 48 kHz.

Initialization and an explicit Block reset clear the complete history,
indices, filters, trajectory, and tail outside audio rendering. No bulk clear,
heap operation, or variable-termination loop occurs in one render frame.

## Storage and render integration

`SharedSpaceDelayStorage` is a separate 32-byte-aligned array of 7,784 floats,
exactly 31,136 bytes. It must not enlarge or relocate the existing 36 KiB
`EngineStorage`, whose Stringline and Stereo Motion histories remain in DTCM.

Embedded firmware places only Shared Space history in `.sdram_bss`. That
section is `NOLOAD`; the USB backend must explicitly initialize the pinned
libDaisy SDRAM peripheral before `Engine::Init`, and the Block must then clear
the region before audio or USB service begins. The analog and standalone
backends use `DaisySeed::Init`, which already performs the pinned SDRAM
initialization in the accepted boot configuration. Host fixtures own ordinary
caller storage with the same type and lifetime. No DSP type may include a
libDaisy header or placement attribute.

The fixed processing order is:

```text
eight shared voices
  -> existing 0.24 headroom ownership / Stereo Motion
  -> Shared Space
  -> existing 5 Hz stereo DC blocker
  -> existing soft limiter
```

`ProcessBlock` receives the unresolved headroom gain exactly as Stereo Motion
does today. If Stereo Motion is active, its output is already scaled and Shared
Space receives unity input gain. If Stereo Motion is dry, active Shared Space
applies 0.24 before storing, mixing, and returning audio. If both Blocks are
stable dry, the existing final multiply remains the sole 0.24 operation. Every
performance frame is still rendered once.

## Frozen gates

### Mathematics and reference

An independent binary64 reference must establish:

1. the four declared lengths are distinct primes, total 7,784, and produce the
   stated first-output boundaries;
2. the Householder transform preserves vector energy within `2e-12` in the
   reference and `2e-6` in binary32 extreme-vector tests;
3. prepared gains match the binary64 formula, remain finite in `(0, 1)`, and
   decrease for shorter requested decay;
4. damping is exact pass-through at zero and finite, stable, and no-gain at
   every legal value;
5. an 8,192-frame production impulse agrees with the independent recurrence
   within `2e-5` maximum absolute sample error;
6. the one-second impulse has no output before sample 1,399, develops nonzero
   stereo energy in every declared late window, and reaches exact zero within
   eight seconds of zero input; and
7. silence, impulses, alternating full-scale finite input, DC, and all control
   corners remain finite and flush denormals without a persistent DC output.

The mode-density heuristic is not a measured pass. A visibly or audibly sparse,
metallic, periodic, or pitched late field fails the listener gate even if the
mathematics is stable.

### State and transition

Focused host tests must prove:

- default and settled-zero output is bit-identical to entry and sentinel delay
  storage is untouched;
- engagement starts from zero, has no early wet sample, and has no output step
  above 0.10;
- all three controls map exactly at CC 0/64/127 and immediate versus staged
  publication yields identical state;
- rapid retargeting remains continuous, bounded, and reaches the exact latest
  target in 960 frames;
- a sounding tail survives note termination and CC 123 without changing voice
  diagnostics;
- zero mix reaches exact dry, clears in the declared 973 frames, and stable dry
  then performs no storage access;
- re-engagement during or after clearing cannot reveal an old tail;
- reset renders are exactly deterministic; and
- invalid, NaN, infinite, wrong-rate, null-storage, and out-of-range
  configurations fail closed.

### Catalog level and listening

Extend a reproducible host probe to render all four reset Programs at one and
eight voices with Shared Space dry, at defaults with mix 0.20, and at the
declared maximum mix/decay corners. Every row must be deterministic, finite,
start the requested slots, preserve voice cleanup, and contain zero samples
over the existing 0.92 limiter threshold. Exact dry must preserve every entry
sample hash. At eight voices the effect may not worsen the accepted catalog
peak/RMS spread by more than 1 dB or create a new Machine-specific level
outlier. Maximum boundary and interior steps remain below 0.10.

Create two matched Float32 stereo listener files from one four-Part rhythmic
catalog passage: exact dry and default Shared Space at mix 0.20. Each starts
from a fresh Engine, uses the same events and render length, and receives one
shared normalization gain derived from the largest sample across both files.
Randomize playback order. The listener question is whether the wet candidate
adds one coherent short environment while Modaline's strike, Stringline's
pluck, Phasine's synthetic transient, Glassine's friction, stereo placement,
and rhythmic gaps remain identifiable. A metallic loop, audible pitch, level
jump, clipping, pumping, stale-tail re-entry, blurred articulation, or merely
inaudible effect rejects it. Preference alone is not sufficient.

### Resource, callback, and placement

Run Release plus separate ASan and UBSan suites. Pair at least seven alternating
entry/candidate host measurements for stable dry, active default Shared Space,
active maximum-decay eight-Glassine, and a mixed four-Part/eight-slot passage.
Stable exact dry must remain within 1.01 of entry median; every active render
and callback median must remain within 1.10. A 40-event CC 85–87 batch and an
eight-note publication batch must obey the existing 40-total/16-high-cost
transaction.

Build reproducible `make firmware-usb-boot-sram`, `make firmware-analog`, and
the non-gating `make firmware-usb-direct` compatibility image. Record BIN,
ELF, normalized-map hashes and padded CRCs. Require:

- `.sdram_bss` is exactly 31,136 bytes and resolves only the Shared Space
  history;
- existing `EngineStorage` remains 36,864 bytes and DTCM retains a declared
  stack margin;
- USB resolved initialization calls SDRAM setup before the first history
  clear, and analog/standalone continue through the pinned `DaisySeed::Init`;
- no allocation, I/O, lock, exception, logging, USB call, division,
  transcendental, indirect call, or unbounded loop is added to the per-sample
  feedback path; and
- all resolved addresses retain QSPI storage and SRAM execution under
  `BOOT_SRAM`.

Host timing cannot represent external-SDRAM latency. Even a fully passing
host/static candidate remains **uninstalled and not hardware-accepted** until
one later named Seed 1 checkpoint verifies SDRAM initialization, exact dry,
all four Machines, CC 103 at or below 70%, analog CC 100 at or below 70%, zero
CC 106, level/limiter telemetry, reset/re-entry, and the declared listener
comparison. No Seed 2 transport or output migration is implied.

## Decision rule and rollback

All frozen clauses are conjunctive. A mathematically stable effect that masks
Machine identity, a good listener result that clips at eight voices, a host-fast
effect that misses the SDRAM hardware deadline, or a correct wet path that
cannot return to exact clean dry is rejected.

Rollback is local: remove `SharedSpace`, its separate storage argument, global
Program/dirty/diagnostic state, CC 85–87 decoding, probe fixtures, and embedded
SDRAM globals. Restore the exact entry render composition. No persisted format,
installed image, bootloader, QSPI payload, board wiring, Part Program, or
Machine source is changed by the host candidate.

## Result

### Candidate and rollback identity

Candidate `5ccb7cf` implemented only the declared four-line topology. Revert
`4c19535` removes it completely. The candidate added `SharedSpace`, caller-
owned 31,136-byte external history, CC 85–87 publication, host and embedded
storage wiring, placement verification, focused tests, a 24-row catalog
surface, and a selected render-cost fixture. It did not change a line length,
matrix, stereo vector, control range, mix law, transition duration, clear rate,
or acceptance threshold.

The final candidate was built with AppleClang 21 in CMake Release mode. `make
test` passed 19/19 and `git diff --check` was clean before the experimental
commit. The exact rejected timing capture remains ignored at
`build/shared-space-final-gate.txt`, 4,816 bytes, SHA-256
`eeaa4a2da80e346e1ab6a06389afc909e070989839deff9ecfa4dbb1854f916b`.
Neither Seed was enumerated, reset, sent MIDI, placed in DFU, written, captured,
or heard.

### Evidence reached before rejection

The focused mathematical and state work passed:

- all four line lengths were distinct primes and totalled 7,784 samples;
- the binary64 Householder energy error printed as `0.000000000`, below the
  `2e-12` gate;
- the maximum binary32 production versus independent binary64 recurrence error
  was `0.000000030`, below `2e-5`;
- exact dry skipped sentinel history and returned every input bit unchanged;
- the first wet output occurred at sample 1,399;
- the 960-frame target trajectory, 973-frame clear, clear-time re-entry, reset,
  deterministic eight-second tail, finite-state, and exact-zero checks passed;
- immediate and staged CC publication, global Part isolation, tail survival
  through all-notes-off, zero-mix cleanup, panic ownership, and Engine reset
  passed; and
- all 24 catalog rows—four Machines at one/eight voices and dry/default/maximum
  settings—were deterministic, finite, limiter-clean, started the requested
  slots, returned voices to zero, and reached stable exact dry. The effect did
  not worsen dry cross-catalog peak or RMS spread by more than 1 dB.

The initial unoptimized recurrence missed the mixed-catalog cost gate near
`1.112`. The implementation then removed a per-sample helper call, retained
denormal clamping at the delay read rather than redundantly at both read and
write, expressed the one-pole as one fused multiply-add, cached the stable
damping complement per block, separated stable processing from transition and
clear handling, and used pairwise Householder and stereo sum/difference
arithmetic. Every change preserved the frozen topology and reran the reference,
tail, and catalog surfaces. No musical parameter was changed to rescue cost.

### Final paired timing

Seven measurements alternated entry and candidate order. Each adjacent pair
used the same 100,000-block, 48-frame, process-CPU-time fixture. Because host
frequency drift was visible across the run, the disposition uses the median of
the seven adjacent candidate/entry ratios rather than dividing two temporally
unpaired medians.

| Fixture | Entry median ns/frame | Candidate median ns/frame | Median adjacent-pair ratio | Limit | Result |
| --- | ---: | ---: | ---: | ---: | --- |
| eight Glassine, exact dry | 126.859 | 125.387 | 0.990886 | 1.01 | pass |
| eight Glassine, default space | 126.859 | 132.294 | 1.050403 | 1.10 | pass |
| eight Glassine, maximum decay | 126.859 | 131.944 | 1.045990 | 1.10 | pass |
| mixed catalog, exact dry | 64.555 | 64.188 | 1.003858 | 1.01 | pass |
| mixed catalog, default space | 64.555 | 70.552 | **1.106126** | 1.10 | **fail** |

The failure is narrow but repeated across the controlled pairs. The cheaper
mixed-Machine baseline exposes the fixed network cost more strongly than eight
Glassine voices. The declaration says every active median must stay within
`1.10`; it does not allow rounding `1.106126` down, substituting a favorable
single run, or relaxing the limit after hearing the effect.

### Gate disposition

| Gate | Disposition |
| --- | --- |
| declared topology and independent mathematics | Pass |
| exact dry, transitions, tail, reset, re-entry, and Engine ownership | Pass |
| one/eight-voice catalog level, limiter, cleanup, and determinism | Pass |
| stable exact-dry host cost | Pass |
| active eight-Glassine host cost | Pass |
| active mixed-catalog host cost | **Fail** |
| randomized listener comparison | Not run after objective failure |
| 40-event callback transaction and active callback ratio | Not run |
| separate ASan and UBSan suites | Not run on the final candidate |
| final reproducible USB/analog firmware and resolved placement | Not run |
| Seed 1 SDRAM and hardware deadline checkpoint | Not run and unauthorized |

### Disposition

**Rejected.** The mathematics, lifecycle, level, and worst-Structure rows are
useful negative evidence, but the candidate misses one conjunctive gate.
Revert `4c19535` restores the exact entry render composition, two-argument
`Engine::Init`, the 36 KiB-only `EngineStorage` boundary, the prior controller
set, and firmware initialization. There is no current `SharedSpace`, CC 85–87
mapping, `.sdram_bss` history, listener file, accepted effect, or hardware
checkpoint.

Do not revive this implementation by weakening the 1.10 limit. A later space
must begin with a fresh declaration and materially different cost/topology
argument. A clocked delay still requires a clock/tempo contract. The next work
returns to the synthesis and direct-modulation surface rather than opening a
generic effect rack or moving effects to Seed 2.
