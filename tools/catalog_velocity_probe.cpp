#include "engine/engine.hpp"
#include "engine/structure_selection.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string>
#include <vector>

namespace
{

constexpr uint32_t    kSampleRate       = 48000U;
constexpr std::size_t kBlockFrames      = 48U;
constexpr uint32_t    kMeasurementFrames = 2U * kSampleRate;
constexpr uint32_t    kMaximumCleanupFrames = 10U * kSampleRate;
constexpr float       kLimiterThreshold = 0.92f;
constexpr uint32_t    kListenerLeadFrames = kSampleRate / 4U;
constexpr uint32_t    kListenerStrideFrames = 3U * kSampleRate / 5U;
constexpr uint32_t    kListenerSoundFrames = kSampleRate / 2U;
constexpr uint32_t    kListenerGapFrames
    = kListenerStrideFrames - kListenerSoundFrames;
constexpr uint32_t    kListenerFadeFrames = kSampleRate / 50U;
constexpr float       kListenerPeak = 0.65f;

using Engine  = variasynth::Engine;
using Frame   = variasynth::StereoFrame;
using Storage = variasynth::EngineStorage;

struct FixtureNote
{
    uint8_t part;
    uint8_t note;
};

constexpr FixtureNote kOneVoiceNotes[] = {
    {0U, 60U},
};

constexpr FixtureNote kEightVoiceNotes[] = {
    {0U, 48U},
    {1U, 36U},
    {2U, 67U},
    {3U, 72U},
    {0U, 60U},
    {1U, 43U},
    {2U, 74U},
    {3U, 79U},
};

constexpr uint8_t kVelocities[] = {
    1U, 16U, 32U, 48U, 64U, 80U, 96U, 112U, 127U,
};

constexpr uint8_t kListenerVelocities[] = {
    16U, 32U, 48U, 64U, 80U, 96U, 112U, 127U,
};

struct Measurement
{
    double   square_sum                 = 0.0;
    double   first_difference_square_sum = 0.0;
    float    previous_left              = 0.0f;
    float    previous_right             = 0.0f;
    float    peak                       = 0.0f;
    uint64_t limiter_samples            = 0U;
    uint64_t nonfinite_samples = 0U;
    uint64_t hash             = 1469598103934665603ULL;
    uint32_t started_voices   = 0U;
    uint32_t cleanup_frames   = 0U;
    bool     selected_structure = false;
    bool     returned_to_zero = false;
    bool     valid            = false;
};

const char* StructureName(variasynth::StructureId structure)
{
    switch(structure)
    {
        case variasynth::StructureId::Invalid: return "Invalid";
        case variasynth::StructureId::Modaline: return "Modaline";
        case variasynth::StructureId::Phasine: return "Phasine";
        case variasynth::StructureId::Stringline: return "Stringline";
        case variasynth::StructureId::Glassine: return "Glassine";
    }
    return "Unknown";
}

void HashFloat(float sample, uint64_t& hash)
{
    uint32_t bits = 0U;
    static_assert(sizeof(bits) == sizeof(sample),
                  "velocity probe hashes exact float words");
    std::memcpy(&bits, &sample, sizeof(bits));
    hash ^= static_cast<uint64_t>(bits);
    hash *= 1099511628211ULL;
}

void Accumulate(float sample, float& previous, Measurement& measurement)
{
    HashFloat(sample, measurement.hash);
    if(!std::isfinite(sample))
    {
        ++measurement.nonfinite_samples;
        return;
    }

    const float magnitude = std::fabs(sample);
    const double difference
        = static_cast<double>(sample) - static_cast<double>(previous);
    measurement.first_difference_square_sum += difference * difference;
    previous = sample;
    measurement.peak      = std::max(measurement.peak, magnitude);
    measurement.square_sum
        += static_cast<double>(sample) * static_cast<double>(sample);
    if(magnitude > kLimiterThreshold)
        ++measurement.limiter_samples;
}

void RenderMeasurement(Engine& engine, Measurement& measurement)
{
    Frame block[kBlockFrames] = {};
    uint32_t remaining        = kMeasurementFrames;
    while(remaining != 0U)
    {
        const std::size_t current
            = std::min<std::size_t>(remaining, kBlockFrames);
        engine.Render(block, current);
        for(std::size_t frame = 0U; frame < current; ++frame)
        {
            Accumulate(block[frame].left,
                       measurement.previous_left,
                       measurement);
            Accumulate(block[frame].right,
                       measurement.previous_right,
                       measurement);
        }
        remaining -= static_cast<uint32_t>(current);
    }
}

uint32_t Cleanup(Engine& engine)
{
    for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
        engine.AllNotesOff(part);

    Frame    block[kBlockFrames] = {};
    uint32_t rendered            = 0U;
    while(engine.Diagnostics().active_voices != 0U
          && rendered < kMaximumCleanupFrames)
    {
        engine.Render(block, kBlockFrames);
        rendered += static_cast<uint32_t>(kBlockFrames);
    }
    return rendered;
}

Measurement RunFixture(variasynth::StructureId structure,
                       uint8_t                   velocity,
                       bool                      eight_voices)
{
    Storage storage;
    Engine  engine;
    engine.Init(static_cast<float>(kSampleRate), storage);

    bool valid = true;
    for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
    {
        engine.ControlChange(
            part,
            variasynth::kStructureSelectController,
            variasynth::RepresentativeMidiSelection(structure));
    }

    const FixtureNote* notes
        = eight_voices ? kEightVoiceNotes : kOneVoiceNotes;
    const std::size_t note_count
        = eight_voices
              ? sizeof(kEightVoiceNotes) / sizeof(kEightVoiceNotes[0])
              : sizeof(kOneVoiceNotes) / sizeof(kOneVoiceNotes[0]);
    for(std::size_t index = 0U; index < note_count; ++index)
        valid = engine.NoteOn(notes[index].part, notes[index].note, velocity)
                && valid;

    Measurement measurement;
    measurement.started_voices = engine.Diagnostics().active_voices;
    measurement.selected_structure
        = measurement.started_voices == note_count;
    for(std::size_t index = 0U; index < Engine::kVoiceCount; ++index)
    {
        const auto voice = engine.Voice(index);
        if(voice.active)
            measurement.selected_structure
                = measurement.selected_structure
                  && voice.structure == structure
                  && voice.rendering_structure == structure;
    }

    RenderMeasurement(engine, measurement);
    measurement.cleanup_frames = Cleanup(engine);
    measurement.returned_to_zero
        = engine.Diagnostics().active_voices == 0U;
    measurement.valid = valid && measurement.selected_structure
                        && measurement.returned_to_zero
                        && measurement.nonfinite_samples == 0U
                        && measurement.limiter_samples == 0U;
    return measurement;
}

bool SameMeasurement(const Measurement& first, const Measurement& second)
{
    return first.square_sum == second.square_sum
           && first.first_difference_square_sum
                  == second.first_difference_square_sum
           && first.peak == second.peak
           && first.limiter_samples == second.limiter_samples
           && first.nonfinite_samples == second.nonfinite_samples
           && first.hash == second.hash
           && first.started_voices == second.started_voices
           && first.cleanup_frames == second.cleanup_frames
           && first.selected_structure == second.selected_structure
           && first.returned_to_zero == second.returned_to_zero
           && first.valid == second.valid;
}

double Rms(const Measurement& measurement)
{
    return std::sqrt(
        measurement.square_sum
        / static_cast<double>(2U * kMeasurementFrames));
}

double IntegratedSquareEnergy(const Measurement& measurement)
{
    return measurement.square_sum / static_cast<double>(kSampleRate);
}

double Brightness(const Measurement& measurement)
{
    // RMS first difference divided by signal RMS. Amplitude cancels, while
    // faster sample-to-sample motion contributes more strongly. Keeping left
    // and right histories separate avoids introducing a false channel-edge
    // difference into this scale-independent spectral proxy.
    return measurement.square_sum > 0.0
               ? std::sqrt(measurement.first_difference_square_sum
                           / measurement.square_sum)
               : 0.0;
}

bool RunCurve(variasynth::StructureId structure, bool eight_voices)
{
    constexpr std::size_t kVelocityCount
        = sizeof(kVelocities) / sizeof(kVelocities[0]);
    Measurement measurements[kVelocityCount] = {};
    bool deterministic_rows[kVelocityCount]  = {};
    bool valid                               = true;

    for(std::size_t index = 0U; index < kVelocityCount; ++index)
    {
        const Measurement first
            = RunFixture(structure, kVelocities[index], eight_voices);
        const Measurement second
            = RunFixture(structure, kVelocities[index], eight_voices);
        const bool deterministic = SameMeasurement(first, second);
        measurements[index]           = first;
        deterministic_rows[index]     = deterministic;
        valid = valid && first.valid && deterministic;
    }

    const Measurement& reference = measurements[kVelocityCount - 1U];
    const double reference_rms    = Rms(reference);
    const double reference_energy = IntegratedSquareEnergy(reference);
    const bool positive_reference = reference.peak > 0.0f
                                    && reference_rms > 0.0
                                    && reference_energy > 0.0;
    valid = valid && positive_reference;

    uint32_t peak_reversals   = 0U;
    uint32_t rms_reversals    = 0U;
    uint32_t energy_reversals = 0U;
    for(std::size_t index = 0U; index < kVelocityCount; ++index)
    {
        const Measurement& measurement = measurements[index];
        const double rms                = Rms(measurement);
        const double energy = IntegratedSquareEnergy(measurement);
        const double brightness = Brightness(measurement);
        if(index != 0U)
        {
            if(measurement.peak < measurements[index - 1U].peak)
                ++peak_reversals;
            if(rms < Rms(measurements[index - 1U]))
                ++rms_reversals;
            if(energy
               < IntegratedSquareEnergy(measurements[index - 1U]))
                ++energy_reversals;
        }

        const double peak_ratio
            = positive_reference
                  ? static_cast<double>(measurement.peak)
                        / static_cast<double>(reference.peak)
                  : std::numeric_limits<double>::infinity();
        const double rms_ratio
            = positive_reference ? rms / reference_rms
                                 : std::numeric_limits<double>::infinity();
        const double energy_ratio
            = positive_reference ? energy / reference_energy
                                 : std::numeric_limits<double>::infinity();

        std::cout << StructureName(structure)
                  << " voices=" << (eight_voices ? 8 : 1)
                  << " velocity=" << static_cast<unsigned>(kVelocities[index])
                  << " peak=" << measurement.peak
                  << " rms=" << rms
                  << " energy=" << energy
                  << " brightness=" << brightness
                  << " peak_ratio=" << peak_ratio
                  << " rms_ratio=" << rms_ratio
                  << " energy_ratio=" << energy_ratio
                  << " limiter_samples=" << measurement.limiter_samples
                  << " nonfinite_samples=" << measurement.nonfinite_samples
                  << " started=" << measurement.started_voices
                  << " cleanup_frames=" << measurement.cleanup_frames
                  << " final_zero=" << (measurement.returned_to_zero ? 1 : 0)
                  << " hash=0x" << std::hex << measurement.hash << std::dec
                  << " deterministic="
                  << (deterministic_rows[index] ? 1 : 0)
                  << " pass="
                  << (measurement.valid && deterministic_rows[index] ? 1 : 0)
                  << '\n';
    }

    const bool monotonic_gate
        = structure != variasynth::StructureId::Stringline
          || (peak_reversals == 0U && rms_reversals == 0U
              && energy_reversals == 0U);
    const double velocity_16_brightness = Brightness(measurements[1U]);
    const double velocity_127_brightness
        = Brightness(measurements[kVelocityCount - 1U]);
    const bool brightness_gate
        = structure != variasynth::StructureId::Stringline || eight_voices
          || (velocity_16_brightness > 0.0
              && velocity_127_brightness
                     >= velocity_16_brightness * 1.05);
    valid = valid && monotonic_gate && brightness_gate;

    std::cout << StructureName(structure)
              << " voices=" << (eight_voices ? 8 : 1)
              << " peak_reversals=" << peak_reversals
              << " rms_reversals=" << rms_reversals
              << " energy_reversals=" << energy_reversals
              << " monotonic_gate=" << (monotonic_gate ? 1 : 0)
              << " brightness_gate=" << (brightness_gate ? 1 : 0)
              << " curve_pass=" << (valid ? 1 : 0)
              << '\n';
    return valid;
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
                   const std::vector<Frame>& frames)
{
    static_assert(sizeof(Frame) == 2U * sizeof(float),
                  "listener WAV requires packed stereo float frames");
    std::ofstream stream(path, std::ios::binary);
    if(!stream)
        return false;

    const uint32_t data_size
        = static_cast<uint32_t>(frames.size() * sizeof(Frame));
    stream.write("RIFF", 4);
    WriteU32(stream, 36U + data_size);
    stream.write("WAVE", 4);
    stream.write("fmt ", 4);
    WriteU32(stream, 16U);
    WriteU16(stream, 3U);
    WriteU16(stream, 2U);
    WriteU32(stream, kSampleRate);
    WriteU32(stream, kSampleRate * 2U * sizeof(float));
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

bool RenderFrames(Engine& engine,
                  std::vector<Frame>& output,
                  uint32_t& position,
                  uint32_t frame_count)
{
    if(frame_count > output.size() - position)
        return false;
    uint32_t remaining = frame_count;
    while(remaining != 0U)
    {
        const uint32_t current
            = std::min<uint32_t>(remaining, kBlockFrames);
        engine.Render(output.data() + position, current);
        position += current;
        remaining -= current;
    }
    return true;
}

int RenderListenerFixture(const std::string& path)
{
    constexpr std::size_t kListenerVelocityCount
        = sizeof(kListenerVelocities) / sizeof(kListenerVelocities[0]);
    constexpr uint32_t kTotalFrames
        = kListenerLeadFrames
          + static_cast<uint32_t>(kListenerVelocityCount)
                * kListenerStrideFrames;

    std::vector<Frame> output(kTotalFrames);
    uint32_t position = kListenerLeadFrames;
    uint32_t final_voices = 0U;
    bool valid = true;
    for(const uint8_t velocity : kListenerVelocities)
    {
        // Every strike is an independent listening cell. Reinitializing the
        // Engine prevents an earlier inaudible Stringline energy follower or
        // DC-blocker state from changing the next velocity's tone or level.
        Storage storage;
        Engine  engine;
        engine.Init(static_cast<float>(kSampleRate), storage);
        engine.ControlChange(
            0U,
            variasynth::kStructureSelectController,
            variasynth::RepresentativeMidiSelection(
                variasynth::StructureId::Stringline));
        valid = engine.NoteOn(0U, 60U, velocity) && valid;
        const uint32_t strike_start = position;
        valid = RenderFrames(
                    engine, output, position, kListenerSoundFrames)
                && valid;
        for(uint32_t fade = 0U; fade < kListenerFadeFrames; ++fade)
        {
            const float gain = static_cast<float>(
                                   kListenerFadeFrames - 1U - fade)
                               / static_cast<float>(kListenerFadeFrames);
            Frame& frame = output[strike_start + kListenerSoundFrames
                                  - kListenerFadeFrames + fade];
            frame.left *= gain;
            frame.right *= gain;
        }
        final_voices = engine.Diagnostics().active_voices;
        position += kListenerGapFrames;
    }

    float raw_peak = 0.0f;
    for(const Frame& frame : output)
    {
        if(!std::isfinite(frame.left) || !std::isfinite(frame.right))
            valid = false;
        raw_peak = std::max(
            raw_peak, std::max(std::fabs(frame.left), std::fabs(frame.right)));
    }
    if(!(raw_peak > 0.0f))
        valid = false;
    const float normalization
        = raw_peak > 0.0f ? kListenerPeak / raw_peak : 0.0f;
    for(Frame& frame : output)
    {
        frame.left *= normalization;
        frame.right *= normalization;
    }

    valid = valid && position == kTotalFrames;
    if(!valid || !WriteFloatWav(path, output))
    {
        std::cerr << "could not render or write " << path << '\n';
        return EXIT_FAILURE;
    }

    std::cout << std::fixed << std::setprecision(9)
              << "wrote=" << path
              << " frames=" << output.size()
              << " raw_peak=" << raw_peak
              << " normalization=" << normalization
              << " final_voices=" << final_voices << '\n';
    return EXIT_SUCCESS;
}

} // namespace

int main(int argc, char** argv)
{
    if(argc == 3 && std::strcmp(argv[1], "render") == 0)
        return RenderListenerFixture(argv[2]);
    if(argc != 1)
    {
        std::cerr << "usage: catalog_velocity_probe\n"
                     "       catalog_velocity_probe render OUTPUT.wav\n";
        return EXIT_FAILURE;
    }

    const variasynth::StructureId structures[] = {
        variasynth::StructureId::Modaline,
        variasynth::StructureId::Stringline,
        variasynth::StructureId::Phasine,
        variasynth::StructureId::Glassine,
    };

    std::cout << std::fixed << std::setprecision(9);
    bool valid = true;
    for(const auto structure : structures)
    {
        valid = RunCurve(structure, false) && valid;
        valid = RunCurve(structure, true) && valid;
    }

    std::cout << "catalog_velocity_probe=" << (valid ? "pass" : "fail")
              << '\n';
    return valid ? 0 : 1;
}
