#include "engine/engine.hpp"
#include "engine/factory_defaults.hpp"
#include "engine/structure_selection.hpp"

#include <cmath>
#include <limits>

namespace variasynth
{

void Engine::Init(float sample_rate, EngineStorage& storage)
{
    sample_rate_           = sample_rate;
    age_counter_           = 0U;
    diagnostics_           = {};
    previous_output_       = {};
    previous_output_valid_ = false;
    stereo_motion_program_ = {};
    stereo_motion_dirty_   = false;
    pressure_dirty_part_mask_ = 0U;
    for(auto& targets : live_target_dirty_)
        targets = 0U;
    global_panic_frames_remaining_ = 0U;

    sine_table_.Init();
    dc_blocker_left_.Init(sample_rate_);
    dc_blocker_right_.Init(sample_rate_);
    stereo_motion_.Init(
        sample_rate_, &sine_table_, storage.stereo_motion_delay);
    for(std::size_t part = 0U; part < kPartCount; ++part)
    {
        parts_[part]         = {};
        parts_[part].program = MakeFactoryDefaultProgram(
            static_cast<uint8_t>(part));
        parts_[part].midi_channel
            = DefaultMidiChannelForPart(static_cast<uint8_t>(part));
    }
    for(std::size_t index = 0U; index < kVoiceCount; ++index)
        voices_[index].Init(sample_rate_,
                            &sine_table_,
                            storage.stringline_delay_lines[index]);
    RefreshDiagnostics();
}

bool Engine::SetProgram(uint8_t part, const Program& program)
{
    if(part >= kPartCount || !IsValidProgram(program))
    {
        ++diagnostics_.rejected_program_count;
        return false;
    }

    parts_[part].program = program;
    // A replaced Program supersedes any live target staged against the old
    // one but not yet published.
    live_target_dirty_[part] = 0U;
    return true;
}

bool Engine::PublishPerformance(
    const PerformanceProgramAssignments& assignments)
{
    for(std::size_t part = 0U; part < kPartCount; ++part)
    {
        if(!IsValidProgram(assignments.programs[part]))
        {
            ++diagnostics_.rejected_performance_count;
            return false;
        }
    }

    for(std::size_t part = 0U; part < kPartCount; ++part)
    {
        parts_[part].program     = assignments.programs[part];
        live_target_dirty_[part] = 0U;
    }
    ++diagnostics_.performance_publication_count;
    ++diagnostics_.performance_generation;
    return true;
}

bool Engine::PublishPerformance(const PerformanceState& performance)
{
    if(!IsValidMidiChannelMap(performance.midi_channels))
    {
        ++diagnostics_.rejected_performance_count;
        return false;
    }
    for(std::size_t part = 0U; part < kPartCount; ++part)
    {
        if(!IsValidProgram(performance.programs[part]))
        {
            ++diagnostics_.rejected_performance_count;
            return false;
        }
    }

    const StereoMotionProgram& motion = performance.stereo_motion;
    if(!std::isfinite(motion.mix) || motion.mix < 0.0f || motion.mix > 0.5f
       || !std::isfinite(motion.rate_hz) || motion.rate_hz < 0.05f
       || motion.rate_hz > 2.0f || !std::isfinite(motion.depth_seconds)
       || motion.depth_seconds < 0.0f || motion.depth_seconds > 0.003f)
    {
        ++diagnostics_.rejected_performance_count;
        return false;
    }

    dsp::StereoMotionConfiguration prepared_motion;
    if(!dsp::TryPrepareStereoMotion(
           motion, sample_rate_, &prepared_motion)
       || !stereo_motion_.SetTarget(prepared_motion))
    {
        ++diagnostics_.rejected_performance_count;
        return false;
    }

    for(std::size_t part = 0U; part < kPartCount; ++part)
    {
        if(parts_[part].midi_channel != performance.midi_channels[part])
        {
            // A later note-off will arrive on the new channel, so the old
            // ownership must not survive the map boundary.
            AllNotesOff(static_cast<uint8_t>(part));
            parts_[part].pitch_bend_value = 8192U;
            parts_[part].channel_pressure = 0U;
            pressure_dirty_part_mask_ &= static_cast<uint8_t>(
                ~(1U << part));
        }
        parts_[part].program = performance.programs[part];
        parts_[part].midi_channel = performance.midi_channels[part];
        live_target_dirty_[part]  = 0U;
    }
    stereo_motion_program_ = motion;
    stereo_motion_dirty_   = false;
    pressure_dirty_part_mask_ = 0U;
    ++diagnostics_.stereo_motion_publication_count;
    ++diagnostics_.performance_publication_count;
    ++diagnostics_.performance_generation;
    return true;
}

bool Engine::PublishProgram(uint8_t part, const Program& program)
{
    if(part >= kPartCount || !IsValidProgram(program))
    {
        ++diagnostics_.rejected_performance_count;
        return false;
    }

    parts_[part].program     = program;
    live_target_dirty_[part] = 0U;
    // Counted with complete publications: both are one accepted state
    // transaction, which is what these diagnostics witness.
    ++diagnostics_.performance_publication_count;
    ++diagnostics_.performance_generation;
    return true;
}

bool Engine::CapturePerformance(PerformanceState* output) const
{
    if(output == nullptr)
        return false;

    PerformanceState captured;
    for(std::size_t part = 0U; part < kPartCount; ++part)
    {
        captured.programs[part] = parts_[part].program;
        captured.midi_channels[part] = parts_[part].midi_channel;
    }
    captured.stereo_motion = stereo_motion_program_;
    *output                = captured;
    return true;
}

uint8_t Engine::PartMaskForMidiChannel(uint8_t midi_channel) const
{
    if(midi_channel >= kMidiChannelCount)
        return 0U;
    uint8_t mask = 0U;
    for(uint8_t part = 0U; part < kPartCount; ++part)
    {
        if(parts_[part].midi_channel == midi_channel)
            mask |= static_cast<uint8_t>(1U << part);
    }
    return mask;
}

namespace
{

// Maps a normalized 0..1 control to an exponential range, which is how a
// listener hears time. Mirrors the production filter-cutoff law in shape.
float ExponentialRange(float normalized, float lowest, float highest)
{
    return dsp::Clamp(lowest * std::pow(highest / lowest, normalized),
                      lowest,
                      highest);
}

float ProgramLevel(const Program& program)
{
    switch(program.structure_id)
    {
        case StructureId::Invalid: return 0.0f;
        case StructureId::Modaline:
            return dsp::Clamp(program.modaline.parameters.level, 0.0f, 1.0f);
        case StructureId::Phasine:
            return dsp::Clamp(program.phasine.parameters.level, 0.0f, 1.0f);
        case StructureId::Stringline:
            return dsp::Clamp(program.stringline.parameters.level, 0.0f, 1.0f);
        case StructureId::Glassine:
            return dsp::Clamp(program.glassine.parameters.level, 0.0f, 1.0f);
    }
    return 0.0f;
}

float PitchBendSemitones(uint16_t value_14_bit)
{
    value_14_bit = value_14_bit > 16383U ? 16383U : value_14_bit;
    const float normalized
        = (static_cast<float>(value_14_bit) - 8192.0f) / 8192.0f;
    return normalized * 2.0f;
}

float PressureDepth(const Program& program)
{
    return dsp::Clamp(program.pressure_depth, -0.75f, 0.75f);
}

float PressureSource(uint8_t channel_pressure)
{
    return static_cast<float>(channel_pressure) / 127.0f;
}

float PhasinePressureBrightnessOffset(const Program& program,
                                      uint8_t        channel_pressure)
{
    return PressureDepth(program) * PressureSource(channel_pressure);
}

float GlassineEffectivePressure(const Program& program,
                                uint8_t        channel_pressure)
{
    const float base = dsp::Clamp(
        program.glassine.parameters.pressure, 0.0f, 1.0f);
    return dsp::Clamp(
        base + PressureDepth(program) * PressureSource(channel_pressure),
        0.0f,
        1.0f);
}

float GlassinePressureOffset(const Program& program,
                             uint8_t        channel_pressure)
{
    const float base = dsp::Clamp(
        program.glassine.parameters.pressure, 0.0f, 1.0f);
    return GlassineEffectivePressure(program, channel_pressure) - base;
}

float BipolarPressureDepth(uint8_t value)
{
    return value < 64U
               ? -0.75f * static_cast<float>(64U - value) / 64.0f
               : 0.75f * static_cast<float>(value - 64U) / 63.0f;
}

bool StageOutputFilterControl(OutputFilterProgram& filter,
                              uint8_t              controller,
                              uint8_t              value)
{
    switch(controller)
    {
        case 14:
            filter.key_tracking_q15
                = value < 64U
                      ? static_cast<int16_t>(
                            -(static_cast<int32_t>(
                                  dsp::kMaximumOutputFilterTrackingQ15)
                              * static_cast<int32_t>(64U - value)
                              / 64))
                      : static_cast<int16_t>(
                            static_cast<int32_t>(
                                dsp::kMaximumOutputFilterTrackingQ15)
                            * static_cast<int32_t>(value - 64U) / 63);
            return true;
        case 15:
            filter.response_q7
                = value < 64U
                      ? static_cast<int8_t>(
                            -(static_cast<int32_t>(
                                  dsp::kMaximumOutputFilterResponseQ7)
                              * static_cast<int32_t>(64U - value)
                              / 64))
                      : static_cast<int8_t>(
                            static_cast<int32_t>(
                                dsp::kMaximumOutputFilterResponseQ7)
                            * static_cast<int32_t>(value - 64U) / 63);
            return true;
        case 24:
            filter.bypass = value == 127U;
            filter.cutoff_hz
                = filter.bypass
                      ? 18000.0f
                      : ExponentialRange(static_cast<float>(value) / 126.0f,
                                         40.0f,
                                         18000.0f);
            return true;
        case 25:
            filter.resonance = static_cast<float>(value) / 127.0f;
            return true;
        case 26:
            filter.contour_octaves
                = value < 64U
                      ? -4.0f
                            * static_cast<float>(64U - value) / 64.0f
                      : 4.0f
                            * static_cast<float>(value - 64U) / 63.0f;
            return true;
        case 27:
            filter.contour_seconds
                = ExponentialRange(static_cast<float>(value) / 127.0f,
                                   0.005f,
                                   4.0f);
            return true;
        default: return false;
    }
}

// Level and pan carry identical meaning across Structures; the remaining
// controllers occupy analogous musical roles so one DAW template remains
// useful across the four Parts.
bool StageModalineControl(ModalineParameters& parameters,
                           uint8_t              controller,
                           uint8_t              value)
{
    const float normalized = static_cast<float>(value) / 127.0f;
    switch(controller)
    {
        case 7: parameters.level = normalized; break;
        case 10: parameters.pan = normalized * 2.0f - 1.0f; break;
        case 16: parameters.aspect = 0.65f + normalized * 1.20f; break;
        case 17: parameters.rigidity = normalized * 0.12f; break;
        case 18:
        case 74:
            parameters.decay_seconds
                = ExponentialRange(normalized, 0.08f, 6.0f);
            break;
        case 19: parameters.damping_tilt = normalized; break;
        case 20:
            parameters.contact_position = 0.05f + normalized * 0.90f;
            break;
        case 21:
            parameters.contact_seconds
                = ExponentialRange(normalized, 0.00025f, 0.012f);
            break;
        case 22: parameters.noise_mix = normalized; break;
        default: return false;
    }
    return true;
}

// Brightness and its decay occupy the catalog's primary timbre and time slots.
bool StagePhasineControl(PhasineParameters& parameters,
                         uint8_t            controller,
                         uint8_t            value)
{
    const float normalized = static_cast<float>(value) / 127.0f;
    switch(controller)
    {
        case 1:
            parameters.attack_seconds
                = ExponentialRange(normalized, 0.0005f, 1.0f);
            break;
        case 7: parameters.level = normalized; break;
        case 10: parameters.pan = normalized * 2.0f - 1.0f; break;
        case 16: parameters.distortion = normalized; break;
        case 17: parameters.distortion_floor = normalized; break;
        case 18:
        case 74:
            parameters.distortion_seconds
                = ExponentialRange(normalized, 0.005f, 4.0f);
            break;
        case 19: parameters.resonance = normalized; break;
        case 20:
            parameters.resonance_ratio = 1.0f + normalized * 11.0f;
            break;
        case 21:
            parameters.decay_seconds
                = ExponentialRange(normalized, 0.01f, 6.0f);
            break;
        case 22: parameters.sustain_level = normalized; break;
        case 23:
            parameters.release_seconds
                = ExponentialRange(normalized, 0.005f, 4.0f);
            break;
        default: return false;
    }
    return true;
}

// Damping and decay take the same primary timbre and time slots.
bool StageStringlineControl(StringlineParameters& parameters,
                            uint8_t               controller,
                            uint8_t               value)
{
    const float normalized = static_cast<float>(value) / 127.0f;
    switch(controller)
    {
        case 7: parameters.level = normalized; break;
        case 10: parameters.pan = normalized * 2.0f - 1.0f; break;
        case 16: parameters.damping = normalized; break;
        case 17: parameters.inharmonicity = normalized; break;
        case 18:
        case 74:
            parameters.decay_seconds
                = ExponentialRange(normalized, 0.05f, 8.0f);
            break;
        case 19: parameters.hardness = normalized; break;
        case 20:
            parameters.pickup_position = 0.02f + normalized * 0.48f;
            break;
        case 22: parameters.noise_mix = normalized; break;
        default: return false;
    }
    return true;
}

// Same controller numbers again. Pressure and speed take the slots that carry
// damping and hardness on Stringline, because they are the two that shape a
// bowed onset the way those shape a plucked one.
bool StageGlassineControl(GlassineParameters& parameters,
                          uint8_t             controller,
                          uint8_t             value)
{
    const float normalized = static_cast<float>(value) / 127.0f;
    switch(controller)
    {
        case 7: parameters.level = normalized; break;
        case 10: parameters.pan = normalized * 2.0f - 1.0f; break;
        case 16: parameters.pressure = normalized; break;
        case 17: parameters.rigidity = normalized * 0.12f; break;
        case 18:
        case 74:
            parameters.decay_seconds
                = ExponentialRange(normalized, 0.05f, 6.0f);
            break;
        case 19: parameters.speed = normalized; break;
        case 20:
            parameters.contact_point = 0.05f + normalized * 0.90f;
            break;
        case 21: parameters.aspect = 0.65f + normalized * 1.20f; break;
        case 22: parameters.damping_tilt = normalized; break;
        default: return false;
    }
    return true;
}

} // namespace

bool Engine::StageControlChange(uint8_t part,
                                uint8_t controller,
                                uint8_t value)
{
    if(part >= kPartCount || value > 127U)
        return false;

    const float normalized = static_cast<float>(value) / 127.0f;
    switch(controller)
    {
        case 28U:
            stereo_motion_program_.mix = normalized * 0.5f;
            stereo_motion_dirty_       = true;
            return false;
        case 29U:
            stereo_motion_program_.rate_hz
                = ExponentialRange(normalized, 0.05f, 2.0f);
            stereo_motion_dirty_ = true;
            return false;
        case 30U:
            stereo_motion_program_.depth_seconds = normalized * 0.003f;
            stereo_motion_dirty_                 = true;
            return false;
        default: break;
    }

    Program& program = parts_[part].program;

    if(controller == kStructureSelectController)
    {
        // Selection affects future notes only. Sounding voices keep the
        // Structure they were started with and finish naturally.
        // The retired low band is absorbed into Modaline while every accepted
        // product representative remains unchanged.
        program.structure_id = StructureFromMidiSelection(value);
        return false;
    }

    if(controller == 31U && IsKnownStructureId(program.structure_id))
    {
        program.pressure_depth = BipolarPressureDepth(value);
        live_target_dirty_[part] |= kLivePressureTarget;
        return true;
    }

    if(((controller >= 14U && controller <= 15U)
        || (controller >= 24U && controller <= 27U))
       && IsKnownStructureId(program.structure_id))
    {
        if(!StageOutputFilterControl(
               program.output_filter, controller, value))
            return false;
        // Cutoff and resonance retain their accepted live policy. Tracking,
        // response, contour depth, and contour time are immutable note-start
        // state and deliberately do not publish into a sounding or already
        // pending voice.
        if(controller != 24U && controller != 25U)
            return false;
        live_target_dirty_[part] |= kLiveOutputFilterTarget;
        return true;
    }

    bool staged = false;
    switch(program.structure_id)
    {
        case StructureId::Invalid: return false;
        case StructureId::Modaline:
            staged = StageModalineControl(program.modaline.parameters,
                                           controller,
                                           value);
            break;
        case StructureId::Phasine:
            staged = StagePhasineControl(
                program.phasine.parameters, controller, value);
            break;
        case StructureId::Stringline:
            staged = StageStringlineControl(
                program.stringline.parameters, controller, value);
            break;
        case StructureId::Glassine:
            staged = StageGlassineControl(
                program.glassine.parameters, controller, value);
            break;
    }
    if(!staged)
        return false;

    // Common level, pan, and the base output-filter controls are live for
    // every Structure. Phasine publishes brightness on controller 16;
    // Glassine publishes physical bow pressure on controller 16. CC 31 was
    // handled above as the common Program pressure-depth mapping. Every other
    // change is complete once stored and reaches the next start.
    uint8_t target = 0U;
    if(controller == 7U)
        target = kLiveLevelTarget;
    else if(controller == 10U)
        target = kLivePanTarget;
    else if(controller == 16U
            && (program.structure_id == StructureId::Phasine
                || program.structure_id == StructureId::Glassine))
        target = kLivePressureTarget;
    if(target == 0U)
        return false;
    live_target_dirty_[part] |= target;
    return true;
}

void Engine::PublishPartParameterTargets(uint8_t dirty_part_mask)
{
    uint8_t pressure_part_mask = 0U;
    for(uint8_t part = 0; part < kPartCount; ++part)
    {
        const uint8_t bit = static_cast<uint8_t>(1U << part);
        if((dirty_part_mask & bit) == 0U)
            continue;

        const uint8_t targets    = live_target_dirty_[part];
        live_target_dirty_[part] = 0U;
        // A deferred Channel Pressure byte rides along with its Part.
        if((targets & kLivePressureTarget) != 0U
           || (pressure_dirty_part_mask_ & bit) != 0U)
            pressure_part_mask |= bit;

        const Program& program = parts_[part].program;
        if(!IsValidProgram(program))
            continue;

        if((targets & kLiveLevelTarget) != 0U)
        {
            const float level = ProgramLevel(program);
            for(auto& voice : voices_)
                voice.ApplyPartLevel(part, level);
        }
        if((targets & kLivePanTarget) != 0U)
        {
            dsp::EqualPowerPanConfiguration pan;
            if(dsp::TryPrepareEqualPowerPan(ProgramPan(program), &pan))
            {
                for(auto& voice : voices_)
                    voice.ApplyPartPan(part, pan);
            }
        }
        if((targets & kLiveOutputFilterTarget) != 0U)
        {
            dsp::OutputFilterConfiguration output_filter;
            if(dsp::TryPrepareOutputFilter(program.output_filter.cutoff_hz,
                                           program.output_filter.resonance,
                                           program.output_filter.bypass,
                                           sample_rate_,
                                           &output_filter))
            {
                for(auto& voice : voices_)
                    voice.ApplyPartOutputFilter(part,
                                                program.output_filter,
                                                output_filter,
                                                sample_rate_);
            }
        }
    }

    PublishPressureTargets(pressure_part_mask);
    pressure_dirty_part_mask_ &= static_cast<uint8_t>(~dirty_part_mask);

    if(stereo_motion_dirty_)
    {
        dsp::StereoMotionConfiguration prepared;
        if(dsp::TryPrepareStereoMotion(
               stereo_motion_program_, sample_rate_, &prepared)
           && stereo_motion_.SetTarget(prepared))
            ++diagnostics_.stereo_motion_publication_count;
        stereo_motion_dirty_ = false;
    }
}

void Engine::PublishPressureTargets(uint8_t dirty_part_mask)
{
    for(uint8_t part = 0; part < kPartCount; ++part)
    {
        if((dirty_part_mask & static_cast<uint8_t>(1U << part)) == 0U)
            continue;

        const Program& program = parts_[part].program;
        if(!IsValidProgram(program))
            continue;
        const float brightness
            = dsp::Clamp(program.phasine.parameters.distortion,
                         0.0f,
                         1.0f)
              * 0.97f;
        const float pressure_offset = PhasinePressureBrightnessOffset(
            program, parts_[part].channel_pressure);
        const float glassine_pressure = GlassineEffectivePressure(
            program, parts_[part].channel_pressure);
        for(auto& voice : voices_)
            voice.ApplyPreparedPressureTargets(
                part, brightness, pressure_offset, glassine_pressure);
    }
}

void Engine::PublishPendingPressureTargets()
{
    if(pressure_dirty_part_mask_ == 0U)
        return;
    PublishPressureTargets(pressure_dirty_part_mask_);
    pressure_dirty_part_mask_ = 0U;
}

void Engine::ControlChange(uint8_t part,
                           uint8_t controller,
                           uint8_t value)
{
    if(controller == 120U)
    {
        GlobalPanic();
        return;
    }

    if(controller == 123U)
    {
        AllNotesOff(part);
        return;
    }

    const bool publish = StageControlChange(part, controller, value);
    PublishPartParameterTargets(
        publish && part < kPartCount
            ? static_cast<uint8_t>(1U << part)
            : 0U);
}

bool Engine::NoteOn(uint8_t part, uint8_t note, uint8_t velocity)
{
    if(part >= kPartCount || GlobalPanicActive())
        return false;
    if(velocity == 0U)
    {
        NoteOff(part, note);
        return true;
    }

    PreparedVoiceStart prepared;
    if(!TryPrepareVoiceStart(parts_[part].program,
                             note,
                             velocity,
                             PitchBendSemitones(
                                 parts_[part].pitch_bend_value),
                             sample_rate_,
                             &prepared))
        return false;

    float structure_modulation_offset = 0.0f;
    if(parts_[part].program.structure_id == StructureId::Phasine)
        structure_modulation_offset = PhasinePressureBrightnessOffset(
            parts_[part].program, parts_[part].channel_pressure);
    else if(parts_[part].program.structure_id == StructureId::Glassine)
        structure_modulation_offset = GlassinePressureOffset(
            parts_[part].program, parts_[part].channel_pressure);

    const std::size_t selected = SelectVoice(part);
    if(selected >= kVoiceCount)
        return false;

    if(voices_[selected].IsActive())
    {
        ++diagnostics_.stolen_voice_count;
        ++diagnostics_.incompatible_replacement_count;
    }

    if(!voices_[selected].Start(part,
                                note,
                                ++age_counter_,
                                prepared,
                                structure_modulation_offset))
        return false;

    ++diagnostics_.note_on_count;
    RefreshDiagnostics();
    return true;
}

void Engine::NoteOff(uint8_t part, uint8_t note)
{
    if(part >= kPartCount)
        return;

    std::size_t candidate = kVoiceCount;
    uint64_t    oldest    = std::numeric_limits<uint64_t>::max();
    for(std::size_t index = 0U; index < kVoiceCount; ++index)
    {
        const auto& voice = voices_[index];
        if(voice.IsActive() && voice.IsGated() && voice.Part() == part
           && voice.Note() == note && voice.Age() < oldest)
        {
            candidate = index;
            oldest    = voice.Age();
        }
    }

    if(candidate < kVoiceCount)
        voices_[candidate].Release();
    RefreshDiagnostics();
}

void Engine::PitchBend(uint8_t part, uint16_t value_14_bit)
{
    if(part >= kPartCount)
        return;

    parts_[part].pitch_bend_value
        = value_14_bit > 16383U ? 16383U : value_14_bit;
}

void Engine::ChannelPressure(uint8_t part, uint8_t value)
{
    if(part >= kPartCount || value > 127U)
        return;

    parts_[part].channel_pressure = value;
    pressure_dirty_part_mask_
        |= static_cast<uint8_t>(1U << part);
}

void Engine::AllNotesOff(uint8_t part)
{
    if(part >= kPartCount || GlobalPanicActive())
        return;

    for(auto& voice : voices_)
        voice.AllNotesOff(part);
    RefreshDiagnostics();
}

void Engine::GlobalPanic()
{
    for(auto& voice : voices_)
        voice.BeginGlobalPanic();
    // Repeated panic messages must never restart the envelope at near-unity
    // gain and create a rebound. The first request owns the exact boundary;
    // later requests can still cancel any pending state defensively.
    if(global_panic_frames_remaining_ == 0U)
        global_panic_frames_remaining_
            = static_cast<uint8_t>(kGlobalPanicFadeSamples);
    RefreshDiagnostics();
}

void Engine::Render(StereoFrame* output, std::size_t frame_count)
{
    PublishPendingPressureTargets();

    // Voice-outer accumulation into the caller's buffer. Each slot selects its
    // concrete Structure once per block instead of once per sample. Slot order
    // within a frame is unchanged, so the float summation order and therefore
    // the rendered output are identical to the frame-outer form.
    for(std::size_t frame = 0U; frame < frame_count; ++frame)
        output[frame] = {0.0f, 0.0f};
    for(auto& voice : voices_)
    {
        if(!voice.IsActive())
            continue;
        voice.ProcessBlockInto(output, frame_count);
    }

    const bool motion_was_exact_dry
        = stereo_motion_.ProcessBlock(output, frame_count, 0.24f);
    const float final_gain = motion_was_exact_dry ? 0.24f : 1.0f;

    bool force_panic_silence = false;
    for(std::size_t frame = 0U; frame < frame_count; ++frame)
    {
        float left  = output[frame].left;
        float right = output[frame].right;

        if(force_panic_silence)
        {
            left  = 0.0f;
            right = 0.0f;
        }
        else
        {
            // No validated input is known to produce a non-finite sample, but
            // one would latch in the DC blocker's recursive state and silence
            // the bus until the next panic reset, so it is dropped here.
            left  = std::isfinite(left) ? left * final_gain : 0.0f;
            right = std::isfinite(right) ? right * final_gain : 0.0f;
            left  = SoftLimit(dc_blocker_left_.Process(left));
            right = SoftLimit(dc_blocker_right_.Process(right));
        }

        if(!force_panic_silence
           && global_panic_frames_remaining_ != 0U)
        {
            const uint32_t completed
                = kGlobalPanicFadeSamples
                  - global_panic_frames_remaining_ + 1U;
            const float position
                = static_cast<float>(completed)
                  / static_cast<float>(kGlobalPanicFadeSamples);
            const float smoothstep
                = position * position * (3.0f - 2.0f * position);
            const float panic_gain = 1.0f - smoothstep;
            left *= panic_gain;
            right *= panic_gain;
            --global_panic_frames_remaining_;

            if(global_panic_frames_remaining_ == 0U)
            {
                for(auto& voice : voices_)
                    voice.FinishGlobalPanic();

                const auto motion_target
                    = stereo_motion_.TargetConfiguration();
                stereo_motion_.Reset();
                stereo_motion_.SetTarget(motion_target);
                dc_blocker_left_.Reset();
                dc_blocker_right_.Reset();
                left  = 0.0f;
                right = 0.0f;
                force_panic_silence = true;
            }
        }
        output[frame] = {left, right};

        // The 0.10 thresholds and first-frame boundary distinction are part of
        // the diagnostic protocol and remain outside the Structure seam.
        if(previous_output_valid_)
        {
            const float step = std::fmax(
                std::fabs(left - previous_output_.left),
                std::fabs(right - previous_output_.right));
            if(step > diagnostics_.maximum_output_step_hold)
                diagnostics_.maximum_output_step_hold = step;
            if(frame == 0U)
            {
                if(step > diagnostics_.maximum_boundary_step_hold)
                    diagnostics_.maximum_boundary_step_hold = step;
                if(step > 0.10f)
                    ++diagnostics_.boundary_step_over_threshold_count;
            }
            else if(step > diagnostics_.maximum_interior_step_hold)
                diagnostics_.maximum_interior_step_hold = step;
            if(step > 0.10f)
                ++diagnostics_.output_step_over_threshold_count;
        }
        previous_output_       = {left, right};
        previous_output_valid_ = true;

        const float peak = std::fmax(std::fabs(left), std::fabs(right));
        if(peak > diagnostics_.output_peak_hold)
            diagnostics_.output_peak_hold = peak;
    }

    diagnostics_.rendered_frames += frame_count;
    RefreshDiagnostics();
}

void Engine::ResetStepHolds()
{
    diagnostics_.maximum_output_step_hold   = 0.0f;
    diagnostics_.maximum_boundary_step_hold = 0.0f;
    diagnostics_.maximum_interior_step_hold = 0.0f;
}

VoiceSnapshot Engine::Voice(std::size_t index) const
{
    if(index >= kVoiceCount)
    {
        return {false,
                false,
                false,
                false,
                0U,
                0U,
                0U,
                StructureId::Invalid,
                StructureId::Invalid,
                dsp::kLowpassOutputFilterResponseQ7,
                dsp::kLowpassOutputFilterResponseQ7};
    }

    const auto& voice = voices_[index];
    return {voice.IsActive(),
            voice.IsGated(),
            voice.IsReleasing(),
            voice.IsTransitioning(),
            voice.Part(),
            voice.Note(),
            voice.Age(),
            voice.Structure(),
            voice.RenderingStructure(),
            voice.SelectedOutputFilterResponseQ7(),
            voice.RenderingOutputFilterResponseQ7()};
}

std::size_t Engine::SelectVoice(uint8_t requesting_part) const
{
#include "engine/voice_allocator_policy.inl"
}

void Engine::RefreshDiagnostics()
{
    diagnostics_.active_voices = 0U;
    for(auto& count : diagnostics_.active_by_part)
        count = 0U;

    for(const auto& voice : voices_)
    {
        if(!voice.IsActive())
            continue;
        ++diagnostics_.active_voices;
        ++diagnostics_.active_by_part[voice.Part()];
    }
}

float Engine::SoftLimit(float sample)
{
    const float magnitude = std::fabs(sample);
    if(magnitude <= 0.92f)
        return sample;

    const float excess  = magnitude - 0.92f;
    const float limited = 0.92f + 0.08f * excess / (0.08f + excess);
    return sample < 0.0f ? -limited : limited;
}

} // namespace variasynth
