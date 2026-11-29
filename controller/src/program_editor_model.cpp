#include "program_editor_model.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace variasynth
{
namespace controller
{

namespace
{

using Id = EditorControlId;
using Curve = EditorValueCurve;
using Life = EditorLifecycle;
using Family = EditorControlFamily;

static constexpr EditorControlDescriptor kDescriptors[] = {
    {Id::ModalineAspect, "Body", "", 0.65f, 1.85f, 0.01f, 1.0f, 1.10f, 2U, Curve::Linear, Life::NextStrike, Family::Resonance},
    {Id::ModalineRigidity, "Rigidity", "", 0.0f, 0.12f, 0.001f, 1.0f, 0.04f, 3U, Curve::Linear, Life::NextStrike, Family::Resonance},
    {Id::ModalineDecay, "Ring", "s", 0.08f, 6.0f, 0.01f, 1.0f, 0.70f, 2U, Curve::Logarithmic, Life::NextStrike, Family::Resonance},
    {Id::ModalineDamping, "Damping tilt", "", 0.0f, 1.0f, 0.01f, 1.0f, 0.5f, 2U, Curve::Linear, Life::NextStrike, Family::Resonance},
    {Id::ModalineStrikePosition, "Strike position", "", 0.05f, 0.95f, 0.01f, 1.0f, 0.5f, 2U, Curve::Linear, Life::NextStrike, Family::Excitation},
    {Id::ModalineHardness, "Hardness", "ms", 0.00025f, 0.012f, 0.00001f, 1000.0f, 0.0025f, 2U, Curve::Logarithmic, Life::NextStrike, Family::Excitation},
    {Id::ModalineNoise, "Noise", "%", 0.0f, 1.0f, 0.01f, 100.0f, 0.5f, 0U, Curve::Linear, Life::NextStrike, Family::Excitation},

    {Id::StringlineDecay, "Decay", "s", 0.05f, 8.0f, 0.01f, 1.0f, 0.70f, 2U, Curve::Logarithmic, Life::NextStrike, Family::Resonance},
    {Id::StringlineDamping, "Damping", "%", 0.0f, 1.0f, 0.01f, 100.0f, 0.5f, 0U, Curve::Linear, Life::NextStrike, Family::Resonance},
    {Id::StringlineHardness, "Plectrum", "%", 0.0f, 1.0f, 0.01f, 100.0f, 0.5f, 0U, Curve::Linear, Life::NextStrike, Family::Excitation},
    {Id::StringlinePickup, "Pickup", "%", 0.02f, 0.5f, 0.01f, 100.0f, 0.22f, 0U, Curve::Linear, Life::NextStrike, Family::Resonance},
    {Id::StringlineNoise, "Excitation noise", "%", 0.0f, 1.0f, 0.01f, 100.0f, 0.5f, 0U, Curve::Linear, Life::NextStrike, Family::Excitation},
    {Id::StringlineInharmonicity, "Inharmonicity", "%", 0.0f, 1.0f, 0.01f, 100.0f, 0.5f, 0U, Curve::Linear, Life::NextStrike, Family::Resonance},

    {Id::PhasineAttack, "Attack", "ms", 0.0002f, 4.0f, 0.0001f, 1000.0f, 0.01f, 1U, Curve::Logarithmic, Life::NextStrike, Family::Excitation},
    {Id::PhasineDistortion, "Distortion", "%", 0.0f, 1.0f, 0.01f, 100.0f, 0.5f, 0U, Curve::Linear, Life::Live, Family::Excitation},
    {Id::PhasineFloor, "Distortion floor", "%", 0.0f, 1.0f, 0.01f, 100.0f, 0.5f, 0U, Curve::Linear, Life::NextStrike, Family::Excitation},
    {Id::PhasineBrightnessDecay, "Brightness decay", "s", 0.002f, 8.0f, 0.001f, 1.0f, 0.30f, 3U, Curve::Logarithmic, Life::NextStrike, Family::Excitation},
    {Id::PhasineResonance, "Resonance", "%", 0.0f, 1.0f, 0.01f, 100.0f, 0.5f, 0U, Curve::Linear, Life::NextStrike, Family::Resonance},
    {Id::PhasineRatio, "Resonance ratio", "x", 1.0f, 12.0f, 0.01f, 1.0f, 3.5f, 2U, Curve::Linear, Life::NextStrike, Family::Resonance},
    {Id::PhasineAmplitudeDecay, "Amplitude decay", "s", 0.002f, 8.0f, 0.001f, 1.0f, 0.55f, 3U, Curve::Logarithmic, Life::NextStrike, Family::Resonance},
    {Id::PhasineSustain, "Sustain", "%", 0.0f, 1.0f, 0.01f, 100.0f, 0.5f, 0U, Curve::Linear, Life::NextStrike, Family::Resonance},
    {Id::PhasineRelease, "Release", "s", 0.002f, 8.0f, 0.001f, 1.0f, 0.20f, 3U, Curve::Logarithmic, Life::NextStrike, Family::Resonance},

    {Id::GlassineAspect, "Body", "", 0.65f, 1.85f, 0.01f, 1.0f, 1.10f, 2U, Curve::Linear, Life::NextStrike, Family::Resonance},
    {Id::GlassineRigidity, "Rigidity", "", 0.0f, 0.12f, 0.001f, 1.0f, 0.04f, 3U, Curve::Linear, Life::NextStrike, Family::Resonance},
    {Id::GlassinePressure, "Bow pressure", "%", 0.0f, 1.0f, 0.01f, 100.0f, 0.5f, 0U, Curve::Linear, Life::Live, Family::Excitation},
    {Id::GlassineSpeed, "Bow speed", "%", 0.0f, 1.0f, 0.01f, 100.0f, 0.5f, 0U, Curve::Linear, Life::NextStrike, Family::Excitation},
    {Id::GlassineContact, "Contact point", "%", 0.05f, 0.95f, 0.01f, 100.0f, 0.5f, 0U, Curve::Linear, Life::NextStrike, Family::Excitation},
    {Id::GlassineDamping, "Damping tilt", "%", 0.0f, 1.0f, 0.01f, 100.0f, 0.5f, 0U, Curve::Linear, Life::NextStrike, Family::Resonance},
    {Id::GlassineDecay, "Release body", "s", 0.05f, 6.0f, 0.01f, 1.0f, 0.70f, 2U, Curve::Logarithmic, Life::NextStrike, Family::Resonance},

    {Id::Level, "Level", "%", 0.0f, 1.0f, 0.01f, 100.0f, 0.5f, 0U, Curve::Linear, Life::Live, Family::Output},
    {Id::Pan, "Pan", "", -1.0f, 1.0f, 0.01f, 1.0f, 0.0f, 2U, Curve::Linear, Life::Live, Family::Output},
    {Id::PressureDepth, "Pressure depth", "", -0.75f, 0.75f, 0.01f, 1.0f, 0.0f, 2U, Curve::Linear, Life::Relationship, Family::Output},
    {Id::FilterEnabled, "Filter", "", 0.0f, 1.0f, 1.0f, 1.0f, 0.5f, 0U, Curve::Linear, Life::Live, Family::Output},
    {Id::FilterCutoff, "Cutoff", "Hz", 40.0f, 18000.0f, 1.0f, 1.0f, 1200.0f, 0U, Curve::Logarithmic, Life::Live, Family::Output},
    {Id::FilterResonance, "Filter resonance", "%", 0.0f, 1.0f, 0.01f, 100.0f, 0.5f, 0U, Curve::Linear, Life::Live, Family::Output},
    {Id::FilterContour, "Velocity contour", "oct", -4.0f, 4.0f, 0.01f, 1.0f, 0.0f, 2U, Curve::Linear, Life::NextStrike, Family::Output},
    {Id::FilterContourDecay, "Contour decay", "s", 0.005f, 4.0f, 0.001f, 1.0f, 0.25f, 3U, Curve::Logarithmic, Life::NextStrike, Family::Output},
    {Id::FilterKeyTracking, "Key tracking", "%", -1.0f, 1.0f, 1.0f / 32767.0f, 100.0f, 0.0f, 0U, Curve::Linear, Life::NextStrike, Family::Output},
    {Id::FilterResponse, "Response", "", -1.0f, 1.0f, 1.0f / 127.0f, 1.0f, 0.0f, 2U, Curve::Linear, Life::NextStrike, Family::Output},
};

static constexpr Id kModalineControls[] = {
    Id::ModalineAspect,
    Id::ModalineRigidity,
    Id::ModalineDecay,
    Id::ModalineDamping,
    Id::ModalineStrikePosition,
    Id::ModalineHardness,
    Id::ModalineNoise,
};

static constexpr Id kStringlineControls[] = {
    Id::StringlineDecay,
    Id::StringlineDamping,
    Id::StringlineHardness,
    Id::StringlinePickup,
    Id::StringlineNoise,
    Id::StringlineInharmonicity,
};

static constexpr Id kPhasineControls[] = {
    Id::PhasineAttack,
    Id::PhasineDistortion,
    Id::PhasineFloor,
    Id::PhasineBrightnessDecay,
    Id::PhasineResonance,
    Id::PhasineRatio,
    Id::PhasineAmplitudeDecay,
    Id::PhasineSustain,
    Id::PhasineRelease,
};

static constexpr Id kGlassineControls[] = {
    Id::GlassineAspect,
    Id::GlassineRigidity,
    Id::GlassinePressure,
    Id::GlassineSpeed,
    Id::GlassineContact,
    Id::GlassineDamping,
    Id::GlassineDecay,
};

static constexpr Id kCommonControls[] = {
    Id::Level,
    Id::Pan,
    Id::PressureDepth,
    Id::FilterEnabled,
    Id::FilterCutoff,
    Id::FilterResonance,
    Id::FilterContour,
    Id::FilterContourDecay,
    Id::FilterKeyTracking,
    Id::FilterResponse,
};

template <std::size_t Size>
EditorControlList MakeList(const Id (&values)[Size])
{
    return {values, Size};
}

bool IsMachineControlFor(StructureId structure, Id id)
{
    const auto controls = MachineEditorControls(structure);
    for(std::size_t index = 0U; index < controls.size; ++index)
    {
        if(controls.data[index] == id)
            return true;
    }
    return false;
}

float ActiveLevel(const Program& program)
{
    switch(program.structure_id)
    {
        case StructureId::Modaline: return program.modaline.parameters.level;
        case StructureId::Phasine: return program.phasine.parameters.level;
        case StructureId::Stringline: return program.stringline.parameters.level;
        case StructureId::Glassine: return program.glassine.parameters.level;
        case StructureId::Invalid: break;
    }
    return 0.0f;
}

float ActivePan(const Program& program)
{
    switch(program.structure_id)
    {
        case StructureId::Modaline: return program.modaline.parameters.pan;
        case StructureId::Phasine: return program.phasine.parameters.pan;
        case StructureId::Stringline: return program.stringline.parameters.pan;
        case StructureId::Glassine: return program.glassine.parameters.pan;
        case StructureId::Invalid: break;
    }
    return 0.0f;
}

void SetActiveLevel(Program& program, float value)
{
    switch(program.structure_id)
    {
        case StructureId::Modaline: program.modaline.parameters.level = value; break;
        case StructureId::Phasine: program.phasine.parameters.level = value; break;
        case StructureId::Stringline: program.stringline.parameters.level = value; break;
        case StructureId::Glassine: program.glassine.parameters.level = value; break;
        case StructureId::Invalid: break;
    }
}

void SetActivePan(Program& program, float value)
{
    switch(program.structure_id)
    {
        case StructureId::Modaline: program.modaline.parameters.pan = value; break;
        case StructureId::Phasine: program.phasine.parameters.pan = value; break;
        case StructureId::Stringline: program.stringline.parameters.pan = value; break;
        case StructureId::Glassine: program.glassine.parameters.pan = value; break;
        case StructureId::Invalid: break;
    }
}

float KeyTrackingToView(int16_t value)
{
    return std::max(-1.0f, static_cast<float>(value) / 32767.0f);
}

int16_t ViewToKeyTracking(float value)
{
    const double scaled = static_cast<double>(value) * 32767.0;
    return static_cast<int16_t>(std::lround(scaled));
}

float ResponseToView(int8_t value)
{
    return static_cast<float>(value) / 127.0f;
}

int8_t ViewToResponse(float value)
{
    const double scaled = static_cast<double>(value) * 127.0;
    return static_cast<int8_t>(std::lround(scaled));
}

} // namespace

const EditorControlDescriptor* FindEditorControlDescriptor(Id id)
{
    for(const auto& descriptor : kDescriptors)
    {
        if(descriptor.id == id)
            return &descriptor;
    }
    return nullptr;
}

EditorControlList MachineEditorControls(StructureId structure)
{
    switch(structure)
    {
        case StructureId::Modaline: return MakeList(kModalineControls);
        case StructureId::Phasine: return MakeList(kPhasineControls);
        case StructureId::Stringline: return MakeList(kStringlineControls);
        case StructureId::Glassine: return MakeList(kGlassineControls);
        case StructureId::Invalid: break;
    }
    return {};
}

EditorControlList CommonEditorControls()
{
    return MakeList(kCommonControls);
}

const char* EditorStructureName(StructureId structure)
{
    switch(structure)
    {
        case StructureId::Modaline: return "Modaline";
        case StructureId::Phasine: return "Phasine";
        case StructureId::Stringline: return "Stringline";
        case StructureId::Glassine: return "Glassine";
        case StructureId::Invalid: break;
    }
    return "Unknown";
}

const char* EditorStructureEyebrow(StructureId structure)
{
    switch(structure)
    {
        case StructureId::Modaline: return "STRUCK MODAL BODY";
        case StructureId::Phasine: return "SYNTHETIC PHASE WARP";
        case StructureId::Stringline: return "PLUCKED DELAY LOOP";
        case StructureId::Glassine: return "CONTINUOUS FRICTION";
        case StructureId::Invalid: break;
    }
    return "MACHINE";
}

const char* EditorStructureStatement(StructureId structure)
{
    switch(structure)
    {
        case StructureId::Modaline: return "Bodies made to resonate.";
        case StructureId::Phasine: return "Phase shaped into impact.";
        case StructureId::Stringline: return "Strings built to snap and bloom.";
        case StructureId::Glassine: return "Friction held at the edge.";
        case StructureId::Invalid: break;
    }
    return "Choose a Machine.";
}

const char* EditorStructureDescription(StructureId structure)
{
    switch(structure)
    {
        case StructureId::Modaline:
            return "A struck eight-mode body whose shape, stiffness and contact define every ring.";
        case StructureId::Phasine:
            return "A phase-warp voice with a fast spectral gesture and a deliberately synthetic core.";
        case StructureId::Stringline:
            return "A plucked feedback string balancing plectrum, pickup and dispersive tension.";
        case StructureId::Glassine:
            return "A bowed modal surface where pressure and speed keep physical energy in motion.";
        case StructureId::Invalid: break;
    }
    return "No active Machine.";
}

const char* EditorLifecycleText(EditorLifecycle lifecycle)
{
    switch(lifecycle)
    {
        case EditorLifecycle::NextStrike: return "NEXT STRIKE";
        case EditorLifecycle::Live: return "LIVE";
        case EditorLifecycle::Relationship: return "MAPPING";
    }
    return "";
}

const char* EditorControlFamilyName(EditorControlFamily family)
{
    switch(family)
    {
        case EditorControlFamily::Excitation: return "EXCITATION";
        case EditorControlFamily::Resonance: return "RESONANCE";
        case EditorControlFamily::Output: return "OUTPUT / FILTER";
    }
    return "PARAMETERS";
}

const char* EditorControlFamilyDescription(EditorControlFamily family)
{
    switch(family)
    {
        case EditorControlFamily::Excitation:
            return "How energy first enters the voice.";
        case EditorControlFamily::Resonance:
            return "How material, shape and time carry it.";
        case EditorControlFamily::Output:
            return "Level, placement and final spectral contour.";
    }
    return "";
}

bool CanonicalizeEditorValue(Id id, double requested, float* output)
{
    const auto* descriptor = FindEditorControlDescriptor(id);
    if(descriptor == nullptr || output == nullptr || !std::isfinite(requested))
        return false;

    double bounded = std::max(static_cast<double>(descriptor->minimum),
                              std::min(static_cast<double>(descriptor->maximum),
                                       requested));
    if(id == Id::FilterKeyTracking)
        bounded = std::round(bounded * 32767.0) / 32767.0;
    else if(id == Id::FilterResponse)
        bounded = std::round(bounded * 127.0) / 127.0;
    else if(descriptor->step > 0.0f)
    {
        // The descriptor's binary32 step is suitable for JUCE's range API,
        // but it is not the authority for decimal text. Derive that grid in
        // double precision so an entered "0.92" narrows to the same float as
        // the source literal rather than to 27 multiplied binary32 steps.
        const double decimal_scale
            = std::pow(10.0, static_cast<double>(descriptor->decimals));
        const double step
            = 1.0
              / (decimal_scale
                 * static_cast<double>(descriptor->display_scale));
        bounded = std::round(bounded / step) * step;
    }
    bounded = std::max(static_cast<double>(descriptor->minimum),
                       std::min(static_cast<double>(descriptor->maximum),
                                bounded));
    *output = static_cast<float>(bounded);
    return std::isfinite(*output);
}

bool ReadEditorControl(const Program& program, Id id, float* output)
{
    if(output == nullptr || !protocol::IsValidProtocolProgram(program))
        return false;
    if(id <= Id::GlassineDecay
       && !IsMachineControlFor(program.structure_id, id))
        return false;

    switch(id)
    {
        case Id::ModalineAspect: *output = program.modaline.parameters.aspect; break;
        case Id::ModalineRigidity: *output = program.modaline.parameters.rigidity; break;
        case Id::ModalineDecay: *output = program.modaline.parameters.decay_seconds; break;
        case Id::ModalineDamping: *output = program.modaline.parameters.damping_tilt; break;
        case Id::ModalineStrikePosition: *output = program.modaline.parameters.contact_position; break;
        case Id::ModalineHardness: *output = program.modaline.parameters.contact_seconds; break;
        case Id::ModalineNoise: *output = program.modaline.parameters.noise_mix; break;
        case Id::StringlineDecay: *output = program.stringline.parameters.decay_seconds; break;
        case Id::StringlineDamping: *output = program.stringline.parameters.damping; break;
        case Id::StringlineHardness: *output = program.stringline.parameters.hardness; break;
        case Id::StringlinePickup: *output = program.stringline.parameters.pickup_position; break;
        case Id::StringlineNoise: *output = program.stringline.parameters.noise_mix; break;
        case Id::StringlineInharmonicity: *output = program.stringline.parameters.inharmonicity; break;
        case Id::PhasineAttack: *output = program.phasine.parameters.attack_seconds; break;
        case Id::PhasineDistortion: *output = program.phasine.parameters.distortion; break;
        case Id::PhasineFloor: *output = program.phasine.parameters.distortion_floor; break;
        case Id::PhasineBrightnessDecay: *output = program.phasine.parameters.distortion_seconds; break;
        case Id::PhasineResonance: *output = program.phasine.parameters.resonance; break;
        case Id::PhasineRatio: *output = program.phasine.parameters.resonance_ratio; break;
        case Id::PhasineAmplitudeDecay: *output = program.phasine.parameters.decay_seconds; break;
        case Id::PhasineSustain: *output = program.phasine.parameters.sustain_level; break;
        case Id::PhasineRelease: *output = program.phasine.parameters.release_seconds; break;
        case Id::GlassineAspect: *output = program.glassine.parameters.aspect; break;
        case Id::GlassineRigidity: *output = program.glassine.parameters.rigidity; break;
        case Id::GlassinePressure: *output = program.glassine.parameters.pressure; break;
        case Id::GlassineSpeed: *output = program.glassine.parameters.speed; break;
        case Id::GlassineContact: *output = program.glassine.parameters.contact_point; break;
        case Id::GlassineDamping: *output = program.glassine.parameters.damping_tilt; break;
        case Id::GlassineDecay: *output = program.glassine.parameters.decay_seconds; break;
        case Id::Level: *output = ActiveLevel(program); break;
        case Id::Pan: *output = ActivePan(program); break;
        case Id::PressureDepth: *output = program.pressure_depth; break;
        case Id::FilterEnabled: *output = program.output_filter.bypass ? 0.0f : 1.0f; break;
        case Id::FilterCutoff: *output = program.output_filter.cutoff_hz; break;
        case Id::FilterResonance: *output = program.output_filter.resonance; break;
        case Id::FilterContour: *output = program.output_filter.contour_octaves; break;
        case Id::FilterContourDecay: *output = program.output_filter.contour_seconds; break;
        case Id::FilterKeyTracking: *output = KeyTrackingToView(program.output_filter.key_tracking_q15); break;
        case Id::FilterResponse: *output = ResponseToView(program.output_filter.response_q7); break;
    }
    return std::isfinite(*output);
}

bool WriteEditorControl(Program* program, Id id, double requested, float* applied)
{
    if(program == nullptr || !protocol::IsValidProtocolProgram(*program))
        return false;
    if(id <= Id::GlassineDecay
       && !IsMachineControlFor(program->structure_id, id))
        return false;

    float value = 0.0f;
    if(!CanonicalizeEditorValue(id, requested, &value))
        return false;

    Program candidate = *program;
    switch(id)
    {
        case Id::ModalineAspect: candidate.modaline.parameters.aspect = value; break;
        case Id::ModalineRigidity: candidate.modaline.parameters.rigidity = value; break;
        case Id::ModalineDecay: candidate.modaline.parameters.decay_seconds = value; break;
        case Id::ModalineDamping: candidate.modaline.parameters.damping_tilt = value; break;
        case Id::ModalineStrikePosition: candidate.modaline.parameters.contact_position = value; break;
        case Id::ModalineHardness: candidate.modaline.parameters.contact_seconds = value; break;
        case Id::ModalineNoise: candidate.modaline.parameters.noise_mix = value; break;
        case Id::StringlineDecay: candidate.stringline.parameters.decay_seconds = value; break;
        case Id::StringlineDamping: candidate.stringline.parameters.damping = value; break;
        case Id::StringlineHardness: candidate.stringline.parameters.hardness = value; break;
        case Id::StringlinePickup: candidate.stringline.parameters.pickup_position = value; break;
        case Id::StringlineNoise: candidate.stringline.parameters.noise_mix = value; break;
        case Id::StringlineInharmonicity: candidate.stringline.parameters.inharmonicity = value; break;
        case Id::PhasineAttack: candidate.phasine.parameters.attack_seconds = value; break;
        case Id::PhasineDistortion: candidate.phasine.parameters.distortion = value; break;
        case Id::PhasineFloor: candidate.phasine.parameters.distortion_floor = value; break;
        case Id::PhasineBrightnessDecay: candidate.phasine.parameters.distortion_seconds = value; break;
        case Id::PhasineResonance: candidate.phasine.parameters.resonance = value; break;
        case Id::PhasineRatio: candidate.phasine.parameters.resonance_ratio = value; break;
        case Id::PhasineAmplitudeDecay: candidate.phasine.parameters.decay_seconds = value; break;
        case Id::PhasineSustain: candidate.phasine.parameters.sustain_level = value; break;
        case Id::PhasineRelease: candidate.phasine.parameters.release_seconds = value; break;
        case Id::GlassineAspect: candidate.glassine.parameters.aspect = value; break;
        case Id::GlassineRigidity: candidate.glassine.parameters.rigidity = value; break;
        case Id::GlassinePressure: candidate.glassine.parameters.pressure = value; break;
        case Id::GlassineSpeed: candidate.glassine.parameters.speed = value; break;
        case Id::GlassineContact: candidate.glassine.parameters.contact_point = value; break;
        case Id::GlassineDamping: candidate.glassine.parameters.damping_tilt = value; break;
        case Id::GlassineDecay: candidate.glassine.parameters.decay_seconds = value; break;
        case Id::Level: SetActiveLevel(candidate, value); break;
        case Id::Pan: SetActivePan(candidate, value); break;
        case Id::PressureDepth: candidate.pressure_depth = value; break;
        case Id::FilterEnabled: candidate.output_filter.bypass = value < 0.5f; break;
        case Id::FilterCutoff: candidate.output_filter.cutoff_hz = value; break;
        case Id::FilterResonance: candidate.output_filter.resonance = value; break;
        case Id::FilterContour: candidate.output_filter.contour_octaves = value; break;
        case Id::FilterContourDecay: candidate.output_filter.contour_seconds = value; break;
        case Id::FilterKeyTracking: candidate.output_filter.key_tracking_q15 = ViewToKeyTracking(value); break;
        case Id::FilterResponse: candidate.output_filter.response_q7 = ViewToResponse(value); break;
    }

    if(!protocol::IsValidProtocolProgram(candidate))
        return false;
    float committed = value;
    if(applied != nullptr)
    {
        if(!ReadEditorControl(candidate, id, &committed))
            return false;
    }
    *program = candidate;
    if(applied != nullptr)
        *applied = committed;
    return true;
}

bool SetEditorStructure(Program* program, StructureId structure)
{
    if(program == nullptr || !IsKnownStructureId(structure)
       || !protocol::IsValidProtocolProgram(*program))
        return false;
    Program candidate = *program;
    candidate.structure_id = structure;
    if(!protocol::IsValidProtocolProgram(candidate))
        return false;
    *program = candidate;
    return true;
}

bool SameEditorProgram(const Program& first, const Program& second)
{
    std::array<uint8_t, protocol::kProgramPayloadBytes> first_bytes = {};
    std::array<uint8_t, protocol::kProgramPayloadBytes> second_bytes = {};
    return protocol::EncodeProgram(first,
                                   first_bytes.data(),
                                   first_bytes.size())
           && protocol::EncodeProgram(second,
                                      second_bytes.data(),
                                      second_bytes.size())
           && first_bytes == second_bytes;
}

bool SameEditorPerformance(const protocol::PerformanceState& first,
                           const protocol::PerformanceState& second)
{
    std::array<uint8_t, protocol::kPerformancePayloadBytes> first_bytes = {};
    std::array<uint8_t, protocol::kPerformancePayloadBytes> second_bytes = {};
    return protocol::EncodePerformance(first,
                                       first_bytes.data(),
                                       first_bytes.size())
           && protocol::EncodePerformance(second,
                                          second_bytes.data(),
                                          second_bytes.size())
           && first_bytes == second_bytes;
}

ApplyStep NextApplyStep(const protocol::PerformanceState& draft,
                        const protocol::PerformanceState& authoritative,
                        bool complete_performance_requested)
{
    ApplyStep step;
    if(SameEditorPerformance(draft, authoritative))
        return step;

    // Compare the Performance-level fields by substituting the draft's
    // Programs: whatever still differs is not a Program.
    protocol::PerformanceState programs_only = authoritative;
    for(uint8_t part = 0U; part < 4U; ++part)
        programs_only.programs[part] = draft.programs[part];
    if(complete_performance_requested
       || !SameEditorPerformance(draft, programs_only))
    {
        step.kind = ApplyStepKind::Performance;
        return step;
    }

    for(uint8_t part = 0U; part < 4U; ++part)
    {
        if(!SameEditorProgram(draft.programs[part],
                              authoritative.programs[part]))
        {
            step.kind = ApplyStepKind::Program;
            step.part = part;
            return step;
        }
    }
    return step;
}

} // namespace controller
} // namespace variasynth
