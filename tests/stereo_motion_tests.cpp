#include "dsp/stereo_motion.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <limits>

namespace
{

using variasynth::StereoFrame;
using variasynth::StereoMotionProgram;
using variasynth::dsp::StereoMotion;
using variasynth::dsp::StereoMotionConfiguration;
using variasynth::dsp::StereoMotionDelayStorage;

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

bool FrameEqual(const StereoFrame& first, const StereoFrame& second)
{
    return BitEqual(first.left, second.left)
           && BitEqual(first.right, second.right);
}

StereoMotionConfiguration Prepare(float mix,
                                  float rate_hz,
                                  float depth_seconds)
{
    StereoMotionProgram program;
    program.mix           = mix;
    program.rate_hz       = rate_hz;
    program.depth_seconds = depth_seconds;
    StereoMotionConfiguration configuration;
    Expect(variasynth::dsp::TryPrepareStereoMotion(
               program, 48000.0f, &configuration),
           "legal stereo-motion Program must prepare");
    return configuration;
}

struct Fixture
{
    variasynth::dsp::SineTable sine;
    StereoMotionDelayStorage   storage;
    StereoMotion               motion;

    void Init()
    {
        sine.Init();
        Expect(motion.Init(48000.0f, &sine, storage),
               "48 kHz stereo-motion fixture must initialize");
    }
};

void TestPreparationAndPhaseLookup()
{
    using variasynth::dsp::IsValidStereoMotionConfiguration;
    using variasynth::dsp::TryPrepareStereoMotion;

    Expect(sizeof(StereoMotionDelayStorage) == 4096U
               && alignof(StereoMotionDelayStorage) == 32U,
           "stereo-motion history must be one aligned 4 KiB pool");

    StereoMotionProgram program;
    StereoMotionConfiguration configuration;
    Expect(!TryPrepareStereoMotion(program, 48000.0f, nullptr),
           "null stereo-motion preparation output must fail closed");
    program.mix = std::numeric_limits<float>::quiet_NaN();
    Expect(!TryPrepareStereoMotion(program, 48000.0f, &configuration),
           "non-finite mix must fail closed");
    program = {};
    program.rate_hz = std::numeric_limits<float>::infinity();
    Expect(!TryPrepareStereoMotion(program, 48000.0f, &configuration),
           "non-finite rate must fail closed");
    program = {};
    program.depth_seconds
        = std::numeric_limits<float>::quiet_NaN();
    Expect(!TryPrepareStereoMotion(program, 48000.0f, &configuration),
           "non-finite depth must fail closed");
    program = {};
    Expect(!TryPrepareStereoMotion(program, 0.0f, &configuration)
               && !TryPrepareStereoMotion(
                   program,
                   std::numeric_limits<float>::infinity(),
                   &configuration)
               && !TryPrepareStereoMotion(
                   program, 96000.0f, &configuration),
           "invalid or out-of-topology sample rates must fail closed");

    program.mix           = -1000.0f;
    program.rate_hz       = -1000.0f;
    program.depth_seconds = -1000.0f;
    Expect(TryPrepareStereoMotion(program, 48000.0f, &configuration)
               && configuration.mix == 0.0f
               && configuration.phase_increment == 4474U
               && configuration.depth_samples == 0.0f,
           "finite low controls must clamp to the declared minima");
    program.mix           = 1000.0f;
    program.rate_hz       = 1000.0f;
    program.depth_seconds = 1000.0f;
    Expect(TryPrepareStereoMotion(program, 48000.0f, &configuration)
               && configuration.mix == 0.5f
               && configuration.phase_increment == 178957U
               && configuration.depth_samples == 144.0f,
           "finite high controls must clamp to the declared maxima");
    program = {};
    Expect(TryPrepareStereoMotion(program, 48000.0f, &configuration)
               && configuration.mix == 0.0f
               && configuration.phase_increment == 31317U
               && configuration.depth_samples == 72.0f,
           "reset Program must prepare the frozen exact-dry defaults");

    StereoMotionConfiguration invalid = configuration;
    invalid.mix = std::numeric_limits<float>::quiet_NaN();
    Expect(!IsValidStereoMotionConfiguration(invalid),
           "non-finite prepared mix must fail validation");
    invalid       = configuration;
    invalid.mix   = 0.5001f;
    Expect(!IsValidStereoMotionConfiguration(invalid),
           "out-of-range prepared mix must fail validation");
    invalid                 = configuration;
    invalid.phase_increment = 0U;
    Expect(!IsValidStereoMotionConfiguration(invalid),
           "out-of-range Q0.32 increment must fail validation");
    invalid               = configuration;
    invalid.depth_samples = 144.01f;
    Expect(!IsValidStereoMotionConfiguration(invalid),
           "out-of-range prepared depth must fail validation");

    variasynth::dsp::SineTable sine;
    sine.Init();
    const uint32_t fixed_phases[] = {
        0U,
        1U,
        0x3fffffffU,
        0x40000000U,
        0x7fffffffU,
        0x80000000U,
        0xbfffffffU,
        0xffffffffU,
    };
    double maximum_error = 0.0;
    for(uint32_t phase : fixed_phases)
    {
        const double radians
            = 6.28318530717958647692
              * static_cast<double>(phase) / 4294967296.0;
        const double error = std::fabs(
            static_cast<double>(sine.LookupQ0_32(phase))
            - std::sin(radians));
        maximum_error = std::fmax(maximum_error, error);
    }
    uint32_t phase = 0x9e3779b9U;
    for(std::size_t index = 0U; index < 100000U; ++index)
    {
        phase ^= phase << 13U;
        phase ^= phase >> 17U;
        phase ^= phase << 5U;
        const double radians
            = 6.28318530717958647692
              * static_cast<double>(phase) / 4294967296.0;
        const double error = std::fabs(
            static_cast<double>(sine.LookupQ0_32(phase))
            - std::sin(radians));
        maximum_error = std::fmax(maximum_error, error);
    }
    Expect(maximum_error <= 1.3e-6,
           "Q0.32 sine lookup must remain within table interpolation error");
    std::cout << "maximum Q0.32 sine error: " << maximum_error << '\n';
}

void TestFractionalDelayEndpoints()
{
    std::array<float, variasynth::dsp::kStereoMotionDelaySize> ring = {};
    const std::size_t next_write = 37U;
    const float taps[] = {144.0f, 288.0f, 432.0f};
    for(float tap : taps)
    {
        ring.fill(0.0f);
        const std::size_t index
            = (next_write - 1U - static_cast<std::size_t>(tap))
              & variasynth::dsp::kStereoMotionDelayMask;
        ring[index] = 1.0f;
        Expect(variasynth::dsp::ReadStereoMotionDelay(
                   ring, next_write, tap)
                   == 1.0f,
               "integer impulse tap must address the declared sample");
    }

    ring.fill(0.0f);
    const std::size_t newest
        = (next_write - 1U - 288U)
          & variasynth::dsp::kStereoMotionDelayMask;
    ring[newest] = 1.0f;
    Expect(std::fabs(variasynth::dsp::ReadStereoMotionDelay(
                         ring, next_write, 288.25f)
                     - 0.75f)
               <= 1.0e-7f,
           "fractional impulse tap must use the frozen linear law");

    bool bounded = true;
    for(std::size_t write = 0U;
        write < variasynth::dsp::kStereoMotionDelaySize;
        ++write)
    {
        for(std::size_t step = 0U; step <= 288U; ++step)
        {
            const float tap = 144.0f + static_cast<float>(step);
            bounded = bounded
                      && std::isfinite(
                          variasynth::dsp::ReadStereoMotionDelay(
                              ring, write, tap));
        }
    }
    Expect(bounded,
           "every legal tap and write position must remain inside the ring");
}

void TestExactDryAndPrimingLifecycle()
{
    Fixture fixture;
    fixture.Init();
    for(std::size_t index = 0U;
        index < variasynth::dsp::kStereoMotionDelaySize;
        ++index)
    {
        fixture.storage.left[index]
            = 0.125f + static_cast<float>(index) * 0.0001f;
        fixture.storage.right[index]
            = -0.25f - static_cast<float>(index) * 0.0001f;
    }
    const StereoMotionDelayStorage before = fixture.storage;

    std::array<StereoFrame, 1000U> frames;
    std::array<StereoFrame, 1000U> original;
    for(std::size_t frame = 0U; frame < frames.size(); ++frame)
    {
        frames[frame] = {
            0.73f * std::sin(0.017f * static_cast<float>(frame)),
            -0.51f * std::cos(0.023f * static_cast<float>(frame)),
        };
    }
    original = frames;
    fixture.motion.ProcessBlock(frames.data(), 17U);
    fixture.motion.ProcessBlock(frames.data() + 17U, 983U);
    bool exact = true;
    for(std::size_t frame = 0U; frame < frames.size(); ++frame)
        exact = exact && FrameEqual(frames[frame], original[frame]);
    const uint32_t expected_phase
        = static_cast<uint32_t>(31317ULL * frames.size());
    Expect(exact && fixture.motion.IsExactDry()
               && fixture.motion.WriteIndex() == 0U
               && fixture.motion.Phase() == expected_phase
               && std::memcmp(&fixture.storage,
                              &before,
                              sizeof(before))
                      == 0,
           "stable dry must be bit-exact and skip all delay history access");

    fixture.motion.Reset();
    const auto first_target = Prepare(0.5f, 0.05f, 0.003f);
    Expect(fixture.motion.SetTarget(first_target)
               && fixture.motion.PrimingFramesRemaining() == 433U,
           "first wet target must enter the fixed priming state");

    std::array<StereoFrame, 434U> priming;
    std::array<StereoFrame, 434U> priming_input;
    for(std::size_t frame = 0U; frame < priming.size(); ++frame)
    {
        priming[frame] = {
            0.4f * std::sin(0.071f * static_cast<float>(frame))
                + (frame == 0U ? 0.5f : 0.0f),
            0.3f * std::cos(0.053f * static_cast<float>(frame)),
        };
    }
    priming_input = priming;
    fixture.motion.ProcessBlock(priming.data(), 200U);
    const auto final_target = Prepare(0.4f, 2.0f, 0.0f);
    Expect(fixture.motion.PrimingFramesRemaining() == 233U
               && fixture.motion.SetTarget(final_target)
               && fixture.motion.PrimingFramesRemaining() == 233U
               && fixture.motion.CurrentConfiguration().phase_increment
                      == final_target.phase_increment
               && fixture.motion.CurrentConfiguration().depth_samples
                      == final_target.depth_samples,
           "priming retarget must win without moving its completion frame");
    fixture.motion.ProcessBlock(priming.data() + 200U, 233U);
    for(std::size_t frame = 0U; frame < 433U; ++frame)
        exact = exact && FrameEqual(priming[frame], priming_input[frame]);
    Expect(exact && !fixture.motion.IsPriming()
               && fixture.motion.IsMoving(),
           "frames one through 433 must remain exact dry before motion");
    fixture.motion.ProcessBlock(priming.data() + 433U, 1U);
    Expect(!FrameEqual(priming[433U], priming_input[433U])
               && fixture.motion.CurrentConfiguration().mix > 0.0f,
           "frame 434 must begin the wet trajectory");

    Fixture cancelled;
    cancelled.Init();
    Expect(cancelled.motion.SetTarget(first_target),
           "cancellation fixture must begin priming");
    std::array<StereoFrame, 100U> cancellation_frames;
    for(std::size_t index = 0U; index < cancellation_frames.size(); ++index)
        cancellation_frames[index] = {0.25f, -0.5f};
    cancelled.motion.ProcessBlock(cancellation_frames.data(),
                                  cancellation_frames.size());
    const std::size_t cancellation_write
        = cancelled.motion.WriteIndex();
    const auto dry_target = Prepare(0.0f, 1.0f, 0.001f);
    Expect(cancelled.motion.SetTarget(dry_target)
               && cancelled.motion.IsExactDry()
               && !cancelled.motion.IsPriming(),
           "zero mix during priming must cancel immediately");
    StereoFrame dry_after_cancel{0.37f, -0.63f};
    const StereoFrame dry_after_cancel_input = dry_after_cancel;
    cancelled.motion.ProcessBlock(&dry_after_cancel, 1U);
    Expect(FrameEqual(dry_after_cancel, dry_after_cancel_input)
               && cancelled.motion.WriteIndex() == cancellation_write,
           "cancelled priming must have no delayed onset or history write");
    Expect(cancelled.motion.SetTarget(first_target)
               && cancelled.motion.PrimingFramesRemaining() == 433U,
           "every dry re-engagement must prime from a full fixed boundary");
}

struct DoubleReference
{
    std::array<double, variasynth::dsp::kStereoMotionDelaySize> left = {};
    std::array<double, variasynth::dsp::kStereoMotionDelaySize> right = {};
    std::size_t write = 0U;
    uint32_t phase = 0U;
    StereoMotionConfiguration configuration;

    void CaptureAdvance(const StereoFrame& input)
    {
        left[write]  = static_cast<double>(input.left);
        right[write] = static_cast<double>(input.right);
        write = (write + 1U) & variasynth::dsp::kStereoMotionDelayMask;
        phase += configuration.phase_increment;
    }

    double Read(
        const std::array<double, variasynth::dsp::kStereoMotionDelaySize>& ring,
        double delay) const
    {
        const std::size_t integer_delay
            = static_cast<std::size_t>(std::floor(delay));
        const double fraction = delay - static_cast<double>(integer_delay);
        const std::size_t newest
            = (write - 1U - integer_delay)
              & variasynth::dsp::kStereoMotionDelayMask;
        const std::size_t older
            = (newest - 1U) & variasynth::dsp::kStereoMotionDelayMask;
        return ring[newest] + (ring[older] - ring[newest]) * fraction;
    }

    StereoFrame Process(const StereoFrame& input)
    {
        left[write]  = static_cast<double>(input.left);
        right[write] = static_cast<double>(input.right);
        write = (write + 1U) & variasynth::dsp::kStereoMotionDelayMask;
        const double phase_cycles
            = static_cast<double>(phase) / 4294967296.0;
        const double left_delay
            = 288.0 + static_cast<double>(configuration.depth_samples)
                          * std::sin(6.28318530717958647692 * phase_cycles);
        const uint32_t right_phase = phase + 0x40000000U;
        const double right_delay
            = 288.0 + static_cast<double>(configuration.depth_samples)
                          * std::sin(
                              6.28318530717958647692
                              * static_cast<double>(right_phase)
                              / 4294967296.0);
        const double delayed_left  = Read(left, left_delay);
        const double delayed_right = Read(right, right_delay);
        phase += configuration.phase_increment;
        return {
            static_cast<float>(
                static_cast<double>(input.left)
                + static_cast<double>(configuration.mix)
                      * (delayed_left - static_cast<double>(input.left))),
            static_cast<float>(
                static_cast<double>(input.right)
                + static_cast<double>(configuration.mix)
                      * (delayed_right - static_cast<double>(input.right))),
        };
    }
};

StereoFrame ReferenceInput(std::size_t frame)
{
    const float time = static_cast<float>(frame);
    return {
        0.41f * std::sin(0.013f * time)
            + 0.17f * std::sin(0.031f * time),
        0.37f * std::cos(0.011f * time)
            - 0.19f * std::sin(0.027f * time),
    };
}

void TestTenSecondDoubleReference()
{
    const StereoMotionConfiguration configurations[] = {
        Prepare(0.125f, 0.05f, 0.0f),
        Prepare(0.25f, 0.35f, 0.0015f),
        Prepare(0.5f, 2.0f, 0.003f),
    };
    double maximum_error = 0.0;
    for(const auto& configuration : configurations)
    {
        Fixture fixture;
        fixture.Init();
        Expect(fixture.motion.SetTarget(configuration),
               "reference fixture must accept its target");
        DoubleReference reference;
        reference.configuration = configuration;

        for(std::size_t frame = 0U; frame < 1600U; ++frame)
        {
            StereoFrame input = ReferenceInput(frame);
            fixture.motion.ProcessBlock(&input, 1U);
            reference.CaptureAdvance(ReferenceInput(frame));
        }
        Expect(!fixture.motion.IsPriming() && !fixture.motion.IsMoving()
                   && fixture.motion.CurrentConfiguration().mix
                          == configuration.mix,
               "reference fixture must reach its exact stable target");

        for(std::size_t frame = 1600U; frame < 481600U; ++frame)
        {
            const StereoFrame input = ReferenceInput(frame);
            StereoFrame       output = input;
            fixture.motion.ProcessBlock(&output, 1U);
            const StereoFrame expected = reference.Process(input);
            const double left_error
                = std::fabs(static_cast<double>(output.left)
                            - static_cast<double>(expected.left));
            const double right_error
                = std::fabs(static_cast<double>(output.right)
                            - static_cast<double>(expected.right));
            maximum_error
                = std::fmax(maximum_error,
                            std::fmax(left_error, right_error));
            Expect(left_error <= 2.0e-5 && right_error <= 2.0e-5,
                   "binary32 motion must track the independent double reference");
        }
        Expect(fixture.motion.Phase() == reference.phase
                   && fixture.motion.WriteIndex() == reference.write
                   && fixture.motion.StateIsFiniteAndBounded(),
               "ten-second reference must preserve exact phase and bounded state");
    }
    std::cout << "maximum ten-second reference error: "
              << maximum_error << '\n';
}

void WarmToStable(Fixture& fixture,
                  const StereoMotionConfiguration& configuration,
                  uint32_t& noise)
{
    Expect(fixture.motion.SetTarget(configuration),
           "stable-motion fixture must accept its target");
    for(std::size_t frame = 0U; frame < 1600U; ++frame)
    {
        noise ^= noise << 13U;
        noise ^= noise >> 17U;
        noise ^= noise << 5U;
        const float sample
            = static_cast<float>(noise & 0xffffU) / 40959.375f - 0.8f;
        StereoFrame output{sample, sample};
        fixture.motion.ProcessBlock(&output, 1U);
    }
    Expect(!fixture.motion.IsPriming() && !fixture.motion.IsMoving(),
           "warm fixture must settle before measurement");
}

void TestStereoOutputTailAndTransitions()
{
    Fixture fixture;
    fixture.Init();
    uint32_t noise = 0x12345678U;
    const auto maximum = Prepare(0.5f, 2.0f, 0.003f);
    WarmToStable(fixture, maximum, noise);

    double sum_left_squared  = 0.0;
    double sum_right_squared = 0.0;
    double sum_product       = 0.0;
    bool   bounded           = true;
    for(std::size_t frame = 0U; frame < 24000U; ++frame)
    {
        noise ^= noise << 13U;
        noise ^= noise >> 17U;
        noise ^= noise << 5U;
        const float mono
            = static_cast<float>(noise & 0xffffU) / 40959.375f - 0.8f;
        StereoFrame output{mono, mono};
        fixture.motion.ProcessBlock(&output, 1U);
        sum_left_squared += static_cast<double>(output.left) * output.left;
        sum_right_squared
            += static_cast<double>(output.right) * output.right;
        sum_product += static_cast<double>(output.left) * output.right;
        bounded = bounded && std::isfinite(output.left)
                  && std::isfinite(output.right)
                  && std::fabs(output.left) <= 1.000001f
                  && std::fabs(output.right) <= 1.000001f;
    }
    const double correlation
        = sum_product / std::sqrt(sum_left_squared * sum_right_squared);
    const double imbalance_db
        = 10.0 * std::log10(sum_left_squared / sum_right_squared);
    Expect(bounded && correlation < 0.999
               && std::fabs(imbalance_db) < 0.25,
           "quadrature motion must widen centered mono without level skew");
    std::cout << "mono correlation: " << correlation
              << " RMS imbalance dB: " << imbalance_db << '\n';

    Fixture tail;
    tail.Init();
    uint32_t tail_noise = 0x87654321U;
    WarmToStable(tail, maximum, tail_noise);
    StereoFrame impulse{1.0f, -1.0f};
    tail.motion.ProcessBlock(&impulse, 1U);
    bool exact_tail = true;
    for(std::size_t frame = 1U; frame <= 900U; ++frame)
    {
        StereoFrame zero{0.0f, 0.0f};
        tail.motion.ProcessBlock(&zero, 1U);
        if(frame > 433U)
            exact_tail = exact_tail && zero.left == 0.0f
                         && zero.right == 0.0f;
    }
    Expect(exact_tail,
           "feed-forward history must become exact zero within 433 frames");

    Fixture transition;
    transition.Init();
    const auto midpoint = Prepare(0.25f, 0.35f, 0.0015f);
    float previous = 0.0f;
    float maximum_step = 0.0f;
    for(std::size_t frame = 0U; frame < 12000U; ++frame)
    {
        if(frame == 100U)
            transition.motion.SetTarget(midpoint);
        else if(frame == 4000U)
            transition.motion.SetTarget(maximum);
        else if(frame == 7000U)
            transition.motion.SetTarget(Prepare(0.0f, 0.05f, 0.0f));
        else if(frame == 9500U)
            transition.motion.SetTarget(midpoint);
        const float input
            = 0.5f * std::sin(0.017f * static_cast<float>(frame));
        StereoFrame output{input, input};
        transition.motion.ProcessBlock(&output, 1U);
        maximum_step
            = std::fmax(maximum_step, std::fabs(output.left - previous));
        previous = output.left;
    }
    Expect(maximum_step < 0.10f,
           "representative motion transitions must stay below the step gate");
    std::cout << "maximum representative transition step: "
              << maximum_step << '\n';
}

void TestDeterminismStressAndReset()
{
    Fixture first;
    Fixture second;
    first.Init();
    second.Init();
    const StereoMotionConfiguration settings[] = {
        Prepare(0.5f, 2.0f, 0.003f),
        Prepare(0.12f, 0.05f, 0.0f),
        Prepare(0.37f, 0.81f, 0.0021f),
        Prepare(0.0f, 1.7f, 0.001f),
    };
    Expect(first.motion.SetTarget(settings[0])
               && second.motion.SetTarget(settings[0]),
           "stress fixtures must accept their first target");
    bool exact   = true;
    bool bounded = true;
    uint32_t noise = 0x6d2b79f5U;
    for(std::size_t frame = 0U; frame < 1440000U; ++frame)
    {
        if(frame != 0U && frame % 997U == 0U)
        {
            const std::size_t selected = (frame / 997U) % 4U;
            exact = exact && first.motion.SetTarget(settings[selected])
                    && second.motion.SetTarget(settings[selected]);
        }
        noise ^= noise << 13U;
        noise ^= noise >> 17U;
        noise ^= noise << 5U;
        const float random
            = static_cast<float>(noise & 0xffffU) / 32767.5f - 1.0f;
        const float alternating = (frame & 1U) == 0U ? 1.0f : -1.0f;
        StereoFrame first_output{
            frame < 48000U ? alternating : random,
            frame < 48000U ? -alternating : -0.73f * random,
        };
        StereoFrame second_output = first_output;
        first.motion.ProcessBlock(&first_output, 1U);
        second.motion.ProcessBlock(&second_output, 1U);
        exact = exact && FrameEqual(first_output, second_output);
        bounded = bounded && std::isfinite(first_output.left)
                  && std::isfinite(first_output.right)
                  && std::fabs(first_output.left) <= 1.000001f
                  && std::fabs(first_output.right) <= 1.000001f;
    }
    Expect(exact && bounded && first.motion.StateIsFiniteAndBounded()
               && second.motion.StateIsFiniteAndBounded(),
           "thirty-second recurrence and retarget stress must stay exact, finite, and bounded");

    first.motion.Reset();
    Expect(first.motion.IsExactDry() && first.motion.Phase() == 0U
               && first.motion.WriteIndex() == 0U
               && first.motion.StateIsFiniteAndBounded(),
           "reset must restore deterministic exact-dry physical state");
    bool cleared = true;
    for(std::size_t index = 0U;
        index < variasynth::dsp::kStereoMotionDelaySize;
        ++index)
    {
        cleared = cleared && first.storage.left[index] == 0.0f
                  && first.storage.right[index] == 0.0f;
    }
    Expect(cleared, "reset must clear both delay histories");
    StereoFrame silence{0.0f, 0.0f};
    first.motion.ProcessBlock(&silence, 1U);
    Expect(silence.left == 0.0f && silence.right == 0.0f,
           "reset exact-dry block must render deterministic exact silence");
}

} // namespace

int main()
{
    std::cout << std::fixed << std::setprecision(9);
    TestPreparationAndPhaseLookup();
    TestFractionalDelayEndpoints();
    TestExactDryAndPrimingLifecycle();
    TestTenSecondDoubleReference();
    TestStereoOutputTailAndTransitions();
    TestDeterminismStressAndReset();
    if(failures == 0)
        std::cout << "Stereo-motion tests passed\n";
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
