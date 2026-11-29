#include "engine/engine.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

namespace
{

using Engine  = variasynth::Engine;
using Frame   = variasynth::StereoFrame;
using Storage = variasynth::EngineStorage;

constexpr uint32_t    kSampleRate          = 48000U;
constexpr std::size_t kBlockFrames         = 48U;
constexpr uint32_t    kMeasurementFrames   = kSampleRate;
constexpr uint32_t    kMaximumCleanupFrames = 8U * kSampleRate;
constexpr float       kLimiterThreshold    = 0.92f;

struct FixtureNote
{
    uint8_t part;
    uint8_t note;
    uint8_t velocity;
};

constexpr FixtureNote kNotes[] = {
    {0U, 48U, 112U},
    {1U, 36U, 107U},
    {2U, 67U, 118U},
    {3U, 72U, 103U},
    {0U, 60U, 116U},
    {1U, 43U, 109U},
    {2U, 74U, 121U},
    {3U, 79U, 105U},
};

struct DepthCase
{
    const char* name;
    uint8_t     controller_value;
    bool        use_program_default;
};

constexpr DepthCase kBaseline = {"baseline", 64U, true};
constexpr DepthCase kDefaultPositive = {"default-positive", 64U, true};
constexpr DepthCase kNeutral = {"neutral", 64U, false};
constexpr DepthCase kNegative = {"negative", 0U, false};
constexpr DepthCase kMaximumPositive = {"maximum-positive", 127U, false};

struct Measurement
{
    double   square_sum       = 0.0;
    float    peak             = 0.0f;
    uint64_t limiter_samples  = 0U;
    uint64_t nonfinite_samples = 0U;
    uint64_t sample_count      = 0U;
    uint64_t hash             = 1469598103934665603ULL;
    uint32_t started_voices   = 0U;
    uint32_t cleanup_frames   = 0U;
    float    maximum_step     = 0.0f;
    float    maximum_boundary_step = 0.0f;
    bool     returned_to_zero = false;
    bool     valid            = false;
};

void HashFloat(float sample, uint64_t& hash)
{
    uint32_t bits = 0U;
    static_assert(sizeof(bits) == sizeof(sample),
                  "pressure probe hashes exact binary32 samples");
    std::memcpy(&bits, &sample, sizeof(bits));
    hash ^= static_cast<uint64_t>(bits);
    hash *= 1099511628211ULL;
}

void Accumulate(const Frame& frame, Measurement& measurement)
{
    const float samples[] = {frame.left, frame.right};
    for(const float sample : samples)
    {
        ++measurement.sample_count;
        HashFloat(sample, measurement.hash);
        if(!std::isfinite(sample))
        {
            ++measurement.nonfinite_samples;
            continue;
        }
        const float magnitude = std::fabs(sample);
        measurement.peak = std::max(measurement.peak, magnitude);
        measurement.square_sum
            += static_cast<double>(sample) * static_cast<double>(sample);
        if(magnitude > kLimiterThreshold)
            ++measurement.limiter_samples;
    }
}

variasynth::Program GlassineProgram(uint8_t part)
{
    variasynth::GlassineProgram payload;
    payload.parameters.pressure = 0.45f;
    payload.parameters.speed    = 0.39f;
    payload.parameters.level    = 0.80f;
    payload.parameters.pan      = -0.60f + 0.40f * part;
    return variasynth::MakeProgram(payload);
}

bool Configure(Engine& engine, const DepthCase& depth)
{
    bool valid = true;
    for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
    {
        valid = engine.SetProgram(part, GlassineProgram(part)) && valid;
        if(!depth.use_program_default)
            engine.ControlChange(part, 31U, depth.controller_value);
    }
    return valid;
}

bool StartVoices(Engine& engine, uint8_t voice_count)
{
    bool valid = voice_count == 1U || voice_count == Engine::kVoiceCount;
    for(uint8_t index = 0U; index < voice_count; ++index)
        valid = engine.NoteOn(kNotes[index].part,
                              kNotes[index].note,
                              kNotes[index].velocity)
                && valid;
    return valid;
}

void SetPressure(Engine& engine, uint8_t pressure)
{
    for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
        engine.ChannelPressure(part, pressure);
}

void RenderMeasured(Engine& engine,
                    Measurement& measurement,
                    uint32_t frame_count)
{
    Frame block[kBlockFrames] = {};
    uint32_t remaining = frame_count;
    while(remaining != 0U)
    {
        const std::size_t current
            = std::min<std::size_t>(remaining, kBlockFrames);
        engine.Render(block, current);
        for(std::size_t frame = 0U; frame < current; ++frame)
            Accumulate(block[frame], measurement);
        remaining -= static_cast<uint32_t>(current);
    }
}

uint32_t Cleanup(Engine& engine, Measurement& measurement)
{
    for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
        engine.AllNotesOff(part);

    Frame    block[kBlockFrames] = {};
    uint32_t rendered = 0U;
    while(engine.Diagnostics().active_voices != 0U
          && rendered < kMaximumCleanupFrames)
    {
        engine.Render(block, kBlockFrames);
        for(const Frame& frame : block)
            Accumulate(frame, measurement);
        rendered += kBlockFrames;
    }
    return rendered;
}

Measurement RunFixed(const DepthCase& depth,
                     uint8_t          pressure,
                     uint8_t          voice_count)
{
    Storage storage;
    Engine  engine;
    engine.Init(static_cast<float>(kSampleRate), storage);
    bool valid = Configure(engine, depth);
    SetPressure(engine, pressure);
    valid = StartVoices(engine, voice_count) && valid;

    Measurement measurement;
    measurement.started_voices = engine.Diagnostics().active_voices;
    RenderMeasured(engine, measurement, kMeasurementFrames);
    measurement.maximum_step
        = engine.Diagnostics().maximum_output_step_hold;
    measurement.maximum_boundary_step
        = engine.Diagnostics().maximum_boundary_step_hold;
    measurement.cleanup_frames = Cleanup(engine, measurement);
    measurement.returned_to_zero
        = engine.Diagnostics().active_voices == 0U;
    measurement.valid = valid
                        && measurement.started_voices == voice_count
                        && measurement.nonfinite_samples == 0U
                        && measurement.limiter_samples == 0U
                        && measurement.returned_to_zero;
    return measurement;
}

Measurement RunMoving()
{
    Storage storage;
    Engine  engine;
    engine.Init(static_cast<float>(kSampleRate), storage);
    bool valid = Configure(engine, kDefaultPositive)
                 && StartVoices(engine, Engine::kVoiceCount);

    Measurement measurement;
    measurement.started_voices = engine.Diagnostics().active_voices;
    RenderMeasured(engine, measurement, kSampleRate / 2U);
    engine.ResetStepHolds();
    SetPressure(engine, 127U);
    RenderMeasured(engine, measurement, 3U * kSampleRate / 4U);
    SetPressure(engine, 0U);
    RenderMeasured(engine, measurement, 3U * kSampleRate / 4U);
    measurement.maximum_step
        = engine.Diagnostics().maximum_output_step_hold;
    measurement.maximum_boundary_step
        = engine.Diagnostics().maximum_boundary_step_hold;
    measurement.cleanup_frames = Cleanup(engine, measurement);
    measurement.returned_to_zero
        = engine.Diagnostics().active_voices == 0U;
    measurement.valid = valid
                        && measurement.started_voices == Engine::kVoiceCount
                        && measurement.nonfinite_samples == 0U
                        && measurement.limiter_samples == 0U
                        && measurement.maximum_step <= 0.10f
                        && measurement.maximum_boundary_step <= 0.10f
                        && measurement.returned_to_zero;
    return measurement;
}

bool SameMeasurement(const Measurement& first, const Measurement& second)
{
    return first.square_sum == second.square_sum
           && first.peak == second.peak
           && first.limiter_samples == second.limiter_samples
           && first.nonfinite_samples == second.nonfinite_samples
           && first.sample_count == second.sample_count
           && first.hash == second.hash
           && first.started_voices == second.started_voices
           && first.cleanup_frames == second.cleanup_frames
           && first.maximum_step == second.maximum_step
           && first.maximum_boundary_step
                  == second.maximum_boundary_step
           && first.returned_to_zero == second.returned_to_zero
           && first.valid == second.valid;
}

double Rms(const Measurement& measurement)
{
    return measurement.sample_count != 0U
               ? std::sqrt(measurement.square_sum
                           / static_cast<double>(measurement.sample_count))
               : 0.0;
}

void PrintMeasurement(const char*        name,
                      uint8_t            pressure,
                      uint8_t            voice_count,
                      const Measurement& measurement,
                      bool               deterministic)
{
    std::cout << name
              << " pressure=" << static_cast<unsigned>(pressure)
              << " voices=" << static_cast<unsigned>(voice_count)
              << " peak=" << measurement.peak
              << " rms=" << Rms(measurement)
              << " limiter_samples=" << measurement.limiter_samples
              << " nonfinite_samples=" << measurement.nonfinite_samples
              << " max_step=" << measurement.maximum_step
              << " max_boundary_step="
              << measurement.maximum_boundary_step
              << " cleanup_frames=" << measurement.cleanup_frames
              << " final_zero=" << (measurement.returned_to_zero ? 1 : 0)
              << " hash=0x" << std::hex << measurement.hash << std::dec
              << " deterministic=" << (deterministic ? 1 : 0)
              << " pass="
              << (measurement.valid && deterministic ? 1 : 0) << '\n';
}

int RunSurface()
{
    const DepthCase cases[] = {
        kBaseline,
        kDefaultPositive,
        kNeutral,
        kNegative,
        kMaximumPositive,
    };
    const uint8_t pressures[] = {0U, 127U, 127U, 127U, 127U};
    bool valid = true;
    std::cout << std::fixed << std::setprecision(9);
    for(const uint8_t voice_count : {1U, 8U})
    {
        Measurement rows[5] = {};
        for(std::size_t index = 0U; index < 5U; ++index)
        {
            const Measurement first
                = RunFixed(cases[index], pressures[index], voice_count);
            const Measurement second
                = RunFixed(cases[index], pressures[index], voice_count);
            const bool deterministic = SameMeasurement(first, second);
            rows[index] = first;
            PrintMeasurement(cases[index].name,
                             pressures[index],
                             voice_count,
                             first,
                             deterministic);
            valid = first.valid && deterministic && valid;
        }

        const bool neutral_exact = rows[0].hash == rows[2].hash
                                   && rows[0].square_sum
                                          == rows[2].square_sum
                                   && rows[0].peak == rows[2].peak;
        const bool responsive = rows[1].hash != rows[0].hash
                                && rows[3].hash != rows[0].hash
                                && rows[4].hash != rows[0].hash;
        std::cout << "voices=" << static_cast<unsigned>(voice_count)
                  << " neutral_exact=" << (neutral_exact ? 1 : 0)
                  << " responsive=" << (responsive ? 1 : 0) << '\n';
        valid = neutral_exact && responsive && valid;
    }

    const Measurement moving_first  = RunMoving();
    const Measurement moving_second = RunMoving();
    const bool moving_deterministic
        = SameMeasurement(moving_first, moving_second);
    PrintMeasurement("moving-default",
                     127U,
                     Engine::kVoiceCount,
                     moving_first,
                     moving_deterministic);
    valid = moving_first.valid && moving_deterministic && valid;
    return valid ? EXIT_SUCCESS : EXIT_FAILURE;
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
                  "pressure listener WAV requires packed stereo floats");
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

bool AppendRender(Engine& engine,
                  std::vector<Frame>& output,
                  uint32_t frame_count)
{
    Frame block[kBlockFrames] = {};
    uint32_t remaining = frame_count;
    while(remaining != 0U)
    {
        const std::size_t current
            = std::min<std::size_t>(remaining, kBlockFrames);
        engine.Render(block, current);
        output.insert(output.end(), block, block + current);
        remaining -= static_cast<uint32_t>(current);
    }
    return true;
}

bool AppendCell(std::vector<Frame>& output, const DepthCase& depth)
{
    constexpr FixtureNote chord[] = {
        {0U, 48U, 112U},
        {0U, 55U, 104U},
        {0U, 60U, 118U},
        {0U, 64U, 108U},
    };
    Storage storage;
    Engine  engine;
    engine.Init(static_cast<float>(kSampleRate), storage);
    bool valid = engine.SetProgram(0U, GlassineProgram(0U));
    if(!depth.use_program_default)
        engine.ControlChange(0U, 31U, depth.controller_value);
    for(const auto& note : chord)
        valid = engine.NoteOn(note.part, note.note, note.velocity) && valid;

    valid = AppendRender(engine, output, kSampleRate) && valid;
    engine.ChannelPressure(0U, 127U);
    valid = AppendRender(engine, output, 3U * kSampleRate / 2U) && valid;
    engine.ChannelPressure(0U, 0U);
    valid = AppendRender(engine, output, 3U * kSampleRate / 2U) && valid;
    engine.AllNotesOff(0U);
    const std::size_t tail_start = output.size();
    valid = AppendRender(engine, output, kSampleRate) && valid;
    constexpr uint32_t fade_frames = kSampleRate / 50U;
    for(uint32_t index = 0U; index < fade_frames; ++index)
    {
        const float gain
            = static_cast<float>(fade_frames - 1U - index)
              / static_cast<float>(fade_frames);
        Frame& frame = output[tail_start + kSampleRate - fade_frames + index];
        frame.left *= gain;
        frame.right *= gain;
    }
    output.insert(output.end(), kSampleRate / 2U, Frame {});
    return valid;
}

int RenderListener(const std::string& path)
{
    std::vector<Frame> output(kSampleRate / 2U);
    bool valid = AppendCell(output, kDefaultPositive)
                 && AppendCell(output, kNeutral)
                 && AppendCell(output, kNegative);

    float raw_peak = 0.0f;
    for(const Frame& frame : output)
    {
        valid = std::isfinite(frame.left) && std::isfinite(frame.right)
                && valid;
        raw_peak = std::max(
            raw_peak, std::max(std::fabs(frame.left), std::fabs(frame.right)));
    }
    valid = raw_peak > 0.0f && valid;
    const float normalization = raw_peak > 0.0f ? 0.65f / raw_peak : 0.0f;
    for(Frame& frame : output)
    {
        frame.left *= normalization;
        frame.right *= normalization;
    }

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
              << " order=default-positive,neutral,negative\n";
    return EXIT_SUCCESS;
}

} // namespace

int main(int argc, char** argv)
{
    if(argc == 3 && std::strcmp(argv[1], "render") == 0)
        return RenderListener(argv[2]);
    if(argc != 1)
    {
        std::cerr << "usage: pressure_modulation_probe\n"
                     "       pressure_modulation_probe render OUTPUT.wav\n";
        return EXIT_FAILURE;
    }
    return RunSurface();
}
