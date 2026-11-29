// Splits catalog note preparation from prepared voice activation.
//
// The complete callback benchmark showed a pending Stringline recipient cost
// but did not make fresh Stringline event application the catalog outlier. This
// narrower control measures raw-to-prepared derivation, prepared activation,
// and the exact eight-line zeroing operation separately over the same 256
// independent 32 KiB pools.
//
// Host timings establish causality only. They do not predict Cortex-M7 load or
// replace Seed 1's CC 98, CC 100, and CC 103 gates.

#include "engine/voice_slot.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>

namespace
{

constexpr float       kSampleRate    = 48000.0f;
constexpr std::size_t kBoundaryCount = 256U;
constexpr std::size_t kVoiceCount    = 8U;
constexpr std::size_t kWarmupTrials  = 2U;
constexpr std::size_t kTrialCount    = 7U;
constexpr std::size_t kCheckFrames   = 48U;
constexpr std::size_t kStartupRenderFrames = 1024U;
constexpr std::size_t kSteadyWarmupFrames  = 1024U;
constexpr std::size_t kSteadyRenderFrames  = 4096U;

struct Note
{
    uint8_t part;
    uint8_t note;
    uint8_t velocity;
};

constexpr Note kNotes[kVoiceCount] = {
    {0U, 48U, 104U},
    {0U, 60U, 104U},
    {1U, 36U, 107U},
    {1U, 43U, 107U},
    {2U, 67U, 110U},
    {2U, 74U, 110U},
    {3U, 72U, 113U},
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

variasynth::Program MakeProgram(variasynth::StructureId id)
{
    switch(id)
    {
        case variasynth::StructureId::Invalid: break;
        case variasynth::StructureId::Modaline:
            return variasynth::MakeProgram(variasynth::ModalineProgram{});
        case variasynth::StructureId::Phasine:
            return variasynth::MakeProgram(variasynth::PhasineProgram{});
        case variasynth::StructureId::Stringline:
            return variasynth::MakeProgram(variasynth::StringlineProgram{});
        case variasynth::StructureId::Glassine:
            return variasynth::MakeProgram(variasynth::GlassineProgram{});
    }

    std::cerr << "Unsupported Structure in activation breakdown\n";
    std::exit(EXIT_FAILURE);
}

struct SplitFixture
{
    std::array<variasynth::StringlineDelayLine, kVoiceCount> delay_lines = {};
    std::array<variasynth::VoiceSlot, kVoiceCount>   voices;
    std::array<variasynth::PreparedVoiceStart, kVoiceCount>  prepared;
};

std::array<SplitFixture, kBoundaryCount> split_fixtures;
std::array<std::array<variasynth::StringlineDelayLine, kVoiceCount>,
           kBoundaryCount>
    zero_pools;
variasynth::dsp::SineTable sine_table;

float PitchBendFor(std::size_t boundary, std::size_t voice)
{
    const int32_t step = static_cast<int32_t>((boundary * 7U + voice * 3U) % 17U)
                         - 8;
    return static_cast<float>(step) * (1.0f / 64.0f);
}

bool InitializeVoices()
{
    for(SplitFixture& fixture : split_fixtures)
    {
        for(std::size_t voice = 0U; voice < kVoiceCount; ++voice)
            fixture.voices[voice].Init(
                kSampleRate, &sine_table, fixture.delay_lines[voice]);
    }
    return true;
}

double ConsumePrepared(const StructureSpec& structure)
{
    double checksum = 0.0;
    for(std::size_t boundary = 0U; boundary < kBoundaryCount; ++boundary)
    {
        SplitFixture& fixture = split_fixtures[boundary];
        for(std::size_t voice = 0U; voice < kVoiceCount; ++voice)
        {
            const Note& note = kNotes[voice];
            if(!fixture.voices[voice].Start(
                   note.part,
                   note.note,
                   static_cast<uint64_t>(voice + 1U),
                   fixture.prepared[voice]))
                return std::numeric_limits<double>::quiet_NaN();

            for(std::size_t frame = 0U; frame < kCheckFrames; ++frame)
            {
                const auto output = fixture.voices[voice].Process();
                checksum += static_cast<double>(output.left + output.right);
            }
            if(fixture.voices[voice].Structure() != structure.id)
                return std::numeric_limits<double>::quiet_NaN();
        }
    }
    return checksum;
}

struct TrialResult
{
    double nanoseconds = 0.0;
    double checksum    = 0.0;
    bool   valid       = true;
};

TrialResult RunPreparation(const StructureSpec& structure)
{
    InitializeVoices();
    const variasynth::Program program = MakeProgram(structure.id);
    bool                      valid   = true;

    const auto started = std::chrono::steady_clock::now();
    for(std::size_t boundary = 0U; boundary < kBoundaryCount; ++boundary)
    {
        SplitFixture& fixture = split_fixtures[boundary];
        for(std::size_t voice = 0U; voice < kVoiceCount; ++voice)
        {
            const Note& note = kNotes[voice];
            valid = variasynth::TryPrepareVoiceStart(
                        program,
                        note.note,
                        note.velocity,
                        PitchBendFor(boundary, voice),
                        kSampleRate,
                        &fixture.prepared[voice])
                    && valid;
        }
    }
    const auto stopped = std::chrono::steady_clock::now();

    const double checksum = ConsumePrepared(structure);
    return {
        std::chrono::duration<double, std::nano>(stopped - started).count()
            / static_cast<double>(kBoundaryCount),
        checksum,
        valid && std::isfinite(checksum),
    };
}

bool PrepareBeforeActivation(const StructureSpec& structure)
{
    InitializeVoices();
    const variasynth::Program program = MakeProgram(structure.id);
    bool                      valid   = true;
    for(std::size_t boundary = 0U; boundary < kBoundaryCount; ++boundary)
    {
        SplitFixture& fixture = split_fixtures[boundary];
        for(std::size_t voice = 0U; voice < kVoiceCount; ++voice)
        {
            const Note& note = kNotes[voice];
            valid = variasynth::TryPrepareVoiceStart(
                        program,
                        note.note,
                        note.velocity,
                        PitchBendFor(boundary, voice),
                        kSampleRate,
                        &fixture.prepared[voice])
                    && valid;
        }
    }
    return valid;
}

TrialResult RunActivation(const StructureSpec& structure)
{
    bool valid = PrepareBeforeActivation(structure);

    const auto started = std::chrono::steady_clock::now();
    for(std::size_t boundary = 0U; boundary < kBoundaryCount; ++boundary)
    {
        SplitFixture& fixture = split_fixtures[boundary];
        for(std::size_t voice = 0U; voice < kVoiceCount; ++voice)
        {
            const Note& note = kNotes[voice];
            valid = fixture.voices[voice].Start(
                        note.part,
                        note.note,
                        static_cast<uint64_t>(voice + 1U),
                        fixture.prepared[voice])
                    && valid;
        }
    }
    const auto stopped = std::chrono::steady_clock::now();

    double checksum = 0.0;
    for(const SplitFixture& fixture : split_fixtures)
    {
        for(std::size_t voice = 0U; voice < kVoiceCount; ++voice)
        {
            valid = fixture.voices[voice].IsActive()
                    && fixture.voices[voice].Structure() == structure.id
                    && valid;
        }
    }
    for(SplitFixture& fixture : split_fixtures)
    {
        for(auto& voice : fixture.voices)
        {
            for(std::size_t frame = 0U; frame < kCheckFrames; ++frame)
            {
                const auto output = voice.Process();
                checksum += static_cast<double>(output.left + output.right);
            }
        }
    }

    return {
        std::chrono::duration<double, std::nano>(stopped - started).count()
            / static_cast<double>(kBoundaryCount),
        checksum,
        valid && std::isfinite(checksum),
    };
}

TrialResult RunZeroPool(const StructureSpec&)
{
    for(std::size_t boundary = 0U; boundary < kBoundaryCount; ++boundary)
    {
        for(std::size_t voice = 0U; voice < kVoiceCount; ++voice)
        {
            auto& line = zero_pools[boundary][voice];
            for(std::size_t sample = 0U; sample < line.size(); ++sample)
            {
                line[sample]
                    = 1.0f
                      + static_cast<float>((boundary + voice + sample) & 7U)
                            * 0.015625f;
            }
        }
    }

    const auto started = std::chrono::steady_clock::now();
    for(auto& pool : zero_pools)
    {
        for(auto& line : pool)
            line.fill(0.0f);
    }
    const auto stopped = std::chrono::steady_clock::now();

    double checksum = 0.0;
    bool   valid    = true;
    for(const auto& pool : zero_pools)
    {
        for(const auto& line : pool)
        {
            for(const float sample : line)
            {
                checksum += static_cast<double>(sample);
                valid = sample == 0.0f && valid;
            }
        }
    }

    return {
        std::chrono::duration<double, std::nano>(stopped - started).count()
            / static_cast<double>(kBoundaryCount),
        checksum,
        valid,
    };
}

using TrialFunction = TrialResult (*)(const StructureSpec&);

void Report(const char*          operation,
            const StructureSpec& structure,
            TrialFunction        run,
            bool&                valid)
{
    for(std::size_t warmup = 0U; warmup < kWarmupTrials; ++warmup)
        valid = run(structure).valid && valid;

    std::array<double, kTrialCount> timings = {};
    double                          checksum = 0.0;
    for(std::size_t trial = 0U; trial < kTrialCount; ++trial)
    {
        const TrialResult result = run(structure);
        timings[trial]           = result.nanoseconds;
        checksum += result.checksum;
        valid = result.valid && valid;
    }
    std::sort(timings.begin(), timings.end());

    std::cout << std::setw(10) << std::left << operation << std::setw(11)
              << structure.name << std::right << " p50 " << std::setw(9)
              << timings[kTrialCount / 2U] << " ns (" << timings.front()
              << ".." << timings.back() << "); checksum "
              << std::setprecision(6) << checksum << '\n'
              << std::setprecision(3);
}

TrialResult RunStringlineRender(std::size_t warmup_frames,
                                std::size_t timed_frames)
{
    const StructureSpec stringline = {variasynth::StructureId::Stringline,
                                      "Stringline"};
    bool valid = PrepareBeforeActivation(stringline);
    for(std::size_t boundary = 0U; boundary < kBoundaryCount; ++boundary)
    {
        SplitFixture& fixture = split_fixtures[boundary];
        for(std::size_t voice = 0U; voice < kVoiceCount; ++voice)
        {
            const Note& note = kNotes[voice];
            valid = fixture.voices[voice].Start(
                        note.part,
                        note.note,
                        static_cast<uint64_t>(voice + 1U),
                        fixture.prepared[voice])
                    && valid;
        }
    }

    double checksum = 0.0;
    for(SplitFixture& fixture : split_fixtures)
    {
        for(auto& voice : fixture.voices)
        {
            for(std::size_t frame = 0U; frame < warmup_frames; ++frame)
            {
                const auto output = voice.Process();
                checksum += static_cast<double>(output.left + output.right);
            }
        }
    }

    const auto started = std::chrono::steady_clock::now();
    for(SplitFixture& fixture : split_fixtures)
    {
        for(auto& voice : fixture.voices)
        {
            for(std::size_t frame = 0U; frame < timed_frames; ++frame)
            {
                const auto output = voice.Process();
                checksum += static_cast<double>(output.left + output.right);
            }
        }
    }
    const auto stopped = std::chrono::steady_clock::now();

    for(const SplitFixture& fixture : split_fixtures)
    {
        for(const auto& voice : fixture.voices)
            valid = voice.IsActive() && valid;
    }

    return {
        std::chrono::duration<double, std::nano>(stopped - started).count()
            / static_cast<double>(kBoundaryCount * kVoiceCount * timed_frames),
        checksum,
        valid && std::isfinite(checksum),
    };
}

TrialResult RunStartupRender(const StructureSpec&)
{
    return RunStringlineRender(0U, kStartupRenderFrames);
}

TrialResult RunSteadyRender(const StructureSpec&)
{
    return RunStringlineRender(kSteadyWarmupFrames, kSteadyRenderFrames);
}

} // namespace

int main()
{
    sine_table.Init();
    bool valid = true;
    std::cout << std::fixed << std::setprecision(3)
              << "Catalog activation breakdown: " << kBoundaryCount
              << " eight-voice boundaries/trial, " << kTrialCount
              << " measured trials\n";

    for(const StructureSpec& structure : kStructures)
        Report("prepare", structure, RunPreparation, valid);
    for(const StructureSpec& structure : kStructures)
        Report("activate", structure, RunActivation, valid);

    const StructureSpec zero_spec = {variasynth::StructureId::Stringline,
                                     "32KiB-zero"};
    Report("control", zero_spec, RunZeroPool, valid);
    const StructureSpec stringline = {variasynth::StructureId::Stringline,
                                      "Stringline"};
    Report("startup", stringline, RunStartupRender, valid);
    Report("steady", stringline, RunSteadyRender, valid);
    return valid ? EXIT_SUCCESS : EXIT_FAILURE;
}
