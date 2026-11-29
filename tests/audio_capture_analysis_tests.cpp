#include "audio_capture_analysis.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>

namespace
{

int failures = 0;

void Expect(bool condition, const char* message)
{
    if(condition)
        return;
    std::cerr << "FAIL: " << message << '\n';
    ++failures;
}

bool Near(double value, double expected, double tolerance = 1.0e-12)
{
    return std::fabs(value - expected) <= tolerance;
}

void TestFiniteMetrics()
{
    const float samples[] = {
        0.0f, 0.5f,
        0.5f, -0.5f,
        -0.5f, 1.0f,
        1.0f, -1.25f,
    };
    const auto analysis
        = variasynth::tools::AnalyzeStereoCapture(samples, 4U);

    Expect(analysis.frames == 4U, "analysis must retain the frame count");
    Expect(analysis.left.finite_samples == 4U
               && analysis.right.finite_samples == 4U,
           "finite stereo samples must be counted independently");
    Expect(analysis.left.non_finite_samples == 0U
               && analysis.right.non_finite_samples == 0U,
           "finite input must not report non-finite samples");
    Expect(analysis.left.exact_zero_samples == 1U
               && analysis.right.exact_zero_samples == 0U,
           "exact zeros must be reported per channel");
    Expect(analysis.left.over_092_samples == 1U
               && analysis.right.over_092_samples == 2U,
           "capture-domain samples over 0.92 must be counted strictly");
    Expect(analysis.left.full_scale_samples == 1U
               && analysis.right.full_scale_samples == 2U,
           "full-scale samples must include magnitudes at or above one");
    Expect(Near(analysis.left.peak_absolute, 1.0)
               && Near(analysis.right.peak_absolute, 1.25),
           "peak magnitude must be reported per channel");
    Expect(Near(analysis.left.dc_mean, 0.25)
               && Near(analysis.right.dc_mean, -0.0625),
           "DC mean must retain sample sign");
    Expect(Near(analysis.left.rms, std::sqrt(0.375))
               && Near(analysis.right.rms, std::sqrt(0.765625)),
           "RMS must use every finite sample");
}

void TestNonFiniteMetrics()
{
    const float samples[] = {
        std::numeric_limits<float>::quiet_NaN(), 0.25f,
        std::numeric_limits<float>::infinity(), -0.25f,
        -std::numeric_limits<float>::infinity(), 0.0f,
    };
    const auto analysis
        = variasynth::tools::AnalyzeStereoCapture(samples, 3U);

    Expect(analysis.left.finite_samples == 0U
               && analysis.left.non_finite_samples == 3U,
           "non-finite samples must be counted and excluded from metrics");
    Expect(analysis.left.peak_absolute == 0.0
               && analysis.left.rms == 0.0
               && analysis.left.dc_mean == 0.0,
           "a channel with no finite samples must retain bounded zeros");
    Expect(analysis.right.finite_samples == 3U
               && analysis.right.non_finite_samples == 0U,
           "a clean partner channel must remain independently measurable");
    Expect(Near(analysis.right.rms, std::sqrt(0.041666666666666664)),
           "finite metrics must ignore the partner channel's invalid data");
}

void TestEmptyMetrics()
{
    const auto analysis
        = variasynth::tools::AnalyzeStereoCapture(nullptr, 0U);
    Expect(analysis.frames == 0U && analysis.left.finite_samples == 0U
               && analysis.right.finite_samples == 0U,
           "an empty capture must produce an empty bounded result");
}

void TestLimiterThresholdBoundary()
{
    const float samples[] = {0.92f, -0.92f};
    const auto analysis
        = variasynth::tools::AnalyzeStereoCapture(samples, 1U);
    Expect(analysis.left.over_092_samples == 0U
               && analysis.right.over_092_samples == 0U,
           "the capture-domain 0.92 threshold must be strict");
}

} // namespace

int main()
{
    TestFiniteMetrics();
    TestNonFiniteMetrics();
    TestEmptyMetrics();
    TestLimiterThresholdBoundary();
    if(failures != 0)
    {
        std::cerr << failures << " audio-capture analysis test(s) failed\n";
        return EXIT_FAILURE;
    }
    std::cout << "Audio-capture analysis tests passed\n";
    return EXIT_SUCCESS;
}
