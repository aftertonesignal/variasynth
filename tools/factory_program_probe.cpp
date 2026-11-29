#include "engine/engine.hpp"
#include "engine/factory_defaults.hpp"
#include "factory_library_content.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <string>

namespace
{

constexpr uint32_t    kSampleRate           = 48000U;
constexpr std::size_t kBlockFrames          = 48U;
constexpr uint32_t    kLeadFrames           = kSampleRate / 4U;
constexpr uint32_t    kNoteOffFrames        = kSampleRate;
constexpr uint32_t    kMeasurementFrames    = 3U * kSampleRate;
constexpr uint32_t    kMaximumCleanupFrames = 10U * kSampleRate;
constexpr float       kLimiterThreshold     = 0.92f;
constexpr float       kMaximumStep          = 0.10f;
constexpr uint8_t     kFactoryProgramCount  = 8U;

using Engine  = variasynth::Engine;
using Frame   = variasynth::StereoFrame;
using Program = variasynth::Program;
using Storage = variasynth::EngineStorage;

struct FixtureNote
{
    uint8_t part;
    uint8_t note;
    uint8_t velocity;
};

constexpr FixtureNote kOneVoiceNotes[] = {
    {0U, 60U, 112U},
    {1U, 43U, 118U},
    {2U, 67U, 108U},
    {3U, 72U, 104U},
};

constexpr FixtureNote kEightVoiceNotes[] = {
    {0U, 48U, 104U},
    {1U, 36U, 107U},
    {2U, 67U, 110U},
    {3U, 72U, 113U},
    {0U, 60U, 104U},
    {1U, 43U, 107U},
    {2U, 74U, 110U},
    {3U, 79U, 113U},
};

struct FactoryProgramSpec
{
    const char* name;
    variasynth::StructureId structure;
    Program (*make)();
};

constexpr FactoryProgramSpec kFactoryPrograms[] = {
    {"Rainplate", variasynth::StructureId::Modaline,
     &variasynth::MakeRainplateFactoryProgram},
    {"Tautwire", variasynth::StructureId::Stringline,
     &variasynth::MakeTautwireFactoryProgram},
    {"Prism Knock", variasynth::StructureId::Phasine,
     &variasynth::MakePrismKnockFactoryProgram},
    {"Frostbow", variasynth::StructureId::Glassine,
     &variasynth::MakeFrostbowFactoryProgram},
    {"Clay Knock", variasynth::StructureId::Modaline,
     &variasynth::controller::MakeClayKnockFactoryProgram},
    {"Low Loom", variasynth::StructureId::Stringline,
     &variasynth::controller::MakeLowLoomFactoryProgram},
    {"Arc Bloom", variasynth::StructureId::Phasine,
     &variasynth::controller::MakeArcBloomFactoryProgram},
    {"Rosin Current", variasynth::StructureId::Glassine,
     &variasynth::controller::MakeRosinCurrentFactoryProgram},
};

static_assert(sizeof(kFactoryPrograms) / sizeof(kFactoryPrograms[0])
                  == kFactoryProgramCount,
              "factory probe catalog count drifted");

uint8_t StructureFixtureIndex(variasynth::StructureId structure)
{
    switch(structure)
    {
        case variasynth::StructureId::Modaline: return 0U;
        case variasynth::StructureId::Stringline: return 1U;
        case variasynth::StructureId::Phasine: return 2U;
        case variasynth::StructureId::Glassine: return 3U;
        case variasynth::StructureId::Invalid: return 0U;
    }
    return 0U;
}

struct Measurement
{
    double   square_sum           = 0.0;
    float    peak                 = 0.0f;
    uint64_t limiter_samples      = 0U;
    uint64_t nonfinite_samples    = 0U;
    uint64_t hash                 = 1469598103934665603ULL;
    uint32_t started_voices       = 0U;
    uint32_t cleanup_frames       = 0U;
    float    maximum_output_step  = 0.0f;
    float    cleanup_final_peak   = 0.0f;
    uint32_t cleanup_final_voices = 0U;
    bool     selected_structure   = false;
    bool     returned_to_zero     = false;
    bool     valid                = false;
};

void HashFloat(float sample, uint64_t& hash)
{
    uint32_t bits = 0U;
    static_assert(sizeof(bits) == sizeof(sample),
                  "factory probe hashes exact float words");
    std::memcpy(&bits, &sample, sizeof(bits));
    hash ^= static_cast<uint64_t>(bits);
    hash *= 1099511628211ULL;
}

void Accumulate(float sample, Measurement& measurement)
{
    HashFloat(sample, measurement.hash);
    if(!std::isfinite(sample))
    {
        ++measurement.nonfinite_samples;
        return;
    }

    const float magnitude = std::fabs(sample);
    measurement.peak      = std::max(measurement.peak, magnitude);
    measurement.square_sum
        += static_cast<double>(sample) * static_cast<double>(sample);
    if(magnitude >= kLimiterThreshold)
        ++measurement.limiter_samples;
}

bool Silent(const Frame* frames, std::size_t count)
{
    for(std::size_t index = 0U; index < count; ++index)
    {
        if(frames[index].left != 0.0f || frames[index].right != 0.0f)
            return false;
    }
    return true;
}

void RenderFrames(Engine& engine,
                  uint32_t frame_count,
                  Measurement* measurement)
{
    Frame block[kBlockFrames] = {};
    while(frame_count != 0U)
    {
        const std::size_t current
            = std::min<std::size_t>(frame_count, kBlockFrames);
        engine.Render(block, current);
        if(measurement != nullptr)
        {
            for(std::size_t frame = 0U; frame < current; ++frame)
            {
                Accumulate(block[frame].left, *measurement);
                Accumulate(block[frame].right, *measurement);
            }
        }
        frame_count -= static_cast<uint32_t>(current);
    }
}

uint32_t CleanupToExactZero(Engine& engine,
                            bool*   exact_zero,
                            float*  final_peak,
                            uint32_t* final_voices)
{
    for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
        engine.AllNotesOff(part);

    Frame    block[kBlockFrames] = {};
    uint32_t rendered            = 0U;
    bool     silent              = false;
    while(rendered < kMaximumCleanupFrames)
    {
        engine.Render(block, kBlockFrames);
        rendered += static_cast<uint32_t>(kBlockFrames);
        silent = engine.Diagnostics().active_voices == 0U
                 && Silent(block, kBlockFrames);
        if(silent)
            break;
    }
    *final_peak = 0.0f;
    for(const auto& frame : block)
    {
        *final_peak = std::max(
            *final_peak,
            std::max(std::fabs(frame.left), std::fabs(frame.right)));
    }
    *final_voices = engine.Diagnostics().active_voices;
    *exact_zero = silent && engine.Diagnostics().active_voices == 0U;
    return rendered;
}

Measurement RunFixture(uint8_t program_index,
                       bool    eight_voices,
                       const variasynth::PerformanceState* performance,
                       int8_t contribution_part)
{
    Storage storage;
    Engine  engine;
    engine.Init(static_cast<float>(kSampleRate), storage);

    bool valid = true;
    if(performance == nullptr)
    {
        const Program program = kFactoryPrograms[program_index].make();
        for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
            valid = engine.SetProgram(part, program) && valid;
    }
    else
    {
        for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
            valid = engine.SetProgram(part, performance->programs[part])
                    && valid;
    }

    RenderFrames(engine, kLeadFrames, nullptr);

    std::array<FixtureNote, 8U> notes = {};
    std::size_t note_count            = 0U;
    if(contribution_part >= 0 && contribution_part < 4)
    {
        const auto part = static_cast<uint8_t>(contribution_part);
        notes[0U] = kEightVoiceNotes[part];
        notes[1U] = kEightVoiceNotes[part + 4U];
        note_count = 2U;
    }
    else if(eight_voices || performance != nullptr)
    {
        std::copy(std::begin(kEightVoiceNotes),
                  std::end(kEightVoiceNotes),
                  notes.begin());
        note_count = notes.size();
    }
    else
    {
        notes[0U] = kOneVoiceNotes[StructureFixtureIndex(
            kFactoryPrograms[program_index].structure)];
        note_count = 1U;
    }

    for(std::size_t index = 0U; index < note_count; ++index)
        valid = engine.NoteOn(
                    notes[index].part, notes[index].note, notes[index].velocity)
                && valid;

    Measurement measurement;
    measurement.started_voices = engine.Diagnostics().active_voices;
    measurement.selected_structure
        = measurement.started_voices == note_count;
    for(std::size_t index = 0U; index < Engine::kVoiceCount; ++index)
    {
        const auto voice = engine.Voice(index);
        if(!voice.active)
            continue;
        const auto expected
            = performance != nullptr
                  ? performance->programs[voice.part].structure_id
                  : kFactoryPrograms[program_index].structure;
        measurement.selected_structure
            = measurement.selected_structure
              && voice.structure == expected
              && voice.rendering_structure == expected;
    }

    RenderFrames(engine, kNoteOffFrames, &measurement);
    for(std::size_t index = 0U; index < note_count; ++index)
        engine.NoteOff(notes[index].part, notes[index].note);
    RenderFrames(engine,
                 kMeasurementFrames - kNoteOffFrames,
                 &measurement);

    measurement.cleanup_frames
        = CleanupToExactZero(engine,
                             &measurement.returned_to_zero,
                             &measurement.cleanup_final_peak,
                             &measurement.cleanup_final_voices);
    measurement.maximum_output_step
        = engine.Diagnostics().maximum_output_step_hold;
    measurement.valid = valid && measurement.selected_structure
                        && measurement.returned_to_zero
                        && measurement.nonfinite_samples == 0U
                        && measurement.limiter_samples == 0U
                        && measurement.peak > 1.0e-6f
                        && measurement.peak < kLimiterThreshold
                        && measurement.maximum_output_step <= kMaximumStep;
    return measurement;
}

bool SameMeasurement(const Measurement& first, const Measurement& second)
{
    return first.square_sum == second.square_sum
           && first.peak == second.peak
           && first.limiter_samples == second.limiter_samples
           && first.nonfinite_samples == second.nonfinite_samples
           && first.hash == second.hash
           && first.started_voices == second.started_voices
           && first.cleanup_frames == second.cleanup_frames
           && first.maximum_output_step == second.maximum_output_step
           && first.cleanup_final_peak == second.cleanup_final_peak
           && first.cleanup_final_voices == second.cleanup_final_voices
           && first.selected_structure == second.selected_structure
           && first.returned_to_zero == second.returned_to_zero
           && first.valid == second.valid;
}

double Rms(const Measurement& measurement)
{
    return std::sqrt(
        measurement.square_sum
        / static_cast<double>(2U * kMeasurementFrames));
}

void PrintMeasurement(const char* label, const Measurement& measurement)
{
    std::cout << label
              << " voices=" << measurement.started_voices
              << " peak=" << measurement.peak
              << " rms=" << Rms(measurement)
              << " max_step=" << measurement.maximum_output_step
              << " limiter_samples=" << measurement.limiter_samples
              << " nonfinite=" << measurement.nonfinite_samples
              << " cleanup_frames=" << measurement.cleanup_frames
              << " cleanup_final_peak=" << std::scientific
              << measurement.cleanup_final_peak << std::fixed
              << " cleanup_final_class="
              << std::fpclassify(measurement.cleanup_final_peak)
              << " cleanup_final_voices="
              << measurement.cleanup_final_voices
              << " final_zero=" << (measurement.returned_to_zero ? 1 : 0)
              << " selected=" << (measurement.selected_structure ? 1 : 0)
              << " hash=0x" << std::hex << measurement.hash << std::dec
              << " pass=" << (measurement.valid ? 1 : 0) << '\n';
}

bool RunPerformanceGate(const char*                         name,
                        const variasynth::PerformanceState& performance,
                        uint8_t                             program_offset)
{
    bool valid = true;
    const Measurement mixed
        = RunFixture(0U, true, &performance, -1);
    const Measurement mixed_repeated
        = RunFixture(0U, true, &performance, -1);
    const std::string mixed_label = std::string(name) + " Performance";
    PrintMeasurement(mixed_label.c_str(), mixed);
    const bool mixed_deterministic = SameMeasurement(mixed, mixed_repeated);
    std::cout << "  deterministic=" << (mixed_deterministic ? 1 : 0)
              << '\n';
    valid = mixed.valid && mixed_repeated.valid && mixed_deterministic;

    std::array<double, 4U> contribution_rms = {};
    for(uint8_t part = 0U; part < 4U; ++part)
    {
        const Measurement contribution
            = RunFixture(0U, false, &performance,
                         static_cast<int8_t>(part));
        const Measurement repeated
            = RunFixture(0U, false, &performance,
                         static_cast<int8_t>(part));
        const std::string label
            = std::string(kFactoryPrograms[program_offset + part].name)
              + " mixed contribution";
        PrintMeasurement(label.c_str(), contribution);
        const bool deterministic = SameMeasurement(contribution, repeated);
        valid = contribution.valid && repeated.valid && deterministic && valid;
        contribution_rms[part] = Rms(contribution);
    }

    auto sorted_rms = contribution_rms;
    std::sort(sorted_rms.begin(), sorted_rms.end());
    const double median = 0.5 * (sorted_rms[1U] + sorted_rms[2U]);
    bool contribution_pass = median > 0.0 && std::isfinite(median);
    for(uint8_t part = 0U; part < 4U; ++part)
    {
        const double relative_db
            = contribution_pass
                  ? 20.0 * std::log10(contribution_rms[part] / median)
                  : -std::numeric_limits<double>::infinity();
        const bool part_pass
            = std::isfinite(relative_db) && relative_db >= -18.0
              && relative_db <= 12.0;
        contribution_pass = part_pass && contribution_pass;
        std::cout << kFactoryPrograms[program_offset + part].name
                  << " relative_to_median_db=" << relative_db
                  << " pass=" << (part_pass ? 1 : 0) << '\n';
    }
    std::cout << name << " contribution_spread_pass="
              << (contribution_pass ? 1 : 0) << '\n';
    return contribution_pass && valid;
}

} // namespace

int main()
{
    std::cout << std::fixed << std::setprecision(9);
    bool valid = true;
    std::array<uint64_t, kFactoryProgramCount> one_voice_hashes = {};
    std::array<uint64_t, kFactoryProgramCount> eight_voice_hashes = {};

    for(uint8_t program = 0U; program < kFactoryProgramCount; ++program)
    {
        const Measurement first
            = RunFixture(program, false, nullptr, -1);
        const Measurement repeated
            = RunFixture(program, false, nullptr, -1);
        PrintMeasurement(kFactoryPrograms[program].name, first);
        const bool deterministic = SameMeasurement(first, repeated);
        std::cout << "  deterministic=" << (deterministic ? 1 : 0) << '\n';
        valid = first.valid && repeated.valid && deterministic && valid;
        one_voice_hashes[program] = first.hash;
    }

    for(uint8_t program = 0U; program < kFactoryProgramCount; ++program)
    {
        const Measurement first
            = RunFixture(program, true, nullptr, -1);
        const Measurement repeated
            = RunFixture(program, true, nullptr, -1);
        const std::string label
            = std::string(kFactoryPrograms[program].name) + " eight";
        PrintMeasurement(label.c_str(), first);
        const bool deterministic = SameMeasurement(first, repeated);
        std::cout << "  deterministic=" << (deterministic ? 1 : 0) << '\n';
        valid = first.valid && repeated.valid && deterministic && valid;
        eight_voice_hashes[program] = first.hash;
    }

    bool hashes_distinct = true;
    for(uint8_t first = 0U; first < kFactoryProgramCount; ++first)
    {
        for(uint8_t second = static_cast<uint8_t>(first + 1U);
            second < kFactoryProgramCount;
            ++second)
        {
            hashes_distinct
                = hashes_distinct
                  && one_voice_hashes[first] != one_voice_hashes[second]
                  && eight_voice_hashes[first] != eight_voice_hashes[second];
        }
    }
    std::cout << "distinct_program_hashes=" << (hashes_distinct ? 1 : 0)
              << '\n';
    valid = hashes_distinct && valid;

    const auto factory_performance
        = variasynth::controller::MakeFactoryPerformance();
    valid = RunPerformanceGate("Factory", factory_performance, 0U) && valid;
    const auto counterform
        = variasynth::controller::MakeCounterformFactoryPerformance();
    valid = RunPerformanceGate("Counterform", counterform, 4U) && valid;

    std::cout << "factory_program_gate=" << (valid ? "PASS" : "FAIL")
              << '\n';
    return valid ? EXIT_SUCCESS : EXIT_FAILURE;
}
