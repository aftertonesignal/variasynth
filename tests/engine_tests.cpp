#include "engine/structure_selection.hpp"
#include "engine/engine.hpp"
#include "engine/factory_defaults.hpp"
#include "engine_test_fixture.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <limits>

namespace
{

using TestEngine = variasynth_test::Engine;

int failures = 0;

void Expect(bool condition, const char* message)
{
    if(condition)
        return;
    std::cerr << "FAIL: " << message << '\n';
    ++failures;
}

variasynth::Program MakeModalineProgram(float pan = 0.0f)
{
    variasynth::ModalineProgram payload;
    payload.parameters.aspect           = 1.47f;
    payload.parameters.rigidity         = 0.041f;
    payload.parameters.decay_seconds    = 2.3f;
    payload.parameters.damping_tilt     = 0.57f;
    payload.parameters.contact_position = 0.28f;
    payload.parameters.contact_seconds  = 0.0037f;
    payload.parameters.noise_mix        = 0.46f;
    payload.parameters.level            = 0.79f;
    payload.parameters.pan              = pan;
    return variasynth::MakeProgram(payload);
}

variasynth::Program MakePhasineProgram(float pan = 0.0f)
{
    variasynth::PhasineProgram payload;
    payload.parameters.distortion         = 0.82f;
    payload.parameters.distortion_floor   = 0.14f;
    payload.parameters.distortion_seconds = 0.32f;
    payload.parameters.resonance          = 0.24f;
    payload.parameters.resonance_ratio    = 3.7f;
    payload.parameters.attack_seconds     = 0.002f;
    payload.parameters.decay_seconds      = 0.55f;
    payload.parameters.sustain_level      = 0.52f;
    payload.parameters.release_seconds    = 0.20f;
    payload.parameters.level              = 0.78f;
    payload.parameters.pan                = pan;
    return variasynth::MakeProgram(payload);
}

variasynth::Program MakeStringlineProgram(float pan = 0.0f)
{
    variasynth::StringlineProgram payload;
    payload.parameters.decay_seconds   = 2.4f;
    payload.parameters.damping         = 0.31f;
    payload.parameters.hardness        = 0.63f;
    payload.parameters.pickup_position = 0.19f;
    payload.parameters.noise_mix       = 0.76f;
    payload.parameters.inharmonicity   = 0.08f;
    payload.parameters.level           = 0.82f;
    payload.parameters.pan             = pan;
    return variasynth::MakeProgram(payload);
}

variasynth::Program MakeGlassineProgram(float pan = 0.0f)
{
    variasynth::GlassineProgram payload;
    payload.parameters.aspect        = 1.38f;
    payload.parameters.rigidity      = 0.026f;
    payload.parameters.pressure      = 0.48f;
    payload.parameters.speed         = 0.39f;
    payload.parameters.contact_point = 0.33f;
    payload.parameters.damping_tilt  = 0.44f;
    payload.parameters.decay_seconds = 1.5f;
    payload.parameters.level         = 0.74f;
    payload.parameters.pan           = pan;
    return variasynth::MakeProgram(payload);
}

variasynth::Program ProgramFor(variasynth::StructureId id, float pan = 0.0f)
{
    switch(id)
    {
        case variasynth::StructureId::Modaline:
            return MakeModalineProgram(pan);
        case variasynth::StructureId::Phasine:
            return MakePhasineProgram(pan);
        case variasynth::StructureId::Stringline:
            return MakeStringlineProgram(pan);
        case variasynth::StructureId::Glassine:
            return MakeGlassineProgram(pan);
        case variasynth::StructureId::Invalid: break;
    }
    variasynth::Program invalid;
    invalid.structure_id = variasynth::StructureId::Invalid;
    return invalid;
}

void SetProgramLevel(variasynth::Program& program, float level)
{
    switch(program.structure_id)
    {
        case variasynth::StructureId::Invalid: break;
        case variasynth::StructureId::Modaline:
            program.modaline.parameters.level = level;
            break;
        case variasynth::StructureId::Phasine:
            program.phasine.parameters.level = level;
            break;
        case variasynth::StructureId::Stringline:
            program.stringline.parameters.level = level;
            break;
        case variasynth::StructureId::Glassine:
            program.glassine.parameters.level = level;
            break;
    }
}

struct StructureCase
{
    variasynth::StructureId id;
    const char*              name;
    bool                     gated;
};

constexpr StructureCase kStructureCases[] = {
    {variasynth::StructureId::Modaline, "Modaline", false},
    {variasynth::StructureId::Phasine, "Phasine", true},
    {variasynth::StructureId::Stringline, "Stringline", false},
    {variasynth::StructureId::Glassine, "Glassine", true},
};

bool FramesEqual(const variasynth::StereoFrame* first,
                 const variasynth::StereoFrame* second,
                 std::size_t count)
{
    for(std::size_t index = 0U; index < count; ++index)
    {
        if(first[index].left != second[index].left
           || first[index].right != second[index].right)
            return false;
    }
    return true;
}

bool FramesFinite(const variasynth::StereoFrame* frames, std::size_t count)
{
    for(std::size_t index = 0U; index < count; ++index)
    {
        if(!std::isfinite(frames[index].left)
           || !std::isfinite(frames[index].right))
            return false;
    }
    return true;
}

bool FramesSilent(const variasynth::StereoFrame* frames, std::size_t count)
{
    for(std::size_t index = 0U; index < count; ++index)
    {
        if(frames[index].left != 0.0f || frames[index].right != 0.0f)
            return false;
    }
    return true;
}

bool FramesAudible(const variasynth::StereoFrame* frames, std::size_t count)
{
    for(std::size_t index = 0U; index < count; ++index)
    {
        if(std::fabs(frames[index].left) > 1.0e-7f
           || std::fabs(frames[index].right) > 1.0e-7f)
            return true;
    }
    return false;
}

double FrameDifference(const variasynth::StereoFrame* first,
                       const variasynth::StereoFrame* second,
                       std::size_t                     count)
{
    double difference = 0.0;
    for(std::size_t index = 0U; index < count; ++index)
        difference += std::fabs(
                          static_cast<double>(first[index].left)
                          - static_cast<double>(second[index].left))
                      + std::fabs(
                          static_cast<double>(first[index].right)
                          - static_cast<double>(second[index].right));
    return difference;
}

double ChannelAbsoluteSum(const variasynth::StereoFrame* frames,
                          std::size_t                     count,
                          bool                            left)
{
    double sum = 0.0;
    for(std::size_t index = 0U; index < count; ++index)
        sum += std::fabs(left ? frames[index].left : frames[index].right);
    return sum;
}

bool ProgramsEqual(const variasynth::Program& first,
                   const variasynth::Program& second)
{
    const auto& first_modaline = first.modaline.parameters;
    const auto& second_modaline = second.modaline.parameters;
    const bool modaline_equal
        = first_modaline.aspect == second_modaline.aspect
          && first_modaline.rigidity == second_modaline.rigidity
          && first_modaline.decay_seconds == second_modaline.decay_seconds
          && first_modaline.damping_tilt == second_modaline.damping_tilt
          && first_modaline.contact_position
                 == second_modaline.contact_position
          && first_modaline.contact_seconds
                 == second_modaline.contact_seconds
          && first_modaline.noise_mix == second_modaline.noise_mix
          && first_modaline.level == second_modaline.level
          && first_modaline.pan == second_modaline.pan;

    const auto& first_phasine = first.phasine.parameters;
    const auto& second_phasine = second.phasine.parameters;
    const bool phasine_equal
        = first_phasine.distortion == second_phasine.distortion
          && first_phasine.distortion_floor
                 == second_phasine.distortion_floor
          && first_phasine.distortion_seconds
                 == second_phasine.distortion_seconds
          && first_phasine.resonance == second_phasine.resonance
          && first_phasine.resonance_ratio
                 == second_phasine.resonance_ratio
          && first_phasine.attack_seconds == second_phasine.attack_seconds
          && first_phasine.decay_seconds == second_phasine.decay_seconds
          && first_phasine.sustain_level == second_phasine.sustain_level
          && first_phasine.release_seconds == second_phasine.release_seconds
          && first_phasine.level == second_phasine.level
          && first_phasine.pan == second_phasine.pan;

    const auto& first_stringline = first.stringline.parameters;
    const auto& second_stringline = second.stringline.parameters;
    const bool stringline_equal
        = first_stringline.decay_seconds == second_stringline.decay_seconds
          && first_stringline.damping == second_stringline.damping
          && first_stringline.hardness == second_stringline.hardness
          && first_stringline.pickup_position
                 == second_stringline.pickup_position
          && first_stringline.noise_mix == second_stringline.noise_mix
          && first_stringline.inharmonicity
                 == second_stringline.inharmonicity
          && first_stringline.level == second_stringline.level
          && first_stringline.pan == second_stringline.pan;

    const auto& first_glassine = first.glassine.parameters;
    const auto& second_glassine = second.glassine.parameters;
    const bool glassine_equal
        = first_glassine.aspect == second_glassine.aspect
          && first_glassine.rigidity == second_glassine.rigidity
          && first_glassine.pressure == second_glassine.pressure
          && first_glassine.speed == second_glassine.speed
          && first_glassine.contact_point == second_glassine.contact_point
          && first_glassine.damping_tilt == second_glassine.damping_tilt
          && first_glassine.decay_seconds == second_glassine.decay_seconds
          && first_glassine.level == second_glassine.level
          && first_glassine.pan == second_glassine.pan;

    const bool output_filter_equal
        = first.output_filter.cutoff_hz == second.output_filter.cutoff_hz
          && first.output_filter.resonance
                 == second.output_filter.resonance
          && first.output_filter.contour_octaves
                 == second.output_filter.contour_octaves
          && first.output_filter.contour_seconds
                 == second.output_filter.contour_seconds
          && first.output_filter.key_tracking_q15
                 == second.output_filter.key_tracking_q15
          && first.output_filter.response_q7
                 == second.output_filter.response_q7
          && first.output_filter.bypass == second.output_filter.bypass;

    return first.structure_id == second.structure_id
           && first.pressure_depth == second.pressure_depth && modaline_equal
           && phasine_equal && stringline_equal && glassine_equal
           && output_filter_equal;
}

bool VoiceSnapshotsEqual(const variasynth::VoiceSnapshot& first,
                         const variasynth::VoiceSnapshot& second)
{
    return first.active == second.active && first.gated == second.gated
           && first.releasing == second.releasing
           && first.transitioning == second.transitioning
           && first.part == second.part && first.note == second.note
           && first.age == second.age && first.structure == second.structure
           && first.rendering_structure == second.rendering_structure
           && first.selected_output_filter_response_q7
                  == second.selected_output_filter_response_q7
           && first.rendering_output_filter_response_q7
                  == second.rendering_output_filter_response_q7;
}

void SelectStructure(variasynth::Engine& engine,
                     uint8_t                         part,
                     const StructureCase&            structure)
{
    const bool dirty = engine.StageControlChange(
        part,
        variasynth::kStructureSelectController,
        variasynth::RepresentativeMidiSelection(structure.id));
    Expect(!dirty, "Structure selection must remain next-note-only");
    Expect(engine.PartProgram(part).structure_id == structure.id,
           "CC 119 must select the requested product Structure");
}

bool HasVoice(const variasynth::Engine& engine,
              uint8_t                              part,
              uint8_t                              note,
              variasynth::StructureId              rendering_structure,
              bool                                 transitioning)
{
    for(std::size_t index = 0U;
        index < variasynth::Engine::kVoiceCount;
        ++index)
    {
        const auto voice = engine.Voice(index);
        if(voice.active && voice.part == part && voice.note == note
           && voice.rendering_structure == rendering_structure
           && voice.transitioning == transitioning)
            return true;
    }
    return false;
}

void RenderTransition(variasynth::Engine& engine)
{
    variasynth::StereoFrame block[48] = {};
    engine.Render(block, 48U);
    engine.Render(block, 48U);
}

void RenderMilliseconds(variasynth::Engine& engine,
                        uint32_t                        milliseconds)
{
    variasynth::StereoFrame block[48] = {};
    for(uint32_t index = 0U; index < milliseconds; ++index)
        engine.Render(block, 48U);
}

void TestStorageAndProgramValidation()
{
    Expect(sizeof(variasynth::Engine) <= 20368U,
           "catalog engine exceeds its resident ceiling");
    Expect(sizeof(variasynth::EngineStorage) == 36864U
               && alignof(variasynth::EngineStorage) == 32U,
           "catalog and effect histories must remain one aligned 36 KiB pool");

    TestEngine engine;
    TestEngine repeated;
    engine.Init(48000.0f);
    repeated.Init(48000.0f);

    const variasynth::StructureId expected_structures[] = {
        variasynth::StructureId::Modaline,
        variasynth::StructureId::Stringline,
        variasynth::StructureId::Phasine,
        variasynth::StructureId::Glassine,
    };
    for(uint8_t part = 0U; part < 4U; ++part)
    {
        const auto expected = variasynth::MakeFactoryDefaultProgram(part);
        Expect(engine.PartProgram(part).structure_id
                   == expected_structures[part],
               "factory Performance must select one Machine per Part");
        Expect(variasynth::IsValidProgram(engine.PartProgram(part)),
               "every factory Program must validate");
        Expect(ProgramsEqual(engine.PartProgram(part), expected)
                   && ProgramsEqual(engine.PartProgram(part),
                                    repeated.PartProgram(part)),
               "factory Programs must come from one deterministic authority");
    }
    for(uint8_t first = 0U; first < 4U; ++first)
    {
        for(uint8_t second = static_cast<uint8_t>(first + 1U);
            second < 4U;
            ++second)
            Expect(!ProgramsEqual(engine.PartProgram(first),
                                  engine.PartProgram(second)),
                   "factory Programs must remain pairwise distinct");
    }

    const auto& rainplate = engine.PartProgram(0U);
    Expect(rainplate.modaline.parameters.aspect == 0.92f
               && rainplate.modaline.parameters.rigidity == 0.078f
               && rainplate.modaline.parameters.decay_seconds == 2.65f
               && rainplate.modaline.parameters.damping_tilt == 0.30f
               && rainplate.modaline.parameters.contact_position == 0.18f
               && rainplate.modaline.parameters.contact_seconds == 0.00080f
               && rainplate.modaline.parameters.noise_mix == 0.22f
               && rainplate.modaline.parameters.level == 0.80f
               && rainplate.modaline.parameters.pan == -0.42f
               && rainplate.pressure_depth == 0.0f
               && rainplate.output_filter.cutoff_hz == 11800.0f
               && rainplate.output_filter.resonance == 0.12f
               && rainplate.output_filter.contour_octaves == 0.65f
               && rainplate.output_filter.contour_seconds == 0.18f
               && rainplate.output_filter.key_tracking_q15 == 8192
               && rainplate.output_filter.response_q7
                      == variasynth::dsp::kLowpassOutputFilterResponseQ7
               && !rainplate.output_filter.bypass,
           "Rainplate factory values must remain exact");

    const auto& tautwire = engine.PartProgram(1U);
    Expect(tautwire.stringline.parameters.decay_seconds == 1.55f
               && tautwire.stringline.parameters.damping == 0.48f
               && tautwire.stringline.parameters.hardness == 0.74f
               && tautwire.stringline.parameters.pickup_position == 0.12f
               && tautwire.stringline.parameters.noise_mix == 0.72f
               && tautwire.stringline.parameters.inharmonicity == 0.11f
               && tautwire.stringline.parameters.level == 0.82f
               && tautwire.stringline.parameters.pan == 0.30f
               && tautwire.pressure_depth == 0.0f
               && tautwire.output_filter.cutoff_hz == 5200.0f
               && tautwire.output_filter.resonance == 0.18f
               && tautwire.output_filter.contour_octaves == 1.15f
               && tautwire.output_filter.contour_seconds == 0.24f
               && tautwire.output_filter.key_tracking_q15 == 12288
               && tautwire.output_filter.response_q7 == -108
               && !tautwire.output_filter.bypass,
           "Tautwire factory values must remain exact");

    const auto& prism_knock = engine.PartProgram(2U);
    Expect(prism_knock.phasine.parameters.distortion == 0.82f
               && prism_knock.phasine.parameters.distortion_floor == 0.20f
               && prism_knock.phasine.parameters.distortion_seconds == 0.19f
               && prism_knock.phasine.parameters.resonance == 0.24f
               && prism_knock.phasine.parameters.resonance_ratio == 4.5f
               && prism_knock.phasine.parameters.attack_seconds == 0.0008f
               && prism_knock.phasine.parameters.decay_seconds == 0.38f
               && prism_knock.phasine.parameters.sustain_level == 0.08f
               && prism_knock.phasine.parameters.release_seconds == 0.14f
               && prism_knock.phasine.parameters.level == 0.78f
               && prism_knock.phasine.parameters.pan == -0.12f
               && prism_knock.pressure_depth == 0.30f
               && prism_knock.output_filter.cutoff_hz == 7200.0f
               && prism_knock.output_filter.resonance == 0.24f
               && prism_knock.output_filter.contour_octaves == 0.75f
               && prism_knock.output_filter.contour_seconds == 0.16f
               && prism_knock.output_filter.key_tracking_q15 == 16384
               && prism_knock.output_filter.response_q7 == -64
               && !prism_knock.output_filter.bypass,
           "Prism Knock factory values must remain exact");

    const auto& frostbow = engine.PartProgram(3U);
    Expect(frostbow.glassine.parameters.aspect == 1.67f
               && frostbow.glassine.parameters.rigidity == 0.046f
               && frostbow.glassine.parameters.pressure == 0.36f
               && frostbow.glassine.parameters.speed == 0.58f
               && frostbow.glassine.parameters.contact_point == 0.43f
               && frostbow.glassine.parameters.damping_tilt == 0.64f
               && frostbow.glassine.parameters.decay_seconds == 0.95f
               && frostbow.glassine.parameters.level == 0.72f
               && frostbow.glassine.parameters.pan == 0.42f
               && frostbow.pressure_depth == 0.28f
               && frostbow.output_filter.cutoff_hz == 8600.0f
               && frostbow.output_filter.resonance == 0.10f
               && frostbow.output_filter.contour_octaves == 0.0f
               && frostbow.output_filter.contour_seconds == 0.25f
               && frostbow.output_filter.key_tracking_q15 == 4096
               && frostbow.output_filter.response_q7 == -96
               && !frostbow.output_filter.bypass,
           "Frostbow factory values must remain exact");

    const auto& initial_diagnostics = engine.Diagnostics();
    Expect(initial_diagnostics.active_voices == 0U
               && initial_diagnostics.note_on_count == 0U
               && initial_diagnostics.stolen_voice_count == 0U
               && initial_diagnostics.rejected_program_count == 0U
               && initial_diagnostics.performance_publication_count == 0U
               && initial_diagnostics.rejected_performance_count == 0U
               && initial_diagnostics.performance_generation == 0U
               && initial_diagnostics.rendered_frames == 0U
               && initial_diagnostics.output_peak_hold == 0.0f
               && initial_diagnostics.maximum_output_step_hold == 0.0f,
           "factory initialization must remain diagnostically silent");

    const uint8_t factory_notes[] = {60U, 43U, 67U, 72U};
    for(uint8_t part = 0U; part < 4U; ++part)
    {
        Expect(engine.NoteOn(part, factory_notes[part], 100U),
               "each factory Part must start its declared Machine");
        Expect(HasVoice(engine,
                        part,
                        factory_notes[part],
                        expected_structures[part],
                        false),
               "factory voice must render its Part's declared Machine");
    }

    const variasynth::Program accepted = MakeModalineProgram();
    Expect(engine.SetProgram(2U, accepted),
           "finite Modaline Program must be accepted");

    auto expect_rejected_unchanged = [&](uint8_t part,
                                         const variasynth::Program& candidate,
                                         const char* message) {
        const variasynth::Program before = engine.PartProgram(2U);
        Expect(!engine.SetProgram(part, candidate), message);
        Expect(std::memcmp(&before,
                           &engine.PartProgram(2U),
                           sizeof(before))
                   == 0,
               "rejected Program must preserve the prior complete snapshot");
    };

    variasynth::Program retired = accepted;
    retired.structure_id = variasynth::StructureId::Invalid;
    expect_rejected_unchanged(2U,
                              retired,
                              "retired numeric identity zero must reject");

    variasynth::Program unknown = accepted;
    unknown.structure_id = static_cast<variasynth::StructureId>(0xffU);
    expect_rejected_unchanged(2U, unknown, "unknown StructureId must reject");

    variasynth::Program nan_modal = accepted;
    nan_modal.modaline.parameters.aspect
        = std::numeric_limits<float>::quiet_NaN();
    expect_rejected_unchanged(2U,
                              nan_modal,
                              "NaN in selected payload must reject");

    variasynth::Program infinite_modal = accepted;
    infinite_modal.modaline.parameters.decay_seconds
        = std::numeric_limits<float>::infinity();
    expect_rejected_unchanged(2U,
                              infinite_modal,
                              "infinity in selected payload must reject");

    variasynth::Program nan_pressure = MakePhasineProgram();
    nan_pressure.pressure_depth = std::numeric_limits<float>::quiet_NaN();
    expect_rejected_unchanged(
        2U,
        nan_pressure,
        "NaN Program pressure depth must reject");

    variasynth::Program nan_filter = accepted;
    nan_filter.output_filter.cutoff_hz
        = std::numeric_limits<float>::quiet_NaN();
    expect_rejected_unchanged(2U,
                              nan_filter,
                              "NaN in common output filter must reject");
    variasynth::Program nan_contour = accepted;
    nan_contour.output_filter.contour_octaves
        = std::numeric_limits<float>::quiet_NaN();
    expect_rejected_unchanged(2U,
                              nan_contour,
                              "NaN filter-contour depth must reject");
    variasynth::Program infinite_contour = accepted;
    infinite_contour.output_filter.contour_seconds
        = std::numeric_limits<float>::infinity();
    expect_rejected_unchanged(2U,
                              infinite_contour,
                              "infinite filter-contour time must reject");
    variasynth::Program invalid_response = accepted;
    invalid_response.output_filter.response_q7
        = std::numeric_limits<int8_t>::min();
    expect_rejected_unchanged(2U,
                              invalid_response,
                              "reserved response value -128 must reject");
    expect_rejected_unchanged(4U,
                              accepted,
                              "out-of-range Part must reject");

    variasynth::Program inactive_nan = accepted;
    inactive_nan.phasine.parameters.level
        = std::numeric_limits<float>::quiet_NaN();
    Expect(engine.SetProgram(2U, inactive_nan),
           "inactive typed payload must not be interpreted");
    Expect(engine.Diagnostics().rejected_program_count == 10U,
           "Program rejection diagnostics must count every rejection");
}

void TestAllocatorContract()
{
    TestEngine engine;
    engine.Init(48000.0f);
    for(uint8_t part = 0U; part < 4U; ++part)
        engine.SetProgram(part, MakeGlassineProgram());
    const uint8_t initial_parts[] = {0U, 1U, 2U, 3U, 0U, 0U, 0U, 0U};
    const uint8_t initial_notes[] = {36U, 48U, 55U, 60U,
                                     40U, 43U, 47U, 50U};
    for(std::size_t index = 0U; index < 8U; ++index)
        Expect(engine.NoteOn(initial_parts[index],
                             initial_notes[index],
                             static_cast<uint8_t>(100U + index)),
               "initial allocator note must start");

    Expect(engine.Diagnostics().active_by_part[0] == 5U
               && engine.Diagnostics().active_by_part[1] == 1U
               && engine.Diagnostics().active_by_part[2] == 1U
               && engine.Diagnostics().active_by_part[3] == 1U,
           "initial allocation must preserve every represented Part");

    Expect(engine.NoteOn(0U, 53U, 108U),
           "busy Part replacement must start");
    Expect(engine.Diagnostics().active_by_part[0] == 5U
               && engine.Diagnostics().stolen_voice_count == 1U
               && engine.Diagnostics().incompatible_replacement_count == 1U,
           "busy Part must pay for its own next note");

    Expect(engine.NoteOn(2U, 67U, 109U),
           "underrepresented Part replacement must start");
    Expect(engine.Diagnostics().active_by_part[0] == 4U
               && engine.Diagnostics().active_by_part[2] == 2U,
           "underrepresented Part must grow from the largest donor");
    Expect(engine.Diagnostics().stolen_voice_count == 2U
               && engine.Diagnostics().incompatible_replacement_count == 2U
               && engine.Diagnostics().compatible_retarget_count == 0U,
           "product replacements must remain incompatible and counted once");

    TestEngine releasing;
    releasing.Init(48000.0f);
    for(uint8_t part = 0U; part < 4U; ++part)
        releasing.SetProgram(part, MakeGlassineProgram());
    for(uint8_t part = 0U; part < 4U; ++part)
    {
        Expect(releasing.NoteOn(part,
                                static_cast<uint8_t>(48U + part * 4U),
                                105U)
                   && releasing.NoteOn(part,
                                       static_cast<uint8_t>(49U + part * 4U),
                                       106U),
               "release-preference fixture must fill two slots per Part");
    }
    releasing.NoteOff(2U, 56U);
    Expect(releasing.NoteOn(2U, 90U, 120U),
           "requesting Part must reuse its own release tail");
    Expect(HasVoice(releasing,
                    2U,
                    90U,
                    variasynth::StructureId::Glassine,
                    true),
           "same-Part release-tail reuse must expose one pending replacement");
    Expect(releasing.Diagnostics().active_by_part[0] == 2U
               && releasing.Diagnostics().active_by_part[1] == 2U
               && releasing.Diagnostics().active_by_part[2] == 2U
               && releasing.Diagnostics().active_by_part[3] == 2U,
           "release-tail preference must not erase another Part");
}

void TestTypedRoutingAndFutureSelection()
{
    TestEngine engine;
    engine.Init(48000.0f);
    for(uint8_t part = 0U; part < 4U; ++part)
    {
        Expect(engine.SetProgram(part,
                                 ProgramFor(kStructureCases[part].id,
                                            -0.6f + part * 0.4f)),
               "one typed product Program per Part must publish");
        Expect(engine.NoteOn(part,
                             static_cast<uint8_t>(48U + part * 5U),
                             105U)
                   && engine.NoteOn(part,
                                    static_cast<uint8_t>(60U + part * 5U),
                                    109U),
               "typed routing fixture must start two notes per Part");
    }

    uint32_t tagged[4][5] = {};
    for(std::size_t index = 0U;
        index < variasynth::Engine::kVoiceCount;
        ++index)
    {
        const auto voice = engine.Voice(index);
        if(voice.active)
            ++tagged[voice.part][static_cast<uint8_t>(voice.structure)];
    }
    for(uint8_t part = 0U; part < 4U; ++part)
    {
        for(uint8_t id = 1U; id <= 4U; ++id)
        {
            Expect(tagged[part][id]
                       == (id == static_cast<uint8_t>(kStructureCases[part].id)
                               ? 2U
                               : 0U),
                   "each Part must route only to its selected Structure");
        }
    }

    TestEngine future;
    future.Init(48000.0f);
    for(uint8_t pass = 0U; pass < 2U; ++pass)
    {
        for(uint8_t part = 0U; part < 4U; ++part)
            Expect(future.NoteOn(part,
                                 static_cast<uint8_t>(48U + part * 7U + pass),
                                 static_cast<uint8_t>(100U + pass)),
                   "future-selection fixture must fill with Modaline");
    }

    Expect(future.SetProgram(0U, MakePhasineProgram()),
           "sounding Part must accept a future Phasine Program");
    uint32_t modaline_part_zero = 0U;
    for(std::size_t index = 0U;
        index < variasynth::Engine::kVoiceCount;
        ++index)
    {
        const auto voice = future.Voice(index);
        if(voice.active && voice.part == 0U
           && voice.structure == variasynth::StructureId::Modaline)
            ++modaline_part_zero;
    }
    Expect(modaline_part_zero == 2U,
           "Program selection must not mutate sounding slots");
    Expect(future.NoteOn(0U, 72U, 120U),
           "first note under changed Program must start");

    bool found_transition = false;
    bool found_old_modal  = false;
    for(std::size_t index = 0U;
        index < variasynth::Engine::kVoiceCount;
        ++index)
    {
        const auto voice = future.Voice(index);
        found_transition
            = found_transition
              || (voice.active && voice.part == 0U && voice.note == 72U
                  && voice.structure == variasynth::StructureId::Phasine
                  && voice.rendering_structure
                         == variasynth::StructureId::Modaline
                  && voice.transitioning);
        found_old_modal
            = found_old_modal
              || (voice.active && voice.part == 0U && voice.note != 72U
                  && voice.structure == variasynth::StructureId::Modaline);
    }
    Expect(found_transition,
           "next note must enter a Modaline-to-Phasine zero transition");
    Expect(found_old_modal,
           "unselected sounding slot must retain its Structure");
}

void TestStructureSelectionBands()
{
    for(uint16_t value = 0U; value < 128U; ++value)
    {
        const auto expected
            = value < 52U
                  ? variasynth::StructureId::Modaline
                  : (value < 78U
                         ? variasynth::StructureId::Phasine
                         : (value < 104U
                                ? variasynth::StructureId::Stringline
                                : variasynth::StructureId::Glassine));
        Expect(variasynth::StructureFromMidiSelection(
                   static_cast<uint8_t>(value))
                   == expected,
               "all 128 CC 119 values must select a product Structure");
    }

    TestEngine engine;
    engine.Init(48000.0f);
    for(const auto& structure : kStructureCases)
    {
        SelectStructure(engine, 0U, structure);
        Expect(variasynth::StructureFromMidiSelection(
                   variasynth::RepresentativeMidiSelection(structure.id))
                   == structure.id,
               "product representative must round-trip");
    }
    Expect(variasynth::RepresentativeMidiSelection(
               variasynth::StructureId::Invalid)
               == 0U,
           "invalid identity must not gain a representative");
}

void TestPerStructureLifecycleAndReplacement()
{
    for(const auto& structure : kStructureCases)
    {
        TestEngine engine;
        engine.Init(48000.0f);
        engine.SetProgram(0U, ProgramFor(structure.id));
        Expect(engine.NoteOn(0U, 60U, 100U)
                   && engine.NoteOn(0U, 60U, 101U),
               "two matching product notes must start");

        uint32_t gated_before     = 0U;
        uint32_t releasing_before = 0U;
        for(std::size_t index = 0U;
            index < variasynth::Engine::kVoiceCount;
            ++index)
        {
            const auto voice = engine.Voice(index);
            if(!voice.active)
                continue;
            gated_before += voice.gated ? 1U : 0U;
            releasing_before += voice.releasing ? 1U : 0U;
        }
        Expect(gated_before == (structure.gated ? 2U : 0U)
                   && releasing_before == (structure.gated ? 0U : 2U),
               "initial lifecycle classification must match policy");

        engine.NoteOff(0U, 60U);
        uint32_t gated_after     = 0U;
        uint32_t releasing_after = 0U;
        uint64_t released_age    = 0U;
        uint64_t held_age        = 0U;
        for(std::size_t index = 0U;
            index < variasynth::Engine::kVoiceCount;
            ++index)
        {
            const auto voice = engine.Voice(index);
            if(!voice.active)
                continue;
            gated_after += voice.gated ? 1U : 0U;
            releasing_after += voice.releasing ? 1U : 0U;
            if(voice.gated)
                held_age = voice.age;
            else
                released_age = released_age == 0U
                                   ? voice.age
                                   : std::min(released_age, voice.age);
        }
        if(structure.gated)
        {
            Expect(gated_after == 1U && releasing_after == 1U,
                   "gated note-off must release exactly one matching voice");
            Expect(released_age != 0U && held_age != 0U
                       && released_age < held_age,
                   "gated note-off must release the oldest matching voice");
        }
        else
            Expect(gated_after == 0U && releasing_after == 2U,
                   "ring-out note-off must preserve both natural tails");
    }

    for(const auto& donor : kStructureCases)
    {
        for(const auto& recipient : kStructureCases)
        {
            TestEngine engine;
            engine.Init(48000.0f);
            engine.SetProgram(0U, ProgramFor(donor.id));
            for(uint8_t index = 0U; index < 8U; ++index)
                Expect(engine.NoteOn(0U,
                                     static_cast<uint8_t>(36U + index),
                                     static_cast<uint8_t>(100U + index)),
                       "replacement donor slot must start");

            engine.SetProgram(1U, ProgramFor(recipient.id));
            Expect(engine.NoteOn(1U, 84U, 120U),
                   "replacement recipient must start");

            bool pending = false;
            for(std::size_t index = 0U;
                index < variasynth::Engine::kVoiceCount;
                ++index)
            {
                const auto voice = engine.Voice(index);
                pending = pending
                          || (voice.active && voice.transitioning
                              && voice.part == 1U && voice.note == 84U
                              && voice.structure == recipient.id
                              && voice.rendering_structure == donor.id);
            }
            Expect(pending,
                   "pending state must identify recipient and donor");
            RenderTransition(engine);
            Expect(HasVoice(engine, 1U, 84U, recipient.id, false),
                   "recipient must commit and complete fade-in");
            Expect(engine.Diagnostics().incompatible_replacement_count == 1U
                       && engine.Diagnostics().compatible_retarget_count == 0U,
                   "every product pair must record one incompatible replacement");
        }
    }

    for(const auto& recipient : kStructureCases)
    {
        TestEngine note_off_engine;
        note_off_engine.Init(48000.0f);
        for(uint8_t index = 0U; index < 8U; ++index)
            note_off_engine.NoteOn(0U,
                                   static_cast<uint8_t>(36U + index),
                                   100U);
        note_off_engine.SetProgram(1U, ProgramFor(recipient.id));
        note_off_engine.NoteOn(1U, 84U, 120U);
        note_off_engine.NoteOff(1U, 84U);
        RenderTransition(note_off_engine);
        Expect(HasVoice(note_off_engine, 1U, 84U, recipient.id, false)
                   == !recipient.gated,
               "pending note-off must follow gated or ring-out policy");

        TestEngine panic_engine;
        panic_engine.Init(48000.0f);
        for(uint8_t index = 0U; index < 8U; ++index)
            panic_engine.NoteOn(0U,
                                static_cast<uint8_t>(36U + index),
                                100U);
        panic_engine.SetProgram(1U, ProgramFor(recipient.id));
        panic_engine.NoteOn(1U, 84U, 120U);
        panic_engine.AllNotesOff(1U);
        RenderTransition(panic_engine);
        Expect(!HasVoice(panic_engine, 1U, 84U, recipient.id, false),
               "Part panic must cancel every pending Structure");
    }
}

void TestChannelQualifiedNotePairing()
{
    TestEngine engine;
    engine.Init(48000.0f);
    engine.SetProgram(0U, MakeGlassineProgram());
    Expect(engine.NoteOn(0U, 60U, 110U),
           "channel-qualified Glassine note must start");

    engine.NoteOff(1U, 60U);
    bool original_still_gated = false;
    for(std::size_t index = 0U;
        index < variasynth::Engine::kVoiceCount;
        ++index)
    {
        const auto voice = engine.Voice(index);
        original_still_gated
            = original_still_gated
              || (voice.active && voice.part == 0U && voice.note == 60U
                  && voice.gated && !voice.releasing);
    }
    Expect(original_still_gated,
           "another MIDI channel must not release the original Part");

    variasynth::StereoFrame block[48] = {};
    for(uint32_t index = 0U; index < 1000U; ++index)
        engine.Render(block, 48U);
    Expect(engine.Diagnostics().active_by_part[0] == 1U
               && engine.Diagnostics().active_by_part[1] == 0U,
           "mismatched-channel note-off must leave the original voice active");

    engine.NoteOff(0U, 60U);
    bool original_releasing = false;
    for(std::size_t index = 0U;
        index < variasynth::Engine::kVoiceCount;
        ++index)
    {
        const auto voice = engine.Voice(index);
        original_releasing
            = original_releasing
              || (voice.active && voice.part == 0U && voice.note == 60U
                  && !voice.gated && voice.releasing);
    }
    Expect(original_releasing,
           "correctly paired channel must release the original voice");
    for(uint32_t index = 0U; index < 4000U; ++index)
        engine.Render(block, 48U);
    Expect(engine.Diagnostics().active_voices == 0U,
           "correctly paired release must return the fixture to zero");
}

void TestPendingCancellationFixtureIsolation()
{
    TestEngine engine;
    engine.Init(48000.0f);
    const variasynth::Program glassine
        = variasynth::MakeProgram(variasynth::GlassineProgram {});
    for(uint8_t part = 0U; part < 4U; ++part)
        Expect(engine.SetProgram(part, glassine),
               "pending fixture must select default Glassine");

    const uint8_t notes[4][2] = {
        {48U, 60U},
        {36U, 43U},
        {67U, 74U},
        {72U, 79U},
    };
    const auto fill_eight = [&]() {
        for(uint8_t part = 0U; part < 4U; ++part)
        {
            for(uint8_t note_index = 0U; note_index < 2U; ++note_index)
                Expect(engine.NoteOn(part,
                                     notes[part][note_index],
                                     static_cast<uint8_t>(104U + part * 3U)),
                       "pending fixture fill must start");
        }
    };
    const auto all_notes_off = [&]() {
        for(uint8_t part = 0U; part < 4U; ++part)
            engine.AllNotesOff(part);
    };

    fill_eight();
    Expect(engine.NoteOn(0U, 84U, 120U),
           "pending note-off case must start its ninth note");
    engine.NoteOff(0U, 84U);
    RenderMilliseconds(engine, 500U);
    all_notes_off();
    RenderMilliseconds(engine, 4000U);
    Expect(engine.Diagnostics().active_voices == 0U,
           "pending cases must be separated by a complete Glassine settle");
    Expect(engine.Diagnostics().stolen_voice_count == 1U
               && engine.Diagnostics().incompatible_replacement_count == 1U
               && engine.Diagnostics().compatible_retarget_count == 0U,
           "first pending cancellation must count exactly one replacement");

    fill_eight();
    Expect(engine.Diagnostics().stolen_voice_count == 1U,
           "second pending fill must begin from a genuinely free pool");
    Expect(engine.NoteOn(0U, 86U, 120U),
           "pending Part-panic case must start its ninth note");
    engine.AllNotesOff(0U);
    RenderMilliseconds(engine, 500U);
    all_notes_off();
    RenderMilliseconds(engine, 4000U);
    Expect(engine.Diagnostics().active_voices == 0U,
           "pending fixture must finish with no sounding or pending voice");
    Expect(engine.Diagnostics().stolen_voice_count == 2U
               && engine.Diagnostics().incompatible_replacement_count == 2U
               && engine.Diagnostics().compatible_retarget_count == 0U,
           "two isolated pending cancellations must count two replacements");
}

void TestPitchBendIsFutureStrikeOnly()
{
    for(const auto& structure : kStructureCases)
    {
        TestEngine bent;
        TestEngine control;
        bent.Init(48000.0f);
        control.Init(48000.0f);
        const auto program = ProgramFor(structure.id);
        bent.SetProgram(0U, program);
        control.SetProgram(0U, program);
        bent.NoteOn(0U, 57U, 110U);
        control.NoteOn(0U, 57U, 110U);

        variasynth::StereoFrame bent_block[96] = {};
        variasynth::StereoFrame control_block[96] = {};
        bent.Render(bent_block, 96U);
        control.Render(control_block, 96U);
        bent.PitchBend(0U, 16383U);
        bent.Render(bent_block, 96U);
        control.Render(control_block, 96U);
        Expect(FramesEqual(bent_block, control_block, 96U),
               "pitch bend must not retune an existing product voice");

        bent.NoteOn(0U, 69U, 110U);
        control.NoteOn(0U, 69U, 110U);
        bool diverged = false;
        for(uint8_t block = 0U; block < 4U; ++block)
        {
            bent.Render(bent_block, 96U);
            control.Render(control_block, 96U);
            diverged = diverged
                       || !FramesEqual(bent_block, control_block, 96U);
        }
        Expect(diverged, "pitch bend must affect the following strike");
    }
}

void TestPhasineChannelPressure()
{
    TestEngine mapping;
    mapping.Init(48000.0f);
    Expect(mapping.SetProgram(0U, MakePhasineProgram())
               && mapping.PartProgram(0U).pressure_depth == 0.35f,
           "Program must expose the declared positive pressure-depth default");
    Expect(mapping.StageControlChange(0U, 31U, 0U)
               && mapping.PartProgram(0U).pressure_depth == -0.75f,
           "CC 31 zero must map to the negative pressure-depth endpoint");
    Expect(mapping.StageControlChange(0U, 31U, 64U)
               && mapping.PartProgram(0U).pressure_depth == 0.0f,
           "CC 31 center must be exact neutral pressure depth");
    Expect(mapping.StageControlChange(0U, 31U, 127U)
               && mapping.PartProgram(0U).pressure_depth == 0.75f,
           "CC 31 maximum must map to the positive pressure-depth endpoint");

    // A neutral depth must make even maximum pressure the exact old path.
    TestEngine neutral;
    TestEngine neutral_control;
    neutral.Init(48000.0f);
    neutral_control.Init(48000.0f);
    Expect(neutral.SetProgram(0U, MakePhasineProgram())
               && neutral_control.SetProgram(0U, MakePhasineProgram()),
           "neutral pressure fixtures must accept Phasine");
    neutral.ControlChange(0U, 31U, 64U);
    neutral.ChannelPressure(0U, 127U);
    Expect(neutral.NoteOn(0U, 60U, 116U)
               && neutral_control.NoteOn(0U, 60U, 116U),
           "neutral pressure fixtures must start");
    variasynth::StereoFrame neutral_block[96] = {};
    variasynth::StereoFrame neutral_control_block[96] = {};
    bool neutral_exact = true;
    for(uint8_t block = 0U; block < 8U; ++block)
    {
        neutral.Render(neutral_block, 96U);
        neutral_control.Render(neutral_control_block, 96U);
        neutral_exact
            = neutral_exact
              && FramesEqual(neutral_block, neutral_control_block, 96U);
    }
    Expect(neutral_exact,
           "CC 31 neutral must make maximum pressure bit-exactly inert");

    TestEngine rejected;
    TestEngine rejected_control;
    rejected.Init(48000.0f);
    rejected_control.Init(48000.0f);
    Expect(rejected.SetProgram(0U, MakePhasineProgram())
               && rejected_control.SetProgram(0U, MakePhasineProgram()),
           "rejected pressure fixtures must accept Phasine");
    rejected.ChannelPressure(4U, 127U);
    rejected.ChannelPressure(0U, 128U);
    Expect(rejected.NoteOn(0U, 64U, 112U)
               && rejected_control.NoteOn(0U, 64U, 112U),
           "rejected pressure fixtures must start");
    rejected.Render(neutral_block, 96U);
    rejected_control.Render(neutral_control_block, 96U);
    Expect(FramesEqual(neutral_block, neutral_control_block, 96U),
           "invalid pressure Part and value must leave future output unchanged");

    // Pressure has typed Phasine and Glassine destinations. The two struck
    // Structures must remain exact.
    for(const auto& structure : kStructureCases)
    {
        if(structure.id == variasynth::StructureId::Phasine
           || structure.id == variasynth::StructureId::Glassine)
            continue;
        TestEngine changed;
        TestEngine control;
        changed.Init(48000.0f);
        control.Init(48000.0f);
        const auto program = ProgramFor(structure.id);
        Expect(changed.SetProgram(0U, program)
                   && control.SetProgram(0U, program),
               "physical pressure-isolation fixture must accept its Program");
        changed.ChannelPressure(0U, 127U);
        Expect(changed.NoteOn(0U, 55U, 118U)
                   && control.NoteOn(0U, 55U, 118U),
               "physical pressure-isolation fixture must start");
        bool exact = true;
        for(uint8_t block = 0U; block < 4U; ++block)
        {
            if(block == 2U)
                changed.ChannelPressure(0U, 31U);
            changed.Render(neutral_block, 96U);
            control.Render(neutral_control_block, 96U);
            exact = exact
                    && FramesEqual(
                        neutral_block, neutral_control_block, 96U);
        }
        Expect(exact,
               "pressure must leave non-responsive Structures bit-exact");
    }

    TestEngine changed;
    TestEngine control;
    changed.Init(48000.0f);
    control.Init(48000.0f);
    Expect(changed.SetProgram(0U, MakePhasineProgram())
               && control.SetProgram(0U, MakePhasineProgram())
               && changed.NoteOn(0U, 60U, 120U)
               && control.NoteOn(0U, 60U, 120U),
           "live pressure fixtures must start matching Phasine voices");
    variasynth::StereoFrame changed_block[96] = {};
    variasynth::StereoFrame control_block[96] = {};
    changed.Render(changed_block, 96U);
    control.Render(control_block, 96U);
    Expect(FramesEqual(changed_block, control_block, 96U),
           "zero pressure must retain exact default output");

    changed.ChannelPressure(1U, 127U);
    changed.Render(changed_block, 96U);
    control.Render(control_block, 96U);
    Expect(FramesEqual(changed_block, control_block, 96U),
           "another Part's pressure must leave a sounding Phasine bit-exact");

    const uint32_t changed_steps_before
        = changed.Diagnostics().output_step_over_threshold_count;
    const uint32_t control_steps_before
        = control.Diagnostics().output_step_over_threshold_count;
    changed.ChannelPressure(0U, 127U);
    bool diverged = false;
    bool finite   = true;
    for(uint8_t block = 0U; block < 8U; ++block)
    {
        changed.Render(changed_block, 96U);
        control.Render(control_block, 96U);
        diverged = diverged
                   || !FramesEqual(changed_block, control_block, 96U);
        finite = finite && FramesFinite(changed_block, 96U);
    }
    Expect(diverged && finite,
           "owning-Part pressure must move active Phasine brightness finitely");
    bool lifecycle_equal = true;
    for(std::size_t index = 0U;
        index < variasynth::Engine::kVoiceCount;
        ++index)
        lifecycle_equal
            = lifecycle_equal
              && VoiceSnapshotsEqual(changed.Voice(index), control.Voice(index));
    Expect(lifecycle_equal,
           "pressure must not alter allocation, gate, or voice lifecycle");

    changed.ChannelPressure(0U, 0U);
    double returning_difference = 0.0;
    for(uint8_t block = 0U; block < 20U; ++block)
    {
        changed.Render(changed_block, 96U);
        control.Render(control_block, 96U);
        returning_difference
            += FrameDifference(changed_block, control_block, 96U);
    }
    for(uint8_t block = 0U; block < 80U; ++block)
    {
        changed.Render(changed_block, 96U);
        control.Render(control_block, 96U);
    }
    double settled_difference = 0.0;
    for(uint8_t block = 0U; block < 20U; ++block)
    {
        changed.Render(changed_block, 96U);
        control.Render(control_block, 96U);
        settled_difference
            += FrameDifference(changed_block, control_block, 96U);
    }
    Expect(returning_difference > 0.0
               && settled_difference < returning_difference * 0.01,
           "pressure return must converge smoothly toward the unpressured path");
    const uint32_t changed_step_delta
        = changed.Diagnostics().output_step_over_threshold_count
          - changed_steps_before;
    const uint32_t control_step_delta
        = control.Diagnostics().output_step_over_threshold_count
          - control_steps_before;
    Expect(changed_step_delta <= control_step_delta,
           "pressure motion must not add an output step-fault crossing");

    TestEngine selected_away;
    TestEngine selected_away_control;
    selected_away.Init(48000.0f);
    selected_away_control.Init(48000.0f);
    Expect(selected_away.SetProgram(0U, MakePhasineProgram())
               && selected_away_control.SetProgram(
                   0U, MakePhasineProgram())
               && selected_away.NoteOn(0U, 62U, 119U)
               && selected_away_control.NoteOn(0U, 62U, 119U),
           "future-selection pressure fixtures must start Phasine");
    selected_away.Render(changed_block, 96U);
    selected_away_control.Render(control_block, 96U);
    const uint8_t modaline_selection
        = variasynth::RepresentativeMidiSelection(
            variasynth::StructureId::Modaline);
    selected_away.ControlChange(
        0U, variasynth::kStructureSelectController, modaline_selection);
    selected_away_control.ControlChange(
        0U, variasynth::kStructureSelectController, modaline_selection);
    selected_away.ChannelPressure(0U, 127U);
    selected_away.Render(changed_block, 96U);
    selected_away_control.Render(control_block, 96U);
    Expect(selected_away.PartProgram(0U).structure_id
                   == variasynth::StructureId::Modaline
               && !FramesEqual(changed_block, control_block, 96U),
           "future Machine selection must not detach pressure from a sounding Phasine");
    bool selected_away_lifecycle_equal = true;
    for(std::size_t index = 0U;
        index < variasynth::Engine::kVoiceCount;
        ++index)
        selected_away_lifecycle_equal
            = selected_away_lifecycle_equal
              && VoiceSnapshotsEqual(selected_away.Voice(index),
                                     selected_away_control.Voice(index));
    Expect(selected_away_lifecycle_equal,
           "pressure after future selection must preserve the ringing voice lifecycle");

    // Part pressure lives outside Program state and survives a Machine change.
    TestEngine held;
    TestEngine held_control;
    held.Init(48000.0f);
    held_control.Init(48000.0f);
    held.ChannelPressure(0U, 127U);
    Expect(held.SetProgram(0U, MakePhasineProgram())
               && held_control.SetProgram(0U, MakePhasineProgram())
               && held.NoteOn(0U, 67U, 121U)
               && held_control.NoteOn(0U, 67U, 121U),
           "held pressure selection fixtures must start");
    variasynth::StereoFrame held_frame[1] = {};
    variasynth::StereoFrame held_control_frame[1] = {};
    held.Render(held_frame, 1U);
    held_control.Render(held_control_frame, 1U);
    Expect(!FramesEqual(held_frame, held_control_frame, 1U),
           "held pressure must affect the first sample after Machine selection");

    TestEngine lifecycle_pressure;
    TestEngine lifecycle_pressure_control;
    lifecycle_pressure.Init(48000.0f);
    lifecycle_pressure_control.Init(48000.0f);
    lifecycle_pressure.ChannelPressure(0U, 127U);
    lifecycle_pressure.AllNotesOff(0U);
    lifecycle_pressure.NoteOff(0U, 60U);
    Expect(lifecycle_pressure.SetProgram(0U, MakePhasineProgram())
               && lifecycle_pressure_control.SetProgram(
                   0U, MakePhasineProgram())
               && lifecycle_pressure.NoteOn(0U, 60U, 118U)
               && lifecycle_pressure_control.NoteOn(0U, 60U, 118U),
           "lifecycle pressure fixtures must start");
    lifecycle_pressure.Render(held_frame, 1U);
    lifecycle_pressure_control.Render(held_control_frame, 1U);
    Expect(!FramesEqual(held_frame, held_control_frame, 1U),
           "note-off and Part panic must not reset the pressure gesture");

    lifecycle_pressure.Init(48000.0f);
    lifecycle_pressure_control.Init(48000.0f);
    Expect(lifecycle_pressure.SetProgram(0U, MakePhasineProgram())
               && lifecycle_pressure_control.SetProgram(
                   0U, MakePhasineProgram())
               && lifecycle_pressure.NoteOn(0U, 60U, 118U)
               && lifecycle_pressure_control.NoteOn(0U, 60U, 118U),
           "reset pressure fixtures must restart");
    lifecycle_pressure.Render(changed_block, 96U);
    lifecycle_pressure_control.Render(control_block, 96U);
    Expect(FramesEqual(changed_block, control_block, 96U),
           "Engine initialization must reset Part pressure to exact zero");

    // A pressure event arriving while a Phasine start is pending must update
    // only the recipient; its Modaline donor fade remains bit-identical.
    TestEngine pending;
    TestEngine pending_control;
    pending.Init(48000.0f);
    pending_control.Init(48000.0f);
    Expect(pending.SetProgram(0U, MakeModalineProgram())
               && pending_control.SetProgram(0U, MakeModalineProgram()),
           "pending pressure fixtures must accept Modaline donors");
    for(uint8_t note = 48U; note < 56U; ++note)
        Expect(pending.NoteOn(0U, note, 112U)
                   && pending_control.NoteOn(0U, note, 112U),
               "pending pressure fixtures must fill all eight slots");
    Expect(pending.SetProgram(0U, MakePhasineProgram())
               && pending_control.SetProgram(0U, MakePhasineProgram())
               && pending.NoteOn(0U, 84U, 120U)
               && pending_control.NoteOn(0U, 84U, 120U),
           "pending pressure recipients must enter replacement");
    pending.ChannelPressure(0U, 127U);
    variasynth::StereoFrame pending_block[48] = {};
    variasynth::StereoFrame pending_control_block[48] = {};
    pending.Render(pending_block, 48U);
    pending_control.Render(pending_control_block, 48U);
    Expect(FramesEqual(pending_block, pending_control_block, 48U),
           "pending pressure must not leak into the donor fade");
    bool pending_diverged = false;
    for(uint8_t block = 0U; block < 4U; ++block)
    {
        pending.Render(pending_block, 48U);
        pending_control.Render(pending_control_block, 48U);
        pending_diverged
            = pending_diverged
              || !FramesEqual(
                  pending_block, pending_control_block, 48U);
    }
    Expect(pending_diverged,
           "pending Phasine must start directly at its latest pressure target");
}

void TestGlassineChannelPressure()
{
    // Program-level depth remains writable while a non-responsive Machine is
    // selected, but cannot alter that Machine's output.
    TestEngine mapping;
    mapping.Init(48000.0f);
    Expect(mapping.SetProgram(0U, MakeModalineProgram())
               && mapping.StageControlChange(0U, 31U, 0U)
               && mapping.PartProgram(0U).pressure_depth == -0.75f
               && mapping.StageControlChange(0U, 31U, 64U)
               && mapping.PartProgram(0U).pressure_depth == 0.0f
               && mapping.StageControlChange(0U, 31U, 127U)
               && mapping.PartProgram(0U).pressure_depth == 0.75f,
           "CC 31 must remain one Program mapping across Machine selection");

    // Exact neutral includes the full Glassine recurrence, not merely raw
    // state. Held pressure at zero depth must reproduce the old voice sample
    // for sample.
    TestEngine neutral;
    TestEngine neutral_control;
    neutral.Init(48000.0f);
    neutral_control.Init(48000.0f);
    Expect(neutral.SetProgram(0U, MakeGlassineProgram())
               && neutral_control.SetProgram(0U, MakeGlassineProgram()),
           "neutral Glassine pressure fixtures must accept Programs");
    neutral.ControlChange(0U, 31U, 64U);
    neutral.ChannelPressure(0U, 127U);
    Expect(neutral.NoteOn(0U, 60U, 116U)
               && neutral_control.NoteOn(0U, 60U, 116U),
           "neutral Glassine pressure fixtures must start");
    variasynth::StereoFrame neutral_block[96] = {};
    variasynth::StereoFrame control_block[96] = {};
    bool neutral_exact = true;
    for(uint8_t block = 0U; block < 48U; ++block)
    {
        neutral.Render(neutral_block, 96U);
        neutral_control.Render(control_block, 96U);
        neutral_exact = neutral_exact
                        && FramesEqual(neutral_block, control_block, 96U);
    }
    Expect(neutral_exact,
           "CC 31 neutral must make Glassine pressure bit-exactly inert");

    TestEngine changed;
    TestEngine control;
    changed.Init(48000.0f);
    control.Init(48000.0f);
    Expect(changed.SetProgram(0U, MakeGlassineProgram())
               && control.SetProgram(0U, MakeGlassineProgram())
               && changed.NoteOn(0U, 57U, 120U)
               && control.NoteOn(0U, 57U, 120U),
           "live Glassine pressure fixtures must start matching voices");

    for(uint8_t block = 0U; block < 48U; ++block)
    {
        changed.Render(neutral_block, 96U);
        control.Render(control_block, 96U);
    }
    changed.ChannelPressure(1U, 127U);
    changed.Render(neutral_block, 96U);
    control.Render(control_block, 96U);
    Expect(FramesEqual(neutral_block, control_block, 96U),
           "another Part's pressure must leave sounding Glassine bit-exact");

    const uint32_t changed_steps_before
        = changed.Diagnostics().output_step_over_threshold_count;
    const uint32_t control_steps_before
        = control.Diagnostics().output_step_over_threshold_count;
    changed.ChannelPressure(0U, 127U);
    bool diverged = false;
    bool finite   = true;
    for(uint8_t block = 0U; block < 48U; ++block)
    {
        changed.Render(neutral_block, 96U);
        control.Render(control_block, 96U);
        diverged = diverged
                   || !FramesEqual(neutral_block, control_block, 96U);
        finite = finite && FramesFinite(neutral_block, 96U);
    }
    Expect(diverged && finite,
           "owning-Part pressure must move active Glassine force finitely");
    bool lifecycle_equal = true;
    for(std::size_t index = 0U;
        index < variasynth::Engine::kVoiceCount;
        ++index)
        lifecycle_equal
            = lifecycle_equal
              && VoiceSnapshotsEqual(changed.Voice(index), control.Voice(index));
    Expect(lifecycle_equal,
           "Glassine pressure must not alter allocation, gate, or lifecycle");

    changed.ChannelPressure(0U, 0U);
    for(uint8_t block = 0U; block < 160U; ++block)
    {
        changed.Render(neutral_block, 96U);
        finite = finite && FramesFinite(neutral_block, 96U);
    }
    Expect(finite,
           "Glassine return to programmed pressure must remain finite");
    const uint32_t changed_step_delta
        = changed.Diagnostics().output_step_over_threshold_count
          - changed_steps_before;
    const uint32_t control_step_delta
        = control.Diagnostics().output_step_over_threshold_count
          - control_steps_before;
    Expect(changed_step_delta <= control_step_delta,
           "Glassine pressure motion must not add an output step-fault crossing");

    changed.ControlChange(0U, 16U, 127U);
    bool base_pressure_diverged = false;
    for(uint8_t block = 0U; block < 24U; ++block)
    {
        changed.Render(neutral_block, 96U);
        control.Render(control_block, 96U);
        base_pressure_diverged
            = base_pressure_diverged
              || !FramesEqual(neutral_block, control_block, 96U);
    }
    Expect(base_pressure_diverged,
           "Glassine CC 16 must publish the live base of the same force target");

    // Selecting the next Machine changes only future notes. A ringing
    // Glassine remains the pressure destination owned by its physical slot.
    TestEngine selected_away;
    TestEngine selected_away_control;
    selected_away.Init(48000.0f);
    selected_away_control.Init(48000.0f);
    Expect(selected_away.SetProgram(0U, MakeGlassineProgram())
               && selected_away_control.SetProgram(
                   0U, MakeGlassineProgram())
               && selected_away.NoteOn(0U, 62U, 119U)
               && selected_away_control.NoteOn(0U, 62U, 119U),
           "future-selection Glassine fixtures must start");
    for(uint8_t block = 0U; block < 24U; ++block)
    {
        selected_away.Render(neutral_block, 96U);
        selected_away_control.Render(control_block, 96U);
    }
    const uint8_t modaline_selection
        = variasynth::RepresentativeMidiSelection(
            variasynth::StructureId::Modaline);
    selected_away.ControlChange(
        0U, variasynth::kStructureSelectController, modaline_selection);
    selected_away_control.ControlChange(
        0U, variasynth::kStructureSelectController, modaline_selection);
    selected_away.ChannelPressure(0U, 127U);
    bool selected_away_diverged = false;
    for(uint8_t block = 0U; block < 16U; ++block)
    {
        selected_away.Render(neutral_block, 96U);
        selected_away_control.Render(control_block, 96U);
        selected_away_diverged
            = selected_away_diverged
              || !FramesEqual(neutral_block, control_block, 96U);
    }
    Expect(selected_away.PartProgram(0U).structure_id
                   == variasynth::StructureId::Modaline
               && selected_away_diverged,
           "future selection must not detach pressure from sounding Glassine");

    // Held pressure belongs to the Part and reaches the first physical sample.
    TestEngine held;
    TestEngine held_control;
    held.Init(48000.0f);
    held_control.Init(48000.0f);
    held.ChannelPressure(0U, 127U);
    Expect(held.SetProgram(0U, MakeGlassineProgram())
               && held_control.SetProgram(0U, MakeGlassineProgram())
               && held.NoteOn(0U, 67U, 121U)
               && held_control.NoteOn(0U, 67U, 121U),
           "held Glassine pressure fixtures must start");
    variasynth::StereoFrame held_frame[1] = {};
    variasynth::StereoFrame held_control_frame[1] = {};
    held.Render(held_frame, 1U);
    held_control.Render(held_control_frame, 1U);
    Expect(!FramesEqual(held_frame, held_control_frame, 1U),
           "held pressure must affect Glassine's first rendered sample");

    // A pending target changes only the Glassine recipient. The Modaline donor
    // remains exact through its complete 48-sample fade.
    TestEngine pending;
    TestEngine pending_control;
    pending.Init(48000.0f);
    pending_control.Init(48000.0f);
    Expect(pending.SetProgram(0U, MakeModalineProgram())
               && pending_control.SetProgram(0U, MakeModalineProgram()),
           "pending Glassine pressure fixtures must accept donors");
    for(uint8_t note = 48U; note < 56U; ++note)
        Expect(pending.NoteOn(0U, note, 112U)
                   && pending_control.NoteOn(0U, note, 112U),
               "pending Glassine pressure fixtures must fill all slots");
    Expect(pending.SetProgram(0U, MakeGlassineProgram())
               && pending_control.SetProgram(0U, MakeGlassineProgram())
               && pending.NoteOn(0U, 84U, 120U)
               && pending_control.NoteOn(0U, 84U, 120U),
           "pending Glassine pressure recipients must enter replacement");
    pending.ChannelPressure(0U, 127U);
    variasynth::StereoFrame pending_block[48] = {};
    variasynth::StereoFrame pending_control_block[48] = {};
    pending.Render(pending_block, 48U);
    pending_control.Render(pending_control_block, 48U);
    Expect(FramesEqual(pending_block, pending_control_block, 48U),
           "pending Glassine pressure must not leak into donor fade");
    bool pending_diverged = false;
    for(uint8_t block = 0U; block < 8U; ++block)
    {
        pending.Render(pending_block, 48U);
        pending_control.Render(pending_control_block, 48U);
        pending_diverged
            = pending_diverged
              || !FramesEqual(
                  pending_block, pending_control_block, 48U);
    }
    Expect(pending_diverged,
           "pending Glassine must start directly at latest pressure target");

    // Immediate and analog-style staged publication must compose to the same
    // single target without advancing either physical trajectory between events.
    TestEngine immediate;
    TestEngine staged;
    immediate.Init(48000.0f);
    staged.Init(48000.0f);
    Expect(immediate.SetProgram(0U, MakeGlassineProgram())
               && staged.SetProgram(0U, MakeGlassineProgram())
               && immediate.NoteOn(0U, 65U, 117U)
               && staged.NoteOn(0U, 65U, 117U),
           "staged Glassine pressure fixtures must start");
    immediate.Render(neutral_block, 96U);
    staged.Render(control_block, 96U);
    immediate.ControlChange(0U, 16U, 29U);
    immediate.ControlChange(0U, 31U, 93U);
    immediate.ChannelPressure(0U, 101U);
    const bool base_dirty = staged.StageControlChange(0U, 16U, 29U);
    const bool depth_dirty = staged.StageControlChange(0U, 31U, 93U);
    staged.ChannelPressure(0U, 101U);
    staged.PublishPartParameterTargets(
        base_dirty || depth_dirty ? 0x01U : 0x00U);
    Expect(base_dirty && depth_dirty
               && ProgramsEqual(
                   immediate.PartProgram(0U), staged.PartProgram(0U)),
           "Glassine CC 16/31 must request one staged Part publication");
    immediate.Render(neutral_block, 96U);
    staged.Render(control_block, 96U);
    Expect(FramesEqual(neutral_block, control_block, 96U),
           "Glassine CC 16, CC 31, and pressure must compose across backends");

    // Inactive typed payloads remain outside Program validation. If future
    // selection replaces the Program while an older physical voice rings, an
    // invalid inactive destination must fail closed rather than enter DSP.
    TestEngine invalid_destination;
    TestEngine invalid_destination_control;
    invalid_destination.Init(48000.0f);
    invalid_destination_control.Init(48000.0f);
    Expect(invalid_destination.SetProgram(0U, MakeGlassineProgram())
               && invalid_destination_control.SetProgram(
                   0U, MakeGlassineProgram())
               && invalid_destination.NoteOn(0U, 71U, 121U)
               && invalid_destination_control.NoteOn(0U, 71U, 121U),
           "inactive-destination fixtures must start");
    invalid_destination.Render(neutral_block, 96U);
    invalid_destination_control.Render(control_block, 96U);
    auto invalid_inactive = MakeModalineProgram();
    invalid_inactive.glassine.parameters.pressure
        = std::numeric_limits<float>::quiet_NaN();
    Expect(invalid_destination.SetProgram(0U, invalid_inactive)
               && invalid_destination_control.SetProgram(
                   0U, MakeModalineProgram()),
           "selected Program must not interpret an inactive payload");
    invalid_destination.ChannelPressure(0U, 127U);
    invalid_destination.Render(neutral_block, 96U);
    invalid_destination_control.Render(control_block, 96U);
    Expect(FramesEqual(neutral_block, control_block, 96U)
               && FramesFinite(neutral_block, 96U),
           "invalid inactive pressure destination must fail closed");

    // Multiple source updates before one audio boundary coalesce to the final
    // Part value. The physical target is published once before that boundary's
    // first sample, so event density cannot advance the smoother early.
    TestEngine coalesced;
    TestEngine final_only;
    coalesced.Init(48000.0f);
    final_only.Init(48000.0f);
    Expect(coalesced.SetProgram(0U, MakeGlassineProgram())
               && final_only.SetProgram(0U, MakeGlassineProgram())
               && coalesced.NoteOn(0U, 69U, 123U)
               && final_only.NoteOn(0U, 69U, 123U),
           "coalesced pressure fixtures must start");
    coalesced.Render(neutral_block, 96U);
    final_only.Render(control_block, 96U);
    coalesced.ChannelPressure(0U, 23U);
    coalesced.ChannelPressure(0U, 79U);
    coalesced.ChannelPressure(0U, 117U);
    final_only.ChannelPressure(0U, 117U);
    coalesced.Render(neutral_block, 96U);
    final_only.Render(control_block, 96U);
    Expect(FramesEqual(neutral_block, control_block, 96U),
           "same-boundary pressure updates must publish only the final target");
}

void TestControlSurfaceAndPublication()
{
    TestEngine engine;
    engine.Init(48000.0f);
    Expect(!engine.StageControlChange(9U, 16U, 100U),
           "out-of-range Part must reject");
    Expect(!engine.StageControlChange(0U, 16U, 128U),
           "out-of-range MIDI value must reject");
    Expect(engine.PartProgram(0U).output_filter.contour_octaves == 0.65f
               && engine.PartProgram(0U).output_filter.contour_seconds
                      == 0.18f
               && engine.PartProgram(0U).output_filter.key_tracking_q15
                      == 8192
               && engine.PartProgram(0U).output_filter.response_q7
                      == variasynth::dsp::kLowpassOutputFilterResponseQ7,
           "Rainplate filter contour/tracking and response must be canonical");

    const auto tracking_unchanged = engine.PartProgram(0U);
    Expect(!engine.StageControlChange(9U, 14U, 0U)
               && !engine.StageControlChange(0U, 14U, 128U)
               && ProgramsEqual(
                   tracking_unchanged, engine.PartProgram(0U)),
           "invalid filter-tracking addresses must preserve Program state");

    const auto response_unchanged = engine.PartProgram(0U);
    Expect(!engine.StageControlChange(9U, 15U, 0U)
               && !engine.StageControlChange(0U, 15U, 128U)
               && ProgramsEqual(
                   response_unchanged, engine.PartProgram(0U)),
           "invalid filter-response addresses must preserve Program state");

    const float aspect_before
        = engine.PartProgram(0U).modaline.parameters.aspect;
    Expect(!engine.StageControlChange(0U, 16U, 127U),
           "Modaline control must remain next-note-only");
    Expect(engine.PartProgram(0U).modaline.parameters.aspect > aspect_before,
           "Modaline control must reach raw Part state");
    const auto unchanged = engine.PartProgram(0U);
    Expect(!engine.StageControlChange(0U, 3U, 100U)
               && std::memcmp(&unchanged,
                              &engine.PartProgram(0U),
                              sizeof(unchanged))
                      == 0,
           "unmapped control must leave the Program unchanged");

    Expect(engine.StageControlChange(0U, 10U, 127U)
               && variasynth::ProgramPan(engine.PartProgram(0U)) == 1.0f,
           "CC 10 must map to the common hard-right live target");

    Expect(!engine.StageControlChange(0U, 14U, 0U)
               && engine.PartProgram(0U).output_filter.key_tracking_q15
                      == -variasynth::dsp::kMaximumOutputFilterTrackingQ15,
           "CC 14 zero must map to exactly -100 percent key tracking");
    Expect(!engine.StageControlChange(0U, 14U, 64U)
               && engine.PartProgram(0U).output_filter.key_tracking_q15
                      == 0,
           "CC 14 center must map to exact neutral key tracking");
    Expect(!engine.StageControlChange(0U, 14U, 127U)
               && engine.PartProgram(0U).output_filter.key_tracking_q15
                      == variasynth::dsp::kMaximumOutputFilterTrackingQ15,
           "CC 14 maximum must map to exactly +100 percent key tracking");

    int8_t previous_response
        = variasynth::dsp::kLowpassOutputFilterResponseQ7;
    bool response_monotonic = true;
    for(uint16_t value = 0U; value <= 127U; ++value)
    {
        Expect(!engine.StageControlChange(
                   0U, 15U, static_cast<uint8_t>(value)),
               "CC 15 must remain a cheap next-strike control");
        const int8_t response
            = engine.PartProgram(0U).output_filter.response_q7;
        response_monotonic
            = response_monotonic && response >= previous_response;
        previous_response = response;
    }
    Expect(response_monotonic,
           "CC 15 response mapping must be monotonic across every value");
    Expect(!engine.StageControlChange(0U, 15U, 0U)
               && engine.PartProgram(0U).output_filter.response_q7
                      == variasynth::dsp::kLowpassOutputFilterResponseQ7,
           "CC 15 zero must map to exact low-pass");
    Expect(!engine.StageControlChange(0U, 15U, 64U)
               && engine.PartProgram(0U).output_filter.response_q7
                      == variasynth::dsp::kBandpassOutputFilterResponseQ7,
           "CC 15 center must map to exact band-pass");
    Expect(!engine.StageControlChange(0U, 15U, 127U)
               && engine.PartProgram(0U).output_filter.response_q7
                      == variasynth::dsp::kHighpassOutputFilterResponseQ7,
           "CC 15 maximum must map to exact high-pass");

    Expect(engine.StageControlChange(0U, 24U, 0U)
               && !engine.PartProgram(0U).output_filter.bypass
               && engine.PartProgram(0U).output_filter.cutoff_hz == 40.0f,
           "CC 24 zero must select the declared 40 Hz live target");
    Expect(engine.StageControlChange(0U, 24U, 126U)
               && !engine.PartProgram(0U).output_filter.bypass
               && std::fabs(
                      engine.PartProgram(0U).output_filter.cutoff_hz
                      - 18000.0f)
                      < 0.01f,
           "CC 24 value 126 must select the filtered 18 kHz endpoint");
    Expect(engine.StageControlChange(0U, 24U, 127U)
               && engine.PartProgram(0U).output_filter.bypass
               && engine.PartProgram(0U).output_filter.cutoff_hz == 18000.0f,
           "CC 24 value 127 must select exact dry bypass");
    Expect(engine.StageControlChange(0U, 25U, 127U)
               && engine.PartProgram(0U).output_filter.resonance == 1.0f,
           "CC 25 must map to the common normalized resonance target");
    Expect(!engine.StageControlChange(0U, 26U, 0U)
               && engine.PartProgram(0U).output_filter.contour_octaves
                      == -4.0f,
           "CC 26 zero must map to exactly -4 contour octaves");
    Expect(!engine.StageControlChange(0U, 26U, 64U)
               && engine.PartProgram(0U).output_filter.contour_octaves
                      == 0.0f,
           "CC 26 center must map to exact neutral contour depth");
    Expect(!engine.StageControlChange(0U, 26U, 127U)
               && engine.PartProgram(0U).output_filter.contour_octaves
                      == 4.0f,
           "CC 26 maximum must map to exactly +4 contour octaves");
    Expect(!engine.StageControlChange(0U, 27U, 0U)
               && engine.PartProgram(0U).output_filter.contour_seconds
                      == 0.005f,
           "CC 27 zero must map to the 5 ms contour endpoint");
    Expect(!engine.StageControlChange(0U, 27U, 127U)
               && engine.PartProgram(0U).output_filter.contour_seconds
                      == 4.0f,
           "CC 27 maximum must map to the four-second contour endpoint");

    TestEngine resonance_mapping;
    resonance_mapping.Init(48000.0f);
    resonance_mapping.SetProgram(0U, MakePhasineProgram());
    bool resonance_monotonic = true;
    float previous_resonance = 0.0f;
    for(uint16_t value = 0U; value <= 127U; ++value)
    {
        const bool publish = resonance_mapping.StageControlChange(
            0U, 19U, static_cast<uint8_t>(value));
        const float mapped
            = resonance_mapping.PartProgram(0U).phasine.parameters.resonance;
        resonance_monotonic
            = resonance_monotonic && !publish
              && mapped == static_cast<float>(value) / 127.0f
              && mapped >= previous_resonance;
        previous_resonance = mapped;
    }
    Expect(resonance_monotonic,
           "Phasine CC 19 must map monotonically and remain next-strike-only");
    const auto resonance_unchanged = resonance_mapping.PartProgram(0U);
    Expect(!resonance_mapping.StageControlChange(9U, 19U, 64U)
               && !resonance_mapping.StageControlChange(0U, 19U, 128U)
               && ProgramsEqual(resonance_unchanged,
                                resonance_mapping.PartProgram(0U)),
           "invalid Phasine resonance addresses must preserve Program state");
    Expect(!resonance_mapping.StageControlChange(0U, 20U, 127U),
           "Phasine resonance ratio must remain next-strike-only");

    const variasynth::StructureId non_live_cc19[] = {
        variasynth::StructureId::Modaline,
        variasynth::StructureId::Stringline,
        variasynth::StructureId::Glassine,
    };
    for(const auto structure : non_live_cc19)
    {
        TestEngine typed;
        typed.Init(48000.0f);
        typed.SetProgram(0U, ProgramFor(structure));
        Expect(!typed.StageControlChange(0U, 19U, 127U),
               "non-Phasine CC 19 meanings must remain next-strike-only");
    }

    TestEngine changed;
    TestEngine control;
    changed.Init(48000.0f);
    control.Init(48000.0f);
    changed.SetProgram(0U, MakePhasineProgram());
    control.SetProgram(0U, MakePhasineProgram());
    changed.NoteOn(0U, 60U, 110U);
    control.NoteOn(0U, 60U, 110U);
    variasynth::StereoFrame changed_block[256] = {};
    variasynth::StereoFrame control_block[256] = {};
    changed.Render(changed_block, 256U);
    control.Render(control_block, 256U);

    Expect(changed.StageControlChange(0U, 16U, 12U),
           "Phasine CC 16 must mark its Part dirty");
    changed.PublishPartParameterTargets(0x01U);
    changed.Render(changed_block, 256U);
    control.Render(control_block, 256U);
    Expect(!FramesEqual(changed_block, control_block, 256U),
           "published Phasine brightness must reach the active voice");

    TestEngine next_note_changed;
    TestEngine next_note_control;
    next_note_changed.Init(48000.0f);
    next_note_control.Init(48000.0f);
    next_note_changed.SetProgram(0U, MakePhasineProgram());
    next_note_control.SetProgram(0U, MakePhasineProgram());
    next_note_changed.NoteOn(0U, 60U, 110U);
    next_note_control.NoteOn(0U, 60U, 110U);
    next_note_changed.Render(changed_block, 256U);
    next_note_control.Render(control_block, 256U);
    Expect(!next_note_changed.StageControlChange(0U, 19U, 120U),
           "Phasine resonance must remain next-note-only");
    next_note_changed.PublishPartParameterTargets(0x00U);
    next_note_changed.Render(changed_block, 256U);
    next_note_control.Render(control_block, 256U);
    Expect(FramesEqual(changed_block, control_block, 256U),
           "next-note control must leave the active voice bit-identical");
    next_note_changed.NoteOn(0U, 69U, 110U);
    next_note_control.NoteOn(0U, 69U, 110U);
    bool next_note_diverged = false;
    for(uint8_t block = 0U; block < 4U; ++block)
    {
        next_note_changed.Render(changed_block, 256U);
        next_note_control.Render(control_block, 256U);
        next_note_diverged
            = next_note_diverged
              || !FramesEqual(changed_block, control_block, 256U);
    }
    Expect(next_note_diverged,
           "next-note control must affect the following start");

    TestEngine brightness_only_changed;
    TestEngine brightness_only_control;
    brightness_only_changed.Init(48000.0f);
    brightness_only_control.Init(48000.0f);
    auto brightness_only_program = MakePhasineProgram();
    brightness_only_program.phasine.parameters.distortion = 64.0f / 127.0f;
    brightness_only_program.phasine.parameters.resonance  = 0.0f;
    Expect(brightness_only_changed.SetProgram(0U, brightness_only_program)
               && brightness_only_control.SetProgram(
                   0U, brightness_only_program)
               && brightness_only_changed.NoteOn(0U, 60U, 110U)
               && brightness_only_control.NoteOn(0U, 60U, 110U),
           "parameter-specific Phasine publication fixtures must start");
    brightness_only_changed.Render(changed_block, 256U);
    brightness_only_control.Render(control_block, 256U);
    auto future_resonance = brightness_only_program;
    future_resonance.phasine.parameters.resonance = 1.0f;
    Expect(brightness_only_changed.SetProgram(0U, future_resonance)
               && brightness_only_control.SetProgram(0U, future_resonance),
           "future Phasine resonance must remain valid Program state");
    Expect(brightness_only_changed.StageControlChange(0U, 16U, 64U),
           "Phasine brightness must request its existing publication");
    brightness_only_changed.PublishPartParameterTargets(0x01U);
    brightness_only_changed.Render(changed_block, 256U);
    brightness_only_control.Render(control_block, 256U);
    Expect(FramesEqual(changed_block, control_block, 256U),
           "CC 16 publication must not also publish a future CC 19 value");

    TestEngine switched_changed;
    TestEngine switched_control;
    switched_changed.Init(48000.0f);
    switched_control.Init(48000.0f);
    auto held_phasine = MakePhasineProgram();
    held_phasine.phasine.parameters.resonance = 0.75f;
    Expect(switched_changed.SetProgram(0U, held_phasine)
               && switched_control.SetProgram(0U, held_phasine),
           "selected-Structure resonance fixtures must accept Phasine");
    switched_changed.ControlChange(0U, 7U, 99U);
    switched_control.ControlChange(0U, 7U, 99U);
    Expect(switched_changed.NoteOn(0U, 60U, 110U)
               && switched_control.NoteOn(0U, 60U, 110U),
           "selected-Structure resonance fixtures must start matching voices");
    switched_changed.Render(changed_block, 256U);
    switched_control.Render(control_block, 256U);
    Expect(FramesEqual(changed_block, control_block, 256U),
           "selected-Structure resonance fixtures must enter identically");
    auto future_modaline = MakeModalineProgram();
    future_modaline.phasine = held_phasine.phasine;
    future_modaline.phasine.parameters.resonance = 0.0f;
    Expect(switched_changed.SetProgram(0U, future_modaline)
               && switched_control.SetProgram(0U, future_modaline),
           "Structure selection must remain future-note state");
    Expect(switched_changed.StageControlChange(0U, 7U, 99U),
           "common level must still publish after Structure selection");
    switched_changed.PublishPartParameterTargets(0x01U);
    switched_changed.Render(changed_block, 256U);
    switched_control.Render(control_block, 256U);
    Expect(FramesEqual(changed_block, control_block, 256U),
           "a non-Phasine Program publication must not reset a ringing "
           "Phasine voice from its inactive payload");

    for(uint8_t part = 0U; part < 4U; ++part)
    {
        engine.SetProgram(part, ProgramFor(kStructureCases[part].id));
        for(uint8_t controller = 0U; controller < 128U; ++controller)
        {
            engine.StageControlChange(part, controller, 0U);
            engine.StageControlChange(part, controller, 127U);
        }
        Expect(variasynth::IsValidProgram(engine.PartProgram(part)),
               "controller extremes must retain a finite Program");
    }
}

void TestLivePublicationIsTargetSpecific()
{
    // Level and pan are stored per Machine. A voice still ringing from a
    // previously selected Machine must follow the control that moved and
    // nothing else, so a later level change cannot drag it to the newly
    // selected Machine's pan.
    TestEngine changed;
    TestEngine control;
    changed.Init(48000.0f);
    control.Init(48000.0f);
    auto program = MakeModalineProgram(-0.6f);
    program.glassine.parameters.pan = 0.6f;
    Expect(changed.SetProgram(0U, program)
               && control.SetProgram(0U, program),
           "target-specific publication fixtures must accept the Program");
    // Both engines hold the same level, so the level restated below is not
    // itself a gesture.
    changed.ControlChange(0U, 7U, 99U);
    control.ControlChange(0U, 7U, 99U);
    Expect(changed.NoteOn(0U, 60U, 110U) && control.NoteOn(0U, 60U, 110U),
           "target-specific publication fixtures must start");
    variasynth::StereoFrame changed_block[256] = {};
    variasynth::StereoFrame control_block[256] = {};
    changed.Render(changed_block, 256U);
    control.Render(control_block, 256U);

    const uint8_t select_glassine = variasynth::RepresentativeMidiSelection(
        variasynth::StructureId::Glassine);
    Expect(!changed.StageControlChange(
               0U, variasynth::kStructureSelectController, select_glassine)
               && !control.StageControlChange(
                   0U, variasynth::kStructureSelectController, select_glassine)
               && changed.PartProgram(0U).structure_id
                      == variasynth::StructureId::Glassine,
           "Machine selection must remain next-note-only");
    Expect(changed.StageControlChange(0U, 7U, 99U),
           "common level must publish after a Machine selection");
    changed.PublishPartParameterTargets(0x01U);
    bool identical = true;
    for(uint8_t block = 0U; block < 20U; ++block)
    {
        changed.Render(changed_block, 256U);
        control.Render(control_block, 256U);
        identical
            = identical && FramesEqual(changed_block, control_block, 256U);
    }
    Expect(identical,
           "a level publication after a Machine selection must not move a "
           "ringing voice to the selected Machine's pan");

    // The control that did move still reaches the ringing voice.
    Expect(changed.StageControlChange(0U, 7U, 20U),
           "a changed common level must publish");
    changed.PublishPartParameterTargets(0x01U);
    bool diverged = false;
    for(uint8_t block = 0U; block < 20U; ++block)
    {
        changed.Render(changed_block, 256U);
        control.Render(control_block, 256U);
        diverged = diverged
                   || !FramesEqual(changed_block, control_block, 256U);
    }
    Expect(diverged,
           "a changed common level must still reach a voice ringing from "
           "the previously selected Machine");

    // A Part named in the mask with nothing staged is left untouched.
    TestEngine idle_changed;
    TestEngine idle_control;
    idle_changed.Init(48000.0f);
    idle_control.Init(48000.0f);
    Expect(idle_changed.SetProgram(0U, MakeStringlineProgram(-0.3f))
               && idle_control.SetProgram(0U, MakeStringlineProgram(-0.3f))
               && idle_changed.NoteOn(0U, 57U, 100U)
               && idle_control.NoteOn(0U, 57U, 100U),
           "idle publication fixtures must start");
    idle_changed.Render(changed_block, 256U);
    idle_control.Render(control_block, 256U);
    auto replaced = MakeStringlineProgram(0.9f);
    SetProgramLevel(replaced, 0.1f);
    Expect(idle_changed.SetProgram(0U, replaced)
               && idle_control.SetProgram(0U, replaced),
           "a future Program must remain valid");
    idle_changed.PublishPartParameterTargets(0x01U);
    idle_changed.Render(changed_block, 256U);
    idle_control.Render(control_block, 256U);
    Expect(FramesEqual(changed_block, control_block, 256U),
           "publishing a Part with no staged live target must leave its "
           "sounding voice bit-identical");
}

void TestPhasineRepublicationAboveAliasCeiling()
{
    // From about note 78 the struck brightness peak is clamped to the note's
    // alias ceiling. Republishing an unchanged control to such a note must
    // leave it bit-identical rather than read the clamp as a brighter gesture.
    const uint8_t notes[] = {60U, 78U, 84U, 96U, 108U};
    for(const uint8_t note : notes)
    {
        TestEngine republished;
        TestEngine control;
        republished.Init(48000.0f);
        control.Init(48000.0f);
        Expect(republished.SetProgram(0U, MakePhasineProgram())
                   && control.SetProgram(0U, MakePhasineProgram())
                   && republished.NoteOn(0U, note, 110U)
                   && control.NoteOn(0U, note, 110U),
               "alias-ceiling republication fixtures must start");
        variasynth::StereoFrame republished_block[256] = {};
        variasynth::StereoFrame control_block[256]     = {};
        republished.Render(republished_block, 256U);
        control.Render(control_block, 256U);

        // Neutral pressure depth and zero pressure both restate the values
        // the note was struck with.
        Expect(republished.StageControlChange(0U, 31U, 64U),
               "neutral pressure depth must still request publication");
        republished.PublishPartParameterTargets(0x01U);
        republished.ChannelPressure(0U, 0U);
        bool identical = true;
        for(uint8_t block = 0U; block < 40U; ++block)
        {
            republished.Render(republished_block, 256U);
            control.Render(control_block, 256U);
            identical = identical
                        && FramesEqual(
                            republished_block, control_block, 256U);
        }
        Expect(identical,
               "an unchanged control republished to a ceiling-clamped "
               "Phasine note must leave it bit-identical");
    }

    // The same rule holds for a start that is still pending behind a fading
    // donor, whose offset lives in the prepared snapshot rather than a voice.
    TestEngine pending_republished;
    TestEngine pending_control;
    pending_republished.Init(48000.0f);
    pending_control.Init(48000.0f);
    Expect(pending_republished.SetProgram(0U, MakePhasineProgram())
               && pending_control.SetProgram(0U, MakePhasineProgram())
               && pending_republished.SetProgram(1U, MakeGlassineProgram())
               && pending_control.SetProgram(1U, MakeGlassineProgram()),
           "pending alias-ceiling fixtures must accept their Programs");
    for(uint8_t voice = 0U; voice < 8U; ++voice)
    {
        Expect(pending_republished.NoteOn(
                   1U, static_cast<uint8_t>(48U + voice), 100U)
                   && pending_control.NoteOn(
                       1U, static_cast<uint8_t>(48U + voice), 100U),
               "pending alias-ceiling fixtures must fill the pool");
    }
    variasynth::StereoFrame pending_block[256] = {};
    variasynth::StereoFrame control_block[256] = {};
    pending_republished.Render(pending_block, 256U);
    pending_control.Render(control_block, 256U);
    Expect(pending_republished.NoteOn(0U, 96U, 110U)
               && pending_control.NoteOn(0U, 96U, 110U),
           "a ceiling-clamped Phasine note must accept a cross-Part steal");
    bool has_pending = false;
    for(std::size_t index = 0U;
        index < variasynth::Engine::kVoiceCount;
        ++index)
    {
        const auto voice = pending_republished.Voice(index);
        has_pending      = has_pending
                      || (voice.transitioning
                          && voice.structure
                                 == variasynth::StructureId::Phasine
                          && voice.rendering_structure
                                 == variasynth::StructureId::Glassine);
    }
    Expect(has_pending,
           "the stolen slot must hold a pending Phasine start behind its "
           "fading Glassine donor");
    Expect(pending_republished.StageControlChange(0U, 31U, 64U),
           "neutral pressure depth must publish to a pending start");
    pending_republished.PublishPartParameterTargets(0x01U);
    bool pending_identical = true;
    for(uint8_t block = 0U; block < 40U; ++block)
    {
        pending_republished.Render(pending_block, 256U);
        pending_control.Render(control_block, 256U);
        pending_identical
            = pending_identical
              && FramesEqual(pending_block, control_block, 256U);
    }
    Expect(pending_identical,
           "an unchanged control republished to a pending ceiling-clamped "
           "Phasine start must leave it bit-identical");
}

void TestLiveOutputFilterAcrossCatalog()
{
    for(const auto& structure : kStructureCases)
    {
        TestEngine changed;
        TestEngine control;
        changed.Init(48000.0f);
        control.Init(48000.0f);
        const auto program = ProgramFor(structure.id);
        Expect(changed.SetProgram(0U, program)
                   && control.SetProgram(0U, program)
                   && changed.NoteOn(0U, 60U, 118U)
                   && control.NoteOn(0U, 60U, 118U),
               "live-filter catalog fixture must start matching voices");

        variasynth::StereoFrame changed_block[512] = {};
        variasynth::StereoFrame control_block[512] = {};
        changed.Render(changed_block, 256U);
        control.Render(control_block, 256U);
        Expect(FramesEqual(changed_block, control_block, 256U),
               "default output-filter bypass must preserve every Machine");

        const uint32_t changed_steps_before
            = changed.Diagnostics().output_step_over_threshold_count;
        const uint32_t control_steps_before
            = control.Diagnostics().output_step_over_threshold_count;

        Expect(changed.StageControlChange(0U, 25U, 127U)
                   && changed.StageControlChange(0U, 24U, 72U),
               "common cutoff and resonance must request live publication");
        changed.PublishPartParameterTargets(0x01U);
        changed.Render(changed_block, 512U);
        control.Render(control_block, 512U);
        Expect(FramesFinite(changed_block, 512U),
               "live output-filter motion must remain finite across the catalog");
        Expect(!FramesEqual(changed_block, control_block, 512U),
               "live output filter must alter every sounding Machine");
        Expect(changed.Diagnostics().active_voices == 1U
                   && changed.Voice(0U).structure == structure.id,
               "output filtering must not alter physical voice identity or lifecycle");
        const uint32_t changed_step_delta
            = changed.Diagnostics().output_step_over_threshold_count
              - changed_steps_before;
        const uint32_t control_step_delta
            = control.Diagnostics().output_step_over_threshold_count
              - control_steps_before;
        Expect(changed_step_delta <= control_step_delta,
               "live filter motion must not add a step-fault crossing");
    }
}

void TestFilterKeyTrackingAcrossCatalog()
{
    for(const auto& structure : kStructureCases)
    {
        auto neutral_program = ProgramFor(structure.id);
        neutral_program.output_filter.cutoff_hz = 800.0f;
        neutral_program.output_filter.resonance = 0.35f;
        neutral_program.output_filter.bypass    = false;
        auto tracked_program = neutral_program;
        tracked_program.output_filter.key_tracking_q15
            = variasynth::dsp::kMaximumOutputFilterTrackingQ15;

        TestEngine reference_tracked;
        TestEngine reference_neutral;
        reference_tracked.Init(48000.0f);
        reference_neutral.Init(48000.0f);
        Expect(reference_tracked.SetProgram(0U, tracked_program)
                   && reference_neutral.SetProgram(0U, neutral_program)
                   && reference_tracked.NoteOn(0U, 60U, 118U)
                   && reference_neutral.NoteOn(0U, 60U, 118U),
               "C4 key-tracking fixtures must start across the catalog");
        variasynth::StereoFrame tracked_block[512] = {};
        variasynth::StereoFrame neutral_block[512] = {};
        reference_tracked.Render(tracked_block, 512U);
        reference_neutral.Render(neutral_block, 512U);
        Expect(FramesEqual(tracked_block, neutral_block, 512U),
               "C4 must retain exact neutral filter output for every Machine");

        TestEngine changed;
        TestEngine control;
        changed.Init(48000.0f);
        control.Init(48000.0f);
        Expect(changed.SetProgram(0U, neutral_program)
                   && control.SetProgram(0U, neutral_program)
                   && changed.NoteOn(0U, 72U, 118U)
                   && control.NoteOn(0U, 72U, 118U),
               "next-strike tracking fixtures must start matching voices");
        changed.Render(tracked_block, 256U);
        control.Render(neutral_block, 256U);
        Expect(FramesEqual(tracked_block, neutral_block, 256U)
                   && !changed.StageControlChange(0U, 14U, 127U),
               "CC 14 must stage without live publication");
        changed.PublishPartParameterTargets(0x00U);
        changed.Render(tracked_block, 512U);
        control.Render(neutral_block, 512U);
        Expect(FramesEqual(tracked_block, neutral_block, 512U),
               "CC 14 must leave an active voice bit-identical");

        Expect(changed.NoteOn(0U, 84U, 127U)
                   && control.NoteOn(0U, 84U, 127U),
               "post-tracking-control strikes must start");
        bool diverged = false;
        for(uint8_t block = 0U; block < 4U; ++block)
        {
            changed.Render(tracked_block, 512U);
            control.Render(neutral_block, 512U);
            diverged = diverged
                       || !FramesEqual(
                           tracked_block, neutral_block, 512U);
        }
        Expect(diverged,
               "CC 14 must affect the following strike for every Machine");
        Expect(FramesFinite(tracked_block, 512U)
                   && changed.Diagnostics().active_voices >= 1U,
               "tracked catalog voices must remain finite and active");
    }
}

void TestFilterKeyTrackingPendingOwnership()
{
    TestEngine changed;
    TestEngine control;
    changed.Init(48000.0f);
    control.Init(48000.0f);
    Expect(changed.SetProgram(0U, MakeModalineProgram())
               && control.SetProgram(0U, MakeModalineProgram()),
           "pending tracking fixtures must accept donor Programs");
    for(uint8_t note = 40U; note < 48U; ++note)
        Expect(changed.NoteOn(0U, note, 112U)
                   && control.NoteOn(0U, note, 112U),
               "pending tracking fixtures must fill all eight slots");

    auto recipient = MakeGlassineProgram();
    recipient.output_filter.cutoff_hz       = 700.0f;
    recipient.output_filter.resonance       = 0.45f;
    recipient.output_filter.bypass          = false;
    recipient.output_filter.key_tracking_q15
        = variasynth::dsp::kMaximumOutputFilterTrackingQ15;
    Expect(changed.SetProgram(1U, recipient)
               && control.SetProgram(1U, recipient)
               && changed.NoteOn(1U, 72U, 121U)
               && control.NoteOn(1U, 72U, 121U),
           "tracked pending recipients must enter cross-Part replacement");
    Expect(!changed.StageControlChange(1U, 14U, 64U),
           "CC 14 must remain next-strike while a recipient is pending");

    variasynth::StereoFrame changed_block[96] = {};
    variasynth::StereoFrame control_block[96] = {};
    bool pending_exact = true;
    for(uint8_t block = 0U; block < 8U; ++block)
    {
        changed.Render(changed_block, 96U);
        control.Render(control_block, 96U);
        pending_exact = pending_exact
                        && FramesEqual(
                            changed_block, control_block, 96U);
    }
    Expect(pending_exact,
           "CC 14 must not alter a donor fade or already prepared recipient");

    Expect(changed.NoteOn(1U, 84U, 127U)
               && control.NoteOn(1U, 84U, 127U),
           "post-pending tracking strikes must start");
    bool fresh_diverged = false;
    for(uint8_t block = 0U; block < 8U; ++block)
    {
        changed.Render(changed_block, 96U);
        control.Render(control_block, 96U);
        fresh_diverged = fresh_diverged
                         || !FramesEqual(
                             changed_block, control_block, 96U);
    }
    Expect(fresh_diverged,
           "tracking staged after pending preparation must affect only a later strike");
}

void TestFilterResponseAcrossCatalog()
{
    for(const auto& structure : kStructureCases)
    {
        auto low_program = ProgramFor(structure.id);
        low_program.output_filter.cutoff_hz = 900.0f;
        low_program.output_filter.resonance = 0.35f;
        low_program.output_filter.bypass    = false;
        low_program.output_filter.response_q7
            = variasynth::dsp::kLowpassOutputFilterResponseQ7;

        TestEngine changed;
        TestEngine control;
        changed.Init(48000.0f);
        control.Init(48000.0f);
        Expect(changed.SetProgram(0U, low_program)
                   && control.SetProgram(0U, low_program)
                   && changed.NoteOn(0U, 72U, 118U)
                   && control.NoteOn(0U, 72U, 118U),
               "response next-strike fixtures must start matching voices");
        variasynth::StereoFrame changed_block[512] = {};
        variasynth::StereoFrame control_block[512] = {};
        changed.Render(changed_block, 256U);
        control.Render(control_block, 256U);
        Expect(changed.Voice(0U).selected_output_filter_response_q7
                       == variasynth::dsp::kLowpassOutputFilterResponseQ7
                   && changed.Voice(0U).rendering_output_filter_response_q7
                          == variasynth::dsp::kLowpassOutputFilterResponseQ7
                   && FramesEqual(changed_block, control_block, 256U)
                   && !changed.StageControlChange(0U, 15U, 127U),
               "CC 15 must stage without live publication");
        changed.PublishPartParameterTargets(0x00U);
        changed.Render(changed_block, 512U);
        control.Render(control_block, 512U);
        Expect(FramesEqual(changed_block, control_block, 512U),
               "CC 15 must leave an active voice bit-identical");

        Expect(changed.NoteOn(0U, 84U, 127U)
                   && control.NoteOn(0U, 84U, 127U),
               "post-response-control strikes must start");
        bool diverged = false;
        for(uint8_t block = 0U; block < 4U; ++block)
        {
            changed.Render(changed_block, 512U);
            control.Render(control_block, 512U);
            diverged = diverged
                       || !FramesEqual(
                           changed_block, control_block, 512U);
        }
        Expect(diverged,
               "CC 15 must affect the following strike for every Machine");
        Expect(FramesFinite(changed_block, 512U)
                   && changed.Diagnostics().active_voices >= 1U,
               "catalog response voices must remain finite and active");

        auto high_program = low_program;
        high_program.output_filter.response_q7
            = variasynth::dsp::kHighpassOutputFilterResponseQ7;
        TestEngine retained;
        TestEngine retained_control;
        retained.Init(48000.0f);
        retained_control.Init(48000.0f);
        Expect(retained.SetProgram(0U, high_program)
                   && retained_control.SetProgram(0U, high_program)
                   && retained.NoteOn(0U, 60U, 121U)
                   && retained_control.NoteOn(0U, 60U, 121U),
               "live-base response-retention fixtures must start");
        retained.Render(changed_block, 128U);
        retained_control.Render(control_block, 128U);
        Expect(FramesEqual(changed_block, control_block, 128U)
                   && !retained.StageControlChange(0U, 15U, 0U),
               "future low response must not alter a sounding high response");
        const bool retained_cutoff
            = retained.StageControlChange(0U, 24U, 80U);
        const bool control_cutoff
            = retained_control.StageControlChange(0U, 24U, 80U);
        Expect(retained_cutoff && control_cutoff,
               "live cutoff must remain publishable after response capture");
        retained.PublishPartParameterTargets(0x01U);
        retained_control.PublishPartParameterTargets(0x01U);
        retained.Render(changed_block, 512U);
        retained_control.Render(control_block, 512U);
        Expect(FramesEqual(changed_block, control_block, 512U),
               "live cutoff publication must preserve the captured response");

        const bool retained_bypass
            = retained.StageControlChange(0U, 24U, 127U);
        const bool control_bypass
            = retained_control.StageControlChange(0U, 24U, 127U);
        retained.PublishPartParameterTargets(
            retained_bypass ? 0x01U : 0x00U);
        retained_control.PublishPartParameterTargets(
            control_bypass ? 0x01U : 0x00U);
        retained.Render(changed_block, 512U);
        retained_control.Render(control_block, 512U);
        const bool retained_engage
            = retained.StageControlChange(0U, 24U, 70U);
        const bool control_engage
            = retained_control.StageControlChange(0U, 24U, 70U);
        retained.PublishPartParameterTargets(
            retained_engage ? 0x01U : 0x00U);
        retained_control.PublishPartParameterTargets(
            control_engage ? 0x01U : 0x00U);
        retained.Render(changed_block, 512U);
        retained_control.Render(control_block, 512U);
        Expect(FramesEqual(changed_block, control_block, 512U),
               "bypass and re-engagement must retain the captured response");
    }
}

void TestFilterResponsePendingOwnership()
{
    TestEngine changed;
    TestEngine control;
    changed.Init(48000.0f);
    control.Init(48000.0f);
    Expect(changed.SetProgram(0U, MakeModalineProgram())
               && control.SetProgram(0U, MakeModalineProgram()),
           "pending response fixtures must accept donor Programs");
    for(uint8_t note = 40U; note < 48U; ++note)
        Expect(changed.NoteOn(0U, note, 112U)
                   && control.NoteOn(0U, note, 112U),
               "pending response fixtures must fill all eight slots");

    auto recipient = MakeGlassineProgram();
    recipient.output_filter.cutoff_hz = 700.0f;
    recipient.output_filter.resonance = 0.45f;
    recipient.output_filter.bypass    = false;
    recipient.output_filter.response_q7
        = variasynth::dsp::kHighpassOutputFilterResponseQ7;
    Expect(changed.SetProgram(1U, recipient)
               && control.SetProgram(1U, recipient)
               && changed.NoteOn(1U, 72U, 121U)
               && control.NoteOn(1U, 72U, 121U),
           "high-pass pending recipients must enter cross-Part replacement");
    const auto pending = changed.Voice(0U);
    Expect(pending.selected_output_filter_response_q7
                   == variasynth::dsp::kHighpassOutputFilterResponseQ7
               && pending.rendering_output_filter_response_q7
                      == variasynth::dsp::kLowpassOutputFilterResponseQ7,
           "pending response snapshots must distinguish recipient from donor state");
    Expect(!changed.StageControlChange(1U, 15U, 0U),
           "CC 15 must remain next-strike while a recipient is pending");

    variasynth::StereoFrame changed_block[96] = {};
    variasynth::StereoFrame control_block[96] = {};
    bool pending_exact = true;
    for(uint8_t block = 0U; block < 8U; ++block)
    {
        changed.Render(changed_block, 96U);
        control.Render(control_block, 96U);
        pending_exact = pending_exact
                        && FramesEqual(
                            changed_block, control_block, 96U);
    }
    Expect(pending_exact,
           "CC 15 must not alter a donor fade or prepared recipient");

    Expect(changed.NoteOn(1U, 84U, 127U)
               && control.NoteOn(1U, 84U, 127U),
           "post-pending response strikes must start");
    bool fresh_diverged = false;
    for(uint8_t block = 0U; block < 8U; ++block)
    {
        changed.Render(changed_block, 96U);
        control.Render(control_block, 96U);
        fresh_diverged = fresh_diverged
                         || !FramesEqual(
                             changed_block, control_block, 96U);
    }
    Expect(fresh_diverged,
           "response staged after pending preparation must affect only a later strike");
}

void TestFilterContourIsNextStrikeAcrossCatalog()
{
    for(const auto& structure : kStructureCases)
    {
        TestEngine changed;
        TestEngine control;
        changed.Init(48000.0f);
        control.Init(48000.0f);
        auto program = ProgramFor(structure.id);
        program.output_filter.cutoff_hz = 1200.0f;
        program.output_filter.resonance = 0.35f;
        program.output_filter.bypass    = false;
        Expect(changed.SetProgram(0U, program)
                   && control.SetProgram(0U, program)
                   && changed.NoteOn(0U, 52U, 118U)
                   && control.NoteOn(0U, 52U, 118U),
               "contour ownership fixture must start matching voices");

        variasynth::StereoFrame changed_block[512] = {};
        variasynth::StereoFrame control_block[512] = {};
        changed.Render(changed_block, 256U);
        control.Render(control_block, 256U);
        Expect(FramesEqual(changed_block, control_block, 256U),
               "contour ownership entry voices must be bit-identical");

        Expect(!changed.StageControlChange(0U, 26U, 127U)
                   && !changed.StageControlChange(0U, 27U, 96U),
               "contour controls must remain next-strike only");
        changed.PublishPartParameterTargets(0x00U);
        changed.Render(changed_block, 512U);
        control.Render(control_block, 512U);
        Expect(FramesEqual(changed_block, control_block, 512U),
               "contour controls must not mutate a sounding voice");

        Expect(changed.NoteOn(0U, 64U, 127U)
                   && control.NoteOn(0U, 64U, 127U),
               "post-contour-control strikes must start");
        bool diverged = false;
        for(uint8_t block = 0U; block < 4U; ++block)
        {
            changed.Render(changed_block, 512U);
            control.Render(control_block, 512U);
            diverged = diverged
                       || !FramesEqual(changed_block,
                                       control_block,
                                       512U);
        }
        Expect(diverged,
               "contour controls must affect the following strike for every Machine");
        Expect(FramesFinite(changed_block, 512U)
                   && changed.Diagnostics().active_voices >= 1U,
               "active contour must remain finite without changing voice identity");
    }
}

void TestFilterContourDoesNotOwnLifecycle()
{
    for(std::size_t index = 0U;
        index < sizeof(kStructureCases) / sizeof(kStructureCases[0]);
        ++index)
    {
        const auto& structure = kStructureCases[index];
        TestEngine contoured;
        TestEngine neutral;
        contoured.Init(48000.0f);
        neutral.Init(48000.0f);
        auto contoured_program = ProgramFor(structure.id);
        contoured_program.output_filter.cutoff_hz
            = (index & 1U) == 0U ? 500.0f : 4000.0f;
        contoured_program.output_filter.resonance = 0.5f;
        contoured_program.output_filter.contour_octaves
            = (index & 1U) == 0U ? 3.0f : -3.0f;
        contoured_program.output_filter.contour_seconds = 4.0f;
        contoured_program.output_filter.bypass          = false;
        auto neutral_program = contoured_program;
        neutral_program.output_filter.contour_octaves = 0.0f;
        Expect(contoured.SetProgram(0U, contoured_program)
                   && neutral.SetProgram(0U, neutral_program)
                   && contoured.NoteOn(0U, 60U, 127U)
                   && neutral.NoteOn(0U, 60U, 127U),
               "contour lifecycle controls must start matching concrete voices");

        variasynth::StereoFrame contoured_block[48] = {};
        variasynth::StereoFrame neutral_block[48] = {};
        contoured.Render(contoured_block, 48U);
        neutral.Render(neutral_block, 48U);
        contoured.NoteOff(0U, 60U);
        neutral.NoteOff(0U, 60U);

        bool lifecycle_matched = true;
        bool returned_to_zero  = false;
        for(uint32_t block = 0U; block < 12000U; ++block)
        {
            contoured.Render(contoured_block, 48U);
            neutral.Render(neutral_block, 48U);
            lifecycle_matched
                = lifecycle_matched
                  && contoured.Diagnostics().active_voices
                         == neutral.Diagnostics().active_voices;
            if(contoured.Diagnostics().active_voices == 0U)
            {
                returned_to_zero = true;
                break;
            }
        }
        Expect(lifecycle_matched && returned_to_zero,
               "filter contour must not gate, release, extend, or terminate "
               "a concrete Machine");

        TestEngine panic;
        panic.Init(48000.0f);
        Expect(panic.SetProgram(0U, contoured_program)
                   && panic.NoteOn(0U, 60U, 127U)
                   && panic.NoteOn(0U, 67U, 127U),
               "contoured panic fixture must start");
        panic.AllNotesOff(0U);
        for(uint32_t block = 0U;
            block < 4000U
            && panic.Diagnostics().active_voices != 0U;
            ++block)
            panic.Render(contoured_block, 48U);
        Expect(panic.Diagnostics().active_voices == 0U,
               "Part panic must remain authoritative over contoured voices");
    }
}

void TestFilterContourPartIsolation()
{
    TestEngine changed;
    TestEngine control;
    changed.Init(48000.0f);
    control.Init(48000.0f);
    auto program = MakeGlassineProgram();
    program.output_filter.cutoff_hz = 700.0f;
    program.output_filter.resonance = 0.4f;
    program.output_filter.bypass    = false;
    Expect(changed.SetProgram(0U, program)
               && changed.SetProgram(1U, program)
               && control.SetProgram(0U, program)
               && control.SetProgram(1U, program),
           "contour Part-isolation fixture must accept matching Programs");
    Expect(!changed.StageControlChange(1U, 26U, 127U)
               && !changed.StageControlChange(1U, 27U, 100U),
           "Part-local contour controls must remain next-strike state");

    Expect(changed.NoteOn(0U, 52U, 127U)
               && control.NoteOn(0U, 52U, 127U),
           "unmodified Part contour fixture must start");
    variasynth::StereoFrame changed_block[512] = {};
    variasynth::StereoFrame control_block[512] = {};
    changed.Render(changed_block, 512U);
    control.Render(control_block, 512U);
    Expect(FramesEqual(changed_block, control_block, 512U),
           "another Part's contour controls must not affect this Part's strike");

    Expect(changed.NoteOn(1U, 64U, 127U)
               && control.NoteOn(1U, 64U, 127U),
           "modified Part contour fixture must start");
    changed.Render(changed_block, 512U);
    control.Render(control_block, 512U);
    Expect(!FramesEqual(changed_block, control_block, 512U),
           "contour controls must affect only the selected Part's next strike");
}

void TestLiveLevelAcrossCatalog()
{
    for(const auto& structure : kStructureCases)
    {
        TestEngine engine;
        engine.Init(48000.0f);
        auto program = ProgramFor(structure.id);
        SetProgramLevel(program, 0.0f);
        Expect(engine.SetProgram(0U, program),
               "zero-level catalog fixture must accept its Program");
        Expect(engine.NoteOn(0U, 60U, 118U),
               "zero-level catalog fixture must start");

        variasynth::StereoFrame block[512] = {};
        engine.Render(block, 64U);
        Expect(FramesSilent(block, 64U),
               "CC 7 level zero must silence every catalog Structure");
        Expect(engine.Diagnostics().active_voices == 1U,
               "level zero must not terminate the physical voice");

        Expect(engine.StageControlChange(0U, 7U, 127U),
               "CC 7 must request live publication for every Structure");
        engine.PublishPartParameterTargets(0x01U);
        engine.Render(block, 512U);
        Expect(FramesFinite(block, 512U),
               "catalog live-level trajectory must remain finite");
        Expect(FramesAudible(block, 512U),
               "CC 7 must recover every still-active catalog Structure");
    }
}

void TestLivePanAcrossCatalog()
{
    for(const auto& structure : kStructureCases)
    {
        TestEngine changed;
        TestEngine control;
        changed.Init(48000.0f);
        control.Init(48000.0f);
        const auto program = ProgramFor(structure.id, -1.0f);
        Expect(changed.SetProgram(0U, program)
                   && control.SetProgram(0U, program)
                   && changed.NoteOn(0U, 60U, 118U)
                   && control.NoteOn(0U, 60U, 118U),
               "catalog live-pan fixture must start matching voices");

        variasynth::StereoFrame changed_block[512] = {};
        variasynth::StereoFrame control_block[512] = {};
        changed.Render(changed_block, 128U);
        control.Render(control_block, 128U);
        Expect(FramesEqual(changed_block, control_block, 128U),
               "hard-left catalog voices must begin bit-identically");

        const uint32_t changed_steps_before
            = changed.Diagnostics().output_step_over_threshold_count;
        const uint32_t control_steps_before
            = control.Diagnostics().output_step_over_threshold_count;
        Expect(changed.StageControlChange(0U, 10U, 127U),
               "CC 10 must request live publication for every Machine");
        changed.PublishPartParameterTargets(0x01U);
        changed.Render(changed_block, 512U);
        control.Render(control_block, 512U);
        Expect(FramesFinite(changed_block, 512U)
                   && !FramesEqual(changed_block, control_block, 512U),
               "live pan must move every sounding Machine finitely");
        Expect(ChannelAbsoluteSum(changed_block + 384U, 128U, false)
                       > ChannelAbsoluteSum(
                           changed_block + 384U, 128U, true)
                   && changed.Diagnostics().active_voices
                          == control.Diagnostics().active_voices
                   && changed.Voice(0U).structure == structure.id,
               "completed hard-right pan must move energy without changing lifecycle");
        const uint32_t changed_step_delta
            = changed.Diagnostics().output_step_over_threshold_count
              - changed_steps_before;
        const uint32_t control_step_delta
            = control.Diagnostics().output_step_over_threshold_count
              - control_steps_before;
        Expect(changed_step_delta <= control_step_delta,
               "live pan must not add a step-fault crossing");

        TestEngine isolated;
        TestEngine isolated_control;
        isolated.Init(48000.0f);
        isolated_control.Init(48000.0f);
        Expect(isolated.SetProgram(0U, program)
                   && isolated_control.SetProgram(0U, program)
                   && isolated.NoteOn(0U, 60U, 118U)
                   && isolated_control.NoteOn(0U, 60U, 118U),
               "pan Part-isolation fixture must start");
        isolated.Render(changed_block, 64U);
        isolated_control.Render(control_block, 64U);
        Expect(isolated.StageControlChange(1U, 10U, 127U),
               "idle Part pan must still update its raw live target");
        isolated.PublishPartParameterTargets(0x02U);
        isolated.Render(changed_block, 256U);
        isolated_control.Render(control_block, 256U);
        Expect(FramesEqual(changed_block, control_block, 256U),
               "another Part's pan must leave the sounding Part bit-identical");
    }
}

void TestImmediateAndStagedControlComposition()
{
    TestEngine immediate;
    TestEngine staged;
    immediate.Init(48000.0f);
    staged.Init(48000.0f);
    Expect(immediate.SetProgram(0U, MakePhasineProgram())
               && staged.SetProgram(0U, MakePhasineProgram()),
           "control-composition fixture must accept matching Programs");
    Expect(immediate.NoteOn(0U, 60U, 110U)
               && staged.NoteOn(0U, 60U, 110U),
           "control-composition fixture must start matching voices");

    variasynth::StereoFrame immediate_block[256] = {};
    variasynth::StereoFrame staged_block[256] = {};
    immediate.Render(immediate_block, 256U);
    staged.Render(staged_block, 256U);
    Expect(FramesEqual(immediate_block, staged_block, 256U),
           "control-composition entry render must be bit-exact");

    immediate.ControlChange(0U, 16U, 12U);
    const bool live_publish = staged.StageControlChange(0U, 16U, 12U);
    Expect(live_publish,
           "staged Phasine CC 16 must request one-Part publication");
    staged.PublishPartParameterTargets(live_publish ? 0x01U : 0x00U);
    Expect(ProgramsEqual(immediate.PartProgram(0U), staged.PartProgram(0U)),
           "immediate and staged live controls must leave identical Programs");
    immediate.Render(immediate_block, 256U);
    staged.Render(staged_block, 256U);
    Expect(FramesEqual(immediate_block, staged_block, 256U),
           "immediate and staged live publication must render bit-exactly");

    immediate.ControlChange(0U, 31U, 80U);
    immediate.ChannelPressure(0U, 91U);
    const bool pressure_depth_publish
        = staged.StageControlChange(0U, 31U, 80U);
    staged.ChannelPressure(0U, 91U);
    Expect(pressure_depth_publish,
           "staged Phasine CC 31 must request one-Part publication");
    staged.PublishPartParameterTargets(
        pressure_depth_publish ? 0x01U : 0x00U);
    Expect(ProgramsEqual(immediate.PartProgram(0U), staged.PartProgram(0U)),
           "immediate and staged pressure depth must leave identical Programs");
    immediate.Render(immediate_block, 256U);
    staged.Render(staged_block, 256U);
    Expect(FramesEqual(immediate_block, staged_block, 256U),
           "CC 16, CC 31, and pressure must compose identically across backends");

    immediate.ControlChange(0U, 7U, 31U);
    const bool level_publish = staged.StageControlChange(0U, 7U, 31U);
    Expect(level_publish,
           "staged common CC 7 must request one-Part publication");
    staged.PublishPartParameterTargets(level_publish ? 0x01U : 0x00U);
    Expect(ProgramsEqual(immediate.PartProgram(0U), staged.PartProgram(0U)),
           "immediate and staged level controls must leave identical Programs");
    immediate.Render(immediate_block, 256U);
    staged.Render(staged_block, 256U);
    Expect(FramesEqual(immediate_block, staged_block, 256U),
           "immediate and staged level smoothing must render bit-exactly");

    immediate.ControlChange(0U, 10U, 111U);
    const bool pan_publish = staged.StageControlChange(0U, 10U, 111U);
    Expect(pan_publish,
           "staged common CC 10 must request one-Part publication");
    staged.PublishPartParameterTargets(pan_publish ? 0x01U : 0x00U);
    Expect(ProgramsEqual(immediate.PartProgram(0U), staged.PartProgram(0U)),
           "immediate and staged pan controls must leave identical Programs");
    immediate.Render(immediate_block, 256U);
    staged.Render(staged_block, 256U);
    Expect(FramesEqual(immediate_block, staged_block, 256U),
           "immediate and staged pan motion must render bit-exactly");

    immediate.ControlChange(0U, 14U, 100U);
    const bool tracking_publish
        = staged.StageControlChange(0U, 14U, 100U);
    Expect(!tracking_publish,
           "staged common filter tracking must not request live publication");
    staged.PublishPartParameterTargets(0x00U);
    Expect(ProgramsEqual(immediate.PartProgram(0U), staged.PartProgram(0U)),
           "immediate and staged key tracking must leave identical Programs");
    immediate.Render(immediate_block, 256U);
    staged.Render(staged_block, 256U);
    Expect(FramesEqual(immediate_block, staged_block, 256U),
           "next-strike key tracking must preserve the sounding voice");

    immediate.ControlChange(0U, 15U, 96U);
    const bool response_publish
        = staged.StageControlChange(0U, 15U, 96U);
    Expect(!response_publish,
           "staged common filter response must not request live publication");
    staged.PublishPartParameterTargets(0x00U);
    Expect(ProgramsEqual(immediate.PartProgram(0U), staged.PartProgram(0U)),
           "immediate and staged response must leave identical Programs");
    immediate.Render(immediate_block, 256U);
    staged.Render(staged_block, 256U);
    Expect(FramesEqual(immediate_block, staged_block, 256U),
           "next-strike response must preserve the sounding voice");

    immediate.ControlChange(0U, 25U, 103U);
    const bool resonance_publish
        = staged.StageControlChange(0U, 25U, 103U);
    Expect(resonance_publish,
           "staged common filter resonance must request publication");
    staged.PublishPartParameterTargets(resonance_publish ? 0x01U : 0x00U);
    Expect(ProgramsEqual(immediate.PartProgram(0U), staged.PartProgram(0U)),
           "immediate and staged filter resonance must leave identical Programs");
    immediate.Render(immediate_block, 256U);
    staged.Render(staged_block, 256U);
    Expect(FramesEqual(immediate_block, staged_block, 256U),
           "immediate and staged filter resonance must render bit-exactly");

    immediate.ControlChange(0U, 24U, 64U);
    const bool cutoff_publish = staged.StageControlChange(0U, 24U, 64U);
    Expect(cutoff_publish,
           "staged common filter cutoff must request publication");
    staged.PublishPartParameterTargets(cutoff_publish ? 0x01U : 0x00U);
    Expect(ProgramsEqual(immediate.PartProgram(0U), staged.PartProgram(0U)),
           "immediate and staged filter cutoff must leave identical Programs");
    immediate.Render(immediate_block, 256U);
    staged.Render(staged_block, 256U);
    Expect(FramesEqual(immediate_block, staged_block, 256U),
           "immediate and staged filter motion must render bit-exactly");

    immediate.ControlChange(0U, 26U, 127U);
    const bool contour_publish
        = staged.StageControlChange(0U, 26U, 127U);
    Expect(!contour_publish,
           "staged filter contour must not request live publication");
    staged.PublishPartParameterTargets(0x00U);
    immediate.ControlChange(0U, 27U, 91U);
    const bool contour_time_publish
        = staged.StageControlChange(0U, 27U, 91U);
    Expect(!contour_time_publish,
           "staged contour time must not request live publication");
    staged.PublishPartParameterTargets(0x00U);
    Expect(ProgramsEqual(immediate.PartProgram(0U), staged.PartProgram(0U)),
           "immediate and staged contour controls must leave identical Programs");
    immediate.Render(immediate_block, 256U);
    staged.Render(staged_block, 256U);
    Expect(FramesEqual(immediate_block, staged_block, 256U),
           "next-strike contour staging must preserve the sounding voice");

    immediate.ControlChange(0U, 19U, 120U);
    const bool next_note_publish = staged.StageControlChange(0U, 19U, 120U);
    Expect(!next_note_publish,
           "next-note-only control must not request live publication");
    staged.PublishPartParameterTargets(0x00U);
    Expect(ProgramsEqual(immediate.PartProgram(0U), staged.PartProgram(0U)),
           "immediate and staged next-note controls must match");
    immediate.Render(immediate_block, 256U);
    staged.Render(staged_block, 256U);
    Expect(FramesEqual(immediate_block, staged_block, 256U),
           "next-note-only composition must preserve the sounding voice");

    const uint8_t stringline_value = variasynth::RepresentativeMidiSelection(
        variasynth::StructureId::Stringline);
    immediate.ControlChange(
        0U, variasynth::kStructureSelectController, stringline_value);
    const bool selection_publish = staged.StageControlChange(
        0U, variasynth::kStructureSelectController, stringline_value);
    Expect(!selection_publish,
           "Structure selection must not request live publication");
    staged.PublishPartParameterTargets(0x00U);
    Expect(ProgramsEqual(immediate.PartProgram(0U), staged.PartProgram(0U))
               && immediate.PartProgram(0U).structure_id
                      == variasynth::StructureId::Stringline,
           "immediate and staged Structure selection must match");
    Expect(immediate.NoteOn(0U, 36U, 108U)
               && staged.NoteOn(0U, 36U, 108U),
           "matching post-selection Stringline starts must succeed");
    immediate.Render(immediate_block, 256U);
    staged.Render(staged_block, 256U);
    Expect(FramesEqual(immediate_block, staged_block, 256U),
           "future-note selection must render identically across backends");

    immediate.ControlChange(0U, 123U, 0U);
    staged.AllNotesOff(0U);
    for(std::size_t index = 0U;
        index < variasynth::Engine::kVoiceCount;
        ++index)
    {
        Expect(VoiceSnapshotsEqual(immediate.Voice(index), staged.Voice(index)),
               "direct CC 123 and staged panic must leave identical voices");
    }
    immediate.Render(immediate_block, 256U);
    staged.Render(staged_block, 256U);
    Expect(FramesEqual(immediate_block, staged_block, 256U),
           "direct CC 123 and staged panic must render bit-exactly");
}

void TestGlobalStereoMotionControlAndLifecycle()
{
    TestEngine staged;
    TestEngine immediate;
    staged.Init(48000.0f);
    immediate.Init(48000.0f);

    variasynth::Program original_programs[4];
    for(uint8_t part = 0U; part < 4U; ++part)
        original_programs[part] = staged.PartProgram(part);

    struct Control
    {
        uint8_t part;
        uint8_t controller;
        uint8_t value;
    };
    const Control controls[] = {
        {0U, 28U, 11U}, {1U, 28U, 43U}, {2U, 28U, 79U},
        {3U, 28U, 127U}, {0U, 29U, 7U}, {1U, 29U, 35U},
        {2U, 29U, 72U}, {3U, 29U, 96U}, {0U, 30U, 9U},
        {1U, 30U, 31U}, {2U, 30U, 59U}, {3U, 30U, 101U},
    };

    bool staged_without_part_publication = true;
    for(const auto& control : controls)
    {
        staged_without_part_publication
            = staged_without_part_publication
              && !staged.StageControlChange(control.part,
                                             control.controller,
                                             control.value);
        immediate.ControlChange(control.part,
                                control.controller,
                                control.value);
    }
    Expect(staged_without_part_publication
               && staged.Diagnostics().stereo_motion_publication_count == 0U,
           "global controls must stage without requesting a Part publication");
    staged.PublishPartParameterTargets(0x00U);

    const auto& staged_program = staged.MotionProgram();
    const auto& immediate_program = immediate.MotionProgram();
    const auto& staged_target
        = staged.MotionState().TargetConfiguration();
    const auto& immediate_target
        = immediate.MotionState().TargetConfiguration();
    Expect(staged.Diagnostics().stereo_motion_publication_count == 1U
               && immediate.Diagnostics().stereo_motion_publication_count
                      == 12U,
           "one analog drain and twelve immediate events must publish at their declared boundaries");
    Expect(staged_program.mix == immediate_program.mix
               && staged_program.rate_hz == immediate_program.rate_hz
               && staged_program.depth_seconds
                      == immediate_program.depth_seconds
               && staged_target.mix == immediate_target.mix
               && staged_target.phase_increment
                      == immediate_target.phase_increment
               && staged_target.depth_samples
                      == immediate_target.depth_samples
               && staged.MotionState().PrimingFramesRemaining() == 433U
               && immediate.MotionState().PrimingFramesRemaining() == 433U,
           "staged and immediate paths must reach one identical final global target");

    bool parts_unchanged = true;
    for(uint8_t part = 0U; part < 4U; ++part)
        parts_unchanged
            = parts_unchanged
              && ProgramsEqual(staged.PartProgram(part),
                               original_programs[part]);
    Expect(parts_unchanged,
           "global motion automation must not enter any Part Program");

    TestEngine rejected;
    rejected.Init(48000.0f);
    const auto rejected_before = rejected.MotionProgram();
    Expect(!rejected.StageControlChange(4U, 28U, 127U)
               && !rejected.StageControlChange(0U, 28U, 255U),
           "invalid global control addresses and values must fail closed");
    rejected.PublishPartParameterTargets(0x00U);
    Expect(rejected.MotionProgram().mix == rejected_before.mix
               && rejected.MotionProgram().rate_hz
                      == rejected_before.rate_hz
               && rejected.MotionProgram().depth_seconds
                      == rejected_before.depth_seconds
               && rejected.Diagnostics().stereo_motion_publication_count
                      == 0U,
           "rejected global controls must preserve raw and prepared state");

    TestEngine isolation;
    isolation.Init(48000.0f);
    Expect(isolation.SetProgram(1U, MakePhasineProgram())
               && isolation.NoteOn(1U, 67U, 115U),
           "global-control isolation fixture must start one voice");
    variasynth::VoiceSnapshot before[8];
    for(std::size_t index = 0U; index < 8U; ++index)
        before[index] = isolation.Voice(index);
    isolation.StageControlChange(2U, 28U, 100U);
    isolation.StageControlChange(3U, 29U, 90U);
    isolation.StageControlChange(0U, 30U, 80U);
    isolation.PublishPartParameterTargets(0x00U);
    bool voices_unchanged = true;
    for(std::size_t index = 0U; index < 8U; ++index)
        voices_unchanged
            = voices_unchanged
              && VoiceSnapshotsEqual(before[index], isolation.Voice(index));
    Expect(voices_unchanged,
           "global publication must not visit or retarget physical voices");

    TestEngine wet;
    TestEngine dry;
    wet.Init(48000.0f);
    dry.Init(48000.0f);
    auto sustained = MakePhasineProgram();
    sustained.phasine.parameters.sustain_level = 1.0f;
    sustained.phasine.parameters.decay_seconds = 0.01f;
    Expect(wet.SetProgram(0U, sustained) && dry.SetProgram(0U, sustained)
               && wet.NoteOn(0U, 60U, 127U)
               && dry.NoteOn(0U, 60U, 127U),
           "global output fixture must start matching sustained voices");
    wet.ControlChange(3U, 28U, 127U);
    wet.ControlChange(2U, 29U, 127U);
    wet.ControlChange(1U, 30U, 127U);

    variasynth::StereoFrame wet_block[48] = {};
    variasynth::StereoFrame dry_block[48] = {};
    bool diverged = false;
    for(std::size_t block = 0U; block < 64U; ++block)
    {
        wet.Render(wet_block, 48U);
        dry.Render(dry_block, 48U);
        if(block >= 32U)
            diverged = diverged
                       || !FramesEqual(wet_block, dry_block, 48U);
    }
    Expect(diverged
               && wet.Diagnostics().active_voices
                      == dry.Diagnostics().active_voices,
           "stable global motion must alter output without owning voice lifecycle");

    const uint32_t phase_before_panic = wet.MotionState().Phase();
    const std::size_t write_before_panic = wet.MotionState().WriteIndex();
    wet.NoteOff(0U, 60U);
    wet.AllNotesOff(0U);
    Expect(wet.MotionState().Phase() == phase_before_panic
               && wet.MotionState().WriteIndex() == write_before_panic,
           "note-off and panic must not clear or advance global history");

    wet.Init(48000.0f);
    Expect(wet.MotionState().IsExactDry()
               && wet.MotionState().Phase() == 0U
               && wet.MotionState().WriteIndex() == 0U
               && wet.Diagnostics().stereo_motion_publication_count == 0U,
           "Engine initialization must reset global motion and diagnostics");
}

void TestGlobalPanic()
{
    TestEngine engine;
    engine.Init(48000.0f);

    variasynth::PerformanceProgramAssignments assignments;
    for(uint8_t part = 0U; part < 4U; ++part)
    {
        assignments.programs[part]
            = ProgramFor(kStructureCases[part].id, -0.45f + 0.3f * part);
    }
    Expect(engine.PublishPerformance(assignments),
           "global-panic fixture must publish one complete Performance");

    engine.ControlChange(0U, 28U, 110U);
    engine.ControlChange(0U, 29U, 96U);
    engine.ControlChange(0U, 30U, 80U);
    for(uint8_t note = 0U; note < 8U; ++note)
    {
        const uint8_t part = static_cast<uint8_t>(note & 3U);
        Expect(engine.NoteOn(part,
                             static_cast<uint8_t>(48U + note),
                             static_cast<uint8_t>(100U + note)),
               "global-panic fixture must fill the physical pool");
    }
    variasynth::StereoFrame block[48] = {};
    for(uint32_t count = 0U; count < 16U; ++count)
        engine.Render(block, 48U);
    bool audible_before = FramesAudible(block, 48U);
    Expect(engine.NoteOn(3U, 84U, 127U),
           "global-panic fixture must create a pending replacement");
    bool transitioning_before = false;
    for(std::size_t index = 0U; index < 8U; ++index)
        transitioning_before = transitioning_before
                               || engine.Voice(index).transitioning;
    Expect(audible_before && engine.Diagnostics().active_voices == 8U,
           "global-panic fixture must be audible at full physical capacity");
    Expect(transitioning_before,
           "global-panic fixture must retain one pending transition");

    variasynth::Program programs_before[4];
    for(uint8_t part = 0U; part < 4U; ++part)
        programs_before[part] = engine.PartProgram(part);
    const auto motion_before = engine.MotionProgram();
    const auto motion_target_before
        = engine.MotionState().TargetConfiguration();
    const uint64_t generation_before
        = engine.Diagnostics().performance_generation;

    // Controller 120 is intentionally channel-independent at the Engine API.
    engine.ControlChange(15U, 120U, 0U);
    Expect(engine.GlobalPanicActive(),
           "CC 120 must begin the bounded global panic transition");
    for(uint8_t part = 0U; part < 4U; ++part)
        engine.ControlChange(part, 123U, 0U);
    Expect(engine.Diagnostics().active_voices == 8U,
           "legacy CC 123 follow-ups must not preempt the global output fade");
    Expect(!engine.NoteOn(0U, 96U, 127U),
           "fresh starts must be rejected during global panic");

    variasynth::StereoFrame panic_block[96] = {};
    engine.Render(panic_block, 96U);
    Expect(!engine.GlobalPanicActive()
               && panic_block[47].left == 0.0f
               && panic_block[47].right == 0.0f,
           "global panic must reach exact stereo zero on sample 48");
    Expect(FramesSilent(panic_block + 47U, 49U),
           "global panic must keep a long caller block silent after its boundary");
    Expect(engine.Diagnostics().active_voices == 0U,
           "global panic must stop every active and pending voice");
    bool all_slots_inactive = true;
    for(std::size_t index = 0U; index < 8U; ++index)
        all_slots_inactive = all_slots_inactive
                             && !engine.Voice(index).active
                             && !engine.Voice(index).transitioning;
    Expect(all_slots_inactive,
           "global panic must leave no physical or pending slot state");

    bool programs_preserved = true;
    for(uint8_t part = 0U; part < 4U; ++part)
        programs_preserved = programs_preserved
                             && ProgramsEqual(programs_before[part],
                                              engine.PartProgram(part));
    const auto motion_after = engine.MotionProgram();
    const auto motion_target_after
        = engine.MotionState().TargetConfiguration();
    Expect(programs_preserved
               && engine.Diagnostics().performance_generation
                      == generation_before,
           "global panic must preserve Programs and Performance generation");
    Expect(motion_after.mix == motion_before.mix
               && motion_after.rate_hz == motion_before.rate_hz
               && motion_after.depth_seconds == motion_before.depth_seconds
               && motion_target_after.mix == motion_target_before.mix
               && motion_target_after.phase_increment
                      == motion_target_before.phase_increment
               && motion_target_after.depth_samples
                      == motion_target_before.depth_samples,
           "global panic must preserve the selected stereo-motion target");

    engine.Render(block, 48U);
    Expect(FramesSilent(block, 48U),
           "global panic must clear residual delay and DC output state");
    Expect(engine.NoteOn(0U, 60U, 110U),
           "fresh notes must work after global panic completes");
}

void TestRepeatedGlobalPanicDoesNotRestartFade()
{
    TestEngine engine;
    engine.Init(48000.0f);
    auto sustained = MakeGlassineProgram();
    sustained.glassine.parameters.decay_seconds = 6.0f;
    Expect(engine.SetProgram(0U, sustained)
               && engine.NoteOn(0U, 60U, 127U),
           "repeated-panic fixture must start a sustained voice");

    variasynth::StereoFrame block[48] = {};
    for(uint8_t warmup = 0U; warmup < 8U; ++warmup)
        engine.Render(block, 48U);
    Expect(FramesAudible(block, 48U),
           "repeated-panic fixture must be audible before cleanup");

    engine.GlobalPanic();
    engine.Render(block, 24U);
    Expect(engine.GlobalPanicActive(),
           "half of the panic transition must remain active");
    engine.GlobalPanic();
    engine.Render(block, 24U);
    Expect(!engine.GlobalPanicActive()
               && block[23].left == 0.0f
               && block[23].right == 0.0f
               && engine.Diagnostics().active_voices == 0U,
           "repeated panic must preserve, not restart, the first zero boundary");
}

void TestDeterministicFiniteMixedRender()
{
    TestEngine first;
    TestEngine second;
    first.Init(48000.0f);
    second.Init(48000.0f);
    for(uint8_t part = 0U; part < 4U; ++part)
    {
        const auto program
            = ProgramFor(kStructureCases[part].id, -0.6f + 0.4f * part);
        first.SetProgram(part, program);
        second.SetProgram(part, program);
    }

    variasynth::StereoFrame first_block[48] = {};
    variasynth::StereoFrame second_block[48] = {};
    bool exact  = true;
    bool finite = true;
    float peak  = 0.0f;
    for(uint32_t block = 0U; block < 2500U; ++block)
    {
        if(block < 48U)
        {
            const uint8_t part = static_cast<uint8_t>(block & 3U);
            const uint8_t note
                = static_cast<uint8_t>(36U + (block * 7U) % 48U);
            const uint8_t velocity
                = static_cast<uint8_t>(88U + (block * 11U) % 40U);
            first.NoteOn(part, note, velocity);
            second.NoteOn(part, note, velocity);
            if((block & 1U) != 0U)
            {
                first.NoteOff(part, note);
                second.NoteOff(part, note);
            }
        }
        if(block == 120U)
        {
            first.StageControlChange(2U, 16U, 10U);
            second.StageControlChange(2U, 16U, 10U);
            first.PublishPartParameterTargets(0x04U);
            second.PublishPartParameterTargets(0x04U);
        }
        first.Render(first_block, 48U);
        second.Render(second_block, 48U);
        exact = exact && FramesEqual(first_block, second_block, 48U);
        for(const auto& frame : first_block)
        {
            finite = finite && std::isfinite(frame.left)
                     && std::isfinite(frame.right);
            peak = std::max(
                peak, std::max(std::fabs(frame.left), std::fabs(frame.right)));
        }
    }
    Expect(exact, "mixed product render must be bit deterministic");
    Expect(finite, "mixed product render must remain finite");
    Expect(peak > 0.001f && peak <= 1.0f,
           "mixed product render must be audible and bounded");

    for(uint8_t part = 0U; part < 4U; ++part)
    {
        first.AllNotesOff(part);
        second.AllNotesOff(part);
    }
    for(uint32_t block = 0U; block < 7000U; ++block)
    {
        first.Render(first_block, 48U);
        second.Render(second_block, 48U);
        exact = exact && FramesEqual(first_block, second_block, 48U);
    }
    Expect(exact, "final product release must remain deterministic");
    Expect(first.Diagnostics().active_voices == 0U
               && second.Diagnostics().active_voices == 0U,
           "all Parts must eventually return the product pool to zero");
    Expect(first.Diagnostics().rendered_frames
               == second.Diagnostics().rendered_frames
               && first.Diagnostics().maximum_output_step_hold >= 0.0f
               && std::isfinite(first.Diagnostics().output_peak_hold),
           "render and step diagnostics must remain finite and deterministic");
    first.ResetStepHolds();
    Expect(first.Diagnostics().maximum_output_step_hold == 0.0f
               && first.Diagnostics().maximum_boundary_step_hold == 0.0f
               && first.Diagnostics().maximum_interior_step_hold == 0.0f,
           "step-hold reset must clear only held maxima");
}

void TestStepDiagnosticsSeparateRenderBoundaries()
{
    TestEngine engine;
    engine.Init(48000.0f);
    Expect(engine.SetProgram(3U, MakePhasineProgram())
               && engine.NoteOn(3U, 83U, 127U),
           "step-diagnostic fixture must start a product voice");
    RenderMilliseconds(engine, 250U);

    const auto before_reset = engine.Diagnostics();
    Expect(before_reset.maximum_boundary_step_hold > 0.0f,
           "step diagnostics must observe render-boundary motion");
    Expect(before_reset.maximum_interior_step_hold > 0.0f,
           "step diagnostics must observe within-block motion");
    Expect(std::fabs(
               before_reset.maximum_output_step_hold
               - std::fmax(before_reset.maximum_boundary_step_hold,
                           before_reset.maximum_interior_step_hold))
               <= 1.0e-7f,
           "overall step hold must equal the larger scoped hold");

    const uint32_t cumulative_boundary_steps
        = before_reset.boundary_step_over_threshold_count;
    const uint32_t cumulative_output_steps
        = before_reset.output_step_over_threshold_count;
    engine.ResetStepHolds();
    const auto after_reset = engine.Diagnostics();
    Expect(after_reset.maximum_output_step_hold == 0.0f
               && after_reset.maximum_boundary_step_hold == 0.0f
               && after_reset.maximum_interior_step_hold == 0.0f,
           "interval step holds must reset together");
    Expect(after_reset.boundary_step_over_threshold_count
                   == cumulative_boundary_steps
               && after_reset.output_step_over_threshold_count
                      == cumulative_output_steps,
           "resetting interval holds must preserve cumulative counts");
}

void TestFiniteOutOfRangePrograms()
{
    auto modaline = MakeModalineProgram();
    modaline.modaline.parameters.aspect           = -1000.0f;
    modaline.modaline.parameters.rigidity         = 1000.0f;
    modaline.modaline.parameters.decay_seconds    = -1000.0f;
    modaline.modaline.parameters.contact_position = 1000.0f;
    modaline.output_filter.cutoff_hz
        = std::numeric_limits<float>::max();
    modaline.output_filter.resonance = 1000.0f;
    modaline.output_filter.key_tracking_q15
        = std::numeric_limits<int16_t>::min();
    modaline.output_filter.response_q7
        = variasynth::dsp::kLowpassOutputFilterResponseQ7;
    modaline.output_filter.bypass = false;

    auto phasine = MakePhasineProgram();
    phasine.phasine.parameters.distortion      = -1000.0f;
    phasine.phasine.parameters.resonance       = 1000.0f;
    phasine.phasine.parameters.resonance_ratio = -1000.0f;
    phasine.phasine.parameters.decay_seconds   = 1000.0f;
    phasine.pressure_depth = 1000.0f;
    phasine.output_filter.cutoff_hz = -std::numeric_limits<float>::max();
    phasine.output_filter.resonance = -1000.0f;
    phasine.output_filter.key_tracking_q15
        = variasynth::dsp::kMaximumOutputFilterTrackingQ15;
    phasine.output_filter.response_q7
        = variasynth::dsp::kHighpassOutputFilterResponseQ7;
    phasine.output_filter.bypass = false;

    auto stringline = MakeStringlineProgram();
    stringline.stringline.parameters.decay_seconds   = -1000.0f;
    stringline.stringline.parameters.damping         = 1000.0f;
    stringline.stringline.parameters.pickup_position = -1000.0f;
    stringline.stringline.parameters.inharmonicity   = 1000.0f;
    stringline.output_filter.cutoff_hz = 40.0f;
    stringline.output_filter.key_tracking_q15
        = -variasynth::dsp::kMaximumOutputFilterTrackingQ15;
    stringline.output_filter.response_q7
        = variasynth::dsp::kBandpassOutputFilterResponseQ7;
    stringline.output_filter.bypass = false;

    auto glassine = MakeGlassineProgram();
    glassine.glassine.parameters.aspect        = -1000.0f;
    glassine.glassine.parameters.pressure      = 1000.0f;
    glassine.glassine.parameters.speed         = -1000.0f;
    glassine.glassine.parameters.decay_seconds = 1000.0f;
    glassine.output_filter.cutoff_hz = 18000.0f;
    glassine.output_filter.key_tracking_q15
        = variasynth::dsp::kMaximumOutputFilterTrackingQ15;
    glassine.output_filter.response_q7 = 63;
    glassine.output_filter.bypass = false;

    const variasynth::Program programs[] = {
        modaline,
        phasine,
        stringline,
        glassine,
    };
    const uint8_t notes[] = {0U, 127U, 36U, 127U};
    TestEngine engine;
    engine.Init(48000.0f);
    for(uint8_t part = 0U; part < 4U; ++part)
    {
        Expect(engine.SetProgram(part, programs[part]),
               "finite out-of-range Program must reach concrete clamps");
        engine.PitchBend(part, (part & 1U) != 0U ? 16383U : 0U);
        engine.ChannelPressure(part, 127U);
        Expect(engine.NoteOn(part,
                             notes[part],
                             (part & 1U) != 0U ? 127U : 1U),
               "finite corner note must prepare and start");
    }

    variasynth::StereoFrame block[48] = {};
    bool finite = true;
    for(uint32_t count = 0U; count < 1024U; ++count)
    {
        if(count == 512U)
        {
            engine.ControlChange(1U, 31U, 0U);
            engine.ChannelPressure(1U, 127U);
        }
        engine.Render(block, 48U);
        for(const auto& frame : block)
            finite = finite && std::isfinite(frame.left)
                     && std::isfinite(frame.right);
    }
    Expect(finite, "finite out-of-range Programs must render finite samples");
}

} // namespace

int main()
{
    std::cout << "product catalog routing size: Engine="
              << sizeof(variasynth::Engine) << " bytes\n";
    TestStorageAndProgramValidation();
    TestAllocatorContract();
    TestTypedRoutingAndFutureSelection();
    TestStructureSelectionBands();
    TestPerStructureLifecycleAndReplacement();
    TestChannelQualifiedNotePairing();
    TestPendingCancellationFixtureIsolation();
    TestPitchBendIsFutureStrikeOnly();
    TestPhasineChannelPressure();
    TestGlassineChannelPressure();
    TestControlSurfaceAndPublication();
    TestLivePublicationIsTargetSpecific();
    TestPhasineRepublicationAboveAliasCeiling();
    TestLiveLevelAcrossCatalog();
    TestLivePanAcrossCatalog();
    TestLiveOutputFilterAcrossCatalog();
    TestFilterKeyTrackingAcrossCatalog();
    TestFilterKeyTrackingPendingOwnership();
    TestFilterResponseAcrossCatalog();
    TestFilterResponsePendingOwnership();
    TestFilterContourIsNextStrikeAcrossCatalog();
    TestFilterContourDoesNotOwnLifecycle();
    TestFilterContourPartIsolation();
    TestImmediateAndStagedControlComposition();
    TestGlobalStereoMotionControlAndLifecycle();
    TestGlobalPanic();
    TestRepeatedGlobalPanicDoesNotRestartFade();
    TestDeterministicFiniteMixedRender();
    TestStepDiagnosticsSeparateRenderBoundaries();
    TestFiniteOutOfRangePrograms();
    if(failures == 0)
        std::cout << "Product catalog routing tests passed\n";
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
