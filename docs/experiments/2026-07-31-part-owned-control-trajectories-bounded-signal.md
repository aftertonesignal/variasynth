# Part-owned control trajectories, bounded-signal successor — 2026-07-31

## Question

Can PhaseFold share generic control motion at Part scope through a distinct
moving-control render path, while leaving the accepted stable and filter-only
voice path intact, staying inside predeclared raw-signal limits, and bringing
the exact eight-slot automation fixture to at least 30% render and complete-
callback headroom on one 400 MHz Seed3?

This is a new experiment, not a reinterpretation of the rejected
[exact-hash trajectory study](2026-07-31-part-owned-control-trajectories.md).
That study remains failed because its complete DSP-probe hash changed. The
limits below were fixed from an independently committed control instrument and
accepted source before any successor implementation.

## Identity and controls

- Predeclaration parent and host-control source:
  `40800e4f1ca90768bf6e1e347eee57e89c24a954`
- Worktree before this record: clean
- Control-probe source SHA-256:
  `f78c83aad46d85c6710e75f834f28bd64506633a208249416f542003a78a4ea1`
- Release control-probe binary SHA-256:
  `6675a213c899bee14e08bd98fb8b845869d858f97a709d7524e3c58c2ebcb2af`
- Host compiler: Apple clang 21.0.0 (`clang-2100.1.1.101`), arm64
- libDaisy:
  `9498417add4a4c76bc10737d5e9f43750a4da639` (`v8.1.0`)
- TinyUSB:
  `dae3f9a366bfcddbf9dcf1b48d7500286a849539` (`0.21.0`)
- Embedded compiler for any later image: GNU Arm 15.2.1, project-local pinned
  toolchain
- Fixed contract: 48 kHz, 48-frame blocks, four Parts, eight shared slots,
  analog stereo output, 400 MHz
- Device, if the host gates pass: breadboarded Seed3 serial `200364500000`
- Running device control: normal `Variasynth Analog`, read-back-verified image
  `105f3bfc0ab096cc4c57aafda0a0ece206f5fa4a20bbfa3a9ae33e3b5f274318`,
  127,868 bytes
- Last device state: 19 complete zero-voice reports at 2% idle load; deadline,
  overflow, and resynchronization counters zero; inherited `CC 106 = 16` and
  intentionally exercised `CC 107 = 2` unchanged
- Exact standard float-WAV control:
  `6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f`
- Exact DSP-probe control:
  `64d705ea371095eed15f917a8316821d81857e8be397605900b16d34ea09da3d`

`make test` passed with both `engine_tests` and the new probe self-test. Its
captured log is `artifacts/control-trajectory-probe-make-test.txt`, SHA-256
`8467c81f8e88659385311d71a7db80bcf41f430f2bebd83dddbc26b58f9f7b85`.

## Deterministic raw automation control

`control_trajectory_probe` renders 153,600 stereo float frames. It starts the
same two held notes on every Part used by the hardware soak, then applies:

1. 500 stable 48-frame blocks;
2. 20 broad updates separated by 100 blocks, matching the measured 100 ms
   hardware cadence;
3. 40 broad updates separated by five blocks, deliberately resetting the
   10 ms transition before it completes; and
4. 500 final blocks with no new update.

Every update stages CC 17–23 for all four Parts in the same deterministic
triangle sequence as `midi_probe`, then publishes the 28 events once through
the accepted four-bit dirty-Part transaction. The fixture therefore covers
eight-voice shared motion, every generic control, final-target publication,
ordinary completed ramps, and overlapping ramps. Lifecycle edge cases remain
separate exact host tests so a signal artifact does not obscure their state
contracts.

Two separate control renders are byte-identical:

| Artifact | SHA-256 |
| --- | --- |
| `artifacts/control-trajectory-signal-control.wav` | `636e7b223fde15f2a34c5a18132d2b01db3747c3383f0a9b8b399ba838b4aac6` |
| `artifacts/control-trajectory-signal-repeat.wav` | `636e7b223fde15f2a34c5a18132d2b01db3747c3383f0a9b8b399ba838b4aac6` |
| `artifacts/control-trajectory-signal-control.txt` | `0b5aab387651d66bc44f153dac52bbdacd5cc2561b371a527a8a29a82298a702` |
| `artifacts/control-trajectory-signal-reproducibility.txt` | `d649e3aeb50c4895027545832df875fb5603db84db5d3e94eb1b33a9e4039348` |

The independent comparison reports 307,200 equal sample words, zero maximum
and RMS error, and these control metrics:

| Metric | Control |
| --- | ---: |
| Peak | 0.271095871925 |
| Maximum automation-boundary delta | 0.041919134557 |
| Maximum other delta | 0.133622750640 |
| Steps above 0.10, automation/other | 0 / 28 |
| Non-finite samples | 0 |

Reproduction commands are:

```sh
make test
build/host/control_trajectory_probe render artifacts/control-trajectory-signal-candidate.wav
build/host/control_trajectory_probe compare \
  artifacts/control-trajectory-signal-control.wav \
  artifacts/control-trajectory-signal-candidate.wav
```

## Frozen signal limits

The standard five-second float WAV must remain byte-exact. The new automation
artifact may differ because compiler organization is no longer being confused
with the audio contract, but all of these limits are mandatory:

- every sample is finite;
- maximum absolute sample error is at most `0.000002000000`;
- RMS sample error is at most `0.000000200000`;
- peak, maximum automation-boundary delta, and maximum other delta each differ
  from control by at most `0.000002000000`;
- step counts remain exactly `0 / 28`; and
- frame count, event count, channel order, sample rate, and fixture schedule
  remain exact.

The maximum bound is -113.98 dBFS and the RMS bound is -133.98 dBFS. Those
figures define a deliberately small numerical envelope; they are not a claim
that every difference within it has been perceptually validated.

For the complete DSP probe, line structure, integer counts, event identities,
and threshold classifications must remain exact. Any printed floating metric
may differ from its control by at most `0.000002`. A value outside that bound,
a new threshold event, or any non-finite value rejects the candidate. These
limits may not be widened after seeing candidate output.

## Successor architecture

The candidate retains the attached/local lifecycle model specified in the
closed experiment, but changes the render layout that disturbed the controls:

1. `Engine` owns one fixed generic trajectory for each of four Parts and one
   four-bit generic-moving mask. There is no per-value mask.
2. When the mask is zero, `Engine::Render` uses the accepted voice-processing
   loop. The existing `PhaseFoldVoice::Process()` remains the stable and
   filter-only implementation; CC 18 and CC 74 do not activate the generic
   moving path.
3. When the mask is nonzero, a separate fixed-cost path advances at most four
   Part trajectories once for that frame. Attached voices read their Part's
   ten already-advanced generic values. Detached voices use the current local
   path.
4. The moving path ends only after the applicable Part trajectories have
   reached their exact final targets and attached local state has been
   synchronized before the next stable-path sample.
5. Target mapping, pan preparation, the ten generic recurrences, 10 ms reset
   and snap rule, coherent physical filter smoother, pitch, envelope, filter
   memories, oscillator state, replacement gain, and allocator remain
   unchanged.

The stable path may gain only the one frame-level mask decision needed to
choose the two fixed loops. It may not gain per-voice pointer dispatch,
per-value branches, virtual calls, allocation, I/O, locking, graph work, or an
input-dependent loop. The moving loop is bounded by four Parts, eight slots,
and ten generic recurrences per moving Part.

## Lifecycle and event-order contract

The complete table under **Candidate ownership contract** and **Event-order
requirements** in the closed experiment is incorporated unchanged. In
particular:

- a fresh note during Part motion begins locally at the latest target;
- a compatible retarget during motion first copies the exact live trajectory
  into local state;
- an incompatible replacement detaches the old live waveform before fade-out
  and cannot be retargeted by either pending Part;
- a pending start retains the final published target;
- repeated and overlapping updates reset the same fixed 10 ms window;
- note-off and panic cannot regate or resurrect pending state; and
- reattachment occurs only before a sample that would read bit-equal generic
  values.

Immediate and staged controller order, pitch behavior, four-Part continuity,
deterministic allocation, event bounds, diagnostics, and slot count are not
independent variables.

## Host gates and stop order

The three control benchmark passes are:

| Pass | Stable 8 | CC 17 moving | CC 18 moving | SHA-256 |
| --- | ---: | ---: | ---: | --- |
| 1 | 145.513 ns/frame | 164.409 ns/frame | 149.782 ns/frame | `e4d32bf103f22f6ea29f4b1b37477deb99d14fe5cafdffeaedaf4d1ca7eb51f3` |
| 2 | 146.657 ns/frame | 163.725 ns/frame | 150.649 ns/frame | `a7cbdb5d59ce056f966d2ea039e45505858add98220f14463049b140a8b612ec` |
| 3 | 148.630 ns/frame | 164.890 ns/frame | 150.358 ns/frame | `f85fd3f2d4b953781ea686b1737cd61baf122eaa579f3aac09e1219e149fc705` |

The median of those printed medians is 146.657, 164.409, and 150.358
ns/frame respectively. Candidate timing uses the same three-pass statistic.
Stable eight-slot work may be at most 148.123570 ns/frame, moving CC 18 at
most 151.861580 ns/frame, and moving CC 17 at most 159.476730 ns/frame. Thus
the controls permit at most 1% stable/filter regression and require at least
3% generic-moving improvement.

Run gates in this order and stop at the first failure:

1. exact trajectory and lifecycle unit regressions, existing Release suite,
   exact standard WAV, and bounded raw automation comparison;
2. the three candidate benchmark passes against the frozen limits above;
3. complete DSP-probe comparison against its structural and numeric limits;
4. ASan/UBSan suite with no report;
5. USB, analog, standalone, and boost builds plus exact size and SHA-256
   records;
6. Cortex inspection proving the one stable bypass, fixed four-Part advance,
   fixed eight-slot consumption, and absence of unbounded or forbidden work;
   and
7. only then a controlled Seed3 transaction.

The 400 MHz analog image must fit within the 131,072-byte direct-flash region.
If it does not, stop this lane and begin the already required recoverable
boot-managed layout; do not delete diagnostics or weaken the candidate to win
bytes.

## Hardware gates

If every host and static gate passes, build and hash one candidate, flash only
through `make flash-internal` after verifying exactly one internal-flash DFU
target, read back the same byte range, restore normal mode, and confirm
`Variasynth Analog` plus MIDI before sound.

The candidate is retained only if all of these pass at 400 MHz:

| Row | Required result |
| --- | --- |
| Stable eight slots | Peak render and complete callback each at most 70%; no `CC 106` advance |
| Dense transitions | Lifecycle counts exact; peak render and callback each at most 70%; no new fault |
| Isolated CC 17 | Peak render and callback each at most 70%; no `CC 106` or `CC 107` advance |
| Isolated CC 18 | Peak render and callback each at most 70%; no `CC 106` or `CC 107` advance |
| Exact 60-second broad fixture | Every 28-event group applies at one boundary; peak render and callback each at most 70%; no `CC 106` or `CC 107` advance |
| Integrity | Zero deadline, overflow, resynchronization, unexpected-block, and snapshot-drop faults; release and panic return all slots to zero |

Human monitoring is required for the dense, isolated, and broad fixtures, but
cannot override a failed objective row. The accepted 400 MHz image remains the
rollback control until the entire table passes and its final zero state is
recorded.

## Decision rule

Retain the successor only if every signal, lifecycle, timing, storage, static,
hardware, and listener row passes. A host failure causes full source reversion
before firmware. A firmware-fit failure pivots to boot-layout work. A hardware
failure restores the accepted image and records the failing fixture without
changing this experiment's bounds.

## Results

The dual-path candidate was implemented and screened through the second host
gate. It introduced one fixed trajectory per Part, an attached/local slot
contract, one stable-path mask decision, and a distinct moving loop. Exact
tests covered the 480-sample window, minimum and maximum targets, repeated and
overlapping targets, fresh starts during motion, compatible retargets,
cross-Part replacement, pending target updates, reattachment, and pending
cancellation. The complete Release suite and probe self-test passed.

Both signal artifacts were stronger than required. The standard WAV remained
exact:

`artifacts/part-trajectory-bounded-candidate.wav`

`6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f`

The new automation artifact was also byte-exact across all 307,200 sample
words:

| Candidate artifact | SHA-256 |
| --- | --- |
| `artifacts/control-trajectory-signal-candidate.wav` | `636e7b223fde15f2a34c5a18132d2b01db3747c3383f0a9b8b399ba838b4aac6` |
| `artifacts/control-trajectory-signal-candidate.txt` | `b737d9943e2ebdc772f104d14a118a0288ae1066221ee2a2aff1a545004e3eef` |
| `artifacts/control-trajectory-signal-candidate-compare.txt` | `d649e3aeb50c4895027545832df875fb5603db84db5d3e94eb1b33a9e4039348` |

The comparison reported zero differing sample bits, zero maximum and RMS
error, exact peak and transition metrics, exact `0 / 28` step counts, and zero
non-finite samples.

The frozen three-pass timing gate failed:

| Pass | Stable 8 | CC 17 moving | CC 18 moving | SHA-256 |
| --- | ---: | ---: | ---: | --- |
| 1 | 147.152 ns/frame | 161.584 ns/frame | 152.457 ns/frame | `613f3da3fbca7228b5876d1d6d1f3e16845bdc6230b75e409b0e6b497d0659df` |
| 2 | 148.578 ns/frame | 171.918 ns/frame | 154.546 ns/frame | `52c8567db0b7072e7f65c32fb6cfbeb56a20dedbd9ceca8fd6d8d6303f7d969a` |
| 3 | 148.359 ns/frame | 171.612 ns/frame | 153.967 ns/frame | `28cd9051bb5b479a98bbe13e4c19776a01762f4d072c15f47b80656a13438fc6` |

The candidate medians of printed medians were 148.359, 171.612, and 153.967
ns/frame. Relative to the frozen controls, stable work regressed 1.161%, CC 17
regressed 4.381%, and CC 18 regressed 2.400%. The permitted maxima were
148.123570 and 151.861580 ns/frame for stable and CC 18, while CC 17 had to
reach at most 159.476730 ns/frame. All three rows therefore failed. Even the
best single CC 17 pass improved only 1.718%, below the required 3%; the
three-pass statistic correctly prevented that run from being selected after
the fact.

The experiment stopped there. The complete DSP-probe comparison,
ASan/UBSan, firmware builds, Cortex inspection, flash, and hardware fixtures
were not run. All candidate source and test edits were reverted. `make test`
then passed from the predeclaration source, and restored artifacts returned to
their exact controls:

| Restored artifact | SHA-256 |
| --- | --- |
| `artifacts/part-trajectory-bounded-restored.wav` | `6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f` |
| `artifacts/control-trajectory-signal-restored.wav` | `636e7b223fde15f2a34c5a18132d2b01db3747c3383f0a9b8b399ba838b4aac6` |
| `artifacts/control-trajectory-signal-restored-compare.txt` | `d649e3aeb50c4895027545832df875fb5603db84db5d3e94eb1b33a9e4039348` |

## Disposition

**Rejected at the host timing gate before firmware.** The candidate was
signal-exact and its lifecycle model was coherent, but it did not reduce total
render cost and disturbed both non-regression controls. The source is fully
reverted, and the connected Seed3 remains on the read-back-verified
`105f3bfc…4318` image.

This closes the second Part-ownership source layout. It does not invalidate
the raw automation probe or prove that shared control motion is impossible,
but another local layout iteration is no longer the smallest discriminating
step. Same-boundary publication has since removed the sole callback-service
failure seen in the earlier 480 MHz trial. A separately predeclared
post-publication clock recheck can now test the accepted source without another
DSP or lifecycle rewrite; it must still satisfy the complete-callback gate and
cannot silently select a production clock.
