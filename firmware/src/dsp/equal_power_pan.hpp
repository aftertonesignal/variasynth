#pragma once

#include <cmath>
#include <cstdint>

#include "dsp/primitives.hpp"

namespace variasynth
{
namespace dsp
{

static constexpr float kPanTransitionSeconds = 0.005f;
// Largest per-channel departure from the angle-derived vector that an
// interrupted trajectory may carry into its next one. It keeps the power
// within the 2.0e-4 bound that StateIsFiniteAndBounded() declares.
static constexpr float kPanDriftBound = 5.0e-5f;

struct EqualPowerPanConfiguration
{
    float angle = kPi * 0.25f;
    float left  = 0.70710678f;
    float right = 0.70710678f;
};

inline bool IsValidEqualPowerPanConfiguration(
    const EqualPowerPanConfiguration& configuration)
{
    if(!std::isfinite(configuration.angle)
       || !std::isfinite(configuration.left)
       || !std::isfinite(configuration.right)
       || configuration.angle < 0.0f
       || configuration.angle > kPi * 0.5f
       || configuration.left < -1.0e-6f
       || configuration.left > 1.000001f
       || configuration.right < -1.0e-6f
       || configuration.right > 1.000001f)
        return false;
    const float power = configuration.left * configuration.left
                        + configuration.right * configuration.right;
    return std::fabs(power - 1.0f) <= 2.0e-6f;
}

inline bool TryPrepareEqualPowerPan(
    float                       position,
    EqualPowerPanConfiguration* output)
{
    if(output == nullptr || !std::isfinite(position))
        return false;

    position = Clamp(position, -1.0f, 1.0f);
    EqualPowerPanConfiguration prepared;
    prepared.angle = (position + 1.0f) * (kPi * 0.25f);
    prepared.left  = std::cos(prepared.angle);
    prepared.right = std::sin(prepared.angle);
    if(!IsValidEqualPowerPanConfiguration(prepared))
        return false;
    *output = prepared;
    return true;
}

struct PannedMonoFrame
{
    float left;
    float right;
};

/**
 * One coherent equal-power pan vector owned by a physical voice.
 *
 * Target preparation performs trigonometry outside rendering. Motion is a
 * fixed two-dimensional rotation; its sine/cosine are derived once from a
 * bounded polynomial and the sample loop contains only multiplies and adds.
 */
class EqualPowerPan
{
  public:
    void Init(float sample_rate)
    {
        if(!std::isfinite(sample_rate) || sample_rate <= 0.0f)
            trajectory_samples_ = 1U;
        else
        {
            const float rounded = std::floor(
                sample_rate * kPanTransitionSeconds + 0.5f);
            trajectory_samples_
                = static_cast<uint32_t>(Clamp(rounded, 1.0f, 4294967040.0f));
        }
        Reset();
    }

    void Reset()
    {
        current_                  = {};
        target_                   = current_;
        rotation_cosine_          = 1.0f;
        rotation_sine_            = 0.0f;
        angle_step_               = 0.0f;
        remaining_samples_        = 0U;
    }

    bool Start(const EqualPowerPanConfiguration& configuration)
    {
        if(!IsValidEqualPowerPanConfiguration(configuration))
            return false;
        current_           = configuration;
        target_            = configuration;
        rotation_cosine_   = 1.0f;
        rotation_sine_     = 0.0f;
        angle_step_        = 0.0f;
        remaining_samples_ = 0U;
        return true;
    }

    bool SetTarget(const EqualPowerPanConfiguration& configuration)
    {
        if(!IsValidEqualPowerPanConfiguration(configuration))
            return false;

        if(remaining_samples_ > 0U
           && configuration.angle == target_.angle)
            return true;

        target_ = configuration;
        if(configuration.angle == current_.angle)
            return Start(configuration);

        if(remaining_samples_ > 0U)
            BoundInterruptedDrift();

        angle_step_
            = (target_.angle - current_.angle)
              / static_cast<float>(trajectory_samples_);
        PrepareRotation(angle_step_, rotation_cosine_, rotation_sine_);
        remaining_samples_ = trajectory_samples_;
        return true;
    }

    PannedMonoFrame Process(float mono)
    {
        Advance();
        return {mono * current_.left, mono * current_.right};
    }

    bool IsMoving() const { return remaining_samples_ > 0U; }
    uint32_t RemainingSamples() const { return remaining_samples_; }
    uint32_t TrajectorySamples() const { return trajectory_samples_; }
    const EqualPowerPanConfiguration& CurrentConfiguration() const
    {
        return current_;
    }
    const EqualPowerPanConfiguration& TargetConfiguration() const
    {
        return target_;
    }

    bool StateIsFiniteAndBounded() const
    {
        const float current_power = current_.left * current_.left
                                    + current_.right * current_.right;
        return std::isfinite(current_.angle)
               && std::isfinite(current_.left)
               && std::isfinite(current_.right)
               && current_.angle >= -1.0e-6f
               && current_.angle <= kPi * 0.5f + 1.0e-6f
               && current_.left >= -1.0e-6f
               && current_.left <= 1.0001f
               && current_.right >= -1.0e-6f
               && current_.right <= 1.0001f
               && std::fabs(current_power - 1.0f) <= 2.0e-4f
               && IsValidEqualPowerPanConfiguration(target_)
               && std::isfinite(rotation_cosine_)
               && std::isfinite(rotation_sine_)
               && std::isfinite(angle_step_)
               && remaining_samples_ <= trajectory_samples_;
    }

  private:
    static void PrepareRotation(float  angle,
                                float& cosine,
                                float& sine)
    {
        // The largest supported step is pi/2 when a one-sample trajectory is
        // forced. These twelfth/eleventh-order Taylor forms keep that whole
        // domain bounded and are far more accurate at the 48 kHz step.
        const float squared = angle * angle;
        sine = angle
               * (1.0f
                  - squared
                        * (1.0f / 6.0f
                           - squared
                                 * (1.0f / 120.0f
                                    - squared
                                          * (1.0f / 5040.0f
                                             - squared
                                                   * (1.0f / 362880.0f
                                                      - squared
                                                            * (1.0f
                                                               / 39916800.0f))))));
        cosine = 1.0f
                 - squared
                       * (1.0f / 2.0f
                          - squared
                                * (1.0f / 24.0f
                                   - squared
                                         * (1.0f / 720.0f
                                            - squared
                                                  * (1.0f / 40320.0f
                                                     - squared
                                                           * (1.0f / 3628800.0f
                                                              - squared
                                                                    * (1.0f
                                                                       / 479001600.0f))))));
    }

    /**
     * Each step multiplies the vector by a rotation that is orthonormal only
     * to single precision. A completed trajectory snaps to its exact target,
     * but automation that retargets before completion never reaches that
     * snap and the error then compounds without bound. The vector is rebuilt
     * from its angle once it has drifted past kPanDriftBound, so an ordinary
     * mid-flight retarget still begins from the exact current state.
     */
    void BoundInterruptedDrift()
    {
        float cosine = 1.0f;
        float sine   = 0.0f;
        PrepareRotation(current_.angle, cosine, sine);
        if(std::fabs(current_.left - cosine) > kPanDriftBound
           || std::fabs(current_.right - sine) > kPanDriftBound)
        {
            current_.left  = cosine;
            current_.right = sine;
        }
    }

    void Advance()
    {
        if(remaining_samples_ == 0U)
            return;

        const float old_left  = current_.left;
        const float old_right = current_.right;
        current_.left = rotation_cosine_ * old_left
                        - rotation_sine_ * old_right;
        current_.right = rotation_sine_ * old_left
                         + rotation_cosine_ * old_right;
        current_.angle += angle_step_;
        --remaining_samples_;
        if(remaining_samples_ == 0U)
            current_ = target_;
    }

    EqualPowerPanConfiguration current_;
    EqualPowerPanConfiguration target_;
    float    rotation_cosine_   = 1.0f;
    float    rotation_sine_     = 0.0f;
    float    angle_step_        = 0.0f;
    uint32_t trajectory_samples_ = 1U;
    uint32_t remaining_samples_  = 0U;
};

} // namespace dsp
} // namespace variasynth
