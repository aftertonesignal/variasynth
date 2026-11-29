#pragma once

#include <cmath>
#include <cstdint>

#include "dsp/primitives.hpp"

namespace variasynth
{
namespace dsp
{

static constexpr float kMinimumOutputFilterCutoffHz = 40.0f;
static constexpr float kMaximumOutputFilterCutoffHz = 18000.0f;
static constexpr float kMaximumOutputFilterNyquistRatio = 0.45f;
static constexpr float kMaximumPrewarpedOutputFilterCutoff
    = 6.31375217438f;
static constexpr int16_t kMaximumOutputFilterTrackingQ15 = 32767;
static constexpr uint8_t kOutputFilterTrackingReferenceNote = 60U;
static constexpr int8_t kMaximumOutputFilterResponseQ7 = 127;
static constexpr int8_t kLowpassOutputFilterResponseQ7 = -127;
static constexpr int8_t kBandpassOutputFilterResponseQ7 = 0;
static constexpr int8_t kHighpassOutputFilterResponseQ7 = 127;
static constexpr float kOutputFilterResponseReciprocal
    = 1.0f / static_cast<float>(kMaximumOutputFilterResponseQ7);

inline bool IsValidOutputFilterResponse(int8_t response_q7)
{
    return response_q7 >= kLowpassOutputFilterResponseQ7
           && response_q7 <= kHighpassOutputFilterResponseQ7;
}

/** Prepared physical target for the common per-voice output filter. */
struct OutputFilterConfiguration
{
    float g       = 1.0f;
    float damping = 1.41421356237f;
    float wet     = 0.0f;
};

inline bool IsValidOutputFilterConfiguration(
    const OutputFilterConfiguration& configuration)
{
    return std::isfinite(configuration.g) && configuration.g > 0.0f
           && configuration.g <= kMaximumPrewarpedOutputFilterCutoff
           && std::isfinite(configuration.damping)
           && configuration.damping >= 0.5f
           && configuration.damping <= 1.41421356237f
           && std::isfinite(configuration.wet)
           && (configuration.wet == 0.0f || configuration.wet == 1.0f);
}

inline bool TryPrepareOutputFilter(float                      cutoff_hz,
                                   float                      resonance,
                                   bool                       bypass,
                                   float                      sample_rate,
                                   OutputFilterConfiguration* output);

/** Immutable note-owned key tracking and filter-contour target. */
struct OutputFilterContourConfiguration
{
    float    g_ratio          = 1.0f;
    float    decay_ratio      = 0.0f;
    float    key_ratio        = 1.0f;
    uint32_t duration_samples = 0U;
};

inline bool OutputFilterContourIsEnabled(
    const OutputFilterContourConfiguration& configuration)
{
    return configuration.duration_samples != 0U;
}

inline bool IsValidOutputFilterContourConfiguration(
    const OutputFilterContourConfiguration& configuration)
{
    static constexpr float kMinimumGRatio = 1.0f / 4096.0f;
    static constexpr float kMaximumGRatio = 4096.0f;
    static constexpr float kMinimumKeyRatio = 1.0f / 64.0f;
    static constexpr float kMaximumKeyRatio = 64.0f;
    if(!std::isfinite(configuration.g_ratio)
       || configuration.g_ratio < kMinimumGRatio
       || configuration.g_ratio > kMaximumGRatio
       || !std::isfinite(configuration.decay_ratio)
       || !std::isfinite(configuration.key_ratio)
       || configuration.key_ratio < kMinimumKeyRatio
       || configuration.key_ratio > kMaximumKeyRatio)
        return false;

    if(!OutputFilterContourIsEnabled(configuration))
        return configuration.g_ratio == 1.0f
               && configuration.decay_ratio == 0.0f;

    return configuration.g_ratio != 1.0f
           && configuration.decay_ratio > 0.0f
           && configuration.decay_ratio < 1.0f
           && std::fpclassify(configuration.decay_ratio) == FP_NORMAL
           && OutputFilterContourIsEnabled(configuration);
}

inline float OutputFilterTrackingDepth(int16_t tracking_q15)
{
    return Clamp(static_cast<float>(tracking_q15)
                     / static_cast<float>(kMaximumOutputFilterTrackingQ15),
                 -1.0f,
                 1.0f);
}

inline bool TryPrepareOutputFilterKeyRatio(int16_t tracking_q15,
                                           uint8_t note,
                                           float*  output)
{
    if(output == nullptr || note > 127U)
        return false;

    if(tracking_q15 == 0 || note == kOutputFilterTrackingReferenceNote)
    {
        *output = 1.0f;
        return true;
    }

    const float note_octaves
        = static_cast<float>(static_cast<int16_t>(note)
                             - static_cast<int16_t>(
                                 kOutputFilterTrackingReferenceNote))
          / 12.0f;
    const float ratio
        = std::pow(2.0f,
                   OutputFilterTrackingDepth(tracking_q15) * note_octaves);
    if(!std::isfinite(ratio) || ratio < 1.0f / 64.0f || ratio > 64.0f)
        return false;
    *output = ratio;
    return true;
}

inline bool TryComputeTrackedOutputFilterCutoff(float  base_cutoff_hz,
                                                float  key_ratio,
                                                float  sample_rate,
                                                float* output)
{
    if(output == nullptr || !std::isfinite(base_cutoff_hz)
       || !std::isfinite(key_ratio) || key_ratio < 1.0f / 64.0f
       || key_ratio > 64.0f || !std::isfinite(sample_rate)
       || sample_rate
              <= kMinimumOutputFilterCutoffHz
                     / kMaximumOutputFilterNyquistRatio)
        return false;

    const float maximum_cutoff
        = std::fmin(kMaximumOutputFilterCutoffHz,
                    sample_rate * kMaximumOutputFilterNyquistRatio);
    // Compare before multiplying so every finite raw Program cutoff follows
    // clamp(base * ratio) without permitting a large finite value to overflow.
    if(base_cutoff_hz <= kMinimumOutputFilterCutoffHz / key_ratio)
        *output = kMinimumOutputFilterCutoffHz;
    else if(base_cutoff_hz >= maximum_cutoff / key_ratio)
        *output = maximum_cutoff;
    else
        *output = base_cutoff_hz * key_ratio;
    return std::isfinite(*output);
}

inline bool TryPrepareTrackedOutputFilter(
    float                      base_cutoff_hz,
    float                      resonance,
    bool                       bypass,
    float                      key_ratio,
    float                      sample_rate,
    OutputFilterConfiguration* output)
{
    float tracked_cutoff_hz = 0.0f;
    return TryComputeTrackedOutputFilterCutoff(
               base_cutoff_hz, key_ratio, sample_rate, &tracked_cutoff_hz)
           && TryPrepareOutputFilter(tracked_cutoff_hz,
                                     resonance,
                                     bypass,
                                     sample_rate,
                                     output);
}

inline bool TryPrepareOutputFilter(float                      cutoff_hz,
                                   float                      resonance,
                                   bool                       bypass,
                                   float                      sample_rate,
                                   OutputFilterConfiguration* output)
{
    static constexpr float kMinimumDamping = 0.5f;
    static constexpr float kButterworthDamping = 1.41421356237f;

    if(output == nullptr || !std::isfinite(cutoff_hz)
       || !std::isfinite(resonance) || !std::isfinite(sample_rate)
       || sample_rate
              <= kMinimumOutputFilterCutoffHz
                     / kMaximumOutputFilterNyquistRatio)
        return false;

    const float maximum_cutoff
        = std::fmin(kMaximumOutputFilterCutoffHz,
                    sample_rate * kMaximumOutputFilterNyquistRatio);
    cutoff_hz = Clamp(
        cutoff_hz, kMinimumOutputFilterCutoffHz, maximum_cutoff);
    resonance = Clamp(resonance, 0.0f, 1.0f);

    OutputFilterConfiguration prepared;
    // tan(x) = sin(x) / cos(x). The catalog already links both trigonometric
    // functions for physical-voice preparation, while a separate tanf
    // dependency materially consumes the legacy direct-flash ceiling.
    const float angle  = kPi * cutoff_hz / sample_rate;
    const float cosine = std::cos(angle);
    if(!std::isfinite(cosine) || cosine <= 0.0f)
        return false;
    prepared.g = std::sin(angle) / cosine;
    prepared.damping
        = Lerp(kButterworthDamping, kMinimumDamping, resonance);
    prepared.wet = bypass ? 0.0f : 1.0f;
    if(!IsValidOutputFilterConfiguration(prepared))
        return false;
    *output = prepared;
    return true;
}

/**
 * Prepare one immutable velocity-shaped filter contour outside rendering.
 *
 * The supplied base configuration must be the result of preparing the same
 * raw cutoff. Exact bypass, neutral depth, and zero velocity all canonicalize
 * to the same disabled representation.
 */
inline bool TryPrepareOutputFilterContour(
    float                                   base_cutoff_hz,
    float                                   depth_octaves,
    float                                   velocity,
    float                                   decay_seconds,
    float                                   sample_rate,
    const OutputFilterConfiguration&        base,
    OutputFilterContourConfiguration*       output)
{
    static constexpr float kMinimumDepthOctaves = -4.0f;
    static constexpr float kMaximumDepthOctaves = 4.0f;
    static constexpr float kMinimumDecaySeconds = 0.005f;
    static constexpr float kMaximumDecaySeconds = 4.0f;

    if(output == nullptr || !std::isfinite(base_cutoff_hz)
       || !std::isfinite(depth_octaves) || !std::isfinite(velocity)
       || !std::isfinite(decay_seconds) || !std::isfinite(sample_rate)
       || sample_rate
              <= kMinimumOutputFilterCutoffHz
                     / kMaximumOutputFilterNyquistRatio
       || !IsValidOutputFilterConfiguration(base))
        return false;

    OutputFilterContourConfiguration prepared;
    depth_octaves = Clamp(depth_octaves,
                          kMinimumDepthOctaves,
                          kMaximumDepthOctaves);
    velocity      = Clamp(velocity, 0.0f, 1.0f);
    decay_seconds = Clamp(decay_seconds,
                          kMinimumDecaySeconds,
                          kMaximumDecaySeconds);

    const float effective_depth = depth_octaves * velocity;
    if(base.wet == 0.0f || effective_depth == 0.0f)
    {
        *output = prepared;
        return true;
    }

    const float maximum_cutoff
        = std::fmin(kMaximumOutputFilterCutoffHz,
                    sample_rate * kMaximumOutputFilterNyquistRatio);
    base_cutoff_hz = Clamp(base_cutoff_hz,
                           kMinimumOutputFilterCutoffHz,
                           maximum_cutoff);
    const float peak_cutoff_hz
        = Clamp(base_cutoff_hz * std::pow(2.0f, effective_depth),
                kMinimumOutputFilterCutoffHz,
                maximum_cutoff);

    OutputFilterConfiguration peak;
    if(!TryPrepareOutputFilter(peak_cutoff_hz,
                               0.0f,
                               false,
                               sample_rate,
                               &peak))
        return false;

    prepared.g_ratio = peak.g / base.g;
    if(!std::isfinite(prepared.g_ratio) || prepared.g_ratio <= 0.0f)
        return false;
    if(prepared.g_ratio == 1.0f)
    {
        *output = {};
        return true;
    }

    // The largest exactly representable binary32 value below UINT32_MAX.
    // Adding 0.5 then converting gives nearest-sample rounding without adding
    // a round/roundf library dependency to the embedded preparation path.
    static constexpr float kMaximumDurationSamples = 4294967040.0f;
    const float duration_samples = decay_seconds * sample_rate;
    if(!std::isfinite(duration_samples) || duration_samples < 0.5f
       || duration_samples > kMaximumDurationSamples)
        return false;
    prepared.duration_samples
        = static_cast<uint32_t>(duration_samples + 0.5f);
    prepared.decay_ratio
        = std::exp(-kLnOneThousand
                   / static_cast<float>(prepared.duration_samples));
    if(!IsValidOutputFilterContourConfiguration(prepared))
        return false;
    *output = prepared;
    return true;
}

struct FilteredStereoFrame
{
    float left;
    float right;
};

/**
 * Linear trapezoidal-integrated state-variable low-pass.
 *
 * One instance belongs to one physical voice. Both channels share coherent
 * physical coefficients and retain separate integrator states. Stable bypass
 * is exact and skips filter arithmetic; motion is bounded by one shared
 * trajectory so dependent coefficients are never interpolated independently.
 */
class StereoOutputFilter
{
  public:
    static constexpr float kSmoothingSeconds = 0.005f;
    static constexpr float kTrajectoryResidual = 0.001f;

    void Init(float sample_rate)
    {
        trajectory_coefficient_
            = std::isfinite(sample_rate) && sample_rate > 1.0f
                  ? 1.0f
                        - std::exp(-kLnOneThousand
                                   / (kSmoothingSeconds * sample_rate))
                  : 1.0f;
        OutputFilterConfiguration minimum;
        OutputFilterConfiguration maximum;
        if(TryPrepareOutputFilter(kMinimumOutputFilterCutoffHz,
                                  0.0f,
                                  false,
                                  sample_rate,
                                  &minimum)
           && TryPrepareOutputFilter(kMaximumOutputFilterCutoffHz,
                                     0.0f,
                                     false,
                                     sample_rate,
                                     &maximum))
        {
            minimum_g_ = minimum.g;
            maximum_g_ = maximum.g;
        }
        Reset();
    }

    void Reset()
    {
        current_ = {};
        start_   = current_;
        target_  = current_;
        trajectory_ = 1.0f;
        moving_     = false;
        contour_                   = {};
        contour_level_             = 0.0f;
        contour_remaining_samples_ = 0U;
        contour_active_            = false;
        response_q7_ = kLowpassOutputFilterResponseQ7;
        UpdateCoefficients();
        ClearState();
    }

    bool Start(const OutputFilterConfiguration& configuration)
    {
        return Start(configuration,
                     {},
                     kLowpassOutputFilterResponseQ7);
    }

    bool Start(const OutputFilterConfiguration&        configuration,
               const OutputFilterContourConfiguration& contour)
    {
        return Start(configuration,
                     contour,
                     kLowpassOutputFilterResponseQ7);
    }

    bool Start(const OutputFilterConfiguration&        configuration,
               const OutputFilterContourConfiguration& contour,
               int8_t                                  response_q7)
    {
        if(!IsValidOutputFilterConfiguration(configuration)
           || !IsValidOutputFilterContourConfiguration(contour)
           || !IsValidOutputFilterResponse(response_q7))
            return false;
        current_    = configuration;
        start_      = configuration;
        target_     = configuration;
        trajectory_ = 1.0f;
        moving_     = false;
        contour_ = contour;
        if(configuration.wet == 0.0f)
            CancelContour();
        contour_level_ = OutputFilterContourIsEnabled(contour_) ? 1.0f : 0.0f;
        contour_remaining_samples_ = contour_.duration_samples;
        contour_active_ = OutputFilterContourIsEnabled(contour_);
        response_q7_ = response_q7;
        UpdateCoefficients();
        ClearState();
        return true;
    }

    bool SetTarget(const OutputFilterConfiguration& configuration)
    {
        if(!IsValidOutputFilterConfiguration(configuration))
            return false;

        if(moving_ && ConfigurationEqual(target_, configuration))
            return true;

        if(IsExactBypass() && configuration.wet == 0.0f)
        {
            // Cutoff and resonance are inaudible while dry and state is known
            // zero, so no audio-rate trajectory is needed.
            current_    = configuration;
            start_      = configuration;
            target_     = configuration;
            trajectory_ = 1.0f;
            moving_     = false;
            CancelContour();
            UpdateCoefficients();
            ClearState();
            return true;
        }

        if(IsExactBypass() && configuration.wet > 0.0f)
        {
            // Establish the intended physical filter before the wet crossfade
            // begins. The zero-state filter warms while wet rises from zero.
            current_.g       = configuration.g;
            current_.damping = configuration.damping;
            UpdateCoefficients();
        }

        if(ConfigurationEqual(current_, configuration))
        {
            start_      = current_;
            target_     = current_;
            trajectory_ = 1.0f;
            moving_     = false;
            return true;
        }

        start_      = current_;
        target_     = configuration;
        trajectory_ = 0.0f;
        moving_     = true;
        return true;
    }

    FilteredStereoFrame Process(float left, float right)
    {
        if(moving_)
            AdvanceTrajectory();

        if(IsExactBypass())
            return {left, right};

        const StateVariableOutputs left_response
            = ProcessChannel(left, state_left_one_, state_left_two_);
        const StateVariableOutputs right_response
            = ProcessChannel(right, state_right_one_, state_right_two_);

        FilteredStereoFrame output
            = SelectResponse(left, right, left_response, right_response);
        if(current_.wet != 1.0f)
            output = {
                Lerp(left, output.left, current_.wet),
                Lerp(right, output.right, current_.wet),
            };
        AdvanceContour();
        return output;
    }

    bool IsMoving() const { return moving_; }
    bool ContourIsActive() const { return contour_active_; }
    float ContourLevel() const { return contour_level_; }
    float EffectiveG() const { return effective_g_; }
    float KeyRatio() const { return contour_.key_ratio; }
    int8_t ResponseQ7() const { return response_q7_; }
    bool IsExactBypass() const
    {
        return !moving_ && current_.wet == 0.0f;
    }
    const OutputFilterConfiguration& Current() const { return current_; }

    bool StateIsFiniteAndNormal() const
    {
        return IsFiniteAndNormal(state_left_one_)
               && IsFiniteAndNormal(state_left_two_)
               && IsFiniteAndNormal(state_right_one_)
               && IsFiniteAndNormal(state_right_two_)
               && IsFiniteAndNormal(contour_level_)
               && std::isfinite(effective_g_)
               && IsValidOutputFilterResponse(response_q7_);
    }

  private:
    struct StateVariableOutputs
    {
        float band;
        float low;
    };

    static bool ConfigurationEqual(const OutputFilterConfiguration& first,
                                   const OutputFilterConfiguration& second)
    {
        return first.g == second.g && first.damping == second.damping
               && first.wet == second.wet;
    }

    static bool IsFiniteAndNormal(float value)
    {
        return std::isfinite(value)
               && (value == 0.0f || std::fpclassify(value) == FP_NORMAL);
    }

    static float FlushSmall(float value)
    {
        return std::fabs(value) < 1.0e-20f ? 0.0f : value;
    }

    void AdvanceTrajectory()
    {
        trajectory_
            += trajectory_coefficient_ * (1.0f - trajectory_);
        if(1.0f - trajectory_ <= kTrajectoryResidual)
        {
            trajectory_ = 1.0f;
            current_    = target_;
            moving_     = false;
        }
        else
        {
            current_.g = Lerp(start_.g, target_.g, trajectory_);
            current_.damping
                = Lerp(start_.damping, target_.damping, trajectory_);
            current_.wet = Lerp(start_.wet, target_.wet, trajectory_);
        }
        UpdateCoefficients();
        if(IsExactBypass())
        {
            CancelContour();
            ClearState();
        }
    }

    void UpdateCoefficients()
    {
        effective_g_ = current_.g;
        if(contour_active_)
        {
            if(contour_level_ == 1.0f)
                effective_g_ = current_.g * contour_.g_ratio;
            else
                effective_g_
                    = current_.g
                      * (1.0f
                         + (contour_.g_ratio - 1.0f) * contour_level_);
            effective_g_ = Clamp(effective_g_, minimum_g_, maximum_g_);
        }
        coefficient_one_
            = 1.0f
              / (1.0f
                 + effective_g_ * (effective_g_ + current_.damping));
        coefficient_two_   = effective_g_ * coefficient_one_;
        coefficient_three_ = effective_g_ * coefficient_two_;
    }

    void AdvanceContour()
    {
        if(!contour_active_)
            return;
        contour_level_ *= contour_.decay_ratio;
        if(contour_remaining_samples_ > 0U)
            --contour_remaining_samples_;
        if(contour_remaining_samples_ == 0U)
        {
            CancelContour();
            UpdateCoefficients();
        }
        else if(!moving_)
            UpdateCoefficients();
    }

    void CancelContour()
    {
        contour_.g_ratio          = 1.0f;
        contour_.decay_ratio      = 0.0f;
        contour_level_             = 0.0f;
        contour_remaining_samples_ = 0U;
        contour_.duration_samples  = 0U;
        contour_active_            = false;
    }

    StateVariableOutputs ProcessChannel(float input,
                                        float& state_one,
                                        float& state_two)
    {
        const float v3 = input - state_two;
        const float v1
            = coefficient_one_ * state_one + coefficient_two_ * v3;
        const float v2 = state_two + coefficient_two_ * state_one
                         + coefficient_three_ * v3;
        state_one = FlushSmall(2.0f * v1 - state_one);
        state_two = FlushSmall(2.0f * v2 - state_two);
        return {v1, v2};
    }

    FilteredStereoFrame SelectResponse(
        float                       left_input,
        float                       right_input,
        const StateVariableOutputs& left,
        const StateVariableOutputs& right) const
    {
        if(response_q7_ == kLowpassOutputFilterResponseQ7)
            return {left.low, right.low};
        if(response_q7_ == kBandpassOutputFilterResponseQ7)
            return {left.band, right.band};

        const float response = static_cast<float>(response_q7_)
                               * kOutputFilterResponseReciprocal;
        if(response < 0.0f)
        {
            const float position = response + 1.0f;
            return {
                Lerp(left.low, left.band, position),
                Lerp(right.low, right.band, position),
            };
        }

        const float left_high
            = left_input - current_.damping * left.band - left.low;
        const float right_high
            = right_input - current_.damping * right.band - right.low;
        if(response_q7_ == kHighpassOutputFilterResponseQ7)
            return {left_high, right_high};
        return {
            Lerp(left.band, left_high, response),
            Lerp(right.band, right_high, response),
        };
    }

    void ClearState()
    {
        state_left_one_  = 0.0f;
        state_left_two_  = 0.0f;
        state_right_one_ = 0.0f;
        state_right_two_ = 0.0f;
    }

    OutputFilterConfiguration current_;
    OutputFilterConfiguration start_;
    OutputFilterConfiguration target_;
    OutputFilterContourConfiguration contour_;
    float coefficient_one_        = 1.0f;
    float coefficient_two_        = 1.0f;
    float coefficient_three_      = 1.0f;
    float state_left_one_          = 0.0f;
    float state_left_two_          = 0.0f;
    float state_right_one_         = 0.0f;
    float state_right_two_         = 0.0f;
    float trajectory_              = 1.0f;
    float trajectory_coefficient_  = 1.0f;
    float contour_level_               = 0.0f;
    float effective_g_                 = 1.0f;
    float minimum_g_                   = 0.002618f;
    float maximum_g_                   = 2.414214f;
    uint32_t contour_remaining_samples_ = 0U;
    bool  moving_                     = false;
    bool  contour_active_              = false;
    int8_t response_q7_ = kLowpassOutputFilterResponseQ7;
};

static_assert(sizeof(StereoOutputFilter) == 112U,
              "common physical output filter must remain 112 bytes");

} // namespace dsp
} // namespace variasynth
