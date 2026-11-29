// Isolates the fixed 48-sample incompatible-transition cost around Stringline.
//
// Stringline owns a 1,024-float delay line. Start clears it once, Stop leaves
// inactive contents resident, and a pending start commits from
// VoiceSlot::Process. These timings compare otherwise identical
// transition shapes so that one render-reachable activation clear is visible.
//
// Host timings do not transfer to the Cortex-M7. This tool is a causal screen;
// the accepted render and callback gates remain CC 103 and CC 100 on Seed 1.

#include "engine/voice_slot.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>

namespace
{

constexpr float       kSampleRate       = 48000.0f;
constexpr std::size_t kTransitionFrames = 48U;
constexpr std::size_t kIterations       = 8192U;

struct StructureSpec
{
    variasynth::StructureId id;
    const char*              name;
};

constexpr StructureSpec kModaline = {
    variasynth::StructureId::Modaline,
    "Modaline",
};
constexpr StructureSpec kStringline = {
    variasynth::StructureId::Stringline,
    "Stringline",
};

variasynth::Program MakeProgram(const StructureSpec& structure)
{
    if(structure.id == variasynth::StructureId::Modaline)
        return variasynth::MakeProgram(variasynth::ModalineProgram{});
    if(structure.id == variasynth::StructureId::Stringline)
        return variasynth::MakeProgram(variasynth::StringlineProgram{});

    std::cerr << "Unsupported benchmark Structure\n";
    std::exit(EXIT_FAILURE);
}

variasynth::PreparedVoiceStart Prepare(const StructureSpec& structure,
                                       uint8_t              note,
                                       uint8_t              velocity)
{
    variasynth::PreparedVoiceStart prepared;
    const variasynth::Program      program = MakeProgram(structure);
    if(!variasynth::TryPrepareVoiceStart(program,
                                         note,
                                         velocity,
                                         0.0f,
                                         kSampleRate,
                                         &prepared))
    {
        std::cerr << "Could not prepare " << structure.name << '\n';
        std::exit(EXIT_FAILURE);
    }
    return prepared;
}

struct Measurement
{
    uint64_t minimum;
    uint64_t median;
    uint64_t percentile_95;
    uint64_t percentile_99;
    uint64_t maximum;
    double   checksum;
};

Measurement Measure(const StructureSpec& donor,
                    const StructureSpec& recipient,
                    const variasynth::dsp::SineTable& sine_table)
{
    const auto donor_start     = Prepare(donor, 60U, 100U);
    const auto recipient_start = Prepare(recipient, 67U, 120U);

    variasynth::StringlineDelayLine delay_line = {};
    variasynth::VoiceSlot voice;
    voice.Init(kSampleRate, &sine_table, delay_line);

    std::array<uint64_t, kIterations> durations = {};
    double                            checksum  = 0.0;
    for(std::size_t iteration = 0U; iteration < kIterations; ++iteration)
    {
        voice.Reset();
        if(!voice.Start(0U, 60U, 1U, donor_start)
           || !voice.Start(1U, 67U, 2U, recipient_start))
        {
            std::cerr << "Could not start transition " << donor.name << " -> "
                      << recipient.name << '\n';
            std::exit(EXIT_FAILURE);
        }

        std::array<variasynth::VoiceFrame, kTransitionFrames>
            frames = {};
        const auto started = std::chrono::steady_clock::now();
        for(std::size_t frame = 0U; frame < kTransitionFrames; ++frame)
            frames[frame] = voice.Process();
        const auto stopped = std::chrono::steady_clock::now();

        durations[iteration] = static_cast<uint64_t>(
            std::chrono::duration_cast<std::chrono::nanoseconds>(stopped
                                                                  - started)
                .count());
        for(const auto& frame : frames)
            checksum += static_cast<double>(frame.left + frame.right);

        if(voice.Structure() != recipient.id
           || voice.RenderingStructure() != recipient.id
           || !voice.IsTransitioning())
        {
            std::cerr << "Transition did not commit " << donor.name << " -> "
                      << recipient.name << '\n';
            std::exit(EXIT_FAILURE);
        }

        for(std::size_t frame = 0U; frame < kTransitionFrames; ++frame)
            checksum += static_cast<double>(voice.Process().left);
        if(voice.IsTransitioning())
        {
            std::cerr << "Fade-in did not complete " << donor.name << " -> "
                      << recipient.name << '\n';
            std::exit(EXIT_FAILURE);
        }
    }

    std::sort(durations.begin(), durations.end());
    return {
        durations.front(),
        durations[kIterations / 2U],
        durations[(kIterations * 95U) / 100U],
        durations[(kIterations * 99U) / 100U],
        durations.back(),
        checksum,
    };
}

void Report(const StructureSpec& donor,
            const StructureSpec& recipient,
            const Measurement&   measurement)
{
    std::cout << std::setw(11) << std::left << donor.name << " -> "
              << std::setw(11) << recipient.name << std::right
              << " min " << std::setw(6) << measurement.minimum
              << " ns; p50 " << std::setw(6) << measurement.median
              << "; p95 " << std::setw(6) << measurement.percentile_95
              << "; p99 " << std::setw(6) << measurement.percentile_99
              << "; max " << std::setw(8) << measurement.maximum << '\n';
}

} // namespace

int main()
{
    variasynth::dsp::SineTable sine_table;
    sine_table.Init();

    std::cout << "Stringline incompatible-replacement benchmark: "
              << kIterations << " transitions per row, " << kTransitionFrames
              << " timed frames per transition\n";

    const Measurement modal_to_modal
        = Measure(kModaline, kModaline, sine_table);
    const Measurement modal_to_string
        = Measure(kModaline, kStringline, sine_table);
    const Measurement string_to_modal
        = Measure(kStringline, kModaline, sine_table);
    const Measurement string_to_string
        = Measure(kStringline, kStringline, sine_table);

    Report(kModaline, kModaline, modal_to_modal);
    Report(kModaline, kStringline, modal_to_string);
    Report(kStringline, kModaline, string_to_modal);
    Report(kStringline, kStringline, string_to_string);

    const double checksum = modal_to_modal.checksum + modal_to_string.checksum
                            + string_to_modal.checksum
                            + string_to_string.checksum;
    std::cout << std::fixed << std::setprecision(6) << "checksum " << checksum
              << '\n';
    return EXIT_SUCCESS;
}
