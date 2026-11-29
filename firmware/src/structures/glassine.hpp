#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "dsp/primitives.hpp"

namespace variasynth
{

/**
 * Continuously excited resonator: bowed and rubbed bodies.
 *
 * The catalog's other Structures are all struck and decaying. This one is
 * driven for as long as the note is held, which gives the instrument a
 * sustaining gesture that is still physical rather than a pad.
 *
 * It shares Modaline's resonator topology and differs entirely in excitation,
 * which is the other half of the design space under the catalog thesis. A
 * friction characteristic sits in a feedback path around the mode bank: the
 * exciter responds to the resonator's own motion, which is what makes this a
 * self-oscillating system rather than noise pushed through a filter. That
 * feedback is also what makes it capable of running away, so the friction
 * output and the mode states are both bounded explicitly.
 *
 * Bowed-string and friction-driven synthesis are documented techniques with a
 * long literature. This is an independent derivation, acknowledged as bounded
 * functional inspiration in the manner of D-008 and D-016. No implementation or
 * coefficient set is taken from any product or published source.
 */
static constexpr std::size_t kGlassineModeCount = 6U;
static constexpr float kGlassineFrictionFloor = 0.02f;
static constexpr float kGlassineFrictionRange = 0.20f;
// At this 45 ms coefficient binary32 stops changing roughly 1.6e-5 from a
// typical target. Snap just beyond that quantization floor so movement reaches
// exact stable state rather than remaining permanently armed.
static constexpr float kGlassinePressureConvergenceEpsilon = 2.0e-5f;

struct GlassineParameters
{
    float aspect        = 1.41f;
    float rigidity      = 0.02f;
    float pressure      = 0.45f;
    float speed         = 0.35f;
    float contact_point = 0.28f;
    float damping_tilt  = 0.40f;
    float decay_seconds = 1.2f;
    float level         = 0.8f;
    float pan           = 0.0f;
};

struct PreparedGlassineMode
{
    float damped_cosine = 0.0f;
    float damped_sine   = 0.0f;
    float input_weight  = 0.0f;
    float output_weight = 0.0f;
};

struct PreparedGlassineVoice
{
    std::array<PreparedGlassineMode, kGlassineModeCount> modes = {};
    // Velocity remains available so a live absolute pressure target can be
    // derived without preparing the physical recurrence again.
    float note_velocity  = 0.0f;
    float bow_speed      = 0.0f;
    float attack_rate    = 0.0f;
    float release_rate   = 0.0f;
    float output_gain    = 0.0f;
    // Negative is the explicit invalid sentinel. This float occupies the same
    // four-byte terminal cell as the former bool plus padding.
    float friction_scale_target = -1.0f;
};

inline float GlassineFrictionScale(float pressure, float velocity)
{
    return kGlassineFrictionFloor
           + kGlassineFrictionRange * dsp::Clamp(pressure, 0.0f, 1.0f)
                 * dsp::Clamp(velocity, 0.0f, 1.0f);
}

inline bool IsValidPreparedGlassineVoice(
    const PreparedGlassineVoice& prepared)
{
    return std::isfinite(prepared.friction_scale_target)
           && prepared.friction_scale_target >= kGlassineFrictionFloor
           && prepared.friction_scale_target
                  <= kGlassineFrictionFloor + kGlassineFrictionRange
           && std::isfinite(prepared.note_velocity)
           && prepared.note_velocity >= 0.0f
           && prepared.note_velocity <= 1.0f;
}

inline PreparedGlassineVoice PrepareGlassineVoice(
    const GlassineParameters& input_parameters,
    float                     midi_note,
    float                     velocity,
    float                     sample_rate)
{
    PreparedGlassineVoice prepared;
    if(!(sample_rate > 1.0f))
        return prepared;

    midi_note = dsp::Clamp(midi_note, 0.0f, 127.0f);
    velocity  = dsp::Clamp(velocity, 0.0f, 1.0f);

    const float aspect   = dsp::Clamp(input_parameters.aspect, 0.65f, 1.85f);
    const float rigidity = dsp::Clamp(input_parameters.rigidity, 0.0f, 0.12f);
    const float tilt = dsp::Clamp(input_parameters.damping_tilt, 0.0f, 1.0f);
    const float decay_seconds
        = dsp::Clamp(input_parameters.decay_seconds, 0.05f, 6.0f);
    const float contact
        = dsp::Clamp(input_parameters.contact_point, 0.05f, 0.95f);

    static constexpr unsigned kModeIndices[kGlassineModeCount][2] = {
        {1U, 1U}, {2U, 1U}, {1U, 2U}, {2U, 2U}, {3U, 1U}, {1U, 3U},
    };

    const float fundamental = dsp::MidiNoteToHz(midi_note);
    const float base_q      = 1.0f / (aspect * aspect) + 1.0f;
    const float base_w      = std::sqrt(base_q + rigidity * base_q * base_q);
    constexpr float observation_x = 0.41f;
    constexpr float observation_y = 0.57f;
    const float contact_y
        = dsp::Clamp(0.79f - 0.55f * contact, 0.07f, 0.93f);

    float input_norm_squared  = 0.0f;
    float output_norm_squared = 0.0f;
    bool  any_mode            = false;

    for(std::size_t index = 0; index < kGlassineModeCount; ++index)
    {
        auto&       mode = prepared.modes[index];
        const float m    = static_cast<float>(kModeIndices[index][0]);
        const float n    = static_cast<float>(kModeIndices[index][1]);
        const float q    = (m / aspect) * (m / aspect) + n * n;
        const float w    = std::sqrt(q + rigidity * q * q);
        const float frequency = fundamental * (w / base_w);
        if(!(frequency > 0.0f && frequency <= 0.45f * sample_rate))
        {
            mode = {};
            continue;
        }

        const float ratio = frequency / fundamental;
        const float t60   = dsp::Clamp(
            decay_seconds
                / (1.0f + 1.75f * tilt * std::max(0.0f, ratio - 1.0f)),
            0.02f,
            6.0f);
        const float radius = std::exp(-dsp::kLnOneThousand / (t60 * sample_rate));
        const float theta  = dsp::kTwoPi * frequency / sample_rate;
        mode.damped_cosine = radius * std::cos(theta);
        mode.damped_sine   = radius * std::sin(theta);
        mode.input_weight
            = std::sin(dsp::kPi * m * contact) * std::sin(dsp::kPi * n * contact_y);
        mode.output_weight = std::sin(dsp::kPi * m * observation_x)
                             * std::sin(dsp::kPi * n * observation_y);
        input_norm_squared += mode.input_weight * mode.input_weight;
        output_norm_squared += mode.output_weight * mode.output_weight;
        any_mode = true;
    }

    if(!any_mode)
        return prepared;

    const float input_norm  = std::sqrt(std::max(input_norm_squared, 1.0e-24f));
    const float output_norm = std::sqrt(std::max(output_norm_squared, 1.0e-24f));
    for(auto& mode : prepared.modes)
    {
        mode.input_weight /= input_norm;
        mode.output_weight /= output_norm;
    }

    const float pressure = dsp::Clamp(input_parameters.pressure, 0.0f, 1.0f);
    // Friction drive. Velocity scales it because a faster bow delivers more
    // energy per unit time, and pressure sets how hard the characteristic
    // bites. Bounded well below the point where the loop gain would exceed
    // what the mode damping can absorb.
    prepared.note_velocity = velocity;
    prepared.friction_scale_target
        = GlassineFrictionScale(pressure, velocity);
    prepared.bow_speed      = 0.05f + 0.55f * dsp::Clamp(
                             input_parameters.speed, 0.0f, 1.0f);

    // The bow takes hold and lets go over tens of milliseconds rather than
    // instantly, which is the difference between a bowed onset and a struck
    // one.
    prepared.attack_rate  = 1.0f - std::exp(-1.0f / (0.045f * sample_rate));
    prepared.release_rate = 1.0f - std::exp(-1.0f / (0.090f * sample_rate));

    const float level = dsp::Clamp(input_parameters.level, 0.0f, 1.0f);
    // Calibrated from measurement, not guessed. A self-oscillating loop
    // reaches far higher amplitude than a struck impulse: at a first guess of
    // 1.6 this peaked at 2.17 by default and 4.87 at maximum pressure and
    // speed, against the rest of the catalog's 0.1 to 0.8. That is the same
    // class of defect that left Modaline 20 dB too quiet, caught here at
    // design time instead of by ear. 0.18 puts the default near 0.24 and the
    // worst corner near 0.55, below the 0.92 limiter threshold.
    // Recalibrated after listening. 0.18 was set from a single voice, which
    // cannot see this Structure's real problem: it sustains, so held voices
    // sum continuously instead of decaying out of each other's way. Four
    // voices hit the limiter 33 times and eight hit it 442, which a listener
    // heard as the engine running hot. 0.08 puts the eight-voice peak at 0.570
    // against Modaline's 0.573 with no limiter hits. RMS stays higher than a
    // struck Structure's, which is correct: a sustained note carries more
    // energy than a decaying one at the same peak.
    prepared.output_gain = level * 0.08f;

    return prepared;
}

struct GlassineFrame
{
    float left;
    float right;
};

class GlassineVoice
{
  public:
    void Init(float, const dsp::SineTable*) { Reset(); }

    void Reset()
    {
        for(auto& state : states_)
            state = {};
        prepared_ = {};
        bow_      = 0.0f;
        friction_scale_current_ = 0.0f;
    }

    void Start(const PreparedGlassineVoice& prepared,
               float initial_pressure_offset = 0.0f)
    {
        if(!IsValidPreparedGlassineVoice(prepared)
           || !std::isfinite(initial_pressure_offset))
            return;
        for(auto& state : states_)
            state = {};
        prepared_ = prepared;
        const float maximum
            = kGlassineFrictionFloor
              + kGlassineFrictionRange * prepared_.note_velocity;
        prepared_.friction_scale_target = dsp::Clamp(
            prepared_.friction_scale_target
                + kGlassineFrictionRange * prepared_.note_velocity
                      * dsp::Clamp(initial_pressure_offset, -1.0f, 1.0f),
            kGlassineFrictionFloor,
            maximum);
        friction_scale_current_ = prepared_.friction_scale_target;
        bow_      = 0.0f;
    }

    void SetPressure(float effective_pressure)
    {
        if(!IsActive() || !std::isfinite(effective_pressure))
            return;
        SetPreparedPressure(dsp::Clamp(effective_pressure, 0.0f, 1.0f));
    }

    /** Bounded Engine publication path; pressure and velocity are validated. */
    void SetPreparedPressure(float effective_pressure)
    {
        // The target doubles as the inactive sentinel, so writing one into a
        // stopped or naturally finished voice would mark it active again.
        if(!IsActive())
            return;
        prepared_.friction_scale_target
            = kGlassineFrictionFloor
              + kGlassineFrictionRange * effective_pressure
                    * prepared_.note_velocity;
        const bool  gated  = IsGated();
        float       current = std::fabs(friction_scale_current_);
        if(std::fabs(prepared_.friction_scale_target
                     - current)
           <= kGlassinePressureConvergenceEpsilon)
            current = prepared_.friction_scale_target;
        friction_scale_current_ = gated ? current : -current;
    }

    void Release()
    {
        // The scale is always at least 0.02 while active, so its sign is a
        // lossless gate bit and its magnitude remains the physical current.
        // This avoids growing the fixed Arm voice layout.
        if(IsGated())
            friction_scale_current_ = -friction_scale_current_;
    }

    void Stop()
    {
        for(auto& state : states_)
            state = {};
        bow_                    = 0.0f;
        friction_scale_current_ = 0.0f;
        prepared_.friction_scale_target = -1.0f;
    }

    GlassineFrame Process()
    {
        if(!IsActive())
            return {0.0f, 0.0f};

        const bool gated = IsGated();
        float friction_scale = std::fabs(friction_scale_current_);
        if(friction_scale != prepared_.friction_scale_target)
        {
            friction_scale += prepared_.attack_rate
                              * (prepared_.friction_scale_target
                                 - friction_scale);
            if(std::fabs(prepared_.friction_scale_target
                         - friction_scale)
               <= kGlassinePressureConvergenceEpsilon)
                friction_scale = prepared_.friction_scale_target;
            friction_scale_current_
                = gated ? friction_scale : -friction_scale;
        }

        const float target = gated ? 1.0f : 0.0f;
        bow_ += (gated ? prepared_.attack_rate : prepared_.release_rate)
                * (target - bow_);

        // Resonator velocity at the contact point, which is what the bow
        // actually rubs against.
        float velocity = 0.0f;
        for(std::size_t index = 0; index < kGlassineModeCount; ++index)
            velocity += prepared_.modes[index].input_weight
                        * states_[index].y;

        // Friction characteristic. The rational form has the falling region
        // that produces stick-slip without a transcendental, and it is bounded
        // by construction: |v/(1+v*v)| never exceeds 0.5.
        const float relative = prepared_.bow_speed * bow_ - velocity;
        const float friction
            = relative / (1.0f + relative * relative);
        const float drive = friction * friction_scale * bow_;

        float mono   = 0.0f;
        float energy = 0.0f;
        for(std::size_t index = 0; index < kGlassineModeCount; ++index)
        {
            const auto& mode  = prepared_.modes[index];
            auto&       state = states_[index];
            const float old_x = state.x;
            const float old_y = state.y;
            state.x = mode.damped_cosine * old_x - mode.damped_sine * old_y
                      + drive * mode.input_weight;
            state.y = mode.damped_sine * old_x + mode.damped_cosine * old_y;
            // A self-excited loop can grow without bound if the friction
            // supplies more energy than the damping removes. Clamping the
            // state keeps every sample finite regardless of parameter corner.
            state.x = dsp::Clamp(state.x, -8.0f, 8.0f);
            state.y = dsp::Clamp(state.y, -8.0f, 8.0f);
            mono += mode.output_weight * state.x;
            // Only a released voice consults its energy, to find its end.
            if(!gated)
                energy += state.x * state.x + state.y * state.y;
        }

        if(!gated && energy < 1.0e-12f)
            prepared_.friction_scale_target = -1.0f;

        const float signal = mono * prepared_.output_gain;
        return {signal, signal};
    }

    bool IsActive() const
    {
        // The prepared target's negative invalid sentinel becomes the runtime
        // inactive sentinel after natural termination or Stop().
        return prepared_.friction_scale_target >= kGlassineFrictionFloor;
    }
    bool IsGated() const
    {
        return IsActive() && friction_scale_current_ > 0.0f;
    }
    bool IsPressureMoving() const
    {
        return IsActive()
               && std::fabs(friction_scale_current_)
                      != prepared_.friction_scale_target;
    }
    float FrictionScale() const
    {
        return std::fabs(friction_scale_current_);
    }
    float FrictionTarget() const { return prepared_.friction_scale_target; }

  private:
    struct State
    {
        float x = 0.0f;
        float y = 0.0f;
    };

    std::array<State, kGlassineModeCount> states_ = {};
    PreparedGlassineVoice prepared_;
    float bow_                    = 0.0f;
    // Positive while gated, negative while released; magnitude is the current
    // friction scale. Active/inactive lives in the target sentinel above.
    float friction_scale_current_ = 0.0f;
};

static_assert(sizeof(PreparedGlassineVoice) == 120U,
              "prepared Glassine voice must retain its fixed layout");
static_assert(sizeof(GlassineVoice) == 176U,
              "Glassine moving pressure must preserve the physical voice");

} // namespace variasynth
