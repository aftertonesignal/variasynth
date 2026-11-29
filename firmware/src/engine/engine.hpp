#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>

#include "dsp/stereo_motion.hpp"
#include "engine/performance_state.hpp"
#include "engine/voice_slot.hpp"

namespace variasynth
{

static constexpr std::size_t kVoiceSlotCount = 8U;

/**
 * Caller-owned bulk storage for the catalog engine.
 *
 * This object must remain separate from Engine in embedded code: the engine
 * contains non-zero defaults and therefore lives in initialized data, while
 * these all-zero Structure and master-effect delay lines belong in BSS. It
 * must outlive the engine after Init binds all physical histories.
 */
struct alignas(32) EngineStorage
{
    std::array<StringlineDelayLine, kVoiceSlotCount>
        stringline_delay_lines = {};
    dsp::StereoMotionDelayStorage stereo_motion_delay;
};

static_assert(sizeof(EngineStorage) == 36864U,
              "catalog and effect delay pool must remain exactly 36 KiB");
static_assert(alignof(EngineStorage) == 32U,
              "catalog and effect delay pool must remain 32-byte aligned");
static_assert(offsetof(EngineStorage, stereo_motion_delay) == 32768U,
              "stereo-motion history must follow eight distinct Stringline lines");

struct EngineDiagnostics
{
    uint32_t active_voices                  = 0U;
    uint32_t active_by_part[4]              = {};
    uint32_t note_on_count                  = 0U;
    uint32_t stolen_voice_count             = 0U;
    // Retained for diagnostic-protocol continuity. No product Machine has a
    // compatible state-continuous retarget, so product fixtures keep it zero.
    uint32_t compatible_retarget_count      = 0U;
    uint32_t incompatible_replacement_count = 0U;
    uint32_t rejected_program_count         = 0U;
    uint32_t performance_publication_count  = 0U;
    uint32_t rejected_performance_count     = 0U;
    uint32_t stereo_motion_publication_count = 0U;
    // Per-frame observational bookkeeping read by both firmware backends.
    uint32_t output_step_over_threshold_count   = 0U;
    uint32_t boundary_step_over_threshold_count = 0U;
    uint64_t rendered_frames                = 0U;
    uint64_t performance_generation         = 0U;
    float    output_peak_hold               = 0.0f;
    float    maximum_output_step_hold       = 0.0f;
    float    maximum_boundary_step_hold     = 0.0f;
    float    maximum_interior_step_hold     = 0.0f;
};

struct VoiceSnapshot
{
    bool        active;
    bool        gated;
    bool        releasing;
    bool        transitioning;
    uint8_t     part;
    uint8_t     note;
    uint64_t    age;
    StructureId structure;
    StructureId rendering_structure;
    int8_t      selected_output_filter_response_q7;
    int8_t      rendering_output_filter_response_q7;
};

/** Four-Part/eight-slot composition of the four product Structures. */
class Engine
{
  public:
    using Frame   = StereoFrame;
    using Storage = EngineStorage;

    static constexpr std::size_t kPartCount  = 4U;
    static constexpr std::size_t kVoiceCount = kVoiceSlotCount;
    static constexpr uint32_t kGlobalPanicFadeSamples = 48U;

    Engine() = default;
    Engine(const Engine&) = delete;
    Engine& operator=(const Engine&) = delete;

    void Init(float sample_rate, EngineStorage& storage);

    bool SetProgram(uint8_t part, const Program& program);
    /** An out-of-range Part reads Part 0 instead of indexing past the array. */
    const Program& PartProgram(uint8_t part) const
    {
        return parts_[part < kPartCount ? part : 0U].program;
    }
    bool PublishPerformance(
        const PerformanceProgramAssignments& assignments);
    bool PublishPerformance(const PerformanceState& performance);
    /**
     * Replaces one Part's Program at the publication boundary and nothing
     * else. The other Parts, the MIDI channel map, and stereo motion keep
     * their live state, including any control edits made since they were
     * last published: a control change is a performance gesture, and an
     * update to one Part must not undo gestures on another.
     */
    bool PublishProgram(uint8_t part, const Program& program);
    bool CapturePerformance(PerformanceState* output) const;
    uint8_t PartMidiChannel(uint8_t part) const
    {
        return part < kPartCount ? parts_[part].midi_channel : 0xffU;
    }
    /** Fixed four-Part lookup; one channel may address several layered Parts. */
    uint8_t PartMaskForMidiChannel(uint8_t midi_channel) const;

    /**
     * Routes a control change to whichever Structure the Part currently holds.
     *
     * Controller 119 selects the Structure for future notes through the shared
     * product map. Sounding voices are never disturbed by a selection.
     *
     * Global CC 28–30 stage one shared stereo-motion target. The remaining
     * controllers use the same numbers for every Structure so a
     * DAW template built for one Part works on any other. CC 31 owns one
     * Program pressure depth; Phasine CC 16 brightness and Glassine CC 16 bow
     * pressure compose with it at typed physical-voice destinations.
     * ChannelPressure stores one Part byte, and its final value is published
     * once at the immediately following Render boundary. Other targets reach
     * the next note. Common CC 7 level, CC 10 equal-power pan, and CC 24/25
     * output-filter targets reach every active and pending voice on the Part
     * through physical-voice state. CC 26/27 filter-contour depth/time, CC 14
     * key tracking, and CC 15 response remain next-strike state.
     */
    bool StageControlChange(uint8_t part, uint8_t controller, uint8_t value);
    /**
     * Publishes the live targets staged for each Part in the mask.
     *
     * Only the targets whose controls were staged since that Part's last
     * publication are sent. Level and pan are stored per Machine, so
     * republishing all of them after one control would move a voice still
     * ringing from a previously selected Machine to the newly selected
     * Machine's values.
     */
    void PublishPartParameterTargets(uint8_t dirty_part_mask);
    /** Publish any deferred volatile pressure before a structural boundary. */
    void PublishPendingPressureTargets();
    void ControlChange(uint8_t part, uint8_t controller, uint8_t value);

    bool NoteOn(uint8_t part, uint8_t note, uint8_t velocity);
    void NoteOff(uint8_t part, uint8_t note);
    void PitchBend(uint8_t part, uint16_t value_14_bit);
    void ChannelPressure(uint8_t part, uint8_t value);
    void AllNotesOff(uint8_t part);
    void GlobalPanic();
    bool GlobalPanicActive() const
    {
        return global_panic_frames_remaining_ != 0U;
    }

    void Render(StereoFrame* output, std::size_t frame_count);
    void ResetStepHolds();

    const EngineDiagnostics& Diagnostics() const
    {
        return diagnostics_;
    }
    VoiceSnapshot Voice(std::size_t index) const;
    const StereoMotionProgram& MotionProgram() const
    {
        return stereo_motion_program_;
    }
    const dsp::StereoMotion& MotionState() const { return stereo_motion_; }

  private:
    struct Part
    {
        Program program;
        uint16_t pitch_bend_value = 8192U;
        uint8_t  channel_pressure = 0U;
        uint8_t  midi_channel = 0U;
    };

    // Live targets a staged control can request for its Part.
    static constexpr uint8_t kLiveLevelTarget        = 0x01U;
    static constexpr uint8_t kLivePanTarget          = 0x02U;
    static constexpr uint8_t kLiveOutputFilterTarget = 0x04U;
    static constexpr uint8_t kLivePressureTarget     = 0x08U;

    std::size_t SelectVoice(uint8_t requesting_part) const;
    void        RefreshDiagnostics();
    void        PublishPressureTargets(uint8_t dirty_part_mask);
    static float SoftLimit(float sample);

    dsp::SineTable    sine_table_;
    VoiceSlot         voices_[kVoiceCount];
    Part              parts_[kPartCount];
    dsp::DcBlocker    dc_blocker_left_;
    dsp::DcBlocker    dc_blocker_right_;
    dsp::StereoMotion stereo_motion_;
    StereoMotionProgram stereo_motion_program_;
    float             sample_rate_ = 48000.0f;
    uint64_t          age_counter_  = 0U;
    EngineDiagnostics diagnostics_;
    StereoFrame       previous_output_       = {};
    bool              previous_output_valid_ = false;
    bool              stereo_motion_dirty_   = false;
    uint8_t           pressure_dirty_part_mask_ = 0U;
    uint8_t           live_target_dirty_[kPartCount] = {};
    // One byte holds the whole fade and keeps the resident size unchanged.
    uint8_t           global_panic_frames_remaining_ = 0U;
};

static_assert(Engine::kGlobalPanicFadeSamples <= 255U,
              "the global panic countdown is stored in one byte");

static_assert(sizeof(Engine) <= 20368U,
              "catalog Engine exceeds the declared resident ceiling");

} // namespace variasynth
