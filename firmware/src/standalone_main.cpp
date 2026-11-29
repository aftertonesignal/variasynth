#include <cstddef>
#include <cstdint>

#include "daisy_seed.h"
#include "engine/engine.hpp"

namespace
{

constexpr std::size_t kFramesPerBlock   = 48;
constexpr uint32_t    kTargetSampleRate = 48000;
constexpr uint32_t    kCycleBlocks      = 30000;
constexpr uint32_t    kPatternStartBlock = 5000;
constexpr uint32_t    kPatternStopBlock  = 25000;
constexpr uint32_t    kArpeggioStepBlocks = 125;
constexpr uint8_t     kPatternPart       = 0;

constexpr uint8_t kArpeggioNotes[] = {
    36,
    43,
    48,
    55,
    60,
    67,
    72,
    79,
};

daisy::DaisySeed hardware;
variasynth::EngineStorage engine_storage;
variasynth::Engine engine;
variasynth::StereoFrame render_buffer[kFramesPerBlock];

uint32_t cycle_block = 0;
uint32_t arpeggio_step = 0;
uint8_t  active_note = 0;
bool     note_active = false;

void ReleasePattern()
{
    if(note_active)
    {
        engine.NoteOff(kPatternPart, active_note);
        note_active = false;
    }
    for(uint8_t part = 0;
        part < variasynth::Engine::kPartCount;
        ++part)
        engine.AllNotesOff(part);
}

void AdvancePattern()
{
    if(cycle_block == 0U)
    {
        ReleasePattern();
        arpeggio_step = 0;
    }

    if(cycle_block >= kPatternStartBlock
       && cycle_block < kPatternStopBlock
       && (cycle_block - kPatternStartBlock)
              % kArpeggioStepBlocks
              == 0U)
    {
        if(note_active)
            engine.NoteOff(kPatternPart, active_note);

        active_note = kArpeggioNotes[
            arpeggio_step
            % (sizeof(kArpeggioNotes) / sizeof(kArpeggioNotes[0]))];
        const uint8_t velocity
            = static_cast<uint8_t>(88U + (arpeggio_step * 17U) % 40U);
        engine.NoteOn(kPatternPart, active_note, velocity);
        note_active = true;
        ++arpeggio_step;
    }
    else if(cycle_block == kPatternStopBlock)
        ReleasePattern();

    cycle_block = (cycle_block + 1U) % kCycleBlocks;
}

void AudioCallback(daisy::AudioHandle::InputBuffer,
                   daisy::AudioHandle::OutputBuffer output,
                   std::size_t                      frame_count)
{
    if(output == nullptr || output[0] == nullptr || output[1] == nullptr)
        return;

    if(frame_count != kFramesPerBlock)
    {
        const std::size_t bounded_frames
            = frame_count > 256U ? 256U : frame_count;
        for(std::size_t frame = 0; frame < bounded_frames; ++frame)
        {
            output[0][frame] = 0.0f;
            output[1][frame] = 0.0f;
        }
        return;
    }

    AdvancePattern();
    engine.Render(render_buffer, kFramesPerBlock);
    for(std::size_t frame = 0; frame < kFramesPerBlock; ++frame)
    {
        output[0][frame] = render_buffer[frame].left;
        output[1][frame] = render_buffer[frame].right;
    }
}

} // namespace

int main()
{
    hardware.Init(VARIASYNTH_CPU_BOOST != 0);
    hardware.SetAudioBlockSize(kFramesPerBlock);
    engine.Init(static_cast<float>(kTargetSampleRate), engine_storage);
    engine.ControlChange(kPatternPart, 10, 64);

    if(hardware.AudioSampleRate() != static_cast<float>(kTargetSampleRate)
       || hardware.AudioBlockSize() != kFramesPerBlock)
    {
        while(true)
        {
            hardware.SetLed(true);
            daisy::System::Delay(75);
            hardware.SetLed(false);
            daisy::System::Delay(75);
        }
    }

    hardware.StartAudio(AudioCallback);
    while(true)
        __WFI();
}
