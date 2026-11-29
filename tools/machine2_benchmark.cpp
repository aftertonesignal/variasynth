#include "dsp/equal_power_pan.hpp"
#include "structures/modaline.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>

namespace
{

constexpr float       kSampleRate      = 48000.0f;
constexpr uint32_t    kBlockFrames     = 48U;
constexpr uint32_t    kWarmupBlocks    = 2000U;
constexpr uint32_t    kTimedBlocks     = 20000U;
constexpr uint32_t    kBlocksPerStrike = 2000U;
constexpr std::size_t kTrialCount      = 7U;
constexpr std::size_t kVoiceCount      = 8U;

struct TrialResult
{
    double elapsed_nanoseconds;
    float  checksum;
};

struct PreparedVoice
{
    variasynth::PreparedModalineVoice       modaline;
    variasynth::dsp::EqualPowerPanConfiguration pan;
};

std::array<PreparedVoice, kVoiceCount>
PrepareFixture()
{
    constexpr float notes[kVoiceCount]
        = {36.0f, 43.0f, 48.0f, 55.0f, 60.0f, 64.0f, 67.0f, 72.0f};
    std::array<PreparedVoice, kVoiceCount> prepared;
    for(std::size_t index = 0; index < kVoiceCount; ++index)
    {
        variasynth::ModalineParameters parameters;
        parameters.aspect
            = 0.72f + 0.14f * static_cast<float>(index);
        parameters.rigidity
            = 0.008f + 0.013f * static_cast<float>(index);
        parameters.decay_seconds = 6.0f;
        parameters.damping_tilt
            = 0.08f + 0.09f * static_cast<float>(index);
        parameters.contact_position
            = 0.08f + 0.11f * static_cast<float>(index);
        parameters.contact_seconds
            = 0.0004f + 0.00035f * static_cast<float>(index);
        parameters.noise_mix
            = 0.04f + 0.10f * static_cast<float>(index);
        parameters.level = 0.75f;
        parameters.pan
            = -0.75f + 1.5f * static_cast<float>(index)
                              / static_cast<float>(kVoiceCount - 1U);
        prepared[index].modaline = variasynth::PrepareModalineVoice(
            parameters,
            notes[index],
            0.75f + 0.025f * static_cast<float>(index),
            kSampleRate);
        if(!variasynth::dsp::TryPrepareEqualPowerPan(
               parameters.pan, &prepared[index].pan))
            std::abort();
    }
    return prepared;
}

void StartVoices(
    std::array<variasynth::ModalineVoice, kVoiceCount>& voices,
    const std::array<PreparedVoice, kVoiceCount>& prepared,
    std::size_t voice_count)
{
    for(std::size_t index = 0; index < voice_count; ++index)
        voices[index].Start(prepared[index].modaline);
}

float RenderBlocks(
    std::array<variasynth::ModalineVoice, kVoiceCount>& voices,
    const std::array<PreparedVoice, kVoiceCount>&       prepared,
    std::size_t                                         voice_count,
    uint32_t                                            block_count)
{
    float checksum = 0.0f;
    for(uint32_t block = 0; block < block_count; ++block)
    {
        for(uint32_t frame = 0; frame < kBlockFrames; ++frame)
        {
            float left  = 0.0f;
            float right = 0.0f;
            for(std::size_t voice = 0; voice < voice_count; ++voice)
            {
                const auto output = voices[voice].Process();
                left += output.left * prepared[voice].pan.left;
                right += output.right * prepared[voice].pan.right;
            }
            checksum += left * 0.61803398875f + right * 0.38196601125f;
        }
    }
    return checksum;
}

TrialResult RunTrial(std::size_t voice_count)
{
    const auto prepared = PrepareFixture();
    std::array<variasynth::ModalineVoice, kVoiceCount> voices;
    StartVoices(voices, prepared, voice_count);
    float checksum
        = RenderBlocks(voices, prepared, voice_count, kWarmupBlocks);

    double elapsed_nanoseconds = 0.0;
    for(uint32_t first = 0; first < kTimedBlocks;
        first += kBlocksPerStrike)
    {
        StartVoices(voices, prepared, voice_count);
        const auto started = std::chrono::steady_clock::now();
        checksum += RenderBlocks(
            voices, prepared, voice_count, kBlocksPerStrike);
        const auto stopped = std::chrono::steady_clock::now();
        elapsed_nanoseconds
            += std::chrono::duration<double, std::nano>(stopped - started)
                   .count();
    }
    return {elapsed_nanoseconds, checksum};
}

float PrintTrials(std::size_t voice_count)
{
    std::array<double, kTrialCount> timings = {};
    float                           checksum = 0.0f;
    for(std::size_t trial = 0; trial < kTrialCount; ++trial)
    {
        const TrialResult result = RunTrial(voice_count);
        timings[trial]           = result.elapsed_nanoseconds;
        checksum += result.checksum;
    }
    std::sort(timings.begin(), timings.end());
    const double frames
        = static_cast<double>(kTimedBlocks) * kBlockFrames;
    std::cout << voice_count << " voices stable: median "
              << timings[kTrialCount / 2U] / frames << " ns/frame; range "
              << timings.front() / frames << ".."
              << timings.back() / frames << " ns/frame\n";
    return checksum;
}

} // namespace

int main()
{
    std::cout << std::fixed << std::setprecision(3);
    float checksum = 0.0f;
    for(const std::size_t voice_count : {1U, 4U, 8U})
        checksum += PrintTrials(voice_count);
    std::cout << std::setprecision(9) << "checksum: " << checksum << '\n';
    return std::isfinite(checksum) ? EXIT_SUCCESS : EXIT_FAILURE;
}
