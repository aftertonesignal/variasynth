# Analog 400/480 MHz clock-profile comparison — 2026-07-31

## Question

Does the Seed3's supported 480 MHz clock profile close the measured PhaseFold
render and complete-callback headroom gaps without changing DSP source,
sample rate, block size, voice policy, sound, or MIDI workload?

This is a clock-profile experiment, not a hidden rescue for an inefficient
Structure. The accepted 400 MHz implementation already passes stable and
dense eight-slot rendering. It narrowly fails generic-controller automation,
and three predeclared selective-smoothing organizations have now been rejected
before hardware. A direct clock comparison determines whether 480 MHz is a
credible platform profile while the broader Part-control architecture is
reconsidered.

## Identity and independent variable

- Predeclaration commit parent:
  `9978cb1ff960359bb5f1d4d0cb02e37c95388498`
- Worktree before this record: clean
- Firmware DSP basis:
  `010446c2c1c6d444a7d7516f3ae58e68a6a3396b`
- libDaisy:
  `9498417add4a4c76bc10737d5e9f43750a4da639` (`v8.1.0`)
- TinyUSB:
  `dae3f9a366bfcddbf9dcf1b48d7500286a849539` (`0.21.0`)
- Arm compiler: GNU 15.2.1, project-local pinned toolchain
- Device: the breadboarded Seed3 currently enumerating in normal
  `Variasynth Analog` mode
- Current read-back-verified image: 400 MHz analog engine
  `884b8f81d5955cd993526fa3878d61d020e76a0c8f919e20d1e461ef588944f3`,
  126,404 bytes
- Fixed audio contract: 48 kHz codec/SAI, 48-frame callback, stereo analog
  output
- Bitwig is stopped; the Release `midi_probe` and channel-16 diagnostics are
  the only workload and measurement clients

The sole firmware variable is `VARIASYNTH_CPU_BOOST`: `0` selects libDaisy's
400 MHz default and `1` selects its 480 MHz `System::Config::Boost()` profile.
No Structure, smoother, allocator, parameter, USB-MIDI, codec, diagnostic, or
compiler-optimization source changes are allowed in the comparison.

## Reproducible builds

Rebuild the 400 MHz analog control from the clean source:

```sh
make firmware-analog ANALOG_FIXTURE=engine
```

Build the otherwise identical 480 MHz candidate in a separate directory:

```sh
cmake -S firmware -B build/firmware-analog-boost \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER="$PWD/.toolchains/arm-gnu-15.2.rel1/bin/arm-none-eabi-gcc" \
  -DCMAKE_CXX_COMPILER="$PWD/.toolchains/arm-gnu-15.2.rel1/bin/arm-none-eabi-g++" \
  -DVARIASYNTH_CPU_BOOST=ON \
  -DVARIASYNTH_FIRMWARE_MODE=analog \
  -DVARIASYNTH_ANALOG_FIXTURE=engine
cmake --build build/firmware-analog-boost --parallel
```

Record raw-image hashes and sizes plus ELF flash and SRAM use. Before any
flash, require `make test`, the exact control WAV hash
`6a5722d9…a6d6f`, and the exact DSP-probe hash `64d705ea…da3d`. Confirm from
the source diff and Cortex image that the clock selection does not alter code
reachable from `Engine::Render`.

## Hardware fixtures

### Immediate 400 MHz control

Before changing the device, repeat these fixtures against the running
`884b8f81…44f3` image:

1. 15-second stable eight-slot hold;
2. 15-second isolated CC 17 movement;
3. 15-second isolated CC 18 movement; and
4. exact 60-second all-controller soak.

The accepted one-, four-, and six-slot values remain valid scale controls;
the immediate rerun concentrates on the present worst cases. Panic all four
Parts before and after each fixture. Capture one complete raw diagnostic log
per run under `artifacts/`, including post-release zero reports.

### 480 MHz candidate

After the control is complete:

1. require exactly one STM32 ROM-DFU internal-flash target;
2. flash the identified candidate only through the guarded external-image
   path:

   ```sh
   make flash-internal FLASH_VARIANT=external \
     FLASH_IMAGE=build/firmware-analog-boost/variasynth_seed3.bin
   ```

3. require byte-for-byte readback;
4. reset normally and confirm `Variasynth Analog` MIDI enumeration;
5. repeat stable one-, four-, six-, and eight-slot holds;
6. repeat the standard dense transition fixture;
7. repeat isolated CC 17 and CC 18 movement;
8. repeat the exact 60-second all-controller soak; and
9. panic all Parts and retain at least three complete zero-voice reports.

No Bitwig coordination or subjective listening is required. Any audible
instability noticed incidentally is nevertheless a failure and must be
recorded.

## Gates

| Condition | Pass rule |
| --- | --- |
| Identity | Source, submodules, compiler, both image hashes and sizes, flashed serial, and readback are exact |
| Signal contract | Host render and probe controls remain exact; 48 kHz, 48-frame operation and analog/MIDI enumeration remain unchanged |
| Stable scaling | Every count reaches the requested slots; eight stable slots report `CC 103` and `CC 100` at most 70%, with no `CC 106` advance |
| Dense transitions | Eight-slot dense fixture reports `CC 103` and `CC 100` at most 70%, with deterministic lifecycle and no `CC 106` advance |
| Isolated controls | CC 17 and CC 18 each report `CC 103` and `CC 100` at most 70%; `CC 106` and `CC 107` do not advance |
| Broad render | The all-controller soak reports `CC 103` at most 70% with no `CC 106` advance |
| Broad callback | The same soak reports `CC 100` at most 70% with no new `CC 107` service-limit hit |
| Integrity | `CC 99`, `CC 105`, and `CC 114` remain unchanged at zero; no stuck voice, non-finite output, enumeration failure, or release failure occurs |
| Thermal scope | No reset or thermal-like instability occurs during the short comparison; production thermal and power suitability remain unproven |

All cumulative counters are compared from each run's observed starting modulo
value. Rounded 70% reports do not override an advancing exact `CC 106`.

The profile closes the current compute gate only if every stable, dense,
isolated, broad-render, broad-callback, and integrity row passes. A render pass
with a callback failure is recorded separately and is not promoted to overall
headroom closure. A short pass makes 480 MHz eligible for a later extended
power and thermal experiment; it does not by itself select a production clock.

If any signal, lifecycle, render, callback, or integrity gate fails, restore
the reproduced 400 MHz `884b8f81…44f3` image through the guarded external
path and verify final zero state. Do not alter slot count, workload, or
threshold after observing results.

## Results

### Host, build, and static identity

The Release test suite passed. The host control artifacts retained their exact
accepted hashes:

| Artifact | SHA-256 |
| --- | --- |
| `artifacts/render-480mhz-profile-control.wav` | `6a5722d9af4b25a874a8fb343c7e97cfb4b6262d7dbb3091eb8093b2c71a6d6f` |
| `artifacts/480mhz-profile-control-dsp-probe.txt` | `64d705ea371095eed15f917a8316821d81857e8be397605900b16d34ea09da3d` |

The clean 400 MHz rebuild reproduced the exact running image. The 480 MHz
candidate has identical section use and raw-image length:

| Profile | Raw bytes | Flash | SRAM plus RAM_D2 | SHA-256 |
| --- | ---: | ---: | ---: | --- |
| 400 MHz control | 126,404 | 126,404 | 28,016 plus 16,384 | `884b8f81d5955cd993526fa3878d61d020e76a0c8f919e20d1e461ef588944f3` |
| 480 MHz candidate | 126,404 | 126,404 | 28,016 plus 16,384 | `e60ff734f7cf1feac8bb178ab2925dc3972cd5b1aee2b7225d11926e4f84dab6` |

The exact analog ELFs place `PhaseFoldVoice::Process()` at `0x080003b4` and
the constant-propagated `Engine::Render()` at `0x080046b0` in both images.
Their per-symbol Cortex-M7 disassemblies compare byte for byte. The image
difference begins in `main`, where the compile-time boolean selects the
libDaisy clock configuration; no render-path code differs.

### Immediate 400 MHz control

The four controls ran against the still-running, read-back-verified
`884b8f81…44f3` image. As in the accepted predecessor fixtures, the first
report at eight voices is excluded from rounded steady-state maxima, while
any cumulative-counter movement in that interval remains valid evidence.

| Fixture | Evaluated reports at 8 | `CC 103` | `CC 100` | `CC 106` | `CC 107` | Result |
| --- | ---: | ---: | ---: | --- | --- | --- |
| Stable hold | 14 | 62–64% | 62–64% | 29 unchanged | 95 unchanged | Pass |
| Isolated CC 17 | 14 | 69–70% | 71–73% | 29 → 66 first 8 → 95 final | 95 unchanged | Fail |
| Isolated CC 18 | 14 | 67–68% | 69–70% | 95 unchanged | 95 unchanged | Pass |
| All controllers | 59 | 75–78% | 81–86% | 95 → 116 first 8 → 89 final, wrapped | 95 → 99 first 8 → 86 final, wrapped | Fail |

The broad fixture raised the observed queue high-water mark from 28 to 36 of
128 and applied at most 16 events at one boundary. Deadline misses, queue
overflows, and resynchronizations remained zero. Every fixture reached eight
voices and returned to zero; the all-controller log retained five complete
zero-voice reports after release.

Raw logs:

| Fixture | Artifact | SHA-256 |
| --- | --- | --- |
| Stable hold | `artifacts/clock-400-hold8-884b8f81-midi.log` | `63834044abacc9bdac7c5ca06fb35d2b4349a4455a6439e1293095cd1e880a64` |
| Isolated CC 17 | `artifacts/clock-400-cc17-884b8f81-midi.log` | `569d869d1f44f2f02da57c9b936d270115e1e8d23742547f79cc8f1a83c004b0` |
| Isolated CC 18 | `artifacts/clock-400-cc18-884b8f81-midi.log` | `6a3ccf81c972e4688dc24d4f1126fc05bad9f8d67a4ad1978945ceeb320bc327` |
| All controllers | `artifacts/clock-400-allcc-884b8f81-midi.log` | `e6d8c70f1e4db042fc62a144d59ff53dfb65681e08395fa8893f930564363c4a` |

These controls reproduce the prior attribution: stable rendering and isolated
filter cutoff pass, while generic smoothing and the deliberately bursty broad
fixture remain open at 400 MHz.

### 480 MHz candidate

The guarded external-image path found exactly one internal-flash target,
Seed3 serial `200364500000`, programmed all 126,404 candidate bytes, and read
them back byte for byte. The verified device hash is therefore
`e60ff734f7cf1feac8bb178ab2925dc3972cd5b1aee2b7225d11926e4f84dab6`.
After normal reset, macOS enumerated `Variasynth Analog` and the four-Part
panic succeeded.

#### Stable scaling and dense transitions

The first requested-count report is excluded from the stable rounded maxima
under the same rule as the 400 MHz control:

| Held slots | Evaluated stable reports | `CC 103` | `CC 100` | `CC 106` | Maximum `CC 101` |
| ---: | ---: | ---: | ---: | --- | ---: |
| 1 | 15 | 8% | 8% | 0 unchanged | 4 |
| 4 | 14 | 27% | 27% | 0 unchanged | 4 |
| 6 | 15 | 39–40% | 39–40% | 0 unchanged | 6 |
| 8 | 14 | 52% | 52% | 0 unchanged | 8 |

The dense fixture produced three complete eight-slot reports at 52–56%
render and 54–58% callback load. It recorded exactly one compatible steal,
no incompatible replacement, no `CC 106` or `CC 107` movement, and a clean
return to zero.

#### Controller workloads

| Fixture | Evaluated reports at 8 | `CC 103` | `CC 100` | `CC 106` | `CC 107` | Result |
| --- | ---: | ---: | ---: | --- | --- | --- |
| Isolated CC 17 | 14 | 57–59% | 59–60% | 0 unchanged | 0 unchanged | Pass |
| Isolated CC 18 | 14 | 56–57% | 57–59% | 0 unchanged | 0 unchanged | Pass |
| All controllers | 59 | 62–65% | 68–72% | 0 unchanged | 0 → 7 first 8 → 97 final, wrapped | Broad render pass; broad callback fail |

The broad fixture's first eight-voice report reached 72% complete-callback
load; later reports reached at most 70%. The event-service counter nevertheless
advanced throughout the moving interval and wrapped modulo 128. Its largest
applied batch remained the fixed service bound of 16, and the queue high-water
mark was 36 of 128. The same interval never crossed the exact render threshold.

Deadline misses, queue overflows, and resynchronizations remained zero in all
candidate reports. Every fixture reached its requested voice state and
returned to zero. The broad log retained five complete final reports at zero
voices and 1% idle render/callback load. No reset, enumeration loss, or
thermal-like instability was observed during this short comparison; no
production thermal inference is made.

Raw logs:

| Fixture | Artifact | SHA-256 |
| --- | --- | --- |
| One slot | `artifacts/clock-480-hold1-e60ff734-midi.log` | `c0d2e3eb67954c2ea7db38a07ce9c7427306f9421191f2bac920ef20f4013e4e` |
| Four slots | `artifacts/clock-480-hold4-e60ff734-midi.log` | `3b03c229181efe0f1d4f8430573eb88cbdf71f8b09f46aac97e58d080e9e0c98` |
| Six slots | `artifacts/clock-480-hold6-e60ff734-midi.log` | `fef437e34e18fd453beb7cd60f93948ac0cf8ddf2c494437d47da3069f3f640b` |
| Eight slots | `artifacts/clock-480-hold8-e60ff734-midi.log` | `1a34bfa536117984bf64dd239212b963818566c5e9ff8055cb9cee4c7a603502` |
| Dense | `artifacts/clock-480-dense-e60ff734-midi.log` | `0355ae601a4c683caccc727d89727f2ad2d521bc584aa9be40ec1eef3a9aa7e9` |
| Isolated CC 17 | `artifacts/clock-480-cc17-e60ff734-midi.log` | `79b076a1384bf3340f2776f1d4385571266c86a336820d29cb26b762b7e64aa3` |
| Isolated CC 18 | `artifacts/clock-480-cc18-e60ff734-midi.log` | `5ec44dae8d3d24ae76c44de0eafa11f42bab5bde5b5576800f61b2e0e9ff9c9d` |
| All controllers | `artifacts/clock-480-allcc-e60ff734-midi.log` | `723ea4afcdba9b4934fe5584872e6a9a5718072e63aa51bbb027813499cf278b` |

### Gate disposition

| Condition | Disposition |
| --- | --- |
| Identity and readback | **Passed** |
| Host signal contract and normal enumeration | **Passed** |
| Stable scaling | **Passed** at 52% eight-slot render/callback load |
| Dense transitions | **Passed** at 56% render and 58% callback load |
| Isolated CC 17 and CC 18 | **Passed** |
| Broad render | **Passed** at 65% maximum with no `CC 106` movement |
| Broad callback | **Failed** at 72% maximum with repeated `CC 107` movement |
| Integrity and final zero | **Passed** |
| Short thermal scope | **Passed** narrowly; production suitability remains unproven |
| Overall clock-profile closure | **Failed** |

### Conclusion and rollback

The measured reductions closely follow the expected 400/480 clock ratio.
The higher profile closes the DSP-render margin for every current fixture,
including broad automation, but it does not close the complete callback. The
fixed 28-event bursts still exceed the 16-event application bound and consume
enough adjacent callback work to miss the 30% overall margin. Clock frequency
therefore cannot substitute for an explicit event-service and Part-control
architecture decision.

The 480 MHz profile remains technically useful evidence for a later combined
candidate, but it is not adopted as the production default and does not make
the unresolved thermal/power question disappear.

Rollback used exactly one ROM-DFU target with serial `200364500000`. The
guarded external-image path programmed the reproduced 126,404-byte 400 MHz
image `884b8f81…44f3` and read every programmed byte back exactly. After a
normal reset, macOS enumerated `Variasynth Analog`; ROM DFU was absent and the
four-Part panic succeeded.

The closing log,
`artifacts/clock-rollback-400-final-zero-884b8f81-midi.log`, SHA-256
`ad6140d59c518f7afba9b8582393e3a57e3522ced4ff8f17d6944548cfac3438`,
contains eight complete zero-voice reports. Idle render and callback load are
2%, the queue high-water mark is 4, and `CC 99`, `CC 105`, `CC 106`, `CC 107`,
and `CC 114` are zero. The board's final verified state is therefore normal
400 MHz `Variasynth Analog` on read-back-verified image `884b8f81…44f3`, not
the 480 MHz candidate.
