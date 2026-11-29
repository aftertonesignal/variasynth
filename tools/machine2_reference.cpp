#include "dsp/equal_power_pan.hpp"
#include "structures/modaline.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace
{

constexpr double      kPi         = 3.14159265358979323846;
constexpr double      kTwoPi      = 2.0 * kPi;
constexpr double      kSampleRate = 48000.0;
constexpr std::size_t kModeCount  = 8;
constexpr std::size_t kFftSize    = 65536;

struct Parameters
{
    double midi_note        = 48.0;
    double velocity         = 1.0;
    double aspect           = 1.25;
    double rigidity         = 0.035;
    double decay_seconds    = 2.0;
    double damping_tilt     = 0.55;
    double contact_position = 0.31;
    double contact_seconds  = 0.0025;
    double noise_mix        = 0.35;
    double level            = 0.8;
    double pan              = 0.0;
};

struct StereoFrame
{
    float left;
    float right;
};

struct ModeState
{
    double x             = 0.0;
    double y             = 0.0;
    double cosine        = 1.0;
    double sine          = 0.0;
    double radius        = 0.0;
    double input_weight  = 0.0;
    double output_weight = 0.0;
    double frequency_hz  = 0.0;
    bool   enabled       = false;
};

struct ReferenceMetrics
{
    uint64_t corner_cases               = 0;
    uint64_t rendered_samples           = 0;
    uint64_t enabled_modes_checked      = 0;
    uint64_t float_corner_cases         = 0;
    double   maximum_state_magnitude    = 0.0;
    double   maximum_absolute_output    = 0.0;
    double   maximum_energy_growth      = 0.0;
    double   maximum_spectral_error_bins = 0.0;
    double   maximum_float_rms_error    = 0.0;
    double   maximum_float_pole_error_bins = 0.0;
    double   maximum_float_radius_error = 0.0;
    double   maximum_float_state_magnitude = 0.0;
    double   maximum_float_absolute_output = 0.0;
    bool     coefficients_pass          = true;
    bool     finite_pass                = true;
    bool     bounds_pass                = true;
    bool     dissipation_pass           = true;
    bool     spectrum_pass              = true;
    bool     float_pass                 = true;

    bool Passed() const
    {
        return coefficients_pass && finite_pass && bounds_pass
               && dissipation_pass && spectrum_pass && float_pass;
    }
};

double Clamp(double value, double minimum, double maximum)
{
    return value < minimum ? minimum
                           : (value > maximum ? maximum : value);
}

double MidiNoteToHz(double note)
{
    return 440.0 * std::pow(2.0, (note - 69.0) / 12.0);
}

class ModalineReference
{
  public:
    void Strike(const Parameters& input_parameters)
    {
        parameters_ = input_parameters;
        parameters_.midi_note = Clamp(parameters_.midi_note, 0.0, 127.0);
        parameters_.velocity = Clamp(parameters_.velocity, 0.0, 1.0);
        parameters_.aspect = Clamp(parameters_.aspect, 0.65, 1.85);
        parameters_.rigidity = Clamp(parameters_.rigidity, 0.0, 0.12);
        parameters_.decay_seconds
            = Clamp(parameters_.decay_seconds, 0.08, 6.0);
        parameters_.damping_tilt
            = Clamp(parameters_.damping_tilt, 0.0, 1.0);
        parameters_.contact_position
            = Clamp(parameters_.contact_position, 0.05, 0.95);
        parameters_.contact_seconds
            = Clamp(parameters_.contact_seconds, 0.00025, 0.012);
        parameters_.noise_mix = Clamp(parameters_.noise_mix, 0.0, 1.0);
        parameters_.level     = Clamp(parameters_.level, 0.0, 1.0);
        parameters_.pan       = Clamp(parameters_.pan, -1.0, 1.0);

        static constexpr std::array<std::array<unsigned, 2>, kModeCount>
            kModeIndices = {{{1, 1},
                             {2, 1},
                             {1, 2},
                             {2, 2},
                             {3, 1},
                             {1, 3},
                             {3, 2},
                             {2, 3}}};

        const double fundamental_hz = MidiNoteToHz(parameters_.midi_note);
        const double aspect         = parameters_.aspect;
        const double base_q
            = 1.0 / (aspect * aspect) + 1.0;
        const double base_w = std::sqrt(
            base_q + parameters_.rigidity * base_q * base_q);
        const double contact_x = parameters_.contact_position;
        const double contact_y
            = Clamp(0.83 - 0.61 * contact_x, 0.07, 0.93);
        constexpr double observation_x = 0.37;
        constexpr double observation_y = 0.61;

        double input_norm_squared  = 0.0;
        double output_norm_squared = 0.0;
        for(std::size_t index = 0; index < kModeCount; ++index)
        {
            auto& mode = modes_[index];
            mode       = {};

            const double m = static_cast<double>(kModeIndices[index][0]);
            const double n = static_cast<double>(kModeIndices[index][1]);
            const double q = (m / aspect) * (m / aspect) + n * n;
            const double w
                = std::sqrt(q + parameters_.rigidity * q * q);
            mode.frequency_hz = fundamental_hz * (w / base_w);
            mode.enabled
                = mode.frequency_hz > 0.0
                  && mode.frequency_hz <= 0.45 * kSampleRate;
            if(!mode.enabled)
                continue;

            const double ratio = mode.frequency_hz / fundamental_hz;
            const double t60 = Clamp(
                parameters_.decay_seconds
                    / (1.0
                       + 1.75 * parameters_.damping_tilt
                             * std::max(0.0, ratio - 1.0)),
                0.02,
                6.0);
            mode.radius = std::exp(std::log(0.001) / (t60 * kSampleRate));
            const double theta = kTwoPi * mode.frequency_hz / kSampleRate;
            mode.cosine        = std::cos(theta);
            mode.sine          = std::sin(theta);
            mode.input_weight
                = std::sin(kPi * m * contact_x)
                  * std::sin(kPi * n * contact_y);
            mode.output_weight
                = std::sin(kPi * m * observation_x)
                  * std::sin(kPi * n * observation_y);
            input_norm_squared
                += mode.input_weight * mode.input_weight;
            output_norm_squared
                += mode.output_weight * mode.output_weight;
        }

        const double input_norm
            = std::sqrt(std::max(input_norm_squared, 1.0e-24));
        const double output_norm
            = std::sqrt(std::max(output_norm_squared, 1.0e-24));
        for(auto& mode : modes_)
        {
            mode.input_weight /= input_norm;
            mode.output_weight /= output_norm;
        }

        contact_samples_ = static_cast<uint32_t>(
            std::max(1.0,
                     std::floor(parameters_.contact_seconds * kSampleRate
                                + 0.5)));
        contact_index_ = 0;
        noise_state_   = 0x9e3779b9U
                       ^ (static_cast<uint32_t>(parameters_.midi_note * 257.0)
                          + static_cast<uint32_t>(parameters_.velocity
                                                  * 65535.0));
        if(noise_state_ == 0)
            noise_state_ = 1;

        excitation_scale_
            = 0.5 * parameters_.velocity
              / std::sqrt(static_cast<double>(contact_samples_));
        const double pan_angle = (parameters_.pan + 1.0) * (kPi * 0.25);
        pan_left_              = std::cos(pan_angle);
        pan_right_             = std::sin(pan_angle);
    }

    StereoFrame Process()
    {
        const double excitation = NextExcitation();
        double       mono       = 0.0;
        for(auto& mode : modes_)
        {
            const double old_x = mode.x;
            const double old_y = mode.y;
            mode.x = mode.radius
                         * (mode.cosine * old_x - mode.sine * old_y)
                     + excitation * mode.input_weight;
            mode.y = mode.radius
                     * (mode.sine * old_x + mode.cosine * old_y);
            mono += mode.output_weight * mode.x;
        }

        mono *= parameters_.level * 0.28;
        return {
            static_cast<float>(mono * pan_left_),
            static_cast<float>(mono * pan_right_),
        };
    }

    double Energy() const
    {
        double energy = 0.0;
        for(const auto& mode : modes_)
            energy += mode.x * mode.x + mode.y * mode.y;
        return energy;
    }

    double MaximumModeMagnitude() const
    {
        double maximum = 0.0;
        for(const auto& mode : modes_)
            maximum = std::max(
                maximum, std::sqrt(mode.x * mode.x + mode.y * mode.y));
        return maximum;
    }

    bool ExciterActive() const { return contact_index_ < contact_samples_; }
    const std::array<ModeState, kModeCount>& Modes() const { return modes_; }

  private:
    double NextNoise()
    {
        uint32_t value = noise_state_;
        value ^= value << 13U;
        value ^= value >> 17U;
        value ^= value << 5U;
        noise_state_ = value;
        return static_cast<double>(value >> 8U) * (1.0 / 8388607.5) - 1.0;
    }

    double NextExcitation()
    {
        if(!ExciterActive())
            return 0.0;

        const double t
            = (static_cast<double>(contact_index_) + 0.5)
              / static_cast<double>(contact_samples_);
        const double parabola = t * (1.0 - t);
        const double window   = 16.0 * parabola * parabola;
        ++contact_index_;
        const double source
            = (1.0 - parameters_.noise_mix)
              + parameters_.noise_mix * NextNoise();
        return excitation_scale_ * window * source;
    }

    Parameters                        parameters_;
    std::array<ModeState, kModeCount> modes_ = {};
    uint32_t                          contact_samples_ = 1;
    uint32_t                          contact_index_   = 1;
    uint32_t                          noise_state_     = 1;
    double                            excitation_scale_ = 0.0;
    double                            pan_left_         = 0.7071067811865476;
    double                            pan_right_        = 0.7071067811865476;
};

void Fft(std::vector<std::complex<double>>& values)
{
    const std::size_t size = values.size();
    for(std::size_t index = 1, reversed = 0; index < size; ++index)
    {
        std::size_t bit = size >> 1U;
        while(reversed & bit)
        {
            reversed ^= bit;
            bit >>= 1U;
        }
        reversed ^= bit;
        if(index < reversed)
            std::swap(values[index], values[reversed]);
    }

    for(std::size_t length = 2; length <= size; length <<= 1U)
    {
        const double angle = -kTwoPi / static_cast<double>(length);
        const std::complex<double> step(std::cos(angle), std::sin(angle));
        for(std::size_t start = 0; start < size; start += length)
        {
            std::complex<double> twiddle(1.0, 0.0);
            for(std::size_t offset = 0; offset < length / 2U; ++offset)
            {
                const auto even = values[start + offset];
                const auto odd
                    = values[start + offset + length / 2U] * twiddle;
                values[start + offset]               = even + odd;
                values[start + offset + length / 2U] = even - odd;
                twiddle *= step;
            }
        }
    }
}

void RunSpectralCheck(ReferenceMetrics& metrics)
{
    Parameters parameters;
    parameters.midi_note        = 43.0;
    parameters.velocity         = 1.0;
    parameters.aspect           = 1.37;
    parameters.rigidity         = 0.045;
    parameters.decay_seconds    = 6.0;
    parameters.damping_tilt     = 0.0;
    parameters.contact_position = 0.29;
    parameters.contact_seconds  = 0.00025;
    parameters.noise_mix        = 0.0;

    ModalineReference voice;
    voice.Strike(parameters);
    for(const auto& mode : voice.Modes())
    {
        if(!mode.enabled || mode.frequency_hz >= 12000.0)
            continue;

        std::vector<std::complex<double>> spectrum(kFftSize);
        double x = 1.0;
        double y = 0.0;
        for(std::size_t index = 0; index < kFftSize; ++index)
        {
            const double window
                = 0.5
                  - 0.5
                        * std::cos(kTwoPi * static_cast<double>(index)
                                   / static_cast<double>(kFftSize - 1U));
            spectrum[index] = std::complex<double>(x * window, 0.0);
            const double old_x = x;
            const double old_y = y;
            x = mode.radius
                * (mode.cosine * old_x - mode.sine * old_y);
            y = mode.radius
                * (mode.sine * old_x + mode.cosine * old_y);
        }
        Fft(spectrum);

        const double expected_bin
            = mode.frequency_hz * static_cast<double>(kFftSize)
              / kSampleRate;
        const std::size_t center
            = static_cast<std::size_t>(std::floor(expected_bin + 0.5));
        const std::size_t first = center > 3U ? center - 3U : 1U;
        const std::size_t last
            = std::min(center + 3U, kFftSize / 2U - 1U);
        std::size_t peak_bin = first;
        double      peak     = std::norm(spectrum[first]);
        for(std::size_t bin = first + 1U; bin <= last; ++bin)
        {
            const double magnitude = std::norm(spectrum[bin]);
            if(magnitude > peak)
            {
                peak     = magnitude;
                peak_bin = bin;
            }
        }

        const double error
            = std::fabs(static_cast<double>(peak_bin) - expected_bin);
        metrics.maximum_spectral_error_bins
            = std::max(metrics.maximum_spectral_error_bins, error);
        ++metrics.enabled_modes_checked;
        if(!std::isfinite(peak) || error > 1.0)
            metrics.spectrum_pass = false;
    }
}

void RunFloatAgreementCheck(ReferenceMetrics& metrics)
{
    std::array<Parameters, 4> fixtures;
    fixtures[0] = Parameters{};
    fixtures[1] = Parameters{};
    fixtures[1].midi_note        = 24.0;
    fixtures[1].aspect           = 0.65;
    fixtures[1].rigidity         = 0.12;
    fixtures[1].decay_seconds    = 6.0;
    fixtures[1].damping_tilt     = 0.0;
    fixtures[1].contact_position = 0.95;
    fixtures[1].contact_seconds  = 0.012;
    fixtures[1].noise_mix        = 1.0;
    fixtures[2] = Parameters{};
    fixtures[2].midi_note        = 72.0;
    fixtures[2].aspect           = 1.85;
    fixtures[2].rigidity         = 0.0;
    fixtures[2].decay_seconds    = 0.08;
    fixtures[2].damping_tilt     = 1.0;
    fixtures[2].contact_position = 0.05;
    fixtures[2].contact_seconds  = 0.00025;
    fixtures[2].noise_mix        = 0.0;
    fixtures[3] = Parameters{};
    fixtures[3].midi_note        = 55.0;
    fixtures[3].velocity         = 0.37;
    fixtures[3].aspect           = 1.08;
    fixtures[3].rigidity         = 0.105;
    fixtures[3].decay_seconds    = 5.5;
    fixtures[3].damping_tilt     = 0.08;
    fixtures[3].contact_position = 0.43;
    fixtures[3].contact_seconds  = 0.0004;
    fixtures[3].noise_mix        = 0.04;
    fixtures[3].pan              = 0.48;

    for(const Parameters& parameters : fixtures)
    {
        variasynth::ModalineParameters candidate_parameters;
        candidate_parameters.aspect
            = static_cast<float>(parameters.aspect);
        candidate_parameters.rigidity
            = static_cast<float>(parameters.rigidity);
        candidate_parameters.decay_seconds
            = static_cast<float>(parameters.decay_seconds);
        candidate_parameters.damping_tilt
            = static_cast<float>(parameters.damping_tilt);
        candidate_parameters.contact_position
            = static_cast<float>(parameters.contact_position);
        candidate_parameters.contact_seconds
            = static_cast<float>(parameters.contact_seconds);
        candidate_parameters.noise_mix
            = static_cast<float>(parameters.noise_mix);
        candidate_parameters.level = static_cast<float>(parameters.level);
        candidate_parameters.pan   = static_cast<float>(parameters.pan);
        const float candidate_note
            = static_cast<float>(parameters.midi_note);
        const float candidate_velocity
            = static_cast<float>(parameters.velocity);

        Parameters quantized_reference = parameters;
        quantized_reference.midi_note = candidate_note;
        quantized_reference.velocity  = candidate_velocity;
        quantized_reference.aspect    = candidate_parameters.aspect;
        quantized_reference.rigidity  = candidate_parameters.rigidity;
        quantized_reference.decay_seconds
            = candidate_parameters.decay_seconds;
        quantized_reference.damping_tilt
            = candidate_parameters.damping_tilt;
        quantized_reference.contact_position
            = candidate_parameters.contact_position;
        quantized_reference.contact_seconds
            = candidate_parameters.contact_seconds;
        quantized_reference.noise_mix = candidate_parameters.noise_mix;
        quantized_reference.level     = candidate_parameters.level;
        quantized_reference.pan       = candidate_parameters.pan;
        ModalineReference reference;
        reference.Strike(quantized_reference);

        const auto prepared = variasynth::PrepareModalineVoice(
            candidate_parameters,
            candidate_note,
            candidate_velocity,
            static_cast<float>(kSampleRate));
        for(const auto& mode : prepared.modes)
        {
            if(mode.frequency_hz <= 0.0f)
                continue;
            const double actual_radius
                = std::hypot(static_cast<double>(mode.damped_cosine),
                             static_cast<double>(mode.damped_sine));
            const double actual_frequency
                = std::atan2(static_cast<double>(mode.damped_sine),
                             static_cast<double>(mode.damped_cosine))
                  * kSampleRate / kTwoPi;
            const double pole_error_bins
                = std::fabs(actual_frequency - mode.frequency_hz)
                  * static_cast<double>(kFftSize) / kSampleRate;
            const double radius_error
                = std::fabs(actual_radius - mode.radius);
            metrics.maximum_float_pole_error_bins
                = std::max(metrics.maximum_float_pole_error_bins,
                           pole_error_bins);
            metrics.maximum_float_radius_error
                = std::max(metrics.maximum_float_radius_error, radius_error);
            if(!std::isfinite(actual_radius)
               || !std::isfinite(actual_frequency)
               || pole_error_bins > 1.0 || radius_error > 2.0e-7)
                metrics.float_pass = false;
        }
        variasynth::ModalineVoice candidate;
        candidate.Start(prepared);
        variasynth::dsp::EqualPowerPanConfiguration candidate_pan;
        if(!variasynth::dsp::TryPrepareEqualPowerPan(
               candidate_parameters.pan, &candidate_pan))
        {
            metrics.float_pass = false;
            continue;
        }

        double squared_error = 0.0;
        double squared_reference = 0.0;
        for(uint32_t sample = 0;
            sample < static_cast<uint32_t>(0.25 * kSampleRate);
            ++sample)
        {
            const StereoFrame reference_frame = reference.Process();
            const auto        candidate_mono  = candidate.Process();
            const StereoFrame candidate_frame = {
                candidate_mono.left * candidate_pan.left,
                candidate_mono.right * candidate_pan.right,
            };
            const double left_error
                = static_cast<double>(candidate_frame.left)
                  - static_cast<double>(reference_frame.left);
            const double right_error
                = static_cast<double>(candidate_frame.right)
                  - static_cast<double>(reference_frame.right);
            squared_error += left_error * left_error
                             + right_error * right_error;
            squared_reference
                += static_cast<double>(reference_frame.left)
                       * reference_frame.left
                   + static_cast<double>(reference_frame.right)
                         * reference_frame.right;
            if(!std::isfinite(candidate_frame.left)
               || !std::isfinite(candidate_frame.right)
               || !std::isfinite(candidate.MaximumModeMagnitude()))
                metrics.float_pass = false;
        }
        const double normalized_error
            = std::sqrt(squared_error
                        / std::max(squared_reference, 1.0e-30));
        metrics.maximum_float_rms_error
            = std::max(metrics.maximum_float_rms_error, normalized_error);
        if(!std::isfinite(normalized_error) || normalized_error > 2.0e-4)
            metrics.float_pass = false;
    }
}

ReferenceMetrics RunSelfTest()
{
    ReferenceMetrics metrics;
    constexpr std::array<double, 4> notes = {{24.0, 48.0, 72.0, 96.0}};
    constexpr std::array<double, 2> velocities = {{1.0 / 127.0, 1.0}};
    constexpr std::array<double, 3> aspects = {{0.65, 1.25, 1.85}};
    constexpr std::array<double, 2> rigidities = {{0.0, 0.12}};
    constexpr std::array<double, 2> decays = {{0.08, 6.0}};
    constexpr std::array<double, 2> damping_tilts = {{0.0, 1.0}};
    constexpr std::array<double, 2> positions = {{0.05, 0.95}};
    constexpr std::array<double, 2> contacts = {{0.00025, 0.012}};
    constexpr std::array<double, 2> noise_mixes = {{0.0, 1.0}};

    for(const double note : notes)
    for(const double velocity : velocities)
    for(const double aspect : aspects)
    for(const double rigidity : rigidities)
    for(const double decay : decays)
    for(const double damping_tilt : damping_tilts)
    for(const double position : positions)
    for(const double contact : contacts)
    for(const double noise_mix : noise_mixes)
    {
        Parameters parameters;
        parameters.midi_note        = note;
        parameters.velocity         = velocity;
        parameters.aspect           = aspect;
        parameters.rigidity         = rigidity;
        parameters.decay_seconds    = decay;
        parameters.damping_tilt     = damping_tilt;
        parameters.contact_position = position;
        parameters.contact_seconds  = contact;
        parameters.noise_mix        = noise_mix;
        parameters.level            = 1.0;
        parameters.pan              = 0.0;

        ModalineReference voice;
        voice.Strike(parameters);
        for(const auto& mode : voice.Modes())
        {
            if(!mode.enabled)
                continue;
            if(!std::isfinite(mode.frequency_hz)
               || !std::isfinite(mode.radius)
               || mode.frequency_hz <= 0.0
               || mode.frequency_hz > 0.45 * kSampleRate
               || mode.radius <= 0.0 || mode.radius >= 1.0)
                metrics.coefficients_pass = false;
        }

        variasynth::ModalineParameters float_parameters;
        float_parameters.aspect = static_cast<float>(parameters.aspect);
        float_parameters.rigidity = static_cast<float>(parameters.rigidity);
        float_parameters.decay_seconds
            = static_cast<float>(parameters.decay_seconds);
        float_parameters.damping_tilt
            = static_cast<float>(parameters.damping_tilt);
        float_parameters.contact_position
            = static_cast<float>(parameters.contact_position);
        float_parameters.contact_seconds
            = static_cast<float>(parameters.contact_seconds);
        float_parameters.noise_mix
            = static_cast<float>(parameters.noise_mix);
        float_parameters.level = static_cast<float>(parameters.level);
        float_parameters.pan   = static_cast<float>(parameters.pan);
        const auto float_prepared = variasynth::PrepareModalineVoice(
            float_parameters,
            static_cast<float>(parameters.midi_note),
            static_cast<float>(parameters.velocity),
            static_cast<float>(kSampleRate));
        for(const auto& mode : float_prepared.modes)
        {
            if(mode.frequency_hz == 0.0f)
                continue;
            if(!std::isfinite(mode.frequency_hz)
               || !std::isfinite(mode.radius)
               || !std::isfinite(mode.damped_cosine)
               || !std::isfinite(mode.damped_sine)
               || mode.frequency_hz <= 0.0f
               || mode.frequency_hz > 0.45f * kSampleRate
               || mode.radius <= 0.0f || mode.radius >= 1.0f)
                metrics.float_pass = false;
        }
        variasynth::ModalineVoice float_voice;
        float_voice.Start(float_prepared);
        variasynth::dsp::EqualPowerPanConfiguration float_pan;
        if(!variasynth::dsp::TryPrepareEqualPowerPan(
               float_parameters.pan, &float_pan))
            metrics.float_pass = false;

        const uint32_t render_count
            = static_cast<uint32_t>(contact * kSampleRate + 0.5) + 512U;
        for(uint32_t sample = 0; sample < render_count; ++sample)
        {
            const bool   forced        = voice.ExciterActive();
            const double energy_before = voice.Energy();
            const StereoFrame frame    = voice.Process();
            const auto float_mono      = float_voice.Process();
            const StereoFrame float_frame = {
                float_mono.left * float_pan.left,
                float_mono.right * float_pan.right,
            };
            const double energy_after  = voice.Energy();
            const double state         = voice.MaximumModeMagnitude();
            const double output = std::max(std::fabs(frame.left),
                                           std::fabs(frame.right));
            metrics.maximum_state_magnitude
                = std::max(metrics.maximum_state_magnitude, state);
            metrics.maximum_absolute_output
                = std::max(metrics.maximum_absolute_output, output);
            const double float_state = float_voice.MaximumModeMagnitude();
            const double float_output
                = std::max(std::fabs(float_frame.left),
                           std::fabs(float_frame.right));
            metrics.maximum_float_state_magnitude
                = std::max(metrics.maximum_float_state_magnitude,
                           float_state);
            metrics.maximum_float_absolute_output
                = std::max(metrics.maximum_float_absolute_output,
                           float_output);
            ++metrics.rendered_samples;

            if(!std::isfinite(energy_after) || !std::isfinite(state)
               || !std::isfinite(output))
                metrics.finite_pass = false;
            if(state > 16.0 || output > 4.0)
                metrics.bounds_pass = false;
            if(!std::isfinite(float_state) || !std::isfinite(float_output))
                metrics.float_pass = false;
            if(float_state > 16.0 || float_output > 4.0)
                metrics.bounds_pass = false;
            if(!forced)
            {
                const double tolerance
                    = std::max(1.0e-18, energy_before * 1.0e-10);
                const double growth = energy_after - energy_before;
                metrics.maximum_energy_growth
                    = std::max(metrics.maximum_energy_growth, growth);
                if(growth > tolerance)
                    metrics.dissipation_pass = false;
            }
        }
        ++metrics.corner_cases;
        ++metrics.float_corner_cases;
    }

    RunSpectralCheck(metrics);
    RunFloatAgreementCheck(metrics);
    return metrics;
}

uint32_t At(double seconds)
{
    return static_cast<uint32_t>(seconds * kSampleRate + 0.5);
}

std::vector<StereoFrame> RenderDemonstration()
{
    struct Event
    {
        uint32_t   frame;
        Parameters parameters;
    };

    std::vector<Event> events;
    const auto add = [&events](double time, Parameters parameters) {
        events.push_back({At(time), parameters});
    };

    Parameters body;
    body.midi_note        = 36.0;
    body.velocity         = 0.95;
    body.aspect           = 1.72;
    body.rigidity         = 0.012;
    body.decay_seconds    = 2.8;
    body.damping_tilt     = 0.82;
    body.contact_position = 0.18;
    body.contact_seconds  = 0.007;
    body.noise_mix        = 0.58;
    body.level            = 0.9;
    body.pan              = -0.45;
    add(0.15, body);

    Parameters ceramic = body;
    ceramic.midi_note        = 55.0;
    ceramic.aspect           = 0.82;
    ceramic.rigidity         = 0.03;
    ceramic.decay_seconds    = 1.35;
    ceramic.damping_tilt     = 0.42;
    ceramic.contact_position = 0.74;
    ceramic.contact_seconds  = 0.0014;
    ceramic.noise_mix        = 0.12;
    ceramic.pan              = 0.48;
    add(1.35, ceramic);
    ceramic.midi_note = 62.0;
    ceramic.velocity  = 0.78;
    add(1.78, ceramic);
    ceramic.midi_note = 67.0;
    ceramic.velocity  = 0.67;
    add(2.16, ceramic);

    Parameters metal = body;
    metal.aspect           = 1.08;
    metal.rigidity         = 0.105;
    metal.decay_seconds    = 5.5;
    metal.damping_tilt     = 0.08;
    metal.contact_position = 0.43;
    metal.contact_seconds  = 0.0004;
    metal.noise_mix        = 0.04;
    metal.level            = 0.62;
    const std::array<double, 4> chord = {{45.0, 52.0, 57.0, 64.0}};
    for(std::size_t index = 0; index < chord.size(); ++index)
    {
        metal.midi_note = chord[index];
        metal.velocity  = 0.88 - 0.09 * static_cast<double>(index);
        metal.pan       = -0.72 + 0.48 * static_cast<double>(index);
        add(3.05 + 0.035 * static_cast<double>(index), metal);
    }

    Parameters knock = body;
    knock.aspect           = 1.46;
    knock.rigidity         = 0.004;
    knock.decay_seconds    = 0.32;
    knock.damping_tilt     = 1.0;
    knock.contact_seconds  = 0.0032;
    knock.noise_mix        = 0.76;
    knock.level            = 0.95;
    for(std::size_t index = 0; index < 7U; ++index)
    {
        knock.midi_note = 41.0 + 3.0 * static_cast<double>(index % 3U);
        knock.velocity  = 0.55 + 0.06 * static_cast<double>(index);
        knock.contact_position
            = 0.11 + 0.12 * static_cast<double>(index);
        knock.pan = index % 2U == 0U ? -0.35 : 0.35;
        add(6.0 + 0.24 * static_cast<double>(index), knock);
    }

    std::sort(events.begin(), events.end(), [](const Event& a, const Event& b) {
        return a.frame < b.frame;
    });

    constexpr std::size_t kVoiceCount = 8;
    std::array<ModalineReference, kVoiceCount> voices;
    std::vector<StereoFrame> output(At(9.0), {0.0f, 0.0f});
    std::size_t event_index = 0;
    std::size_t next_voice  = 0;
    for(uint32_t frame = 0; frame < output.size(); ++frame)
    {
        while(event_index < events.size()
              && events[event_index].frame == frame)
        {
            voices[next_voice].Strike(events[event_index].parameters);
            next_voice = (next_voice + 1U) % kVoiceCount;
            ++event_index;
        }

        double left  = 0.0;
        double right = 0.0;
        for(auto& voice : voices)
        {
            const StereoFrame voice_frame = voice.Process();
            left += voice_frame.left;
            right += voice_frame.right;
        }
        output[frame] = {
            static_cast<float>(left * 0.72),
            static_cast<float>(right * 0.72),
        };
    }
    return output;
}

void WriteU16(std::ofstream& stream, uint16_t value)
{
    const uint8_t bytes[] = {
        static_cast<uint8_t>(value),
        static_cast<uint8_t>(value >> 8U),
    };
    stream.write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
}

void WriteU32(std::ofstream& stream, uint32_t value)
{
    const uint8_t bytes[] = {
        static_cast<uint8_t>(value),
        static_cast<uint8_t>(value >> 8U),
        static_cast<uint8_t>(value >> 16U),
        static_cast<uint8_t>(value >> 24U),
    };
    stream.write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
}

bool WriteFloatWav(const std::string& path,
                   const std::vector<StereoFrame>& frames)
{
    std::ofstream stream(path, std::ios::binary);
    if(!stream)
        return false;

    const uint32_t data_size
        = static_cast<uint32_t>(frames.size() * sizeof(StereoFrame));
    stream.write("RIFF", 4);
    WriteU32(stream, 36U + data_size);
    stream.write("WAVE", 4);
    stream.write("fmt ", 4);
    WriteU32(stream, 16U);
    WriteU16(stream, 3U);
    WriteU16(stream, 2U);
    WriteU32(stream, static_cast<uint32_t>(kSampleRate));
    WriteU32(stream,
             static_cast<uint32_t>(kSampleRate) * 2U * sizeof(float));
    WriteU16(stream, 2U * sizeof(float));
    WriteU16(stream, 32U);
    stream.write("data", 4);
    WriteU32(stream, data_size);
    stream.write(reinterpret_cast<const char*>(frames.data()), data_size);
    // Buffered bytes reach the file only on flush; a full disk must
    // not be reported as a written file.
    stream.flush();
    return static_cast<bool>(stream);
}

bool WriteMetrics(const std::string&     path,
                  const ReferenceMetrics& metrics,
                  double                  demo_peak,
                  bool                    deterministic)
{
    std::ofstream stream(path);
    if(!stream)
        return false;
    stream << std::setprecision(17)
           << "metric,value\n"
           << "passed," << (metrics.Passed() ? 1 : 0) << "\n"
           << "corner_cases," << metrics.corner_cases << "\n"
           << "float_corner_cases," << metrics.float_corner_cases << "\n"
           << "rendered_samples," << metrics.rendered_samples << "\n"
           << "enabled_modes_checked," << metrics.enabled_modes_checked
           << "\n"
           << "maximum_state_magnitude,"
           << metrics.maximum_state_magnitude << "\n"
           << "maximum_absolute_output,"
           << metrics.maximum_absolute_output << "\n"
           << "maximum_energy_growth," << metrics.maximum_energy_growth
           << "\n"
           << "maximum_spectral_error_bins,"
           << metrics.maximum_spectral_error_bins << "\n"
           << "maximum_float_rms_error,"
           << metrics.maximum_float_rms_error << "\n"
           << "maximum_float_pole_error_bins,"
           << metrics.maximum_float_pole_error_bins << "\n"
           << "maximum_float_radius_error,"
           << metrics.maximum_float_radius_error << "\n"
           << "maximum_float_state_magnitude,"
           << metrics.maximum_float_state_magnitude << "\n"
           << "maximum_float_absolute_output,"
           << metrics.maximum_float_absolute_output << "\n"
           << "demo_peak," << demo_peak << "\n"
           << "deterministic," << (deterministic ? 1 : 0) << "\n";
    // Buffered bytes reach the file only on flush; a full disk must
    // not be reported as a written file.
    stream.flush();
    return static_cast<bool>(stream);
}

void PrintMetrics(const ReferenceMetrics& metrics)
{
    std::cout << std::setprecision(12)
              << "Machine 2 modal-body reference\n"
              << "corner cases: " << metrics.corner_cases << '\n'
              << "float corner cases: " << metrics.float_corner_cases << '\n'
              << "rendered samples: " << metrics.rendered_samples << '\n'
              << "spectral modes: " << metrics.enabled_modes_checked << '\n'
              << "max state magnitude: "
              << metrics.maximum_state_magnitude << '\n'
              << "max absolute output: "
              << metrics.maximum_absolute_output << '\n'
              << "max post-contact energy growth: "
              << metrics.maximum_energy_growth << '\n'
              << "max spectral error: "
              << metrics.maximum_spectral_error_bins << " bins\n"
              << "max normalized float RMS error: "
              << metrics.maximum_float_rms_error << '\n'
              << "max float pole error: "
              << metrics.maximum_float_pole_error_bins << " bins\n"
              << "max float radius error: "
              << metrics.maximum_float_radius_error << '\n'
              << "max float state magnitude: "
              << metrics.maximum_float_state_magnitude << '\n'
              << "max float absolute output: "
              << metrics.maximum_float_absolute_output << '\n'
              << "result: " << (metrics.Passed() ? "PASS" : "FAIL")
              << '\n';
}

} // namespace

int main(int argc, char** argv)
{
    if(argc == 2 && std::strcmp(argv[1], "--self-test") == 0)
    {
        const ReferenceMetrics metrics = RunSelfTest();
        PrintMetrics(metrics);
        return metrics.Passed() ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    if(argc != 3)
    {
        std::cerr << "usage: machine2_reference OUTPUT.wav METRICS.csv\n"
                  << "       machine2_reference --self-test\n";
        return EXIT_FAILURE;
    }

    const ReferenceMetrics metrics = RunSelfTest();
    PrintMetrics(metrics);
    if(!metrics.Passed())
        return EXIT_FAILURE;

    const std::vector<StereoFrame> first  = RenderDemonstration();
    const std::vector<StereoFrame> second = RenderDemonstration();
    const bool deterministic
        = first.size() == second.size()
          && std::memcmp(first.data(),
                         second.data(),
                         first.size() * sizeof(StereoFrame))
                 == 0;
    double demo_peak = 0.0;
    for(const auto& frame : first)
    {
        demo_peak = std::max(demo_peak,
                             static_cast<double>(
                                 std::max(std::fabs(frame.left),
                                          std::fabs(frame.right))));
    }

    if(!deterministic || !std::isfinite(demo_peak) || demo_peak > 4.0
       || !WriteFloatWav(argv[1], first)
       || !WriteMetrics(argv[2], metrics, demo_peak, deterministic))
    {
        std::cerr << "could not produce deterministic reference artifacts\n";
        return EXIT_FAILURE;
    }

    std::cout << "wrote " << argv[1] << "\n"
              << "wrote " << argv[2] << "\n"
              << "demo peak: " << demo_peak << '\n';
    return EXIT_SUCCESS;
}
