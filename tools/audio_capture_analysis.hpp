#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace variasynth
{
namespace tools
{

struct CaptureChannelAnalysis
{
    uint64_t finite_samples          = 0U;
    uint64_t non_finite_samples      = 0U;
    uint64_t exact_zero_samples      = 0U;
    uint64_t over_092_samples        = 0U;
    uint64_t full_scale_samples      = 0U;
    double   peak_absolute           = 0.0;
    double   rms                     = 0.0;
    double   dc_mean                 = 0.0;
};

struct StereoCaptureAnalysis
{
    uint64_t               frames = 0U;
    CaptureChannelAnalysis left;
    CaptureChannelAnalysis right;
};

namespace detail
{

struct CaptureAccumulator
{
    CaptureChannelAnalysis result;
    long double             sum         = 0.0L;
    long double             sum_squares = 0.0L;

    void Add(float sample)
    {
        if(!std::isfinite(sample))
        {
            ++result.non_finite_samples;
            return;
        }

        ++result.finite_samples;
        if(sample == 0.0f)
            ++result.exact_zero_samples;
        const float magnitude = std::fabs(sample);
        result.peak_absolute = std::max(
            result.peak_absolute, static_cast<double>(magnitude));
        if(magnitude > 0.92f)
            ++result.over_092_samples;
        if(magnitude >= 1.0f)
            ++result.full_scale_samples;
        sum += static_cast<long double>(sample);
        sum_squares += static_cast<long double>(sample)
                       * static_cast<long double>(sample);
    }

    CaptureChannelAnalysis Finish()
    {
        if(result.finite_samples != 0U)
        {
            const long double count
                = static_cast<long double>(result.finite_samples);
            result.dc_mean = static_cast<double>(sum / count);
            result.rms = static_cast<double>(std::sqrt(sum_squares / count));
        }
        return result;
    }
};

} // namespace detail

inline StereoCaptureAnalysis AnalyzeStereoCapture(const float* samples,
                                                   uint64_t     frames)
{
    StereoCaptureAnalysis analysis;
    analysis.frames = frames;
    if(samples == nullptr)
        return analysis;

    detail::CaptureAccumulator left;
    detail::CaptureAccumulator right;
    for(uint64_t frame = 0U; frame < frames; ++frame)
    {
        left.Add(samples[frame * 2U]);
        right.Add(samples[frame * 2U + 1U]);
    }
    analysis.left  = left.Finish();
    analysis.right = right.Finish();
    return analysis;
}

} // namespace tools
} // namespace variasynth
