// Assigns representative catalog callback boundaries on host.
//
// The analog backend drains MIDI before rendering. A fresh Stringline batch can
// therefore clear eight 4 KiB lines in the non-render portion, while eight
// pending Stringline replacements can commit and clear those lines from the
// last sample of one render block. Live parameter rows also bound fixed-slot
// publication work, including Phasine Channel Pressure. This tool measures
// those locations against otherwise identical catalog controls over a working
// set larger than the complete 32 KiB delay pool.
//
// Queue production, diagnostics, and codec output copy are deliberately outside
// the timed intervals. SPSC consumption, event classification and dispatch,
// publication, and the engine operations are inside. Host timings establish
// causality only; CC 98, CC 100, and CC 103 remain the Seed 1 acceptance gates.

#include "engine/engine.hpp"
#include "platform/midi_event.hpp"
#include "platform/spsc_queue.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>

namespace
{

constexpr float       kSampleRate    = 48000.0f;
constexpr std::size_t kBlockFrames   = 48U;
constexpr std::size_t kBoundaryCount = 256U;
constexpr std::size_t kWarmupTrials  = 2U;
constexpr std::size_t kTrialCount    = 7U;
constexpr uint8_t     kMaximumEvents = 40U;
constexpr uint8_t     kMaximumHighCostEvents = 16U;
constexpr std::size_t kQueueCapacity = 64U;

struct Note
{
    uint8_t part;
    uint8_t note;
    uint8_t velocity;
};

constexpr Note kDonorNotes[] = {
    {0U, 48U, 104U},
    {0U, 60U, 104U},
    {1U, 36U, 107U},
    {1U, 43U, 107U},
    {2U, 67U, 110U},
    {2U, 74U, 110U},
    {3U, 72U, 113U},
    {3U, 79U, 113U},
};

constexpr Note kRecipientNotes[] = {
    {0U, 49U, 116U},
    {0U, 61U, 116U},
    {1U, 37U, 117U},
    {1U, 44U, 117U},
    {2U, 68U, 118U},
    {2U, 75U, 118U},
    {3U, 73U, 119U},
    {3U, 80U, 119U},
};

struct StructureSpec
{
    variasynth::StructureId id;
    const char*              name;
};

constexpr StructureSpec kStructures[] = {
    {variasynth::StructureId::Modaline, "Modaline"},
    {variasynth::StructureId::Phasine, "Phasine"},
    {variasynth::StructureId::Stringline, "Stringline"},
    {variasynth::StructureId::Glassine, "Glassine"},
};

constexpr StructureSpec kModaline = {
    variasynth::StructureId::Modaline,
    "Modaline",
};

constexpr StructureSpec kPhasine = {
    variasynth::StructureId::Phasine,
    "Phasine",
};

constexpr StructureSpec kStringline = {
    variasynth::StructureId::Stringline,
    "Stringline",
};

constexpr StructureSpec kGlassine = {
    variasynth::StructureId::Glassine,
    "Glassine",
};

variasynth::Program MakeProgram(variasynth::StructureId id)
{
    switch(id)
    {
        case variasynth::StructureId::Invalid: break;
        case variasynth::StructureId::Modaline:
            return variasynth::MakeProgram(variasynth::ModalineProgram{});
        case variasynth::StructureId::Phasine:
            return variasynth::MakeProgram(variasynth::PhasineProgram{});
        case variasynth::StructureId::Stringline:
            return variasynth::MakeProgram(variasynth::StringlineProgram{});
        case variasynth::StructureId::Glassine:
            return variasynth::MakeProgram(variasynth::GlassineProgram{});
    }

    std::cerr << "Unsupported Structure in callback benchmark\n";
    std::exit(EXIT_FAILURE);
}

struct Fixture
{
    variasynth::EngineStorage storage;
    variasynth::Engine        engine;
    variasynth::platform::SpscQueue<
        variasynth::platform::MidiEvent,
        kQueueCapacity>
        queue;
    variasynth::PerformanceState publication;
    std::array<variasynth::StereoFrame, kBlockFrames> block = {};
};

std::array<Fixture, kBoundaryCount> fixtures;

bool SelectStructure(Fixture& fixture, const StructureSpec& structure)
{
    const variasynth::Program program = MakeProgram(structure.id);
    for(uint8_t part = 0U; part < variasynth::Engine::kPartCount;
        ++part)
    {
        if(!fixture.engine.SetProgram(part, program))
            return false;
    }
    return true;
}

bool SelectFilteredStructure(Fixture&                fixture,
                             const StructureSpec&    structure,
                             bool                    tracked,
                             int8_t response_q7
                             = variasynth::dsp::kLowpassOutputFilterResponseQ7)
{
    auto program = MakeProgram(structure.id);
    program.output_filter.cutoff_hz = 900.0f;
    program.output_filter.resonance = 0.4f;
    program.output_filter.response_q7 = response_q7;
    program.output_filter.key_tracking_q15
        = tracked ? variasynth::dsp::kMaximumOutputFilterTrackingQ15 : 0;
    program.output_filter.bypass = false;
    for(uint8_t part = 0U; part < variasynth::Engine::kPartCount;
        ++part)
    {
        if(!fixture.engine.SetProgram(part, program))
            return false;
    }
    return true;
}

template <std::size_t Count>
bool QueueNotes(Fixture& fixture, const Note (&notes)[Count])
{
    for(const Note& note : notes)
    {
        const variasynth::platform::MidiEvent event = {
            variasynth::platform::MidiEventType::NoteOn,
            note.part,
            note.note,
            note.velocity,
        };
        if(!fixture.queue.Push(event))
            return false;
    }
    return true;
}

bool QueueLiveLevels(Fixture& fixture)
{
    for(uint8_t part = 0U; part < variasynth::Engine::kPartCount; ++part)
    {
        const variasynth::platform::MidiEvent event = {
            variasynth::platform::MidiEventType::ControlChange,
            part,
            7U,
            static_cast<uint8_t>(24U + part * 27U),
        };
        if(!fixture.queue.Push(event))
            return false;
    }
    return true;
}

bool QueueLivePans(Fixture& fixture)
{
    for(uint8_t part = 0U; part < variasynth::Engine::kPartCount; ++part)
    {
        const variasynth::platform::MidiEvent event = {
            variasynth::platform::MidiEventType::ControlChange,
            part,
            10U,
            static_cast<uint8_t>((part & 1U) == 0U ? 0U : 127U),
        };
        if(!fixture.queue.Push(event))
            return false;
    }
    return true;
}

bool QueueLivePressure(Fixture& fixture)
{
    for(uint8_t part = 0U; part < variasynth::Engine::kPartCount; ++part)
    {
        const variasynth::platform::MidiEvent event = {
            variasynth::platform::MidiEventType::ChannelPressure,
            part,
            static_cast<uint8_t>(23U + part * 31U),
            0U,
        };
        if(!fixture.queue.Push(event))
            return false;
    }
    return true;
}

bool QueueLiveComposition(Fixture& fixture)
{
    for(uint8_t part = 0U; part < variasynth::Engine::kPartCount; ++part)
    {
        const uint8_t controllers[] = {10U, 7U, 24U, 25U};
        const uint8_t values[] = {
            static_cast<uint8_t>((part & 1U) == 0U ? 0U : 127U),
            static_cast<uint8_t>(31U + part * 23U),
            static_cast<uint8_t>(36U + part * 19U),
            static_cast<uint8_t>(22U + part * 27U),
        };
        for(std::size_t index = 0U; index < 4U; ++index)
        {
            const variasynth::platform::MidiEvent event = {
                variasynth::platform::MidiEventType::ControlChange,
                part,
                controllers[index],
                values[index],
            };
            if(!fixture.queue.Push(event))
                return false;
        }
    }
    return true;
}

bool QueueLiveFilters(Fixture& fixture)
{
    for(uint8_t part = 0U; part < variasynth::Engine::kPartCount; ++part)
    {
        const variasynth::platform::MidiEvent cutoff = {
            variasynth::platform::MidiEventType::ControlChange,
            part,
            24U,
            static_cast<uint8_t>(36U + part * 19U),
        };
        const variasynth::platform::MidiEvent resonance = {
            variasynth::platform::MidiEventType::ControlChange,
            part,
            25U,
            static_cast<uint8_t>(22U + part * 27U),
        };
        if(!fixture.queue.Push(cutoff) || !fixture.queue.Push(resonance))
            return false;
    }
    return true;
}

bool QueueContourStarts(Fixture& fixture)
{
    for(uint8_t part = 0U; part < variasynth::Engine::kPartCount; ++part)
    {
        const variasynth::platform::MidiEvent depth = {
            variasynth::platform::MidiEventType::ControlChange,
            part,
            26U,
            static_cast<uint8_t>(96U + part * 7U),
        };
        const variasynth::platform::MidiEvent time = {
            variasynth::platform::MidiEventType::ControlChange,
            part,
            27U,
            static_cast<uint8_t>(72U + part * 11U),
        };
        if(!fixture.queue.Push(depth) || !fixture.queue.Push(time))
            return false;
    }
    return QueueNotes(fixture, kDonorNotes);
}

bool QueueStereoMotionFixture(Fixture& fixture)
{
    const uint8_t controllers[] = {28U, 29U, 30U};
    for(uint8_t controller : controllers)
    {
        for(uint8_t part = 0U; part < variasynth::Engine::kPartCount;
            ++part)
        {
            const variasynth::platform::MidiEvent event = {
                variasynth::platform::MidiEventType::ControlChange,
                part,
                controller,
                static_cast<uint8_t>(17U + controller + part * 23U),
            };
            if(!fixture.queue.Push(event))
                return false;
        }
    }
    return QueueNotes(fixture, kDonorNotes);
}

bool QueueCheapControlBatch(Fixture& fixture, uint8_t controller)
{
    for(uint8_t index = 0U; index < kMaximumEvents; ++index)
    {
        const variasynth::platform::MidiEvent event = {
            variasynth::platform::MidiEventType::ControlChange,
            static_cast<uint8_t>(index & 3U),
            controller,
            static_cast<uint8_t>((index * 29U + 17U) & 0x7fU),
        };
        if(!fixture.queue.Push(event))
            return false;
    }
    return true;
}

bool QueueFourPartLayer(Fixture& fixture)
{
    // All four Parts receive channel 1. Four source Note Ons therefore own
    // the entire declared 16-unit high-cost budget while exercising only four
    // queue entries. This is the new worst routing multiplier introduced by
    // Performance MIDI mapping.
    for(uint8_t index = 0U; index < 4U; ++index)
    {
        const variasynth::platform::MidiEvent event = {
            variasynth::platform::MidiEventType::NoteOn,
            0U,
            static_cast<uint8_t>(48U + index * 7U),
            static_cast<uint8_t>(104U + index * 5U),
        };
        if(!fixture.queue.Push(event))
            return false;
    }
    return true;
}

constexpr uint8_t kDistinctResponseValues[] = {
    0U,
    16U,
    32U,
    48U,
    64U,
    80U,
    96U,
    127U,
};

int8_t ResponseQ7FromMidi(uint8_t value)
{
    if(value < 64U)
    {
        return static_cast<int8_t>(
            -127 * static_cast<int32_t>(64U - value) / 64);
    }
    return static_cast<int8_t>(
        127 * static_cast<int32_t>(value - 64U) / 63);
}

bool QueueDistinctResponseRecipients(Fixture& fixture)
{
    for(std::size_t index = 0U; index < 8U; ++index)
    {
        const Note& note = kRecipientNotes[index];
        const variasynth::platform::MidiEvent response = {
            variasynth::platform::MidiEventType::ControlChange,
            note.part,
            15U,
            kDistinctResponseValues[index],
        };
        const variasynth::platform::MidiEvent strike = {
            variasynth::platform::MidiEventType::NoteOn,
            note.part,
            note.note,
            note.velocity,
        };
        if(!fixture.queue.Push(response) || !fixture.queue.Push(strike))
            return false;
    }
    return true;
}

struct ApplyResult
{
    uint8_t applied         = 0U;
    uint8_t high_cost       = 0U;
    uint8_t dirty_part_mask = 0U;
    bool    valid           = true;
};

ApplyResult ApplyPending(Fixture& fixture)
{
    using variasynth::platform::IsHighCostMidiEvent;
    using variasynth::platform::MidiEvent;
    using variasynth::platform::MidiEventType;

    ApplyResult result;
    uint8_t     dirty_part_mask = 0U;
    MidiEvent   event;
    while(result.applied < kMaximumEvents
          && fixture.queue.Peek(event))
    {
        const uint8_t part_mask
            = fixture.engine.PartMaskForMidiChannel(event.channel);
        uint8_t cost_units = 0U;
        for(uint8_t part = 0U; part < 4U; ++part)
        {
            if((part_mask & static_cast<uint8_t>(1U << part)) != 0U)
                ++cost_units;
        }
        if(cost_units == 0U)
            cost_units = 1U;
        const bool high_cost = IsHighCostMidiEvent(event);
        if(high_cost
           && result.high_cost + cost_units > kMaximumHighCostEvents)
            break;
        if(!fixture.queue.Pop(event))
            break;
        if(high_cost)
            result.high_cost = static_cast<uint8_t>(
                result.high_cost + cost_units);

        switch(event.type)
        {
            case MidiEventType::NoteOn:
                for(uint8_t part = 0U; part < 4U; ++part)
                {
                    if((part_mask & static_cast<uint8_t>(1U << part)) != 0U)
                    {
                        result.valid = fixture.engine.NoteOn(
                                           part,
                                           event.data_one,
                                           event.data_two)
                                       && result.valid;
                    }
                }
                break;
            case MidiEventType::NoteOff:
                for(uint8_t part = 0U; part < 4U; ++part)
                {
                    if((part_mask & static_cast<uint8_t>(1U << part)) != 0U)
                        fixture.engine.NoteOff(part, event.data_one);
                }
                break;
            case MidiEventType::ControlChange:
                for(uint8_t part = 0U; part < 4U; ++part)
                {
                    const uint8_t bit = static_cast<uint8_t>(1U << part);
                    if((part_mask & bit) != 0U
                       && fixture.engine.StageControlChange(
                           part, event.data_one, event.data_two))
                        dirty_part_mask |= bit;
                }
                break;
            case MidiEventType::PitchBend:
                for(uint8_t part = 0U; part < 4U; ++part)
                {
                    if((part_mask & static_cast<uint8_t>(1U << part)) != 0U)
                    {
                        fixture.engine.PitchBend(
                            part,
                            static_cast<uint16_t>(
                                event.data_one
                                | (static_cast<uint16_t>(event.data_two)
                                   << 7U)));
                    }
                }
                break;
            case MidiEventType::ChannelPressure:
                for(uint8_t part = 0U; part < 4U; ++part)
                {
                    if((part_mask & static_cast<uint8_t>(1U << part)) != 0U)
                        fixture.engine.ChannelPressure(part, event.data_one);
                }
                break;
            case MidiEventType::AllNotesOff:
                for(uint8_t part = 0U; part < 4U; ++part)
                {
                    if((part_mask & static_cast<uint8_t>(1U << part)) != 0U)
                        fixture.engine.AllNotesOff(part);
                }
                break;
            case MidiEventType::GlobalPanic:
                fixture.engine.GlobalPanic();
                break;
            case MidiEventType::StatePublication:
                // This benchmark does not own a firmware state mailbox. A
                // publication token without its staged request is invalid.
                result.valid = false;
                break;
        }
        ++result.applied;
    }
    fixture.engine.PublishPartParameterTargets(dirty_part_mask);
    result.dirty_part_mask = dirty_part_mask;
    result.valid = result.valid && fixture.queue.Size() == 0U;
    return result;
}

struct TrialResult
{
    double event_nanoseconds  = 0.0;
    double render_nanoseconds = 0.0;
    double checksum           = 0.0;
    bool   valid              = true;
};

bool InitializeFresh(const StructureSpec& structure)
{
    bool valid = true;
    for(Fixture& fixture : fixtures)
    {
        valid = valid && fixture.queue.Size() == 0U;
        fixture.engine.Init(kSampleRate, fixture.storage);
        valid = SelectStructure(fixture, structure) && valid;
        valid = QueueNotes(fixture, kDonorNotes) && valid;
    }
    return valid;
}

TrialResult RunFresh(const StructureSpec& structure)
{
    bool valid = InitializeFresh(structure);

    const auto event_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
    {
        const ApplyResult applied = ApplyPending(fixture);
        valid = applied.valid && applied.applied == 8U
                && applied.high_cost == 8U && valid;
    }
    const auto event_stopped = std::chrono::steady_clock::now();

    for(const Fixture& fixture : fixtures)
        valid = fixture.engine.Diagnostics().active_voices == 8U && valid;

    const auto render_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
        fixture.engine.Render(fixture.block.data(), fixture.block.size());
    const auto render_stopped = std::chrono::steady_clock::now();

    double checksum = 0.0;
    for(const Fixture& fixture : fixtures)
    {
        for(const auto& frame : fixture.block)
            checksum += static_cast<double>(frame.left + frame.right);
    }

    return {
        std::chrono::duration<double, std::nano>(event_stopped - event_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        std::chrono::duration<double, std::nano>(render_stopped
                                                  - render_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        checksum,
        valid && std::isfinite(checksum),
    };
}

bool InitializeFourPartLayer(const StructureSpec& structure)
{
    bool valid = true;
    for(Fixture& fixture : fixtures)
    {
        valid = valid && fixture.queue.Size() == 0U;
        fixture.engine.Init(kSampleRate, fixture.storage);
        valid = SelectStructure(fixture, structure) && valid;
        variasynth::PerformanceState performance;
        valid = fixture.engine.CapturePerformance(&performance) && valid;
        for(uint8_t part = 0U; part < 4U; ++part)
            performance.midi_channels[part] = 0U;
        valid = fixture.engine.PublishPerformance(performance) && valid;
        valid = QueueFourPartLayer(fixture) && valid;
    }
    return valid;
}

TrialResult RunFourPartLayer(const StructureSpec& structure)
{
    bool valid = InitializeFourPartLayer(structure);

    const auto event_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
    {
        const ApplyResult applied = ApplyPending(fixture);
        valid = applied.valid && applied.applied == 4U
                && applied.high_cost == kMaximumHighCostEvents && valid;
    }
    const auto event_stopped = std::chrono::steady_clock::now();

    for(const Fixture& fixture : fixtures)
        valid = fixture.engine.Diagnostics().active_voices == 8U && valid;

    const auto render_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
        fixture.engine.Render(fixture.block.data(), fixture.block.size());
    const auto render_stopped = std::chrono::steady_clock::now();

    double checksum = 0.0;
    for(const Fixture& fixture : fixtures)
    {
        for(const auto& frame : fixture.block)
        {
            checksum += static_cast<double>(frame.left + frame.right);
            valid = std::isfinite(frame.left)
                    && std::isfinite(frame.right) && valid;
        }
    }

    return {
        std::chrono::duration<double, std::nano>(event_stopped - event_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        std::chrono::duration<double, std::nano>(render_stopped
                                                  - render_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        checksum,
        valid && std::isfinite(checksum),
    };
}

bool InitializeFreshFilter(
    const StructureSpec& structure,
    bool                 tracked,
    int8_t response_q7 = variasynth::dsp::kLowpassOutputFilterResponseQ7)
{
    bool valid = true;
    for(Fixture& fixture : fixtures)
    {
        valid = valid && fixture.queue.Size() == 0U;
        fixture.engine.Init(kSampleRate, fixture.storage);
        valid = SelectFilteredStructure(
                    fixture, structure, tracked, response_q7)
                && valid;
        valid = QueueNotes(fixture, kDonorNotes) && valid;
    }
    return valid;
}

TrialResult RunFreshFilterImpl(
    const StructureSpec& structure,
    bool                 tracked,
    int8_t response_q7 = variasynth::dsp::kLowpassOutputFilterResponseQ7)
{
    bool valid = InitializeFreshFilter(structure, tracked, response_q7);

    const auto event_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
    {
        const ApplyResult applied = ApplyPending(fixture);
        valid = applied.valid && applied.applied == 8U
                && applied.high_cost == 8U && valid;
    }
    const auto event_stopped = std::chrono::steady_clock::now();

    for(const Fixture& fixture : fixtures)
        valid = fixture.engine.Diagnostics().active_voices == 8U && valid;

    const auto render_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
        fixture.engine.Render(fixture.block.data(), fixture.block.size());
    const auto render_stopped = std::chrono::steady_clock::now();

    double checksum = 0.0;
    for(const Fixture& fixture : fixtures)
    {
        for(const auto& frame : fixture.block)
        {
            checksum += static_cast<double>(frame.left + frame.right);
            valid = std::isfinite(frame.left)
                    && std::isfinite(frame.right) && valid;
        }
    }

    return {
        std::chrono::duration<double, std::nano>(event_stopped - event_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        std::chrono::duration<double, std::nano>(render_stopped
                                                  - render_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        checksum,
        valid && std::isfinite(checksum),
    };
}

TrialResult RunFreshFilter(const StructureSpec& structure)
{
    return RunFreshFilterImpl(structure, false);
}

TrialResult RunFreshTracked(const StructureSpec& structure)
{
    return RunFreshFilterImpl(structure, true);
}

TrialResult RunFreshBandResponse(const StructureSpec& structure)
{
    return RunFreshFilterImpl(
        structure,
        false,
        variasynth::dsp::kBandpassOutputFilterResponseQ7);
}

TrialResult RunFreshHighResponse(const StructureSpec& structure)
{
    return RunFreshFilterImpl(
        structure,
        false,
        variasynth::dsp::kHighpassOutputFilterResponseQ7);
}

bool InitializeCheapControlBatch(const StructureSpec& structure,
                                 uint8_t              controller)
{
    bool valid = true;
    for(Fixture& fixture : fixtures)
    {
        valid = valid && fixture.queue.Size() == 0U;
        fixture.engine.Init(kSampleRate, fixture.storage);
        valid = SelectFilteredStructure(fixture, structure, false) && valid;
        valid = QueueNotes(fixture, kDonorNotes) && valid;
        const ApplyResult donors = ApplyPending(fixture);
        valid = donors.valid && donors.applied == 8U
                && donors.high_cost == 8U && valid;
        fixture.engine.Render(fixture.block.data(), fixture.block.size());
        valid = QueueCheapControlBatch(fixture, controller) && valid;
    }
    return valid;
}

TrialResult RunCheapControlBatchImpl(const StructureSpec& structure,
                                     uint8_t              controller)
{
    bool valid = InitializeCheapControlBatch(structure, controller);

    const auto event_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
    {
        const ApplyResult applied = ApplyPending(fixture);
        valid = applied.valid && applied.applied == kMaximumEvents
                && applied.high_cost == 0U
                && applied.dirty_part_mask == 0U && valid;
    }
    const auto event_stopped = std::chrono::steady_clock::now();

    for(const Fixture& fixture : fixtures)
        valid = fixture.engine.Diagnostics().active_voices == 8U && valid;

    const auto render_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
        fixture.engine.Render(fixture.block.data(), fixture.block.size());
    const auto render_stopped = std::chrono::steady_clock::now();

    double checksum = 0.0;
    for(const Fixture& fixture : fixtures)
    {
        for(const auto& frame : fixture.block)
        {
            checksum += static_cast<double>(frame.left + frame.right);
            valid = std::isfinite(frame.left)
                    && std::isfinite(frame.right) && valid;
        }
    }

    return {
        std::chrono::duration<double, std::nano>(event_stopped - event_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        std::chrono::duration<double, std::nano>(render_stopped
                                                  - render_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        checksum,
        valid && std::isfinite(checksum),
    };
}

TrialResult RunCheapTrackingBatch(const StructureSpec& structure)
{
    return RunCheapControlBatchImpl(structure, 14U);
}

TrialResult RunCheapResponseBatch(const StructureSpec& structure)
{
    return RunCheapControlBatchImpl(structure, 15U);
}

bool InitializePending(const StructureSpec& recipient)
{
    bool valid = true;
    for(Fixture& fixture : fixtures)
    {
        valid = valid && fixture.queue.Size() == 0U;
        fixture.engine.Init(kSampleRate, fixture.storage);
        valid = SelectStructure(fixture, kModaline) && valid;
        valid = QueueNotes(fixture, kDonorNotes) && valid;
        const ApplyResult donor = ApplyPending(fixture);
        valid = donor.valid && donor.applied == 8U && valid;
        fixture.engine.Render(fixture.block.data(), fixture.block.size());
        valid = SelectStructure(fixture, recipient) && valid;
        valid = QueueNotes(fixture, kRecipientNotes) && valid;
    }
    return valid;
}

TrialResult RunPending(const StructureSpec& recipient)
{
    bool valid = InitializePending(recipient);

    const auto event_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
    {
        const ApplyResult applied = ApplyPending(fixture);
        valid = applied.valid && applied.applied == 8U
                && applied.high_cost == 8U && valid;
    }
    const auto event_stopped = std::chrono::steady_clock::now();

    for(const Fixture& fixture : fixtures)
    {
        valid = fixture.engine.Diagnostics().active_voices == 8U
                && fixture.engine.Diagnostics().incompatible_replacement_count
                       == 8U
                && valid;
    }

    const auto render_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
        fixture.engine.Render(fixture.block.data(), fixture.block.size());
    const auto render_stopped = std::chrono::steady_clock::now();

    double checksum = 0.0;
    for(const Fixture& fixture : fixtures)
    {
        for(const auto& frame : fixture.block)
            checksum += static_cast<double>(frame.left + frame.right);
        for(std::size_t index = 0U;
            index < variasynth::Engine::kVoiceCount;
            ++index)
        {
            const auto voice = fixture.engine.Voice(index);
            valid = voice.active && voice.transitioning
                    && voice.structure == recipient.id
                    && voice.rendering_structure == recipient.id && valid;
        }
    }

    return {
        std::chrono::duration<double, std::nano>(event_stopped - event_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        std::chrono::duration<double, std::nano>(render_stopped
                                                  - render_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        checksum,
        valid && std::isfinite(checksum),
    };
}

bool InitializePendingResponses(const StructureSpec& recipient)
{
    bool valid = true;
    for(Fixture& fixture : fixtures)
    {
        valid = valid && fixture.queue.Size() == 0U;
        fixture.engine.Init(kSampleRate, fixture.storage);
        valid = SelectStructure(fixture, kModaline) && valid;
        valid = QueueNotes(fixture, kDonorNotes) && valid;
        const ApplyResult donors = ApplyPending(fixture);
        valid = donors.valid && donors.applied == 8U
                && donors.high_cost == 8U && valid;
        fixture.engine.Render(fixture.block.data(), fixture.block.size());
        valid = SelectFilteredStructure(fixture, recipient, false) && valid;
        valid = QueueDistinctResponseRecipients(fixture) && valid;
    }
    return valid;
}

TrialResult RunPendingResponses(const StructureSpec& recipient)
{
    bool valid = InitializePendingResponses(recipient);

    const auto event_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
    {
        const ApplyResult applied = ApplyPending(fixture);
        valid = applied.valid && applied.applied == 16U
                && applied.high_cost == 8U
                && applied.dirty_part_mask == 0U && valid;
    }
    const auto event_stopped = std::chrono::steady_clock::now();

    for(const Fixture& fixture : fixtures)
    {
        bool found[8] = {};
        for(std::size_t index = 0U;
            index < variasynth::Engine::kVoiceCount;
            ++index)
        {
            const auto voice = fixture.engine.Voice(index);
            bool       matched = false;
            for(std::size_t response = 0U; response < 8U; ++response)
            {
                const int8_t expected
                    = ResponseQ7FromMidi(kDistinctResponseValues[response]);
                if(!found[response]
                   && voice.selected_output_filter_response_q7 == expected)
                {
                    found[response] = true;
                    matched         = true;
                    break;
                }
            }
            valid = voice.active && voice.transitioning && matched
                    && voice.structure == recipient.id
                    && voice.rendering_structure == kModaline.id
                    && voice.rendering_output_filter_response_q7
                           == variasynth::dsp::kLowpassOutputFilterResponseQ7
                    && valid;
        }
        for(bool response_found : found)
            valid = response_found && valid;
        valid = fixture.engine.Diagnostics().active_voices == 8U
                && fixture.engine.Diagnostics().incompatible_replacement_count
                       == 8U
                && valid;
    }

    const auto render_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
        fixture.engine.Render(fixture.block.data(), fixture.block.size());
    const auto render_stopped = std::chrono::steady_clock::now();

    double checksum = 0.0;
    for(const Fixture& fixture : fixtures)
    {
        for(const auto& frame : fixture.block)
        {
            checksum += static_cast<double>(frame.left + frame.right);
            valid = std::isfinite(frame.left)
                    && std::isfinite(frame.right) && valid;
        }
        for(std::size_t index = 0U;
            index < variasynth::Engine::kVoiceCount;
            ++index)
        {
            const auto voice = fixture.engine.Voice(index);
            valid = voice.active && voice.transitioning
                    && voice.structure == recipient.id
                    && voice.rendering_structure == recipient.id
                    && voice.selected_output_filter_response_q7
                           == voice.rendering_output_filter_response_q7
                    && valid;
        }
    }

    return {
        std::chrono::duration<double, std::nano>(event_stopped - event_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        std::chrono::duration<double, std::nano>(render_stopped
                                                  - render_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        checksum,
        valid && std::isfinite(checksum),
    };
}

bool InitializeLiveLevel(const StructureSpec& structure)
{
    bool valid = true;
    for(Fixture& fixture : fixtures)
    {
        valid = valid && fixture.queue.Size() == 0U;
        fixture.engine.Init(kSampleRate, fixture.storage);
        valid = SelectStructure(fixture, structure) && valid;
        valid = QueueNotes(fixture, kDonorNotes) && valid;
        const ApplyResult donor = ApplyPending(fixture);
        valid = donor.valid && donor.applied == 8U
                && donor.high_cost == 8U && valid;
        fixture.engine.Render(fixture.block.data(), fixture.block.size());
        valid = QueueLiveLevels(fixture) && valid;
    }
    return valid;
}

TrialResult RunLiveLevel(const StructureSpec& structure)
{
    bool valid = InitializeLiveLevel(structure);

    const auto event_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
    {
        const ApplyResult applied = ApplyPending(fixture);
        valid = applied.valid && applied.applied == 4U
                && applied.high_cost == 4U && valid;
    }
    const auto event_stopped = std::chrono::steady_clock::now();

    for(const Fixture& fixture : fixtures)
        valid = fixture.engine.Diagnostics().active_voices == 8U && valid;

    const auto render_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
        fixture.engine.Render(fixture.block.data(), fixture.block.size());
    const auto render_stopped = std::chrono::steady_clock::now();

    double checksum = 0.0;
    for(const Fixture& fixture : fixtures)
    {
        for(const auto& frame : fixture.block)
            checksum += static_cast<double>(frame.left + frame.right);
    }

    return {
        std::chrono::duration<double, std::nano>(event_stopped - event_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        std::chrono::duration<double, std::nano>(render_stopped
                                                  - render_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        checksum,
        valid && std::isfinite(checksum),
    };
}

bool InitializeLivePan(const StructureSpec& structure)
{
    bool valid = true;
    for(Fixture& fixture : fixtures)
    {
        valid = valid && fixture.queue.Size() == 0U;
        fixture.engine.Init(kSampleRate, fixture.storage);
        valid = SelectStructure(fixture, structure) && valid;
        valid = QueueNotes(fixture, kDonorNotes) && valid;
        const ApplyResult donor = ApplyPending(fixture);
        valid = donor.valid && donor.applied == 8U
                && donor.high_cost == 8U && valid;
        fixture.engine.Render(fixture.block.data(), fixture.block.size());
        valid = QueueLivePans(fixture) && valid;
    }
    return valid;
}

TrialResult RunLivePan(const StructureSpec& structure)
{
    bool valid = InitializeLivePan(structure);

    const auto event_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
    {
        const ApplyResult applied = ApplyPending(fixture);
        valid = applied.valid && applied.applied == 4U
                && applied.high_cost == 4U && valid;
    }
    const auto event_stopped = std::chrono::steady_clock::now();

    for(const Fixture& fixture : fixtures)
        valid = fixture.engine.Diagnostics().active_voices == 8U && valid;

    const auto render_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
        fixture.engine.Render(fixture.block.data(), fixture.block.size());
    const auto render_stopped = std::chrono::steady_clock::now();

    double checksum = 0.0;
    for(const Fixture& fixture : fixtures)
    {
        for(const auto& frame : fixture.block)
            checksum += static_cast<double>(frame.left + frame.right);
    }

    return {
        std::chrono::duration<double, std::nano>(event_stopped - event_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        std::chrono::duration<double, std::nano>(render_stopped
                                                  - render_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        checksum,
        valid && std::isfinite(checksum),
    };
}

bool InitializeLivePressure(const StructureSpec& structure)
{
    bool valid = true;
    for(Fixture& fixture : fixtures)
    {
        valid = valid && fixture.queue.Size() == 0U;
        fixture.engine.Init(kSampleRate, fixture.storage);
        valid = SelectStructure(fixture, structure) && valid;
        valid = QueueNotes(fixture, kDonorNotes) && valid;
        const ApplyResult donor = ApplyPending(fixture);
        valid = donor.valid && donor.applied == 8U
                && donor.high_cost == 8U && valid;
        fixture.engine.Render(fixture.block.data(), fixture.block.size());
        valid = QueueLivePressure(fixture) && valid;
    }
    return valid;
}

TrialResult RunLivePressure(const StructureSpec& structure)
{
    bool valid = InitializeLivePressure(structure);

    const auto event_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
    {
        const ApplyResult applied = ApplyPending(fixture);
        valid = applied.valid && applied.applied == 4U
                && applied.high_cost == 4U && valid;
    }
    const auto event_stopped = std::chrono::steady_clock::now();

    for(const Fixture& fixture : fixtures)
        valid = fixture.engine.Diagnostics().active_voices == 8U && valid;

    const auto render_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
        fixture.engine.Render(fixture.block.data(), fixture.block.size());
    const auto render_stopped = std::chrono::steady_clock::now();

    double checksum = 0.0;
    for(const Fixture& fixture : fixtures)
    {
        for(const auto& frame : fixture.block)
        {
            checksum += static_cast<double>(frame.left + frame.right);
            valid = std::isfinite(frame.left)
                    && std::isfinite(frame.right) && valid;
        }
    }

    return {
        std::chrono::duration<double, std::nano>(event_stopped - event_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        std::chrono::duration<double, std::nano>(render_stopped
                                                  - render_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        checksum,
        valid && std::isfinite(checksum),
    };
}

bool InitializeLiveComposition(const StructureSpec& structure)
{
    bool valid = true;
    for(Fixture& fixture : fixtures)
    {
        valid = valid && fixture.queue.Size() == 0U;
        fixture.engine.Init(kSampleRate, fixture.storage);
        valid = SelectStructure(fixture, structure) && valid;
        for(uint8_t part = 0U;
            part < variasynth::Engine::kPartCount;
            ++part)
        {
            auto program = fixture.engine.PartProgram(part);
            program.output_filter.cutoff_hz = 900.0f;
            program.output_filter.resonance = 0.4f;
            program.output_filter.contour_octaves
                = (part & 1U) == 0U ? 2.5f : -2.5f;
            program.output_filter.contour_seconds = 4.0f;
            program.output_filter.bypass          = false;
            valid = fixture.engine.SetProgram(part, program) && valid;
        }
        valid = QueueNotes(fixture, kDonorNotes) && valid;
        const ApplyResult donor = ApplyPending(fixture);
        valid = donor.valid && donor.applied == 8U
                && donor.high_cost == 8U && valid;
        fixture.engine.Render(fixture.block.data(), fixture.block.size());
        valid = QueueLiveComposition(fixture) && valid;
    }
    return valid;
}

TrialResult RunLiveComposition(const StructureSpec& structure)
{
    bool valid = InitializeLiveComposition(structure);

    const auto event_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
    {
        const ApplyResult applied = ApplyPending(fixture);
        valid = applied.valid && applied.applied == 16U
                && applied.high_cost == 16U && valid;
    }
    const auto event_stopped = std::chrono::steady_clock::now();

    for(const Fixture& fixture : fixtures)
        valid = fixture.engine.Diagnostics().active_voices == 8U && valid;

    const auto render_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
        fixture.engine.Render(fixture.block.data(), fixture.block.size());
    const auto render_stopped = std::chrono::steady_clock::now();

    double checksum = 0.0;
    for(const Fixture& fixture : fixtures)
    {
        for(const auto& frame : fixture.block)
        {
            checksum += static_cast<double>(frame.left + frame.right);
            valid = std::isfinite(frame.left)
                    && std::isfinite(frame.right) && valid;
        }
    }

    return {
        std::chrono::duration<double, std::nano>(event_stopped - event_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        std::chrono::duration<double, std::nano>(render_stopped
                                                  - render_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        checksum,
        valid && std::isfinite(checksum),
    };
}

bool InitializeLiveFilter(const StructureSpec& structure, bool tracked)
{
    bool valid = true;
    for(Fixture& fixture : fixtures)
    {
        valid = valid && fixture.queue.Size() == 0U;
        fixture.engine.Init(kSampleRate, fixture.storage);
        valid = SelectFilteredStructure(fixture, structure, tracked) && valid;
        valid = QueueNotes(fixture, kDonorNotes) && valid;
        const ApplyResult donor = ApplyPending(fixture);
        valid = donor.valid && donor.applied == 8U
                && donor.high_cost == 8U && valid;
        fixture.engine.Render(fixture.block.data(), fixture.block.size());
        valid = QueueLiveFilters(fixture) && valid;
    }
    return valid;
}

TrialResult RunLiveFilterImpl(const StructureSpec& structure, bool tracked)
{
    bool valid = InitializeLiveFilter(structure, tracked);

    const auto event_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
    {
        const ApplyResult applied = ApplyPending(fixture);
        valid = applied.valid && applied.applied == 8U
                && applied.high_cost == 8U && valid;
    }
    const auto event_stopped = std::chrono::steady_clock::now();

    for(const Fixture& fixture : fixtures)
        valid = fixture.engine.Diagnostics().active_voices == 8U && valid;

    const auto render_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
        fixture.engine.Render(fixture.block.data(), fixture.block.size());
    const auto render_stopped = std::chrono::steady_clock::now();

    double checksum = 0.0;
    for(const Fixture& fixture : fixtures)
    {
        for(const auto& frame : fixture.block)
            checksum += static_cast<double>(frame.left + frame.right);
    }

    return {
        std::chrono::duration<double, std::nano>(event_stopped - event_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        std::chrono::duration<double, std::nano>(render_stopped
                                                  - render_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        checksum,
        valid && std::isfinite(checksum),
    };
}

TrialResult RunLiveFilter(const StructureSpec& structure)
{
    return RunLiveFilterImpl(structure, false);
}

TrialResult RunLiveTrackedFilter(const StructureSpec& structure)
{
    return RunLiveFilterImpl(structure, true);
}

bool InitializePendingLiveFilter(const StructureSpec& recipient,
                                 bool                 tracked)
{
    bool valid = true;
    for(Fixture& fixture : fixtures)
    {
        valid = valid && fixture.queue.Size() == 0U;
        fixture.engine.Init(kSampleRate, fixture.storage);
        valid = SelectStructure(fixture, kModaline) && valid;
        valid = QueueNotes(fixture, kDonorNotes) && valid;
        const ApplyResult donors = ApplyPending(fixture);
        valid = donors.valid && donors.applied == 8U
                && donors.high_cost == 8U && valid;
        fixture.engine.Render(fixture.block.data(), fixture.block.size());

        valid = SelectFilteredStructure(fixture, recipient, tracked) && valid;
        valid = QueueNotes(fixture, kRecipientNotes) && valid;
        const ApplyResult recipients = ApplyPending(fixture);
        valid = recipients.valid && recipients.applied == 8U
                && recipients.high_cost == 8U
                && fixture.engine.Diagnostics().active_voices == 8U
                && fixture.engine.Diagnostics()
                           .incompatible_replacement_count
                       == 8U
                && valid;
        valid = QueueLiveFilters(fixture) && valid;
    }
    return valid;
}

TrialResult RunPendingLiveFilterImpl(const StructureSpec& recipient,
                                     bool                 tracked)
{
    bool valid = InitializePendingLiveFilter(recipient, tracked);

    const auto event_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
    {
        const ApplyResult applied = ApplyPending(fixture);
        valid = applied.valid && applied.applied == 8U
                && applied.high_cost == 8U && valid;
    }
    const auto event_stopped = std::chrono::steady_clock::now();

    for(const Fixture& fixture : fixtures)
        valid = fixture.engine.Diagnostics().active_voices == 8U && valid;

    const auto render_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
        fixture.engine.Render(fixture.block.data(), fixture.block.size());
    const auto render_stopped = std::chrono::steady_clock::now();

    double checksum = 0.0;
    for(const Fixture& fixture : fixtures)
    {
        valid = fixture.engine.Diagnostics().active_voices == 8U && valid;
        for(const auto& frame : fixture.block)
        {
            checksum += static_cast<double>(frame.left + frame.right);
            valid = std::isfinite(frame.left)
                    && std::isfinite(frame.right) && valid;
        }
    }

    return {
        std::chrono::duration<double, std::nano>(event_stopped - event_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        std::chrono::duration<double, std::nano>(render_stopped
                                                  - render_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        checksum,
        valid && std::isfinite(checksum),
    };
}

TrialResult RunPendingLiveFilter(const StructureSpec& recipient)
{
    return RunPendingLiveFilterImpl(recipient, false);
}

TrialResult RunPendingLiveTrackedFilter(const StructureSpec& recipient)
{
    return RunPendingLiveFilterImpl(recipient, true);
}

bool InitializeContourStart(const StructureSpec& structure)
{
    bool valid = true;
    for(Fixture& fixture : fixtures)
    {
        valid = valid && fixture.queue.Size() == 0U;
        fixture.engine.Init(kSampleRate, fixture.storage);
        auto program = MakeProgram(structure.id);
        program.output_filter.cutoff_hz = 900.0f;
        program.output_filter.resonance = 0.4f;
        program.output_filter.bypass    = false;
        for(uint8_t part = 0U; part < variasynth::Engine::kPartCount;
            ++part)
            valid = fixture.engine.SetProgram(part, program) && valid;
        valid = QueueContourStarts(fixture) && valid;
    }
    return valid;
}

TrialResult RunContourStart(const StructureSpec& structure)
{
    bool valid = InitializeContourStart(structure);

    const auto event_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
    {
        const ApplyResult applied = ApplyPending(fixture);
        valid = applied.valid && applied.applied == 16U
                && applied.high_cost == 12U && valid;
    }
    const auto event_stopped = std::chrono::steady_clock::now();

    for(const Fixture& fixture : fixtures)
        valid = fixture.engine.Diagnostics().active_voices == 8U && valid;

    const auto render_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
        fixture.engine.Render(fixture.block.data(), fixture.block.size());
    const auto render_stopped = std::chrono::steady_clock::now();

    double checksum = 0.0;
    for(const Fixture& fixture : fixtures)
    {
        for(const auto& frame : fixture.block)
        {
            checksum += static_cast<double>(frame.left + frame.right);
            valid = std::isfinite(frame.left)
                    && std::isfinite(frame.right) && valid;
        }
    }

    return {
        std::chrono::duration<double, std::nano>(event_stopped - event_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        std::chrono::duration<double, std::nano>(render_stopped
                                                  - render_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        checksum,
        valid && std::isfinite(checksum),
    };
}

bool InitializeStereoMotion(const StructureSpec& structure)
{
    bool valid = true;
    for(Fixture& fixture : fixtures)
    {
        valid = valid && fixture.queue.Size() == 0U;
        fixture.engine.Init(kSampleRate, fixture.storage);
        valid = SelectStructure(fixture, structure) && valid;
        valid = QueueStereoMotionFixture(fixture) && valid;
    }
    return valid;
}

TrialResult RunStereoMotion(const StructureSpec& structure)
{
    bool valid = InitializeStereoMotion(structure);

    const auto event_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
    {
        const ApplyResult applied = ApplyPending(fixture);
        valid = applied.valid && applied.applied == 20U
                && applied.high_cost == 12U && valid;
    }
    const auto event_stopped = std::chrono::steady_clock::now();

    for(const Fixture& fixture : fixtures)
    {
        valid = fixture.engine.Diagnostics().active_voices == 8U
                && fixture.engine.Diagnostics()
                           .stereo_motion_publication_count
                       == 1U
                && fixture.engine.MotionState().IsPriming() && valid;
    }

    const auto render_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
        fixture.engine.Render(fixture.block.data(), fixture.block.size());
    const auto render_stopped = std::chrono::steady_clock::now();

    double checksum = 0.0;
    for(const Fixture& fixture : fixtures)
    {
        for(const auto& frame : fixture.block)
        {
            checksum += static_cast<double>(frame.left + frame.right);
            valid = std::isfinite(frame.left)
                    && std::isfinite(frame.right) && valid;
        }
    }

    return {
        std::chrono::duration<double, std::nano>(event_stopped - event_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        std::chrono::duration<double, std::nano>(render_stopped
                                                  - render_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        checksum,
        valid && std::isfinite(checksum),
    };
}

bool InitializeStatePublication(const StructureSpec& structure)
{
    bool valid = true;
    for(Fixture& fixture : fixtures)
    {
        valid = valid && fixture.queue.Size() == 0U;
        fixture.engine.Init(kSampleRate, fixture.storage);
        valid = SelectStructure(fixture, structure) && valid;
        valid = QueueStereoMotionFixture(fixture) && valid;
        const ApplyResult started = ApplyPending(fixture);
        valid = started.valid && started.applied == 20U
                && started.high_cost == 12U && valid;
        for(uint8_t block = 0U; block < 10U; ++block)
            fixture.engine.Render(fixture.block.data(), fixture.block.size());
        valid = fixture.engine.CapturePerformance(&fixture.publication)
                && valid;
        fixture.publication.stereo_motion.mix           = 0.37f;
        fixture.publication.stereo_motion.rate_hz       = 1.17f;
        fixture.publication.stereo_motion.depth_seconds = 0.0023f;
        // Cover the ordering edge where volatile pressure arrived immediately
        // before the structural token and still awaits its bounded voice
        // publication.
        for(uint8_t part = 0U; part < 4U; ++part)
            fixture.engine.ChannelPressure(part, 127U);
    }
    return valid;
}

TrialResult RunStatePublication(const StructureSpec& structure)
{
    bool valid = InitializeStatePublication(structure);

    const auto event_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
    {
        fixture.engine.PublishPendingPressureTargets();
        valid = fixture.engine.PublishPerformance(fixture.publication)
                && valid;
    }
    const auto event_stopped = std::chrono::steady_clock::now();

    for(const Fixture& fixture : fixtures)
    {
        valid = fixture.engine.Diagnostics().active_voices == 8U
                && fixture.engine.Diagnostics()
                           .performance_publication_count
                       == 1U
                && fixture.engine.Diagnostics()
                           .stereo_motion_publication_count
                       == 2U
                && valid;
    }

    const auto render_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
        fixture.engine.Render(fixture.block.data(), fixture.block.size());
    const auto render_stopped = std::chrono::steady_clock::now();

    double checksum = 0.0;
    for(const Fixture& fixture : fixtures)
    {
        for(const auto& frame : fixture.block)
        {
            checksum += static_cast<double>(frame.left + frame.right);
            valid = std::isfinite(frame.left)
                    && std::isfinite(frame.right) && valid;
        }
    }

    return {
        std::chrono::duration<double, std::nano>(event_stopped - event_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        std::chrono::duration<double, std::nano>(render_stopped
                                                  - render_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        checksum,
        valid && std::isfinite(checksum),
    };
}

bool InitializeGlobalPanic(const StructureSpec& structure)
{
    bool valid = true;
    for(Fixture& fixture : fixtures)
    {
        valid = valid && fixture.queue.Size() == 0U;
        fixture.engine.Init(kSampleRate, fixture.storage);
        valid = SelectStructure(fixture, structure) && valid;
        valid = QueueStereoMotionFixture(fixture) && valid;
        const ApplyResult started = ApplyPending(fixture);
        valid = started.valid && started.applied == 20U
                && started.high_cost == 12U && valid;
        for(uint8_t block = 0U; block < 10U; ++block)
            fixture.engine.Render(fixture.block.data(), fixture.block.size());
        valid = fixture.engine.Diagnostics().active_voices == 8U && valid;
        valid = fixture.queue.Push({
                    variasynth::platform::MidiEventType::GlobalPanic,
                    0U,
                    120U,
                    0U,
                })
                && valid;
    }
    return valid;
}

TrialResult RunGlobalPanic(const StructureSpec& structure)
{
    bool valid = InitializeGlobalPanic(structure);

    const auto event_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
    {
        const ApplyResult applied = ApplyPending(fixture);
        valid = applied.valid && applied.applied == 1U
                && applied.high_cost == 1U && valid;
    }
    const auto event_stopped = std::chrono::steady_clock::now();

    const auto render_started = std::chrono::steady_clock::now();
    for(Fixture& fixture : fixtures)
        fixture.engine.Render(fixture.block.data(), fixture.block.size());
    const auto render_stopped = std::chrono::steady_clock::now();

    double checksum = 0.0;
    for(const Fixture& fixture : fixtures)
    {
        for(const auto& frame : fixture.block)
        {
            checksum += static_cast<double>(frame.left + frame.right);
            valid = std::isfinite(frame.left)
                    && std::isfinite(frame.right) && valid;
        }
        valid = fixture.engine.Diagnostics().active_voices == 0U
                && !fixture.engine.GlobalPanicActive()
                && fixture.block.back().left == 0.0f
                && fixture.block.back().right == 0.0f && valid;
    }

    return {
        std::chrono::duration<double, std::nano>(event_stopped - event_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        std::chrono::duration<double, std::nano>(render_stopped
                                                  - render_started)
                .count()
            / static_cast<double>(kBoundaryCount),
        checksum,
        valid && std::isfinite(checksum),
    };
}

using TrialFunction = TrialResult (*)(const StructureSpec&);

void Report(const char*          fixture_name,
            const StructureSpec& structure,
            TrialFunction        run,
            bool&                valid)
{
    for(std::size_t warmup = 0U; warmup < kWarmupTrials; ++warmup)
        valid = run(structure).valid && valid;

    std::array<double, kTrialCount> event_timings  = {};
    std::array<double, kTrialCount> render_timings = {};
    double                          checksum       = 0.0;
    for(std::size_t trial = 0U; trial < kTrialCount; ++trial)
    {
        const TrialResult result = run(structure);
        event_timings[trial]     = result.event_nanoseconds;
        render_timings[trial]    = result.render_nanoseconds;
        checksum += result.checksum;
        valid = result.valid && valid;
    }

    std::sort(event_timings.begin(), event_timings.end());
    std::sort(render_timings.begin(), render_timings.end());
    std::cout << std::setw(24) << std::left << fixture_name << std::setw(11)
              << structure.name << std::right << " event p50 " << std::setw(9)
              << event_timings[kTrialCount / 2U] << " ns ("
              << event_timings.front() << ".." << event_timings.back()
              << "); render p50 " << std::setw(9)
              << render_timings[kTrialCount / 2U] << " ns ("
              << render_timings.front() << ".." << render_timings.back()
              << "); checksum " << std::setprecision(6) << checksum << '\n'
              << std::setprecision(3);
}

} // namespace

int main()
{
    bool valid = true;
    std::cout << std::fixed << std::setprecision(3)
              << "Catalog callback boundary benchmark: " << kBoundaryCount
              << " engines/trial, " << kTrialCount << " measured trials\n";

    for(const StructureSpec& structure : kStructures)
        Report("fresh", structure, RunFresh, valid);

    Report("layered ch1 x4", kGlassine, RunFourPartLayer, valid);

    for(const StructureSpec& structure : kStructures)
    {
        Report("fresh filter", structure, RunFreshFilter, valid);
        Report("fresh response band", structure, RunFreshBandResponse, valid);
        Report("fresh response high", structure, RunFreshHighResponse, valid);
        Report("fresh tracked", structure, RunFreshTracked, valid);
    }

    Report("cheap CC14 x40", kGlassine, RunCheapTrackingBatch, valid);
    Report("cheap CC15 x40", kGlassine, RunCheapResponseBatch, valid);
    Report("pending", kModaline, RunPending, valid);
    Report("pending", kStringline, RunPending, valid);
    Report("pending responses", kGlassine, RunPendingResponses, valid);
    Report("live CC7", kGlassine, RunLiveLevel, valid);
    Report("live CC10", kGlassine, RunLivePan, valid);
    Report("live pressure", kPhasine, RunLivePressure, valid);
    Report("live pressure", kGlassine, RunLivePressure, valid);
    Report("live filter", kGlassine, RunLiveFilter, valid);
    Report("live tracked", kGlassine, RunLiveTrackedFilter, valid);
    Report("pending filter", kGlassine, RunPendingLiveFilter, valid);
    Report("pending tracked",
           kGlassine,
           RunPendingLiveTrackedFilter,
           valid);
    Report("live composed", kGlassine, RunLiveComposition, valid);
    Report("contour start", kGlassine, RunContourStart, valid);
    Report("motion+notes", kGlassine, RunStereoMotion, valid);
    Report("state publication", kGlassine, RunStatePublication, valid);
    Report("global panic", kGlassine, RunGlobalPanic, valid);

    return valid ? EXIT_SUCCESS : EXIT_FAILURE;
}
