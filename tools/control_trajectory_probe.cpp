#include "engine/engine.hpp"

#include <algorithm>
#include <cmath>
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

using Engine      = variasynth::Engine;
using Diagnostics = variasynth::EngineDiagnostics;
using Frame       = variasynth::StereoFrame;
using Storage     = variasynth::EngineStorage;

constexpr uint32_t kSampleRate         = 48000U;
constexpr uint32_t kBlockFrames        = 48U;
constexpr uint32_t kWarmupBlocks       = 500U;
constexpr uint32_t kSlowCycles         = 20U;
constexpr uint32_t kSlowBlocksPerCycle = 100U;
constexpr uint32_t kFastCycles         = 40U;
constexpr uint32_t kFastBlocksPerCycle = 5U;
constexpr uint32_t kTailBlocks         = 500U;
constexpr uint32_t kSlowStartFrame     = kWarmupBlocks * kBlockFrames;
constexpr uint32_t kFastStartFrame
    = (kWarmupBlocks + kSlowCycles * kSlowBlocksPerCycle) * kBlockFrames;
constexpr uint32_t kTailStartFrame
    = kFastStartFrame + kFastCycles * kFastBlocksPerCycle * kBlockFrames;
constexpr uint32_t kTotalFrames
    = kTailStartFrame + kTailBlocks * kBlockFrames;
constexpr uint32_t kAutomationEventCount = kSlowCycles + kFastCycles;

struct FixtureNote
{
    uint8_t part;
    uint8_t note;
    uint8_t velocity;
};

constexpr FixtureNote kFixtureNotes[] = {
    {0U, 48U, 104U},
    {0U, 60U, 104U},
    {1U, 36U, 107U},
    {1U, 43U, 107U},
    {2U, 67U, 110U},
    {2U, 74U, 110U},
    {3U, 72U, 113U},
    {3U, 79U, 113U},
};

static_assert(sizeof(Frame) == 2U * sizeof(float),
              "StereoFrame must contain two packed floats");
static_assert(sizeof(float) == 4U, "probe requires binary32 floats");

struct SignalMetrics
{
    float    peak = 0.0f;
    float    maximum_event_delta = 0.0f;
    float    maximum_other_delta = 0.0f;
    uint32_t event_steps_over_threshold = 0U;
    uint32_t other_steps_over_threshold = 0U;
    uint32_t non_finite_samples = 0U;
};

struct FixtureResult
{
    std::vector<Frame> frames;
    Diagnostics        diagnostics;
};

struct ComparisonResult
{
    uint64_t sample_count = 0U;
    uint64_t different_sample_bits = 0U;
    float    maximum_absolute_error = 0.0f;
    double   rms_error = 0.0;
    uint64_t maximum_error_sample = 0U;
    float    reference_at_maximum = 0.0f;
    float    candidate_at_maximum = 0.0f;
};

uint8_t TriangleValue(uint32_t step, uint32_t offset)
{
    const uint32_t phase = (step + offset) & 0xffU;
    return static_cast<uint8_t>(phase < 128U ? phase : 255U - phase);
}

bool IsAutomationBoundary(uint32_t frame)
{
    if(frame >= kSlowStartFrame && frame < kFastStartFrame)
        return (frame - kSlowStartFrame)
                   % (kSlowBlocksPerCycle * kBlockFrames)
               == 0U;
    if(frame >= kFastStartFrame && frame < kTailStartFrame)
        return (frame - kFastStartFrame)
                   % (kFastBlocksPerCycle * kBlockFrames)
               == 0U;
    return false;
}

bool ConfigurePhasine(Engine& engine)
{
    variasynth::PhasineProgram phasine;
    phasine.parameters.sustain_level = 0.70f;
    phasine.parameters.level         = 0.35f;

    bool valid = true;
    for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
    {
        phasine.parameters.pan
            = -0.60f + static_cast<float>(part) * 0.40f;
        valid = engine.SetProgram(part, variasynth::MakeProgram(phasine))
                && valid;
    }
    return valid;
}

bool ConfigureLevelCatalog(Engine& engine)
{
    variasynth::ModalineProgram modaline;
    modaline.parameters.decay_seconds = 6.0f;
    modaline.parameters.level         = 0.35f;
    modaline.parameters.pan           = -0.60f;

    variasynth::StringlineProgram stringline;
    stringline.parameters.decay_seconds = 8.0f;
    stringline.parameters.level         = 0.35f;
    stringline.parameters.pan           = -0.20f;

    variasynth::PhasineProgram phasine;
    phasine.parameters.sustain_level = 0.70f;
    phasine.parameters.level         = 0.35f;
    phasine.parameters.pan           = 0.20f;

    variasynth::GlassineProgram glassine;
    glassine.parameters.level = 0.35f;
    glassine.parameters.pan   = 0.60f;

    return engine.SetProgram(0U, variasynth::MakeProgram(modaline))
           && engine.SetProgram(1U, variasynth::MakeProgram(stringline))
           && engine.SetProgram(2U, variasynth::MakeProgram(phasine))
           && engine.SetProgram(3U, variasynth::MakeProgram(glassine));
}

bool ConfigureFilterCatalog(Engine& engine)
{
    if(!ConfigureLevelCatalog(engine))
        return false;
    for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
    {
        // Establish an engaged midrange filter before voices start. The
        // fixture can then isolate either live cutoff or live resonance.
        engine.ControlChange(part, 24U, 64U);
        engine.ControlChange(part, 25U, 32U);
    }
    return true;
}

bool ConfigureTrackedFilterCatalog(Engine& engine)
{
    if(!ConfigureFilterCatalog(engine))
        return false;
    const uint8_t tracking_values[] = {127U, 0U, 96U, 32U};
    for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
        engine.ControlChange(part, 14U, tracking_values[part]);
    return true;
}

bool ConfigureCompositionCatalog(Engine& engine)
{
    if(!ConfigureLevelCatalog(engine))
        return false;
    bool valid = true;
    for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
    {
        auto program = engine.PartProgram(part);
        program.output_filter.cutoff_hz = 700.0f + 170.0f * part;
        program.output_filter.resonance = 0.35f;
        program.output_filter.contour_octaves
            = (part & 1U) == 0U ? 2.5f : -2.5f;
        program.output_filter.contour_seconds = 4.0f;
        program.output_filter.bypass          = false;
        valid = engine.SetProgram(part, program) && valid;
    }
    return valid;
}

bool ConfigureMotionCatalog(Engine& engine)
{
    if(!ConfigureLevelCatalog(engine))
        return false;
    engine.ControlChange(0U, 28U, 64U);
    engine.ControlChange(1U, 29U, 64U);
    engine.ControlChange(2U, 30U, 64U);
    return engine.MotionState().TargetConfiguration().mix > 0.0f;
}

void ApplyAutomation(Engine& engine,
                     uint8_t controller,
                     uint32_t step,
                     const char* label)
{
    uint8_t dirty_part_mask = 0U;
    for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
    {
        const bool staged = engine.StageControlChange(
            part,
            controller,
            TriangleValue(step, static_cast<uint32_t>(part) * 37U));
        if(!staged)
        {
            std::cerr << label << " did not request publication\n";
            std::abort();
        }
        dirty_part_mask |= static_cast<uint8_t>(1U << part);
    }
    engine.PublishPartParameterTargets(dirty_part_mask);
}

void ApplyCompositionAutomation(Engine& engine,
                                uint32_t step)
{
    uint8_t dirty_part_mask = 0U;
    for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
    {
        const uint8_t pan = ((step + part) & 1U) == 0U ? 0U : 127U;
        const uint8_t level
            = static_cast<uint8_t>(24U + TriangleValue(
                                            step * 7U,
                                            static_cast<uint32_t>(part)
                                                * 31U)
                                            * 3U / 4U);
        uint8_t cutoff = static_cast<uint8_t>(
            18U + TriangleValue(step * 11U,
                                static_cast<uint32_t>(part) * 43U)
                      * 4U / 5U);
        if(cutoff == 127U)
            cutoff = 126U;
        const uint8_t resonance = TriangleValue(
            step * 13U, static_cast<uint32_t>(part) * 53U);
        const uint8_t controllers[] = {10U, 7U, 24U, 25U};
        const uint8_t values[]      = {pan, level, cutoff, resonance};
        for(std::size_t index = 0U; index < 4U; ++index)
        {
            if(!engine.StageControlChange(
                   part, controllers[index], values[index]))
            {
                std::cerr << "composition control did not request publication\n";
                std::abort();
            }
        }
        dirty_part_mask |= static_cast<uint8_t>(1U << part);
    }
    engine.PublishPartParameterTargets(dirty_part_mask);
}

void ApplyMotionAutomation(Engine& engine, uint32_t step)
{
    for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
    {
        const uint8_t mix = TriangleValue(
            step * 7U, static_cast<uint32_t>(part) * 31U);
        const uint8_t rate = TriangleValue(
            step * 11U, static_cast<uint32_t>(part) * 43U);
        const uint8_t depth = TriangleValue(
            step * 13U, static_cast<uint32_t>(part) * 53U);
        if(engine.StageControlChange(part, 28U, mix)
           || engine.StageControlChange(part, 29U, rate)
           || engine.StageControlChange(part, 30U, depth))
        {
            std::cerr << "global motion requested a Part publication\n";
            std::abort();
        }
    }
    engine.PublishPartParameterTargets(0x00U);
}

void ApplyResponseAutomation(Engine& engine, uint32_t step)
{
    for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
    {
        const uint8_t value = TriangleValue(
            step * 17U, static_cast<uint32_t>(part) * 43U);
        if(engine.StageControlChange(part, 15U, value))
        {
            std::cerr << "next-strike filter response requested publication\n";
            std::abort();
        }
    }
    engine.PublishPartParameterTargets(0x00U);
}

using ConfigureFixture = bool (*)(Engine&);

FixtureResult RenderAutomatedFixture(ConfigureFixture configure,
                                     uint8_t          controller,
                                     const char*      label)
{
    Storage storage;
    Engine  engine;
    engine.Init(static_cast<float>(kSampleRate), storage);
    if(!configure(engine))
    {
        std::cerr << "could not configure " << label
                  << " trajectory fixture\n";
        std::abort();
    }
    for(const auto& note : kFixtureNotes)
    {
        if(!engine.NoteOn(note.part, note.note, note.velocity))
        {
            std::cerr << "could not start " << label
                      << " trajectory fixture\n";
            std::abort();
        }
    }

    FixtureResult result;
    result.frames.reserve(kTotalFrames);
    Frame block[kBlockFrames] = {};

    auto render_blocks = [&](uint32_t block_count) {
        for(uint32_t block_index = 0U; block_index < block_count;
            ++block_index)
        {
            engine.Render(block, kBlockFrames);
            result.frames.insert(
                result.frames.end(), block, block + kBlockFrames);
        }
    };

    render_blocks(kWarmupBlocks);
    uint32_t automation_step = 0U;
    for(uint32_t cycle = 0U; cycle < kSlowCycles; ++cycle)
    {
        ApplyAutomation(engine, controller, automation_step++, label);
        render_blocks(kSlowBlocksPerCycle);
    }
    for(uint32_t cycle = 0U; cycle < kFastCycles; ++cycle)
    {
        ApplyAutomation(engine, controller, automation_step++, label);
        render_blocks(kFastBlocksPerCycle);
    }
    render_blocks(kTailBlocks);

    result.diagnostics = engine.Diagnostics();
    return result;
}

FixtureResult RenderFixture()
{
    return RenderAutomatedFixture(ConfigurePhasine, 16U, "Phasine CC 16");
}

FixtureResult RenderLevelFixture()
{
    return RenderAutomatedFixture(
        ConfigureLevelCatalog, 7U, "catalog CC 7");
}

FixtureResult RenderPanFixture()
{
    return RenderAutomatedFixture(
        ConfigureLevelCatalog, 10U, "catalog CC 10");
}

FixtureResult RenderFilterCutoffFixture()
{
    return RenderAutomatedFixture(
        ConfigureFilterCatalog, 24U, "catalog CC 24");
}

FixtureResult RenderFilterResonanceFixture()
{
    return RenderAutomatedFixture(
        ConfigureFilterCatalog, 25U, "catalog CC 25");
}

FixtureResult RenderTrackedFilterCutoffFixture()
{
    return RenderAutomatedFixture(
        ConfigureTrackedFilterCatalog, 24U, "tracked catalog CC 24");
}

FixtureResult RenderTrackedFilterResonanceFixture()
{
    return RenderAutomatedFixture(
        ConfigureTrackedFilterCatalog, 25U, "tracked catalog CC 25");
}

FixtureResult RenderResponseFixture(uint8_t response_value,
                                    bool    automate_response)
{
    Storage storage;
    Engine  engine;
    engine.Init(static_cast<float>(kSampleRate), storage);
    if(!ConfigureFilterCatalog(engine))
    {
        std::cerr << "could not configure filter-response trajectory fixture\n";
        std::abort();
    }
    for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
        engine.ControlChange(part, 15U, response_value);
    for(const auto& note : kFixtureNotes)
    {
        if(!engine.NoteOn(note.part, note.note, note.velocity))
        {
            std::cerr << "could not start filter-response trajectory fixture\n";
            std::abort();
        }
    }

    FixtureResult result;
    result.frames.reserve(kTotalFrames);
    Frame block[kBlockFrames] = {};
    const auto render_blocks = [&](uint32_t block_count) {
        for(uint32_t block_index = 0U; block_index < block_count;
            ++block_index)
        {
            engine.Render(block, kBlockFrames);
            result.frames.insert(
                result.frames.end(), block, block + kBlockFrames);
        }
    };

    render_blocks(kWarmupBlocks);
    uint32_t automation_step = 0U;
    for(uint32_t cycle = 0U; cycle < kSlowCycles; ++cycle)
    {
        if(automate_response)
            ApplyResponseAutomation(engine, automation_step);
        ++automation_step;
        render_blocks(kSlowBlocksPerCycle);
    }
    for(uint32_t cycle = 0U; cycle < kFastCycles; ++cycle)
    {
        if(automate_response)
            ApplyResponseAutomation(engine, automation_step);
        ++automation_step;
        render_blocks(kFastBlocksPerCycle);
    }
    render_blocks(kTailBlocks);

    result.diagnostics = engine.Diagnostics();
    return result;
}

FixtureResult RenderCompositionFixture()
{
    Storage storage;
    Engine  engine;
    engine.Init(static_cast<float>(kSampleRate), storage);
    if(!ConfigureCompositionCatalog(engine))
    {
        std::cerr << "could not configure composed trajectory fixture\n";
        std::abort();
    }
    for(const auto& note : kFixtureNotes)
    {
        if(!engine.NoteOn(note.part, note.note, note.velocity))
        {
            std::cerr << "could not start composed trajectory fixture\n";
            std::abort();
        }
    }

    FixtureResult result;
    result.frames.reserve(kTotalFrames);
    Frame block[kBlockFrames] = {};
    const auto render_blocks = [&](uint32_t block_count) {
        for(uint32_t block_index = 0U; block_index < block_count;
            ++block_index)
        {
            engine.Render(block, kBlockFrames);
            result.frames.insert(
                result.frames.end(), block, block + kBlockFrames);
        }
    };

    render_blocks(kWarmupBlocks);
    uint32_t automation_step = 0U;
    for(uint32_t cycle = 0U; cycle < kSlowCycles; ++cycle)
    {
        ApplyCompositionAutomation(engine, automation_step++);
        render_blocks(kSlowBlocksPerCycle);
    }
    for(uint32_t cycle = 0U; cycle < kFastCycles; ++cycle)
    {
        ApplyCompositionAutomation(engine, automation_step++);
        render_blocks(kFastBlocksPerCycle);
    }
    render_blocks(kTailBlocks);

    result.diagnostics = engine.Diagnostics();
    return result;
}

FixtureResult RenderMotionFixture()
{
    Storage storage;
    Engine  engine;
    engine.Init(static_cast<float>(kSampleRate), storage);
    if(!ConfigureMotionCatalog(engine))
    {
        std::cerr << "could not configure stereo-motion trajectory fixture\n";
        std::abort();
    }
    for(const auto& note : kFixtureNotes)
    {
        if(!engine.NoteOn(note.part, note.note, note.velocity))
        {
            std::cerr << "could not start stereo-motion trajectory fixture\n";
            std::abort();
        }
    }

    FixtureResult result;
    result.frames.reserve(kTotalFrames);
    Frame block[kBlockFrames] = {};
    const auto render_blocks = [&](uint32_t block_count) {
        for(uint32_t block_index = 0U; block_index < block_count;
            ++block_index)
        {
            engine.Render(block, kBlockFrames);
            result.frames.insert(
                result.frames.end(), block, block + kBlockFrames);
        }
    };

    render_blocks(kWarmupBlocks);
    uint32_t automation_step = 0U;
    for(uint32_t cycle = 0U; cycle < kSlowCycles; ++cycle)
    {
        ApplyMotionAutomation(engine, automation_step++);
        render_blocks(kSlowBlocksPerCycle);
    }
    for(uint32_t cycle = 0U; cycle < kFastCycles; ++cycle)
    {
        ApplyMotionAutomation(engine, automation_step++);
        render_blocks(kFastBlocksPerCycle);
    }
    render_blocks(kTailBlocks);

    result.diagnostics = engine.Diagnostics();
    return result;
}

SignalMetrics MeasureSignal(
    const std::vector<Frame>& frames)
{
    SignalMetrics metrics;
    for(std::size_t index = 0U; index < frames.size(); ++index)
    {
        const auto& frame = frames[index];
        const float channels[] = {frame.left, frame.right};
        for(const float sample : channels)
        {
            if(!std::isfinite(sample))
            {
                ++metrics.non_finite_samples;
                continue;
            }
            metrics.peak = std::max(metrics.peak, std::fabs(sample));
        }

        if(index == 0U)
            continue;
        const auto& previous = frames[index - 1U];
        const float delta = std::max(
            std::fabs(frame.left - previous.left),
            std::fabs(frame.right - previous.right));
        if(IsAutomationBoundary(static_cast<uint32_t>(index)))
        {
            metrics.maximum_event_delta
                = std::max(metrics.maximum_event_delta, delta);
            if(delta > 0.10f)
                ++metrics.event_steps_over_threshold;
        }
        else
        {
            metrics.maximum_other_delta
                = std::max(metrics.maximum_other_delta, delta);
            if(delta > 0.10f)
                ++metrics.other_steps_over_threshold;
        }
    }
    return metrics;
}

uint32_t FloatBits(float value)
{
    uint32_t bits = 0U;
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

float BitsFloat(uint32_t bits)
{
    float value = 0.0f;
    std::memcpy(&value, &bits, sizeof(value));
    return value;
}

void WriteU16(std::ostream& stream, uint16_t value)
{
    const uint8_t bytes[] = {
        static_cast<uint8_t>(value),
        static_cast<uint8_t>(value >> 8U),
    };
    stream.write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
}

void WriteU32(std::ostream& stream, uint32_t value)
{
    const uint8_t bytes[] = {
        static_cast<uint8_t>(value),
        static_cast<uint8_t>(value >> 8U),
        static_cast<uint8_t>(value >> 16U),
        static_cast<uint8_t>(value >> 24U),
    };
    stream.write(reinterpret_cast<const char*>(bytes), sizeof(bytes));
}

bool ReadU16(std::istream& stream, uint16_t& value)
{
    uint8_t bytes[2] = {};
    stream.read(reinterpret_cast<char*>(bytes), sizeof(bytes));
    if(!stream)
        return false;
    value = static_cast<uint16_t>(bytes[0])
            | static_cast<uint16_t>(static_cast<uint16_t>(bytes[1]) << 8U);
    return true;
}

bool ReadU32(std::istream& stream, uint32_t& value)
{
    uint8_t bytes[4] = {};
    stream.read(reinterpret_cast<char*>(bytes), sizeof(bytes));
    if(!stream)
        return false;
    value = static_cast<uint32_t>(bytes[0])
            | (static_cast<uint32_t>(bytes[1]) << 8U)
            | (static_cast<uint32_t>(bytes[2]) << 16U)
            | (static_cast<uint32_t>(bytes[3]) << 24U);
    return true;
}

bool WriteFloatWav(
    const std::string& path,
    const std::vector<Frame>& frames)
{
    const uint64_t data_size_64
        = static_cast<uint64_t>(frames.size()) * 2U * sizeof(float);
    if(data_size_64 > std::numeric_limits<uint32_t>::max() - 36U)
        return false;

    std::ofstream stream(path, std::ios::binary);
    if(!stream)
        return false;

    const uint32_t data_size = static_cast<uint32_t>(data_size_64);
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
    for(const auto& frame : frames)
    {
        WriteU32(stream, FloatBits(frame.left));
        WriteU32(stream, FloatBits(frame.right));
    }
    // Buffered bytes reach the file only on flush; a full disk must
    // not be reported as a written file.
    stream.flush();
    return static_cast<bool>(stream);
}

bool ReadTag(std::istream& stream, const char* expected)
{
    char tag[4] = {};
    stream.read(tag, sizeof(tag));
    return stream && std::memcmp(tag, expected, sizeof(tag)) == 0;
}

bool ReadFloatWav(
    const std::string& path,
    std::vector<Frame>& frames)
{
    std::ifstream stream(path, std::ios::binary);
    if(!stream)
        return false;

    uint32_t riff_size = 0U;
    uint32_t fmt_size = 0U;
    uint16_t format = 0U;
    uint16_t channels = 0U;
    uint32_t sample_rate = 0U;
    uint32_t byte_rate = 0U;
    uint16_t block_align = 0U;
    uint16_t bits_per_sample = 0U;
    uint32_t data_size = 0U;
    if(!ReadTag(stream, "RIFF") || !ReadU32(stream, riff_size)
       || !ReadTag(stream, "WAVE") || !ReadTag(stream, "fmt ")
       || !ReadU32(stream, fmt_size) || !ReadU16(stream, format)
       || !ReadU16(stream, channels) || !ReadU32(stream, sample_rate)
       || !ReadU32(stream, byte_rate) || !ReadU16(stream, block_align)
       || !ReadU16(stream, bits_per_sample) || !ReadTag(stream, "data")
       || !ReadU32(stream, data_size))
        return false;

    if(fmt_size != 16U || format != 3U || channels != 2U
       || sample_rate != kSampleRate
       || byte_rate != kSampleRate * 2U * sizeof(float)
       || block_align != 2U * sizeof(float) || bits_per_sample != 32U
       || data_size % (2U * sizeof(float)) != 0U
       || riff_size != 36U + data_size)
        return false;

    // The header's size is a claim. Check it against the bytes that are
    // actually present before reserving memory for it.
    const std::streamoff data_start = stream.tellg();
    stream.seekg(0, std::ios::end);
    const std::streamoff file_end = stream.tellg();
    stream.seekg(data_start);
    if(!stream || data_start < 0 || file_end < data_start
       || static_cast<uint64_t>(file_end - data_start) < data_size)
        return false;

    const std::size_t frame_count
        = data_size / (2U * sizeof(float));
    frames.resize(frame_count);
    for(auto& frame : frames)
    {
        uint32_t left = 0U;
        uint32_t right = 0U;
        if(!ReadU32(stream, left) || !ReadU32(stream, right))
            return false;
        frame.left = BitsFloat(left);
        frame.right = BitsFloat(right);
    }
    return stream.peek() == std::char_traits<char>::eof();
}

ComparisonResult Compare(
    const std::vector<Frame>& reference,
    const std::vector<Frame>& candidate)
{
    ComparisonResult result;
    if(reference.size() != candidate.size())
        return result;

    long double sum_squared_error = 0.0L;
    for(std::size_t frame = 0U; frame < reference.size(); ++frame)
    {
        const float reference_samples[] = {
            reference[frame].left,
            reference[frame].right,
        };
        const float candidate_samples[] = {
            candidate[frame].left,
            candidate[frame].right,
        };
        for(uint8_t channel = 0U; channel < 2U; ++channel)
        {
            const uint64_t sample = frame * 2U + channel;
            const float reference_value = reference_samples[channel];
            const float candidate_value = candidate_samples[channel];
            if(FloatBits(reference_value) != FloatBits(candidate_value))
                ++result.different_sample_bits;
            const float error
                = std::fabs(candidate_value - reference_value);
            sum_squared_error
                += static_cast<long double>(error)
                   * static_cast<long double>(error);
            if(error > result.maximum_absolute_error)
            {
                result.maximum_absolute_error = error;
                result.maximum_error_sample = sample;
                result.reference_at_maximum = reference_value;
                result.candidate_at_maximum = candidate_value;
            }
        }
    }
    result.sample_count = reference.size() * 2U;
    if(result.sample_count != 0U)
    {
        result.rms_error = std::sqrt(
            static_cast<double>(sum_squared_error / result.sample_count));
    }
    return result;
}

void PrintSignal(const char* label, const SignalMetrics& metrics)
{
    std::cout << label << " peak: " << metrics.peak << '\n'
              << label << " event-boundary delta: "
              << metrics.maximum_event_delta << '\n'
              << label << " maximum other delta: "
              << metrics.maximum_other_delta << '\n'
              << label << " steps >0.10 event/other: "
              << metrics.event_steps_over_threshold << " / "
              << metrics.other_steps_over_threshold << '\n'
              << label << " non-finite samples: "
              << metrics.non_finite_samples << '\n';
}

bool ValidFixture(const FixtureResult& result)
{
    const SignalMetrics metrics = MeasureSignal(result.frames);
    return result.frames.size() == kTotalFrames
           && result.diagnostics.active_voices
                  == Engine::kVoiceCount
           && result.diagnostics.rendered_frames == kTotalFrames
           && result.diagnostics.note_on_count
                  == Engine::kVoiceCount
           && result.diagnostics.stolen_voice_count == 0U
           && metrics.non_finite_samples == 0U && metrics.peak > 0.01f
           && metrics.peak <= 1.0f;
}

int RenderCommand(const std::string& output_path)
{
    const FixtureResult result = RenderFixture();
    if(!ValidFixture(result) || !WriteFloatWav(output_path, result.frames))
    {
        std::cerr << "could not render fixture to " << output_path << '\n';
        return EXIT_FAILURE;
    }

    std::cout << std::fixed << std::setprecision(9)
              << "wrote " << output_path << '\n'
              << "frames: " << result.frames.size() << '\n'
              << "automation events: " << kAutomationEventCount << '\n'
              << "active voices: " << result.diagnostics.active_voices
              << '\n';
    PrintSignal("render", MeasureSignal(result.frames));
    return EXIT_SUCCESS;
}

int CompareCommand(
    const std::string& reference_path,
    const std::string& candidate_path)
{
    std::vector<Frame> reference;
    std::vector<Frame> candidate;
    if(!ReadFloatWav(reference_path, reference)
       || !ReadFloatWav(candidate_path, candidate)
       || reference.size() != kTotalFrames
       || candidate.size() != kTotalFrames)
    {
        std::cerr << "artifacts do not match the control-trajectory fixture\n";
        return EXIT_FAILURE;
    }

    const ComparisonResult comparison = Compare(reference, candidate);
    std::cout << std::fixed << std::setprecision(12)
              << "samples: " << comparison.sample_count << '\n'
              << "different sample bits: "
              << comparison.different_sample_bits << '\n'
              << "maximum absolute error: "
              << comparison.maximum_absolute_error << '\n'
              << "RMS error: " << comparison.rms_error << '\n'
              << "maximum-error frame/channel: "
              << comparison.maximum_error_sample / 2U << " / "
              << comparison.maximum_error_sample % 2U << '\n'
              << "reference/candidate at maximum: "
              << comparison.reference_at_maximum << " / "
              << comparison.candidate_at_maximum << '\n';
    PrintSignal("reference", MeasureSignal(reference));
    PrintSignal("candidate", MeasureSignal(candidate));
    return EXIT_SUCCESS;
}

int SelfTest()
{
    const FixtureResult first = RenderFixture();
    const FixtureResult second = RenderFixture();
    if(!ValidFixture(first) || !ValidFixture(second))
    {
        std::cerr << "fixture invariant failed\n";
        return EXIT_FAILURE;
    }

    const ComparisonResult comparison = Compare(first.frames, second.frames);
    if(comparison.sample_count != kTotalFrames * 2U
       || comparison.different_sample_bits != 0U
       || comparison.maximum_absolute_error != 0.0f
       || comparison.rms_error != 0.0)
    {
        std::cerr << "fixture is not bit-reproducible in one process\n";
        return EXIT_FAILURE;
    }

    const FixtureResult first_level  = RenderLevelFixture();
    const FixtureResult second_level = RenderLevelFixture();
    if(!ValidFixture(first_level) || !ValidFixture(second_level))
    {
        std::cerr << "catalog CC 7 fixture invariant failed\n";
        return EXIT_FAILURE;
    }

    const FixtureResult first_pan  = RenderPanFixture();
    const FixtureResult second_pan = RenderPanFixture();
    if(!ValidFixture(first_pan) || !ValidFixture(second_pan))
    {
        std::cerr << "catalog CC 10 fixture invariant failed\n";
        return EXIT_FAILURE;
    }
    const ComparisonResult pan_comparison
        = Compare(first_pan.frames, second_pan.frames);
    const SignalMetrics pan_metrics = MeasureSignal(first_pan.frames);
    if(pan_comparison.sample_count != kTotalFrames * 2U
       || pan_comparison.different_sample_bits != 0U
       || pan_comparison.maximum_absolute_error != 0.0f
       || pan_comparison.rms_error != 0.0
       || pan_metrics.event_steps_over_threshold != 0U)
    {
        std::cerr << "catalog CC 10 fixture failed determinism or step bound\n";
        return EXIT_FAILURE;
    }
    const ComparisonResult level_comparison
        = Compare(first_level.frames, second_level.frames);
    if(level_comparison.sample_count != kTotalFrames * 2U
       || level_comparison.different_sample_bits != 0U
       || level_comparison.maximum_absolute_error != 0.0f
       || level_comparison.rms_error != 0.0)
    {
        std::cerr << "catalog CC 7 fixture is not bit-reproducible\n";
        return EXIT_FAILURE;
    }

    const FixtureResult first_cutoff  = RenderFilterCutoffFixture();
    const FixtureResult second_cutoff = RenderFilterCutoffFixture();
    if(!ValidFixture(first_cutoff) || !ValidFixture(second_cutoff))
    {
        std::cerr << "catalog CC 24 fixture invariant failed\n";
        return EXIT_FAILURE;
    }
    const ComparisonResult cutoff_comparison
        = Compare(first_cutoff.frames, second_cutoff.frames);
    if(cutoff_comparison.sample_count != kTotalFrames * 2U
       || cutoff_comparison.different_sample_bits != 0U
       || cutoff_comparison.maximum_absolute_error != 0.0f
       || cutoff_comparison.rms_error != 0.0)
    {
        std::cerr << "catalog CC 24 fixture is not bit-reproducible\n";
        return EXIT_FAILURE;
    }

    const FixtureResult first_resonance  = RenderFilterResonanceFixture();
    const FixtureResult second_resonance = RenderFilterResonanceFixture();
    if(!ValidFixture(first_resonance) || !ValidFixture(second_resonance))
    {
        std::cerr << "catalog CC 25 fixture invariant failed\n";
        return EXIT_FAILURE;
    }
    const ComparisonResult resonance_comparison
        = Compare(first_resonance.frames, second_resonance.frames);
    if(resonance_comparison.sample_count != kTotalFrames * 2U
       || resonance_comparison.different_sample_bits != 0U
       || resonance_comparison.maximum_absolute_error != 0.0f
       || resonance_comparison.rms_error != 0.0)
    {
        std::cerr << "catalog CC 25 fixture is not bit-reproducible\n";
        return EXIT_FAILURE;
    }

    const FixtureResult first_tracked_cutoff
        = RenderTrackedFilterCutoffFixture();
    const FixtureResult second_tracked_cutoff
        = RenderTrackedFilterCutoffFixture();
    if(!ValidFixture(first_tracked_cutoff)
       || !ValidFixture(second_tracked_cutoff))
    {
        std::cerr << "tracked catalog CC 24 fixture invariant failed\n";
        return EXIT_FAILURE;
    }
    const ComparisonResult tracked_cutoff_comparison
        = Compare(first_tracked_cutoff.frames,
                  second_tracked_cutoff.frames);
    const SignalMetrics tracked_cutoff_metrics
        = MeasureSignal(first_tracked_cutoff.frames);
    if(tracked_cutoff_comparison.sample_count != kTotalFrames * 2U
       || tracked_cutoff_comparison.different_sample_bits != 0U
       || tracked_cutoff_comparison.maximum_absolute_error != 0.0f
       || tracked_cutoff_comparison.rms_error != 0.0
       || tracked_cutoff_metrics.event_steps_over_threshold != 0U)
    {
        std::cerr << "tracked catalog CC 24 fixture failed determinism or step bound\n";
        return EXIT_FAILURE;
    }

    const FixtureResult first_tracked_resonance
        = RenderTrackedFilterResonanceFixture();
    const FixtureResult second_tracked_resonance
        = RenderTrackedFilterResonanceFixture();
    if(!ValidFixture(first_tracked_resonance)
       || !ValidFixture(second_tracked_resonance))
    {
        std::cerr << "tracked catalog CC 25 fixture invariant failed\n";
        return EXIT_FAILURE;
    }
    const ComparisonResult tracked_resonance_comparison
        = Compare(first_tracked_resonance.frames,
                  second_tracked_resonance.frames);
    const SignalMetrics tracked_resonance_metrics
        = MeasureSignal(first_tracked_resonance.frames);
    if(tracked_resonance_comparison.sample_count != kTotalFrames * 2U
       || tracked_resonance_comparison.different_sample_bits != 0U
       || tracked_resonance_comparison.maximum_absolute_error != 0.0f
       || tracked_resonance_comparison.rms_error != 0.0
       || tracked_resonance_metrics.event_steps_over_threshold != 0U)
    {
        std::cerr << "tracked catalog CC 25 fixture failed determinism or step bound\n";
        return EXIT_FAILURE;
    }

    const FixtureResult first_composed  = RenderCompositionFixture();
    const FixtureResult second_composed = RenderCompositionFixture();
    if(!ValidFixture(first_composed) || !ValidFixture(second_composed))
    {
        std::cerr << "composed pan/level/filter fixture invariant failed\n";
        return EXIT_FAILURE;
    }

    const FixtureResult response_low
        = RenderResponseFixture(0U, false);
    const FixtureResult response_automated
        = RenderResponseFixture(0U, true);
    const FixtureResult response_band_first
        = RenderResponseFixture(64U, false);
    const FixtureResult response_band_second
        = RenderResponseFixture(64U, false);
    const FixtureResult response_high
        = RenderResponseFixture(127U, false);
    if(!ValidFixture(response_low) || !ValidFixture(response_automated)
       || !ValidFixture(response_band_first)
       || !ValidFixture(response_band_second)
       || !ValidFixture(response_high))
    {
        std::cerr << "filter-response trajectory fixture invariant failed\n";
        return EXIT_FAILURE;
    }
    const ComparisonResult response_ownership
        = Compare(response_low.frames, response_automated.frames);
    const ComparisonResult response_determinism
        = Compare(response_band_first.frames, response_band_second.frames);
    const ComparisonResult low_band
        = Compare(response_low.frames, response_band_first.frames);
    const ComparisonResult band_high
        = Compare(response_band_first.frames, response_high.frames);
    const SignalMetrics response_metrics
        = MeasureSignal(response_automated.frames);
    if(response_ownership.different_sample_bits != 0U
       || response_ownership.maximum_absolute_error != 0.0f
       || response_ownership.rms_error != 0.0
       || response_determinism.different_sample_bits != 0U
       || response_determinism.maximum_absolute_error != 0.0f
       || response_determinism.rms_error != 0.0
       || low_band.different_sample_bits == 0U
       || band_high.different_sample_bits == 0U
       || response_metrics.event_steps_over_threshold != 0U)
    {
        std::cerr << "filter-response trajectory failed ownership, determinism, spectral distinction, or step bound\n";
        return EXIT_FAILURE;
    }
    const ComparisonResult composition_comparison
        = Compare(first_composed.frames, second_composed.frames);
    const SignalMetrics composition_metrics
        = MeasureSignal(first_composed.frames);
    if(composition_comparison.sample_count != kTotalFrames * 2U
       || composition_comparison.different_sample_bits != 0U
       || composition_comparison.maximum_absolute_error != 0.0f
       || composition_comparison.rms_error != 0.0
       || composition_metrics.event_steps_over_threshold != 0U)
    {
        std::cerr << "composed pan/level/filter fixture failed determinism or step bound\n";
        return EXIT_FAILURE;
    }

    const FixtureResult first_motion  = RenderMotionFixture();
    const FixtureResult second_motion = RenderMotionFixture();
    if(!ValidFixture(first_motion) || !ValidFixture(second_motion))
    {
        std::cerr << "stereo-motion trajectory fixture invariant failed\n";
        return EXIT_FAILURE;
    }
    const ComparisonResult motion_comparison
        = Compare(first_motion.frames, second_motion.frames);
    const SignalMetrics motion_metrics = MeasureSignal(first_motion.frames);
    if(motion_comparison.sample_count != kTotalFrames * 2U
       || motion_comparison.different_sample_bits != 0U
       || motion_comparison.maximum_absolute_error != 0.0f
       || motion_comparison.rms_error != 0.0
       || motion_metrics.event_steps_over_threshold != 0U
       || first_motion.diagnostics.stereo_motion_publication_count
              != 3U + kAutomationEventCount)
    {
        std::cerr << "stereo-motion fixture failed publication, determinism, or step bound\n";
        return EXIT_FAILURE;
    }

    PrintSignal("stereo motion", motion_metrics);

    PrintSignal("tracked cutoff", tracked_cutoff_metrics);
    PrintSignal("tracked resonance", tracked_resonance_metrics);
    PrintSignal("next-strike response", response_metrics);

    std::cout << "Phasine CC 16 and catalog CC 7/10/24/25 trajectory "
                 "including tracked CC 24/25, "
                 "next-strike CC 15 response ownership, "
                 "plus composed pan/level/filter/contour "
                 "and global stereo-motion fixtures self-test passed\n";
    return EXIT_SUCCESS;
}

} // namespace

int main(int argc, char** argv)
{
    if(argc == 2 && std::strcmp(argv[1], "--self-test") == 0)
        return SelfTest();
    if(argc == 3 && std::strcmp(argv[1], "render") == 0)
        return RenderCommand(argv[2]);
    if(argc == 4 && std::strcmp(argv[1], "compare") == 0)
        return CompareCommand(argv[2], argv[3]);

    std::cerr
        << "usage: control_trajectory_probe render OUTPUT.wav\n"
           "       control_trajectory_probe compare REFERENCE.wav CANDIDATE.wav\n"
           "       control_trajectory_probe --self-test\n";
    return EXIT_FAILURE;
}
