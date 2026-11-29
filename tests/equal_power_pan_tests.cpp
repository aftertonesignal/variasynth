#include "dsp/equal_power_pan.hpp"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>

namespace
{

using Configuration = variasynth::dsp::EqualPowerPanConfiguration;
using Pan           = variasynth::dsp::EqualPowerPan;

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

Configuration Prepare(float position)
{
    Configuration configuration;
    Expect(variasynth::dsp::TryPrepareEqualPowerPan(position,
                                                    &configuration),
           "finite pan target must prepare");
    return configuration;
}

void TestPreparationAndStaticLaw()
{
    using variasynth::dsp::IsValidEqualPowerPanConfiguration;
    using variasynth::dsp::TryPrepareEqualPowerPan;

    Configuration configuration;
    Expect(!TryPrepareEqualPowerPan(0.0f, nullptr),
           "null pan-preparation output must fail closed");
    Expect(!TryPrepareEqualPowerPan(
               std::numeric_limits<float>::quiet_NaN(), &configuration)
               && !TryPrepareEqualPowerPan(
                   std::numeric_limits<float>::infinity(), &configuration),
           "non-finite raw pan must fail closed");

    Configuration invalid;
    invalid.left = std::numeric_limits<float>::infinity();
    Expect(!IsValidEqualPowerPanConfiguration(invalid),
           "non-finite prepared pan must fail closed");
    invalid       = {};
    invalid.right = 0.5f;
    Expect(!IsValidEqualPowerPanConfiguration(invalid),
           "non-unit prepared pan vector must fail closed");
    invalid       = {};
    invalid.angle = -0.01f;
    Expect(!IsValidEqualPowerPanConfiguration(invalid),
           "out-of-domain prepared pan angle must fail closed");

    const float positions[] = {-8.0f, -1.0f, -0.37f, 0.0f,
                               0.42f, 1.0f, 9.0f};
    for(float raw_position : positions)
    {
        const Configuration prepared = Prepare(raw_position);
        const double position
            = std::fmax(-1.0, std::fmin(1.0, raw_position));
        const double angle
            = (position + 1.0) * 3.14159265358979323846 * 0.25;
        const double left  = std::cos(angle);
        const double right = std::sin(angle);
        const double power
            = static_cast<double>(prepared.left) * prepared.left
              + static_cast<double>(prepared.right) * prepared.right;
        Expect(std::fabs(static_cast<double>(prepared.angle) - angle)
                       <= 2.0e-6
                   && std::fabs(static_cast<double>(prepared.left) - left)
                          <= 2.0e-6
                   && std::fabs(static_cast<double>(prepared.right) - right)
                          <= 2.0e-6,
               "prepared pan must agree with the independent double law");
        Expect(std::fabs(power - 1.0) <= 2.0e-6,
               "prepared pan vector must retain unit power");

        Pan pan;
        pan.Init(48000.0f);
        Expect(pan.Start(prepared) && !pan.IsMoving(),
               "fresh pan must start directly at its prepared target");
        for(float mono : {-0.75f, -0.0f, 0.125f, 1.0f})
        {
            const auto output = pan.Process(mono);
            Expect(BitEqual(output.left, mono * prepared.left)
                       && BitEqual(output.right, mono * prepared.right),
                   "static pan must apply only its exact prepared gains");
        }
    }

    const auto hard_left  = Prepare(-1.0f);
    const auto hard_right = Prepare(1.0f);
    Expect(std::fabs(hard_left.right) < 1.0e-6f
               && std::fabs(hard_right.left) < 1.0e-6f,
           "nominally silent hard-pan channels must remain below tolerance");
}

void TestExactBidirectionalMotion()
{
    const Configuration hard_left  = Prepare(-1.0f);
    const Configuration hard_right = Prepare(1.0f);
    Pan                 pan;
    pan.Init(48000.0f);
    Expect(pan.TrajectorySamples() == 240U,
           "48 kHz pan trajectory must last exactly five milliseconds");
    Expect(pan.Start(hard_left) && pan.SetTarget(hard_right),
           "left-to-right pan sweep must start");

    float previous_angle = pan.CurrentConfiguration().angle;
    float maximum_power_error = 0.0f;
    for(uint32_t sample = 0U; sample < pan.TrajectorySamples(); ++sample)
    {
        pan.Process(1.0f);
        const auto& current = pan.CurrentConfiguration();
        const float power
            = current.left * current.left + current.right * current.right;
        maximum_power_error
            = std::fmax(maximum_power_error, std::fabs(power - 1.0f));
        Expect(current.angle >= previous_angle,
               "left-to-right pan angle must remain monotonic");
        Expect(pan.StateIsFiniteAndBounded(),
               "moving pan state must remain finite and bounded");
        Expect(pan.RemainingSamples()
                   == pan.TrajectorySamples() - sample - 1U,
               "pan trajectory must consume exactly one sample per frame");
        previous_angle = current.angle;
    }
    Expect(maximum_power_error <= 2.0e-4f,
           "moving pan vector must retain bounded unit power");
    Expect(!pan.IsMoving()
               && BitEqual(pan.CurrentConfiguration().angle,
                           hard_right.angle)
               && BitEqual(pan.CurrentConfiguration().left,
                           hard_right.left)
               && BitEqual(pan.CurrentConfiguration().right,
                           hard_right.right),
           "completed sweep must snap bit-exactly to its target");

    Expect(pan.SetTarget(hard_left),
           "right-to-left pan sweep must start");
    previous_angle = pan.CurrentConfiguration().angle;
    for(uint32_t sample = 0U; sample < pan.TrajectorySamples(); ++sample)
    {
        pan.Process(-0.5f);
        Expect(pan.CurrentConfiguration().angle <= previous_angle,
               "right-to-left pan angle must remain monotonic");
        previous_angle = pan.CurrentConfiguration().angle;
    }
    Expect(!pan.IsMoving()
               && BitEqual(pan.CurrentConfiguration().left,
                           hard_left.left)
               && BitEqual(pan.CurrentConfiguration().right,
                           hard_left.right),
           "reverse sweep must complete at the exact hard-left target");
}

void TestRetargetAndStress()
{
    const Configuration left   = Prepare(-1.0f);
    const Configuration center = Prepare(0.0f);
    const Configuration right  = Prepare(1.0f);
    Pan                 pan;
    pan.Init(48000.0f);
    Expect(pan.Start(left) && pan.SetTarget(right),
           "retarget fixture must start its first sweep");
    for(uint32_t sample = 0U; sample < 73U; ++sample)
        pan.Process(0.8f);
    const Configuration before_retarget = pan.CurrentConfiguration();
    Expect(pan.SetTarget(left)
               && BitEqual(pan.CurrentConfiguration().angle,
                           before_retarget.angle)
               && BitEqual(pan.CurrentConfiguration().left,
                           before_retarget.left)
               && BitEqual(pan.CurrentConfiguration().right,
                           before_retarget.right)
               && pan.RemainingSamples() == pan.TrajectorySamples(),
           "mid-flight reverse must begin from exact current physical state");
    const auto first_reverse = pan.Process(0.8f);
    Expect(std::fabs(first_reverse.left
                     - 0.8f * before_retarget.left)
                   < 0.01f
               && std::fabs(first_reverse.right
                            - 0.8f * before_retarget.right)
                      < 0.01f,
           "mid-flight reverse must not introduce an output step");

    Expect(pan.SetTarget(center),
           "repeated-target fixture must start");
    for(uint32_t sample = 0U; sample < 19U; ++sample)
        pan.Process(0.25f);
    const uint32_t remaining = pan.RemainingSamples();
    Expect(pan.SetTarget(center) && pan.RemainingSamples() == remaining,
           "repeating an in-flight target must not restart the trajectory");

    uint32_t noise = 0x9e3779b9U;
    float maximum_power_error = 0.0f;
    for(uint32_t sample = 0U; sample < 50000U; ++sample)
    {
        if(sample % 37U == 0U)
        {
            noise ^= noise << 13U;
            noise ^= noise >> 17U;
            noise ^= noise << 5U;
            const float position
                = static_cast<float>(noise & 0xffffU) / 32767.5f - 1.0f;
            Expect(pan.SetTarget(Prepare(position)),
                   "bounded stress retarget must be accepted");
        }
        const float mono
            = 0.9f * std::sin(0.017f * static_cast<float>(sample));
        const auto output = pan.Process(mono);
        const auto& current = pan.CurrentConfiguration();
        const float power
            = current.left * current.left + current.right * current.right;
        maximum_power_error
            = std::fmax(maximum_power_error, std::fabs(power - 1.0f));
        Expect(std::isfinite(output.left) && std::isfinite(output.right)
                   && pan.StateIsFiniteAndBounded(),
               "rapid retarget stress must retain finite bounded state");
    }
    Expect(maximum_power_error <= 2.0e-4f,
           "rapid retarget stress must preserve the declared power bound");

    Pan one_sample;
    one_sample.Init(std::numeric_limits<float>::quiet_NaN());
    Expect(one_sample.TrajectorySamples() == 1U
               && one_sample.Start(left)
               && one_sample.SetTarget(right),
           "invalid sample rate must fail safe to one bounded frame");
    one_sample.Process(1.0f);
    Expect(!one_sample.IsMoving()
               && BitEqual(one_sample.CurrentConfiguration().left,
                           right.left),
           "one-frame fallback must still snap exactly to target");
}

void TestSustainedAutomationStaysEqualPower()
{
    // Continuous CC 10 automation retargets every block, faster than the
    // five-millisecond trajectory completes, so the vector never reaches the
    // exact-target snap. Its power must stay bounded for as long as the
    // automation runs rather than compound rounding error.
    const uint32_t retarget_intervals[] = {48U, 96U, 192U};
    for(const uint32_t interval : retarget_intervals)
    {
        Pan pan;
        pan.Init(48000.0f);
        Expect(pan.Start(Prepare(-1.0f)),
               "sustained automation fixture must start");
        int32_t value     = 0;
        int32_t direction = 1;
        bool    bounded   = true;
        float   maximum_power_error = 0.0f;
        // Two minutes of a one-step triangle sweep.
        for(uint32_t sample = 0U; sample < 5760000U; ++sample)
        {
            if(sample % interval == 0U)
            {
                value += direction;
                if(value >= 127)
                    direction = -1;
                else if(value <= 0)
                    direction = 1;
                bounded = pan.SetTarget(Prepare(
                              static_cast<float>(value) / 127.0f * 2.0f
                              - 1.0f))
                          && bounded;
            }
            pan.Process(1.0f);
            const auto& current = pan.CurrentConfiguration();
            maximum_power_error = std::fmax(
                maximum_power_error,
                std::fabs(current.left * current.left
                          + current.right * current.right - 1.0f));
        }
        Expect(bounded && pan.StateIsFiniteAndBounded()
                   && maximum_power_error <= 2.0e-4f,
               "sustained pan automation must preserve the declared power "
               "bound");
    }
}

} // namespace

int main()
{
    TestPreparationAndStaticLaw();
    TestExactBidirectionalMotion();
    TestRetargetAndStress();
    TestSustainedAutomationStaysEqualPower();
    if(failures == 0)
        std::cout << "Equal-power pan tests passed\n";
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
