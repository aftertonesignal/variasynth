#include "engine/machine2_experiment_engine.hpp"

#include <cmath>
#include <limits>

namespace variasynth
{

void Machine2ExperimentEngine::Init(float sample_rate)
{
    sample_rate_ = sample_rate;
    age_counter_ = 0;
    diagnostics_ = {};
    previous_output_ = {};
    previous_output_valid_ = false;
    dc_blocker_left_.Init(sample_rate_);
    dc_blocker_right_.Init(sample_rate_);

    parts_[0].parameters = {};
    parts_[0].parameters.aspect           = 1.72f;
    parts_[0].parameters.rigidity         = 0.012f;
    parts_[0].parameters.decay_seconds    = 2.8f;
    parts_[0].parameters.damping_tilt     = 0.82f;
    parts_[0].parameters.contact_position = 0.18f;
    parts_[0].parameters.contact_seconds  = 0.007f;
    parts_[0].parameters.noise_mix        = 0.58f;
    parts_[0].parameters.level            = 0.9f;
    parts_[0].parameters.pan              = -0.45f;

    parts_[1].parameters = {};
    parts_[1].parameters.aspect           = 0.82f;
    parts_[1].parameters.rigidity         = 0.03f;
    parts_[1].parameters.decay_seconds    = 1.35f;
    parts_[1].parameters.damping_tilt     = 0.42f;
    parts_[1].parameters.contact_position = 0.74f;
    parts_[1].parameters.contact_seconds  = 0.0014f;
    parts_[1].parameters.noise_mix        = 0.12f;
    parts_[1].parameters.level            = 0.86f;
    parts_[1].parameters.pan              = 0.48f;

    parts_[2].parameters = {};
    parts_[2].parameters.aspect           = 1.08f;
    parts_[2].parameters.rigidity         = 0.105f;
    parts_[2].parameters.decay_seconds    = 5.5f;
    parts_[2].parameters.damping_tilt     = 0.08f;
    parts_[2].parameters.contact_position = 0.43f;
    parts_[2].parameters.contact_seconds  = 0.0004f;
    parts_[2].parameters.noise_mix        = 0.04f;
    parts_[2].parameters.level            = 0.62f;
    parts_[2].parameters.pan              = 0.0f;

    parts_[3].parameters = {};
    parts_[3].parameters.aspect           = 1.46f;
    parts_[3].parameters.rigidity         = 0.004f;
    parts_[3].parameters.decay_seconds    = 0.32f;
    parts_[3].parameters.damping_tilt     = 1.0f;
    parts_[3].parameters.contact_position = 0.35f;
    parts_[3].parameters.contact_seconds  = 0.0032f;
    parts_[3].parameters.noise_mix        = 0.76f;
    parts_[3].parameters.level            = 0.95f;
    parts_[3].parameters.pan              = 0.0f;

    for(auto& part : parts_)
        part.pitch_bend_semitones = 0.0f;
    for(auto& slot : slots_)
    {
        slot.voice.Stop();
        slot.age  = 0;
        slot.part = 0;
        slot.note = 0;
    }
}

std::size_t Machine2ExperimentEngine::SelectSlot() const
{
    for(std::size_t index = 0; index < kVoiceCount; ++index)
    {
        if(!slots_[index].voice.IsActive())
            return index;
    }

    std::size_t oldest_index = 0;
    uint64_t    oldest_age   = std::numeric_limits<uint64_t>::max();
    for(std::size_t index = 0; index < kVoiceCount; ++index)
    {
        if(slots_[index].age < oldest_age)
        {
            oldest_age   = slots_[index].age;
            oldest_index = index;
        }
    }
    return oldest_index;
}

void Machine2ExperimentEngine::NoteOn(uint8_t midi_channel,
                                      uint8_t note,
                                      uint8_t velocity)
{
    if(midi_channel >= kPartCount || velocity == 0U)
        return;

    const std::size_t slot_index = SelectSlot();
    Slot&             slot       = slots_[slot_index];
    if(slot.voice.IsActive())
        ++diagnostics_.stolen_voice_count;

    const Part& part = parts_[midi_channel];
    dsp::EqualPowerPanConfiguration pan;
    if(!dsp::TryPrepareEqualPowerPan(part.parameters.pan, &pan))
        return;
    const auto prepared = PrepareModalineVoice(
        part.parameters,
        static_cast<float>(note) + part.pitch_bend_semitones,
        static_cast<float>(velocity) / 127.0f,
        sample_rate_);
    slot.voice.Start(prepared);
    slot.pan  = pan;
    slot.age  = ++age_counter_;
    slot.part = midi_channel;
    slot.note = note;
    ++diagnostics_.note_on_count;
    RefreshDiagnostics();
}

void Machine2ExperimentEngine::NoteOff(uint8_t midi_channel, uint8_t note)
{
    (void)midi_channel;
    (void)note;
    // The isolated alpha models struck bodies. Natural tails do not depend
    // on key duration; CC 123 remains the bounded immediate silence path.
}

void Machine2ExperimentEngine::ControlChange(uint8_t midi_channel,
                                             uint8_t controller,
                                             uint8_t value)
{
    if(midi_channel >= kPartCount)
        return;
    if(controller == 123U)
    {
        AllNotesOff(midi_channel);
        return;
    }

    const float normalized = static_cast<float>(value) / 127.0f;
    auto&       parameters = parts_[midi_channel].parameters;
    switch(controller)
    {
        case 1: parameters.aspect = 0.65f + 1.20f * normalized; break;
        case 7: parameters.level = normalized; break;
        case 10: parameters.pan = 2.0f * normalized - 1.0f; break;
        case 16: parameters.rigidity = 0.12f * normalized; break;
        case 17:
            parameters.decay_seconds = 0.08f + 5.92f * normalized;
            break;
        case 18: parameters.damping_tilt = normalized; break;
        case 19:
            parameters.contact_position = 0.05f + 0.90f * normalized;
            break;
        case 20:
            parameters.contact_seconds
                = 0.00025f + 0.01175f * normalized * normalized;
            break;
        case 21: parameters.noise_mix = normalized; break;
        default: break;
    }
}

void Machine2ExperimentEngine::PitchBend(uint8_t midi_channel,
                                         uint16_t value_14_bit)
{
    if(midi_channel >= kPartCount)
        return;
    const int32_t centered
        = static_cast<int32_t>(value_14_bit > 16383U ? 16383U
                                                     : value_14_bit)
          - 8192;
    parts_[midi_channel].pitch_bend_semitones
        = static_cast<float>(centered) * (2.0f / 8192.0f);
}

void Machine2ExperimentEngine::AllNotesOff(uint8_t midi_channel)
{
    if(midi_channel >= kPartCount)
        return;
    for(auto& slot : slots_)
    {
        if(slot.voice.IsActive() && slot.part == midi_channel)
            slot.voice.Stop();
    }
    RefreshDiagnostics();
}

void Machine2ExperimentEngine::Render(Machine2StereoFrame* output,
                                      std::size_t frame_count)
{
    for(std::size_t frame_index = 0; frame_index < frame_count; ++frame_index)
    {
        float left  = 0.0f;
        float right = 0.0f;
        for(auto& slot : slots_)
        {
            if(!slot.voice.IsActive())
                continue;
            const auto voice_frame = slot.voice.Process();
            left += voice_frame.left * slot.pan.left;
            right += voice_frame.right * slot.pan.right;
        }

        left  = SoftLimit(dc_blocker_left_.Process(left * 0.42f));
        right = SoftLimit(dc_blocker_right_.Process(right * 0.42f));
        output[frame_index] = {left, right};

        if(previous_output_valid_)
        {
            const float step = std::fmax(
                std::fabs(left - previous_output_.left),
                std::fabs(right - previous_output_.right));
            if(step > diagnostics_.maximum_output_step_hold)
                diagnostics_.maximum_output_step_hold = step;
            if(frame_index == 0U)
            {
                if(step > diagnostics_.maximum_boundary_step_hold)
                    diagnostics_.maximum_boundary_step_hold = step;
                if(step > 0.10f)
                    ++diagnostics_.boundary_step_over_threshold_count;
            }
            else if(step > diagnostics_.maximum_interior_step_hold)
                diagnostics_.maximum_interior_step_hold = step;
            if(step > 0.10f)
                ++diagnostics_.output_step_over_threshold_count;
        }
        previous_output_       = {left, right};
        previous_output_valid_ = true;

        const float peak = std::fmax(std::fabs(left), std::fabs(right));
        if(peak > diagnostics_.output_peak_hold)
            diagnostics_.output_peak_hold = peak;
    }
    diagnostics_.rendered_frames += frame_count;
    RefreshDiagnostics();
}

void Machine2ExperimentEngine::ResetStepHolds()
{
    diagnostics_.maximum_output_step_hold   = 0.0f;
    diagnostics_.maximum_boundary_step_hold = 0.0f;
    diagnostics_.maximum_interior_step_hold = 0.0f;
}

void Machine2ExperimentEngine::RefreshDiagnostics()
{
    diagnostics_.active_voices = 0;
    for(auto& count : diagnostics_.active_by_part)
        count = 0;
    for(const auto& slot : slots_)
    {
        if(!slot.voice.IsActive())
            continue;
        ++diagnostics_.active_voices;
        ++diagnostics_.active_by_part[slot.part];
    }
}

float Machine2ExperimentEngine::SoftLimit(float sample)
{
    const float magnitude = std::fabs(sample);
    if(magnitude <= 0.92f)
        return sample;
    const float excess
        = magnitude - 0.92f;
    const float limited
        = 0.92f + 0.08f * excess / (0.08f + excess);
    return sample < 0.0f ? -limited : limited;
}

} // namespace variasynth
