#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "dsp/primitives.hpp"

namespace variasynth
{

static constexpr std::size_t kModalineModeCount = 8U;

struct ModalineParameters
{
    float aspect           = 1.25f;
    float rigidity         = 0.035f;
    float decay_seconds    = 2.0f;
    float damping_tilt     = 0.55f;
    float contact_position = 0.31f;
    float contact_seconds  = 0.0025f;
    float noise_mix        = 0.35f;
    float level            = 0.8f;
    float pan              = 0.0f;
};

struct PreparedModalineMode
{
    float damped_cosine = 0.0f;
    float damped_sine   = 0.0f;
    float input_weight  = 0.0f;
    float output_weight = 0.0f;
    float frequency_hz  = 0.0f;
    float radius        = 0.0f;
};

struct PreparedModalineVoice
{
    std::array<PreparedModalineMode, kModalineModeCount> modes = {};
    float    excitation_scale = 0.0f;
    float    output_gain      = 0.0f;
    float    noise_mix        = 0.0f;
    float    contact_reciprocal = 1.0f;
    uint32_t contact_samples  = 1U;
    uint32_t noise_seed       = 1U;
};

inline PreparedModalineVoice PrepareModalineVoice(
    const ModalineParameters& input_parameters,
    float                      midi_note,
    float                      velocity,
    float                      sample_rate)
{
    const float aspect
        = dsp::Clamp(input_parameters.aspect, 0.65f, 1.85f);
    const float rigidity
        = dsp::Clamp(input_parameters.rigidity, 0.0f, 0.12f);
    const float decay_seconds
        = dsp::Clamp(input_parameters.decay_seconds, 0.08f, 6.0f);
    const float damping_tilt
        = dsp::Clamp(input_parameters.damping_tilt, 0.0f, 1.0f);
    const float contact_position
        = dsp::Clamp(input_parameters.contact_position, 0.05f, 0.95f);
    const float contact_seconds
        = dsp::Clamp(input_parameters.contact_seconds, 0.00025f, 0.012f);
    const float noise_mix
        = dsp::Clamp(input_parameters.noise_mix, 0.0f, 1.0f);
    const float level = dsp::Clamp(input_parameters.level, 0.0f, 1.0f);
    midi_note         = dsp::Clamp(midi_note, 0.0f, 127.0f);
    velocity          = dsp::Clamp(velocity, 0.0f, 1.0f);
    sample_rate       = sample_rate < 1.0f ? 1.0f : sample_rate;

    static constexpr unsigned kModeIndices[kModalineModeCount][2] = {
        {1U, 1U},
        {2U, 1U},
        {1U, 2U},
        {2U, 2U},
        {3U, 1U},
        {1U, 3U},
        {3U, 2U},
        {2U, 3U},
    };

    PreparedModalineVoice prepared;
    const float fundamental_hz = dsp::MidiNoteToHz(midi_note);
    const float base_q         = 1.0f / (aspect * aspect) + 1.0f;
    const float base_w
        = std::sqrt(base_q + rigidity * base_q * base_q);
    const float contact_x = contact_position;
    const float contact_y
        = dsp::Clamp(0.83f - 0.61f * contact_x, 0.07f, 0.93f);
    constexpr float observation_x = 0.37f;
    constexpr float observation_y = 0.61f;
    float input_norm_squared       = 0.0f;
    float output_norm_squared      = 0.0f;

    for(std::size_t index = 0; index < kModalineModeCount; ++index)
    {
        auto&       mode = prepared.modes[index];
        const float m    = static_cast<float>(kModeIndices[index][0]);
        const float n    = static_cast<float>(kModeIndices[index][1]);
        const float q    = (m / aspect) * (m / aspect) + n * n;
        const float w    = std::sqrt(q + rigidity * q * q);
        mode.frequency_hz = fundamental_hz * (w / base_w);
        if(!(mode.frequency_hz > 0.0f
             && mode.frequency_hz <= 0.45f * sample_rate))
        {
            mode = {};
            continue;
        }

        const float ratio = mode.frequency_hz / fundamental_hz;
        const float t60   = dsp::Clamp(
            decay_seconds
                / (1.0f
                   + 1.75f * damping_tilt
                         * std::max(0.0f, ratio - 1.0f)),
            0.02f,
            6.0f);
        mode.radius
            = std::exp(-dsp::kLnOneThousand / (t60 * sample_rate));
        const float theta = dsp::kTwoPi * mode.frequency_hz / sample_rate;
        mode.damped_cosine = mode.radius * std::cos(theta);
        mode.damped_sine   = mode.radius * std::sin(theta);
        mode.input_weight
            = std::sin(dsp::kPi * m * contact_x)
              * std::sin(dsp::kPi * n * contact_y);
        mode.output_weight
            = std::sin(dsp::kPi * m * observation_x)
              * std::sin(dsp::kPi * n * observation_y);
        input_norm_squared += mode.input_weight * mode.input_weight;
        output_norm_squared += mode.output_weight * mode.output_weight;
    }

    const float input_norm
        = std::sqrt(std::max(input_norm_squared, 1.0e-24f));
    const float output_norm
        = std::sqrt(std::max(output_norm_squared, 1.0e-24f));
    for(auto& mode : prepared.modes)
    {
        mode.input_weight /= input_norm;
        mode.output_weight /= output_norm;
    }

    prepared.contact_samples = static_cast<uint32_t>(
        std::max(1.0f, std::floor(contact_seconds * sample_rate + 0.5f)));
    prepared.excitation_scale
        = 0.5f * velocity
          / std::sqrt(static_cast<float>(prepared.contact_samples));
    prepared.contact_reciprocal
        = 1.0f / static_cast<float>(prepared.contact_samples);
    prepared.output_gain = level * 0.28f;
    prepared.noise_seed
        = 0x9e3779b9U
          ^ (static_cast<uint32_t>(midi_note * 257.0f)
             + static_cast<uint32_t>(velocity * 65535.0f));
    if(prepared.noise_seed == 0U)
        prepared.noise_seed = 1U;

    prepared.noise_mix = noise_mix;
    return prepared;
}

struct ModalineFrame
{
    float left;
    float right;
};

class ModalineVoice
{
  public:
    void Start(const PreparedModalineVoice& prepared)
    {
        prepared_     = prepared;
        noise_mix_    = prepared_.noise_mix;
        contact_index_ = 0U;
        noise_state_   = prepared_.noise_seed;
        active_        = true;
        for(auto& state : states_)
            state = {};
    }

    void Stop()
    {
        active_        = false;
        contact_index_ = prepared_.contact_samples;
        for(auto& state : states_)
            state = {};
    }

    ModalineFrame Process()
    {
        if(!active_)
            return {0.0f, 0.0f};

        const float excitation = NextExcitation();
        float       mono       = 0.0f;
        float       energy     = 0.0f;
        for(std::size_t index = 0; index < kModalineModeCount; ++index)
        {
            const auto& mode  = prepared_.modes[index];
            auto&       state = states_[index];
            const float old_x = state.x;
            const float old_y = state.y;
            state.x = mode.damped_cosine * old_x
                      - mode.damped_sine * old_y
                      + excitation * mode.input_weight;
            state.y = mode.damped_sine * old_x
                      + mode.damped_cosine * old_y;
            mono += mode.output_weight * state.x;
            energy += state.x * state.x + state.y * state.y;
        }

        if(contact_index_ >= prepared_.contact_samples && energy < 1.0e-18f)
            active_ = false;

        mono *= prepared_.output_gain;
        return {mono, mono};
    }

    bool IsActive() const { return active_; }

    float MaximumModeMagnitude() const
    {
        float maximum = 0.0f;
        for(const auto& state : states_)
            maximum = std::max(
                maximum, std::sqrt(state.x * state.x + state.y * state.y));
        return maximum;
    }

  private:
    struct State
    {
        float x = 0.0f;
        float y = 0.0f;
    };

    float NextNoise()
    {
        uint32_t value = noise_state_;
        value ^= value << 13U;
        value ^= value >> 17U;
        value ^= value << 5U;
        noise_state_ = value;
        return static_cast<float>(value >> 8U) * (1.0f / 8388607.5f) - 1.0f;
    }

    float NextExcitation()
    {
        if(contact_index_ >= prepared_.contact_samples)
            return 0.0f;

        const float t
            = (static_cast<float>(contact_index_) + 0.5f)
              * prepared_.contact_reciprocal;
        const float parabola = t * (1.0f - t);
        const float window   = 16.0f * parabola * parabola;
        ++contact_index_;
        const float source
            = (1.0f - noise_mix_) + noise_mix_ * NextNoise();
        return prepared_.excitation_scale * window * source;
    }

    PreparedModalineVoice prepared_;
    std::array<State, kModalineModeCount> states_ = {};
    uint32_t contact_index_ = 1U;
    uint32_t noise_state_   = 1U;
    float    noise_mix_     = 0.0f;
    bool     active_        = false;
};

} // namespace variasynth
