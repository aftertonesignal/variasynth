// Host reference for the Stringline loop.
//
// Three things are compared, and they are kept apart on purpose:
//
//   specification  what the controls promise: partial n at
//                  n f0 sqrt((1 + B n^2) / (1 + B)), decaying at
//                  ln(1000) / Decay + loss f^2 per second;
//   network        what a delay line, a one-pole, a scalar gain, and four
//                  equal all-pass sections can deliver, designed here in
//                  double precision by root finding and then analysed from
//                  its loop phase, group delay, and magnitude; and
//   measurement    what the production voice renders, estimated from its
//                  audio alone.
//
// Specification against network shows how far the bounded topology is from
// the ideal string. Network against measurement shows whether the firmware
// builds that topology correctly. The network design below shares no code
// with firmware/src/structures/stringline.hpp and uses bisection where the
// firmware uses closed forms.
//
//   stringline_reference              full report
//   stringline_reference --self-test  gates only; nonzero exit on failure

#include "structures/stringline.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace
{

constexpr double kPi         = 3.14159265358979323846;
constexpr double kTwoPi      = 2.0 * kPi;
constexpr double kSampleRate = 48000.0;
constexpr double kLn1000     = 6.907755278982137;
constexpr int    kStages     = 4;
constexpr double kMaxLine    = 1022.0;

int g_failures = 0;

void Gate(bool passed, const char* message)
{
    if(passed)
        return;
    ++g_failures;
    std::printf("FAIL: %s\n", message);
}

double NoteHz(double note)
{
    return 440.0 * std::pow(2.0, (note - 69.0) / 12.0);
}

double Cents(double ratio)
{
    return 1200.0 * std::log2(ratio);
}

// --------------------------------------------------------------------------
// Specification
// --------------------------------------------------------------------------

struct Controls
{
    double note          = 60.0;
    double decay_seconds = 8.0;
    double damping       = 0.0;
    double inharmonicity = 0.0;
};

double SpecStiffness(const Controls& controls)
{
    return 0.01 * controls.inharmonicity * controls.inharmonicity
           * controls.inharmonicity;
}

double SpecLoss(const Controls& controls)
{
    return 3.0e-7 * std::pow(1000.0, controls.damping);
}

double SpecPartialHz(const Controls& controls, int partial)
{
    const double stiffness = SpecStiffness(controls);
    const double n         = static_cast<double>(partial);
    return n * NoteHz(controls.note)
           * std::sqrt((1.0 + stiffness * n * n) / (1.0 + stiffness));
}

double SpecDecayRate(const Controls& controls, double hz)
{
    return kLn1000 / controls.decay_seconds + SpecLoss(controls) * hz * hz;
}

// --------------------------------------------------------------------------
// Network: an independent double-precision design and its analysis
// --------------------------------------------------------------------------

template <typename Function>
double Bisect(Function function, double low, double high)
{
    // function(low) <= 0 <= function(high), monotone between them.
    for(int step = 0; step < 200; ++step)
    {
        const double middle = 0.5 * (low + high);
        if(function(middle) < 0.0)
            low = middle;
        else
            high = middle;
    }
    return 0.5 * (low + high);
}

struct Network
{
    bool   valid     = false;
    bool   half_rate = false;
    double loop_rate = kSampleRate;
    double period    = 0.0;
    double pole      = 0.0;
    double gain      = 0.0;
    double stretch   = 1.0; // DC delay of one all-pass section, in samples
    int    delay     = 1;

    double LossPhase(double omega) const
    {
        return std::atan2(pole * std::sin(omega),
                          1.0 - pole * std::cos(omega));
    }
    static double SectionPhase(double dc_delay, double omega)
    {
        return 2.0 * std::atan(dc_delay * std::tan(0.5 * omega));
    }
    double Phase(double omega) const
    {
        return static_cast<double>(delay) * omega + LossPhase(omega)
               + kStages * SectionPhase(stretch, omega);
    }
    double GroupDelay(double omega) const
    {
        const double step = 1.0e-6;
        return (Phase(omega + step) - Phase(omega - step)) / (2.0 * step);
    }
    double Magnitude(double omega) const
    {
        const double shape = pole / ((1.0 - pole) * (1.0 - pole));
        const double half  = std::sin(0.5 * omega);
        return gain / std::sqrt(1.0 + 4.0 * shape * half * half);
    }
    /** Radians per loop sample at which the loop closes on `partial` turns. */
    double PartialOmega(int partial) const
    {
        const double target = kTwoPi * static_cast<double>(partial);
        if(Phase(kPi - 1.0e-9) < target)
            return 0.0;
        return Bisect([&](double omega) { return Phase(omega) - target; },
                      1.0e-9,
                      kPi - 1.0e-9);
    }
    double PartialHz(int partial) const
    {
        return PartialOmega(partial) * loop_rate / kTwoPi;
    }
    /** Decay rate in nepers per second of the resonance at `omega`. */
    double DecayRate(double omega) const
    {
        return -std::log(Magnitude(omega)) * loop_rate / GroupDelay(omega);
    }
};

Network DesignNetwork(const Controls& controls)
{
    Network      network;
    const double hz = NoteHz(controls.note);
    network.period  = kSampleRate / hz;
    if(network.period - 1.0 >= kMaxLine)
    {
        network.half_rate = true;
        network.loop_rate = 0.5 * kSampleRate;
        network.period *= 0.5;
    }
    if(!(network.period - 1.0 >= 3.0) || network.period - 1.0 >= kMaxLine)
        return network;

    // One-pole whose low-frequency loss per trip is loss * f^2 / f0.
    const double shape = SpecLoss(controls) * network.loop_rate
                         * network.period / (2.0 * kPi * kPi);
    network.pole = Bisect(
        [&](double pole) {
            return pole / ((1.0 - pole) * (1.0 - pole)) - shape;
        },
        0.0,
        1.0 - 1.0e-12);

    // Sections whose cubic phase term matches a stiff string's.
    const double cubic
        = 12.0 * SpecStiffness(controls) * network.period * network.period
          * network.period / (8.0 * kPi * kPi * kStages);
    const double ideal = Bisect(
        [&](double dc_delay) {
            return dc_delay * dc_delay * dc_delay - dc_delay - cubic;
        },
        1.0,
        2.0 + std::cbrt(cubic));

    const double omega = kTwoPi / network.period;
    const double line  = network.period - network.LossPhase(omega) / omega
                        - kStages * Network::SectionPhase(ideal, omega)
                              / omega;
    network.delay = static_cast<int>(
        std::min(std::max(std::floor(line + 0.5), 1.0), kMaxLine));

    // Whatever the rounded line left over goes back into the sections.
    const double remainder
        = kTwoPi - static_cast<double>(network.delay) * omega
          - network.LossPhase(omega);
    network.stretch = Bisect(
        [&](double dc_delay) {
            return kStages * Network::SectionPhase(dc_delay, omega)
                   - remainder;
        },
        1.0e-6,
        1.0e6);

    network.gain = std::min(
        std::exp(-kLn1000 / std::max(controls.decay_seconds * hz, 1.0)),
        0.99995);
    network.valid = true;
    return network;
}

// --------------------------------------------------------------------------
// Measurement of the production voice
// --------------------------------------------------------------------------

variasynth::StringlineParameters MakeParameters(const Controls& controls)
{
    variasynth::StringlineParameters parameters;
    parameters.decay_seconds = static_cast<float>(controls.decay_seconds);
    parameters.damping       = static_cast<float>(controls.damping);
    parameters.inharmonicity = static_cast<float>(controls.inharmonicity);
    parameters.hardness      = 1.0f;
    parameters.noise_mix     = 0.5f;
    // The tap closest to the end of the string: its first null is at
    // partial 25, so it colours none of the partials measured here.
    parameters.pickup_position = 0.02f;
    parameters.level           = 1.0f;
    return parameters;
}

std::vector<float> Render(const variasynth::StringlineParameters& parameters,
                          double                                  note,
                          double                                  velocity,
                          std::size_t                             frames)
{
    static variasynth::StringlineDelayLine line;
    std::vector<float>                     samples(frames, 0.0f);
    const auto prepared = variasynth::PrepareStringlineVoice(
        parameters,
        static_cast<float>(note),
        static_cast<float>(velocity),
        static_cast<float>(kSampleRate));
    if(!prepared.valid)
        return samples;
    variasynth::StringlineVoice voice;
    voice.Init(static_cast<float>(kSampleRate), nullptr, line);
    voice.Start(prepared);
    for(std::size_t frame = 0U; frame < frames; ++frame)
        samples[frame] = voice.Process().left;
    return samples;
}

/** Magnitude at `hz` of a Hann-windowed span of `samples`. */
double Magnitude(const std::vector<float>& samples,
                 std::size_t               first,
                 std::size_t               count,
                 double                    hz)
{
    if(first + count > samples.size() || count < 2U)
        return 0.0;
    const std::complex<double> turn
        = std::polar(1.0, -kTwoPi * hz / kSampleRate);
    const std::complex<double> window_turn
        = std::polar(1.0, kTwoPi / static_cast<double>(count - 1U));
    std::complex<double> phasor(1.0, 0.0);
    std::complex<double> window_phasor(1.0, 0.0);
    std::complex<double> sum(0.0, 0.0);
    for(std::size_t index = 0U; index < count; ++index)
    {
        const double window = 0.5 - 0.5 * window_phasor.real();
        sum += static_cast<double>(samples[first + index]) * window * phasor;
        phasor *= turn;
        window_phasor *= window_turn;
    }
    return std::abs(sum);
}

/**
 * Frequency of the spectral peak nearest `guess_hz`.
 *
 * A coarse scan followed by two parabolic refinements of the log magnitude.
 * Returns zero when the peak sits on the edge of the search span, which means
 * the partial is not where the caller expected it.
 */
double PeakHz(const std::vector<float>& samples,
              std::size_t               first,
              std::size_t               count,
              double                    guess_hz,
              double                    span_cents)
{
    const auto at = [&](double cents) {
        return Magnitude(samples, first, count,
                         guess_hz * std::pow(2.0, cents / 1200.0));
    };
    const double coarse_step = 2.0;
    double       best_cents  = 0.0;
    double       best_value  = -1.0;
    for(double cents = -span_cents; cents <= span_cents; cents += coarse_step)
    {
        const double value = at(cents);
        if(value > best_value)
        {
            best_value = value;
            best_cents = cents;
        }
    }
    if(std::fabs(best_cents) > span_cents - 0.5 * coarse_step)
        return 0.0;
    double step = coarse_step;
    for(int pass = 0; pass < 3; ++pass)
    {
        const double low    = std::log(at(best_cents - step) + 1.0e-300);
        const double middle = std::log(at(best_cents) + 1.0e-300);
        const double high   = std::log(at(best_cents + step) + 1.0e-300);
        const double curve  = low - 2.0 * middle + high;
        if(curve < 0.0)
            best_cents += 0.5 * step * (low - high) / curve;
        step *= 0.25;
    }
    return guess_hz * std::pow(2.0, best_cents / 1200.0);
}

/** Decay rate in nepers per second of the component at `hz`. */
double MeasuredDecayRate(const std::vector<float>& samples,
                         double                    hz,
                         std::size_t               first,
                         std::size_t               second,
                         std::size_t               count)
{
    const double early = Magnitude(samples, first, count, hz);
    const double late  = Magnitude(samples, second, count, hz);
    if(!(early > 0.0) || !(late > 0.0))
        return 0.0;
    return std::log(early / late) * kSampleRate
           / static_cast<double>(second - first);
}

struct Level
{
    double peak = 0.0;
    double rms  = 0.0;
};

Level MeasureLevel(const std::vector<float>& samples)
{
    Level  level;
    double energy = 0.0;
    for(const float sample : samples)
    {
        level.peak = std::max(level.peak,
                              static_cast<double>(std::fabs(sample)));
        energy += static_cast<double>(sample) * sample;
    }
    level.rms = std::sqrt(energy / static_cast<double>(samples.size()));
    return level;
}

// --------------------------------------------------------------------------
// Report sections
// --------------------------------------------------------------------------

constexpr std::size_t kSkip   = 4096U;  // past the pluck itself
constexpr std::size_t kWindow = 48000U; // one second, for frequency

void ReportCoefficients(bool verbose)
{
    // The firmware's closed forms against the bisection design above.
    double worst_pole    = 0.0;
    double worst_stretch = 0.0;
    double worst_gain    = 0.0;
    int    line_mismatch = 0;
    int    range_mismatch = 0;
    for(int note = 0; note <= 127; ++note)
        for(const double damping : {0.0, 0.35, 0.72, 1.0})
            for(const double inharmonicity : {0.0, 0.11, 0.5, 1.0})
                for(const double decay : {0.05, 1.55, 8.0})
                {
                    Controls controls;
                    controls.note          = note;
                    controls.damping       = damping;
                    controls.inharmonicity = inharmonicity;
                    controls.decay_seconds = decay;
                    const Network network = DesignNetwork(controls);
                    const auto    prepared
                        = variasynth::PrepareStringlineVoice(
                            MakeParameters(controls),
                            static_cast<float>(note),
                            1.0f,
                            static_cast<float>(kSampleRate));
                    if(prepared.valid != network.valid
                       || (prepared.valid
                           && prepared.half_rate != network.half_rate))
                    {
                        ++range_mismatch;
                        continue;
                    }
                    if(!prepared.valid)
                        continue;
                    const double coefficient = prepared.dispersion;
                    const double stretch
                        = (1.0 - coefficient) / (1.0 + coefficient);
                    // A line that rounds the other way is still a correct
                    // design; the stretch absorbs it. Count them and judge
                    // the rest on their coefficients.
                    if(prepared.delay_samples != network.delay)
                    {
                        ++line_mismatch;
                        continue;
                    }
                    worst_pole = std::max(
                        worst_pole,
                        std::fabs(1.0 - prepared.damping_coefficient
                                  - network.pole));
                    worst_stretch = std::max(
                        worst_stretch,
                        std::fabs(stretch - network.stretch)
                            / network.stretch);
                    worst_gain = std::max(
                        worst_gain,
                        std::fabs(prepared.loop_gain - network.gain));
                }
    if(verbose)
        std::printf("coefficients: worst pole error %.3g, relative stretch "
                    "error %.3g, gain error %.3g; %d lines rounded the "
                    "other way; %d range mismatches\n",
                    worst_pole, worst_stretch, worst_gain, line_mismatch,
                    range_mismatch);
    Gate(range_mismatch == 0,
         "firmware and reference must agree on the playable range");
    Gate(worst_pole < 2.0e-6, "damping pole must match the reference");
    Gate(worst_stretch < 2.0e-3,
         "dispersion coefficient must match the reference");
    Gate(worst_gain < 1.0e-6, "loop gain must match the reference");
    Gate(line_mismatch <= 8, "line lengths must match the reference");
}

void ReportTuning(bool verbose)
{
    struct Corner
    {
        double damping;
        double inharmonicity;
        int    highest_note;
    };
    // Each corner stops where its fundamental no longer rings long enough to
    // be measured over one second.
    const Corner corners[] = {
        {0.00, 0.00, 108}, {0.35, 0.00, 96}, {0.48, 0.11, 84},
        {0.00, 0.50, 108}, {0.00, 1.00, 108}, {0.72, 0.02, 72},
        {1.00, 0.00, 48},  {1.00, 1.00, 48},
    };
    double worst = 0.0;
    for(const Corner& corner : corners)
    {
        double corner_worst = 0.0;
        int    worst_note   = 0;
        const int step = verbose ? 1 : 5;
        for(int note = 19; note <= corner.highest_note; note += step)
        {
            Controls controls;
            controls.note          = note;
            controls.damping       = corner.damping;
            controls.inharmonicity = corner.inharmonicity;
            const auto samples = Render(MakeParameters(controls), note, 1.0,
                                        kSkip + kWindow);
            const double hz
                = PeakHz(samples, kSkip, kWindow, NoteHz(note), 40.0);
            const double cents
                = hz > 0.0 ? Cents(hz / NoteHz(note)) : 999.0;
            if(std::fabs(cents) > std::fabs(corner_worst))
            {
                corner_worst = cents;
                worst_note   = note;
            }
        }
        if(verbose)
            std::printf("tuning: damping %.2f inharmonicity %.2f notes "
                        "19..%d worst %+.3f cents at note %d\n",
                        corner.damping, corner.inharmonicity,
                        corner.highest_note, corner_worst, worst_note);
        worst = std::max(worst, std::fabs(corner_worst));
    }
    Gate(worst <= 1.0,
         "the fundamental must sound within one cent of its note");
}

void ReportPartials(bool verbose)
{
    const int    notes[]    = {24, 36, 48, 60, 72};
    const double amounts[]  = {0.0, 0.25, 0.5, 0.75, 1.0};
    const int    partials[] = {2, 3, 4, 6, 8};
    double worst_build      = 0.0;
    double worst_low_order  = 0.0;
    if(verbose)
        std::printf("partials: cents sharp of the harmonic series, as "
                    "specification / network / measured\n");
    for(const int note : notes)
        for(const double amount : amounts)
        {
            Controls controls;
            controls.note          = note;
            controls.inharmonicity = amount;
            const Network network  = DesignNetwork(controls);
            const auto samples = Render(MakeParameters(controls), note, 1.0,
                                        kSkip + kWindow);
            const double fundamental
                = PeakHz(samples, kSkip, kWindow, NoteHz(note), 40.0);
            if(verbose)
                std::printf("  note %2d inharmonicity %.2f (B %.2e):", note,
                            amount, SpecStiffness(controls));
            for(const int partial : partials)
            {
                const double harmonic = partial * NoteHz(note);
                const double spec
                    = Cents(SpecPartialHz(controls, partial) / harmonic);
                const double modelled_hz = network.PartialHz(partial);
                if(!(modelled_hz > 0.0)
                   || modelled_hz > 0.45 * network.loop_rate)
                    continue;
                const double modelled = Cents(modelled_hz / harmonic);
                const double measured_hz
                    = PeakHz(samples, kSkip, kWindow, modelled_hz, 30.0);
                const double measured = measured_hz > 0.0
                                            ? Cents(measured_hz / harmonic)
                                            : 9999.0;
                worst_build = std::max(worst_build,
                                       std::fabs(measured - modelled));
                // Where the stiff-string law asks for a modest stretch the
                // four sections should deliver most of it.
                if(spec >= 2.0 && spec <= 60.0 && partial <= 4)
                    worst_low_order = std::max(
                        worst_low_order, std::fabs(modelled - spec) / spec);
                if(verbose)
                    std::printf("  n%d %+.1f/%+.1f/%+.1f", partial, spec,
                                modelled, measured);
            }
            if(verbose)
                std::printf("\n");
            Gate(fundamental > 0.0, "partial fixture must sound");
        }
    if(verbose)
        std::printf("partials: worst measured-network difference %.2f "
                    "cents; worst low-order shortfall against the "
                    "specification %.0f%%\n",
                    worst_build, 100.0 * worst_low_order);
    Gate(worst_build <= 1.5,
         "measured partials must sit on the network's predicted ones");
    Gate(worst_low_order <= 0.25,
         "low partials must deliver most of the specified stretch");
}

void ReportStretchIsMonotonic()
{
    // Every step of the control must move the second and third partials
    // further from the harmonic series, at the bottom of the range as well as
    // the top.
    for(const int note : {24, 40, 60, 84})
        for(const int partial : {2, 3})
        {
            double previous = -1.0e9;
            bool   rising   = true;
            for(int value = 0; value <= 127; ++value)
            {
                Controls controls;
                controls.note          = note;
                controls.inharmonicity = value / 127.0;
                const Network network  = DesignNetwork(controls);
                const double  cents
                    = Cents(network.PartialHz(partial)
                            / (partial * NoteHz(note)));
                if(cents < previous - 0.25)
                    rising = false;
                previous = std::max(previous, cents);
            }
            Gate(rising, "inharmonicity must stretch partials monotonically");
        }
}

void ReportDecay(bool verbose)
{
    if(verbose)
        std::printf("decay: fundamental T60 in seconds, as specification / "
                    "network / measured\n");
    double worst_build = 0.0;
    double worst_spec  = 0.0;
    for(const int note : {24, 36, 48, 60, 72, 84, 96})
        for(const double damping : {0.0, 0.35, 0.72})
            for(const double decay : {0.5, 2.0, 8.0})
            {
                Controls controls;
                controls.note          = note;
                controls.damping       = damping;
                controls.decay_seconds = decay;
                const Network network  = DesignNetwork(controls);
                const double  omega    = network.PartialOmega(1);
                const double  modelled = kLn1000 / network.DecayRate(omega);
                const double  spec
                    = kLn1000 / SpecDecayRate(controls, NoteHz(note));
                // Two windows a fifth of the expected T60 apart.
                const std::size_t window = 8192U;
                const std::size_t gap = std::max<std::size_t>(
                    2048U,
                    static_cast<std::size_t>(0.2 * modelled * kSampleRate));
                const auto samples = Render(MakeParameters(controls), note,
                                            1.0, kSkip + gap + window);
                const double rate = MeasuredDecayRate(
                    samples, NoteHz(note), kSkip, kSkip + gap, window);
                const double measured = rate > 0.0 ? kLn1000 / rate : 0.0;
                // A fundamental gone inside the first window leaves nothing
                // to time.
                if(modelled < 0.25)
                    continue;
                worst_build = std::max(
                    worst_build, std::fabs(measured - modelled) / modelled);
                worst_spec
                    = std::max(worst_spec, std::fabs(modelled - spec) / spec);
                if(verbose)
                    std::printf("  note %2d damping %.2f decay %.1f: "
                                "%.3f / %.3f / %.3f\n",
                                note, damping, decay, spec, modelled,
                                measured);
            }
    if(verbose)
        std::printf("decay: worst measured-network difference %.1f%%; worst "
                    "network-specification difference %.1f%%\n",
                    100.0 * worst_build, 100.0 * worst_spec);
    Gate(worst_build <= 0.03,
         "the fundamental's decay must match the network's prediction");
    Gate(worst_spec <= 0.03,
         "the fundamental's decay must match the specification");
}

void ReportDampingLaw(bool verbose)
{
    // One absolute frequency reached as a different partial of four notes an
    // octave apart: partial 16, 8, 4, and 2 all land on 987.8 Hz. The law
    // says they decay alike; a fixed filter per trip would spread them by the
    // ratio of the notes, a factor of eight.
    //
    // The one-pole's loss is logarithmic, not quadratic, once it is large,
    // so the lowest note sheds slightly less than the law asks. That is the
    // topology's limit and the reason for a tolerance in the second gate.
    if(verbose)
        std::printf("damping law: decay rate in 1/s of the 987.8 Hz partial, "
                    "as specification / network / measured\n");
    double worst      = 0.0;
    double worst_fit  = 0.0;
    double spread     = 0.0;
    for(const double damping : {0.35, 0.5})
    {
        const int notes[]    = {35, 47, 59, 71};
        const int partials[] = {16, 8, 4, 2};
        double    slowest    = 1.0e30;
        double    fastest    = 0.0;
        for(int index = 0; index < 4; ++index)
        {
            Controls controls;
            controls.note    = notes[index];
            controls.damping = damping;
            const Network network = DesignNetwork(controls);
            const double  omega   = network.PartialOmega(partials[index]);
            const double  hz      = omega * network.loop_rate / kTwoPi;
            const double  modelled = network.DecayRate(omega);
            const double  spec     = SpecDecayRate(controls, hz);
            const std::size_t window = 8192U;
            const std::size_t gap = static_cast<std::size_t>(
                1.5 / modelled * kSampleRate);
            const auto samples = Render(MakeParameters(controls),
                                        notes[index], 1.0,
                                        kSkip + gap + window);
            const double measured = MeasuredDecayRate(
                samples, hz, kSkip, kSkip + gap, window);
            worst = std::max(worst, std::fabs(measured - spec) / spec);
            worst_fit = std::max(worst_fit,
                                 std::fabs(measured - modelled) / modelled);
            slowest = std::min(slowest, measured);
            fastest = std::max(fastest, measured);
            if(verbose)
                std::printf("  damping %.2f note %d partial %2d: "
                            "%.2f / %.2f / %.2f\n",
                            damping, notes[index], partials[index], spec,
                            modelled, measured);
        }
        spread = std::max(spread, fastest / slowest - 1.0);
    }
    if(verbose)
        std::printf("damping law: worst spread across three octaves %.1f%%; "
                    "worst measured-specification difference %.1f%%; worst "
                    "measured-network difference %.1f%%\n",
                    100.0 * spread, 100.0 * worst, 100.0 * worst_fit);
    Gate(worst_fit <= 0.02,
         "a partial's decay must match the network's prediction");
    Gate(spread <= 0.15,
         "one frequency must decay alike on every note that contains it");
    Gate(worst <= 0.15,
         "a partial's decay must stay near the frequency-squared law");
}

void ReportHalfRate(bool verbose)
{
    // Either side of the seam: note 30 runs the loop at half rate and note
    // 31 at full rate. Same Program, adjacent pitches.
    variasynth::StringlineParameters parameters;
    parameters.decay_seconds   = 1.55f;
    parameters.damping         = 0.48f;
    parameters.hardness        = 0.74f;
    parameters.pickup_position = 0.12f;
    parameters.noise_mix       = 0.72f;
    parameters.inharmonicity   = 0.11f;
    parameters.level           = 1.0f;

    // Every pitch owns its own noise burst, so two notes differ in level for
    // that reason alone. Remove the noise and the pluck is one waveform
    // scaled to the period, whose harmonics should hold their level from one
    // note to the next whichever rate the loop runs at.
    auto plain      = parameters;
    plain.noise_mix = 0.0f;
    const std::size_t frames     = 24000U;
    const int         harmonics[] = {1, 2, 3, 5, 7, 10};
    double            worst_step[3] = {0.0, 0.0, 0.0};
    double            previous[6]   = {};
    for(int note = 29; note <= 32; ++note)
    {
        const auto samples = Render(plain, note, 1.0, frames);
        for(int index = 0; index < 6; ++index)
        {
            const double level = 20.0 * std::log10(
                Magnitude(samples, 0U, frames,
                          harmonics[index] * NoteHz(note))
                + 1.0e-300);
            if(note > 29)
                worst_step[note - 30] = std::max(
                    worst_step[note - 30],
                    std::fabs(level - previous[index]));
            previous[index] = level;
        }
    }
    if(verbose)
        std::printf("half rate: largest step in any of harmonics 1-10 "
                    "between adjacent notes: 29->30 %.2f dB, 30->31 (seam) "
                    "%.2f dB, 31->32 %.2f dB\n",
                    worst_step[0], worst_step[1], worst_step[2]);
    Gate(worst_step[1] <= 1.0,
         "harmonic levels must not step across the half-rate seam");

    // Images. Interpolating back to 48 kHz leaves an attenuated copy of the
    // loop's spectrum mirrored about 12 kHz. Measure what lies above 12 kHz
    // against what lies below it, for the factory voicing and for the
    // brightest legal one, beside the same two a semitone up at full rate.
    const auto image_ratio = [&](const variasynth::StringlineParameters& p,
                                 int note) {
        const std::size_t count = 32768U;
        const auto samples = Render(p, note, 1.0, 2048U + count);
        double     below   = 0.0;
        double     above   = 0.0;
        for(double hz = 100.0; hz < 24000.0; hz += 23.4375)
        {
            const double magnitude = Magnitude(samples, 2048U, count, hz);
            (hz < 12000.0 ? below : above) += magnitude * magnitude;
        }
        return 10.0 * std::log10((above + 1.0e-300) / (below + 1.0e-300));
    };
    auto brightest          = parameters;
    brightest.damping       = 0.0f;
    brightest.hardness      = 1.0f;
    brightest.noise_mix     = 1.0f;
    brightest.decay_seconds = 8.0f;
    const double factory_image = image_ratio(parameters, 28);
    const double bright_image  = image_ratio(brightest, 28);
    const double full_factory  = image_ratio(parameters, 31);
    const double full_bright   = image_ratio(brightest, 31);
    if(verbose)
        std::printf("half rate: energy above 12 kHz relative to below, note "
                    "28 (half rate) factory %.1f dB, brightest %.1f dB; "
                    "note 31 (full rate) factory %.1f dB, brightest %.1f "
                    "dB\n",
                    factory_image, bright_image, full_factory, full_bright);
    Gate(factory_image <= -50.0,
         "the factory voicing must leave its half-rate image inaudible");
    Gate(bright_image <= -25.0,
         "the brightest voicing must keep its image well below its treble");
}

void ReportLevels()
{
    // One voice, the Structure's default Program, level one. Not a
    // calibration: D-035 calibrates at eight voices in the product fixture.
    variasynth::StringlineParameters parameters;
    parameters.level = 1.0f;
    std::printf("level by pitch, one voice, default Program: note peak "
                "rms(1 s)\n");
    for(int note = 19; note <= 108; note += 6)
    {
        const Level level = MeasureLevel(Render(parameters, note, 1.0, 48000U));
        std::printf("  %3d %.4f %.5f\n", note, level.peak, level.rms);
    }
    std::printf("level by control, note 48: control value peak rms(1 s)\n");
    struct Sweep
    {
        const char* name;
        float variasynth::StringlineParameters::*field;
        float low;
        float high;
    };
    const Sweep sweeps[] = {
        {"damping", &variasynth::StringlineParameters::damping, 0.0f, 1.0f},
        {"hardness", &variasynth::StringlineParameters::hardness, 0.0f, 1.0f},
        {"pickup", &variasynth::StringlineParameters::pickup_position, 0.02f,
         0.5f},
        {"noise", &variasynth::StringlineParameters::noise_mix, 0.0f, 1.0f},
        {"inharmonicity", &variasynth::StringlineParameters::inharmonicity,
         0.0f, 1.0f},
    };
    for(const Sweep& sweep : sweeps)
        for(int step = 0; step <= 4; ++step)
        {
            auto swept = parameters;
            swept.*(sweep.field)
                = sweep.low + (sweep.high - sweep.low) * step / 4.0f;
            const Level level
                = MeasureLevel(Render(swept, 48, 1.0, 48000U));
            std::printf("  %-13s %.2f %.4f %.5f\n", sweep.name,
                        static_cast<double>(swept.*(sweep.field)), level.peak,
                        level.rms);
        }
}

} // namespace

int main(int argc, char** argv)
{
    const bool self_test
        = argc > 1 && std::strcmp(argv[1], "--self-test") == 0;
    const bool verbose = !self_test;

    ReportCoefficients(verbose);
    ReportTuning(verbose);
    ReportPartials(verbose);
    ReportStretchIsMonotonic();
    ReportDecay(verbose);
    ReportDampingLaw(verbose);
    ReportHalfRate(verbose);
    if(verbose)
        ReportLevels();

    if(g_failures != 0)
    {
        std::printf("stringline_reference: %d gate(s) failed\n", g_failures);
        return 1;
    }
    std::printf("stringline_reference: all gates passed\n");
    return 0;
}
