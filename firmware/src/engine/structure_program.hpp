#pragma once

#include <cmath>
#include <cstdint>
#include <type_traits>

#include "dsp/equal_power_pan.hpp"
#include "dsp/output_filter.hpp"
#include "structures/modaline.hpp"
#include "structures/phasine.hpp"
#include "structures/glassine.hpp"
#include "structures/stringline.hpp"

namespace variasynth
{

enum class StructureId : uint8_t
{
    Invalid = 0U,
    Modaline = 1U,
    Phasine = 2U,
    Stringline = 3U,
    Glassine = 4U,
};

/** Brings Modaline's absolute level into the accepted eight-voice catalog
 *  range. The exact fixture and derivation are recorded in the catalog level
 *  correction experiment. */
static constexpr float kModalineLevelCalibration = 4.0f;

/**
 * Whether a Structure responds to note-off.
 *
 * Gated Structures sustain until released. Ring-out Structures are struck and
 * decay on their own, so note-off is a no-op for them and the voice frees
 * itself when its energy falls away.
 *
 * This is the single authority for that distinction. Every lifecycle site must
 * consult it rather than testing for a specific Structure, which is how
 * note-off silently stopped reaching Phasine and Glassine.
 */
constexpr bool IsGatedStructure(StructureId structure_id)
{
    return structure_id == StructureId::Phasine
           || structure_id == StructureId::Glassine;
}

inline bool IsKnownStructureId(StructureId structure_id)
{
    return structure_id == StructureId::Modaline
           || structure_id == StructureId::Phasine
           || structure_id == StructureId::Stringline
           || structure_id == StructureId::Glassine;
}

inline bool IsFinite(const ModalineParameters& parameters)
{
    return std::isfinite(parameters.aspect)
           && std::isfinite(parameters.rigidity)
           && std::isfinite(parameters.decay_seconds)
           && std::isfinite(parameters.damping_tilt)
           && std::isfinite(parameters.contact_position)
           && std::isfinite(parameters.contact_seconds)
           && std::isfinite(parameters.noise_mix)
           && std::isfinite(parameters.level)
           && std::isfinite(parameters.pan);
}

inline bool IsFinite(const PhasineParameters& parameters)
{
    return std::isfinite(parameters.distortion)
           && std::isfinite(parameters.distortion_floor)
           && std::isfinite(parameters.distortion_seconds)
           && std::isfinite(parameters.resonance)
           && std::isfinite(parameters.resonance_ratio)
           && std::isfinite(parameters.attack_seconds)
           && std::isfinite(parameters.decay_seconds)
           && std::isfinite(parameters.sustain_level)
           && std::isfinite(parameters.release_seconds)
           && std::isfinite(parameters.level)
           && std::isfinite(parameters.pan);
}

inline bool IsFinite(const StringlineParameters& parameters)
{
    return std::isfinite(parameters.decay_seconds)
           && std::isfinite(parameters.damping)
           && std::isfinite(parameters.hardness)
           && std::isfinite(parameters.pickup_position)
           && std::isfinite(parameters.noise_mix)
           && std::isfinite(parameters.inharmonicity)
           && std::isfinite(parameters.level)
           && std::isfinite(parameters.pan);
}

inline bool IsFinite(const GlassineParameters& parameters)
{
    return std::isfinite(parameters.aspect)
           && std::isfinite(parameters.rigidity)
           && std::isfinite(parameters.pressure)
           && std::isfinite(parameters.speed)
           && std::isfinite(parameters.contact_point)
           && std::isfinite(parameters.damping_tilt)
           && std::isfinite(parameters.decay_seconds)
           && std::isfinite(parameters.level)
           && std::isfinite(parameters.pan);
}

struct ModalineProgram
{
    ModalineParameters parameters;
};

struct PhasineProgram
{
    PhasineParameters parameters;
};

struct StringlineProgram
{
    StringlineParameters parameters;
};

struct GlassineProgram
{
    GlassineParameters parameters;
};

/** Common post-Structure filter state carried once by every Program. */
struct OutputFilterProgram
{
    float cutoff_hz       = 18000.0f;
    float resonance       = 0.0f;
    float contour_octaves = 0.0f;
    float contour_seconds = 0.25f;
    int16_t key_tracking_q15 = 0;
    int8_t response_q7 = dsp::kLowpassOutputFilterResponseQ7;
    bool   bypass     = true;
};

inline bool IsFinite(const OutputFilterProgram& filter)
{
    return std::isfinite(filter.cutoff_hz)
           && std::isfinite(filter.resonance)
           && std::isfinite(filter.contour_octaves)
           && std::isfinite(filter.contour_seconds)
           && dsp::IsValidOutputFilterResponse(filter.response_q7);
}

/**
 * Fixed-capacity version-zero one-Layer Program.
 *
 * All four typed payloads are resident deliberately. The active tag selects one;
 * the inactive payload is never interpreted as the active Structure. This
 * keeps ordinary C++14 object lifetime while the resident-memory hypothesis
 * is measured against a separately declared ceiling.
 */
struct Program
{
    StructureId            structure_id = StructureId::Modaline;
    // One Program-owned performance mapping interpreted only by Structures
    // with a typed Channel Pressure destination.
    float                  pressure_depth = 0.35f;
    ModalineProgram        modaline;
    PhasineProgram         phasine;
    StringlineProgram      stringline;
    GlassineProgram        glassine;
    OutputFilterProgram    output_filter;
};

inline float ProgramPan(const Program& program)
{
    switch(program.structure_id)
    {
        case StructureId::Invalid: return 0.0f;
        case StructureId::Modaline: return program.modaline.parameters.pan;
        case StructureId::Phasine: return program.phasine.parameters.pan;
        case StructureId::Stringline: return program.stringline.parameters.pan;
        case StructureId::Glassine: return program.glassine.parameters.pan;
    }
    return 0.0f;
}

inline bool IsValidProgram(const Program& program)
{
    if(!std::isfinite(program.pressure_depth)
       || !IsFinite(program.output_filter))
        return false;
    switch(program.structure_id)
    {
        case StructureId::Invalid: return false;
        case StructureId::Modaline:
            return IsFinite(program.modaline.parameters);
        case StructureId::Phasine:
            return IsFinite(program.phasine.parameters);
        case StructureId::Stringline:
            return IsFinite(program.stringline.parameters);
        case StructureId::Glassine:
            return IsFinite(program.glassine.parameters);
    }
    return false;
}

inline Program MakeProgram(const ModalineProgram& modaline)
{
    Program program;
    program.structure_id = StructureId::Modaline;
    program.modaline    = modaline;
    return program;
}

inline Program MakeProgram(const GlassineProgram& glassine)
{
    Program program;
    program.structure_id = StructureId::Glassine;
    program.glassine     = glassine;
    return program;
}

inline Program MakeProgram(const StringlineProgram& stringline)
{
    Program program;
    program.structure_id = StructureId::Stringline;
    program.stringline   = stringline;
    return program;
}

inline Program MakeProgram(const PhasineProgram& phasine)
{
    Program program;
    program.structure_id     = StructureId::Phasine;
    program.phasine = phasine;
    return program;
}

/**
 * Immutable, note-specific data consumed by a voice start.
 *
 * Preparation may contain trigonometric and exponential work. Callers must
 * create this outside sample processing and publish only a complete instance
 * to the slot lifecycle boundary.
 */
struct PreparedVoiceStart
{
    StructureId                 structure_id = StructureId::Modaline;
    PreparedModalineVoice       modaline;
    PreparedPhasineVoice        phasine;
    PreparedStringlineVoice     stringline;
    PreparedGlassineVoice       glassine;
    dsp::EqualPowerPanConfiguration pan;
    dsp::OutputFilterConfiguration output_filter;
    dsp::OutputFilterContourConfiguration output_filter_contour;
    // Product-common targets are separated from Structure calibration so the
    // physical VoiceSlot can move CC 7/10 without re-preparing a topology.
    float                        level = 0.8f;
    bool                         valid = false;
    int8_t output_filter_response_q7
        = dsp::kLowpassOutputFilterResponseQ7;
};

inline bool TryPrepareVoiceStart(const Program& program,
                                 uint8_t        note,
                                 uint8_t        velocity,
                                 float          pitch_bend_semitones,
                                 float          sample_rate,
                                 PreparedVoiceStart* output)
{
    if(output == nullptr || !IsValidProgram(program)
       || !std::isfinite(pitch_bend_semitones)
       || !std::isfinite(sample_rate) || sample_rate <= 0.0f)
        return false;

    PreparedVoiceStart prepared;
    prepared.structure_id = program.structure_id;
    if(!dsp::TryPrepareEqualPowerPan(ProgramPan(program), &prepared.pan))
        return false;
    float output_filter_key_ratio = 1.0f;
    float tracked_filter_cutoff_hz = 0.0f;
    if(!dsp::TryPrepareOutputFilterKeyRatio(
           program.output_filter.key_tracking_q15,
           note,
           &output_filter_key_ratio)
       || !dsp::TryComputeTrackedOutputFilterCutoff(
           program.output_filter.cutoff_hz,
           output_filter_key_ratio,
           sample_rate,
           &tracked_filter_cutoff_hz)
       || !dsp::TryPrepareOutputFilter(tracked_filter_cutoff_hz,
                                       program.output_filter.resonance,
                                       program.output_filter.bypass,
                                       sample_rate,
                                       &prepared.output_filter))
        return false;
    if(!dsp::TryPrepareOutputFilterContour(
           tracked_filter_cutoff_hz,
           program.output_filter.contour_octaves,
           static_cast<float>(velocity) / 127.0f,
           program.output_filter.contour_seconds,
           sample_rate,
           prepared.output_filter,
           &prepared.output_filter_contour))
        return false;
    prepared.output_filter_contour.key_ratio = output_filter_key_ratio;
    if(!dsp::IsValidOutputFilterContourConfiguration(
           prepared.output_filter_contour))
        return false;
    prepared.output_filter_response_q7
        = program.output_filter.response_q7;
    switch(program.structure_id)
    {
        case StructureId::Invalid: return false;

        case StructureId::Modaline:
        {
            ModalineParameters parameters = program.modaline.parameters;
            prepared.level = dsp::Clamp(parameters.level, 0.0f, 1.0f);
            parameters.level = 1.0f;
            prepared.modaline = PrepareModalineVoice(
                parameters,
                static_cast<float>(note) + pitch_bend_semitones,
                static_cast<float>(velocity) / 127.0f,
                sample_rate);
            // Product catalog level calibration. The Structure's own scaling
            // is correct in principle -- it holds injected energy constant as
            // contact time changes -- but it does not define absolute level
            // against the other Structures.
            //
            // Applied here rather than inside the Structure so the standalone
            // Machine 2 alpha keeps its exact installed image identity.
            //
            // Chosen from the exact product held-eight fixture: 6x put the
            // catalog peak spread at about 15 dB, while 4x predicts a 0.410
            // Modaline peak and about 11.5 dB total spread with no limiter
            // engagement. Stringline and sustained Glassine keep their
            // independently listener-checked scaling.
            //
            // This is a constant offset. It does not correct level drift
            // across aspect, rigidity, and damping tilt, which needs the
            // radiated-energy compensation proposed in the Machine surface
            // record and is still unimplemented.
            prepared.modaline.output_gain
                *= kModalineLevelCalibration;
            break;
        }

        case StructureId::Phasine:
        {
            PhasineParameters parameters = program.phasine.parameters;
            prepared.level = dsp::Clamp(parameters.level, 0.0f, 1.0f);
            parameters.level = 1.0f;
            prepared.phasine = PreparePhasineVoice(
                parameters,
                static_cast<float>(note) + pitch_bend_semitones,
                static_cast<float>(velocity) / 127.0f,
                sample_rate);
            if(!prepared.phasine.valid)
                return false;
            break;
        }

        case StructureId::Stringline:
        {
            StringlineParameters parameters = program.stringline.parameters;
            prepared.level = dsp::Clamp(parameters.level, 0.0f, 1.0f);
            parameters.level = 1.0f;
            prepared.stringline = PrepareStringlineVoice(
                parameters,
                static_cast<float>(note) + pitch_bend_semitones,
                static_cast<float>(velocity) / 127.0f,
                sample_rate);
            if(!prepared.stringline.valid)
                return false;
            break;
        }

        case StructureId::Glassine:
        {
            GlassineParameters parameters = program.glassine.parameters;
            prepared.level = dsp::Clamp(parameters.level, 0.0f, 1.0f);
            parameters.level = 1.0f;
            prepared.glassine = PrepareGlassineVoice(
                parameters,
                static_cast<float>(note) + pitch_bend_semitones,
                static_cast<float>(velocity) / 127.0f,
                sample_rate);
            if(!IsValidPreparedGlassineVoice(prepared.glassine))
                return false;
            break;
        }
    }
    prepared.valid = true;
    *output         = prepared;
    return true;
}

static_assert(static_cast<uint8_t>(StructureId::Invalid) == 0U,
              "retired identity zero must remain invalid and reserved");
static_assert(static_cast<uint8_t>(StructureId::Modaline) == 1U,
              "Modaline StructureId is a stable persisted identity");
static_assert(static_cast<uint8_t>(StructureId::Phasine) == 2U,
              "Phase distortion StructureId is a stable persisted identity");
static_assert(static_cast<uint8_t>(StructureId::Stringline) == 3U,
              "Stringline StructureId is a stable persisted identity");
static_assert(static_cast<uint8_t>(StructureId::Glassine) == 4U,
              "Glassine StructureId is a stable persisted identity");
static_assert(std::is_trivially_copyable<ModalineProgram>::value,
              "Modaline Program payload must remain trivially copyable");
static_assert(std::is_trivially_copyable<PhasineProgram>::value,
              "Phasine Program payload must remain trivially copyable");
static_assert(std::is_trivially_copyable<StringlineProgram>::value,
              "Stringline Program payload must remain trivially copyable");
static_assert(std::is_trivially_copyable<GlassineProgram>::value,
              "Glassine Program payload must remain trivially copyable");
static_assert(sizeof(OutputFilterProgram) == 20U,
              "common output-filter Program must remain 20 bytes");
static_assert(sizeof(Program) == 176U,
              "fixed-capacity Program must remain 176 bytes");
static_assert(sizeof(PreparedVoiceStart) == 484U,
              "common prepared start must remain 484 bytes");
static_assert(sizeof(dsp::OutputFilterContourConfiguration) == 16U,
              "note-owned common filter state must remain 16 bytes");
static_assert(std::is_trivially_copyable<Program>::value,
              "Program snapshots must remain trivially copyable");
static_assert(std::is_trivially_copyable<PreparedVoiceStart>::value,
              "prepared starts must remain trivially copyable");

} // namespace variasynth
