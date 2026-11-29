# Phasine additive resonant accent — 2026-08-03

**Status:** closed negative host/static Structure experiment. Candidate
`e5a483d` passed every applicable objective acceptance gate and failed the
required shared-gain listener comparison. Forward restoration `4d26ef8`
returns synthesis and experiment-tool source exactly to the accepted
pre-candidate tree. No firmware was installed and no hardware was contacted.

## Question

Does replacing Phasine's static resonance replacement-crossfade with one
bounded additive resonant accent preserve the phase-warp identity while making
CC 19 read as a coherent increase in metallic character across successive
strikes, without breaking exact default output, eight-voice level, fixed state,
or the common real-time budget?

This is not another smoothing experiment. CC 19 remains next-strike throughout
this slice. A later live-control question is allowed only if the static signal
law first passes its own objective and listener gates.

## Entry state and boundary

- Repository entry: clean `main` at `8664469`, synchronized with
  `origin/main`.
- Current product behavior: source `60d0581`, which restores the accepted
  `1cd4f53` synthesis law and next-strike CC 19.
- The rejected live-replacement history and both exact listener reports are in
  [Phasine live resonance amount](2026-08-03-phasine-live-resonance.md).
- Release and combined ASan/UBSan suites pass 17/17.
- Frozen default and existing control-trajectory WAV SHA-256 values are
  `aa680a6ec1e0fb5ba7161d9aadd8b1401f7d86cd9750d06d9ca444cac0e48026`
  and
  `dadfb522ecf368066f9d8633bfd618b87b902eaaf69d8bc144a97065d7a4a`.
- The accepted-placement builds are a 138,212-byte USB BIN with SHA-256
  `35ff2d7f714d929edaa0f54e8d620cd7a701304cf82a5914969c62809ffbfbca`
  and a 151,924-byte analog BIN with SHA-256
  `3adc27d32080428bfcdfc2d252fc27910658325c39c908977199ff6f0332d00d`.
- Direct compatibility overflows by 5,924 bytes, the existing non-gating D-036
  result.
- `PreparedPhasineVoice`, `Program`, `PreparedVoiceStart`, host/Arm
  `VoiceSlot`, `Engine`, and `EngineStorage` are 56, 176, 496, 1,400/1,384,
  20,360, and 36,864 bytes.
- Seed 1 retains installed source `e34ebe0`, bundle/BIN
  `1261faa5b3007e7caed97b8fc08787f11b0963603b69e8a1628bcda836196222`,
  and CRC `0x95acd9c7`. Seed 2 retains its standalone alpha. These are handoff
  facts, not a fresh inventory.

The experiment may add one focused host probe and tests, and may change only
Phasine's prepared static resonance gain and final signal combination. It does
not add or change a controller, live publication, smoother, oscillator,
envelope, phase law, resonance ratio, window, Program field, voice field,
common Block, effect, generic modulation route, persistence format, allocator,
Seed role, or hardware topology.

Neither connected Seed may be inventoried, reset, sent MIDI, captured, placed
in DFU, written, or otherwise contacted in this slice.

## Evidence that selects the new question

The rejected law was:

```text
signal = lerp(phase_warp, resonant_burst, resonance_amount)
```

At maximum it removes the entire phase-warp source. In the exact eight-voice
control, RMS fell from `0.067867673` to `0.030117111` (`-7.056993 dB`) and peak
fell `4.004636 dB`. Extending the live 10–90% trajectory from about 11 ms to
about 88 ms made the transition only slightly smoother; the listener still
heard a binary source change on two playbacks.

**Inference:** smoothing time is now a weak explanation. The stronger thesis
is that the crossfade changes identity and level because it subtracts the core
while introducing a quieter, spectrally distinct source.

## Musical thesis

Phasine Resonance should be an accent laid onto the existing phase-distortion
strike. At zero, Phasine is unchanged. Higher values should retain the same
pitch, phase-warp body, spectral decay, amplitude lifecycle, and apparent
source while adding an increasingly metallic synchronized edge to each new
strike.

A conventional resonant filter would add poles, mutable state, and another
spectral-envelope meaning while changing the established phase-warp identity.
A second free-running oscillator would add beating and phase ownership. The
existing once-per-cycle hard-synchronized burst already supplies the intended
accent with fixed phase, fixed cost, and no feedback. Linear superposition is
therefore the smallest mechanism that tests the thesis.

## Frozen candidate law

For the existing phase-warp sample `core`, existing windowed synchronized
sample `burst`, and normalized next-strike CC 19 amount `a`:

```text
a           = clamp(resonance_amount, 0, 1)
accent_gain = 0.5 * a
signal      = core + accent_gain * burst
```

Both `core` and `burst` are individually bounded to `[-1, 1]`, so the raw
candidate is bounded to `[-1.5, 1.5]`. The existing maximum
`output_gain = 0.5 * level * velocity` therefore bounds one physical voice to
`[-0.75, 0.75]` before common level, pan, filtering, mixing, and the output
limiter. That analytic bound does not substitute for the required eight-voice
measurement.

The maximum `0.5` accent is frozen for the first candidate. It preserves the
core at exact unity and limits theoretical peak growth to 50%. Do not add
equal-power, peak, RMS, catalogue, or controller-dependent normalization: any
such normalization would attenuate the core as resonance rises and partly
reintroduce the failure being tested. If half-scale is inaudible, too loud, or
still categorical, reject or separately redeclare the gain rather than moving
it after listening.

When `resonance_increment == 0` because the requested partial is at or above
Nyquist, effective `accent_gain` is exact zero and the render branch is off.
The result must be sample-identical to resonance zero. No folded partial,
clamped substitute frequency, silent replacement, or attenuation is allowed.

## Control and lifecycle contract

| Item | Contract |
| --- | --- |
| Player name | Phasine Resonance |
| MIDI | existing provisional CC 19, linear `value / 127` |
| Physical depth | `0.5 * value / 127` additive burst gain |
| Default | CC 19 = 0; exact current Phasine output |
| Timing | next-strike only; no sounding or pending voice publication |
| Resonance ratio | existing CC 20, next-strike only |
| Note-on | captures one immutable prepared accent gain |
| Note-off / panic | unchanged Phasine amplitude-envelope lifecycle |
| Replacement | immutable value travels in the prepared pending start |
| Other Machines | all existing CC 19 meanings and policies remain exact |

The control is allowed to make separate strikes different. It is not required
to morph a held note, and this experiment must not use held-note automation to
claim a static-law failure or pass.

## Representation and real-time contract

- Rename prepared `resonance_mix` to `resonance_gain`; do not add a field.
- Prepare `0.5f * clamp(resonance)` once at note start.
- Set the existing prepared `resonant` branch flag only when gain is nonzero
  and the resonant increment is available.
- Replace the final convex interpolation with one multiply-add. Keep the
  existing hard synchronization, phase wrap, squared window, sine lookup, and
  envelope multiplication unchanged.
- Do not add a division, transcendental, dynamic branch bound, allocation,
  I/O, lock, logging, or live target to the render path.
- Preserve every fixed representation size named in the entry state.

The active resonant path is no more complex than entry: the entry interpolation
already multiplies the difference by a prepared scalar and adds it to the core.
The candidate multiplies the burst by a prepared scalar and adds it to the
core. Cost still requires measurement rather than source-count acceptance.

## Independent reference and functional fixtures

Add one focused host probe whose scalar reference evaluates the formula in
double precision and casts only at the declared binary32 boundary. The
optimized helper must agree within `2e-7` over at least one million deterministic
triples spanning `core`, `burst`, and `a` in their full domains. Check exact
binary32 identity when `a == 0` or the partial is unavailable, the analytic
`1.5` bound, finite results, monotonic prepared gain, and deterministic reset.

Preparation must sweep all MIDI notes 0–127 at resonance ratios 1, 3, 5.5, and
12. Rendering must cover notes 36, 48, 60, 72, 84, and 96; CC 19 values 0, 32,
64, 96, and 127; velocities 32, 80, and 127; and one and eight voices. Every
row records selected/active/final-zero state, peak, RMS, integrated energy,
maximum first difference, non-finite samples, samples at or above the `0.92`
limiter threshold, and a deterministic sample hash.

The default-ratio musical fixture uses G4, B-flat4, and D5 at velocity 110,
centre pan, default Phasine level and envelope, exact common-filter bypass, and
48 kHz. It plays CC 19 values `0, 32, 64, 96, 127, 96, 64, 32, 0` as separate
short chordal strikes with identical timing and cleanup.

## Predeclared objective gates

1. Default CC 19 output and the existing control-trajectory render remain
   byte-identical to entry.
2. The scalar law passes the reference tolerance, finite, exact-zero, and
   analytic-bound checks.
3. Every unavailable-partial row is sample-identical to its CC 19 zero control.
4. Every surface row is deterministic, finite, starts the requested voice
   count, returns to exact zero, contains no sample at or above `0.92`, and
   reports no limiter engagement.
5. In the default-ratio musical fixture, maximum-resonance peak and RMS each
   stay within `+3 dB` of resonance zero, and RMS may not fall more than `1 dB`.
   Maximum first difference must rise at least 5%, establishing an audible
   spectral change rather than a nominal control.
6. At eight voices, compare default, maximum accent, and the full musical
   sweep against entry in seven adjacent alternating Release pairs. Every
   candidate/entry median ratio must be at most `1.03`.
7. CC 19 remains outside live publication and the conservative high-cost event
   union. The existing next-strike callback fixture must remain within `1.03`
   of entry.
8. All named fixed layouts remain exact; Release and combined ASan/UBSan suites
   pass.
9. USB and analog feature-capacity images build reproducibly and pass
   `BOOT_SRAM` placement and resolved-path inspection. Direct compatibility is
   recorded but remains non-gating under D-036.

Any failure stops before listener acceptance unless it reveals only a probe
defect and the corrected fixture is recorded explicitly.

## Listener comparison

Only after all preceding host gates pass, render the exact musical fixture from
both entry replacement law and candidate additive law. Preserve Float32 source
artifacts. Apply one shared post-render gain derived from the largest peak
across both complete renders; do not normalize the two variants independently.
Randomize the labels when practical and play the files unchanged through the
Mac's default `828` output with Bitwig inactive.

The question is narrow: does the candidate sound like the same Phasine strike
gaining and shedding a metallic accent across the sequence, rather than
switching between two sources or collapsing in level, with no click, harsh
overload, pitch motion, envelope change, or inaudibly weak control?

Pass requires affirmative coherence for the candidate, not merely preference
over the rejected entry comparison. A categorical, level-driven, inaudible, or
objectionably loud result rejects or revises the static law. A pass accepts
only host/static next-strike behavior; making CC 19 live remains a separate
experiment.

## Provenance declaration

No external paper, code, table, waveform, preset, product manual, panel,
parameter range, asset, or competitor implementation was consulted for this
candidate. Linear superposition, the half-scale bound, and the binary32 test
law are independently stated from elementary algebra over the two signals
already present in Phasine. The existing bounded functional lineage to
mid-1980s Casio phase-distortion instruments remains acknowledged; no Casio
expression or implementation is imported, and the additive accent is not a
compatibility or emulation claim.

**Disposition before code:** independent derivation recorded for bounded
implementation evaluation. This is not product acceptance or legal clearance.

## Sequence and rollback

1. Commit this declaration and the matching provenance entry before source.
2. Implement the formula and focused probe without live state or layout growth.
3. Run reference, identity, alias, surface, level, and paired-cost gates.
4. If they pass, run Release, sanitizer, firmware, placement, and resolved-path
   gates.
5. If they pass, render and replay the shared-gain listener comparison.
6. Accept host/static source only after the listener gate; otherwise restore
   exact `60d0581` synthesis behavior in a forward commit and preserve the
   negative evidence.

No hardware checkpoint is authorized by this record.

## Implementation and objective evidence

Candidate `e5a483d` implemented exactly the frozen law. It renamed the existing
prepared mix scalar without growing `PreparedPhasineVoice`, disabled the branch
when the requested partial was unavailable, and replaced the convex
interpolation with one inlined multiply-add. It added only the declared
reference/surface probe, static listener renderer, and isolated benchmark
modes. CC 19 remained next-strike state and never entered live publication or
the high-cost control union.

The focused self-test passed one million deterministic scalar cases with zero
reported error against the double reference. Its largest randomized raw output
was `1.479455948`, inside the analytic `[-1.5, 1.5]` bound. Preparation passed
512 note/ratio cases: 453 available partials and 59 exact unavailable cases.
All 128 prepared gains were exact and monotonic. The unavailable-partial
candidate and resonance-zero control were bit-identical at hash
`0x13faf4f50db03321`.

The deterministic surface contains 720 rows spanning the declared notes,
ratios, CC values, velocities, and one/eight-voice cases. Every row selected
and started the requested voices, remained finite, avoided the limiter, and
returned to exact zero. Maximum peak was `0.4987863898`. In the G4/B-flat4/D5
musical fixture, maximum resonance against zero changed peak by
`+0.8462472373 dB`, RMS by `+0.7279005 dB`, and maximum first difference by a
factor of `1.211045617`; those values pass the frozen objective level and
brightness clauses.

Default and existing control-trajectory renders remained byte-identical to
entry, at SHA-256
`aa680a6ec1e0fb5ba7161d9aadd8b1401f7d86cd9750d06d9ca444cac0e48026`
and
`dadfb522ecf368066f9d8633bfd618b87b902c92eaaf69d8bc144a97065d7a4a`.
Release and combined ASan/UBSan suites passed 18/18.

Seven adjacent, order-balanced comparisons produced these final median ratios:

| Gate | Candidate / entry | Limit | Result |
| --- | ---: | ---: | --- |
| zero-resonance eight-Phasine render | `1.003595115245` | `1.03` | passed |
| maximum-resonance eight-Phasine render | `0.973984391650` | `1.03` | passed |
| CC 19 plus eight-start callback event service | `1.006939745709` | `1.03` | passed |
| same callback render boundary | `0.979541448207` | `1.03` | passed |

All fixed layouts remained exact. The candidate feature-capacity images passed
their QSPI-stored, SRAM-executed placement checks:

| Backend | Bytes | BIN SHA-256 | ELF SHA-256 | Normalized map SHA-256 | Padded CRC-32 |
| --- | ---: | --- | --- | --- | --- |
| USB `BOOT_SRAM` | 138,300 | `3dda1b72869ee3c554672765f58c1cb7548ccdc69075c28a8efc06908d812345` | `584b005f89dc5671870166f142b17751929d9658424cdbc7b86437c37391b6a0` | `b5c4a6aba527949ab9570bbcf7ad83db5e75315a013ddef82fb0544a500478bc` | `0x857f316c` |
| analog `BOOT_SRAM` | 152,012 | `5952693c44f8c232e3cd861ad432e66e7833f4d8c83b4669a6294286c49a93c7` | `db6063f86ffeab6991af6d25afff4adbacef1c8cece5f0f68bda4ff7d51b189e` | `75668593b08af609d7cd8fa8f80e0870a74a9bfc43b96da36a7b42f817ae0934` | `0xc35c1761` |

The direct compatibility image used 137,084 of 131,072 bytes and failed by
6,012 bytes, 88 bytes more than entry and non-gating under D-036. Resolved Arm
inspection placed analog `AudioCallback` at `0x2400897c`, size `0x32b8`; its
calls remained the existing `memset`, `Engine::RefreshDiagnostics`, bounded
event application, `VoiceSlot::StartFresh`, and Glassine pressure publication
sites. The additive operation was inlined and introduced no new call,
division, transcendental, allocation, I/O, lock, logging, state trajectory, or
unbounded work.

## Listener comparison

The entry and candidate fixtures each contain 460,800 Float32 stereo frames at
48 kHz. Their raw peaks were `0.162714` and `0.179365`. One shared post-render
gain of `3.6` produced delivered peaks of `0.585771` and `0.645713`; neither
file was normalized independently. The fixed order was disclosed as entry
first and additive candidate second. The pair was played unchanged, then
replayed unchanged at the listener's request.

The labels were not randomized, which is a documented deviation from the
preferred comparison procedure. It cannot create an affirmative pass, and the
declared gate required the candidate itself to read coherently rather than
merely win a preference test. On the exact replay, the listener reported:

> “no, the first sequence was dynamic. the second was static, all sounded the
> same”

**Observed:** the accepted entry law produced clearly distinguishable movement
across successive strikes. The additive candidate did not produce a
perceptually useful progression across its nine CC 19 values, despite passing
the numerical brightness proxy.

**Inference:** the half-scale synchronized burst is either masked by the
unchanged phase-warp core or varies too weakly in this musical context. The
objective maximum-first-difference ratio is not an adequate proxy for control
graduation. The evidence does not select a larger gain, nonlinear mapping, new
burst, or normalization law; each would be a new sound-design hypothesis.

**Unresolved:** whether any additive accent can supply a useful Phasine
resonance progression. This run resolves only the frozen half-scale linear law;
it does not select a successor or justify another immediate resonance slice.

**Decision:** reject the additive candidate. Retain the existing replacement
law for static next-strike CC 19, where the listener explicitly heard it as
dynamic. Continue to reject that same replacement law as a live held-note
crossfade under the separate live-resonance record. Static usefulness and live
transition quality are distinct dispositions.

## Restoration

Forward commit `4d26ef8` removes the candidate implementation, probe, listener
renderer, and benchmark modes. The complete production/CMake/test/tool tree is
exact against the accepted pre-candidate parent. A fresh Release suite passes
17/17. Rebuilt feature-capacity images exactly restore the entry identities:

| Backend | Bytes | BIN SHA-256 | ELF SHA-256 | Normalized map SHA-256 | Padded CRC-32 |
| --- | ---: | --- | --- | --- | --- |
| USB `BOOT_SRAM` | 138,212 | `35ff2d7f714d929edaa0f54e8d620cd7a701304cf82a5914969c62809ffbfbca` | `2ad564d0a24f81b11bde037c857d482f29e86b66229432afaa086e4a4334dbff` | `23a08f3389c41a1669e5969cf40a97735aef19221eb685516a7f371b91bafdb2` | `0x2b821f03` |
| analog `BOOT_SRAM` | 151,924 | `3adc27d32080428bfcdfc2d252fc27910658325c39c908977199ff6f0332d00d` | `a676e61239e92e9609343a3256ecc9a0b0d432673c7ce92b5dcc7ef3ff33304d` | `85a9c36a94512e1e6fe7c6f024e7e722347ed435e1abde56796a63c1cf6280bb` | `0xeeb0e94c` |

Direct compatibility is again exactly 136,996 bytes with its prior non-gating
5,924-byte overflow. Neither Seed was enumerated, reset, sent MIDI, captured,
placed in DFU, written, or otherwise contacted.

## Evidence artifacts

| Artifact | SHA-256 |
| --- | --- |
| `artifacts/phasine-additive-accent-surface-20260803.csv` | `ae8a01455ec4b532c01615930ba7149ad6d1fa7f649293e67f9cc08f16e61419` |
| `artifacts/phasine-additive-accent-default-20260803.wav` | `aa680a6ec1e0fb5ba7161d9aadd8b1401f7d86cd9750d06d9ca444cac0e48026` |
| `artifacts/phasine-additive-accent-control-trajectory-20260803.wav` | `dadfb522ecf368066f9d8633bfd618b87b902c92eaaf69d8bc144a97065d7a4a` |
| `artifacts/phasine-additive-accent-render-pairs-20260803.txt` | `d936cf6667eaabb616dd96ae0796d696f0d1a1547f8b236277f02c185acb1899` |
| `artifacts/phasine-additive-accent-callback-pairs-20260803.txt` | `edde1cd92eb9ff3c77ca0a9d6534567f66fc4fd9a90158725fea1d99eb3df84b` |
| `artifacts/phasine-resonance-listener-entry-20260803.wav` | `4db19dcc868fe1e7edfd8abec6e544898836c200775e742302b5949b89fc7ccc` |
| `artifacts/phasine-resonance-listener-additive-20260803.wav` | `efeed9753ac828f3673dfe8690b7ee49a711c005c5de59a9689496b852246575` |
| `artifacts/phasine-resonance-listener-entry-shared-20260803.wav` | `ecd44fbbd66114086f998d82add6fdba4a86e673973b922fa2d8f7fabfb5cbc6` |
| `artifacts/phasine-resonance-listener-additive-shared-20260803.wav` | `17e87507eab703a14d1f61483addbf765e04937cbe8ce9e608e7d20081e2dbd1` |
| `/tmp/variasynth-phasine-additive-audio-callback-20260803.txt` | `3efb5c334f46c14ff16d0770b31f99f2306ecacecd0dcf162c212eebb6f040f7` |

Generated artifacts remain ignored. The temporary path identifies exact local
evidence and is not a committed dependency.

## Gate table

| Gate | Final disposition |
| --- | --- |
| provenance and pre-source declaration | **Passed for evaluation; rejected-candidate record retained** |
| scalar reference and analytic bound | **Passed** |
| exact default/control identity | **Passed — both WAVs byte-identical** |
| preparation and alias-unavailable behavior | **Passed** |
| one/eight-voice surface and level | **Passed objectively — 720/720 rows** |
| lifecycle, pending ownership, and isolation | **Passed** |
| paired render and callback cost | **Passed** |
| fixed layout, Release, and sanitizers | **Passed — candidate 18/18** |
| firmware, placement, and resolved path | **Passed; direct compatibility recorded non-gating** |
| shared-gain listener comparison | **Failed — candidate sounded static across the sequence** |
| product acceptance | **Rejected; exact accepted behavior restored at `4d26ef8`** |
| hardware | **Outside scope** |
