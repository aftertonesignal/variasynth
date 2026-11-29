# Factory library contrast expansion

**Date:** 2026-08-15
**Status:** host candidate passed; matching schema-2 Seed 1 and corrected VST3
installed; owner preset-workflow retest pending

## Question

Can one independently composed alternate Patch per Machine expand the host
Factory catalog from four to eight Patches, and can those four alternates form
one useful second Performance, without changing firmware defaults, DSP,
parameter ranges, device state, or the existing four Factory Patches?

## Predeclared candidate

The existing Rainplate, Tautwire, Prism Knock, Frostbow, and Factory
Performance are the controls. The independent variable is the following
host-only content:

| Machine | Alternate Patch | Intended contrast |
|---|---|---|
| Modaline | Clay Knock | short, damped, broad-contact body against Rainplate's bright long ring |
| Stringline | Low Loom | soft, dark, low-noise string against Tautwire's hard noisy plectrum |
| Phasine | Arc Bloom | slower, smoother, more resonant synthetic gesture against Prism Knock's sharp bright impact |
| Glassine | Rosin Current | slower, darker, higher-pressure friction against Frostbow's brighter fast bow |

`Counterform` is the complete alternate Performance: the four candidates in
the table assigned to Parts 1--4 with the default MIDI channel map 1--4 and no
new stereo-motion setting.

All names are working Variasynth content names, not trademark-cleared public
product names.

## Fixture and gates

- **Source state:** `main` at `ff425ec16c33` plus the already dirty controller,
  protocol, firmware, documentation, and test worktree recorded by `git
  status --short`. Candidate identity will be completed with source-file
  SHA-256 values after the final values are frozen.
- **Submodules:** libDaisy `9498417add4a4c76bc10737d5e9f43750a4da639`;
  TinyUSB `dae3f9a366bfcddbf9dcf1b48d7500286a849539`.
- **Host:** macOS 26.5.2 build 25F84, arm64; Apple clang 21.0.0.
- **Engine fixture:** Release build, 48 kHz, 48-frame render calls. Each Patch
  is rendered twice as one voice and twice as eight shared voices. Notes,
  velocities, lead time, note-off time, measurement interval, and cleanup
  ceiling are fixed in `tools/factory_program_probe.cpp`.
- **Performance fixture:** both Factory Performances receive the same fixed
  eight-note, two-notes-per-Part fixture. Each Part is also rendered alone in
  the same Performance context.
- **Portable-state fixture:** every Factory Patch and Performance is encoded
  and decoded through `VSL1`, then compared to its exact editor state.
- **Raw result:** final probe output will be preserved under ignored
  `artifacts/factory-library-2026-08-15.log`.

### Objective pass conditions

1. Factory enumeration is exactly eight unique Patches, two per Machine, and
   two unique Performances.
2. Every Factory artifact validates and round-trips through `VSL1` exactly.
3. Existing Factory identifiers and the exact four firmware-default Programs
   remain unchanged.
4. Each render repeats bit-deterministically, remains finite and non-silent,
   peaks below 0.92 without limiter-threshold samples, holds maximum output
   step at or below 0.10, selects the declared Machine, and returns to exact
   zero within the existing cleanup ceiling.
5. All eight rendered Program hashes are pairwise distinct at both one and
   eight voices.
6. Each Performance's isolated Part RMS lies from -18 dB through +12 dB of
   that Performance's median Part RMS. This is a screening bound, not final
   loudness acceptance.
7. Each alternate preserves its declared coarse contrast in parameter space:
   Clay Knock has less than half Rainplate's decay and at least four times its
   contact duration; Low Loom has at least twice Tautwire's decay and at most
   half its hardness and noise; Arc Bloom has at least twice Prism Knock's
   decay, lower distortion, and higher resonance; Rosin Current has at least
   twice Frostbow's decay, lower speed, and higher pressure.
8. The full host and controller regression suites pass and `git diff --check`
   is clean.

### Subjective checkpoint

In a later level-aware host or Seed 1 audition, the owner should be able to
distinguish each alternate from its same-Machine control and should report no
clipping, discontinuity, or obviously unusable level. A preference for one
Patch over another is not a defect. If a pair is not meaningfully distinct,
retune only that alternate and rerun the complete objective gate. If an
objective safety condition fails, reject or reduce the offending candidate
before any device apply.

## Evidence classes

**Observed:** the frozen Release probe passed. All sixteen individual Patch
rows (one and eight voices) and both mixed Performance rows were finite,
non-silent, deterministic, limiter-clean, below 0.92 peak and 0.10 maximum
step, selected the declared Machine, and returned to exact zero. All eight
one-voice hashes and all eight eight-voice hashes were pairwise distinct.

The four alternate Patch rows were:

| Patch | Voices | Peak | RMS | Maximum step | Cleanup frames after measurement | Render hash |
|---|---:|---:|---:|---:|---:|---|
| Clay Knock | 1 | 0.027244924 | 0.000929079 | 0.000740586 | 48 | `0x0d592a835a132609` |
| Clay Knock | 8 | 0.427346379 | 0.021690792 | 0.005234987 | 48 | `0xbe810b02d396721e` |
| Low Loom | 1 | 0.065320075 | 0.005405941 | 0.001917943 | 55,344 | `0x69de2ba36f341caa` |
| Low Loom | 8 | 0.310037971 | 0.014957951 | 0.019710988 | 58,608 | `0x1e623024b4085241` |
| Arc Bloom | 1 | 0.043852624 | 0.003243392 | 0.005383636 | 48 | `0x0e8f8b88bfd5105a` |
| Arc Bloom | 8 | 0.227562636 | 0.010625552 | 0.032849792 | 48 | `0xd4ebb7b03d78ca42` |
| Rosin Current | 1 | 0.034059286 | 0.011675984 | 0.006140882 | 80,832 | `0x1c25c73d7acba5f7` |
| Rosin Current | 8 | 0.189790711 | 0.028995888 | 0.030116806 | 102,048 | `0xe3b0b4a24e8a9697` |

Counterform's fixed eight-note Performance row peaked at `0.224110872`, RMS
`0.024072494`, and maximum step `0.018052055`, with no limiter or non-finite
samples and exact-zero cleanup. Its isolated Part contributions were `+1.22`,
`-1.42`, `-5.33`, and `+6.71` dB relative to the Performance median. The
original Factory Performance retained its prior exact Program hashes and also
passed; its contribution range remained `-8.72` through `+5.71` dB.

The controller catalog test enumerated exactly eight unique Patches, two per
Machine, and two unique Performances; all ten encoded and decoded exactly
through `VSL1`. The explicit parameter-space contrast assertions passed. The
Release host suite passed 23/23, the JUCE controller suite passed 4/4, both
Release bundles built and passed strict ad-hoc signature verification, and
`git diff --check` plus the new-file whitespace scan were clean. The built
VST3 executable SHA-256 is
`bcc2b15ebe01a745d5339510adb5f4eac23abcaeeeef566cabd1164e6ab143ad`;
the Standalone executable SHA-256 is
`9f5cf6f141af53aa0e178749f1c3c3acb17728e632dfa96ff5c3c33e6ac7a09b`.

Candidate source identities are:

| File | SHA-256 |
|---|---|
| `controller/src/factory_library_content.hpp` | `81060ddbe45e8defd7b528c415836fa1363dbddaca510ef7c815ad86b8159773` |
| `controller/src/patch_library.cpp` | `86134e3de29490980e69bd4359a9b10207d4a28274568f0c9d8f16f00ab64838` |
| `controller/tests/patch_library_tests.cpp` | `0e0d758279a788c123c98cca15021c9e9e94bbadfd46aa6444312047e3460fc5` |
| `tools/factory_program_probe.cpp` | `3d61deb7adf0e91944dbc8e798ebcf492b97b28dce65dbbebfead888ac666601` |
| ignored raw log | `fd27b63a59b50d296096390a07ff4ef520604527044828c25ae18df82600153d` |

**Inference:** the alternate content is safe and sufficiently explicit in
parameter and deterministic-render space to enter owner listening. The host
gate does not establish listener-visible variety or Bitwig usability.

**Unresolved:** subjective differentiation, live Seed 1 state application,
Bitwig discovery/routing, and an audible four-Part session.

**Decision:** accept all four alternates and Counterform as host Factory
candidates. Bitwig was found running during the read-only hardware inventory,
so no state transaction, note, panic, reset, DFU action, or flash write was
sent. The VST3 is built but is not installed in either standard macOS VST3
directory. Host acceptance does not modify or identify the device image and
does not constitute audible, hardware, public naming, or preset-distribution
clearance.

## Final gate disposition

| Gate | Result |
|---|---|
| Factory enumeration and uniqueness | Passed |
| Exact `VSL1` round trip | Passed |
| Existing defaults unchanged | Passed |
| One- and eight-voice render safety | Passed |
| Determinism and distinct render hashes | Passed |
| Performance contribution bounds | Passed |
| Declared parameter-space contrast | Passed |
| Full host/controller regression | Passed |
| Exact VST3 installation and signature/hash verification | Passed |
| Matching device/controller Performance schema | Passed in the follow-on installation record |
| Owner listening comparison | Not run |
| Seed 1 apply and Bitwig session | Stopped after controller Patch loading discarded a pending MIDI assignment; host correction passed |

### Quiet-bus entry result

Bitwig and the Standalone were absent, no ROM-DFU target was present, and Seed
1 was positively identified in normal analog mode by product, protected serial,
USB location, and one matching CoreMIDI endpoint. The first read-only protocol
discovery entered the controller's fail-closed `Fault` state before returning
Performance authority. No state update, note, panic, reset, DFU action, flash,
or Seed 2 action occurred.

The failure is explained by the already documented version boundary. Seed 1's
accepted image advertises Performance schema 1. Current source advertises and
requires Performance schema 2 for its four persisted MIDI-channel bytes;
device transactions intentionally reject a mismatch rather than silently
migrating on the wire. The handoff's prior instruction to apply Counterform
before installing matching firmware was therefore invalid.

The exact rebuilt VST3 was installed while Bitwig remained closed at
`~/Library/Audio/Plug-Ins/VST3/Variasynth Control Dev.vst3`. Its installed
executable SHA-256 is
`bcc2b15ebe01a745d5339510adb5f4eac23abcaeeeef566cabd1164e6ab143ad`,
identical to the source bundle, and strict signature verification passes.
Bitwig discovery remains Not run.

The next experiment is no longer a simple state apply. After explicit approval
to install firmware, build and identify the current analog `BOOT_SRAM`
schema-2 candidate, pass the guarded boot-managed preflight, program and attest
it, and require matching-schema Standalone Ready before applying Counterform.
Only then rescan Bitwig and audition Parts 1--4. Do not introduce an implicit
schema downgrade merely to accelerate this listening checkpoint.
