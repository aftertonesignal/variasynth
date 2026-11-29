#pragma once

#include <cstddef>
#include <cstdint>

#include "dsp/equal_power_pan.hpp"
#include "dsp/primitives.hpp"
#include "structures/modaline.hpp"

namespace variasynth
{

struct Machine2StereoFrame
{
    float left;
    float right;
};

struct Machine2EngineDiagnostics
{
    uint32_t active_voices       = 0;
    uint32_t active_by_part[4]   = {};
    uint32_t note_on_count       = 0;
    uint32_t stolen_voice_count  = 0;
    uint32_t compatible_retarget_count = 0;
    uint32_t incompatible_replacement_count = 0;
    uint32_t output_step_over_threshold_count = 0;
    uint32_t boundary_step_over_threshold_count = 0;
    uint64_t rendered_frames     = 0;
    float    output_peak_hold    = 0.0f;
    float    maximum_output_step_hold = 0.0f;
    float    maximum_boundary_step_hold = 0.0f;
    float    maximum_interior_step_hold = 0.0f;
};

class Machine2ExperimentEngine
{
  public:
    static constexpr std::size_t kPartCount  = 4U;
    static constexpr std::size_t kVoiceCount = 8U;

    void Init(float sample_rate);
    void NoteOn(uint8_t midi_channel, uint8_t note, uint8_t velocity);
    void NoteOff(uint8_t midi_channel, uint8_t note);
    void ControlChange(uint8_t midi_channel,
                       uint8_t controller,
                       uint8_t value);
    void PitchBend(uint8_t midi_channel, uint16_t value_14_bit);
    void ChannelPressure(uint8_t, uint8_t) {}
    void AllNotesOff(uint8_t midi_channel);
    void Render(Machine2StereoFrame* output, std::size_t frame_count);
    void ResetStepHolds();

    const Machine2EngineDiagnostics& Diagnostics() const
    {
        return diagnostics_;
    }

  private:
    struct Part
    {
        ModalineParameters parameters;
        float pitch_bend_semitones = 0.0f;
    };

    struct Slot
    {
        ModalineVoice voice;
        dsp::EqualPowerPanConfiguration pan;
        uint64_t age = 0;
        uint8_t  part = 0;
        uint8_t  note = 0;
    };

    std::size_t SelectSlot() const;
    void        RefreshDiagnostics();
    static float SoftLimit(float sample);

    Part   parts_[kPartCount];
    Slot   slots_[kVoiceCount];
    dsp::DcBlocker dc_blocker_left_;
    dsp::DcBlocker dc_blocker_right_;
    float sample_rate_ = 48000.0f;
    uint64_t age_counter_ = 0;
    Machine2EngineDiagnostics diagnostics_;
    Machine2StereoFrame previous_output_ = {};
    bool previous_output_valid_ = false;
};

} // namespace variasynth
