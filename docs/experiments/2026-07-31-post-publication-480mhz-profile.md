# Post-publication 480 MHz profile recheck — 2026-07-31

## Question

Does the Seed3's supported 480 MHz profile close both the render and complete-
callback headroom gates for the accepted same-boundary Part-publication
firmware, including its initial 36-event boundary and sustained 28-event broad
automation groups?

This is a changed-condition clock experiment. The
[earlier profile comparison](2026-07-31-analog-480mhz-profile.md) showed that
480 MHz closed render cost, but the analog callback still applied at most 16
of each 28-event group and repeatedly hit its service bound. The subsequently
accepted
[Part-publication transaction](2026-07-31-same-boundary-part-publication.md)
now applies every group at one boundary with only 3% sustained non-render
callback work. That removes the earlier experiment's only closing failure and
justifies one exact recheck without another DSP organization.

A short pass does not adopt 480 MHz as the production default. It makes the
profile eligible for a separate power and thermal study. The board returns to
the accepted 400 MHz image after this experiment whether the candidate passes
or fails.

## Identity and independent variable

- Predeclaration parent:
  `70e6a0e96e11e62ee4995536855d57155dc254db`
- Worktree before this record: clean
- Accepted publication source:
  `1839199f7c8e90e9401f7f92d7e94be428a50221`
- Accepted PhaseFold DSP basis:
  `010446c2c1c6d444a7d7516f3ae58e68a6a3396b`
- libDaisy:
  `9498417add4a4c76bc10737d5e9f43750a4da639` (`v8.1.0`)
- TinyUSB:
  `dae3f9a366bfcddbf9dcf1b48d7500286a849539` (`0.21.0`)
- Arm compiler: GNU 15.2.1, project-local pinned toolchain
- Device: breadboarded Seed3 serial `200364500000`
- Running control: normal 400 MHz `Variasynth Analog`, read-back-verified
  image
  `105f3bfc0ab096cc4c57aafda0a0ece206f5fa4a20bbfa3a9ae33e3b5f274318`,
  127,868 bytes
- Fixed audio contract: 48 kHz codec/SAI, 48-frame callback, stereo analog
  output, USB MIDI, four Parts, eight slots
- Exact standard float-WAV control:
  `6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f`
- Exact DSP-probe control:
  `64d705ea371095eed15f917a8316821d81857e8be397605900b16d34ea09da3d`
- Exact raw automation control:
  `636e7b223fde15f2a34c5a18132d2b01db3747c3383f0a9b8b399ba838b4aac6`

The sole independent firmware variable is `VARIASYNTH_CPU_BOOST`: `OFF`
selects libDaisy's 400 MHz default and `ON` selects its supported 480 MHz
profile. No render, publication, callback, event, diagnostic, compiler,
optimization, linker, sample-rate, block-size, slot, or workload change is
allowed.

## Changed evidence

The earlier pre-publication 480 MHz image measured:

- 52% stable eight-slot render/callback;
- 56%/58% dense render/callback;
- 57–59%/59–60% isolated CC 17 render/callback;
- 56–57%/57–59% isolated CC 18 render/callback; and
- 62–65% broad render and 68–72% broad callback.

Broad callback failed because `CC 107` advanced throughout: only 16 events
were applied per boundary. The current 400 MHz publication image instead
applies its first 36 events and every later 28-event group without `CC 107`
movement. Sustained callback work outside render is 3%; broad render remains
75–78% after a 79% first interval, and complete callback is 78–81% after an
85% first interval.

It is reasonable to predict that the clock-scaled render work plus the now-
bounded publication overhead may fit at 480 MHz. This is an inference, not a
result. The first 36-event interval, exact over-70 counter, and complete
callback measurement remain mandatory and can still reject the profile.

## Host, build, and static gates

Before any device action:

1. require a clean source tree and exact submodule identities;
2. run `make test`;
3. reproduce the exact standard WAV, complete DSP probe, and raw automation
   hashes above;
4. rebuild the 400 MHz analog control and require its exact 127,868-byte image
   and SHA-256 `105f3bfc…4318`;
5. build the otherwise identical 480 MHz analog candidate in a separate
   directory;
6. record raw size, flash, primary SRAM, RAM_D2, and image SHA-256 for both;
7. require both images to fit the 131,072-byte direct-flash region; and
8. compare the exact Cortex images and require `Engine::Render`,
   `PhaseFoldVoice::Process`, publication, queue bounds, and diagnostics to be
   identical. Differences may occur only in the clock-selection path and
   layout addresses caused by that selection.

Reproduction commands are:

```sh
make test
make firmware-analog ANALOG_FIXTURE=engine

cmake -S firmware -B build/firmware-analog-boost \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER="$PWD/.toolchains/arm-gnu-15.2.rel1/bin/arm-none-eabi-gcc" \
  -DCMAKE_CXX_COMPILER="$PWD/.toolchains/arm-gnu-15.2.rel1/bin/arm-none-eabi-g++" \
  -DVARIASYNTH_CPU_BOOST=ON \
  -DVARIASYNTH_FIRMWARE_MODE=analog \
  -DVARIASYNTH_ANALOG_FIXTURE=engine
cmake --build build/firmware-analog-boost --parallel
```

A control-image mismatch or render-path difference stops the experiment
before DFU. Do not rebuild with different flags to manufacture identity.

## Hardware sequence

No Bitwig coordination is required. Stop Bitwig if it is open, and use only
the Release `midi_probe` plus channel-16 diagnostic capture.

1. Confirm normal `Variasynth Analog`, absence of ROM DFU, and a four-Part
   panic on the running 400 MHz control.
2. Capture at least three complete zero-voice reports, then repeat a 15-second
   stable eight-slot hold and the exact 60-second broad fixture as immediate
   controls. Do not change their source or pacing.
3. Enter ROM DFU and require exactly one STM32 internal-flash target with
   serial `200364500000`.
4. Flash only the identified 480 MHz image through:

   ```sh
   make flash-internal FLASH_VARIANT=external \
     FLASH_IMAGE=build/firmware-analog-boost/variasynth_seed3.bin
   ```

5. Require byte-for-byte readback, reset normally, confirm
   `Variasynth Analog`, confirm ROM DFU is absent, and panic all Parts.
6. Run stable one-, four-, six-, and eight-slot holds.
7. Run the standard dense transition fixture.
8. Run separate 15-second isolated CC 17 and CC 18 fixtures.
9. Run the exact 60-second broad fixture, including the initial eight notes
   and 28-controller publication at its first boundary.
10. Panic all Parts and capture at least five complete zero-voice reports.
11. Re-enter ROM DFU, restore the exact accepted 400 MHz image through the
    guarded external-image path, verify readback, restore normal mode, panic,
    and capture at least five final zero-voice reports.

Any incidentally heard click, crackle, dropout, pitch change, reset, or
enumeration loss is a failure and must be recorded, although planned listener
coordination is not required.

## Gates

All rounded percentages apply to every complete report in the declared
measurement interval, including the first combined 36-event broad interval.
An unchanged rounded 70% does not override an advancing exact `CC 106`.

| Condition | Pass rule |
| --- | --- |
| Identity | Source, submodules, compiler, image hashes and sizes, serial, flash range, and readback are exact |
| Signal | Standard WAV, DSP probe, and raw automation controls remain exact; samples remain finite |
| Static render path | Cortex render, PhaseFold, publication, event bounds, and diagnostics are identical between profiles |
| Stable scaling | Every requested count is reached; eight slots keep render and complete callback at most 70%, with no `CC 106` advance |
| Dense transitions | Lifecycle counts remain deterministic; render and complete callback are at most 70%; no threshold or integrity counter advances |
| Isolated CC 17 | Render and complete callback are at most 70%; `CC 106` and `CC 107` do not advance |
| Isolated CC 18 | Render and complete callback are at most 70%; `CC 106` and `CC 107` do not advance |
| Broad publication | Initial batch reaches 36 and sustained batches reach 28; `CC 107` does not advance and no backlog reaches the next 100 ms group |
| Broad render | Every report is at most 70% and `CC 106` does not advance |
| Broad complete callback | Every report is at most 70%; directly measured non-render work is recorded separately |
| Integrity | `CC 99`, `CC 105`, and `CC 114` remain unchanged at zero; no reset, stuck voice, non-finite output, overflow, resynchronization, or enumeration failure occurs |
| Recovery | The exact 400 MHz control is restored and verified regardless of candidate disposition |
| Thermal scope | No thermal-like instability occurs during the short run; production power and thermal suitability remain explicitly unproven |

The profile closes the present compute gate only if every signal, static,
stable, dense, isolated, broad-render, broad-callback, publication, integrity,
and recovery row passes. The short run then authorizes a separate extended
power/thermal experiment, not a default-clock change or product claim.

If any candidate row fails, continue only far enough to capture final zero
state and restore the accepted image. Do not reduce slot count, exclude the
first broad interval, change workload pacing, raise a threshold, or retain the
candidate because it sounds clean.

## Results

### Host, build, and static identity

The Release suite and control-probe self-test passed. Fresh host artifacts
retained every predeclared hash:

| Artifact | SHA-256 |
| --- | --- |
| `artifacts/post-publication-480-control.wav` | `6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f` |
| `artifacts/post-publication-480-control-dsp-probe.txt` | `64d705ea371095eed15f917a8316821d81857e8be397605900b16d34ea09da3d` |
| `artifacts/post-publication-480-control-automation.wav` | `636e7b223fde15f2a34c5a18132d2b01db3747c3383f0a9b8b399ba838b4aac6` |
| `artifacts/post-publication-480-host-test.txt` | `271ff81208056cc26ef184339e144fa77981e67e81d1c17548e743c8da777965` |

The clean 400 MHz build reproduced the exact accepted and running image. The
new 480 MHz image has identical section use and length:

| Profile | Raw bytes | Flash | Primary SRAM | RAM_D2 | SHA-256 |
| --- | ---: | ---: | ---: | ---: | --- |
| 400 MHz control | 127,868 | 127,868 | 28,032 | 16,384 | `105f3bfc0ab096cc4c57aafda0a0ece206f5fa4a20bbfa3a9ae33e3b5f274318` |
| 480 MHz candidate | 127,868 | 127,868 | 28,032 | 16,384 | `388d3ce05366723de6341b51ee5a3cddee2f07241e659552bc55d7a986a79fce` |

Both leave 3,204 bytes in the direct-flash region. The ELF hashes are
`55638861629607102b6c679fdef25bb1c56ec447a2ae4383373642e9ad170757`
and
`5f7a8f92500f68184a8fa3554f7e5f3cc91188780742073a3c03d115a5d82217`
for 400 and 480 MHz respectively.

The exact Cortex images place `PhaseFoldVoice::Process()` at `0x080003b4`
with size `0x6fe`, constant-propagated `Engine::Render()` at `0x08004274`
with size `0x1810`, and the complete analog audio callback at `0x08005a84`
with size `0x3df4` in both profiles. All three ranges compare byte for byte.
The raw images contain 515 differing bytes, from file byte 94,621 through
95,868, all inside `main` at `0x08017198` with size `0x24d4`. This confirms
that rendering, same-boundary publication, the 40/16 event bounds, output
copying, snapshot work, and diagnostics are unchanged; only the compile-time
clock selection differs.

The host, signal, storage, and static-render gates passed before device work.

### Immediate 400 MHz control

The running control enumerated normally as `Variasynth Analog`; ROM DFU was
absent and the four-Part panic succeeded. Fifteen complete initial reports at
zero voices held `CC 103`/`CC 100` at 2%/2%, with `CC 99`, `CC 105`, and
`CC 114` at zero. The inherited `CC 106 = 16` and `CC 107 = 2` values did not
move.

The stable eight-slot hold supplied 15 evaluated reports after its first
requested-count report. Render and complete callback load were both 62–64%;
`CC 106` remained 16, `CC 107` remained 2, all integrity counters remained
zero, and the fixture returned to zero voices.

The first broad receiver began late. Its 60-second probe completed, but its
47-report log omitted the initial combined boundary, so it was preserved and
excluded rather than interpreted. Because that execution had already moved
the cumulative render-threshold counter, the exact unchanged fixture was
repeated from its then-current counter state.

The accepted repeat captured all 60 eight-voice reports. Its first interval
applied 36 events at one boundary and measured 78% render and 84% complete
callback load. The next 59 eight-voice reports each recorded a 28-event
maximum batch and measured 75–78% render and 78–80% complete callback load.
The queue high-water mark was 40 of 128. `CC 106` moved from 34 to 5 in the
first active report and ended at 32 after modulo wraps, while `CC 107`
remained 2. Deadline misses, queue overflows, and resynchronizations remained
zero. The control therefore reproduced the expected stable pass and broad
headroom failure while confirming that accepted same-boundary publication no
longer hits the event-service bound.

### 480 MHz candidate

The guarded external-image path found exactly one internal-flash target,
Seed3 serial `200364500000`, programmed all 127,868 candidate bytes, and read
them back byte for byte. After a normal reset, macOS enumerated
`Variasynth Analog`, ROM DFU was absent, the four-Part panic succeeded, and
eight initial zero-voice reports showed 1% render, 2% complete callback load,
and all cumulative fault counters at zero.

Stable scaling passed at every requested count. The table excludes each
fixture's first requested-count report from its rounded stable range:

| Held slots | Evaluated reports | `CC 103` | `CC 100` | Maximum `CC 101` | `CC 106` / `CC 107` |
| ---: | ---: | ---: | ---: | ---: | --- |
| 1 | 15 | 8–9% | 8–9% | 4 | 0 unchanged / 0 unchanged |
| 4 | 14 | 27–28% | 27–28% | 4 | 0 unchanged / 0 unchanged |
| 6 | 14 | 40% | 40% | 6 | 0 unchanged / 0 unchanged |
| 8 | 14 | 52–53% | 52–53% | 8 | 0 unchanged / 0 unchanged |

The dense fixture supplied three complete eight-slot reports, reached at most
57% render and 59% complete callback load, recorded exactly one compatible
steal and no incompatible replacement, left `CC 106` and `CC 107` at zero,
and returned cleanly to zero voices.

The isolated moving controls also passed:

| Fixture | Evaluated reports | `CC 103` | `CC 100` | Maximum batch | `CC 106` / `CC 107` |
| --- | ---: | ---: | ---: | ---: | --- |
| CC 17 | 14 | 58–59% | 60–61% | 12 | 0 unchanged / 0 unchanged |
| CC 18 | 14 | 56–58% | 58–59% | 12 | 0 unchanged / 0 unchanged |

The exact broad fixture captured all 60 eight-voice reports. Its first report
applied the combined 36-event boundary and measured 65% render, 6% non-render
work, and **71% complete callback load**. The next 59 eight-voice reports
each recorded a 28-event maximum batch and measured 63–65% render and 65–67%
complete callback load. The queue high-water mark was 36 of 128. `CC 106`
and `CC 107` remained zero throughout, as did deadline misses, queue
overflows, and resynchronizations. Thus the accepted publication transaction
fixed the predecessor's service-limit failure exactly as hypothesized, but
the first combined boundary missed the declared complete-callback gate by one
rounded percentage point. The predeclared rule includes that boundary, so the
overall candidate fails; its clean sustained measurements cannot override
the 71% observation.

Seven final reports after panic contained zero voices, 1–2% idle callback
load, and unchanged zero fault counters. No reset, enumeration loss, stuck
voice, or thermal-like instability was observed during the short run. This
does not establish production power or thermal suitability.

### Raw evidence

Generated builds and raw captures remain ignored locally; their identities
are recorded here:

| Fixture | Raw diagnostic log | SHA-256 |
| --- | --- | --- |
| 400 initial zero | `artifacts/post-publication-480-400-initial-zero-midi.log` | `61dc9832a3277443850ec170cc31a6503d52756e2f3079a4558d0bf5ff72e74c` |
| 400 stable eight | `artifacts/post-publication-480-400-hold8-midi.log` | `a36d66fe5810e3a8b832c359fdbac2b056cb9797453042413850a572bad373e7` |
| 400 excluded late receiver | `artifacts/post-publication-480-400-allcc-midi.log` | `cced26407efd5182847023a0301d2d16311a646e5f1f49b661a050fb169ba2a4` |
| 400 broad repeat | `artifacts/post-publication-480-400-allcc-rerun-midi.log` | `29ddfef9b8ddc5522178743845ebf6876b6b898d4f0787fa7cc1f7d25db9373d` |
| 480 initial zero | `artifacts/post-publication-480-candidate-initial-zero-midi.log` | `90c76f7083e3a1cf835cec5662cfa8715adbccba69efe4343f8c542dc0b5b081` |
| 480 stable one | `artifacts/post-publication-480-candidate-hold1-midi.log` | `63fb029b9871a65ce7fa76c691e5d95ed56ae09748539f053a3112d78ad165e7` |
| 480 stable four | `artifacts/post-publication-480-candidate-hold4-midi.log` | `f0c14f4be6a53cbf85df818b1acdac2eed1f8e38d0c1b70bf2a5e5354a99717f` |
| 480 stable six | `artifacts/post-publication-480-candidate-hold6-midi.log` | `935b3fbfe10eae73a9b5085befd5f45922160d7e0efc4a69f440283ae5403c4e` |
| 480 stable eight | `artifacts/post-publication-480-candidate-hold8-midi.log` | `90bf143a13c5bb00572bd0ad6502d52770909e43281670380a54bcc86d7949a5` |
| 480 dense | `artifacts/post-publication-480-candidate-dense-midi.log` | `326a5c7e3184152c5564e954658fbc86e72edef84c270da922c52be1073ddc89` |
| 480 isolated CC 17 | `artifacts/post-publication-480-candidate-cc17-midi.log` | `0aed0cccd81bd5d559722f0d868a33bbe4a02eef40ee931bce3f2458ea1abe99` |
| 480 isolated CC 18 | `artifacts/post-publication-480-candidate-cc18-midi.log` | `860a2972f3451b5df99ff6ea9a1338826049509a9ccb7841f16310ab52bde25c` |
| 480 broad | `artifacts/post-publication-480-candidate-allcc-midi.log` | `c1db2d9391bff6e8f5118e7c21636cd1dffc5b10cba76eeefbdbbaed3ad28526` |
| 480 final zero | `artifacts/post-publication-480-candidate-final-zero-midi.log` | `f24b4fd179762e15397887152b36b918814ee40623d2c9d9aa8d24fde9526887` |

Every completed probe returned success. The stable-eight and broad probe
outputs match their 400 MHz controls exactly; all broad outputs hash to
`59666289e3525e72cb753f2855cc658a66bfa28eb52363a57aea41b8094ae881`.

## Disposition

**Candidate rejected under the declared complete-callback gate; 480 MHz
successor authorized.** The supported 480 MHz profile passes stable scaling,
dense lifecycle, isolated controls, sustained broad render/callback,
same-boundary event service, integrity, and short-run operational checks. It
fails only because the first combined 36-event boundary reports 71% complete
callback load where 70% is the maximum.

The exact accepted 400 MHz image
`105f3bfc0ab096cc4c57aafda0a0ece206f5fa4a20bbfa3a9ae33e3b5f274318`
was then written back and verified byte for byte. Before its planned normal
reset, project direction changed to keep 480 MHz as the active
performance-development target and avoid unnecessary flash cycles. The board
therefore remains in ROM DFU containing that verified 400 MHz recovery image;
post-rollback enumeration and final-zero confirmation are intentionally still
pending and must not be inferred.

The next bounded successor should retain the 480 MHz profile and the exact
workload, threshold, render semantics, and event bounds while removing at
least the one-time first-boundary callback excess. The measured target is
non-render callback work associated with publishing the initial 36 events,
not PhaseFold rendering or sustained 28-event publication. Production clock
selection still requires a separate extended power and thermal experiment.
