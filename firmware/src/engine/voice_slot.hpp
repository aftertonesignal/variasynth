#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>

#include "engine/structure_program.hpp"

namespace variasynth
{

struct VoiceFrame
{
    float left;
    float right;
};

/**
 * Fixed-capacity lifecycle seam for the four product Structures.
 *
 * One instance of each concrete voice is resident, but only the selected
 * voice is processed. Incompatible replacement renders the old voice alone
 * to true zero, stops it, then starts and renders the new voice alone.
 */
class VoiceSlot
{
  public:
    static constexpr uint32_t kIncompatibleFadeSamples = 48U;
    // CC 7 traverses 60 dB in five milliseconds. This is fast enough for
    // performance mutes and level gestures while removing 7-bit steps.
    static constexpr float kLevelSmoothingSeconds = 0.005f;
    static constexpr float kLevelConvergenceEpsilon = 0.001f;

    VoiceSlot() = default;
    VoiceSlot(const VoiceSlot&) = delete;
    VoiceSlot& operator=(const VoiceSlot&) = delete;

    void Init(float                 sample_rate,
              const dsp::SineTable* sine_table,
              StringlineDelayLine&  stringline_delay_line)
    {
        level_coefficient_
            = sample_rate > 1.0f
                  ? 1.0f
                        - std::exp(-dsp::kLnOneThousand
                                   / (kLevelSmoothingSeconds * sample_rate))
                  : 1.0f;
        pan_.Init(sample_rate);
        output_filter_.Init(sample_rate);
        modaline_.Stop();
        phasine_.Init(sample_rate, sine_table);
        stringline_.Init(sample_rate, sine_table, stringline_delay_line);
        glassine_.Init(sample_rate, sine_table);
        ResetLifecycle();
    }

    void Reset()
    {
        modaline_.Stop();
        phasine_.Reset();
        stringline_.Reset();
        glassine_.Reset();
        ResetLifecycle();
    }

    bool Start(uint8_t                   part,
               uint8_t                   note,
               uint64_t                  age,
               const PreparedVoiceStart& prepared,
               float structure_modulation_offset = 0.0f)
    {
        if(!prepared.valid || !IsKnownStructureId(prepared.structure_id)
           || !std::isfinite(structure_modulation_offset)
           || !std::isfinite(prepared.level)
           || !dsp::IsValidEqualPowerPanConfiguration(prepared.pan)
           || !dsp::IsValidOutputFilterConfiguration(
               prepared.output_filter)
           || !dsp::IsValidOutputFilterContourConfiguration(
               prepared.output_filter_contour)
           || !dsp::IsValidOutputFilterResponse(
               prepared.output_filter_response_q7))
            return false;

        if(pending_.valid)
        {
            SetPending(part,
                       note,
                       age,
                       prepared,
                       structure_modulation_offset);
            return true;
        }

        if(!CurrentVoiceIsActive())
        {
            StartFresh(part,
                       note,
                       age,
                       prepared,
                       structure_modulation_offset);
            transition_       = Transition::Stable;
            transition_index_ = 0U;
            current_gain_     = 1.0f;
            fade_start_gain_  = 1.0f;
            return true;
        }

        SetPending(part,
                   note,
                   age,
                   prepared,
                   structure_modulation_offset);
        BeginFadeOut();
        return true;
    }

    void Release()
    {
        if(pending_.valid)
        {
            if(IsGatedStructure(pending_.prepared.structure_id))
                pending_.gated = false;
            return;
        }

        if(!current_valid_)
            return;
        if(current_structure_ == StructureId::Phasine)
            phasine_.Release();
        else if(current_structure_ == StructureId::Glassine)
            glassine_.Release();
    }

    /**
     * One Part pressure publication with typed destinations selected by each
     * physical voice tag. A pending recipient and its fading donor may have
     * different tags, so selection remains local to the slot rather than the
     * currently selected Program.
     */
    void ApplyPreparedPressureTargets(
        uint8_t part,
        float   phasine_absolute_peak,
        float   phasine_pressure_offset,
        float   glassine_effective_pressure)
    {
        if(current_valid_ && part_ == part)
        {
            if(current_structure_ == StructureId::Phasine)
            {
                if(std::isfinite(phasine_absolute_peak)
                   && std::isfinite(phasine_pressure_offset))
                    phasine_.SetPreparedBrightness(
                        phasine_absolute_peak,
                        phasine_pressure_offset);
            }
            else if(current_structure_ == StructureId::Glassine)
            {
                if(std::isfinite(glassine_effective_pressure))
                    glassine_.SetPreparedPressure(
                        glassine_effective_pressure);
            }
        }

        if(pending_.valid && pending_.part == part)
        {
            if(pending_.prepared.structure_id == StructureId::Phasine)
            {
                if(std::isfinite(phasine_absolute_peak)
                   && std::isfinite(phasine_pressure_offset))
                    pending_.structure_modulation_offset
                        = PhasineBrightnessOffset(pending_.prepared.phasine,
                                                  phasine_absolute_peak,
                                                  phasine_pressure_offset);
            }
            else if(pending_.prepared.structure_id == StructureId::Glassine)
            {
                if(std::isfinite(glassine_effective_pressure))
                {
                    pending_.prepared.glassine.friction_scale_target
                        = kGlassineFrictionFloor
                          + kGlassineFrictionRange
                                * glassine_effective_pressure
                                * pending_.prepared.glassine.note_velocity;
                    // The absolute target now lives in the immutable pending
                    // snapshot; no original note-start offset may be applied
                    // again at commit.
                    pending_.structure_modulation_offset = 0.0f;
                }
            }
        }
    }

    /** Common live level for every sounding or pending voice on this Part. */
    void ApplyPartLevel(uint8_t part, float level)
    {
        if(!std::isfinite(level))
            return;
        level = dsp::Clamp(level, 0.0f, 1.0f);

        if(current_valid_ && part_ == part)
        {
            level_target_ = level;
            if(std::fabs(level_target_ - level_current_)
               <= kLevelConvergenceEpsilon)
            {
                level_current_ = level_target_;
                level_moving_  = false;
            }
            else
                level_moving_ = true;
        }

        // A pending source has no concrete DSP state before the donor reaches
        // exact zero. Update its immutable start snapshot instead of starting
        // it early or leaking the donor's smoother across Parts.
        if(pending_.valid && pending_.part == part)
            pending_.prepared.level = level;
    }

    /** Common live equal-power pan for this Part's voice or pending start. */
    void ApplyPartPan(
        uint8_t part, const dsp::EqualPowerPanConfiguration& configuration)
    {
        if(!dsp::IsValidEqualPowerPanConfiguration(configuration))
            return;
        if(current_valid_ && part_ == part)
            pan_.SetTarget(configuration);
        if(pending_.valid && pending_.part == part)
            pending_.prepared.pan = configuration;
    }

    /** Common live post-Structure filter for this Part's voice or pending start. */
    void ApplyPartOutputFilter(
        uint8_t                               part,
        const dsp::OutputFilterConfiguration& configuration)
    {
        if(!dsp::IsValidOutputFilterConfiguration(configuration))
            return;
        if(current_valid_ && part_ == part)
            output_filter_.SetTarget(configuration);
        if(pending_.valid && pending_.part == part)
            pending_.prepared.output_filter = configuration;
    }

    /**
     * Common live filter base while preserving each note's captured tracking.
     *
     * The already-prepared neutral target keeps reset/default publication on
     * its established one-target path. Non-neutral current and pending notes
     * prepare their distinct physical-Hz targets outside sample processing.
     */
    void ApplyPartOutputFilter(
        uint8_t                               part,
        const OutputFilterProgram&            program,
        const dsp::OutputFilterConfiguration& neutral_configuration,
        float                                 sample_rate)
    {
        if(!IsFinite(program)
           || !dsp::IsValidOutputFilterConfiguration(
               neutral_configuration)
           || !std::isfinite(sample_rate) || sample_rate <= 0.0f)
            return;

        const auto prepare_target
            = [&](float key_ratio,
                  dsp::OutputFilterConfiguration& target) {
                  if(key_ratio == 1.0f)
                  {
                      target = neutral_configuration;
                      return true;
                  }
                  return dsp::TryPrepareTrackedOutputFilter(
                      program.cutoff_hz,
                      program.resonance,
                      program.bypass,
                      key_ratio,
                      sample_rate,
                      &target);
              };

        if(current_valid_ && part_ == part)
        {
            dsp::OutputFilterConfiguration target;
            if(prepare_target(output_filter_.KeyRatio(), target))
                output_filter_.SetTarget(target);
        }
        if(pending_.valid && pending_.part == part)
        {
            dsp::OutputFilterConfiguration target;
            if(prepare_target(
                   pending_.prepared.output_filter_contour.key_ratio,
                   target))
                pending_.prepared.output_filter = target;
        }
    }

    void AllNotesOff(uint8_t part)
    {
        if(pending_.valid && pending_.part == part)
        {
            pending_.valid = false;
            pending_.gated = false;
        }

        if(!current_valid_ || part_ != part)
            return;
        // Every Structure must be told, and told through its own object. This
        // previously fell through to modaline_.Stop() for Stringline and
        // Glassine, which stopped a voice that was not sounding and left the
        // real one gated and running. Glassine made that visible because it is
        // the only Structure that sustains indefinitely while gated.
        switch(current_structure_)
        {
            case StructureId::Invalid: break;
            case StructureId::Phasine:
                phasine_.Release();
                break;
            case StructureId::Glassine:
                glassine_.Release();
                break;
            case StructureId::Modaline:
                modaline_.Stop();
                current_valid_ = false;
                output_filter_.Reset();
                break;
            case StructureId::Stringline:
                stringline_.Stop();
                current_valid_ = false;
                output_filter_.Reset();
                break;
        }
    }

    /**
     * Cancels a replacement recipient before the Engine's global output fade.
     * The currently rendered donor remains alive behind that one master fade
     * until the Engine reaches the exact-zero boundary.
     */
    void BeginGlobalPanic()
    {
        pending_ = {};
    }

    /** Stops the physical source at the Engine's global exact-zero boundary. */
    void FinishGlobalPanic()
    {
        StopCurrentVoice();
        ResetLifecycle();
    }

    VoiceFrame Process()
    {
        const VoiceFrame panned = ApplyCurrentPan(ProcessCurrentVoice());
        const VoiceFrame filtered = ApplyOutputFilter(panned);
        if(!current_valid_)
            output_filter_.Reset();
        const VoiceFrame rendered = ApplyCurrentLevel(filtered);
        if(transition_ == Transition::Stable)
            return rendered;
        float            gain     = current_gain_;

        switch(transition_)
        {
            case Transition::Stable: break;

            case Transition::FadeOut:
                gain = fade_start_gain_
                       * (1.0f - SmoothStep(AdvanceTransition()));
                current_gain_ = gain;
                break;

            case Transition::FadeIn:
                gain          = SmoothStep(AdvanceTransition());
                current_gain_ = gain;
                break;
        }

        const VoiceFrame output = {
            rendered.left * gain,
            rendered.right * gain,
        };

        if(transition_index_ >= kIncompatibleFadeSamples)
        {
            if(transition_ == Transition::FadeOut)
                CommitPendingStart();
            else if(transition_ == Transition::FadeIn)
            {
                transition_       = Transition::Stable;
                transition_index_ = 0U;
                current_gain_     = 1.0f;
                fade_start_gain_  = 1.0f;
            }
        }

        return output;
    }

    /**
     * Accumulates a run of frames into a caller-owned buffer.
     *
     * The concrete Structure is selected once per run rather than once per
     * sample. Per-frame summation order across slots is unchanged, because the
     * caller still adds slot 0 before slot 1 into the same accumulator, so
     * the per-frame floating-point summation order remains deterministic.
     *
     * A slot in a replacement transition falls back to the per-sample path,
     * which keeps the fade sample-accurate. Transitions are 48 samples and
     * bounded. The hoisted path therefore covers a settled voice whose
     * output filter is an exact dry bypass. A voice with an engaged filter,
     * which includes every factory Program, renders per sample, and that is
     * the path the recorded render profiles measure.
     */
    template <typename Frame>
    void ProcessBlockInto(Frame* accumulator, std::size_t frame_count)
    {
        // Any engaged filter uses the bounded scalar path. Exact dry bypass
        // retains the original Structure-hoisted block loops with no
        // per-sample filter check or arithmetic.
        if(transition_ != Transition::Stable || level_moving_
           || pan_.IsMoving()
           || !output_filter_.IsExactBypass())
        {
            for(std::size_t index = 0; index < frame_count; ++index)
            {
                const VoiceFrame frame = Process();
                accumulator[index].left += frame.left;
                accumulator[index].right += frame.right;
            }
            return;
        }

        if(!current_valid_)
            return;

        const auto& pan = pan_.CurrentConfiguration();

        switch(current_structure_)
        {
            case StructureId::Invalid:
                current_valid_ = false;
                output_filter_.Reset();
                return;

            case StructureId::Modaline:
                for(std::size_t index = 0; index < frame_count; ++index)
                {
                    const auto frame = modaline_.Process();
                    accumulator[index].left
                        += frame.left * pan.left * level_current_;
                    accumulator[index].right
                        += frame.right * pan.right * level_current_;
                    if(!modaline_.IsActive())
                    {
                        current_valid_ = false;
                        output_filter_.Reset();
                        return;
                    }
                }
                break;

            case StructureId::Phasine:
                for(std::size_t index = 0; index < frame_count; ++index)
                {
                    const auto frame = phasine_.Process();
                    accumulator[index].left
                        += frame.left * pan.left * level_current_;
                    accumulator[index].right
                        += frame.right * pan.right * level_current_;
                    if(!phasine_.IsActive())
                    {
                        current_valid_ = false;
                        output_filter_.Reset();
                        return;
                    }
                }
                break;

            case StructureId::Stringline:
                for(std::size_t index = 0; index < frame_count; ++index)
                {
                    const auto frame = stringline_.Process();
                    accumulator[index].left
                        += frame.left * pan.left * level_current_;
                    accumulator[index].right
                        += frame.right * pan.right * level_current_;
                    if(!stringline_.IsActive())
                    {
                        current_valid_ = false;
                        output_filter_.Reset();
                        return;
                    }
                }
                break;

            case StructureId::Glassine:
                for(std::size_t index = 0; index < frame_count; ++index)
                {
                    const auto frame = glassine_.Process();
                    accumulator[index].left
                        += frame.left * pan.left * level_current_;
                    accumulator[index].right
                        += frame.right * pan.right * level_current_;
                    if(!glassine_.IsActive())
                    {
                        current_valid_ = false;
                        output_filter_.Reset();
                        return;
                    }
                }
                break;
        }
    }

    bool IsActive() const
    {
        return pending_.valid || CurrentVoiceIsActive();
    }

    bool IsGated() const
    {
        if(pending_.valid)
            return IsGatedStructure(pending_.prepared.structure_id)
                   && pending_.gated;
        if(!current_valid_)
            return false;
        switch(current_structure_)
        {
            case StructureId::Invalid: return false;
            case StructureId::Phasine:   return phasine_.IsGated();
            case StructureId::Glassine:  return glassine_.IsGated();
            case StructureId::Modaline:
            case StructureId::Stringline: return false;
        }
        return false;
    }

    bool IsReleasing() const
    {
        if(pending_.valid)
            return !IsGatedStructure(pending_.prepared.structure_id)
                   || !pending_.gated;
        if(!current_valid_)
            return false;
        switch(current_structure_)
        {
            case StructureId::Invalid: return false;
            case StructureId::Phasine:   return !phasine_.IsGated();
            case StructureId::Glassine:  return !glassine_.IsGated();
            case StructureId::Modaline:  return modaline_.IsActive();
            case StructureId::Stringline: return stringline_.IsActive();
        }
        return false;
    }

    bool IsTransitioning() const
    {
        return transition_ != Transition::Stable;
    }

    StructureId Structure() const
    {
        return pending_.valid ? pending_.prepared.structure_id
                              : current_structure_;
    }

    StructureId RenderingStructure() const { return current_structure_; }
    int8_t SelectedOutputFilterResponseQ7() const
    {
        return pending_.valid ? pending_.prepared.output_filter_response_q7
                              : output_filter_.ResponseQ7();
    }
    int8_t RenderingOutputFilterResponseQ7() const
    {
        return output_filter_.ResponseQ7();
    }
    uint8_t     Part() const { return pending_.valid ? pending_.part : part_; }
    uint8_t     Note() const { return pending_.valid ? pending_.note : note_; }
    uint64_t    Age() const { return pending_.valid ? pending_.age : age_; }
    const dsp::EqualPowerPan& PanState() const { return pan_; }

  private:
    enum class Transition : uint8_t
    {
        Stable,
        FadeOut,
        FadeIn,
    };

    struct PendingStart
    {
        PreparedVoiceStart prepared;
        uint64_t           age                  = 0U;
        float              structure_modulation_offset = 0.0f;
        uint8_t            part                 = 0U;
        uint8_t            note                 = 0U;
        bool               valid                = false;
        bool               gated                = false;
    };

    static float SmoothStep(float position)
    {
        return position * position * (3.0f - 2.0f * position);
    }

    float AdvanceTransition()
    {
        if(transition_index_ < kIncompatibleFadeSamples)
            ++transition_index_;
        return static_cast<float>(transition_index_)
               / static_cast<float>(kIncompatibleFadeSamples);
    }

    bool CurrentVoiceIsActive() const
    {
        if(!current_valid_)
            return false;
        switch(current_structure_)
        {
            case StructureId::Invalid: return false;
            case StructureId::Modaline: return modaline_.IsActive();
            case StructureId::Phasine:
                return phasine_.IsActive();
            case StructureId::Stringline:
                return stringline_.IsActive();
            case StructureId::Glassine:
                return glassine_.IsActive();
        }
        return false;
    }

    VoiceFrame ProcessCurrentVoice()
    {
        if(!current_valid_)
            return {0.0f, 0.0f};

        VoiceFrame output = {};
        switch(current_structure_)
        {
            case StructureId::Invalid:
                current_valid_ = false;
                break;

            case StructureId::Modaline:
            {
                const auto modal_output = modaline_.Process();
                output = {modal_output.left, modal_output.right};
                if(!modaline_.IsActive())
                    current_valid_ = false;
                break;
            }

            case StructureId::Phasine:
            {
                const auto pd_output = phasine_.Process();
                output = {pd_output.left, pd_output.right};
                if(!phasine_.IsActive())
                    current_valid_ = false;
                break;
            }

            case StructureId::Stringline:
            {
                const auto sl_output = stringline_.Process();
                output = {sl_output.left, sl_output.right};
                if(!stringline_.IsActive())
                    current_valid_ = false;
                break;
            }

            case StructureId::Glassine:
            {
                const auto gl_output = glassine_.Process();
                output = {gl_output.left, gl_output.right};
                if(!glassine_.IsActive())
                    current_valid_ = false;
                break;
            }
        }
        return output;
    }

    VoiceFrame ApplyCurrentLevel(const VoiceFrame& frame)
    {
        if(level_moving_)
        {
            level_current_ += level_coefficient_
                              * (level_target_ - level_current_);
            if(std::fabs(level_target_ - level_current_)
               <= kLevelConvergenceEpsilon)
            {
                level_current_ = level_target_;
                level_moving_  = false;
            }
        }
        return {
            frame.left * level_current_,
            frame.right * level_current_,
        };
    }

    VoiceFrame ApplyCurrentPan(const VoiceFrame& frame)
    {
        const auto output = pan_.Process(frame.left);
        return {output.left, output.right};
    }

    VoiceFrame ApplyOutputFilter(const VoiceFrame& frame)
    {
        const auto output = output_filter_.Process(frame.left, frame.right);
        return {output.left, output.right};
    }

    void SetPending(uint8_t                   part,
                    uint8_t                   note,
                    uint64_t                  age,
                    const PreparedVoiceStart& prepared,
                    float structure_modulation_offset)
    {
        pending_.prepared = prepared;
        pending_.age      = age;
        pending_.part     = part;
        pending_.note     = note;
        if(prepared.structure_id == StructureId::Phasine)
            pending_.structure_modulation_offset
                = dsp::Clamp(structure_modulation_offset, -0.97f, 0.97f);
        else if(prepared.structure_id == StructureId::Glassine)
            pending_.structure_modulation_offset
                = dsp::Clamp(structure_modulation_offset, -1.0f, 1.0f);
        else
            pending_.structure_modulation_offset = 0.0f;
        pending_.valid    = true;
        pending_.gated = IsGatedStructure(prepared.structure_id);
    }

    void BeginFadeOut()
    {
        fade_start_gain_  = current_gain_;
        transition_       = Transition::FadeOut;
        transition_index_ = 0U;
    }

    void StopCurrentVoice()
    {
        if(!current_valid_)
            return;
        if(current_structure_ == StructureId::Phasine)
            phasine_.Stop();
        else if(current_structure_ == StructureId::Stringline)
            stringline_.Stop();
        else if(current_structure_ == StructureId::Glassine)
            glassine_.Stop();
        else
            modaline_.Stop();
        current_valid_ = false;
        output_filter_.Reset();
    }

    void StartFresh(uint8_t                   part,
                    uint8_t                   note,
                    uint64_t                  age,
                    const PreparedVoiceStart& prepared,
                    float structure_modulation_offset)
    {
        StopCurrentVoice();
        current_structure_ = prepared.structure_id;
        part_               = part;
        note_               = note;
        age_                = age;
        level_current_      = dsp::Clamp(prepared.level, 0.0f, 1.0f);
        level_target_       = level_current_;
        level_moving_       = false;
        pan_.Start(prepared.pan);
        output_filter_.Start(prepared.output_filter,
                             prepared.output_filter_contour,
                             prepared.output_filter_response_q7);
        switch(current_structure_)
        {
            case StructureId::Invalid:
                current_valid_ = false;
                return;

            case StructureId::Modaline:
                modaline_.Start(prepared.modaline);
                break;

            case StructureId::Phasine:
                modaline_.Stop();
                stringline_.Stop();
                phasine_.Start(prepared.phasine,
                               structure_modulation_offset);
                break;

            case StructureId::Stringline:
                modaline_.Stop();
                phasine_.Stop();
                glassine_.Stop();
                stringline_.Start(prepared.stringline);
                break;

            case StructureId::Glassine:
                modaline_.Stop();
                phasine_.Stop();
                stringline_.Stop();
                glassine_.Start(prepared.glassine,
                                structure_modulation_offset);
                break;
        }
        current_valid_ = true;
    }

    void CommitPendingStart()
    {
        StopCurrentVoice();
        // A ring-out Structure always commits; a gated one commits only if it
        // is still held. Testing for Modaline alone silently discarded pending
        // Stringline, Phasine, and Glassine replacements after the donor faded.
        if(pending_.valid
           && (!IsGatedStructure(pending_.prepared.structure_id)
               || pending_.gated))
        {
            StartFresh(pending_.part,
                       pending_.note,
                       pending_.age,
                       pending_.prepared,
                       pending_.structure_modulation_offset);
            pending_.valid   = false;
            pending_.gated   = false;
            transition_       = Transition::FadeIn;
            transition_index_ = 0U;
            current_gain_     = 0.0f;
            fade_start_gain_  = 0.0f;
        }
        else
        {
            pending_.valid    = false;
            pending_.gated    = false;
            transition_       = Transition::Stable;
            transition_index_ = 0U;
            current_gain_     = 1.0f;
            fade_start_gain_  = 1.0f;
        }
    }

    void ResetLifecycle()
    {
        pending_           = {};
        current_structure_ = StructureId::Modaline;
        transition_        = Transition::Stable;
        transition_index_  = 0U;
        current_gain_      = 1.0f;
        fade_start_gain_   = 1.0f;
        level_current_     = 1.0f;
        level_target_      = 1.0f;
        level_moving_      = false;
        pan_.Reset();
        output_filter_.Reset();
        age_               = 0U;
        part_              = 0U;
        note_              = 0U;
        current_valid_     = false;
    }

    ModalineVoice       modaline_;
    PhasineVoice         phasine_;
    StringlineVoice      stringline_;
    GlassineVoice        glassine_;
    dsp::EqualPowerPan   pan_;
    dsp::StereoOutputFilter output_filter_;
    PendingStart    pending_;
    StructureId     current_structure_ = StructureId::Modaline;
    Transition      transition_        = Transition::Stable;
    uint32_t        transition_index_  = 0U;
    float           current_gain_      = 1.0f;
    float           fade_start_gain_   = 1.0f;
    float           level_current_     = 1.0f;
    float           level_target_      = 1.0f;
    float           level_coefficient_ = 1.0f;
    uint64_t        age_               = 0U;
    uint8_t         part_              = 0U;
    uint8_t         note_              = 0U;
    bool            level_moving_      = false;
    bool            current_valid_     = false;
};

#if defined(__ARM_EABI__)
static_assert(sizeof(VoiceSlot) == 1384U,
              "Arm physical voice slot must remain 1384 bytes");
#else
static_assert(sizeof(VoiceSlot) == 1400U,
              "host physical voice slot must remain 1400 bytes");
#endif

} // namespace variasynth
