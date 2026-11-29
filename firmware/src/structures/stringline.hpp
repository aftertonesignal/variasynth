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
 * Plucked and struck string on a delay-line resonator.
 *
 * Modaline resonates through a bank of independent modes; this resonates
 * through a closed delay loop, which gives the catalog a genuinely different
 * resonator topology rather than another variation on the same one.
 *
 * One trip round the loop is one period of the note. The loop holds three
 * things besides the delay line, and each carries one control:
 *
 * - **Decay** is a scalar gain: the loss every partial shares.
 * - **Damping** is a one-pole low-pass whose corner is re-derived for every
 *   note so that a partial's extra decay rate is `loss * f^2` in absolute
 *   frequency. A partial at 2 kHz therefore dies at the same rate whichever
 *   note it belongs to. A fixed filter per trip does not do that: a high note
 *   makes far more trips per second, so its fundamental was filtered away in
 *   milliseconds while a low note stayed bright.
 * - **Inharmonicity** is bending stiffness. A stiff string carries high
 *   frequencies faster than low ones, so partial `n` sits at
 *   `n * f0 * sqrt(1 + B * n^2)` rather than at `n * f0`; here the series is
 *   normalised so that the first partial stays on the note. A cascade of equal
 *   first-order all-passes reproduces that by delaying low frequencies more
 *   than high ones. The same cascade is the loop's fractional delay, so the
 *   fundamental stays on the note at every setting and no interpolator sits
 *   in the loop adding a pitch-dependent loss of its own.
 *
 * The excitation is a short burst shaped by a contact window, filtered by a
 * one-pole whose cutoff follows a plectrum-hardness control, and injected into
 * the loop. A pickup tap sums the loop at a second point so comb position
 * colours the timbre without changing the pitch.
 *
 * A period longer than the line cannot be held at 48 kHz. Notes below about
 * 47 Hz run the loop at half rate, where the same line holds twice the time,
 * and the output is interpolated back. That octave is band-limited to 12 kHz.
 *
 * The delay loop, the all-pass treatment of stiffness, and frequency-dependent
 * string loss are documented techniques with a long literature, recorded in
 * docs/provenance.md. This is an independent derivation and acknowledges
 * plucked-string synthesis of the Karplus-Strong lineage as a bounded
 * functional inspiration, in the manner of D-008 and D-016. No implementation,
 * coefficient set, or presentation is taken from any product or published
 * implementation.
 */
static constexpr std::size_t kStringlineMaxDelay = 1024U;
using StringlineDelayLine
    = std::array<float, kStringlineMaxDelay>;

static_assert(sizeof(StringlineDelayLine) == 4096U,
              "Stringline delay storage must remain exactly 4 KiB");
static_assert((kStringlineMaxDelay & (kStringlineMaxDelay - 1U)) == 0U,
              "Stringline ring indexing masks a power-of-two length");

/** Equal first-order all-pass sections that carry stiffness and tuning. */
static constexpr std::size_t kStringlineDispersionStages = 4U;

/**
 * Stiffness coefficient B at full Inharmonicity.
 *
 * At 0.01 the stiff-string law puts the second partial 25 cents sharp of the
 * octave and the third 66 cents sharp of the twelfth: a struck bar more than
 * a wire. Four sections deliver 23 and 57. They stay within a quarter of the
 * law through the fifth partial at this setting and through the eighth at a
 * tenth of it; above that the stretch levels off instead of growing without
 * bound.
 */
static constexpr float kStringlineMaxStiffness = 0.01f;

/**
 * Frequency-dependent loss at zero Damping, in 1/s per Hz^2. Damping raises it
 * exponentially to one thousand times this at full scale.
 *
 * The floor leaves a 5 kHz partial about 0.9 s of its own before the scalar
 * loss; the ceiling asks the C at 523 Hz to fall 60 dB in 84 ms. One pole
 * follows the square law while the loss per trip is small. At the ceiling it
 * gives that frequency 97 ms as a fundamental and 168 ms as the eighth
 * partial of the C three octaves down.
 */
static constexpr float kStringlineLossFloor = 3.0e-7f;

/** Bounds the scalar loss so the loop gain is below one at every note. */
static constexpr float kStringlineMaxLoopGain = 0.99995f;

/**
 * Catalog level calibration at eight voices (D-035).
 *
 * Uncalibrated, this Structure sat 6.6 dB under Modaline at eight voices and
 * a listener heard it as quiet; 1.8 is the value that listener accepted, and
 * tripling instead clipped. The loop redesign left the excitation and the
 * pickup alone, so the peak is where it was: the product held-eight fixture
 * moved by less than 0.3 dB with no limiter engagement. The measurement is in
 * docs/experiments/2026-11-29-stringline-loop-redesign.md. It has not been
 * heard since, and D-035 does not call a level settled until it has.
 */
static constexpr float kStringlineOutputCalibration = 1.8f;

struct StringlineParameters
{
    float decay_seconds   = 2.0f;
    float damping         = 0.35f;
    float hardness        = 0.55f;
    float pickup_position = 0.22f;
    float noise_mix       = 0.85f;
    float inharmonicity   = 0.0f;
    float level           = 0.8f;
    float pan             = 0.0f;
};

struct PreparedStringlineVoice
{
    float    loop_gain            = 0.0f;
    // Input weight of the damping one-pole; its pole is one minus this.
    float    damping_coefficient  = 0.0f;
    float    excite_coefficient   = 0.0f;
    // Coefficient shared by every dispersion section. Negative delays low
    // frequencies more than high ones, which is what stiffness does.
    float    dispersion           = 0.0f;
    float    excitation_scale     = 0.0f;
    float    output_gain          = 0.0f;
    float    noise_mix            = 0.0f;
    uint32_t noise_seed           = 1U;
    // Counted in loop samples, which are two output samples at half rate.
    uint16_t delay_samples        = 1U;
    uint16_t pickup_samples       = 1U;
    uint16_t excite_samples       = 1U;
    bool     half_rate            = false;
    bool     valid                = false;
};

static_assert(sizeof(PreparedStringlineVoice) == 40U,
              "prepared Stringline start must remain 40 bytes");

inline PreparedStringlineVoice PrepareStringlineVoice(
    const StringlineParameters& input_parameters,
    float                       midi_note,
    float                       velocity,
    float                       sample_rate)
{
    PreparedStringlineVoice prepared;
    // Validated Programs are finite. Anything else is refused here, before it
    // can reach an integer conversion or a recursive loop it would never
    // leave.
    if(!(sample_rate > 1.0f)
       || !std::isfinite(midi_note)
       || !std::isfinite(velocity)
       || !std::isfinite(input_parameters.decay_seconds)
       || !std::isfinite(input_parameters.damping)
       || !std::isfinite(input_parameters.hardness)
       || !std::isfinite(input_parameters.pickup_position)
       || !std::isfinite(input_parameters.noise_mix)
       || !std::isfinite(input_parameters.inharmonicity)
       || !std::isfinite(input_parameters.level))
        return prepared;

    midi_note = dsp::Clamp(midi_note, 0.0f, 127.0f);
    velocity  = dsp::Clamp(velocity, 0.0f, 1.0f);

    const float frequency = dsp::MidiNoteToHz(midi_note);
    float       loop_rate = sample_rate;
    float       period    = sample_rate / frequency;
    // The line holds at most this many samples of the period; the loop
    // filters hold the rest. A longer period halves the loop's rate.
    const float longest   = static_cast<float>(kStringlineMaxDelay - 2U);
    const bool  half_rate = period - 1.0f >= longest;
    if(half_rate)
    {
        loop_rate *= 0.5f;
        period *= 0.5f;
    }
    // Below four samples the loop cannot hold a wave at all, and above the
    // line it would read into itself. The playable range is judged on the
    // period alone so that it does not move with the loop-filter controls.
    if(!(period - 1.0f >= 3.0f) || period - 1.0f >= longest)
        return prepared;

    // Damping. A one-pole with pole p has squared magnitude
    //   1 / (1 + 4 D sin^2(w / 2)),  D = p / (1 - p)^2,
    // so at frequencies well under its corner it costs D w^2 / 2 nepers per
    // trip. One trip lasts one period, so a decay rate of loss * f^2 per
    // second needs D = loss * loop_rate * period / (2 pi^2). Solving the
    // quadratic for p in the form that does not cancel at small D:
    const float damping = dsp::Clamp(input_parameters.damping, 0.0f, 1.0f);
    const float loss
        = kStringlineLossFloor * std::exp(damping * dsp::kLnOneThousand);
    const float shape = loss * loop_rate * period
                        * (1.0f / (2.0f * dsp::kPi * dsp::kPi));
    const float pole  = 2.0f * shape
                       / (2.0f * shape + 1.0f
                          + std::sqrt(4.0f * shape + 1.0f));
    prepared.damping_coefficient = 1.0f - pole;

    // The loop sounds at the pitch whose period equals the delay line plus
    // the phase delay of every filter in it at that pitch.
    const float omega      = dsp::kTwoPi / period;
    const float sine       = std::sin(omega);
    const float cosine     = std::cos(omega);
    const float loss_delay = std::atan2(pole * sine, 1.0f - pole * cosine)
                             / omega;

    // Stiffness. A section (a + z^-1) / (1 + a z^-1) with k = (1 - a) / (1 + a)
    // has phase lag 2 atan(k tan(w / 2)) = k w - (k^3 - k) w^3 / 12 + ...
    // A stiff string's loop needs total lag P w - B P^3 w^3 / (8 pi^2): the
    // first term is the period and the second is what makes partial n sharp
    // by sqrt(1 + B n^2). Matching the cubic term across the sections gives
    //   k^3 - k = 12 B P^3 / (8 pi^2 stages),
    // which has one root at or above one. Newton's method from above that
    // root converges monotonically, so a fixed number of steps is enough.
    const float amount
        = dsp::Clamp(input_parameters.inharmonicity, 0.0f, 1.0f);
    const float stiffness = kStringlineMaxStiffness * amount * amount * amount;
    const float cubic
        = stiffness * period * period * period
          * (12.0f
             / (8.0f * dsp::kPi * dsp::kPi
                * static_cast<float>(kStringlineDispersionStages)));
    float stretch = 1.0f + std::cbrt(cubic);
    for(uint32_t step = 0U; step < 6U; ++step)
        stretch -= (stretch * (stretch * stretch - 1.0f) - cubic)
                   / (3.0f * stretch * stretch - 1.0f);

    // Tuning. The sections' delay at the fundamental comes off the line,
    // which is then rounded to whole samples; the remainder goes back into
    // the sections by nudging k. That nudge is at most an eighth of a sample
    // per section, so it moves the fundamental onto the note without
    // disturbing the stretch.
    const float half_tangent = sine / (1.0f + cosine);
    const float stages = static_cast<float>(kStringlineDispersionStages);
    const float stage_delay
        = 2.0f * std::atan(stretch * half_tangent) / omega;
    // Rounded through an integer: the value is bounded by the period, and
    // anything that would round below one is clamped to one regardless.
    const float whole = dsp::Clamp(
        static_cast<float>(static_cast<int32_t>(
            period - loss_delay - stages * stage_delay + 0.5f)),
        1.0f,
        longest);
    // A section cannot supply less than a fraction of a sample, and its
    // delay must stay well inside the first quarter period, where the cosine
    // below is at least 0.72. Only the top few notes under full Damping reach
    // either bound. The tangent is taken as a quotient because sine and
    // cosine are already in the image and a tangent routine is not.
    const float tuned_delay = dsp::Clamp(
        (period - loss_delay - whole) / stages, 0.25f, 0.24f * period);
    const float tuned_angle = 0.5f * omega * tuned_delay;
    const float tuned
        = std::sin(tuned_angle) / (std::cos(tuned_angle) * half_tangent);
    prepared.dispersion    = (1.0f - tuned) / (1.0f + tuned);
    prepared.delay_samples = static_cast<uint16_t>(whole);

    const float decay_seconds
        = dsp::Clamp(input_parameters.decay_seconds, 0.05f, 8.0f);
    // Per-round-trip loss chosen so the loss every partial shares reaches
    // -60 dB in decay_seconds. Damping adds to it; it never subtracts.
    const float round_trips = decay_seconds * frequency;
    prepared.loop_gain
        = dsp::Clamp(std::pow(0.001f, 1.0f / std::max(round_trips, 1.0f)),
                     0.0f,
                     kStringlineMaxLoopGain);

    // Velocity already scales the pluck's amplitude. Give it a separate,
    // deterministic physical gesture by moving the existing plectrum law from
    // soft/long toward the Program's full hardness. This replaces the former
    // accidental timbre change caused by selecting a different noise burst at
    // every velocity.
    const float programmed_hardness
        = dsp::Clamp(input_parameters.hardness, 0.0f, 1.0f);
    const float hardness
        = programmed_hardness * (0.35f + 0.65f * velocity);
    const float contact = 0.05f + 0.90f * hardness;
    // The contact filter's corner is a property of the plectrum, not of the
    // loop's rate: two half-rate steps of the full-rate pole are one step of
    // its square.
    prepared.excite_coefficient
        = half_rate ? contact * (2.0f - contact) : contact;
    prepared.excite_samples = static_cast<uint16_t>(
        dsp::Clamp(period * (0.5f - 0.4f * hardness), 1.0f, 512.0f));

    const float pickup
        = dsp::Clamp(input_parameters.pickup_position, 0.02f, 0.5f);
    prepared.pickup_samples = static_cast<uint16_t>(
        dsp::Clamp(period * pickup, 1.0f, whole));

    prepared.noise_mix = dsp::Clamp(input_parameters.noise_mix, 0.0f, 1.0f);
    prepared.excitation_scale = 0.55f * velocity;

    const float level = dsp::Clamp(input_parameters.level, 0.0f, 1.0f);
    prepared.output_gain = level * kStringlineOutputCalibration;

    // Pitch owns the repeatable stochastic identity; velocity owns amplitude
    // and plectrum hardness. Repeated strikes at one pitch therefore compare
    // coherently instead of drawing a new burst that can reverse their energy.
    prepared.noise_seed
        = 0x9e3779b9U ^ static_cast<uint32_t>(midi_note * 401.0f);
    if(prepared.noise_seed == 0U)
        prepared.noise_seed = 1U;

    prepared.half_rate = half_rate;
    // An all-pass section is stable only with its coefficient inside the unit
    // interval. The clamps above keep it there; this refuses to start a loop
    // on the strength of that argument alone.
    prepared.valid = std::isfinite(prepared.dispersion)
                     && std::fabs(prepared.dispersion) < 1.0f
                     && prepared.damping_coefficient > 0.0f
                     && prepared.damping_coefficient <= 1.0f;
    return prepared;
}

struct StringlineFrame
{
    float left;
    float right;
};

class StringlineVoice
{
  public:
    StringlineVoice() = default;
    StringlineVoice(const StringlineVoice&) = delete;
    StringlineVoice& operator=(const StringlineVoice&) = delete;

    void Init(float,
              const dsp::SineTable*,
              StringlineDelayLine& delay_line)
    {
        line_ = &delay_line;
        Reset();
    }

    void Reset()
    {
        if(line_ != nullptr)
            line_->fill(0.0f);
        prepared_ = {};
        ClearLoopState();
        noise_state_ = 1U;
        energy_      = 0.0f;
        active_      = false;
    }

    void Start(const PreparedStringlineVoice& prepared)
    {
        if(!prepared.valid || line_ == nullptr)
            return;
        // The write index restarts at zero, so until the loop has written a
        // cell the only cells it can read are the delay_samples behind zero:
        // the top of the ring. Whatever a previous note left below them is
        // overwritten before it is read.
        const std::size_t reach = std::min<std::size_t>(
            prepared.delay_samples, kStringlineMaxDelay);
        std::fill(line_->end() - static_cast<std::ptrdiff_t>(reach),
                  line_->end(),
                  0.0f);
        prepared_ = prepared;
        ClearLoopState();
        noise_state_ = prepared.noise_seed;
        energy_      = 1.0f;
        active_      = true;
    }

    /** A struck string has no gate; it rings out. Release is a no-op, which
     *  is the same contract Modaline carries. */
    void Release() {}

    void Stop()
    {
        // Start() clears every cell the next note can read before writing.
        // Leaving inactive samples resident here is safe because Process()
        // returns before reading them, and avoids a redundant clear when a
        // pending Stringline replacement commits from the render path.
        energy_ = 0.0f;
        active_ = false;
    }

    StringlineFrame Process()
    {
        if(!active_)
            return {0.0f, 0.0f};

        if(!prepared_.half_rate)
        {
            const float signal = Step(0.0004f);
            return {signal, signal};
        }

        // Half-rate loop: one loop sample per two output samples. Every
        // second output sample is a loop sample; the one between is the
        // four-point cubic through its two neighbours on each side, weights
        // (-1, 9, 9, -1) / 16. That midpoint needs the loop sample after it,
        // so the output runs one and a half loop samples behind the loop.
        // A two-point average would do the same job with a third of the
        // image rejection and three times the droop at 6 kHz.
        if(held_pending_)
        {
            held_pending_ = false;
            return {history_[1], history_[1]};
        }
        const float fresh  = Step(0.0008f);
        const float signal = (9.0f * (history_[0] + history_[1])
                              - (fresh + history_[2]))
                             * (1.0f / 16.0f);
        history_[2]   = history_[1];
        history_[1]   = history_[0];
        history_[0]   = fresh;
        held_pending_ = true;
        return {signal, signal};
    }

    bool IsActive() const { return active_; }

  private:
    void ClearLoopState()
    {
        write_index_   = 0U;
        excite_index_  = 0U;
        damping_state_ = 0.0f;
        excite_state_  = 0.0f;
        for(float& state : dispersion_state_)
            state = 0.0f;
        for(float& sample : history_)
            sample = 0.0f;
        held_pending_ = false;
    }

    /** Advances the loop one sample and returns the scaled pickup signal. */
    float Step(float energy_coefficient)
    {
        const uint32_t mask  = kStringlineMaxDelay - 1U;
        const uint32_t write = write_index_;
        const uint32_t read
            = (write + kStringlineMaxDelay - prepared_.delay_samples) & mask;

        // Loop losses: one-pole damping, then scalar gain.
        damping_state_ += prepared_.damping_coefficient
                          * ((*line_)[read] - damping_state_);
        float loop = damping_state_ * prepared_.loop_gain;

        // Stiffness and fine tuning: equal all-pass sections, each one
        // multiply-add pair and one state. Their gain is exactly one at
        // every frequency, so they cannot raise the loop gain.
        const float coefficient = prepared_.dispersion;
        for(float& state : dispersion_state_)
        {
            const float shaped = coefficient * loop + state;
            state              = loop - coefficient * shaped;
            loop               = shaped;
        }

        (*line_)[write] = loop + NextExcitation();
        const uint32_t pickup
            = (write + kStringlineMaxDelay - prepared_.pickup_samples) & mask;
        // Comb tap. Two points of the loop are summed, not differenced: a
        // difference has a zero at DC and is therefore a high-pass, which made
        // this Structure thin, treble-forward, and quiet against the rest of
        // the catalog. A sum puts the comb's peak at DC instead of its null,
        // so position colours timbre without removing the low end.
        const float output = ((*line_)[write] + (*line_)[pickup]) * 0.5f;

        write_index_ = static_cast<uint16_t>((write + 1U) & mask);

        energy_ += energy_coefficient * (std::fabs(output) - energy_);
        if(excite_index_ >= prepared_.excite_samples && energy_ < 2.0e-5f)
            active_ = false;

        return output * prepared_.output_gain;
    }

    float NextNoise()
    {
        uint32_t value = noise_state_;
        value ^= value << 13U;
        value ^= value >> 17U;
        value ^= value << 5U;
        noise_state_ = value;
        return static_cast<float>(value >> 8U) * (1.0f / 8388607.5f) - 1.0f;
    }

    float NextExcitation()
    {
        if(excite_index_ >= prepared_.excite_samples)
            return 0.0f;

        const float position
            = (static_cast<float>(excite_index_) + 0.5f)
              / static_cast<float>(prepared_.excite_samples);
        const float parabola = position * (1.0f - position);
        const float window   = 16.0f * parabola * parabola;
        ++excite_index_;

        const float source
            = (1.0f - prepared_.noise_mix) + prepared_.noise_mix * NextNoise();
        // A one-pole on the burst: a soft plectrum injects less high-frequency
        // energy than a hard one, which is the audible difference between
        // them far more than the burst's length is.
        excite_state_ += prepared_.excite_coefficient
                         * (source * window - excite_state_);
        return excite_state_ * prepared_.excitation_scale;
    }

    StringlineDelayLine* line_ = nullptr;
    PreparedStringlineVoice prepared_;
    float    dispersion_state_[kStringlineDispersionStages] = {};
    float    damping_state_    = 0.0f;
    float    excite_state_     = 0.0f;
    float    energy_           = 0.0f;
    // The three most recent loop samples, newest first, for half-rate
    // interpolation.
    float    history_[3]       = {};
    uint32_t noise_state_      = 1U;
    uint16_t write_index_      = 0U;
    uint16_t excite_index_     = 0U;
    bool     held_pending_     = false;
    bool     active_           = false;
};

} // namespace variasynth
