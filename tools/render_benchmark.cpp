#include "engine/engine.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <string>

namespace
{

constexpr uint32_t    kSampleRate   = 48000U;
constexpr uint32_t    kBlockFrames  = 48U;
constexpr uint32_t    kWarmupBlocks = 100U;
constexpr uint32_t    kTimedBlocks  = 2000U;
constexpr uint32_t    kGateTimedBlocks = 100000U;
constexpr uint32_t    kMaximumStableBlocksPerActivation = 1000U;
constexpr std::size_t kTrialCount   = 7U;

using Engine  = variasynth::Engine;
using Frame   = variasynth::StereoFrame;
using Storage = variasynth::EngineStorage;

struct FixtureNote
{
    uint8_t part;
    uint8_t note;
    uint8_t velocity;
};

constexpr FixtureNote kFixtureNotes[] = {
    {0U, 48U, 104U},
    {1U, 36U, 107U},
    {2U, 67U, 110U},
    {3U, 72U, 113U},
    {0U, 60U, 104U},
    {1U, 43U, 107U},
    {2U, 74U, 110U},
    {3U, 79U, 113U},
};

struct StructureSpec
{
    variasynth::StructureId id;
    const char*              name;
};

constexpr StructureSpec kStructures[] = {
    {variasynth::StructureId::Modaline, "Modaline"},
    {variasynth::StructureId::Phasine, "Phasine"},
    {variasynth::StructureId::Stringline, "Stringline"},
    {variasynth::StructureId::Glassine, "Glassine"},
};

variasynth::Program BenchmarkProgram(variasynth::StructureId id,
                                     float                   pan = 0.0f)
{
    switch(id)
    {
        case variasynth::StructureId::Invalid: break;

        case variasynth::StructureId::Modaline:
        {
            variasynth::ModalineProgram program;
            program.parameters.decay_seconds = 6.0f;
            program.parameters.pan           = pan;
            return variasynth::MakeProgram(program);
        }

        case variasynth::StructureId::Phasine:
        {
            variasynth::PhasineProgram program;
            program.parameters.sustain_level = 0.70f;
            program.parameters.level         = 0.45f;
            program.parameters.pan           = pan;
            return variasynth::MakeProgram(program);
        }

        case variasynth::StructureId::Stringline:
        {
            variasynth::StringlineProgram program;
            program.parameters.decay_seconds = 8.0f;
            program.parameters.pan           = pan;
            return variasynth::MakeProgram(program);
        }

        case variasynth::StructureId::Glassine:
        {
            variasynth::GlassineProgram program;
            program.parameters.level = 0.20f;
            program.parameters.pan   = pan;
            return variasynth::MakeProgram(program);
        }
    }

    variasynth::Program invalid;
    invalid.structure_id = variasynth::StructureId::Invalid;
    return invalid;
}

bool ConfigureSingleStructure(Engine& engine, variasynth::StructureId id)
{
    bool valid = true;
    for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
        valid = engine.SetProgram(part, BenchmarkProgram(id)) && valid;
    return valid;
}

bool ConfigureResponseFilteredSingleStructure(
    Engine& engine,
    variasynth::StructureId id,
    int8_t response_q7)
{
    bool valid = true;
    for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
    {
        auto program = BenchmarkProgram(id);
        program.output_filter.cutoff_hz = 1000.0f;
        program.output_filter.resonance = 1.0f;
        program.output_filter.response_q7 = response_q7;
        program.output_filter.bypass    = false;
        valid = engine.SetProgram(part, program) && valid;
    }
    return valid;
}

bool ConfigureFilteredSingleStructure(Engine& engine,
                                      variasynth::StructureId id)
{
    return ConfigureResponseFilteredSingleStructure(
        engine,
        id,
        variasynth::dsp::kLowpassOutputFilterResponseQ7);
}

bool ApplyBenchmarkTracking(Engine& engine)
{
    bool valid = true;
    for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
    {
        auto program = engine.PartProgram(part);
        program.output_filter.key_tracking_q15
            = (part & 1U) == 0U
                  ? variasynth::dsp::kMaximumOutputFilterTrackingQ15
                  : -variasynth::dsp::kMaximumOutputFilterTrackingQ15;
        valid = engine.SetProgram(part, program) && valid;
    }
    return valid;
}

bool ConfigureTrackedFilteredSingleStructure(
    Engine& engine,
    variasynth::StructureId id)
{
    return ConfigureFilteredSingleStructure(engine, id)
           && ApplyBenchmarkTracking(engine);
}

bool ConfigureContouredSingleStructure(Engine& engine,
                                       variasynth::StructureId id,
                                       float                   depth_octaves,
                                       int8_t response_q7
                                       = variasynth::dsp::kLowpassOutputFilterResponseQ7)
{
    bool valid = true;
    for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
    {
        auto program = BenchmarkProgram(id);
        program.output_filter.cutoff_hz
            = depth_octaves < 0.0f ? 4000.0f : 500.0f;
        program.output_filter.resonance       = 1.0f;
        program.output_filter.response_q7     = response_q7;
        program.output_filter.contour_octaves = depth_octaves;
        program.output_filter.contour_seconds = 4.0f;
        program.output_filter.bypass          = false;
        valid = engine.SetProgram(part, program) && valid;
    }
    return valid;
}

bool ConfigureTrackedContouredSingleStructure(
    Engine& engine,
    variasynth::StructureId id,
    float depth_octaves)
{
    return ConfigureContouredSingleStructure(engine, id, depth_octaves)
           && ApplyBenchmarkTracking(engine);
}

bool ConfigureMixedStructures(Engine& engine)
{
    bool valid = true;
    for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
    {
        valid = engine.SetProgram(
                    part,
                    BenchmarkProgram(
                        kStructures[part].id,
                        -0.60f + static_cast<float>(part) * 0.40f))
                && valid;
    }
    return valid;
}

bool ConfigureMixedComposition(Engine& engine)
{
    if(!ConfigureMixedStructures(engine))
        return false;
    bool valid = true;
    for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
    {
        auto program = engine.PartProgram(part);
        program.output_filter.cutoff_hz = 700.0f + 170.0f * part;
        program.output_filter.resonance = 0.35f;
        program.output_filter.contour_octaves
            = (part & 1U) == 0U ? 2.5f : -2.5f;
        program.output_filter.contour_seconds = 4.0f;
        program.output_filter.bypass          = false;
        valid = engine.SetProgram(part, program) && valid;
    }
    return valid;
}

bool ConfigureMaximumMotion(Engine& engine)
{
    engine.ControlChange(0U, 28U, 127U);
    engine.ControlChange(0U, 29U, 127U);
    engine.ControlChange(0U, 30U, 127U);
    const auto& target = engine.MotionState().TargetConfiguration();
    return target.mix == 0.5f && target.phase_increment == 178957U
           && target.depth_samples == 144.0f;
}

bool ConfigureGlassineMaximumMotion(Engine& engine)
{
    return ConfigureSingleStructure(
               engine, variasynth::StructureId::Glassine)
           && ConfigureMaximumMotion(engine);
}

bool ConfigureMixedMaximumMotion(Engine& engine)
{
    return ConfigureMixedStructures(engine)
           && ConfigureMaximumMotion(engine);
}

struct TrialResult
{
    double elapsed_nanoseconds = 0.0;
    float  checksum            = 0.0f;
    bool   valid               = true;
};

template <typename Configure>
TrialResult RunStableTrial(uint8_t   voice_count,
                           Configure&& configure,
                           uint32_t  timed_blocks = kTimedBlocks,
                           bool      process_cpu_time = false)
{
    double   elapsed_nanoseconds = 0.0;
    float    checksum            = 0.0f;
    bool     valid               = true;
    uint32_t completed_blocks    = 0U;
    while(completed_blocks < timed_blocks)
    {
        Storage storage;
        Engine  engine;
        engine.Init(static_cast<float>(kSampleRate), storage);
        valid = configure(engine) && valid;
        for(uint8_t index = 0U; index < voice_count; ++index)
        {
            const FixtureNote& note = kFixtureNotes[index];
            valid = engine.NoteOn(note.part, note.note, note.velocity)
                    && valid;
        }

        Frame block[kBlockFrames] = {};
        for(uint32_t index = 0U; index < kWarmupBlocks; ++index)
            engine.Render(block, kBlockFrames);

        const uint32_t segment_blocks = std::min(
            kMaximumStableBlocksPerActivation,
            timed_blocks - completed_blocks);
        const auto wall_started = std::chrono::steady_clock::now();
        const std::clock_t cpu_started = std::clock();
        for(uint32_t index = 0U; index < segment_blocks; ++index)
        {
            engine.Render(block, kBlockFrames);
            const uint32_t timed_index = completed_blocks + index;
            checksum += block[timed_index % kBlockFrames].left
                        + block[timed_index % kBlockFrames].right;
        }
        const std::clock_t cpu_stopped = std::clock();
        const auto wall_stopped = std::chrono::steady_clock::now();
        if(process_cpu_time)
            elapsed_nanoseconds
                += static_cast<double>(cpu_stopped - cpu_started)
                   * (1.0e9 / static_cast<double>(CLOCKS_PER_SEC));
        else
            elapsed_nanoseconds
                += std::chrono::duration<double, std::nano>(wall_stopped
                                                              - wall_started)
                       .count();
        valid = engine.Diagnostics().active_voices == voice_count && valid;
        completed_blocks += segment_blocks;
    }

    valid = valid && std::isfinite(checksum);
    return {elapsed_nanoseconds, checksum, valid};
}

TrialResult RunMovingControlTrial(variasynth::StructureId structure,
                                  uint8_t                  controller,
                                  bool                     start_filtered = false,
                                  float                    contour_octaves = 0.0f,
                                  bool                     tracked = false,
                                  int8_t response_q7
                                  = variasynth::dsp::kLowpassOutputFilterResponseQ7)
{
    static constexpr uint32_t kBlocksPerUpdate = 10U;
    static_assert(kTimedBlocks % kBlocksPerUpdate == 0U,
                  "timed blocks must contain complete automation windows");

    Storage storage;
    Engine  engine;
    engine.Init(static_cast<float>(kSampleRate), storage);
    bool valid = contour_octaves == 0.0f
                     ? ConfigureSingleStructure(engine, structure)
                     : ConfigureContouredSingleStructure(
                         engine,
                         structure,
                         contour_octaves,
                         response_q7);
    if(start_filtered && contour_octaves == 0.0f)
    {
        for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
            engine.ControlChange(part, 24U, 64U);
    }
    if(tracked)
        valid = ApplyBenchmarkTracking(engine) && valid;
    if(contour_octaves == 0.0f)
    {
        for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
        {
            auto program = engine.PartProgram(part);
            program.output_filter.response_q7 = response_q7;
            valid = engine.SetProgram(part, program) && valid;
        }
    }
    for(const FixtureNote& note : kFixtureNotes)
        valid = engine.NoteOn(note.part, note.note, note.velocity) && valid;

    Frame block[kBlockFrames] = {};
    for(uint32_t index = 0U; index < kWarmupBlocks; ++index)
        engine.Render(block, kBlockFrames);

    double elapsed_nanoseconds = 0.0;
    float  checksum            = 0.0f;
    const uint32_t cycle_count = kTimedBlocks / kBlocksPerUpdate;
    for(uint32_t cycle = 0U; cycle < cycle_count; ++cycle)
    {
        for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
        {
            uint8_t value = static_cast<uint8_t>(
                (cycle * 17U + static_cast<uint32_t>(part) * 29U)
                & 0x7fU);
            if(contour_octaves != 0.0f && controller == 24U
               && value == 127U)
                value = 126U;
            engine.ControlChange(part, controller, value);
        }

        const std::clock_t started = std::clock();
        for(uint32_t block_index = 0U; block_index < kBlocksPerUpdate;
            ++block_index)
        {
            engine.Render(block, kBlockFrames);
            const uint32_t timed_block
                = cycle * kBlocksPerUpdate + block_index;
            checksum += block[timed_block % kBlockFrames].left
                        + block[timed_block % kBlockFrames].right;
        }
        const std::clock_t stopped = std::clock();
        elapsed_nanoseconds
            += static_cast<double>(stopped - started)
               * (1.0e9 / static_cast<double>(CLOCKS_PER_SEC));
    }

    valid = valid && engine.Diagnostics().active_voices == Engine::kVoiceCount
            && std::isfinite(checksum);
    return {elapsed_nanoseconds, checksum, valid};
}

TrialResult RunMovingPressureTrial(
    variasynth::StructureId structure,
    uint32_t                timed_blocks = kTimedBlocks)
{
    static constexpr uint32_t kBlocksPerUpdate = 10U;
    if(timed_blocks == 0U || timed_blocks % kBlocksPerUpdate != 0U)
        return {0.0, 0.0f, false};

    Storage storage;
    Engine  engine;
    engine.Init(static_cast<float>(kSampleRate), storage);
    bool valid = ConfigureSingleStructure(engine, structure);
    for(const FixtureNote& note : kFixtureNotes)
        valid = engine.NoteOn(note.part, note.note, note.velocity) && valid;

    Frame block[kBlockFrames] = {};
    for(uint32_t index = 0U; index < kWarmupBlocks; ++index)
        engine.Render(block, kBlockFrames);

    double elapsed_nanoseconds = 0.0;
    float  checksum            = 0.0f;
    const uint32_t cycle_count = timed_blocks / kBlocksPerUpdate;
    for(uint32_t cycle = 0U; cycle < cycle_count; ++cycle)
    {
        for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
        {
            const uint8_t pressure = static_cast<uint8_t>(
                (cycle * 17U + static_cast<uint32_t>(part) * 29U)
                & 0x7fU);
            engine.ChannelPressure(part, pressure);
        }

        const std::clock_t started = std::clock();
        for(uint32_t block_index = 0U; block_index < kBlocksPerUpdate;
            ++block_index)
        {
            engine.Render(block, kBlockFrames);
            const uint32_t timed_block
                = cycle * kBlocksPerUpdate + block_index;
            checksum += block[timed_block % kBlockFrames].left
                        + block[timed_block % kBlockFrames].right;
        }
        const std::clock_t stopped = std::clock();
        elapsed_nanoseconds
            += static_cast<double>(stopped - started)
               * (1.0e9 / static_cast<double>(CLOCKS_PER_SEC));
    }

    valid = valid && engine.Diagnostics().active_voices == Engine::kVoiceCount
            && std::isfinite(checksum);
    return {elapsed_nanoseconds, checksum, valid};
}

TrialResult RunMixedMovingTrial()
{
    static constexpr uint32_t kBlocksPerUpdate = 10U;
    static_assert(kTimedBlocks % kBlocksPerUpdate == 0U,
                  "timed blocks must contain complete automation windows");

    Storage storage;
    Engine  engine;
    engine.Init(static_cast<float>(kSampleRate), storage);
    bool valid = ConfigureMixedComposition(engine);
    for(const FixtureNote& note : kFixtureNotes)
        valid = engine.NoteOn(note.part, note.note, note.velocity) && valid;

    Frame block[kBlockFrames] = {};
    for(uint32_t index = 0U; index < kWarmupBlocks; ++index)
        engine.Render(block, kBlockFrames);

    double elapsed_nanoseconds = 0.0;
    float  checksum            = 0.0f;
    const uint32_t cycle_count = kTimedBlocks / kBlocksPerUpdate;
    for(uint32_t cycle = 0U; cycle < cycle_count; ++cycle)
    {
        for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
        {
            const uint8_t pan
                = ((cycle + part) & 1U) == 0U ? 0U : 127U;
            const uint8_t level = static_cast<uint8_t>(
                24U + ((cycle * 11U + part * 31U) & 0x5fU));
            uint8_t cutoff = static_cast<uint8_t>(
                18U + ((cycle * 13U + part * 19U) & 0x5fU));
            if(cutoff == 127U)
                cutoff = 126U;
            const uint8_t resonance = static_cast<uint8_t>(
                (cycle * 17U + part * 29U) & 0x7fU);
            engine.ControlChange(part, 10U, pan);
            engine.ControlChange(part, 7U, level);
            engine.ControlChange(part, 24U, cutoff);
            engine.ControlChange(part, 25U, resonance);
        }

        const std::clock_t started = std::clock();
        for(uint32_t block_index = 0U; block_index < kBlocksPerUpdate;
            ++block_index)
        {
            engine.Render(block, kBlockFrames);
            const uint32_t timed_block
                = cycle * kBlocksPerUpdate + block_index;
            checksum += block[timed_block % kBlockFrames].left
                        + block[timed_block % kBlockFrames].right;
        }
        const std::clock_t stopped = std::clock();
        elapsed_nanoseconds
            += static_cast<double>(stopped - started)
               * (1.0e9 / static_cast<double>(CLOCKS_PER_SEC));
    }

    valid = valid && engine.Diagnostics().active_voices == Engine::kVoiceCount
            && std::isfinite(checksum);
    return {elapsed_nanoseconds, checksum, valid};
}

TrialResult RunMovingMotionTrial()
{
    static constexpr uint32_t kBlocksPerUpdate = 10U;
    static_assert(kTimedBlocks % kBlocksPerUpdate == 0U,
                  "timed blocks must contain complete automation windows");

    Storage storage;
    Engine  engine;
    engine.Init(static_cast<float>(kSampleRate), storage);
    bool valid = ConfigureMixedMaximumMotion(engine);
    for(const FixtureNote& note : kFixtureNotes)
        valid = engine.NoteOn(note.part, note.note, note.velocity) && valid;

    Frame block[kBlockFrames] = {};
    for(uint32_t index = 0U; index < kWarmupBlocks; ++index)
        engine.Render(block, kBlockFrames);

    double elapsed_nanoseconds = 0.0;
    float  checksum            = 0.0f;
    const uint32_t cycle_count = kTimedBlocks / kBlocksPerUpdate;
    for(uint32_t cycle = 0U; cycle < cycle_count; ++cycle)
    {
        const uint8_t part = static_cast<uint8_t>(cycle & 3U);
        const uint8_t mix
            = static_cast<uint8_t>(16U + ((cycle * 17U) & 0x6fU));
        const uint8_t rate
            = static_cast<uint8_t>((cycle * 29U + 11U) & 0x7fU);
        const uint8_t depth
            = static_cast<uint8_t>((cycle * 43U + 23U) & 0x7fU);
        engine.ControlChange(part, 28U, mix);
        engine.ControlChange(part, 29U, rate);
        engine.ControlChange(part, 30U, depth);

        const std::clock_t started = std::clock();
        for(uint32_t block_index = 0U; block_index < kBlocksPerUpdate;
            ++block_index)
        {
            engine.Render(block, kBlockFrames);
            const uint32_t timed_block
                = cycle * kBlocksPerUpdate + block_index;
            checksum += block[timed_block % kBlockFrames].left
                        + block[timed_block % kBlockFrames].right;
        }
        const std::clock_t stopped = std::clock();
        elapsed_nanoseconds
            += static_cast<double>(stopped - started)
               * (1.0e9 / static_cast<double>(CLOCKS_PER_SEC));
    }

    valid = valid && engine.Diagnostics().active_voices == Engine::kVoiceCount
            && std::isfinite(checksum);
    return {elapsed_nanoseconds, checksum, valid};
}

template <typename Trial>
float PrintTrials(const std::string& label,
                  Trial&&           trial,
                  bool&             valid,
                  uint32_t          timed_blocks = kTimedBlocks,
                  std::size_t       trial_count = kTrialCount)
{
    std::array<double, kTrialCount> timings = {};
    float                           checksum = 0.0f;
    if(trial_count == 0U || trial_count > kTrialCount)
    {
        valid = false;
        return checksum;
    }
    for(std::size_t index = 0U; index < trial_count; ++index)
    {
        const TrialResult result = trial();
        timings[index]           = result.elapsed_nanoseconds;
        checksum += result.checksum;
        valid = valid && result.valid;
    }

    std::sort(timings.begin(), timings.begin() + trial_count);
    const double median_nanoseconds = timings[trial_count / 2U];
    const double frames
        = static_cast<double>(timed_blocks) * kBlockFrames;
    std::cout << label << ": median " << median_nanoseconds / frames
              << " ns/frame; range " << timings.front() / frames << ".."
              << timings[trial_count - 1U] / frames << " ns/frame\n";
    return checksum;
}

} // namespace

int main(int argc, char** argv)
{
    const bool stable_only
        = argc == 2 && std::string(argv[1]) == "--stable-only";
    const bool paired_gate
        = argc == 2 && std::string(argv[1]) == "--paired-gate";
    const bool mixed_stable_gate
        = argc == 2 && std::string(argv[1]) == "--mixed-stable-gate";
    const bool pressure_gate_stable_first
        = argc == 2
          && std::string(argv[1])
                 == "--glassine-pressure-gate-stable-first";
    const bool pressure_gate_moving_first
        = argc == 2
          && std::string(argv[1])
                 == "--glassine-pressure-gate-moving-first";
    const bool glassine_pressure_gate_stable_only
        = argc == 2
          && std::string(argv[1])
                 == "--glassine-pressure-gate-stable-only";
    const bool glassine_pressure_gate_moving_only
        = argc == 2
          && std::string(argv[1])
                 == "--glassine-pressure-gate-moving-only";
    const bool phasine_pressure_gate_moving_only
        = argc == 2
          && std::string(argv[1])
                 == "--phasine-pressure-gate-moving-only";
    if(argc > 2
       || (argc == 2 && !stable_only && !paired_gate && !mixed_stable_gate
           && !pressure_gate_stable_first
           && !pressure_gate_moving_first
           && !glassine_pressure_gate_stable_only
           && !glassine_pressure_gate_moving_only
           && !phasine_pressure_gate_moving_only))
    {
        std::cerr
            << "usage: render_benchmark [--stable-only|--paired-gate|"
               "--mixed-stable-gate|"
               "--glassine-pressure-gate-stable-first|"
               "--glassine-pressure-gate-moving-first|"
               "--glassine-pressure-gate-stable-only|"
               "--glassine-pressure-gate-moving-only|"
               "--phasine-pressure-gate-moving-only]\n";
        return EXIT_FAILURE;
    }
    const uint32_t stable_timed_blocks
        = paired_gate ? kGateTimedBlocks : kTimedBlocks;
    const std::size_t stable_trial_count = paired_gate ? 1U : kTrialCount;
    constexpr uint8_t voice_counts[] = {1U, 4U, 8U};
    float             checksum       = 0.0f;
    bool              valid          = true;

    if(mixed_stable_gate)
    {
        checksum += PrintTrials(
            "mixed catalog 8 voices stable gate",
            []() {
                return RunStableTrial(Engine::kVoiceCount,
                                      ConfigureMixedStructures,
                                      kGateTimedBlocks,
                                      true);
            },
            valid,
            kGateTimedBlocks,
            1U);
        std::cout << std::setprecision(9) << "checksum: " << checksum
                  << '\n';
        return valid && std::isfinite(checksum) ? EXIT_SUCCESS
                                                : EXIT_FAILURE;
    }

    if(pressure_gate_stable_first || pressure_gate_moving_first
       || glassine_pressure_gate_stable_only
       || glassine_pressure_gate_moving_only
       || phasine_pressure_gate_moving_only)
    {
        const auto stable = []() {
            return RunStableTrial(
                Engine::kVoiceCount,
                [](Engine& engine) {
                    return ConfigureSingleStructure(
                        engine, variasynth::StructureId::Glassine);
                },
                kGateTimedBlocks,
                true);
        };
        const auto moving = []() {
            return RunMovingPressureTrial(
                variasynth::StructureId::Glassine, kGateTimedBlocks);
        };
        const auto phasine_moving = []() {
            return RunMovingPressureTrial(
                variasynth::StructureId::Phasine, kGateTimedBlocks);
        };
        const auto print_stable = [&]() {
            checksum += PrintTrials("Glassine pressure stable gate",
                                    stable,
                                    valid,
                                    kGateTimedBlocks,
                                    1U);
        };
        const auto print_moving = [&]() {
            checksum += PrintTrials("Glassine pressure moving gate",
                                    moving,
                                    valid,
                                    kGateTimedBlocks,
                                    1U);
        };
        const auto print_phasine_moving = [&]() {
            checksum += PrintTrials("Phasine pressure moving gate",
                                    phasine_moving,
                                    valid,
                                    kGateTimedBlocks,
                                    1U);
        };
        if(glassine_pressure_gate_stable_only)
            print_stable();
        else if(glassine_pressure_gate_moving_only)
            print_moving();
        else if(phasine_pressure_gate_moving_only)
            print_phasine_moving();
        else if(pressure_gate_stable_first)
        {
            print_stable();
            print_moving();
        }
        else
        {
            print_moving();
            print_stable();
        }
        std::cout << std::setprecision(9) << "checksum: " << checksum
                  << '\n';
        return valid && std::isfinite(checksum) ? EXIT_SUCCESS
                                                : EXIT_FAILURE;
    }

    std::cout << std::fixed << std::setprecision(3);
    for(const StructureSpec& structure : kStructures)
    {
        for(uint8_t voice_count : voice_counts)
        {
            const std::string label
                = std::string(structure.name) + " "
                  + std::to_string(static_cast<unsigned>(voice_count))
                  + " voices stable";
            checksum += PrintTrials(
                label,
                [&structure,
                 voice_count,
                 stable_timed_blocks]() {
                    return RunStableTrial(
                        voice_count,
                        [&structure](Engine& engine) {
                            return ConfigureSingleStructure(
                                engine, structure.id);
                        },
                        stable_timed_blocks,
                        true);
                },
                valid,
                stable_timed_blocks,
                stable_trial_count);
        }
    }

    checksum += PrintTrials(
        "mixed catalog 8 voices stable",
        [stable_timed_blocks]() {
            return RunStableTrial(Engine::kVoiceCount,
                                  ConfigureMixedStructures,
                                  stable_timed_blocks,
                                  true);
        },
        valid,
        stable_timed_blocks,
        stable_trial_count);
    checksum += PrintTrials(
        "mixed catalog 8 voices, filters/contours stable",
        [stable_timed_blocks]() {
            return RunStableTrial(Engine::kVoiceCount,
                                  ConfigureMixedComposition,
                                  stable_timed_blocks,
                                  true);
        },
        valid,
        stable_timed_blocks,
        stable_trial_count);
    checksum += PrintTrials(
        "Glassine 1 voice, maximum motion stable",
        [stable_timed_blocks]() {
            return RunStableTrial(1U,
                                  ConfigureGlassineMaximumMotion,
                                  stable_timed_blocks,
                                  true);
        },
        valid,
        stable_timed_blocks,
        stable_trial_count);
    checksum += PrintTrials(
        "mixed catalog 8 voices, maximum motion stable",
        [stable_timed_blocks]() {
            return RunStableTrial(Engine::kVoiceCount,
                                  ConfigureMixedMaximumMotion,
                                  stable_timed_blocks,
                                  true);
        },
        valid,
        stable_timed_blocks,
        stable_trial_count);
    if(stable_only || paired_gate)
    {
        std::cout << std::setprecision(9) << "checksum: " << checksum
                  << '\n';
        return valid && std::isfinite(checksum) ? EXIT_SUCCESS
                                                : EXIT_FAILURE;
    }
    checksum += PrintTrials(
        "Phasine 8 voices, CC 16 moving",
        []() {
            return RunMovingControlTrial(
                variasynth::StructureId::Phasine, 16U);
        },
        valid);
    checksum += PrintTrials(
        "Phasine 8 voices, Channel Pressure moving",
        []() {
            return RunMovingPressureTrial(
                variasynth::StructureId::Phasine);
        },
        valid);
    checksum += PrintTrials(
        "Glassine 8 voices, Channel Pressure moving",
        []() {
            return RunMovingPressureTrial(
                variasynth::StructureId::Glassine);
        },
        valid);
    checksum += PrintTrials(
        "Glassine 8 voices, CC 7 moving",
        []() {
            return RunMovingControlTrial(
                variasynth::StructureId::Glassine, 7U);
        },
        valid);
    checksum += PrintTrials(
        "Glassine 8 voices, CC 10 moving",
        []() {
            return RunMovingControlTrial(
                variasynth::StructureId::Glassine, 10U);
        },
        valid);
    checksum += PrintTrials(
        "Glassine 8 voices, filter stable",
        []() {
            return RunStableTrial(
                Engine::kVoiceCount,
                [](Engine& engine) {
                    return ConfigureFilteredSingleStructure(
                        engine, variasynth::StructureId::Glassine);
                });
        },
        valid);
    const struct
    {
        const char* label;
        int8_t      response_q7;
    } response_rows[] = {
        {"Glassine 8 voices, response negative-half stable", -64},
        {"Glassine 8 voices, response band stable",
         variasynth::dsp::kBandpassOutputFilterResponseQ7},
        {"Glassine 8 voices, response positive-half stable", 64},
        {"Glassine 8 voices, response high stable",
         variasynth::dsp::kHighpassOutputFilterResponseQ7},
    };
    for(const auto& response_row : response_rows)
    {
        checksum += PrintTrials(
            response_row.label,
            [&response_row]() {
                return RunStableTrial(
                    Engine::kVoiceCount,
                    [&response_row](Engine& engine) {
                        return ConfigureResponseFilteredSingleStructure(
                            engine,
                            variasynth::StructureId::Glassine,
                            response_row.response_q7);
                    });
            },
            valid);
    }
    checksum += PrintTrials(
        "Glassine 8 voices, tracked filter stable",
        []() {
            return RunStableTrial(
                Engine::kVoiceCount,
                [](Engine& engine) {
                    return ConfigureTrackedFilteredSingleStructure(
                        engine, variasynth::StructureId::Glassine);
                });
        },
        valid);
    checksum += PrintTrials(
        "Glassine 8 voices, positive contour",
        []() {
            return RunStableTrial(
                Engine::kVoiceCount,
                [](Engine& engine) {
                    return ConfigureContouredSingleStructure(
                        engine,
                        variasynth::StructureId::Glassine,
                        3.0f);
                });
        },
        valid);
    checksum += PrintTrials(
        "Glassine 8 voices, negative contour",
        []() {
            return RunStableTrial(
                Engine::kVoiceCount,
                [](Engine& engine) {
                    return ConfigureContouredSingleStructure(
                        engine,
                        variasynth::StructureId::Glassine,
                        -3.0f);
                });
        },
        valid);
    checksum += PrintTrials(
        "Glassine 8 voices, tracked positive contour stable",
        []() {
            return RunStableTrial(
                Engine::kVoiceCount,
                [](Engine& engine) {
                    return ConfigureTrackedContouredSingleStructure(
                        engine,
                        variasynth::StructureId::Glassine,
                        3.0f);
                });
        },
        valid);
    checksum += PrintTrials(
        "Glassine 8 voices, tracked negative contour stable",
        []() {
            return RunStableTrial(
                Engine::kVoiceCount,
                [](Engine& engine) {
                    return ConfigureTrackedContouredSingleStructure(
                        engine,
                        variasynth::StructureId::Glassine,
                        -3.0f);
                });
        },
        valid);
    checksum += PrintTrials(
        "Glassine 8 voices, CC 24 moving",
        []() {
            return RunMovingControlTrial(
                variasynth::StructureId::Glassine, 24U, true);
        },
        valid);
    checksum += PrintTrials(
        "Glassine 8 voices, CC 25 moving",
        []() {
            return RunMovingControlTrial(
                variasynth::StructureId::Glassine, 25U, true);
        },
        valid);
    checksum += PrintTrials(
        "Glassine 8 voices, tracked CC 24 moving",
        []() {
            return RunMovingControlTrial(
                variasynth::StructureId::Glassine,
                24U,
                true,
                0.0f,
                true);
        },
        valid);
    checksum += PrintTrials(
        "Glassine 8 voices, tracked CC 25 moving",
        []() {
            return RunMovingControlTrial(
                variasynth::StructureId::Glassine,
                25U,
                true,
                0.0f,
                true);
        },
        valid);
    checksum += PrintTrials(
        "Glassine 8 voices, band response + CC 24",
        []() {
            return RunMovingControlTrial(
                variasynth::StructureId::Glassine,
                24U,
                true,
                0.0f,
                false,
                variasynth::dsp::kBandpassOutputFilterResponseQ7);
        },
        valid);
    checksum += PrintTrials(
        "Glassine 8 voices, high response + CC 25",
        []() {
            return RunMovingControlTrial(
                variasynth::StructureId::Glassine,
                25U,
                true,
                0.0f,
                false,
                variasynth::dsp::kHighpassOutputFilterResponseQ7);
        },
        valid);
    checksum += PrintTrials(
        "Glassine 8 voices, positive contour + CC 24",
        []() {
            return RunMovingControlTrial(
                variasynth::StructureId::Glassine,
                24U,
                true,
                3.0f);
        },
        valid);
    checksum += PrintTrials(
        "Glassine 8 voices, negative contour + CC 25",
        []() {
            return RunMovingControlTrial(
                variasynth::StructureId::Glassine,
                25U,
                true,
                -3.0f);
        },
        valid);
    checksum += PrintTrials(
        "Glassine 8 voices, positive contour + response positive-half",
        []() {
            return RunMovingControlTrial(
                variasynth::StructureId::Glassine,
                24U,
                true,
                3.0f,
                false,
                64);
        },
        valid);
    checksum += PrintTrials(
        "Glassine 8 voices, negative contour + response negative-half",
        []() {
            return RunMovingControlTrial(
                variasynth::StructureId::Glassine,
                25U,
                true,
                -3.0f,
                false,
                -64);
        },
        valid);
    checksum += PrintTrials(
        "Glassine 8 voices, tracked positive contour + CC 24",
        []() {
            return RunMovingControlTrial(
                variasynth::StructureId::Glassine,
                24U,
                true,
                3.0f,
                true);
        },
        valid);
    checksum += PrintTrials(
        "Glassine 8 voices, tracked negative contour + CC 25",
        []() {
            return RunMovingControlTrial(
                variasynth::StructureId::Glassine,
                25U,
                true,
                -3.0f,
                true);
        },
        valid);
    checksum += PrintTrials(
        "mixed 8 voices, pan/filter/level moving",
        []() { return RunMixedMovingTrial(); },
        valid);
    checksum += PrintTrials(
        "mixed 8 voices, motion mix/rate/depth moving",
        []() { return RunMovingMotionTrial(); },
        valid);

    std::cout << std::setprecision(9) << "checksum: " << checksum << '\n';
    return valid && std::isfinite(checksum) ? EXIT_SUCCESS : EXIT_FAILURE;
}
