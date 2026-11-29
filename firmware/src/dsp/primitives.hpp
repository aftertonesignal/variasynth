#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace variasynth
{
namespace dsp
{

static constexpr float kPi    = 3.14159265358979323846f;
static constexpr float kTwoPi = 2.0f * kPi;
/** ln(1000). A level that falls by exp(-kLnOneThousand) has dropped 60 dB,
 *  so exp(-kLnOneThousand / samples) is the per-sample factor of a decay or
 *  smoother that takes that many samples to do so. */
static constexpr float kLnOneThousand = 6.90775527898f;

inline float Clamp(float value, float minimum, float maximum)
{
    return value < minimum ? minimum : (value > maximum ? maximum : value);
}

inline float Lerp(float a, float b, float amount)
{
    return a + (b - a) * amount;
}

inline float MidiNoteToHz(float note)
{
    return 440.0f * std::pow(2.0f, (note - 69.0f) / 12.0f);
}

class SineTable
{
  public:
    static constexpr std::size_t kSize = 2048;

    void Init()
    {
        for(std::size_t index = 0; index < kSize; ++index)
        {
            const float phase = static_cast<float>(index)
                                / static_cast<float>(kSize);
            values_[index] = std::sin(kTwoPi * phase);
        }
        values_[kSize] = values_[0];
    }

    /**
     * Interpolation for a phase already known to be in [0, 1).
     * The duplicated periodic endpoint makes index + 1 valid without masks.
     */
    float LookupUnitPhase(float phase) const
    {
        const float position = phase * static_cast<float>(kSize);
        const auto  index    = static_cast<std::size_t>(position);
        return Lerp(values_[index],
                    values_[index + 1U],
                    position - static_cast<float>(index));
    }

    /**
     * Periodic lookup for a Q0.32 phase without a lossy unit-float conversion.
     *
     * The high 11 bits select one of 2048 intervals and the remaining 21 bits
     * form an interpolation fraction that is always strictly below one.
     */
    float LookupQ0_32(uint32_t phase) const
    {
        static constexpr uint32_t kFractionBits = 21U;
        static constexpr uint32_t kFractionMask
            = (1U << kFractionBits) - 1U;
        static constexpr float kFractionScale
            = 1.0f / static_cast<float>(1U << kFractionBits);
        const std::size_t index
            = static_cast<std::size_t>(phase >> kFractionBits);
        const float fraction
            = static_cast<float>(phase & kFractionMask) * kFractionScale;
        return Lerp(values_[index], values_[index + 1U], fraction);
    }

  private:
    float values_[kSize + 1U] = {};
};

class DcBlocker
{
  public:
    void Init(float sample_rate, float cutoff_hz = 5.0f)
    {
        coefficient_
            = std::exp(-kTwoPi * Clamp(cutoff_hz, 0.5f, 20.0f)
                       / sample_rate);
        previous_input_  = 0.0f;
        previous_output_ = 0.0f;
    }

    float Process(float input)
    {
        const float raw_output
            = input - previous_input_ + coefficient_ * previous_output_;
        const float output
            = std::fabs(raw_output) < 1.0e-20f ? 0.0f : raw_output;
        previous_input_  = input;
        previous_output_ = output;
        return output;
    }

    void Reset()
    {
        previous_input_  = 0.0f;
        previous_output_ = 0.0f;
    }

  private:
    float coefficient_     = 0.999f;
    float previous_input_  = 0.0f;
    float previous_output_ = 0.0f;
};

struct EnvelopeConfiguration
{
    float attack_coefficient  = 1.0f;
    float decay_coefficient   = 1.0f;
    float sustain_level       = 0.7f;
    float release_coefficient = 1.0f;
};

class Envelope
{
  public:
    enum class Stage : uint8_t
    {
        Idle,
        Attack,
        Decay,
        Sustain,
        Release,
    };

    void Init(float)
    {
        Reset();
    }

    static EnvelopeConfiguration Prepare(float attack_seconds,
                                         float decay_seconds,
                                         float sustain_level,
                                         float release_seconds,
                                         float sample_rate)
    {
        return {
            Coefficient(attack_seconds, sample_rate),
            Coefficient(decay_seconds, sample_rate),
            Clamp(sustain_level, 0.0f, 1.0f),
            Coefficient(release_seconds, sample_rate),
        };
    }

    void Configure(const EnvelopeConfiguration& configuration)
    {
        attack_coefficient_  = configuration.attack_coefficient;
        decay_coefficient_   = configuration.decay_coefficient;
        sustain_level_       = configuration.sustain_level;
        release_coefficient_ = configuration.release_coefficient;
    }

    void Reset()
    {
        stage_ = Stage::Idle;
        level_ = 0.0f;
    }

    void NoteOn()
    {
        stage_ = Stage::Attack;
    }

    void NoteOff()
    {
        if(stage_ != Stage::Idle)
            stage_ = Stage::Release;
    }

    float Process()
    {
        switch(stage_)
        {
            case Stage::Idle: level_ = 0.0f; break;

            case Stage::Attack:
            {
                // Near unity a slow attack's increment rounds to nothing
                // before the threshold is reached. A level that has stopped
                // moving has arrived as far as single precision allows, so
                // it completes the stage instead of holding it forever.
                const float next
                    = level_ + (1.0f - level_) * attack_coefficient_;
                if(next >= 0.9995f || next == level_)
                {
                    level_ = 1.0f;
                    stage_ = Stage::Decay;
                }
                else
                    level_ = next;
                break;
            }

            case Stage::Decay:
                level_ += (sustain_level_ - level_) * decay_coefficient_;
                if(std::fabs(level_ - sustain_level_) < 1.0e-4f)
                {
                    level_ = sustain_level_;
                    stage_ = Stage::Sustain;
                }
                break;

            case Stage::Sustain: level_ = sustain_level_; break;

            case Stage::Release:
                level_ += (0.0f - level_) * release_coefficient_;
                if(level_ < 1.0e-5f)
                {
                    level_ = 0.0f;
                    stage_ = Stage::Idle;
                }
                break;
        }

        return level_;
    }

    bool IsActive() const { return stage_ != Stage::Idle; }

  private:
    static float Coefficient(float seconds, float sample_rate)
    {
        if(seconds <= 0.0f)
            return 1.0f;
        // Interpret the time value as the interval to traverse 60 dB, rather
        // than as one mathematical time constant.
        return 1.0f
               - std::exp(-kLnOneThousand / (seconds * sample_rate));
    }

    Stage stage_               = Stage::Idle;
    float level_               = 0.0f;
    float sustain_level_       = 0.7f;
    float attack_coefficient_  = 1.0f;
    float decay_coefficient_   = 1.0f;
    float release_coefficient_ = 1.0f;
};

} // namespace dsp
} // namespace variasynth
