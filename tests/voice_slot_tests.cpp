#include "engine/voice_slot.hpp"
#include "engine_test_fixture.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <type_traits>

namespace
{

using TestVoice = variasynth_test::Voice;

int failures = 0;

void Expect(bool condition, const char* message)
{
    if(condition)
        return;
    std::cerr << "FAIL: " << message << '\n';
    ++failures;
}

template <typename FirstFrame, typename SecondFrame>
bool FrameEqual(const FirstFrame& first, const SecondFrame& second)
{
    return first.left == second.left && first.right == second.right;
}

template <typename Frame>
bool FrameFinite(const Frame& frame)
{
    return std::isfinite(frame.left) && std::isfinite(frame.right);
}

template <typename Frame>
variasynth::VoiceFrame PanAndScaleFrame(
    const Frame&                                  frame,
    const variasynth::dsp::EqualPowerPanConfiguration& pan,
    float                                         gain)
{
    return {
        frame.left * pan.left * gain,
        frame.right * pan.right * gain,
    };
}

template <typename Frame>
variasynth::VoiceFrame PanFilterAndScaleFrame(
    const Frame&                         frame,
    const variasynth::PreparedVoiceStart& prepared,
    variasynth::dsp::StereoOutputFilter& filter)
{
    const auto filtered = filter.Process(
        frame.left * prepared.pan.left,
        frame.right * prepared.pan.right);
    return {
        filtered.left * prepared.level,
        filtered.right * prepared.level,
    };
}

void EngageParityFilter(variasynth::Program& program)
{
    program.output_filter.cutoff_hz = 1730.0f;
    program.output_filter.resonance = 0.61f;
    program.output_filter.bypass    = false;
}

variasynth::Program MakeModalineProgram(float pan = 0.0f)
{
    variasynth::ModalineProgram payload;
    payload.parameters.aspect           = 1.47f;
    payload.parameters.rigidity         = 0.041f;
    payload.parameters.decay_seconds    = 2.3f;
    payload.parameters.damping_tilt     = 0.57f;
    payload.parameters.contact_position = 0.28f;
    payload.parameters.contact_seconds  = 0.0037f;
    payload.parameters.noise_mix        = 0.46f;
    payload.parameters.level            = 0.79f;
    payload.parameters.pan              = pan;
    return variasynth::MakeProgram(payload);
}

variasynth::Program MakePhasineProgram(float pan = 0.0f)
{
    variasynth::PhasineProgram payload;
    payload.parameters.distortion         = 0.82f;
    payload.parameters.distortion_floor   = 0.14f;
    payload.parameters.distortion_seconds = 0.32f;
    payload.parameters.resonance          = 0.24f;
    payload.parameters.resonance_ratio    = 3.7f;
    payload.parameters.attack_seconds     = 0.002f;
    payload.parameters.decay_seconds      = 0.55f;
    payload.parameters.sustain_level      = 0.52f;
    payload.parameters.release_seconds    = 0.20f;
    payload.parameters.level              = 0.78f;
    payload.parameters.pan                = pan;
    return variasynth::MakeProgram(payload);
}

variasynth::Program MakeStringlineProgram(float pan = 0.0f)
{
    variasynth::StringlineProgram payload;
    payload.parameters.decay_seconds   = 2.4f;
    payload.parameters.damping         = 0.31f;
    payload.parameters.hardness        = 0.63f;
    payload.parameters.pickup_position = 0.19f;
    payload.parameters.noise_mix       = 0.76f;
    payload.parameters.inharmonicity   = 0.08f;
    payload.parameters.level           = 0.82f;
    payload.parameters.pan             = pan;
    return variasynth::MakeProgram(payload);
}

variasynth::Program MakeGlassineProgram(float pan = 0.0f)
{
    variasynth::GlassineProgram payload;
    payload.parameters.aspect        = 1.38f;
    payload.parameters.rigidity      = 0.026f;
    payload.parameters.pressure      = 0.48f;
    payload.parameters.speed         = 0.39f;
    payload.parameters.contact_point = 0.33f;
    payload.parameters.damping_tilt  = 0.44f;
    payload.parameters.decay_seconds = 1.5f;
    payload.parameters.level         = 0.74f;
    payload.parameters.pan           = pan;
    return variasynth::MakeProgram(payload);
}

variasynth::Program ProgramFor(variasynth::StructureId id, float pan = 0.0f)
{
    switch(id)
    {
        case variasynth::StructureId::Modaline:
            return MakeModalineProgram(pan);
        case variasynth::StructureId::Phasine:
            return MakePhasineProgram(pan);
        case variasynth::StructureId::Stringline:
            return MakeStringlineProgram(pan);
        case variasynth::StructureId::Glassine:
            return MakeGlassineProgram(pan);
        case variasynth::StructureId::Invalid: break;
    }
    variasynth::Program invalid;
    invalid.structure_id = variasynth::StructureId::Invalid;
    return invalid;
}

constexpr variasynth::StructureId kStructures[] = {
    variasynth::StructureId::Modaline,
    variasynth::StructureId::Phasine,
    variasynth::StructureId::Stringline,
    variasynth::StructureId::Glassine,
};

bool Prepare(const variasynth::Program& program,
             uint8_t                    note,
             uint8_t                    velocity,
             float                      bend,
             variasynth::PreparedVoiceStart& output)
{
    return variasynth::TryPrepareVoiceStart(
        program, note, velocity, bend, 48000.0f, &output);
}

void ExpectScalarBlockParity(TestVoice& scalar,
                             TestVoice& blocked,
                             std::size_t frame_count,
                             const char* message)
{
    variasynth::VoiceFrame scalar_frames[512] = {};
    variasynth::VoiceFrame blocked_frames[512] = {};
    Expect(frame_count <= 512U,
           "scalar/block parity fixture exceeds its fixed buffer");
    if(frame_count > 512U)
        return;
    for(std::size_t frame = 0U; frame < frame_count; ++frame)
        scalar_frames[frame] = scalar.Process();
    blocked.ProcessBlockInto(blocked_frames, frame_count);
    for(std::size_t frame = 0U; frame < frame_count; ++frame)
        Expect(FrameEqual(scalar_frames[frame], blocked_frames[frame]),
               message);
}

void TestIdentityAndStorage()
{
    Expect(sizeof(variasynth::OutputFilterProgram) == 20U,
           "common output-filter Program must retain its 20-byte identity");
    Expect(sizeof(variasynth::dsp::OutputFilterContourConfiguration) == 16U,
           "note-owned filter state must retain its 16-byte identity");
    Expect(sizeof(variasynth::dsp::StereoOutputFilter) == 112U,
           "physical output filter must retain its 112-byte identity");
    Expect(sizeof(variasynth::Program) == 176U,
           "product Program must retain its fixed 176-byte identity");
    Expect(sizeof(variasynth::PreparedVoiceStart) == 484U,
           "prepared product start must retain its 484-byte identity");
    Expect(sizeof(variasynth::VoiceSlot) == 1400U,
           "product voice seam must retain its 1400-byte identity");
    Expect(sizeof(variasynth::VoiceSlot) * 8U == 11200U,
           "eight resident product voices must retain their fixed identity");
    Expect(sizeof(variasynth::Engine) == 20360U,
           "product Engine must retain its 20360-byte identity");
    Expect(sizeof(variasynth::EngineStorage) == 36864U
               && alignof(variasynth::EngineStorage) == 32U,
           "catalog and effect storage identity must remain fixed");
    Expect(!std::is_copy_constructible<variasynth::VoiceSlot>::value
               && !std::is_copy_assignable<
                      variasynth::VoiceSlot>::value,
           "physical product voice must remain non-copyable");

    variasynth::PreparedVoiceStart invalid;
    invalid.structure_id = variasynth::StructureId::Invalid;
    invalid.valid        = true;
    variasynth::dsp::SineTable sine_table;
    sine_table.Init();
    TestVoice voice;
    voice.Init(48000.0f, &sine_table);
    Expect(!voice.Start(0U, 60U, 1U, invalid),
           "retired identity zero must not enter a physical voice");

    invalid.structure_id = variasynth::StructureId::Modaline;
    invalid.level = std::numeric_limits<float>::quiet_NaN();
    Expect(!voice.Start(0U, 60U, 1U, invalid),
           "non-finite common level must not enter a physical voice");

    invalid.level           = 1.0f;
    invalid.output_filter.g = std::numeric_limits<float>::infinity();
    Expect(!voice.Start(0U, 60U, 1U, invalid),
           "non-finite common filter must not enter a physical voice");

    invalid.output_filter = {};
    invalid.output_filter_response_q7
        = std::numeric_limits<int8_t>::min();
    Expect(!voice.Start(0U, 60U, 1U, invalid),
           "reserved common response must not enter a physical voice");

    invalid.output_filter_response_q7
        = variasynth::dsp::kLowpassOutputFilterResponseQ7;
    invalid.output_filter_contour.duration_samples = 1U;
    Expect(!voice.Start(0U, 60U, 1U, invalid),
           "noncanonical filter contour must not enter a physical voice");

    invalid.output_filter_contour = {};
    invalid.pan.left = std::numeric_limits<float>::infinity();
    Expect(!voice.Start(0U, 60U, 1U, invalid),
           "non-finite common pan must not enter a physical voice");
}

void TestStringlineVelocityPreparation()
{
    variasynth::StringlineParameters parameters;
    parameters.hardness = 0.80f;

    constexpr float low_velocity = 16.0f / 127.0f;
    const auto low = variasynth::PrepareStringlineVoice(
        parameters, 60.0f, low_velocity, 48000.0f);
    const auto high = variasynth::PrepareStringlineVoice(
        parameters, 60.0f, 1.0f, 48000.0f);
    const auto different_pitch = variasynth::PrepareStringlineVoice(
        parameters, 61.0f, low_velocity, 48000.0f);

    const float expected_low_hardness
        = parameters.hardness * (0.35f + 0.65f * low_velocity);
    const float expected_high_hardness = parameters.hardness;
    Expect(low.valid && high.valid && different_pitch.valid,
           "Stringline velocity fixtures must prepare");
    Expect(low.noise_seed == high.noise_seed,
           "Stringline noise identity must be velocity-independent");
    Expect(low.noise_seed != different_pitch.noise_seed,
           "Stringline noise identity must remain pitch-owned");
    Expect(std::fabs(low.excite_coefficient
                     - (0.05f + 0.90f * expected_low_hardness))
               < 1.0e-7f,
           "soft Stringline velocity must apply the declared hardness law");
    Expect(std::fabs(high.excite_coefficient
                     - (0.05f + 0.90f * expected_high_hardness))
               < 1.0e-7f,
           "maximum Stringline velocity must retain Program hardness");
    Expect(low.excite_samples > high.excite_samples,
           "soft Stringline velocity must lengthen the plectrum contact");
    Expect(low.excitation_scale == 0.55f * low_velocity
               && high.excitation_scale == 0.55f,
           "Stringline velocity must retain its linear amplitude law");

    // A half-rate loop takes one step where the full-rate loop takes two, so
    // the same plectrum needs the pole squared, not the pole.
    const auto bass = variasynth::PrepareStringlineVoice(
        parameters, 24.0f, 1.0f, 48000.0f);
    const float full_rate_contact = 0.05f + 0.90f * expected_high_hardness;
    Expect(bass.valid && bass.half_rate && !high.half_rate,
           "the bass octave must run the loop at half rate");
    Expect(std::fabs((1.0f - bass.excite_coefficient)
                     - (1.0f - full_rate_contact)
                           * (1.0f - full_rate_contact))
               < 1.0e-6f,
           "a half-rate loop must keep the plectrum's contact corner");
}

// One partial of a rendered Stringline note, in cents from that multiple of
// the equal-tempered pitch. The estimate is the peak of a Hann-windowed
// spectrum searched within 120 cents of `centre_cents`, which is independent
// of how the loop was derived.
float StringlinePartialCents(
    const variasynth::StringlineParameters& parameters,
    float                                   midi_note,
    double                                  partial,
    double                                  centre_cents)
{
    static variasynth::StringlineDelayLine delay_line;
    const auto prepared = variasynth::PrepareStringlineVoice(
        parameters, midi_note, 1.0f, 48000.0f);
    if(!prepared.valid)
        return std::numeric_limits<float>::quiet_NaN();
    variasynth::StringlineVoice voice;
    voice.Init(48000.0f, nullptr, delay_line);
    voice.Start(prepared);
    // Skip the pluck itself, then analyse half a second of free ringing.
    for(std::size_t frame = 0U; frame < 2048U; ++frame)
        voice.Process();
    static float samples[24000];
    const std::size_t count = sizeof(samples) / sizeof(samples[0]);
    const double two_pi     = 6.283185307179586;
    for(std::size_t frame = 0U; frame < count; ++frame)
    {
        const double window
            = 0.5
              - 0.5 * std::cos(two_pi * static_cast<double>(frame)
                               / static_cast<double>(count - 1U));
        samples[frame]
            = static_cast<float>(voice.Process().left * window);
    }

    const double expected_hz
        = partial * 440.0
          * std::pow(2.0, (static_cast<double>(midi_note) - 69.0) / 12.0);
    const auto magnitude = [&](double cents) {
        const double step = two_pi * expected_hz
                            * std::pow(2.0, cents / 1200.0) / 48000.0;
        double real      = 0.0;
        double imaginary = 0.0;
        for(std::size_t frame = 0U; frame < count; ++frame)
        {
            const double phase = step * static_cast<double>(frame);
            real += samples[frame] * std::cos(phase);
            imaginary -= samples[frame] * std::sin(phase);
        }
        return real * real + imaginary * imaginary;
    };
    double best_cents = 0.0;
    double best_power = -1.0;
    for(double cents = centre_cents - 120.0; cents <= centre_cents + 120.0;
        cents += 4.0)
    {
        const double power = magnitude(cents);
        if(power > best_power)
        {
            best_power = power;
            best_cents = cents;
        }
    }
    const double coarse = best_cents;
    for(double cents = coarse - 4.0; cents <= coarse + 4.0; cents += 0.25)
    {
        const double power = magnitude(cents);
        if(power > best_power)
        {
            best_power = power;
            best_cents = cents;
        }
    }
    return static_cast<float>(best_cents);
}

float StringlineTuningErrorCents(
    const variasynth::StringlineParameters& parameters,
    float                                   midi_note)
{
    return StringlinePartialCents(parameters, midi_note, 1.0, 0.0);
}

void TestStringlineTuning()
{
    // A melody Machine must land on pitch across its range and across the
    // loop filters that sit inside its delay loop, not only where the damping
    // filter happens to delay exactly one sample.
    struct Corner
    {
        float damping;
        float inharmonicity;
        float highest_note;
    };
    // Each corner stops at the highest note whose fundamental survives the
    // loop's damping long enough to be measured. Above it the string is over
    // within the analysis window and no pitch remains to estimate.
    const Corner corners[] = {
        {0.00f, 0.00f, 96.0f}, // lightest loop filter
        {0.35f, 0.00f, 96.0f}, // Structure defaults
        {0.48f, 0.11f, 84.0f}, // the factory Stringline Program
        {0.31f, 0.08f, 84.0f}, // the test catalog Program
        {0.00f, 1.00f, 96.0f}, // full stiffness
        {0.72f, 0.50f, 72.0f}, // heavy damping with stiffness
        {1.00f, 0.00f, 48.0f}, // heaviest damping
        {1.00f, 1.00f, 48.0f}, // heaviest damping with full stiffness
    };
    // 24 and 30 run the loop at half rate; 31 is the first full-rate note.
    const float notes[]
        = {24.0f, 30.0f, 31.0f, 36.0f, 48.0f, 60.0f, 72.0f, 84.0f, 96.0f};
    for(const auto& corner : corners)
    {
        auto parameters = MakeStringlineProgram().stringline.parameters;
        parameters.damping       = corner.damping;
        parameters.inharmonicity = corner.inharmonicity;
        parameters.decay_seconds = 8.0f;
        for(const float note : notes)
        {
            if(note > corner.highest_note)
                continue;
            const float cents = StringlineTuningErrorCents(parameters, note);
            Expect(std::isfinite(cents) && std::fabs(cents) <= 1.0f,
                   "Stringline must sound within one cent of its note");
        }
    }

    // Engaging stiffness must not step the pitch.
    auto parameters = MakeStringlineProgram().stringline.parameters;
    parameters.decay_seconds = 8.0f;
    parameters.inharmonicity = 0.0f;
    const float bypassed = StringlineTuningErrorCents(parameters, 72.0f);
    parameters.inharmonicity = 1.0f / 127.0f;
    const float engaged = StringlineTuningErrorCents(parameters, 72.0f);
    Expect(std::fabs(engaged - bypassed) <= 0.5f,
           "the first inharmonicity step must not detune the string");

    // The playable range is G0 to F#9, does not depend on the loop-filter
    // controls, and never leaves the delay line.
    for(float note = 0.0f; note <= 127.0f; note += 1.0f)
    {
        auto light = MakeStringlineProgram().stringline.parameters;
        auto heavy = light;
        light.damping       = 0.0f;
        light.inharmonicity = 0.0f;
        heavy.damping       = 1.0f;
        heavy.inharmonicity = 1.0f;
        const bool playable = note >= 19.0f && note <= 126.0f;
        for(const auto& tested : {light, heavy})
        {
            const auto prepared = variasynth::PrepareStringlineVoice(
                tested, note, 1.0f, 48000.0f);
            Expect(prepared.valid == playable,
                   "Stringline's playable range must not move with its "
                   "controls");
            if(!prepared.valid)
                continue;
            Expect(prepared.half_rate == (note <= 30.0f),
                   "only the octave below G1 may run at half rate");
            Expect(prepared.delay_samples >= 1U
                       && prepared.delay_samples
                              <= variasynth::kStringlineMaxDelay - 2U
                       && prepared.pickup_samples >= 1U
                       && prepared.pickup_samples <= prepared.delay_samples
                       && prepared.excite_samples >= 1U
                       && prepared.excite_samples <= 512U,
                   "a prepared Stringline loop must stay inside its delay "
                   "line");
            Expect(std::fabs(prepared.dispersion) < 1.0f
                       && prepared.damping_coefficient > 0.0f
                       && prepared.damping_coefficient <= 1.0f
                       && prepared.loop_gain > 0.0f
                       && prepared.loop_gain < 1.0f,
                   "a prepared Stringline loop must be strictly stable");
        }
    }

    // Bent pitch is prepared like any other, across the half-rate boundary.
    for(float note = 29.0f; note <= 32.0f; note += 0.125f)
    {
        const auto prepared = variasynth::PrepareStringlineVoice(
            MakeStringlineProgram().stringline.parameters, note, 1.0f,
            48000.0f);
        Expect(prepared.valid, "a bent Stringline note must prepare");
    }

    // Nothing that is not a number reaches an integer conversion or a loop.
    const float not_a_number = std::numeric_limits<float>::quiet_NaN();
    const float infinity     = std::numeric_limits<float>::infinity();
    for(const float poison : {not_a_number, infinity, -infinity})
    {
        const auto base = MakeStringlineProgram().stringline.parameters;
        float variasynth::StringlineParameters::* const fields[] = {
            &variasynth::StringlineParameters::decay_seconds,
            &variasynth::StringlineParameters::damping,
            &variasynth::StringlineParameters::hardness,
            &variasynth::StringlineParameters::pickup_position,
            &variasynth::StringlineParameters::noise_mix,
            &variasynth::StringlineParameters::inharmonicity,
            &variasynth::StringlineParameters::level,
        };
        for(const auto field : fields)
        {
            auto poisoned    = base;
            poisoned.*field  = poison;
            Expect(!variasynth::PrepareStringlineVoice(
                        poisoned, 60.0f, 1.0f, 48000.0f)
                        .valid,
                   "a non-finite Stringline parameter must not prepare");
        }
        Expect(!variasynth::PrepareStringlineVoice(base, poison, 1.0f,
                                                   48000.0f)
                    .valid
                   && !variasynth::PrepareStringlineVoice(base, 60.0f, poison,
                                                          48000.0f)
                           .valid
                   && !variasynth::PrepareStringlineVoice(base, 60.0f, 1.0f,
                                                          poison)
                           .valid,
               "a non-finite note, velocity, or rate must not prepare");
    }
}

void TestStringlineStiffnessStretchesPartials()
{
    // CC 17 is bending stiffness: partial n belongs at
    // n * f0 * sqrt((1 + B n^2) / (1 + B)) with B = 0.01 at full scale, which
    // puts the second partial 25.3 cents sharp of the octave and the third
    // 66.0 cents sharp of the twelfth. Four all-pass sections deliver most of
    // that for the low partials and progressively less above them.
    auto parameters = MakeStringlineProgram().stringline.parameters;
    parameters.decay_seconds   = 8.0f;
    parameters.damping         = 0.0f;
    // The tap nearest the end of the string colours none of these partials.
    parameters.pickup_position = 0.02f;
    for(const float note : {28.0f, 48.0f, 67.0f})
    {
        parameters.inharmonicity = 0.0f;
        Expect(std::fabs(StringlinePartialCents(parameters, note, 2.0, 0.0))
                       <= 1.0f
                   && std::fabs(
                          StringlinePartialCents(parameters, note, 3.0, 0.0))
                          <= 1.0f,
               "a string with no stiffness must be harmonic");

        parameters.inharmonicity = 1.0f;
        const float second
            = StringlinePartialCents(parameters, note, 2.0, 25.3);
        const float third
            = StringlinePartialCents(parameters, note, 3.0, 66.0);
        Expect(second >= 21.0f && second <= 26.5f,
               "full stiffness must stretch the second partial to the "
               "stiff-string law");
        Expect(third >= 53.0f && third <= 67.5f,
               "full stiffness must stretch the third partial to the "
               "stiff-string law");

        // Half the control is an eighth of the stiffness.
        parameters.inharmonicity = 0.5f;
        const float half_second
            = StringlinePartialCents(parameters, note, 2.0, 3.2);
        Expect(half_second >= 2.4f && half_second <= 4.0f,
               "the stiffness control must follow its cubic law");
    }
}

// Renders one prepared note from a voice that has already played another.
bool StringlineRestartMatchesFresh(float first_note,
                                   float second_note,
                                   bool  stop_between)
{
    auto parameters = MakeStringlineProgram().stringline.parameters;
    parameters.decay_seconds = 8.0f;
    parameters.damping       = 0.0f;
    const auto first = variasynth::PrepareStringlineVoice(
        parameters, first_note, 1.0f, 48000.0f);
    parameters.inharmonicity = 0.6f;
    const auto second = variasynth::PrepareStringlineVoice(
        parameters, second_note, 0.7f, 48000.0f);
    if(!first.valid || !second.valid)
        return false;

    static variasynth::StringlineDelayLine used_line;
    static variasynth::StringlineDelayLine fresh_line;
    variasynth::StringlineVoice used;
    variasynth::StringlineVoice fresh;
    used.Init(48000.0f, nullptr, used_line);
    fresh.Init(48000.0f, nullptr, fresh_line);
    used.Start(first);
    // Long enough to fill the whole ring with a loud, undamped string, and an
    // odd count so a half-rate voice is caught between its two output phases.
    for(std::size_t frame = 0U; frame < 5001U; ++frame)
        used.Process();
    if(stop_between)
        used.Stop();
    used.Start(second);
    fresh.Start(second);
    for(std::size_t frame = 0U; frame < 8192U; ++frame)
    {
        const auto a = used.Process();
        const auto b = fresh.Process();
        if(a.left != b.left || a.right != b.right)
            return false;
    }
    return true;
}

void TestStringlineRestartReadsNoStaleHistory()
{
    // Start() clears only the cells the new loop can read before it has
    // written them. A shorter, a longer, and a half-rate successor each read
    // a different span of the ring.
    const float pairs[][2] = {
        {31.0f, 84.0f}, {84.0f, 31.0f}, {60.0f, 24.0f},
        {24.0f, 60.0f}, {19.0f, 126.0f}, {126.0f, 19.0f},
        {30.0f, 31.0f}, {31.0f, 30.0f},
    };
    for(const auto& pair : pairs)
    {
        Expect(StringlineRestartMatchesFresh(pair[0], pair[1], true),
               "a restarted Stringline must match a fresh one exactly");
        Expect(StringlineRestartMatchesFresh(pair[0], pair[1], false),
               "a retriggered Stringline must match a fresh one exactly");
    }
}

void TestStringlineStaysBoundedAtEveryCorner()
{
    // Every playable note at every corner of the loop and excitation
    // controls: finite, bounded, and symmetric between the two channels.
    static variasynth::StringlineDelayLine line;
    float largest = 0.0f;
    for(float note = 19.0f; note <= 126.0f; note += 1.0f)
        for(uint32_t corner = 0U; corner < 64U; ++corner)
        {
            variasynth::StringlineParameters parameters;
            parameters.decay_seconds   = (corner & 1U) != 0U ? 8.0f : 0.05f;
            parameters.damping         = (corner & 2U) != 0U ? 1.0f : 0.0f;
            parameters.inharmonicity   = (corner & 4U) != 0U ? 1.0f : 0.0f;
            parameters.hardness        = (corner & 8U) != 0U ? 1.0f : 0.0f;
            parameters.pickup_position = (corner & 16U) != 0U ? 0.5f : 0.02f;
            parameters.noise_mix       = (corner & 32U) != 0U ? 1.0f : 0.0f;
            parameters.level           = 1.0f;
            const auto prepared = variasynth::PrepareStringlineVoice(
                parameters, note, 1.0f, 48000.0f);
            Expect(prepared.valid, "every corner must prepare");
            variasynth::StringlineVoice voice;
            voice.Init(48000.0f, nullptr, line);
            voice.Start(prepared);
            bool sound = true;
            for(std::size_t frame = 0U; frame < 3000U; ++frame)
            {
                const auto output = voice.Process();
                sound = sound && std::isfinite(output.left)
                        && output.left == output.right;
                largest = std::max(largest, std::fabs(output.left));
            }
            Expect(sound, "Stringline must stay finite at every corner");
        }
    // One voice at full level and velocity. The product mix scales this by
    // the Part level and 0.24 before the limiter.
    Expect(largest > 0.2f && largest < 2.0f,
           "Stringline's single-voice peak must stay in its declared range");

    // The shortest decay must free its voice, and the longest must still
    // end: the loop gain is strictly below one at every note.
    for(const float note : {19.0f, 30.0f, 31.0f, 60.0f, 96.0f, 126.0f})
    {
        variasynth::StringlineParameters parameters;
        parameters.decay_seconds = 0.05f;
        parameters.level         = 1.0f;
        auto prepared = variasynth::PrepareStringlineVoice(
            parameters, note, 1.0f, 48000.0f);
        variasynth::StringlineVoice voice;
        voice.Init(48000.0f, nullptr, line);
        voice.Start(prepared);
        std::size_t frame = 0U;
        while(voice.IsActive() && frame < 48000U)
        {
            voice.Process();
            ++frame;
        }
        // The activity follower starts at one and takes 0.56 s to fall to
        // its threshold whatever the string does, so that is the floor.
        Expect(!voice.IsActive() && frame < 36000U,
               "a 50 ms Stringline decay must free its voice within three "
               "quarters of a second");

        parameters.decay_seconds = 8.0f;
        parameters.damping       = 0.0f;
        prepared = variasynth::PrepareStringlineVoice(
            parameters, note, 1.0f, 48000.0f);
        voice.Start(prepared);
        frame = 0U;
        while(voice.IsActive() && frame < 48000U * 30U)
        {
            voice.Process();
            ++frame;
        }
        Expect(!voice.IsActive(),
               "the longest Stringline decay must still end");
    }
}

void TestFreshModalineParity()
{
    variasynth::dsp::SineTable sine_table;
    sine_table.Init();
    TestVoice seam;
    seam.Init(48000.0f, &sine_table);
    variasynth::PreparedVoiceStart prepared;
    auto program = MakeModalineProgram(-0.3f);
    EngageParityFilter(program);
    Expect(Prepare(program, 52U, 115U, 0.25f, prepared),
           "Modaline parity fixture must prepare");
    Expect(seam.Start(1U, 52U, 1U, prepared),
           "Modaline parity start must succeed");

    variasynth::ModalineVoice direct;
    direct.Start(prepared.modaline);
    variasynth::dsp::StereoOutputFilter filter;
    filter.Init(48000.0f);
    Expect(filter.Start(prepared.output_filter,
                        prepared.output_filter_contour,
                        prepared.output_filter_response_q7),
           "Modaline parity filter must start");
    for(std::size_t frame = 0U; frame < 1024U; ++frame)
        Expect(FrameEqual(seam.Process(),
                          PanFilterAndScaleFrame(
                              direct.Process(), prepared, filter)),
               "fresh Modaline seam must match its concrete voice exactly");
}

void TestFreshPhasineParity()
{
    variasynth::dsp::SineTable sine_table;
    sine_table.Init();
    TestVoice seam;
    seam.Init(48000.0f, &sine_table);
    variasynth::PreparedVoiceStart prepared;
    auto program = MakePhasineProgram(0.2f);
    EngageParityFilter(program);
    program.output_filter.response_q7
        = variasynth::dsp::kBandpassOutputFilterResponseQ7;
    Expect(Prepare(program, 64U, 112U, -0.5f, prepared)
               && prepared.output_filter_response_q7
                      == variasynth::dsp::kBandpassOutputFilterResponseQ7,
           "Phasine parity fixture must prepare");
    Expect(seam.Start(2U, 64U, 1U, prepared),
           "Phasine parity start must succeed");

    variasynth::PhasineVoice direct;
    direct.Init(48000.0f, &sine_table);
    direct.Start(prepared.phasine);
    variasynth::dsp::StereoOutputFilter filter;
    filter.Init(48000.0f);
    Expect(filter.Start(prepared.output_filter,
                        prepared.output_filter_contour,
                        prepared.output_filter_response_q7),
           "Phasine parity filter must start");
    for(std::size_t frame = 0U; frame < 1024U; ++frame)
        Expect(FrameEqual(seam.Process(),
                          PanFilterAndScaleFrame(
                              direct.Process(), prepared, filter)),
               "fresh Phasine seam must match its concrete voice exactly");
}

void TestPhasineResonancePreparationAndStaticIdentity()
{
    auto parameters = MakePhasineProgram().phasine.parameters;
    parameters.resonance       = 0.0f;
    parameters.resonance_ratio = 3.0f;
    const auto zero = variasynth::PreparePhasineVoice(
        parameters, 60.0f, 1.0f, 48000.0f);
    parameters.resonance = 1.0f;
    const auto maximum = variasynth::PreparePhasineVoice(
        parameters, 60.0f, 1.0f, 48000.0f);
    Expect(zero.valid && maximum.valid,
           "Phasine resonance endpoint fixtures must prepare");
    Expect(!zero.resonant && zero.resonance_mix == 0.0f
               && maximum.resonant && maximum.resonance_mix == 1.0f,
           "prepared Phasine resonance must retain its static endpoints");
    Expect(!(variasynth::PreparedPhasineVoice {}).valid,
           "default prepared Phasine state must remain invalid");

    variasynth::dsp::SineTable sine_table;
    sine_table.Init();
    variasynth::PhasineVoice zero_voice;
    variasynth::PhasineVoice maximum_voice;
    zero_voice.Init(48000.0f, &sine_table);
    maximum_voice.Init(48000.0f, &sine_table);
    zero_voice.Start(zero);
    maximum_voice.Start(maximum);
    bool finite = true;
    bool different = false;
    for(std::size_t frame = 0U; frame < 1024U; ++frame)
    {
        const auto zero_frame    = zero_voice.Process();
        const auto maximum_frame = maximum_voice.Process();
        finite = finite && FrameFinite(zero_frame)
                 && FrameFinite(maximum_frame);
        different = different || !FrameEqual(zero_frame, maximum_frame);
    }
    Expect(finite && different,
           "static Phasine resonance endpoints must remain finite and distinct");
}

void TestPhasineResonanceAboveNyquistStaysAudible()
{
    // At a high resonance ratio the resonant partial of a high note would sit
    // at or above Nyquist. Such a note must fall back to its plain warp tone
    // rather than mix toward a silenced partial and hold a slot inaudibly.
    auto parameters = MakePhasineProgram().phasine.parameters;
    parameters.resonance       = 1.0f;
    parameters.resonance_ratio = 12.0f;
    variasynth::dsp::SineTable sine_table;
    sine_table.Init();
    const float notes[] = {84.0f, 96.0f, 108.0f, 120.0f};
    for(const float note : notes)
    {
        const auto prepared = variasynth::PreparePhasineVoice(
            parameters, note, 1.0f, 48000.0f);
        Expect(prepared.valid,
               "high-ratio Phasine resonance fixtures must prepare");
        const bool renderable
            = prepared.phase_increment * parameters.resonance_ratio < 0.5f;
        Expect(prepared.resonant == renderable
                   && (prepared.resonant
                           ? prepared.resonance_mix == 1.0f
                           : prepared.resonance_mix == 0.0f),
               "Phasine resonance must engage only below Nyquist");

        variasynth::PhasineVoice voice;
        voice.Init(48000.0f, &sine_table);
        voice.Start(prepared);
        float peak = 0.0f;
        for(std::size_t frame = 0U; frame < 2400U; ++frame)
            peak = std::fmax(peak, std::fabs(voice.Process().left));
        if(!renderable)
            Expect(peak > 0.1f,
                   "a Phasine note whose resonant partial exceeds Nyquist "
                   "must still sound");
    }
}

void TestSlowAttackCompletes()
{
    // The longest attack the Program schema accepts is four seconds. Its
    // increment rounds to nothing just below unity, and the stage must still
    // end so the note decays and its slot can be freed.
    const float attacks[] = {0.5f, 2.4f, 2.5f, 4.0f};
    for(const float attack_seconds : attacks)
    {
        variasynth::dsp::Envelope envelope;
        envelope.Init(48000.0f);
        envelope.Configure(variasynth::dsp::Envelope::Prepare(
            attack_seconds, 0.05f, 0.0f, 0.05f, 48000.0f));
        envelope.NoteOn();
        float peak  = 0.0f;
        float level = 0.0f;
        const std::size_t frames = static_cast<std::size_t>(
            (attack_seconds * 2.0f + 2.0f) * 48000.0f);
        for(std::size_t frame = 0U; frame < frames; ++frame)
        {
            level = envelope.Process();
            peak  = std::fmax(peak, level);
        }
        Expect(peak == 1.0f && level < 1.0e-3f,
               "a slow attack must reach unity and then decay to its "
               "sustain level");
    }

    auto parameters = MakePhasineProgram().phasine.parameters;
    parameters.attack_seconds  = 4.0f;
    parameters.decay_seconds   = 0.05f;
    parameters.sustain_level   = 0.0f;
    parameters.release_seconds = 0.05f;
    const auto prepared = variasynth::PreparePhasineVoice(
        parameters, 60.0f, 1.0f, 48000.0f);
    variasynth::dsp::SineTable sine_table;
    sine_table.Init();
    variasynth::PhasineVoice voice;
    voice.Init(48000.0f, &sine_table);
    voice.Start(prepared);
    for(std::size_t frame = 0U; frame < 12U * 48000U && voice.IsActive();
        ++frame)
        voice.Process();
    Expect(prepared.valid && !voice.IsActive(),
           "a held zero-sustain Phasine note with the slowest attack must "
           "finish and free its voice");
}

void TestStoppedGlassineIgnoresPressure()
{
    auto parameters = MakeGlassineProgram().glassine.parameters;
    const auto prepared = variasynth::PrepareGlassineVoice(
        parameters, 60.0f, 1.0f, 48000.0f);
    variasynth::GlassineVoice voice;
    voice.Start(prepared);
    Expect(variasynth::IsValidPreparedGlassineVoice(prepared)
               && voice.IsActive(),
           "stopped-pressure Glassine fixture must start");
    voice.Stop();
    voice.SetPreparedPressure(1.0f);
    Expect(!voice.IsActive() && !voice.IsGated(),
           "a pressure publication must not mark a stopped Glassine voice "
           "active");
}

void TestPhasineResonancePendingOwnership()
{
    variasynth::dsp::SineTable sine_table;
    sine_table.Init();
    variasynth::PreparedVoiceStart donor;
    variasynth::PreparedVoiceStart recipient;
    auto recipient_program = MakePhasineProgram();
    recipient_program.phasine.parameters.resonance = 0.75f;
    Expect(Prepare(MakeModalineProgram(), 48U, 110U, 0.0f, donor)
               && Prepare(recipient_program, 60U, 112U, 0.0f, recipient),
           "Phasine resonance pending fixtures must prepare");

    TestVoice voice;
    voice.Init(48000.0f, &sine_table);
    Expect(voice.Start(0U, 48U, 1U, donor),
           "resonance pending donor must start");
    for(std::size_t frame = 0U; frame < 64U; ++frame)
        voice.Process();
    Expect(voice.Start(1U, 60U, 2U, recipient),
           "resonance pending recipient must enter the seam");

    for(uint32_t frame = 0U;
        frame < variasynth::VoiceSlot::kIncompatibleFadeSamples;
        ++frame)
        voice.Process();
    Expect(voice.RenderingStructure() == variasynth::StructureId::Phasine,
           "pending Phasine must commit with its immutable prepared resonance");
}

void TestFreshStringlineParity()
{
    variasynth::dsp::SineTable sine_table;
    sine_table.Init();
    TestVoice seam;
    seam.Init(48000.0f, &sine_table);
    variasynth::PreparedVoiceStart prepared;
    auto program = MakeStringlineProgram(-0.1f);
    EngageParityFilter(program);
    program.output_filter.response_q7 = -64;
    program.output_filter.contour_octaves = -2.0f;
    program.output_filter.contour_seconds = 0.015f;
    Expect(Prepare(program, 43U, 118U, 0.0f, prepared)
               && prepared.output_filter_response_q7 == -64,
           "Stringline parity fixture must prepare");
    Expect(seam.Start(0U, 43U, 1U, prepared),
           "Stringline parity start must succeed");

    variasynth::StringlineDelayLine delay = {};
    variasynth::StringlineVoice direct;
    direct.Init(48000.0f, &sine_table, delay);
    direct.Start(prepared.stringline);
    variasynth::dsp::StereoOutputFilter filter;
    filter.Init(48000.0f);
    Expect(filter.Start(prepared.output_filter,
                        prepared.output_filter_contour,
                        prepared.output_filter_response_q7),
           "Stringline parity filter must start");
    for(std::size_t frame = 0U; frame < 2048U; ++frame)
        Expect(FrameEqual(seam.Process(),
                          PanFilterAndScaleFrame(
                              direct.Process(), prepared, filter)),
               "fresh Stringline seam must match its concrete voice exactly");

    seam.Reset();
    direct.Reset();
    filter.Reset();
    Expect(seam.Start(0U, 43U, 2U, prepared),
           "Stringline restart must succeed");
    direct.Start(prepared.stringline);
    Expect(filter.Start(prepared.output_filter,
                        prepared.output_filter_contour,
                        prepared.output_filter_response_q7),
           "Stringline parity filter must restart");
    for(std::size_t frame = 0U; frame < 512U; ++frame)
        Expect(FrameEqual(seam.Process(),
                          PanFilterAndScaleFrame(
                              direct.Process(), prepared, filter)),
               "reset Stringline seam must match its concrete restart");
}

void TestFreshGlassineParity()
{
    variasynth::dsp::SineTable sine_table;
    sine_table.Init();
    TestVoice seam;
    seam.Init(48000.0f, &sine_table);
    variasynth::PreparedVoiceStart prepared;
    auto program = MakeGlassineProgram(0.4f);
    EngageParityFilter(program);
    program.output_filter.response_q7
        = variasynth::dsp::kHighpassOutputFilterResponseQ7;
    program.output_filter.key_tracking_q15
        = variasynth::dsp::kMaximumOutputFilterTrackingQ15;
    program.output_filter.contour_octaves = 2.0f;
    program.output_filter.contour_seconds = 0.02f;
    Expect(Prepare(program, 69U, 120U, 0.75f, prepared)
               && prepared.output_filter_response_q7
                      == variasynth::dsp::kHighpassOutputFilterResponseQ7,
           "Glassine parity fixture must prepare");
    Expect(seam.Start(3U, 69U, 1U, prepared),
           "Glassine parity start must succeed");

    variasynth::GlassineVoice direct;
    direct.Init(48000.0f, &sine_table);
    direct.Start(prepared.glassine);
    variasynth::dsp::StereoOutputFilter filter;
    filter.Init(48000.0f);
    Expect(filter.Start(prepared.output_filter,
                        prepared.output_filter_contour,
                        prepared.output_filter_response_q7),
           "Glassine parity filter must start");
    for(std::size_t frame = 0U; frame < 1024U; ++frame)
        Expect(FrameEqual(seam.Process(),
                          PanFilterAndScaleFrame(
                              direct.Process(), prepared, filter)),
               "fresh Glassine seam must match its concrete voice exactly");
}

void TestGlassinePressureTrajectory()
{
    constexpr float sample_rate = 48000.0f;
    constexpr float velocity    = 96.0f / 127.0f;
    variasynth::GlassineParameters parameters;
    parameters.pressure = 0.40f;
    const auto prepared = variasynth::PrepareGlassineVoice(
        parameters, 60.0f, velocity, sample_rate);

    Expect(variasynth::IsValidPreparedGlassineVoice(prepared)
               && prepared.friction_scale_target
                      == variasynth::GlassineFrictionScale(
                          parameters.pressure, velocity),
           "prepared Glassine pressure must retain the exact physical target");

    variasynth::dsp::SineTable sine_table;
    sine_table.Init();
    variasynth::GlassineVoice voice;
    voice.Init(sample_rate, &sine_table);
    voice.Start(prepared);
    Expect(voice.IsActive() && !voice.IsPressureMoving()
               && voice.FrictionScale() == prepared.friction_scale_target
               && voice.FrictionTarget() == prepared.friction_scale_target,
           "fresh Glassine must start directly at its programmed pressure");

    voice.SetPressure(1.0f);
    const float high_target
        = variasynth::GlassineFrictionScale(1.0f, velocity);
    Expect(voice.IsPressureMoving() && voice.FrictionTarget() == high_target
               && voice.FrictionScale() < high_target,
           "live high pressure must set a bounded moving target");
    float previous = voice.FrictionScale();
    bool  rose_monotonically = true;
    for(std::size_t frame = 0U;
        frame < 50000U && voice.IsPressureMoving();
        ++frame)
    {
        voice.Process();
        rose_monotonically
            = rose_monotonically && voice.FrictionScale() >= previous
              && voice.FrictionScale() <= high_target;
        previous = voice.FrictionScale();
    }
    Expect(rose_monotonically && !voice.IsPressureMoving()
               && voice.FrictionScale() == high_target,
           "Glassine pressure rise must converge monotonically to exact target");

    voice.SetPressure(0.0f);
    const float low_target
        = variasynth::GlassineFrictionScale(0.0f, velocity);
    previous = voice.FrictionScale();
    bool fell_monotonically = true;
    for(std::size_t frame = 0U;
        frame < 50000U && voice.IsPressureMoving();
        ++frame)
    {
        voice.Process();
        fell_monotonically
            = fell_monotonically && voice.FrictionScale() <= previous
              && voice.FrictionScale() >= low_target;
        previous = voice.FrictionScale();
    }
    Expect(fell_monotonically && !voice.IsPressureMoving()
               && voice.FrictionScale() == low_target,
           "Glassine pressure fall must converge monotonically to exact target");

    const float before_invalid = voice.FrictionTarget();
    voice.SetPressure(std::numeric_limits<float>::quiet_NaN());
    Expect(voice.FrictionTarget() == before_invalid,
           "non-finite Glassine pressure must leave physical state unchanged");

    variasynth::GlassineVoice held;
    held.Init(sample_rate, &sine_table);
    held.Start(prepared, 0.35f);
    const float held_target = std::min(
        variasynth::kGlassineFrictionFloor
            + variasynth::kGlassineFrictionRange * velocity,
        prepared.friction_scale_target
            + variasynth::kGlassineFrictionRange * velocity * 0.35f);
    Expect(held.FrictionScale() == held_target
               && held.FrictionTarget() == held_target
               && !held.IsPressureMoving(),
           "held pressure must start Glassine directly at its combined target");
}

void TestLiveLevelSmoothingAndPendingOwnership()
{
    constexpr float sample_rate = 48000.0f;
    variasynth::dsp::SineTable sine_table;
    sine_table.Init();

    auto zero_program = MakeGlassineProgram();
    zero_program.glassine.parameters.level = 0.0f;
    variasynth::PreparedVoiceStart zero_start;
    Expect(Prepare(zero_program, 57U, 118U, 0.0f, zero_start),
           "zero-level Glassine fixture must prepare");

    TestVoice zero_voice;
    zero_voice.Init(sample_rate, &sine_table);
    Expect(zero_voice.Start(2U, 57U, 1U, zero_start),
           "zero-level Glassine fixture must start");
    variasynth::GlassineVoice direct;
    direct.Init(sample_rate, &sine_table);
    direct.Start(zero_start.glassine);

    for(std::size_t frame = 0U; frame < 96U; ++frame)
    {
        const auto output = zero_voice.Process();
        direct.Process();
        Expect(output.left == 0.0f && output.right == 0.0f,
               "level zero must silence without stopping physical evolution");
    }
    Expect(zero_voice.IsActive(),
           "a level-zero gated voice must remain physically active");

    zero_voice.ApplyPartLevel(1U, 1.0f);
    for(std::size_t frame = 0U; frame < 32U; ++frame)
    {
        const auto output = zero_voice.Process();
        direct.Process();
        Expect(output.left == 0.0f && output.right == 0.0f,
               "another Part's level must not reach the voice");
    }

    zero_voice.ApplyPartLevel(2U, 1.0f);
    const float coefficient
        = 1.0f
          - std::exp(-variasynth::dsp::kLnOneThousand
                     / (variasynth::VoiceSlot::kLevelSmoothingSeconds
                        * sample_rate));
    float expected_level = 0.0f;
    bool  became_audible = false;
    for(std::size_t frame = 0U; frame < 512U; ++frame)
    {
        expected_level += coefficient * (1.0f - expected_level);
        if(std::fabs(1.0f - expected_level)
           <= variasynth::VoiceSlot::kLevelConvergenceEpsilon)
            expected_level = 1.0f;
        const auto output   = zero_voice.Process();
        const auto expected = PanAndScaleFrame(
            direct.Process(), zero_start.pan, expected_level);
        Expect(FrameEqual(output, expected),
               "live level must follow the declared sample trajectory");
        Expect(FrameFinite(output),
               "live level trajectory must remain finite");
        became_audible = became_audible || std::fabs(output.left) > 1.0e-7f
                         || std::fabs(output.right) > 1.0e-7f;
    }
    Expect(became_audible,
           "raising level must recover a still-active physical voice");

    variasynth::PreparedVoiceStart donor_start;
    variasynth::PreparedVoiceStart recipient_start;
    Expect(Prepare(MakeModalineProgram(), 48U, 112U, 0.0f, donor_start)
               && Prepare(MakeGlassineProgram(),
                          65U,
                          116U,
                          0.0f,
                          recipient_start),
           "cross-Part level replacement fixtures must prepare");

    TestVoice changed;
    TestVoice control;
    changed.Init(sample_rate, &sine_table);
    control.Init(sample_rate, &sine_table);
    Expect(changed.Start(0U, 48U, 2U, donor_start)
               && control.Start(0U, 48U, 2U, donor_start),
           "cross-Part level donors must start");
    for(std::size_t frame = 0U; frame < 64U; ++frame)
        Expect(FrameEqual(changed.Process(), control.Process()),
               "cross-Part donors must begin bit-identically");
    Expect(changed.Start(1U, 65U, 3U, recipient_start)
               && control.Start(1U, 65U, 3U, recipient_start),
           "cross-Part level recipients must enter pending state");
    changed.ApplyPartLevel(1U, 0.0f);
    for(uint32_t frame = 0U;
        frame < variasynth::VoiceSlot::kIncompatibleFadeSamples;
        ++frame)
        Expect(FrameEqual(changed.Process(), control.Process()),
               "pending recipient level must not alter the donor fade");

    bool control_audible = false;
    for(std::size_t frame = 0U; frame < 128U; ++frame)
    {
        const auto changed_frame = changed.Process();
        const auto control_frame = control.Process();
        Expect(changed_frame.left == 0.0f && changed_frame.right == 0.0f,
               "pending level zero must initialize the recipient silently");
        control_audible
            = control_audible || std::fabs(control_frame.left) > 1.0e-7f
              || std::fabs(control_frame.right) > 1.0e-7f;
    }
    Expect(changed.IsActive() && control_audible,
           "silent pending level must preserve an active recipient");

    changed.ApplyPartLevel(0U, 1.0f);
    for(std::size_t frame = 0U; frame < 32U; ++frame)
    {
        const auto output = changed.Process();
        Expect(output.left == 0.0f && output.right == 0.0f,
               "donor Part level must not leak into its recipient");
    }
    changed.ApplyPartLevel(1U, 1.0f);
    bool recipient_recovered = false;
    for(std::size_t frame = 0U; frame < 512U; ++frame)
    {
        const auto output = changed.Process();
        Expect(FrameFinite(output),
               "recipient live-level recovery must remain finite");
        recipient_recovered
            = recipient_recovered || std::fabs(output.left) > 1.0e-7f
              || std::fabs(output.right) > 1.0e-7f;
    }
    Expect(recipient_recovered,
           "the recipient's own Part level must recover its output");
}

void TestScalarAndBlockLevelParity()
{
    variasynth::dsp::SineTable sine_table;
    sine_table.Init();
    for(const auto structure : kStructures)
    {
        variasynth::PreparedVoiceStart prepared;
        Expect(Prepare(ProgramFor(structure), 55U, 114U, 0.0f, prepared),
               "scalar/block level fixture must prepare");
        TestVoice scalar;
        TestVoice blocked;
        scalar.Init(48000.0f, &sine_table);
        blocked.Init(48000.0f, &sine_table);
        Expect(scalar.Start(2U, 55U, 1U, prepared)
                   && blocked.Start(2U, 55U, 1U, prepared),
               "scalar/block level fixture must start");

        ExpectScalarBlockParity(
            scalar,
            blocked,
            96U,
            "stable scalar and block level paths must be bit-exact");
        scalar.ApplyPartLevel(2U, 0.13f);
        blocked.ApplyPartLevel(2U, 0.13f);
        ExpectScalarBlockParity(
            scalar,
            blocked,
            512U,
            "moving scalar and block level paths must be bit-exact");
        ExpectScalarBlockParity(
            scalar,
            blocked,
            128U,
            "settled scalar and block level paths must remain bit-exact");

        variasynth::dsp::EqualPowerPanConfiguration moved_pan;
        Expect(variasynth::dsp::TryPrepareEqualPowerPan(0.83f,
                                                        &moved_pan),
               "scalar/block pan target must prepare");
        scalar.ApplyPartPan(2U, moved_pan);
        blocked.ApplyPartPan(2U, moved_pan);
        ExpectScalarBlockParity(
            scalar,
            blocked,
            240U,
            "moving scalar and block pan paths must be bit-exact");
        ExpectScalarBlockParity(
            scalar,
            blocked,
            128U,
            "settled scalar and block pan paths must remain bit-exact");

        variasynth::dsp::OutputFilterConfiguration filtered;
        Expect(variasynth::dsp::TryPrepareOutputFilter(
                   1200.0f, 0.75f, false, 48000.0f, &filtered),
               "scalar/block filter target must prepare");
        scalar.ApplyPartOutputFilter(2U, filtered);
        blocked.ApplyPartOutputFilter(2U, filtered);
        ExpectScalarBlockParity(
            scalar,
            blocked,
            512U,
            "moving scalar and block filter paths must be bit-exact");
        ExpectScalarBlockParity(
            scalar,
            blocked,
            128U,
            "stable filtered scalar and block paths must remain bit-exact");

        for(const float depth : {-3.0f, 3.0f})
        {
            auto contour_program = ProgramFor(structure);
            contour_program.output_filter.cutoff_hz
                = depth < 0.0f ? 4000.0f : 500.0f;
            contour_program.output_filter.resonance = 0.4f;
            contour_program.output_filter.contour_octaves = depth;
            contour_program.output_filter.contour_seconds
                = depth < 0.0f ? 0.25f : 0.005f;
            contour_program.output_filter.bypass = false;
            variasynth::PreparedVoiceStart contour_start;
            Expect(Prepare(contour_program,
                           55U,
                           127U,
                           0.0f,
                           contour_start),
                   "scalar/block contour fixture must prepare");
            TestVoice contour_scalar;
            TestVoice contour_blocked;
            contour_scalar.Init(48000.0f, &sine_table);
            contour_blocked.Init(48000.0f, &sine_table);
            Expect(contour_scalar.Start(2U, 55U, 2U, contour_start)
                       && contour_blocked.Start(
                           2U, 55U, 2U, contour_start),
                   "scalar/block contour fixture must start");
            ExpectScalarBlockParity(
                contour_scalar,
                contour_blocked,
                128U,
                "active positive and negative contours must retain "
                "scalar/block parity");

            variasynth::dsp::OutputFilterConfiguration moved;
            Expect(variasynth::dsp::TryPrepareOutputFilter(
                       1700.0f, 0.8f, false, 48000.0f, &moved),
                   "live-base contour target must prepare");
            contour_scalar.ApplyPartOutputFilter(2U, moved);
            contour_blocked.ApplyPartOutputFilter(2U, moved);
            ExpectScalarBlockParity(
                contour_scalar,
                contour_blocked,
                512U,
                "active or completed contour with moving base must retain "
                "scalar/block parity");
        }
    }
}

void TestLivePanSmoothingAndPendingOwnership()
{
    constexpr float sample_rate = 48000.0f;
    variasynth::dsp::SineTable sine_table;
    sine_table.Init();
    variasynth::dsp::EqualPowerPanConfiguration hard_left;
    variasynth::dsp::EqualPowerPanConfiguration hard_right;
    Expect(variasynth::dsp::TryPrepareEqualPowerPan(-1.0f, &hard_left)
               && variasynth::dsp::TryPrepareEqualPowerPan(1.0f,
                                                            &hard_right),
           "live-pan extremes must prepare");

    for(const auto structure : kStructures)
    {
        variasynth::PreparedVoiceStart prepared;
        Expect(Prepare(ProgramFor(structure, -1.0f),
                       57U,
                       118U,
                       0.0f,
                       prepared),
               "catalog live-pan fixture must prepare");
        TestVoice changed;
        TestVoice control;
        changed.Init(sample_rate, &sine_table);
        control.Init(sample_rate, &sine_table);
        Expect(changed.Start(2U, 57U, 1U, prepared)
                   && control.Start(2U, 57U, 1U, prepared),
               "catalog live-pan fixtures must start");
        for(std::size_t frame = 0U; frame < 64U; ++frame)
            Expect(FrameEqual(changed.Process(), control.Process()),
                   "catalog live-pan fixtures must begin identically");

        changed.ApplyPartPan(1U, hard_right);
        Expect(!changed.PanState().IsMoving(),
               "another Part's pan must not reach a physical voice");
        for(std::size_t frame = 0U; frame < 32U; ++frame)
            Expect(FrameEqual(changed.Process(), control.Process()),
                   "another Part's pan must preserve exact output");

        changed.ApplyPartPan(2U, hard_right);
        Expect(changed.PanState().IsMoving()
                   && changed.PanState().RemainingSamples() == 240U,
               "the owning Part must start one five-millisecond pan sweep");
        bool diverged = false;
        for(std::size_t frame = 0U; frame < 240U; ++frame)
        {
            const auto changed_frame = changed.Process();
            const auto control_frame = control.Process();
            diverged = diverged || !FrameEqual(changed_frame, control_frame);
            Expect(FrameFinite(changed_frame)
                       && changed.PanState().StateIsFiniteAndBounded(),
                   "catalog live-pan motion must remain finite and bounded");
        }
        Expect(diverged && !changed.PanState().IsMoving()
                   && changed.PanState().CurrentConfiguration().angle
                          == hard_right.angle
                   && changed.Structure() == structure
                   && changed.IsActive() == control.IsActive(),
               "live pan must reach target without changing Machine lifecycle");
    }

    auto silent_program = MakeGlassineProgram(-1.0f);
    silent_program.glassine.parameters.level = 0.0f;
    variasynth::PreparedVoiceStart silent_start;
    Expect(Prepare(silent_program, 60U, 120U, 0.0f, silent_start),
           "silent live-pan fixture must prepare");
    TestVoice silent;
    silent.Init(sample_rate, &sine_table);
    Expect(silent.Start(3U, 60U, 2U, silent_start),
           "silent live-pan fixture must start");
    silent.ApplyPartPan(3U, hard_right);
    for(std::size_t frame = 0U; frame < 240U; ++frame)
    {
        const auto output = silent.Process();
        Expect(output.left == 0.0f && output.right == 0.0f,
               "pan must not make a level-zero voice audible");
    }
    Expect(silent.IsActive() && !silent.PanState().IsMoving(),
           "silent pan motion must not terminate physical evolution");

    variasynth::PreparedVoiceStart donor;
    variasynth::PreparedVoiceStart recipient;
    Expect(Prepare(MakeModalineProgram(-1.0f),
                   48U,
                   112U,
                   0.0f,
                   donor)
               && Prepare(MakeGlassineProgram(0.0f),
                          65U,
                          116U,
                          0.0f,
                          recipient),
           "pending live-pan fixtures must prepare");
    TestVoice changed;
    TestVoice control;
    changed.Init(sample_rate, &sine_table);
    control.Init(sample_rate, &sine_table);
    Expect(changed.Start(0U, 48U, 3U, donor)
               && control.Start(0U, 48U, 3U, donor),
           "pending live-pan donors must start");
    for(std::size_t frame = 0U; frame < 64U; ++frame)
        Expect(FrameEqual(changed.Process(), control.Process()),
               "pending live-pan donors must begin identically");
    Expect(changed.Start(1U, 65U, 4U, recipient)
               && control.Start(1U, 65U, 4U, recipient),
           "pending live-pan recipients must enter the seam");
    changed.ApplyPartPan(1U, hard_right);
    for(uint32_t frame = 0U;
        frame < variasynth::VoiceSlot::kIncompatibleFadeSamples;
        ++frame)
        Expect(FrameEqual(changed.Process(), control.Process()),
               "pending recipient pan must not alter the donor fade");
    Expect(!changed.PanState().IsMoving()
               && changed.PanState().CurrentConfiguration().angle
                      == hard_right.angle,
           "pending recipient must start directly at its updated pan target");
    bool pending_diverged = false;
    for(std::size_t frame = 0U; frame < 128U; ++frame)
    {
        const auto changed_frame = changed.Process();
        const auto control_frame = control.Process();
        pending_diverged
            = pending_diverged || !FrameEqual(changed_frame, control_frame);
        Expect(FrameFinite(changed_frame),
               "pending pan recipient must remain finite after commit");
    }
    Expect(pending_diverged && changed.Part() == 1U,
           "pending recipient must own its updated pan without donor leakage");

    changed.Reset();
    variasynth::dsp::EqualPowerPanConfiguration center;
    Expect(variasynth::dsp::TryPrepareEqualPowerPan(0.0f, &center)
               && !changed.IsActive()
               && !changed.PanState().IsMoving()
               && changed.PanState().CurrentConfiguration().angle
                      == center.angle,
           "reset must clear pan motion to the canonical center state");
}

void TestPendingFilterContourOwnership()
{
    variasynth::dsp::SineTable sine_table;
    sine_table.Init();
    variasynth::PreparedVoiceStart donor;
    Expect(Prepare(MakeModalineProgram(), 48U, 112U, 0.0f, donor),
           "pending-contour donor must prepare");

    auto contour_program = MakeGlassineProgram();
    contour_program.output_filter.cutoff_hz       = 700.0f;
    contour_program.output_filter.resonance       = 0.3f;
    contour_program.output_filter.contour_octaves = 3.0f;
    contour_program.output_filter.contour_seconds = 0.5f;
    contour_program.output_filter.bypass          = false;
    auto neutral_program = contour_program;
    neutral_program.output_filter.contour_octaves = 0.0f;
    variasynth::PreparedVoiceStart contour_recipient;
    variasynth::PreparedVoiceStart neutral_recipient;
    Expect(Prepare(contour_program,
                   65U,
                   127U,
                   0.0f,
                   contour_recipient)
               && Prepare(neutral_program,
                          65U,
                          127U,
                          0.0f,
                          neutral_recipient),
           "pending contour recipients must prepare independently");

    TestVoice changed;
    TestVoice control;
    changed.Init(48000.0f, &sine_table);
    control.Init(48000.0f, &sine_table);
    Expect(changed.Start(0U, 48U, 1U, donor)
               && control.Start(0U, 48U, 1U, donor),
           "pending-contour donors must start");
    for(std::size_t frame = 0U; frame < 64U; ++frame)
        Expect(FrameEqual(changed.Process(), control.Process()),
               "pending-contour donors must begin identically");
    Expect(changed.Start(1U, 65U, 2U, contour_recipient)
               && control.Start(1U, 65U, 2U, neutral_recipient),
           "pending contour recipients must enter the replacement seam");
    for(uint32_t frame = 0U;
        frame < variasynth::VoiceSlot::kIncompatibleFadeSamples;
        ++frame)
        Expect(FrameEqual(changed.Process(), control.Process()),
               "pending contour state must not start during the donor fade");

    bool diverged = false;
    for(std::size_t frame = 0U; frame < 512U; ++frame)
    {
        const auto changed_frame = changed.Process();
        const auto control_frame = control.Process();
        Expect(FrameFinite(changed_frame) && FrameFinite(control_frame),
               "pending contour recipients must remain finite after commit");
        diverged = diverged || !FrameEqual(changed_frame, control_frame);
    }
    Expect(diverged,
           "pending replacement must start with its own prepared contour snapshot");
}

void TestOutputFilterPendingOwnership()
{
    variasynth::dsp::SineTable sine_table;
    sine_table.Init();
    variasynth::PreparedVoiceStart donor;
    variasynth::PreparedVoiceStart recipient;
    Expect(Prepare(MakeModalineProgram(), 48U, 112U, 0.0f, donor)
               && Prepare(MakeGlassineProgram(),
                          65U,
                          116U,
                          0.0f,
                          recipient),
           "pending-filter replacement fixtures must prepare");
    variasynth::dsp::OutputFilterConfiguration filtered;
    Expect(variasynth::dsp::TryPrepareOutputFilter(
               900.0f, 1.0f, false, 48000.0f, &filtered),
           "pending-filter target must prepare");

    TestVoice changed;
    TestVoice control;
    changed.Init(48000.0f, &sine_table);
    control.Init(48000.0f, &sine_table);
    Expect(changed.Start(0U, 48U, 1U, donor)
               && control.Start(0U, 48U, 1U, donor),
           "pending-filter donors must start");
    for(std::size_t frame = 0U; frame < 64U; ++frame)
        Expect(FrameEqual(changed.Process(), control.Process()),
               "pending-filter donors must begin bit-identically");
    Expect(changed.Start(1U, 65U, 2U, recipient)
               && control.Start(1U, 65U, 2U, recipient),
           "pending-filter recipients must enter the seam");
    changed.ApplyPartOutputFilter(1U, filtered);
    for(uint32_t frame = 0U;
        frame < variasynth::VoiceSlot::kIncompatibleFadeSamples;
        ++frame)
        Expect(FrameEqual(changed.Process(), control.Process()),
               "pending recipient filter must not alter its donor fade");

    bool diverged = false;
    for(std::size_t frame = 0U; frame < 512U; ++frame)
    {
        const auto changed_frame = changed.Process();
        const auto control_frame = control.Process();
        Expect(FrameFinite(changed_frame) && FrameFinite(control_frame),
               "pending recipient filter must remain finite after commit");
        diverged = diverged || !FrameEqual(changed_frame, control_frame);
    }
    Expect(diverged,
           "pending recipient must start with its own captured filter target");

    TestVoice wrong_part;
    TestVoice reference;
    wrong_part.Init(48000.0f, &sine_table);
    reference.Init(48000.0f, &sine_table);
    Expect(wrong_part.Start(1U, 65U, 3U, recipient)
               && reference.Start(1U, 65U, 3U, recipient),
           "filter Part-isolation voices must start");
    wrong_part.ApplyPartOutputFilter(0U, filtered);
    ExpectScalarBlockParity(
        wrong_part,
        reference,
        512U,
        "another Part's filter must not reach the physical voice");
}

void TestTrackedOutputFilterLiveBaseOwnership()
{
    constexpr float sample_rate = 48000.0f;
    variasynth::dsp::SineTable sine_table;
    sine_table.Init();

    for(const auto structure : kStructures)
    {
        auto program = ProgramFor(structure);
        program.output_filter.cutoff_hz       = 600.0f;
        program.output_filter.resonance       = 0.25f;
        program.output_filter.contour_octaves = 2.0f;
        program.output_filter.contour_seconds = 0.005f;
        program.output_filter.key_tracking_q15
            = variasynth::dsp::kMaximumOutputFilterTrackingQ15;
        program.output_filter.bypass = false;
        variasynth::PreparedVoiceStart prepared;
        Expect(Prepare(program, 72U, 127U, 0.0f, prepared)
                   && prepared.output_filter_contour.key_ratio == 2.0f,
               "catalog live-base fixture must capture +100 percent tracking");

        TestVoice changed;
        TestVoice reference;
        changed.Init(sample_rate, &sine_table);
        reference.Init(sample_rate, &sine_table);
        Expect(changed.Start(2U, 72U, 1U, prepared)
                   && reference.Start(2U, 72U, 1U, prepared),
               "tracked live-base fixture must start matching voices");
        ExpectScalarBlockParity(
            changed,
            reference,
            64U,
            "tracked live-base fixtures must begin bit-identically");

        auto live_program = program.output_filter;
        live_program.cutoff_hz = 1100.0f;
        live_program.resonance = 0.8f;
        variasynth::dsp::OutputFilterConfiguration neutral_target;
        variasynth::dsp::OutputFilterConfiguration tracked_target;
        Expect(variasynth::dsp::TryPrepareOutputFilter(
                   live_program.cutoff_hz,
                   live_program.resonance,
                   live_program.bypass,
                   sample_rate,
                   &neutral_target)
                   && variasynth::dsp::TryPrepareTrackedOutputFilter(
                       live_program.cutoff_hz,
                       live_program.resonance,
                       live_program.bypass,
                       2.0f,
                       sample_rate,
                       &tracked_target),
               "neutral and note-relative live targets must prepare");
        changed.ApplyPartOutputFilter(
            2U, live_program, neutral_target, sample_rate);
        reference.ApplyPartOutputFilter(2U, tracked_target);
        ExpectScalarBlockParity(
            changed,
            reference,
            512U,
            "live cutoff and resonance must reapply captured tracking");
        ExpectScalarBlockParity(
            changed,
            reference,
            128U,
            "settled tracked live targets must remain bit-identical");

        live_program.bypass = true;
        Expect(variasynth::dsp::TryPrepareOutputFilter(
                   live_program.cutoff_hz,
                   live_program.resonance,
                   live_program.bypass,
                   sample_rate,
                   &neutral_target)
                   && variasynth::dsp::TryPrepareTrackedOutputFilter(
                       live_program.cutoff_hz,
                       live_program.resonance,
                       live_program.bypass,
                       2.0f,
                       sample_rate,
                       &tracked_target),
               "tracked bypass targets must prepare");
        changed.ApplyPartOutputFilter(
            2U, live_program, neutral_target, sample_rate);
        reference.ApplyPartOutputFilter(2U, tracked_target);
        ExpectScalarBlockParity(
            changed,
            reference,
            512U,
            "live bypass must preserve the captured note relationship");

        live_program.cutoff_hz = 900.0f;
        live_program.bypass    = false;
        Expect(variasynth::dsp::TryPrepareOutputFilter(
                   live_program.cutoff_hz,
                   live_program.resonance,
                   live_program.bypass,
                   sample_rate,
                   &neutral_target)
                   && variasynth::dsp::TryPrepareTrackedOutputFilter(
                       live_program.cutoff_hz,
                       live_program.resonance,
                       live_program.bypass,
                       2.0f,
                       sample_rate,
                       &tracked_target),
               "tracked re-engagement targets must prepare");
        changed.ApplyPartOutputFilter(
            2U, live_program, neutral_target, sample_rate);
        reference.ApplyPartOutputFilter(2U, tracked_target);
        ExpectScalarBlockParity(
            changed,
            reference,
            512U,
            "re-engagement must restore tracked cutoff without contour restart");
    }

    auto two_pitch_program = MakeModalineProgram();
    two_pitch_program.output_filter.cutoff_hz = 1000.0f;
    two_pitch_program.output_filter.resonance = 0.2f;
    two_pitch_program.output_filter.key_tracking_q15
        = variasynth::dsp::kMaximumOutputFilterTrackingQ15;
    two_pitch_program.output_filter.bypass = false;
    variasynth::PreparedVoiceStart low_start;
    variasynth::PreparedVoiceStart high_start;
    Expect(Prepare(two_pitch_program, 48U, 120U, 0.0f, low_start)
               && Prepare(two_pitch_program,
                          72U,
                          120U,
                          0.0f,
                          high_start)
               && low_start.output_filter_contour.key_ratio == 0.5f
               && high_start.output_filter_contour.key_ratio == 2.0f,
           "two-pitch live tracking fixtures must capture distinct ratios");
    TestVoice low_changed;
    TestVoice low_reference;
    TestVoice high_changed;
    TestVoice high_reference;
    low_changed.Init(sample_rate, &sine_table);
    low_reference.Init(sample_rate, &sine_table);
    high_changed.Init(sample_rate, &sine_table);
    high_reference.Init(sample_rate, &sine_table);
    Expect(low_changed.Start(0U, 48U, 10U, low_start)
               && low_reference.Start(0U, 48U, 10U, low_start)
               && high_changed.Start(0U, 72U, 11U, high_start)
               && high_reference.Start(0U, 72U, 11U, high_start),
           "two-pitch live tracking voices must start");

    struct LiveTarget
    {
        float cutoff_hz;
        float resonance;
        bool  bypass;
    };
    const LiveTarget targets[] = {
        {1500.0f, 0.2f, false},
        {3000.0f, 0.9f, false},
        {18000.0f, 0.0f, true},
        {700.0f, 0.6f, false},
    };
    for(const LiveTarget& target : targets)
    {
        auto raw = two_pitch_program.output_filter;
        raw.cutoff_hz = target.cutoff_hz;
        raw.resonance = target.resonance;
        raw.bypass    = target.bypass;
        variasynth::dsp::OutputFilterConfiguration neutral;
        variasynth::dsp::OutputFilterConfiguration low_physical;
        variasynth::dsp::OutputFilterConfiguration high_physical;
        Expect(variasynth::dsp::TryPrepareOutputFilter(
                   raw.cutoff_hz,
                   raw.resonance,
                   raw.bypass,
                   sample_rate,
                   &neutral)
                   && variasynth::dsp::TryPrepareTrackedOutputFilter(
                       raw.cutoff_hz,
                       raw.resonance,
                       raw.bypass,
                       0.5f,
                       sample_rate,
                       &low_physical)
                   && variasynth::dsp::TryPrepareTrackedOutputFilter(
                       raw.cutoff_hz,
                       raw.resonance,
                       raw.bypass,
                       2.0f,
                       sample_rate,
                       &high_physical),
               "two-pitch live target sequence must prepare");
        low_changed.ApplyPartOutputFilter(
            0U, raw, neutral, sample_rate);
        high_changed.ApplyPartOutputFilter(
            0U, raw, neutral, sample_rate);
        low_reference.ApplyPartOutputFilter(0U, low_physical);
        high_reference.ApplyPartOutputFilter(0U, high_physical);
        ExpectScalarBlockParity(
            low_changed,
            low_reference,
            512U,
            "low tracked note must retain its ratio across live changes");
        ExpectScalarBlockParity(
            high_changed,
            high_reference,
            512U,
            "high tracked note must retain its ratio across live changes");
    }

    variasynth::PreparedVoiceStart donor;
    auto recipient_program = MakeGlassineProgram();
    recipient_program.output_filter.cutoff_hz = 500.0f;
    recipient_program.output_filter.resonance = 0.3f;
    recipient_program.output_filter.key_tracking_q15
        = variasynth::dsp::kMaximumOutputFilterTrackingQ15;
    recipient_program.output_filter.bypass = false;
    variasynth::PreparedVoiceStart recipient;
    Expect(Prepare(MakeModalineProgram(), 48U, 112U, 0.0f, donor)
               && Prepare(recipient_program,
                          72U,
                          120U,
                          0.0f,
                          recipient)
               && recipient.output_filter_contour.key_ratio == 2.0f,
           "tracked pending ownership fixtures must prepare");

    TestVoice pending_changed;
    TestVoice pending_reference;
    pending_changed.Init(sample_rate, &sine_table);
    pending_reference.Init(sample_rate, &sine_table);
    Expect(pending_changed.Start(0U, 48U, 1U, donor)
               && pending_reference.Start(0U, 48U, 1U, donor)
               && pending_changed.Start(1U, 72U, 2U, recipient)
               && pending_reference.Start(1U, 72U, 2U, recipient),
           "tracked recipients must enter the pending seam");

    auto pending_program = recipient_program.output_filter;
    pending_program.cutoff_hz = 1300.0f;
    pending_program.resonance = 0.7f;
    variasynth::dsp::OutputFilterConfiguration pending_neutral;
    variasynth::dsp::OutputFilterConfiguration pending_tracked;
    Expect(variasynth::dsp::TryPrepareOutputFilter(
               pending_program.cutoff_hz,
               pending_program.resonance,
               pending_program.bypass,
               sample_rate,
               &pending_neutral)
               && variasynth::dsp::TryPrepareTrackedOutputFilter(
                   pending_program.cutoff_hz,
                   pending_program.resonance,
                   pending_program.bypass,
                   2.0f,
                   sample_rate,
                   &pending_tracked),
           "pending tracked live targets must prepare");
    pending_changed.ApplyPartOutputFilter(
        1U, pending_program, pending_neutral, sample_rate);
    pending_reference.ApplyPartOutputFilter(1U, pending_tracked);
    ExpectScalarBlockParity(
        pending_changed,
        pending_reference,
        variasynth::VoiceSlot::kIncompatibleFadeSamples,
        "pending live-base update must not alter the cross-Part donor fade");
    ExpectScalarBlockParity(
        pending_changed,
        pending_reference,
        512U,
        "pending recipient must commit with its own tracked live base");

    TestVoice wrong_part;
    TestVoice isolation_reference;
    wrong_part.Init(sample_rate, &sine_table);
    isolation_reference.Init(sample_rate, &sine_table);
    Expect(wrong_part.Start(1U, 72U, 3U, recipient)
               && isolation_reference.Start(1U, 72U, 3U, recipient),
           "tracked Part-isolation voices must start");
    wrong_part.ApplyPartOutputFilter(
        0U, pending_program, pending_neutral, sample_rate);
    ExpectScalarBlockParity(
        wrong_part,
        isolation_reference,
        512U,
        "another Part's live base must not reach a tracked voice");
}

void TestEveryProductReplacementBoundary()
{
    variasynth::dsp::SineTable sine_table;
    sine_table.Init();
    for(const auto donor : kStructures)
    {
        for(const auto recipient : kStructures)
        {
            TestVoice voice;
            voice.Init(48000.0f, &sine_table);
            variasynth::PreparedVoiceStart donor_start;
            variasynth::PreparedVoiceStart recipient_start;
            Expect(Prepare(ProgramFor(donor, -0.2f),
                           52U,
                           112U,
                           0.0f,
                           donor_start)
                       && Prepare(ProgramFor(recipient, 0.3f),
                                  67U,
                                  118U,
                                  0.25f,
                                  recipient_start),
                   "replacement pair must prepare");
            Expect(voice.Start(0U, 52U, 1U, donor_start),
                   "replacement donor must start");
            for(std::size_t frame = 0U; frame < 96U; ++frame)
                Expect(FrameFinite(voice.Process()),
                       "replacement donor warm-up must remain finite");

            Expect(voice.Start(1U, 67U, 2U, recipient_start),
                   "replacement recipient must enter the seam");
            Expect(voice.IsTransitioning() && voice.Structure() == recipient
                       && voice.RenderingStructure() == donor,
                   "pending replacement must expose target and donor identities");
            for(uint32_t frame = 1U;
                frame <= variasynth::VoiceSlot::kIncompatibleFadeSamples;
                ++frame)
            {
                const auto output = voice.Process();
                Expect(FrameFinite(output),
                       "replacement fade-out must remain finite");
                if(frame
                   == variasynth::VoiceSlot::kIncompatibleFadeSamples)
                    Expect(output.left == 0.0f && output.right == 0.0f,
                           "every product replacement must reach exact zero");
            }
            for(uint32_t frame = 0U;
                frame < variasynth::VoiceSlot::kIncompatibleFadeSamples;
                ++frame)
                Expect(FrameFinite(voice.Process()),
                       "replacement fade-in must remain finite");
            Expect(!voice.IsTransitioning()
                       && voice.RenderingStructure() == recipient,
                   "recipient must become stable after exactly one fade-in");
        }
    }
}

void TestPendingLifecycleAndReset()
{
    variasynth::dsp::SineTable sine_table;
    sine_table.Init();
    variasynth::PreparedVoiceStart donor;
    variasynth::PreparedVoiceStart gated;
    variasynth::PreparedVoiceStart ring_out;
    Expect(Prepare(MakeModalineProgram(), 50U, 108U, 0.0f, donor)
               && Prepare(MakePhasineProgram(), 60U, 110U, 0.0f, gated)
               && Prepare(MakeStringlineProgram(),
                          69U,
                          120U,
                          0.0f,
                          ring_out),
           "pending lifecycle fixtures must prepare");

    TestVoice voice;
    voice.Init(48000.0f, &sine_table);
    voice.Start(0U, 50U, 1U, donor);
    for(std::size_t frame = 0U; frame < 64U; ++frame)
        voice.Process();
    voice.Start(1U, 60U, 2U, gated);
    voice.Release();
    for(uint32_t frame = 0U;
        frame < variasynth::VoiceSlot::kIncompatibleFadeSamples;
        ++frame)
        voice.Process();
    Expect(!voice.IsActive(),
           "note-off must cancel a pending gated product start");

    voice.Start(0U, 50U, 3U, donor);
    for(std::size_t frame = 0U; frame < 64U; ++frame)
        voice.Process();
    voice.Start(1U, 69U, 4U, ring_out);
    voice.Release();
    for(uint32_t frame = 0U;
        frame < 2U * variasynth::VoiceSlot::kIncompatibleFadeSamples;
        ++frame)
        voice.Process();
    Expect(voice.IsActive() && !voice.IsTransitioning()
               && voice.RenderingStructure()
                      == variasynth::StructureId::Stringline,
           "note-off must not cancel a pending natural-tail start");

    voice.Reset();
    voice.Start(0U, 50U, 5U, donor);
    for(std::size_t frame = 0U; frame < 32U; ++frame)
        voice.Process();
    voice.Start(1U, 60U, 6U, gated);
    voice.AllNotesOff(1U);
    for(uint32_t frame = 0U;
        frame < variasynth::VoiceSlot::kIncompatibleFadeSamples;
        ++frame)
        voice.Process();
    Expect(!voice.IsActive(),
           "Part panic must cancel a pending gated start");

    voice.Start(0U, 50U, 7U, donor);
    voice.Start(1U, 60U, 8U, gated);
    voice.Reset();
    Expect(!voice.IsActive() && !voice.IsTransitioning(),
           "reset must clear current and pending product state");
    const auto silence = voice.Process();
    Expect(silence.left == 0.0f && silence.right == 0.0f,
           "reset product voice must render silence");
}

void TestDeterministicMixedSequence()
{
    variasynth::dsp::SineTable sine_table;
    sine_table.Init();
    TestVoice first;
    TestVoice second;
    first.Init(48000.0f, &sine_table);
    second.Init(48000.0f, &sine_table);

    variasynth::PreparedVoiceStart starts[4];
    for(uint8_t index = 0U; index < 4U; ++index)
        Expect(Prepare(ProgramFor(kStructures[index], -0.45f + index * 0.3f),
                       static_cast<uint8_t>(48U + index * 7U),
                       static_cast<uint8_t>(100U + index * 5U),
                       index == 3U ? 0.5f : 0.0f,
                       starts[index]),
               "deterministic product start must prepare");

    for(uint32_t frame = 0U; frame < 4096U; ++frame)
    {
        if(frame % 800U == 0U)
        {
            const uint8_t index = static_cast<uint8_t>((frame / 800U) & 3U);
            first.Start(index,
                        static_cast<uint8_t>(48U + index * 7U),
                        static_cast<uint64_t>(index + 1U),
                        starts[index]);
            second.Start(index,
                         static_cast<uint8_t>(48U + index * 7U),
                         static_cast<uint64_t>(index + 1U),
                         starts[index]);
        }
        if(frame == 2300U)
        {
            first.Release();
            second.Release();
        }

        const auto first_frame  = first.Process();
        const auto second_frame = second.Process();
        Expect(FrameEqual(first_frame, second_frame),
               "mixed product sequence must be bit deterministic");
        Expect(FrameFinite(first_frame),
               "mixed product sequence must remain finite");
    }
}

} // namespace

int main()
{
    std::cout << "product seam sizes: Program=" << sizeof(variasynth::Program)
              << " PreparedVoiceStart="
              << sizeof(variasynth::PreparedVoiceStart)
              << " Voice=" << sizeof(variasynth::VoiceSlot)
              << " EightVoices="
              << sizeof(variasynth::VoiceSlot) * 8U << '\n';
    TestIdentityAndStorage();
    TestStringlineVelocityPreparation();
    TestStringlineTuning();
    TestStringlineStiffnessStretchesPartials();
    TestStringlineRestartReadsNoStaleHistory();
    TestStringlineStaysBoundedAtEveryCorner();
    TestFreshModalineParity();
    TestFreshPhasineParity();
    TestPhasineResonancePreparationAndStaticIdentity();
    TestPhasineResonancePendingOwnership();
    TestPhasineResonanceAboveNyquistStaysAudible();
    TestSlowAttackCompletes();
    TestStoppedGlassineIgnoresPressure();
    TestFreshStringlineParity();
    TestFreshGlassineParity();
    TestGlassinePressureTrajectory();
    TestLiveLevelSmoothingAndPendingOwnership();
    TestScalarAndBlockLevelParity();
    TestLivePanSmoothingAndPendingOwnership();
    TestOutputFilterPendingOwnership();
    TestTrackedOutputFilterLiveBaseOwnership();
    TestPendingFilterContourOwnership();
    TestEveryProductReplacementBoundary();
    TestPendingLifecycleAndReset();
    TestDeterministicMixedSequence();
    if(failures == 0)
        std::cout << "Product catalog seam tests passed\n";
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
