#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "dsp/stereo_motion.hpp"
#include "engine/structure_program.hpp"

namespace variasynth
{

static constexpr uint8_t kMidiChannelCount = 16U;

constexpr uint8_t DefaultMidiChannelForPart(uint8_t part)
{
    return part < 4U ? part : 0U;
}

inline bool IsValidMidiChannelMap(const uint8_t channels[4])
{
    if(channels == nullptr)
        return false;
    for(std::size_t part = 0U; part < 4U; ++part)
    {
        if(channels[part] >= kMidiChannelCount)
            return false;
    }
    return true;
}

/** Atomic four-Part Program assignment published at a render boundary. */
struct PerformanceProgramAssignments
{
    Program programs[4];
};

/**
 * Complete editable instrument state published as one render-boundary unit.
 *
 * This is deliberately an Engine type rather than a transport type. The wire
 * protocol serializes it field by field, while the Engine validates and
 * publishes the same complete value without translating through a second
 * mutable representation.
 */
struct PerformanceState
{
    Program             programs[4];
    StereoMotionProgram stereo_motion;
    // Zero-based MIDI 1.0 receive channel for each Part. Duplicate channels
    // are intentional: one source channel may layer multiple Parts.
    uint8_t midi_channels[4] = {
        DefaultMidiChannelForPart(0U),
        DefaultMidiChannelForPart(1U),
        DefaultMidiChannelForPart(2U),
        DefaultMidiChannelForPart(3U),
    };
};

static_assert(
    std::is_trivially_copyable<PerformanceProgramAssignments>::value,
    "Performance Program assignments must remain trivially copyable");
static_assert(std::is_trivially_copyable<PerformanceState>::value,
              "complete Performance state must remain trivially copyable");
static_assert(sizeof(PerformanceState) <= 1024U,
              "complete Performance state exceeds its fixed-storage ceiling");

} // namespace variasynth
