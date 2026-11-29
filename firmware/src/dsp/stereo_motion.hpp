#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "dsp/primitives.hpp"
#include "dsp/stereo_frame.hpp"

namespace variasynth
{

/** Player-facing state for the one global stereo-motion facility. */
struct StereoMotionProgram
{
    float mix           = 0.0f;
    float rate_hz       = 0.35f;
    float depth_seconds = 0.0015f;
};

namespace dsp
{

static constexpr std::size_t kStereoMotionDelaySize = 512U;
static constexpr std::size_t kStereoMotionDelayMask
    = kStereoMotionDelaySize - 1U;
static constexpr uint32_t kStereoMotionPrimeFrames = 433U;
static constexpr float    kStereoMotionSampleRate  = 48000.0f;
static constexpr float    kStereoMotionCenterSamples = 288.0f;
static constexpr float    kStereoMotionMaximumDepthSamples = 144.0f;
static constexpr uint32_t kStereoMotionMinimumPhaseIncrement = 4474U;
static constexpr uint32_t kStereoMotionMaximumPhaseIncrement = 178957U;

/** Caller-owned zero-initialized history for the global stereo motion. */
struct alignas(32) StereoMotionDelayStorage
{
    std::array<float, kStereoMotionDelaySize> left  = {};
    std::array<float, kStereoMotionDelaySize> right = {};
};

static_assert(sizeof(StereoMotionDelayStorage) == 4096U,
              "stereo-motion history must remain exactly 4 KiB");
static_assert(alignof(StereoMotionDelayStorage) == 32U,
              "stereo-motion history must remain 32-byte aligned");

/** Immutable render target prepared from one complete global Program. */
struct StereoMotionConfiguration
{
    float    mix             = 0.0f;
    uint32_t phase_increment = 31317U;
    float    depth_samples   = 72.0f;
};

inline bool IsValidStereoMotionConfiguration(
    const StereoMotionConfiguration& configuration)
{
    return std::isfinite(configuration.mix)
           && configuration.mix >= 0.0f && configuration.mix <= 0.5f
           && configuration.phase_increment
                  >= kStereoMotionMinimumPhaseIncrement
           && configuration.phase_increment
                  <= kStereoMotionMaximumPhaseIncrement
           && std::isfinite(configuration.depth_samples)
           && configuration.depth_samples >= 0.0f
           && configuration.depth_samples
                  <= kStereoMotionMaximumDepthSamples;
}

inline bool TryPrepareStereoMotion(
    const StereoMotionProgram& program,
    float                      sample_rate,
    StereoMotionConfiguration* output)
{
    if(output == nullptr || !std::isfinite(program.mix)
       || !std::isfinite(program.rate_hz)
       || !std::isfinite(program.depth_seconds)
       || !std::isfinite(sample_rate)
       || sample_rate != kStereoMotionSampleRate)
        return false;

    const float mix = Clamp(program.mix, 0.0f, 0.5f);
    const float rate_hz = Clamp(program.rate_hz, 0.05f, 2.0f);
    const float depth_seconds
        = Clamp(program.depth_seconds, 0.0f, 0.003f);
    const double increment
        = static_cast<double>(rate_hz)
          * 4294967296.0 / static_cast<double>(sample_rate);

    StereoMotionConfiguration prepared;
    prepared.mix = mix;
    prepared.phase_increment
        = static_cast<uint32_t>(increment + 0.5);
    prepared.depth_samples = depth_seconds * sample_rate;

    const float minimum_tap
        = kStereoMotionCenterSamples - prepared.depth_samples;
    const float maximum_tap
        = kStereoMotionCenterSamples + prepared.depth_samples;
    if(minimum_tap < 1.0f
       || maximum_tap + 1.0f
              > static_cast<float>(kStereoMotionDelaySize)
       || !IsValidStereoMotionConfiguration(prepared))
        return false;

    *output = prepared;
    return true;
}

inline float ReadStereoMotionDelay(
    const std::array<float, kStereoMotionDelaySize>& ring,
    std::size_t                                       next_write_index,
    float                                             delay_samples)
{
    const std::size_t integer_delay
        = static_cast<std::size_t>(delay_samples);
    const float fraction
        = delay_samples - static_cast<float>(integer_delay);
    const std::size_t newest
        = (next_write_index - 1U - integer_delay)
          & kStereoMotionDelayMask;
    const std::size_t older = (newest - 1U) & kStereoMotionDelayMask;
    return Lerp(ring[newest], ring[older], fraction);
}

/**
 * One feed-forward, quadrature-modulated stereo microdelay.
 *
 * Mutable delay and trajectory state belongs to this physical Block. Stable
 * dry bypass is block-level exact: no history access or sine lookup occurs.
 */
class StereoMotion
{
  public:
    static constexpr float kSmoothingSeconds   = 0.020f;
    static constexpr float kTrajectoryResidual = 0.001f;

    bool Init(float                     sample_rate,
              const SineTable*          sine_table,
              StereoMotionDelayStorage& storage)
    {
        sine_table_ = sine_table;
        storage_    = &storage;
        if(!std::isfinite(sample_rate)
           || sample_rate != kStereoMotionSampleRate
           || sine_table_ == nullptr)
        {
            sine_table_ = nullptr;
            storage_    = nullptr;
            ResetState();
            return false;
        }

        trajectory_coefficient_
            = 1.0f
              - std::exp(-kLnOneThousand
                         / (kSmoothingSeconds * sample_rate));
        Reset();
        return true;
    }

    void Reset()
    {
        ResetState();
        if(storage_ == nullptr)
            return;
        for(std::size_t index = 0U; index < kStereoMotionDelaySize; ++index)
        {
            storage_->left[index]  = 0.0f;
            storage_->right[index] = 0.0f;
        }
    }

    bool SetTarget(const StereoMotionConfiguration& configuration)
    {
        if(storage_ == nullptr || sine_table_ == nullptr
           || !IsValidStereoMotionConfiguration(configuration))
            return false;

        if(priming_remaining_ > 0U)
        {
            if(configuration.mix == 0.0f)
            {
                current_           = configuration;
                start_             = configuration;
                target_            = configuration;
                trajectory_        = 1.0f;
                moving_            = false;
                priming_remaining_ = 0U;
                return true;
            }

            // Rate and depth are inaudible while priming. Apply their latest
            // values directly without moving the fixed completion boundary.
            current_.phase_increment = configuration.phase_increment;
            current_.depth_samples   = configuration.depth_samples;
            start_                    = current_;
            target_                   = configuration;
            return true;
        }

        if(IsExactDry())
        {
            if(configuration.mix == 0.0f)
            {
                current_    = configuration;
                start_      = configuration;
                target_     = configuration;
                trajectory_ = 1.0f;
                return true;
            }

            current_.phase_increment = configuration.phase_increment;
            current_.depth_samples   = configuration.depth_samples;
            current_.mix             = 0.0f;
            start_                    = current_;
            target_                   = configuration;
            trajectory_               = 0.0f;
            moving_                   = false;
            priming_remaining_         = kStereoMotionPrimeFrames;
            return true;
        }

        if(moving_ && ConfigurationEqual(target_, configuration))
            return true;
        if(ConfigurationEqual(current_, configuration))
        {
            start_      = configuration;
            target_     = configuration;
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

    bool ProcessBlock(StereoFrame* frames,
                      std::size_t  frame_count,
                      float        input_gain = 1.0f)
    {
        if(frames == nullptr || storage_ == nullptr || sine_table_ == nullptr
           || !std::isfinite(input_gain))
            return true;
        if(frame_count == 0U)
            return IsExactDry();

        if(IsExactDry())
        {
            AdvanceDryPhase(frame_count);
            return true;
        }

        for(std::size_t frame = 0U; frame < frame_count; ++frame)
        {
            const StereoFrame input = {
                frames[frame].left * input_gain,
                frames[frame].right * input_gain,
            };
            if(priming_remaining_ > 0U)
            {
                frames[frame] = input;
                Capture(input);
                phase_ += current_.phase_increment;
                --priming_remaining_;
                if(priming_remaining_ == 0U)
                    BeginWetTrajectory();
                continue;
            }

            if(moving_)
                AdvanceTrajectory();
            if(IsExactDry())
            {
                frames[frame] = input;
                for(std::size_t remaining = frame + 1U;
                    remaining < frame_count;
                    ++remaining)
                {
                    frames[remaining].left *= input_gain;
                    frames[remaining].right *= input_gain;
                }
                AdvanceDryPhase(frame_count - frame);
                return false;
            }

            Capture(input);

            const float left_delay
                = kStereoMotionCenterSamples
                  + current_.depth_samples
                        * sine_table_->LookupQ0_32(phase_);
            const float right_delay
                = kStereoMotionCenterSamples
                  + current_.depth_samples
                        * sine_table_->LookupQ0_32(
                            phase_ + 0x40000000U);
            const float delayed_left
                = ReadStereoMotionDelay(
                    storage_->left, write_index_, left_delay);
            const float delayed_right
                = ReadStereoMotionDelay(
                    storage_->right, write_index_, right_delay);
            frames[frame].left
                = Lerp(input.left, delayed_left, current_.mix);
            frames[frame].right
                = Lerp(input.right, delayed_right, current_.mix);
            phase_ += current_.phase_increment;
        }
        return false;
    }

    bool IsExactDry() const
    {
        return priming_remaining_ == 0U && !moving_
               && current_.mix == 0.0f && target_.mix == 0.0f;
    }
    bool IsPriming() const { return priming_remaining_ > 0U; }
    bool IsMoving() const { return moving_; }
    uint32_t PrimingFramesRemaining() const { return priming_remaining_; }
    uint32_t Phase() const { return phase_; }
    std::size_t WriteIndex() const { return write_index_; }
    float TrajectoryCoefficient() const { return trajectory_coefficient_; }
    const StereoMotionConfiguration& CurrentConfiguration() const
    {
        return current_;
    }
    const StereoMotionConfiguration& TargetConfiguration() const
    {
        return target_;
    }

    bool StateIsFiniteAndBounded() const
    {
        if(storage_ == nullptr || sine_table_ == nullptr
           || !IsValidStereoMotionConfiguration(current_)
           || !IsValidStereoMotionConfiguration(start_)
           || !IsValidStereoMotionConfiguration(target_)
           || !std::isfinite(trajectory_coefficient_)
           || trajectory_coefficient_ <= 0.0f
           || trajectory_coefficient_ > 1.0f
           || !std::isfinite(trajectory_) || trajectory_ < 0.0f
           || trajectory_ > 1.0f
           || write_index_ >= kStereoMotionDelaySize
           || priming_remaining_ > kStereoMotionPrimeFrames)
            return false;
        for(std::size_t index = 0U; index < kStereoMotionDelaySize; ++index)
        {
            if(!IsFiniteAndNormal(storage_->left[index])
               || !IsFiniteAndNormal(storage_->right[index]))
                return false;
        }
        return true;
    }

  private:
    static bool ConfigurationEqual(
        const StereoMotionConfiguration& first,
        const StereoMotionConfiguration& second)
    {
        return first.mix == second.mix
               && first.phase_increment == second.phase_increment
               && first.depth_samples == second.depth_samples;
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

    void ResetState()
    {
        current_               = {};
        start_                 = current_;
        target_                = current_;
        trajectory_            = 1.0f;
        phase_                 = 0U;
        write_index_           = 0U;
        priming_remaining_     = 0U;
        moving_                = false;
    }

    void AdvanceDryPhase(std::size_t frame_count)
    {
        const uint64_t advance
            = static_cast<uint64_t>(current_.phase_increment)
              * static_cast<uint64_t>(frame_count);
        phase_ += static_cast<uint32_t>(advance);
    }

    void Capture(const StereoFrame& frame)
    {
        storage_->left[write_index_]  = FlushSmall(frame.left);
        storage_->right[write_index_] = FlushSmall(frame.right);
        write_index_ = (write_index_ + 1U) & kStereoMotionDelayMask;
    }

    void BeginWetTrajectory()
    {
        start_      = current_;
        trajectory_ = 0.0f;
        moving_     = !ConfigurationEqual(current_, target_);
        if(!moving_)
            trajectory_ = 1.0f;
    }

    void AdvanceTrajectory()
    {
        trajectory_
            += trajectory_coefficient_ * (1.0f - trajectory_);
        if(1.0f - trajectory_ <= kTrajectoryResidual)
        {
            current_    = target_;
            trajectory_ = 1.0f;
            moving_     = false;
            return;
        }

        current_.mix = Lerp(start_.mix, target_.mix, trajectory_);
        current_.depth_samples = Lerp(start_.depth_samples,
                                      target_.depth_samples,
                                      trajectory_);
        const float phase_increment
            = Lerp(static_cast<float>(start_.phase_increment),
                   static_cast<float>(target_.phase_increment),
                   trajectory_);
        current_.phase_increment
            = static_cast<uint32_t>(phase_increment + 0.5f);
    }

    const SineTable*          sine_table_ = nullptr;
    StereoMotionDelayStorage* storage_    = nullptr;
    StereoMotionConfiguration current_;
    StereoMotionConfiguration start_;
    StereoMotionConfiguration target_;
    float    trajectory_coefficient_ = 1.0f;
    float    trajectory_             = 1.0f;
    uint32_t phase_                  = 0U;
    std::size_t write_index_         = 0U;
    uint32_t priming_remaining_      = 0U;
    bool     moving_                 = false;
};

} // namespace dsp
} // namespace variasynth
