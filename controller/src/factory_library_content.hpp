#pragma once

#include "engine/factory_defaults.hpp"
#include "engine/performance_state.hpp"

namespace variasynth
{
namespace controller
{

/**
 * Host-library Factory content beyond the four Programs that boot on Seed 1.
 *
 * These values deliberately live with the controller library rather than the
 * firmware defaults: loading remains a host draft operation, and only an
 * explicit acknowledged Performance apply changes device-authoritative state.
 */
inline Program MakeClayKnockFactoryProgram()
{
    Program program;
    program.structure_id  = StructureId::Modaline;
    program.pressure_depth = 0.0f;

    auto& parameters            = program.modaline.parameters;
    parameters.aspect           = 1.62f;
    parameters.rigidity         = 0.012f;
    parameters.decay_seconds    = 0.62f;
    parameters.damping_tilt     = 0.82f;
    parameters.contact_position = 0.64f;
    parameters.contact_seconds  = 0.0065f;
    parameters.noise_mix        = 0.05f;
    parameters.level            = 0.90f;
    parameters.pan              = -0.48f;

    auto& filter           = program.output_filter;
    filter.cutoff_hz        = 4200.0f;
    filter.resonance        = 0.08f;
    filter.contour_octaves  = 0.80f;
    filter.contour_seconds  = 0.08f;
    filter.key_tracking_q15 = 21299;
    filter.response_q7      = dsp::kLowpassOutputFilterResponseQ7;
    filter.bypass           = false;
    return program;
}

inline Program MakeLowLoomFactoryProgram()
{
    Program program;
    program.structure_id  = StructureId::Stringline;
    program.pressure_depth = 0.0f;

    auto& parameters           = program.stringline.parameters;
    parameters.decay_seconds   = 3.20f;
    parameters.damping         = 0.72f;
    parameters.hardness        = 0.25f;
    parameters.pickup_position = 0.32f;
    parameters.noise_mix       = 0.20f;
    parameters.inharmonicity   = 0.02f;
    parameters.level           = 0.88f;
    parameters.pan             = 0.42f;

    auto& filter           = program.output_filter;
    filter.cutoff_hz        = 3600.0f;
    filter.resonance        = 0.10f;
    filter.contour_octaves  = 0.45f;
    filter.contour_seconds  = 0.16f;
    filter.key_tracking_q15 = 16384;
    filter.response_q7      = dsp::kLowpassOutputFilterResponseQ7;
    filter.bypass           = false;
    return program;
}

inline Program MakeArcBloomFactoryProgram()
{
    Program program;
    program.structure_id  = StructureId::Phasine;
    program.pressure_depth = 0.20f;

    auto& parameters              = program.phasine.parameters;
    parameters.distortion         = 0.52f;
    parameters.distortion_floor   = 0.18f;
    parameters.distortion_seconds = 0.75f;
    parameters.resonance          = 0.55f;
    parameters.resonance_ratio    = 2.0f;
    parameters.attack_seconds     = 0.008f;
    parameters.decay_seconds      = 1.05f;
    parameters.sustain_level      = 0.02f;
    parameters.release_seconds    = 0.25f;
    parameters.level              = 0.84f;
    parameters.pan                = -0.10f;

    auto& filter           = program.output_filter;
    filter.cutoff_hz        = 9800.0f;
    filter.resonance        = 0.08f;
    filter.contour_octaves  = 0.40f;
    filter.contour_seconds  = 0.30f;
    filter.key_tracking_q15 = 16384;
    filter.response_q7      = -96;
    filter.bypass           = false;
    return program;
}

inline Program MakeRosinCurrentFactoryProgram()
{
    Program program;
    program.structure_id  = StructureId::Glassine;
    program.pressure_depth = 0.45f;

    auto& parameters         = program.glassine.parameters;
    parameters.aspect        = 0.83f;
    parameters.rigidity      = 0.018f;
    parameters.pressure      = 0.68f;
    parameters.speed         = 0.24f;
    parameters.contact_point = 0.72f;
    parameters.damping_tilt  = 0.28f;
    parameters.decay_seconds = 2.20f;
    parameters.level         = 0.62f;
    parameters.pan           = 0.30f;

    auto& filter           = program.output_filter;
    filter.cutoff_hz        = 3300.0f;
    filter.resonance        = 0.22f;
    filter.contour_octaves  = 0.0f;
    filter.contour_seconds  = 0.25f;
    filter.key_tracking_q15 = 8192;
    filter.response_q7      = dsp::kLowpassOutputFilterResponseQ7;
    filter.bypass           = false;
    return program;
}

inline PerformanceState MakeFactoryPerformance()
{
    PerformanceState performance;
    for(uint8_t part = 0U; part < 4U; ++part)
        performance.programs[part] = MakeFactoryDefaultProgram(part);
    return performance;
}

inline PerformanceState MakeCounterformFactoryPerformance()
{
    PerformanceState performance;
    performance.programs[0] = MakeClayKnockFactoryProgram();
    performance.programs[1] = MakeLowLoomFactoryProgram();
    performance.programs[2] = MakeArcBloomFactoryProgram();
    performance.programs[3] = MakeRosinCurrentFactoryProgram();
    return performance;
}

} // namespace controller
} // namespace variasynth
