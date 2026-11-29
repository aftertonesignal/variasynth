#include "dsp/output_filter.hpp"

#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iomanip>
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

bool BitEqual(float first, float second)
{
    uint32_t first_bits  = 0U;
    uint32_t second_bits = 0U;
    std::memcpy(&first_bits, &first, sizeof(first_bits));
    std::memcpy(&second_bits, &second, sizeof(second_bits));
    return first_bits == second_bits;
}

variasynth::dsp::OutputFilterConfiguration Prepare(float cutoff_hz,
                                                    float resonance,
                                                    bool  bypass)
{
    variasynth::dsp::OutputFilterConfiguration configuration;
    Expect(variasynth::dsp::TryPrepareOutputFilter(
               cutoff_hz, resonance, bypass, 48000.0f, &configuration),
           "legal output-filter target must prepare");
    return configuration;
}

variasynth::dsp::OutputFilterContourConfiguration PrepareContour(
    float cutoff_hz,
    float depth_octaves,
    float velocity,
    float decay_seconds,
    bool  bypass = false)
{
    const auto base = Prepare(cutoff_hz, 0.0f, bypass);
    variasynth::dsp::OutputFilterContourConfiguration configuration;
    Expect(variasynth::dsp::TryPrepareOutputFilterContour(
               cutoff_hz,
               depth_octaves,
               velocity,
               decay_seconds,
               48000.0f,
               base,
               &configuration),
           "legal output-filter contour must prepare");
    return configuration;
}

void TestPreparationAndBypassIdentity()
{
    using variasynth::dsp::OutputFilterConfiguration;
    using variasynth::dsp::StereoOutputFilter;
    using variasynth::dsp::TryPrepareOutputFilter;

    OutputFilterConfiguration configuration;
    Expect(!TryPrepareOutputFilter(
               1000.0f, 0.0f, false, 48000.0f, nullptr),
           "null prepared-filter target must fail closed");
    Expect(!TryPrepareOutputFilter(
               std::numeric_limits<float>::quiet_NaN(),
               0.0f,
               false,
               48000.0f,
               &configuration)
               && !TryPrepareOutputFilter(1000.0f,
                                          std::numeric_limits<float>::infinity(),
                                          false,
                                          48000.0f,
                                          &configuration)
               && !TryPrepareOutputFilter(
                   1000.0f, 0.0f, false, 0.0f, &configuration),
           "non-finite or invalid prepared-filter inputs must fail closed");

    OutputFilterConfiguration invalid_configuration;
    invalid_configuration.wet = 0.5f;
    StereoOutputFilter invalid_filter;
    invalid_filter.Init(48000.0f);
    Expect(!invalid_filter.Start(invalid_configuration),
           "a prepared filter target must be exact dry or exact wet");
    invalid_configuration       = {};
    invalid_configuration.g     = 1000.0f;
    invalid_configuration.wet   = 1.0f;
    Expect(!invalid_filter.Start(invalid_configuration),
           "a prepared filter target must stay inside the prewarped domain");

    Expect(TryPrepareOutputFilter(
               -1000.0f, -1000.0f, false, 48000.0f, &configuration)
               && std::fabs(
                      configuration.g
                      - std::tan(
                          variasynth::dsp::kPi * 40.0f / 48000.0f))
                      <= 1.0e-6f
               && configuration.damping == 1.41421356237f,
           "finite low filter inputs must clamp to declared minima");
    Expect(TryPrepareOutputFilter(
               1.0e9f, 1.0e9f, false, 48000.0f, &configuration)
               && std::fabs(
                      configuration.g
                      - std::tan(
                          variasynth::dsp::kPi * 18000.0f / 48000.0f))
                      <= 1.0e-6f
               && configuration.damping == 0.5f,
           "finite high filter inputs must clamp to declared maxima");

    StereoOutputFilter filter;
    filter.Init(48000.0f);
    const auto bypass = Prepare(18000.0f, 1.0f, true);
    Expect(filter.Start(bypass) && filter.IsExactBypass(),
           "prepared bypass must start at exact dry state");
    uint32_t noise = 0x9e3779b9U;
    for(std::size_t frame = 0U; frame < 8192U; ++frame)
    {
        noise ^= noise << 13U;
        noise ^= noise >> 17U;
        noise ^= noise << 5U;
        const float left
            = (static_cast<float>(noise & 0xffffU) / 32768.0f - 1.0f)
              * 0.75f;
        const float right = -0.73f * left;
        const auto output = filter.Process(left, right);
        Expect(BitEqual(output.left, left) && BitEqual(output.right, right),
               "stable bypass must return both dry samples bit-exactly");
        Expect(filter.StateIsFiniteAndNormal(),
               "stable bypass state must remain exact finite zero");
    }
}

void TestKeyTrackingPreparationAndLifecycle()
{
    using variasynth::dsp::IsValidOutputFilterContourConfiguration;
    using variasynth::dsp::OutputFilterContourConfiguration;
    using variasynth::dsp::OutputFilterConfiguration;
    using variasynth::dsp::StereoOutputFilter;
    using variasynth::dsp::TryComputeTrackedOutputFilterCutoff;
    using variasynth::dsp::TryPrepareOutputFilterKeyRatio;
    using variasynth::dsp::TryPrepareTrackedOutputFilter;

    float ratio = 0.0f;
    Expect(!TryPrepareOutputFilterKeyRatio(0, 60U, nullptr)
               && !TryPrepareOutputFilterKeyRatio(0, 128U, &ratio),
           "key-ratio preparation must reject null output and invalid notes");

    bool neutral_exact = true;
    for(uint16_t note = 0U; note <= 127U; ++note)
    {
        ratio = 0.0f;
        neutral_exact
            = neutral_exact
              && TryPrepareOutputFilterKeyRatio(
                  0, static_cast<uint8_t>(note), &ratio)
              && BitEqual(ratio, 1.0f);
    }
    Expect(neutral_exact,
           "neutral tracking must prepare exact one for every MIDI note");

    const int16_t maximum
        = variasynth::dsp::kMaximumOutputFilterTrackingQ15;
    float positive_low  = 0.0f;
    float positive_root = 0.0f;
    float positive_high = 0.0f;
    float negative_low  = 0.0f;
    float negative_root = 0.0f;
    float negative_high = 0.0f;
    Expect(TryPrepareOutputFilterKeyRatio(maximum, 48U, &positive_low)
               && TryPrepareOutputFilterKeyRatio(
                   maximum, 60U, &positive_root)
               && TryPrepareOutputFilterKeyRatio(
                   maximum, 72U, &positive_high)
               && TryPrepareOutputFilterKeyRatio(
                   -maximum, 48U, &negative_low)
               && TryPrepareOutputFilterKeyRatio(
                   -maximum, 60U, &negative_root)
               && TryPrepareOutputFilterKeyRatio(
                   -maximum, 72U, &negative_high),
           "both tracking endpoints must prepare around C4");
    Expect(BitEqual(positive_low, 0.5f)
               && BitEqual(positive_root, 1.0f)
               && BitEqual(positive_high, 2.0f)
               && BitEqual(negative_low, 2.0f)
               && BitEqual(negative_root, 1.0f)
               && BitEqual(negative_high, 0.5f),
           "full tracking must produce exact octave relationships");

    bool c4_exact = true;
    for(int32_t depth = -32768; depth <= 32767; depth += 4095)
    {
        ratio = 0.0f;
        c4_exact = c4_exact
                   && TryPrepareOutputFilterKeyRatio(
                       static_cast<int16_t>(depth), 60U, &ratio)
                   && BitEqual(ratio, 1.0f);
    }
    Expect(c4_exact,
           "C4 must remain exact one throughout the stored tracking range");

    const int16_t endpoint_depths[] = {
        std::numeric_limits<int16_t>::min(), -maximum, 0, maximum};
    bool endpoint_domain_is_finite = true;
    for(int16_t depth : endpoint_depths)
    {
        for(uint16_t note = 0U; note <= 127U; ++note)
        {
            ratio = 0.0f;
            endpoint_domain_is_finite
                = endpoint_domain_is_finite
                  && TryPrepareOutputFilterKeyRatio(
                      depth, static_cast<uint8_t>(note), &ratio)
                  && std::isfinite(ratio) && ratio >= 1.0f / 64.0f
                  && ratio <= 64.0f;
        }
    }
    Expect(endpoint_domain_is_finite,
           "every MIDI note must remain finite at every stored tracking endpoint");

    float tracked_cutoff = 0.0f;
    Expect(!TryComputeTrackedOutputFilterCutoff(
               1000.0f, 1.0f, 48000.0f, nullptr)
               && !TryComputeTrackedOutputFilterCutoff(
                   1000.0f,
                   std::numeric_limits<float>::quiet_NaN(),
                   48000.0f,
                   &tracked_cutoff)
               && !TryComputeTrackedOutputFilterCutoff(
                   1000.0f, 65.0f, 48000.0f, &tracked_cutoff),
           "tracked cutoff preparation must fail closed on invalid inputs");
    Expect(TryComputeTrackedOutputFilterCutoff(
               1000.0f, 2.0f, 48000.0f, &tracked_cutoff)
               && BitEqual(tracked_cutoff, 2000.0f),
           "tracked cutoff must multiply the raw base in physical hertz");
    Expect(TryComputeTrackedOutputFilterCutoff(
               10.0f, 2.0f, 48000.0f, &tracked_cutoff)
               && BitEqual(tracked_cutoff, 40.0f)
               && TryComputeTrackedOutputFilterCutoff(
                   10000.0f, 2.0f, 48000.0f, &tracked_cutoff)
               && BitEqual(tracked_cutoff, 18000.0f)
               && TryComputeTrackedOutputFilterCutoff(
                   std::numeric_limits<float>::max(),
                   64.0f,
                   48000.0f,
                   &tracked_cutoff)
               && BitEqual(tracked_cutoff, 18000.0f),
           "tracked cutoff must reach exact clamps without finite overflow");

    OutputFilterConfiguration tracked;
    const auto direct = Prepare(2000.0f, 0.65f, false);
    Expect(TryPrepareTrackedOutputFilter(
               1000.0f, 0.65f, false, 2.0f, 48000.0f, &tracked)
               && BitEqual(tracked.g, direct.g)
               && BitEqual(tracked.damping, direct.damping)
               && BitEqual(tracked.wet, direct.wet),
           "tracked preparation must equal direct preparation at physical cutoff");

    OutputFilterContourConfiguration contour
        = PrepareContour(2000.0f, 2.0f, 1.0f, 0.005f);
    contour.key_ratio = 2.0f;
    Expect(IsValidOutputFilterContourConfiguration(contour),
           "active contour must accept a finite captured key ratio");
    StereoOutputFilter filter;
    filter.Init(48000.0f);
    Expect(filter.Start(tracked, contour)
               && BitEqual(filter.KeyRatio(), 2.0f),
           "filter start must capture the note-owned key ratio");
    for(uint32_t frame = 0U; frame < contour.duration_samples; ++frame)
        filter.Process(0.13f, -0.09f);
    Expect(!filter.ContourIsActive()
               && BitEqual(filter.KeyRatio(), 2.0f),
           "contour completion must retain key tracking");

    const auto bypass = Prepare(18000.0f, 0.0f, true);
    Expect(filter.SetTarget(bypass),
           "tracked filter must accept live bypass");
    for(uint32_t frame = 0U; frame < 4096U && filter.IsMoving(); ++frame)
        filter.Process(0.13f, -0.09f);
    Expect(filter.IsExactBypass() && BitEqual(filter.KeyRatio(), 2.0f),
           "bypass cancellation must retain key tracking");
    Expect(filter.SetTarget(Prepare(500.0f, 0.8f, true))
               && filter.IsExactBypass()
               && BitEqual(filter.KeyRatio(), 2.0f),
           "dry target changes must retain key tracking");
    Expect(filter.SetTarget(tracked),
           "tracked filter must re-engage after bypass");
    for(uint32_t frame = 0U; frame < 4096U && filter.IsMoving(); ++frame)
        filter.Process(0.13f, -0.09f);
    Expect(!filter.IsExactBypass() && !filter.ContourIsActive()
               && BitEqual(filter.KeyRatio(), 2.0f),
           "re-engagement must use retained tracking without restarting contour");

    OutputFilterContourConfiguration invalid;
    invalid.key_ratio = std::numeric_limits<float>::quiet_NaN();
    Expect(!IsValidOutputFilterContourConfiguration(invalid),
           "non-finite note tracking must fail closed");
    invalid           = {};
    invalid.key_ratio = 65.0f;
    Expect(!IsValidOutputFilterContourConfiguration(invalid),
           "out-of-domain note tracking must fail closed");
}

struct DoubleState
{
    double one = 0.0;
    double two = 0.0;
};

struct DoubleOutputs
{
    double band;
    double low;
};

DoubleOutputs ProcessReferenceOutputs(double input,
                                      double g,
                                      double damping,
                                      DoubleState& state)
{
    const double a1 = 1.0 / (1.0 + g * (g + damping));
    const double a2 = g * a1;
    const double a3 = g * a2;
    const double v3 = input - state.two;
    const double v1 = a1 * state.one + a2 * v3;
    const double v2 = state.two + a2 * state.one + a3 * v3;
    state.one       = 2.0 * v1 - state.one;
    state.two       = 2.0 * v2 - state.two;
    return {v1, v2};
}

double SelectReferenceResponse(double              input,
                               double              damping,
                               int8_t              response_q7,
                               const DoubleOutputs& response)
{
    using namespace variasynth::dsp;
    if(response_q7 == kLowpassOutputFilterResponseQ7)
        return response.low;
    if(response_q7 == kBandpassOutputFilterResponseQ7)
        return response.band;
    const double position
        = static_cast<double>(response_q7)
          / static_cast<double>(kMaximumOutputFilterResponseQ7);
    if(position < 0.0)
        return response.low
               + (response.band - response.low) * (position + 1.0);
    const double high
        = input - damping * response.band - response.low;
    if(response_q7 == kHighpassOutputFilterResponseQ7)
        return high;
    return response.band + (high - response.band) * position;
}

double ProcessReference(double input,
                        double g,
                        double damping,
                        DoubleState& state)
{
    return ProcessReferenceOutputs(input, g, damping, state).low;
}

void TestDoublePrecisionReferenceAgreement()
{
    double maximum_error = 0.0;
    const float cutoffs[]    = {40.0f, 1000.0f, 18000.0f};
    const float resonances[] = {0.0f, 1.0f};
    for(float cutoff : cutoffs)
    {
        for(float resonance : resonances)
        {
            const auto configuration = Prepare(cutoff, resonance, false);
            variasynth::dsp::StereoOutputFilter filter;
            filter.Init(48000.0f);
            Expect(filter.Start(configuration),
                   "reference fixture must start its filter");
            DoubleState left_state;
            DoubleState right_state;
            const double g = std::tan(
                3.14159265358979323846 * static_cast<double>(cutoff)
                / 48000.0);
            const double damping
                = 1.4142135623730950488
                  + (0.5 - 1.4142135623730950488)
                        * static_cast<double>(resonance);
            for(std::size_t frame = 0U; frame < 4096U; ++frame)
            {
                const float left
                    = frame == 0U
                          ? 1.0f
                          : 0.21f
                                * std::sin(0.013f
                                           * static_cast<float>(frame));
                const float right
                    = frame == 3U
                          ? -0.75f
                          : 0.17f
                                * std::cos(0.019f
                                           * static_cast<float>(frame));
                const auto output = filter.Process(left, right);
                const double reference_left
                    = ProcessReference(left, g, damping, left_state);
                const double reference_right
                    = ProcessReference(right, g, damping, right_state);
                const double left_error
                    = std::fabs(static_cast<double>(output.left)
                                - reference_left);
                const double right_error
                    = std::fabs(static_cast<double>(output.right)
                                - reference_right);
                maximum_error
                    = std::fmax(maximum_error,
                                std::fmax(left_error, right_error));
                Expect(left_error <= 2.0e-5 && right_error <= 2.0e-5,
                       "binary32 filter must agree with the independent double recurrence");
            }
        }
    }
    std::cout << "maximum binary32/double recurrence error: "
              << maximum_error << '\n';
}

std::complex<double> ReferenceResponseAtFrequency(double frequency,
                                                  double cutoff,
                                                  double damping,
                                                  int8_t response_q7)
{
    const std::complex<double> s(
        0.0,
        std::tan(3.14159265358979323846 * frequency / 48000.0)
            / std::tan(3.14159265358979323846 * cutoff / 48000.0));
    const std::complex<double> denominator
        = s * s + damping * s + 1.0;
    const std::complex<double> low  = 1.0 / denominator;
    const std::complex<double> band = s / denominator;
    const std::complex<double> high = s * s / denominator;
    if(response_q7 == variasynth::dsp::kLowpassOutputFilterResponseQ7)
        return low;
    if(response_q7 == variasynth::dsp::kBandpassOutputFilterResponseQ7)
        return band;
    if(response_q7 == variasynth::dsp::kHighpassOutputFilterResponseQ7)
        return high;
    const double response
        = static_cast<double>(response_q7)
          / static_cast<double>(
              variasynth::dsp::kMaximumOutputFilterResponseQ7);
    if(response < 0.0)
        return low + (band - low) * (response + 1.0);
    return band + (high - band) * response;
}

void TestResponseReferenceIdentityAndBounds()
{
    using namespace variasynth::dsp;

    Expect(IsValidOutputFilterResponse(kLowpassOutputFilterResponseQ7)
               && IsValidOutputFilterResponse(
                   kBandpassOutputFilterResponseQ7)
               && IsValidOutputFilterResponse(
                   kHighpassOutputFilterResponseQ7)
               && !IsValidOutputFilterResponse(
                   std::numeric_limits<int8_t>::min()),
           "only the symmetric signed output-filter response domain is valid");

    const auto base = Prepare(1200.0f, 0.4f, false);
    StereoOutputFilter rejected;
    rejected.Init(48000.0f);
    Expect(rejected.Start(base)
               && !rejected.Start(base,
                                  {},
                                  std::numeric_limits<int8_t>::min())
               && rejected.ResponseQ7()
                      == kLowpassOutputFilterResponseQ7,
           "invalid response must fail without mutating the physical filter");

    StereoOutputFilter implicit_low;
    StereoOutputFilter explicit_low;
    implicit_low.Init(48000.0f);
    explicit_low.Init(48000.0f);
    Expect(implicit_low.Start(base)
               && explicit_low.Start(base,
                                     {},
                                     kLowpassOutputFilterResponseQ7),
           "implicit and explicit low-pass fixtures must start");
    bool exact_low = true;
    for(std::size_t frame = 0U; frame < 8192U; ++frame)
    {
        const float left
            = frame == 0U
                  ? 1.0f
                  : 0.21f
                        * std::sin(0.017f * static_cast<float>(frame));
        const float right
            = frame == 2U
                  ? -0.75f
                  : 0.13f
                        * std::cos(0.023f * static_cast<float>(frame));
        const auto implicit = implicit_low.Process(left, right);
        const auto explicit_output = explicit_low.Process(left, right);
        exact_low = exact_low && BitEqual(implicit.left, explicit_output.left)
                    && BitEqual(implicit.right, explicit_output.right);
    }
    Expect(exact_low,
           "explicit reset response must preserve low-pass output bit for bit");

    const int8_t responses[] = {
        -127, -96, -64, -1, 0, 1, 63, 96, 127,
    };
    const float cutoffs[]    = {40.0f, 1000.0f, 18000.0f};
    const float resonances[] = {0.0f, 1.0f};
    const float frequencies[] = {
        17.0f, 71.0f, 233.0f, 997.0f, 3109.0f, 7907.0f, 17011.0f,
        22003.0f, 1301.0f,
    };
    double maximum_error = 0.0;
    for(float cutoff : cutoffs)
    {
        for(float resonance : resonances)
        {
            const double g = std::tan(
                3.14159265358979323846 * static_cast<double>(cutoff)
                / 48000.0);
            const double damping
                = 1.4142135623730950488
                  + (0.5 - 1.4142135623730950488)
                        * static_cast<double>(resonance);
            for(std::size_t response_index = 0U;
                response_index
                < sizeof(responses) / sizeof(responses[0]);
                ++response_index)
            {
                StereoOutputFilter filter;
                filter.Init(48000.0f);
                Expect(filter.Start(Prepare(cutoff, resonance, false),
                                    {},
                                    responses[response_index]),
                       "legal response reference fixture must start");
                DoubleState left_state;
                DoubleState right_state;
                const double phase_increment
                    = 2.0 * 3.14159265358979323846
                      * static_cast<double>(frequencies[response_index])
                      / 48000.0;
                for(std::size_t frame = 0U; frame < 4096U; ++frame)
                {
                    const float left
                        = frame == 0U
                              ? 1.0f
                              : 0.21f
                                    * std::sin(static_cast<float>(
                                        phase_increment
                                        * static_cast<double>(frame)));
                    const float right
                        = frame == 3U
                              ? -0.75f
                              : 0.17f
                                    * std::cos(static_cast<float>(
                                        phase_increment
                                        * static_cast<double>(frame)));
                    const auto output = filter.Process(left, right);
                    const auto reference_left_state
                        = ProcessReferenceOutputs(
                            left, g, damping, left_state);
                    const auto reference_right_state
                        = ProcessReferenceOutputs(
                            right, g, damping, right_state);
                    const double reference_left = SelectReferenceResponse(
                        left,
                        damping,
                        responses[response_index],
                        reference_left_state);
                    const double reference_right = SelectReferenceResponse(
                        right,
                        damping,
                        responses[response_index],
                        reference_right_state);
                    const double error = std::fmax(
                        std::fabs(static_cast<double>(output.left)
                                  - reference_left),
                        std::fabs(static_cast<double>(output.right)
                                  - reference_right));
                    maximum_error = std::fmax(maximum_error, error);
                    Expect(error <= 2.0e-5,
                           "binary32 response must agree with independent double state");
                }
            }
        }
    }
    std::cout << "maximum response binary32/double error: "
              << maximum_error << '\n';

    const double damping_values[] = {
        1.4142135623730950488, 1.0, 0.5,
    };
    double maximum_magnitude = 0.0;
    for(float cutoff : cutoffs)
    {
        for(double damping : damping_values)
        {
            for(int response = -127; response <= 127; ++response)
            {
                for(std::size_t bin = 0U; bin < 1024U; ++bin)
                {
                    const double frequency
                        = std::pow(23952.0,
                                   static_cast<double>(bin)
                                       / 1023.0);
                    maximum_magnitude = std::fmax(
                        maximum_magnitude,
                        std::abs(ReferenceResponseAtFrequency(
                            frequency,
                            cutoff,
                            damping,
                            static_cast<int8_t>(response))));
                }
            }
        }
    }
    std::cout << "maximum response transfer magnitude: "
              << maximum_magnitude << '\n';
    Expect(maximum_magnitude <= 2.08,
           "the full response morph must remain inside its declared gain bound");

    const double low_dc = std::abs(ReferenceResponseAtFrequency(
        0.0, 1000.0, 1.4142135623730950488, -127));
    const double band_dc = std::abs(ReferenceResponseAtFrequency(
        0.0, 1000.0, 1.4142135623730950488, 0));
    const double high_dc = std::abs(ReferenceResponseAtFrequency(
        0.0, 1000.0, 1.4142135623730950488, 127));
    const double band_cutoff = std::abs(ReferenceResponseAtFrequency(
        1000.0, 1000.0, 1.4142135623730950488, 0));
    const double high_top = std::abs(ReferenceResponseAtFrequency(
        23952.0, 1000.0, 1.4142135623730950488, 127));
    Expect(std::fabs(low_dc - 1.0) <= 1.0e-12 && band_dc == 0.0
               && high_dc == 0.0
               && std::fabs(band_cutoff
                            - 1.0 / std::sqrt(2.0))
                      <= 1.0e-12
               && high_top >= 0.999999,
           "response endpoints must retain their declared spectral direction");
}

void TestContourPreparationAndVelocity()
{
    using variasynth::dsp::IsValidOutputFilterContourConfiguration;
    using variasynth::dsp::OutputFilterContourConfiguration;
    using variasynth::dsp::StereoOutputFilter;
    using variasynth::dsp::TryPrepareOutputFilterContour;

    const auto base = Prepare(1000.0f, 0.0f, false);
    OutputFilterContourConfiguration contour;
    Expect(!TryPrepareOutputFilterContour(1000.0f,
                                          3.0f,
                                          1.0f,
                                          0.25f,
                                          48000.0f,
                                          base,
                                          nullptr),
           "null prepared-contour target must fail closed");
    Expect(!TryPrepareOutputFilterContour(
               std::numeric_limits<float>::quiet_NaN(),
               3.0f,
               1.0f,
               0.25f,
               48000.0f,
               base,
               &contour)
               && !TryPrepareOutputFilterContour(
                   1000.0f,
                   std::numeric_limits<float>::infinity(),
                   1.0f,
                   0.25f,
                   48000.0f,
                   base,
                   &contour)
               && !TryPrepareOutputFilterContour(1000.0f,
                                                  3.0f,
                                                  1.0f,
                                                  0.25f,
                                                  0.0f,
                                                  base,
                                                  &contour),
           "non-finite or invalid contour inputs must fail closed");

    OutputFilterContourConfiguration invalid;
    invalid.duration_samples = 1U;
    Expect(!IsValidOutputFilterContourConfiguration(invalid),
           "enabled contour must carry a ratio, decay, and duration");
    invalid                  = {};
    invalid.decay_ratio      = 0.5f;
    Expect(!IsValidOutputFilterContourConfiguration(invalid),
           "disabled contour must use the canonical neutral representation");
    StereoOutputFilter filter;
    filter.Init(48000.0f);
    Expect(!filter.Start(base, invalid),
           "filter start must reject a noncanonical contour");
    invalid                  = {};
    invalid.g_ratio          = 5000.0f;
    invalid.decay_ratio      = 0.5f;
    invalid.duration_samples = 1U;
    Expect(!IsValidOutputFilterContourConfiguration(invalid),
           "prepared contour ratio must remain inside its bounded domain");
    invalid.g_ratio     = 2.0f;
    invalid.decay_ratio = std::numeric_limits<float>::denorm_min();
    Expect(!IsValidOutputFilterContourConfiguration(invalid),
           "prepared contour decay must reject subnormal state");

    const auto neutral_depth = PrepareContour(1000.0f, 0.0f, 1.0f, 0.25f);
    const auto neutral_velocity
        = PrepareContour(1000.0f, 4.0f, 0.0f, 0.25f);
    const auto bypass = PrepareContour(1000.0f, 4.0f, 1.0f, 0.25f, true);
    Expect(!OutputFilterContourIsEnabled(neutral_depth)
               && !OutputFilterContourIsEnabled(neutral_velocity)
               && !OutputFilterContourIsEnabled(bypass),
           "neutral depth, zero velocity, and exact bypass must disable the contour");

    const auto positive_low
        = PrepareContour(1000.0f, 4.0f, 0.25f, 0.25f);
    const auto positive_mid
        = PrepareContour(1000.0f, 4.0f, 0.5f, 0.25f);
    const auto positive_high
        = PrepareContour(1000.0f, 4.0f, 1.0f, 0.25f);
    const auto negative_low
        = PrepareContour(1000.0f, -4.0f, 0.25f, 0.25f);
    const auto negative_mid
        = PrepareContour(1000.0f, -4.0f, 0.5f, 0.25f);
    const auto negative_high
        = PrepareContour(1000.0f, -4.0f, 1.0f, 0.25f);
    Expect(positive_low.g_ratio < positive_mid.g_ratio
               && positive_mid.g_ratio < positive_high.g_ratio
               && negative_low.g_ratio > negative_mid.g_ratio
               && negative_mid.g_ratio > negative_high.g_ratio,
           "velocity must monotonically scale positive and negative contour depth");

    const auto minimum_time
        = PrepareContour(1000.0f, 3.0f, 1.0f, -1.0f);
    const auto maximum_time
        = PrepareContour(1000.0f, 3.0f, 1.0f, 100.0f);
    Expect(minimum_time.duration_samples == 240U
               && maximum_time.duration_samples == 192000U,
           "finite contour time must clamp to 5 ms through 4 seconds");

    const auto clamped_high
        = PrepareContour(5000.0f, 4.0f, 1.0f, 0.25f);
    const auto high_base = Prepare(5000.0f, 0.0f, false);
    const auto maximum   = Prepare(18000.0f, 0.0f, false);
    Expect(BitEqual(high_base.g * clamped_high.g_ratio, maximum.g),
           "positive contour peak must clamp exactly to 18 kHz");
    const auto clamped_low
        = PrepareContour(40.0f, -4.0f, 1.0f, 0.25f);
    Expect(!OutputFilterContourIsEnabled(clamped_low),
           "negative contour pinned at 40 Hz must canonicalize to neutral");
}

void TestContourEndpointsReferenceAndLifecycle()
{
    struct Case
    {
        float cutoff;
        float depth;
        float velocity;
        float seconds;
    };
    const Case cases[] = {
        {500.0f, 3.0f, 1.0f, 2.0f},
        {4000.0f, -3.0f, 1.0f, 2.0f},
        {1000.0f, 4.0f, 0.2f, 0.005f},
        {1000.0f, -4.0f, 0.7f, 4.0f},
    };

    double maximum_g_error = 0.0;
    const float minimum_g_float = Prepare(40.0f, 0.0f, false).g;
    const float maximum_g_float = Prepare(18000.0f, 0.0f, false).g;
    for(const Case& test : cases)
    {
        const auto base
            = Prepare(test.cutoff, 0.35f, false);
        const auto contour = PrepareContour(test.cutoff,
                                            test.depth,
                                            test.velocity,
                                            test.seconds);
        variasynth::dsp::StereoOutputFilter filter;
        filter.Init(48000.0f);
        Expect(filter.Start(base, contour) && filter.ContourIsActive(),
               "active contour fixture must start at its note-owned peak");
        const float prepared_peak
            = variasynth::dsp::Clamp(base.g * contour.g_ratio,
                                     minimum_g_float,
                                     maximum_g_float);
        Expect(BitEqual(filter.EffectiveG(), prepared_peak)
                   && filter.ContourLevel() == 1.0f,
               "first contour sample must use the exact prepared peak");

        const double clamped_cutoff
            = std::fmax(40.0, std::fmin(18000.0, test.cutoff));
        const double effective_depth
            = std::fmax(-4.0, std::fmin(4.0, test.depth))
              * std::fmax(0.0, std::fmin(1.0, test.velocity));
        const double peak_cutoff
            = std::fmax(40.0,
                        std::fmin(18000.0,
                                  clamped_cutoff
                                      * std::pow(2.0, effective_depth)));
        const double base_g
            = std::tan(3.14159265358979323846 * clamped_cutoff
                       / 48000.0);
        const double peak_g
            = std::tan(3.14159265358979323846 * peak_cutoff
                       / 48000.0);
        const double g_ratio = peak_g / base_g;
        const double decay_ratio
            = std::exp(-std::log(1000.0)
                       / static_cast<double>(contour.duration_samples));
        double level = 1.0;
        for(uint32_t frame = 0U;
            frame < contour.duration_samples;
            ++frame)
        {
            const double expected_g
                = std::fmax(
                    static_cast<double>(minimum_g_float),
                    std::fmin(
                        static_cast<double>(maximum_g_float),
                        base_g * (1.0 + (g_ratio - 1.0) * level)));
            const double error
                = std::fabs(static_cast<double>(filter.EffectiveG())
                            - expected_g);
            maximum_g_error = std::fmax(maximum_g_error, error);
            Expect(error <= 2.0e-5,
                   "binary32 contour recurrence must agree with independent "
                   "double reference");
            Expect(filter.ContourIsActive(),
                   "contour must remain active through its declared final sample");
            const auto output = filter.Process(0.17f, -0.11f);
            Expect(std::isfinite(output.left)
                       && std::isfinite(output.right)
                       && filter.StateIsFiniteAndNormal(),
                   "representative contour recurrence must remain finite and normal");
            level *= decay_ratio;
        }
        Expect(!filter.ContourIsActive()
                   && filter.ContourLevel() == 0.0f
                   && BitEqual(filter.EffectiveG(), base.g),
               "contour must deactivate at its declared duration and return "
               "exactly to base g");
    }
    std::cout << "maximum contour g reference error: "
              << maximum_g_error << '\n';

    const auto engaged = Prepare(900.0f, 0.7f, false);
    const auto contour = PrepareContour(900.0f, 3.0f, 1.0f, 0.25f);
    const auto bypass  = Prepare(18000.0f, 0.0f, true);
    variasynth::dsp::StereoOutputFilter cancelled;
    cancelled.Init(48000.0f);
    Expect(cancelled.Start(engaged, contour),
           "bypass-cancellation fixture must start");
    for(std::size_t frame = 0U; frame < 32U; ++frame)
        cancelled.Process(0.25f, -0.25f);
    Expect(cancelled.SetTarget(bypass),
           "live bypass target must be accepted during a contour");
    for(std::size_t frame = 0U;
        frame < 4096U && cancelled.IsMoving();
        ++frame)
        cancelled.Process(0.25f, -0.25f);
    Expect(cancelled.IsExactBypass() && !cancelled.ContourIsActive(),
           "exact live bypass must cancel rather than pause the contour");
    Expect(cancelled.SetTarget(engaged),
           "filter must re-engage after contour cancellation");
    for(std::size_t frame = 0U; frame < 4096U; ++frame)
        cancelled.Process(0.25f, -0.25f);
    Expect(!cancelled.ContourIsActive(),
           "live re-engagement must not retroactively restart a contour");
}

double ContourWindowRatioDb(float cutoff, float depth)
{
    const auto base    = Prepare(cutoff, 0.0f, false);
    const auto contour = PrepareContour(cutoff, depth, 1.0f, 2.0f);
    variasynth::dsp::StereoOutputFilter filter;
    filter.Init(48000.0f);
    Expect(filter.Start(base, contour),
           "spectral contour fixture must start");

    double early_square_sum = 0.0;
    double late_square_sum  = 0.0;
    std::size_t early_count = 0U;
    std::size_t late_count  = 0U;
    for(std::size_t frame = 0U; frame < 96000U; ++frame)
    {
        const float input
            = 0.25f
              * std::sin(variasynth::dsp::kTwoPi * 3000.0f
                         * static_cast<float>(frame) / 48000.0f);
        const float output = filter.Process(input, -input).left;
        if(frame >= 1024U && frame < 4096U)
        {
            early_square_sum
                += static_cast<double>(output) * output;
            ++early_count;
        }
        else if(frame >= 90000U)
        {
            late_square_sum
                += static_cast<double>(output) * output;
            ++late_count;
        }
    }
    const double early_rms
        = std::sqrt(early_square_sum / static_cast<double>(early_count));
    const double late_rms
        = std::sqrt(late_square_sum / static_cast<double>(late_count));
    return 20.0 * std::log10(early_rms / late_rms);
}

void TestContourNeutralIdentityAndSpectralDirection()
{
    const auto base = Prepare(1100.0f, 0.6f, false);
    variasynth::dsp::StereoOutputFilter entry;
    variasynth::dsp::StereoOutputFilter neutral;
    entry.Init(48000.0f);
    neutral.Init(48000.0f);
    Expect(entry.Start(base)
               && neutral.Start(base, PrepareContour(1100.0f,
                                                      0.0f,
                                                      1.0f,
                                                      0.25f)),
           "neutral-identity fixtures must start");
    bool exact = true;
    for(std::size_t frame = 0U; frame < 48000U; ++frame)
    {
        const float input
            = 0.4f * std::sin(0.017f * static_cast<float>(frame));
        const auto first  = entry.Process(input, -0.37f * input);
        const auto second = neutral.Process(input, -0.37f * input);
        exact = exact && BitEqual(first.left, second.left)
                && BitEqual(first.right, second.right);
    }
    Expect(exact,
           "engaged neutral contour must be bit-identical to the accepted filter path");

    const double positive_db = ContourWindowRatioDb(500.0f, 3.0f);
    const double negative_db = ContourWindowRatioDb(4000.0f, -3.0f);
    std::cout << "positive contour early/late 3 kHz dB: "
              << positive_db << '\n';
    std::cout << "negative contour early/late 3 kHz dB: "
              << negative_db << '\n';
    Expect(positive_db >= 6.0,
           "positive contour must audibly close from bright to dark");
    Expect(negative_db <= -6.0,
           "negative contour must audibly open from dark to bright");
}

double ExpectedLowpassMagnitude(double frequency,
                                double cutoff,
                                double damping)
{
    const double g_frequency
        = std::tan(3.14159265358979323846 * frequency / 48000.0);
    const double g_cutoff
        = std::tan(3.14159265358979323846 * cutoff / 48000.0);
    const double ratio = g_frequency / g_cutoff;
    return 1.0
           / std::sqrt((1.0 - ratio * ratio)
                           * (1.0 - ratio * ratio)
                       + damping * damping * ratio * ratio);
}

double MeasuredMagnitude(float cutoff, float resonance, float frequency)
{
    variasynth::dsp::StereoOutputFilter filter;
    filter.Init(48000.0f);
    Expect(filter.Start(Prepare(cutoff, resonance, false)),
           "response fixture must start its filter");

    constexpr std::size_t kSettleFrames  = 96000U;
    constexpr std::size_t kMeasureFrames = 48000U;
    double input_square_sum  = 0.0;
    double output_square_sum = 0.0;
    for(std::size_t frame = 0U;
        frame < kSettleFrames + kMeasureFrames;
        ++frame)
    {
        const float input
            = 0.25f
              * std::sin(variasynth::dsp::kTwoPi * frequency
                         * static_cast<float>(frame) / 48000.0f);
        const auto output = filter.Process(input, -input);
        if(frame >= kSettleFrames)
        {
            input_square_sum
                += static_cast<double>(input) * static_cast<double>(input);
            output_square_sum += static_cast<double>(output.left)
                                 * static_cast<double>(output.left);
        }
    }
    return std::sqrt(output_square_sum / input_square_sum);
}

void TestFrequencyResponse()
{
    const float frequencies[] = {100.0f, 1000.0f, 8000.0f};
    for(float frequency : frequencies)
    {
        const double measured = MeasuredMagnitude(1000.0f, 0.0f, frequency);
        const double expected = ExpectedLowpassMagnitude(
            frequency, 1000.0, 1.4142135623730950488);
        const double error_db = 20.0 * std::log10(measured / expected);
        std::cout << "Butterworth response " << frequency
                  << " Hz measured/expected/error_dB: " << measured << " / "
                  << expected << " / " << error_db << '\n';
        Expect(std::fabs(error_db) <= 0.25,
               "zero-resonance response must match the Butterworth target");
    }

    const double resonant = MeasuredMagnitude(1000.0f, 1.0f, 1000.0f);
    const double resonant_error_db = 20.0 * std::log10(resonant / 2.0);
    std::cout << "Q2 cutoff measured/expected/error_dB: " << resonant
              << " / 2 / " << resonant_error_db << '\n';
    Expect(std::fabs(resonant_error_db) <= 0.25,
           "maximum resonance cutoff gain must remain at bounded Q=2");
}

void TestMotionDeterminismAndFiniteExtremes()
{
    variasynth::dsp::StereoOutputFilter first;
    variasynth::dsp::StereoOutputFilter second;
    first.Init(48000.0f);
    second.Init(48000.0f);
    const auto bypass = Prepare(18000.0f, 0.0f, true);
    const auto low_resonant = Prepare(40.0f, 1.0f, false);
    Expect(first.Start(bypass) && second.Start(bypass)
               && first.SetTarget(low_resonant)
               && second.SetTarget(low_resonant),
           "matching live-filter trajectories must start");

    bool exact            = true;
    bool finite           = true;
    float maximum_step    = 0.0f;
    float previous_output = 0.25f;
    for(std::size_t frame = 0U; frame < 2048U; ++frame)
    {
        if(frame == 512U)
        {
            const auto high = Prepare(18000.0f, 1.0f, false);
            first.SetTarget(high);
            second.SetTarget(high);
        }
        if(frame == 1024U)
        {
            first.SetTarget(bypass);
            second.SetTarget(bypass);
        }
        const auto first_output = first.Process(0.25f, -0.125f);
        const auto second_output = second.Process(0.25f, -0.125f);
        exact = exact && BitEqual(first_output.left, second_output.left)
                && BitEqual(first_output.right, second_output.right);
        finite = finite && std::isfinite(first_output.left)
                 && std::isfinite(first_output.right)
                 && first.StateIsFiniteAndNormal();
        maximum_step
            = std::fmax(maximum_step,
                        std::fabs(first_output.left - previous_output));
        previous_output = first_output.left;
    }
    Expect(exact, "matching filter automation must remain bit deterministic");
    Expect(finite, "filter automation and state must remain finite and normal");
    Expect(first.IsExactBypass() && !first.IsMoving()
               && first.Current().wet == 0.0f,
           "bypass trajectory must converge to exact dry state");
    Expect(maximum_step < 0.10f,
           "smoothed constant-input automation must stay below the step fault threshold");
    std::cout << "maximum constant-input automation step: "
              << maximum_step << '\n';

    variasynth::dsp::StereoOutputFilter rapid_first;
    variasynth::dsp::StereoOutputFilter rapid_second;
    rapid_first.Init(48000.0f);
    rapid_second.Init(48000.0f);
    rapid_first.Start(bypass);
    rapid_second.Start(bypass);
    const auto high_open = Prepare(18000.0f, 0.0f, false);
    for(std::size_t frame = 0U; frame < 48000U; ++frame)
    {
        if(frame % 17U == 0U)
        {
            const std::size_t selection = (frame / 17U) % 3U;
            const auto& target = selection == 0U   ? low_resonant
                                 : selection == 1U ? high_open
                                                   : bypass;
            rapid_first.SetTarget(target);
            rapid_second.SetTarget(target);
        }
        const float input = (frame & 1U) != 0U ? 1.0f : -1.0f;
        const auto first_frame = rapid_first.Process(input, -input);
        const auto second_frame = rapid_second.Process(input, -input);
        exact = exact && BitEqual(first_frame.left, second_frame.left)
                && BitEqual(first_frame.right, second_frame.right);
        finite = finite && std::isfinite(first_frame.left)
                 && std::isfinite(first_frame.right)
                 && rapid_first.StateIsFiniteAndNormal();
    }
    Expect(exact && finite,
           "rapid legal filter automation must remain deterministic and finite");

    variasynth::dsp::StereoOutputFilter stress;
    stress.Init(48000.0f);
    const auto stress_base = Prepare(1000.0f, 1.0f, false);
    Expect(stress.Start(stress_base,
                        PrepareContour(1000.0f,
                                       4.0f,
                                       1.0f,
                                       4.0f)),
           "long-run active-contour stress filter must start");
    float output = 0.0f;
    float stress_peak = 0.0f;
    for(std::size_t frame = 0U; frame < 1440000U; ++frame)
    {
        float input = 0.0f;
        if(frame == 0U)
            input = 1.0f;
        else if(frame < 48000U)
            input = (frame & 1U) != 0U ? 1.0f : -1.0f;
        const auto rendered = stress.Process(input, -input);
        output              = rendered.left;
        stress_peak
            = std::fmax(stress_peak,
                        std::fmax(std::fabs(rendered.left),
                                  std::fabs(rendered.right)));
        finite = finite && std::isfinite(rendered.left)
                 && std::isfinite(rendered.right)
                 && stress.StateIsFiniteAndNormal();
        if(frame == 24000U)
            stress.SetTarget(Prepare(18000.0f, 0.0f, false));
        else if(frame == 48000U)
            stress.SetTarget(low_resonant);
    }
    Expect(finite && std::isfinite(output),
           "thirty-second extreme recurrence must remain finite and normal");
    std::cout << "thirty-second extreme peak: " << stress_peak << '\n';
}

} // namespace

int main()
{
    std::cout << std::fixed << std::setprecision(9);
    TestPreparationAndBypassIdentity();
    TestKeyTrackingPreparationAndLifecycle();
    TestDoublePrecisionReferenceAgreement();
    TestResponseReferenceIdentityAndBounds();
    TestContourPreparationAndVelocity();
    TestContourEndpointsReferenceAndLifecycle();
    TestContourNeutralIdentityAndSpectralDirection();
    TestFrequencyResponse();
    TestMotionDeterminismAndFiniteExtremes();
    if(failures == 0)
        std::cout << "Common output-filter tests passed\n";
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
