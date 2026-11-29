#include "engine/engine.hpp"
#include "engine/structure_selection.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>

namespace
{

constexpr uint32_t    kSampleRate      = 48000U;
constexpr std::size_t kBlockFrames     = 48U;
constexpr uint32_t    kLeadFrames      = kSampleRate / 4U;
constexpr uint32_t    kHoldFrames      = kSampleRate * 8U;
constexpr uint32_t    kCleanupFrames   = kSampleRate * 2U;
constexpr float       kLimiterThreshold = 0.92f;

using Engine  = variasynth::Engine;
using Frame   = variasynth::StereoFrame;
using Storage = variasynth::EngineStorage;

struct FixtureNote
{
    uint8_t part;
    uint8_t note;
    uint8_t velocity;
};

constexpr FixtureNote kFixtureNotes[] = {
    {0U, 48U, 104U},
    {1U, 36U, 107U},
    {2U, 67U, 110U},
    {3U, 72U, 113U},
    {0U, 60U, 104U},
    {1U, 43U, 107U},
    {2U, 74U, 110U},
    {3U, 79U, 113U},
};

struct ChannelStats
{
    double   square_sum            = 0.0;
    float    peak                  = 0.0f;
    uint64_t samples_over_limiter  = 0U;
    uint64_t nonfinite_samples     = 0U;
};

struct RenderStats
{
    ChannelStats left;
    ChannelStats right;
    uint64_t     frames = 0U;
};

struct FixtureResult
{
    ChannelStats left;
    ChannelStats right;
    double       rms_left          = 0.0;
    double       rms_right         = 0.0;
    bool         reached_eight     = false;
    bool         selected_structure = false;
    bool         returned_to_zero  = false;
    bool         valid             = false;
};

enum class FilterFixture
{
    Dry,
    Stable,
    PositiveContour,
    NegativeContour,
};

enum class PanFixture
{
    Center,
    HardLeft,
    HardRight,
    Moving,
};

enum class MotionFixture
{
    Dry,
    Midpoint,
    Maximum,
};

enum class TrackingFixture
{
    Neutral,
    Positive,
    Negative,
};

constexpr variasynth::StructureId kMixedStructures[] = {
    variasynth::StructureId::Modaline,
    variasynth::StructureId::Stringline,
    variasynth::StructureId::Phasine,
    variasynth::StructureId::Glassine,
};

const char* FixtureName(FilterFixture fixture)
{
    switch(fixture)
    {
        case FilterFixture::Dry: return "dry";
        case FilterFixture::Stable: return "filtered";
        case FilterFixture::PositiveContour: return "positive-contour";
        case FilterFixture::NegativeContour: return "negative-contour";
    }
    return "unknown";
}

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

const char* PanName(PanFixture fixture)
{
    switch(fixture)
    {
        case PanFixture::Center: return "center";
        case PanFixture::HardLeft: return "hard-left";
        case PanFixture::HardRight: return "hard-right";
        case PanFixture::Moving: return "moving";
    }
    return "unknown";
}

const char* MotionName(MotionFixture fixture)
{
    switch(fixture)
    {
        case MotionFixture::Dry: return "motion-dry";
        case MotionFixture::Midpoint: return "motion-midpoint";
        case MotionFixture::Maximum: return "motion-maximum";
    }
    return "motion-unknown";
}

const char* TrackingName(TrackingFixture fixture)
{
    switch(fixture)
    {
        case TrackingFixture::Neutral: return "tracking-neutral";
        case TrackingFixture::Positive: return "tracking-positive";
        case TrackingFixture::Negative: return "tracking-negative";
    }
    return "tracking-unknown";
}

void Accumulate(float sample, ChannelStats& stats)
{
    if(!std::isfinite(sample))
    {
        ++stats.nonfinite_samples;
        return;
    }

    const float magnitude = std::fabs(sample);
    stats.peak             = std::max(stats.peak, magnitude);
    stats.square_sum
        += static_cast<double>(sample) * static_cast<double>(sample);
    if(magnitude > kLimiterThreshold)
        ++stats.samples_over_limiter;
}

void RenderFrames(Engine& engine, uint32_t frame_count, RenderStats* stats)
{
    Frame block[kBlockFrames] = {};
    while(frame_count != 0U)
    {
        const std::size_t current
            = std::min<std::size_t>(frame_count, kBlockFrames);
        engine.Render(block, current);
        if(stats != nullptr)
        {
            for(std::size_t frame = 0U; frame < current; ++frame)
            {
                Accumulate(block[frame].left, stats->left);
                Accumulate(block[frame].right, stats->right);
            }
            stats->frames += current;
        }
        frame_count -= static_cast<uint32_t>(current);
    }
}

double Rms(const ChannelStats& stats, uint64_t frames)
{
    return frames == 0U
               ? 0.0
               : std::sqrt(stats.square_sum / static_cast<double>(frames));
}

FixtureResult RunFixture(variasynth::StructureId structure,
                         FilterFixture           fixture,
                         PanFixture pan_fixture = PanFixture::Center,
                         MotionFixture motion_fixture = MotionFixture::Dry,
                         bool mixed_catalog = false,
                         TrackingFixture tracking_fixture
                         = TrackingFixture::Neutral,
                         uint8_t response_value = 0U,
                         uint8_t resonance_value = 127U)
{
    Storage storage;
    Engine  engine;
    engine.Init(static_cast<float>(kSampleRate), storage);
    bool valid = true;

    for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
    {
        const variasynth::StructureId selected
            = mixed_catalog ? kMixedStructures[part] : structure;
        engine.ControlChange(
            part,
            variasynth::kStructureSelectController,
            variasynth::RepresentativeMidiSelection(selected));
        if(pan_fixture == PanFixture::HardLeft
           || pan_fixture == PanFixture::Moving)
            engine.ControlChange(part, 10U, 0U);
        else if(pan_fixture == PanFixture::HardRight)
            engine.ControlChange(part, 10U, 127U);
        if(fixture == FilterFixture::Stable)
        {
            engine.ControlChange(part, 15U, response_value);
            engine.ControlChange(part, 25U, resonance_value);
            engine.ControlChange(part, 24U, 80U);
        }
        else if(fixture == FilterFixture::PositiveContour
                || fixture == FilterFixture::NegativeContour)
        {
            auto program = engine.PartProgram(part);
            const bool positive
                = fixture == FilterFixture::PositiveContour;
            program.output_filter.cutoff_hz
                = positive ? 500.0f : 4000.0f;
            program.output_filter.resonance       = 0.5f;
            program.output_filter.contour_octaves
                = positive ? 3.0f : -3.0f;
            program.output_filter.contour_seconds = 4.0f;
            program.output_filter.bypass          = false;
            valid = engine.SetProgram(part, program) && valid;
        }
        if(tracking_fixture != TrackingFixture::Neutral)
            engine.ControlChange(
                part,
                14U,
                tracking_fixture == TrackingFixture::Positive ? 127U : 0U);
    }

    if(motion_fixture != MotionFixture::Dry)
    {
        const uint8_t value
            = motion_fixture == MotionFixture::Maximum ? 127U : 64U;
        engine.ControlChange(0U, 28U, value);
        engine.ControlChange(1U, 29U, value);
        engine.ControlChange(2U, 30U, value);
    }

    RenderFrames(engine, kLeadFrames, nullptr);

    for(const FixtureNote& note : kFixtureNotes)
        valid = engine.NoteOn(note.part, note.note, note.velocity) && valid;

    const bool reached_eight
        = engine.Diagnostics().active_voices == Engine::kVoiceCount;
    bool selected_structure = reached_eight;
    for(std::size_t index = 0U; index < Engine::kVoiceCount; ++index)
    {
        const auto voice = engine.Voice(index);
        const variasynth::StructureId expected
            = mixed_catalog ? kMixedStructures[voice.part] : structure;
        selected_structure = selected_structure && voice.active
                             && voice.structure == expected
                             && voice.rendering_structure == expected;
    }
    RenderStats stats;
    if(pan_fixture == PanFixture::Moving)
    {
        static constexpr uint32_t kBlocksPerPanTarget = 10U;
        const uint32_t block_count
            = kHoldFrames / static_cast<uint32_t>(kBlockFrames);
        for(uint32_t block = 0U; block < block_count; ++block)
        {
            if(block % kBlocksPerPanTarget == 0U)
            {
                const uint8_t value
                    = ((block / kBlocksPerPanTarget) & 1U) == 0U
                          ? 127U
                          : 0U;
                for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
                    engine.ControlChange(part, 10U, value);
            }
            RenderFrames(engine,
                         static_cast<uint32_t>(kBlockFrames),
                         &stats);
        }
    }
    else
        RenderFrames(engine, kHoldFrames, &stats);

    for(uint8_t part = 0U; part < Engine::kPartCount; ++part)
        engine.AllNotesOff(part);
    RenderFrames(engine, kCleanupFrames, nullptr);

    const bool returned_to_zero = engine.Diagnostics().active_voices == 0U;
    const bool finite = stats.left.nonfinite_samples == 0U
                        && stats.right.nonfinite_samples == 0U;
    const bool limiter_clean = stats.left.samples_over_limiter == 0U
                               && stats.right.samples_over_limiter == 0U;
    FixtureResult result;
    result.left               = stats.left;
    result.right              = stats.right;
    result.rms_left           = Rms(stats.left, stats.frames);
    result.rms_right          = Rms(stats.right, stats.frames);
    result.reached_eight      = reached_eight;
    result.selected_structure = selected_structure;
    result.returned_to_zero   = returned_to_zero;
    result.valid = valid && reached_eight && selected_structure
                   && returned_to_zero && finite && limiter_clean;

    std::cout << FixtureName(fixture) << ' ' << PanName(pan_fixture) << ' '
              << MotionName(motion_fixture) << ' '
              << TrackingName(tracking_fixture) << ' '
              << (mixed_catalog ? "Mixed" : StructureName(structure))
              << " response_cc=" << static_cast<unsigned>(response_value)
              << " resonance_cc=" << static_cast<unsigned>(resonance_value)
              << " peak_l=" << stats.left.peak
              << " peak_r=" << stats.right.peak
              << " rms_l=" << result.rms_left
              << " rms_r=" << result.rms_right
              << " over_0.92_l=" << stats.left.samples_over_limiter
              << " over_0.92_r=" << stats.right.samples_over_limiter
              << " nonfinite_l=" << stats.left.nonfinite_samples
              << " nonfinite_r=" << stats.right.nonfinite_samples
              << " diagnostic_peak="
              << engine.Diagnostics().output_peak_hold
              << " reached_eight=" << (reached_eight ? 1 : 0)
              << " selected_structure="
              << (selected_structure ? 1 : 0)
              << " final_zero=" << (returned_to_zero ? 1 : 0)
              << '\n';

    return result;
}

} // namespace

int main()
{
    const variasynth::StructureId structures[] = {
        variasynth::StructureId::Modaline,
        variasynth::StructureId::Stringline,
        variasynth::StructureId::Phasine,
        variasynth::StructureId::Glassine,
    };

    std::cout << std::fixed << std::setprecision(9);
    bool  valid         = true;
    float largest_peak  = 0.0f;
    float smallest_peak = std::numeric_limits<float>::infinity();
    for(const auto structure : structures)
    {
        const FixtureResult result
            = RunFixture(structure, FilterFixture::Dry);
        valid = result.valid && valid;
        largest_peak = std::max(
            largest_peak, std::max(result.left.peak, result.right.peak));
        smallest_peak = std::min(
            smallest_peak, std::min(result.left.peak, result.right.peak));
    }

    const bool positive_peaks
        = smallest_peak > 0.0f && std::isfinite(smallest_peak);
    const float peak_ratio
        = positive_peaks ? largest_peak / smallest_peak
                         : std::numeric_limits<float>::infinity();
    const float peak_spread_db
        = positive_peaks ? 20.0f * std::log10(peak_ratio)
                         : std::numeric_limits<float>::infinity();
    const bool spread_pass = peak_spread_db <= 12.0f;
    std::cout << "catalog largest_peak=" << largest_peak
              << " smallest_peak=" << smallest_peak
              << " peak_ratio=" << peak_ratio
              << " peak_spread_db=" << peak_spread_db
              << " spread_pass=" << (spread_pass ? 1 : 0) << '\n';

    valid = valid && positive_peaks && spread_pass;

    for(const auto structure : structures)
    {
        const FixtureResult result
            = RunFixture(structure, FilterFixture::Stable);
        valid = result.valid && valid;
    }
    const uint8_t response_values[] = {0U, 32U, 64U, 96U, 127U};
    const uint8_t resonance_values[] = {0U, 127U};
    for(const uint8_t resonance : resonance_values)
    {
        for(const uint8_t response : response_values)
        {
            for(const auto structure : structures)
            {
                const FixtureResult result = RunFixture(
                    structure,
                    FilterFixture::Stable,
                    PanFixture::Center,
                    MotionFixture::Dry,
                    false,
                    TrackingFixture::Neutral,
                    response,
                    resonance);
                valid = result.valid && valid;
            }
        }
    }
    for(const auto structure : structures)
    {
        const FixtureResult result
            = RunFixture(structure, FilterFixture::PositiveContour);
        valid = result.valid && valid;
    }
    for(const auto structure : structures)
    {
        const FixtureResult result
            = RunFixture(structure, FilterFixture::NegativeContour);
        valid = result.valid && valid;
    }
    for(const auto structure : structures)
    {
        const FixtureResult positive = RunFixture(
            structure,
            FilterFixture::Stable,
            PanFixture::Center,
            MotionFixture::Dry,
            false,
            TrackingFixture::Positive);
        const FixtureResult negative = RunFixture(
            structure,
            FilterFixture::Stable,
            PanFixture::Center,
            MotionFixture::Dry,
            false,
            TrackingFixture::Negative);
        const FixtureResult positive_contour = RunFixture(
            structure,
            FilterFixture::PositiveContour,
            PanFixture::Center,
            MotionFixture::Dry,
            false,
            TrackingFixture::Positive);
        const FixtureResult negative_contour = RunFixture(
            structure,
            FilterFixture::NegativeContour,
            PanFixture::Center,
            MotionFixture::Dry,
            false,
            TrackingFixture::Negative);
        valid = positive.valid && negative.valid
                && positive_contour.valid && negative_contour.valid
                && valid;
    }
    for(const auto pan_fixture : {PanFixture::HardLeft,
                                  PanFixture::HardRight,
                                  PanFixture::Moving})
    {
        for(const auto structure : structures)
        {
            const FixtureResult result = RunFixture(
                structure, FilterFixture::Dry, pan_fixture);
            valid = result.valid && valid;
        }
    }

    for(const auto motion_fixture : {MotionFixture::Midpoint,
                                     MotionFixture::Maximum})
    {
        for(const auto structure : structures)
        {
            const FixtureResult result = RunFixture(
                structure,
                FilterFixture::Dry,
                PanFixture::Center,
                motion_fixture);
            valid = result.valid && valid;
        }
    }
    for(const auto motion_fixture : {MotionFixture::Dry,
                                     MotionFixture::Midpoint,
                                     MotionFixture::Maximum})
    {
        const FixtureResult result = RunFixture(
            variasynth::StructureId::Modaline,
            FilterFixture::Dry,
            PanFixture::Center,
            motion_fixture,
            true);
        valid = result.valid && valid;
    }
    return valid ? EXIT_SUCCESS : EXIT_FAILURE;
}
