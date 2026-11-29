#pragma once

#include <cstdint>

#include "engine/structure_program.hpp"

namespace variasynth
{

/** Original four-Part boot Performance, one distinct Machine per MIDI Part. */
inline Program MakeRainplateFactoryProgram()
{
    Program program;
    program.structure_id  = StructureId::Modaline;
    program.pressure_depth = 0.0f;

    auto& parameters            = program.modaline.parameters;
    parameters.aspect           = 0.92f;
    parameters.rigidity         = 0.078f;
    parameters.decay_seconds    = 2.65f;
    parameters.damping_tilt     = 0.30f;
    parameters.contact_position = 0.18f;
    parameters.contact_seconds  = 0.00080f;
    parameters.noise_mix        = 0.22f;
    parameters.level            = 0.80f;
    parameters.pan              = -0.42f;

    auto& filter           = program.output_filter;
    filter.cutoff_hz        = 11800.0f;
    filter.resonance        = 0.12f;
    filter.contour_octaves  = 0.65f;
    filter.contour_seconds  = 0.18f;
    filter.key_tracking_q15 = 8192;
    filter.response_q7      = dsp::kLowpassOutputFilterResponseQ7;
    filter.bypass           = false;
    return program;
}

inline Program MakeTautwireFactoryProgram()
{
    Program program;
    program.structure_id  = StructureId::Stringline;
    program.pressure_depth = 0.0f;

    auto& parameters           = program.stringline.parameters;
    parameters.decay_seconds   = 1.55f;
    parameters.damping         = 0.48f;
    parameters.hardness        = 0.74f;
    parameters.pickup_position = 0.12f;
    parameters.noise_mix       = 0.72f;
    parameters.inharmonicity   = 0.11f;
    parameters.level           = 0.82f;
    parameters.pan             = 0.30f;

    auto& filter           = program.output_filter;
    filter.cutoff_hz        = 5200.0f;
    filter.resonance        = 0.18f;
    filter.contour_octaves  = 1.15f;
    filter.contour_seconds  = 0.24f;
    filter.key_tracking_q15 = 12288;
    filter.response_q7      = -108;
    filter.bypass           = false;
    return program;
}

inline Program MakePrismKnockFactoryProgram()
{
    Program program;
    program.structure_id  = StructureId::Phasine;
    program.pressure_depth = 0.30f;

    auto& parameters              = program.phasine.parameters;
    parameters.distortion         = 0.82f;
    parameters.distortion_floor   = 0.20f;
    parameters.distortion_seconds = 0.19f;
    parameters.resonance          = 0.24f;
    parameters.resonance_ratio    = 4.5f;
    parameters.attack_seconds     = 0.0008f;
    parameters.decay_seconds      = 0.38f;
    parameters.sustain_level      = 0.08f;
    parameters.release_seconds    = 0.14f;
    parameters.level              = 0.78f;
    parameters.pan                = -0.12f;

    auto& filter           = program.output_filter;
    filter.cutoff_hz        = 7200.0f;
    filter.resonance        = 0.24f;
    filter.contour_octaves  = 0.75f;
    filter.contour_seconds  = 0.16f;
    filter.key_tracking_q15 = 16384;
    filter.response_q7      = -64;
    filter.bypass           = false;
    return program;
}

inline Program MakeFrostbowFactoryProgram()
{
    Program program;
    program.structure_id  = StructureId::Glassine;
    program.pressure_depth = 0.28f;

    auto& parameters            = program.glassine.parameters;
    parameters.aspect           = 1.67f;
    parameters.rigidity         = 0.046f;
    parameters.pressure         = 0.36f;
    parameters.speed            = 0.58f;
    parameters.contact_point    = 0.43f;
    parameters.damping_tilt     = 0.64f;
    parameters.decay_seconds    = 0.95f;
    parameters.level            = 0.72f;
    parameters.pan              = 0.42f;

    auto& filter           = program.output_filter;
    filter.cutoff_hz        = 8600.0f;
    filter.resonance        = 0.10f;
    filter.contour_octaves  = 0.0f;
    filter.contour_seconds  = 0.25f;
    filter.key_tracking_q15 = 4096;
    filter.response_q7      = -96;
    filter.bypass           = false;
    return program;
}

inline Program MakeFactoryDefaultProgram(uint8_t part)
{
    switch(part)
    {
        case 0U: return MakeRainplateFactoryProgram();
        case 1U: return MakeTautwireFactoryProgram();
        case 2U: return MakePrismKnockFactoryProgram();
        case 3U: return MakeFrostbowFactoryProgram();
    }
    return MakeRainplateFactoryProgram();
}

} // namespace variasynth
