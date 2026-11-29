#include "engine/engine.hpp"
#include "engine_test_fixture.hpp"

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

variasynth::Program MakePhasineProgram(uint8_t variant)
{
    variasynth::PhasineProgram payload;
    payload.parameters.distortion
        = 0.62f + 0.06f * static_cast<float>(variant);
    payload.parameters.distortion_floor
        = 0.08f + 0.02f * static_cast<float>(variant);
    payload.parameters.distortion_seconds
        = 0.18f + 0.04f * static_cast<float>(variant);
    payload.parameters.resonance
        = 0.12f + 0.04f * static_cast<float>(variant);
    payload.parameters.resonance_ratio
        = 2.0f + 0.7f * static_cast<float>(variant);
    payload.parameters.attack_seconds
        = 0.002f + 0.001f * static_cast<float>(variant);
    payload.parameters.decay_seconds
        = 0.34f + 0.06f * static_cast<float>(variant);
    payload.parameters.sustain_level
        = 0.40f + 0.05f * static_cast<float>(variant);
    payload.parameters.release_seconds
        = 0.20f + 0.04f * static_cast<float>(variant);
    payload.parameters.level = 0.52f + 0.06f * static_cast<float>(variant);
    payload.parameters.pan   = -0.6f + 0.4f * static_cast<float>(variant);
    return variasynth::MakeProgram(payload);
}

variasynth::Program MakeModalProgram(uint8_t variant)
{
    variasynth::ModalineProgram payload;
    payload.parameters.aspect           = 0.9f + 0.18f * variant;
    payload.parameters.rigidity         = 0.015f + 0.009f * variant;
    payload.parameters.decay_seconds    = 1.1f + 0.4f * variant;
    payload.parameters.damping_tilt     = 0.25f + 0.12f * variant;
    payload.parameters.contact_position = 0.18f + 0.11f * variant;
    payload.parameters.contact_seconds  = 0.001f + 0.0007f * variant;
    payload.parameters.noise_mix        = 0.2f + 0.15f * variant;
    payload.parameters.level            = 0.52f + 0.08f * variant;
    payload.parameters.pan              = -0.55f + 0.35f * variant;
    return variasynth::MakeProgram(payload);
}

variasynth::PerformanceProgramAssignments MakeAssignments(bool reversed)
{
    variasynth::PerformanceProgramAssignments assignments;
    for(uint8_t part = 0U; part < 4U; ++part)
    {
        const bool modal = ((part & 1U) != 0U) != reversed;
        assignments.programs[part]
            = modal ? MakeModalProgram(part) : MakePhasineProgram(part);
    }
    return assignments;
}

variasynth::PerformanceProgramAssignments CurrentAssignments(
    const variasynth::Engine& engine)
{
    variasynth::PerformanceProgramAssignments assignments;
    for(uint8_t part = 0U; part < 4U; ++part)
        assignments.programs[part] = engine.PartProgram(part);
    return assignments;
}

bool AssignmentsEqual(
    const variasynth::PerformanceProgramAssignments& first,
    const variasynth::PerformanceProgramAssignments& second)
{
    return std::memcmp(&first, &second, sizeof(first)) == 0;
}

variasynth::PerformanceState MakeCompletePerformance(bool reversed)
{
    variasynth::PerformanceState performance;
    const auto assignments = MakeAssignments(reversed);
    for(uint8_t part = 0U; part < 4U; ++part)
        performance.programs[part] = assignments.programs[part];
    performance.stereo_motion.mix           = reversed ? 0.37f : 0.21f;
    performance.stereo_motion.rate_hz       = reversed ? 1.3f : 0.63f;
    performance.stereo_motion.depth_seconds
        = reversed ? 0.0024f : 0.0011f;
    return performance;
}

bool PerformanceEqual(const variasynth::PerformanceState& first,
                      const variasynth::PerformanceState& second)
{
    for(uint8_t part = 0U; part < 4U; ++part)
    {
        if(std::memcmp(&first.programs[part],
                       &second.programs[part],
                       sizeof(variasynth::Program))
           != 0)
            return false;
    }
    return first.stereo_motion.mix == second.stereo_motion.mix
           && first.stereo_motion.rate_hz
                  == second.stereo_motion.rate_hz
           && first.stereo_motion.depth_seconds
                  == second.stereo_motion.depth_seconds
           && std::memcmp(first.midi_channels,
                          second.midi_channels,
                          sizeof(first.midi_channels))
                  == 0;
}

bool SnapshotEqual(const variasynth::VoiceSnapshot& first,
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

void TestStorageAndWholePublication()
{
    // Raised from 512 when a third Structure entered the catalog. Every
    // Program carries every Structure's payload, so the snapshot grows by the
    // sum of the catalog rather than its maximum. A fourth Structure would
    // push it past 768. Union storage would make this shrink rather than grow,
    // and is the recorded fix; this ceiling is a stopgap, not an endorsement.
    Expect(sizeof(variasynth::PerformanceProgramAssignments) <= 1024U,
           "four-Program assignment snapshot exceeds its ceiling");
    Expect(sizeof(variasynth::Engine) <= 24576U,
           "Performance-capable host engine exceeds its ceiling");

    TestEngine engine;
    engine.Init(48000.0f);
    const auto assignments = MakeAssignments(false);
    Expect(engine.PublishPerformance(assignments),
           "complete finite assignment snapshot must publish");
    Expect(AssignmentsEqual(CurrentAssignments(engine), assignments),
           "one publication must copy all four assignments exactly");
    const auto& diagnostics = engine.Diagnostics();
    Expect(diagnostics.performance_publication_count == 1U
               && diagnostics.performance_generation == 1U
               && diagnostics.rejected_performance_count == 0U,
           "one publication must advance its count and generation once");
}

void TestInvalidWholeSnapshotsRejectAtomically()
{
    TestEngine engine;
    engine.Init(48000.0f);
    Expect(engine.PublishPerformance(MakeAssignments(false)),
           "atomic rejection baseline must publish");
    const auto accepted = CurrentAssignments(engine);

    uint32_t rejection_count = 0U;
    for(uint8_t mode = 0U; mode < 3U; ++mode)
    {
        for(uint8_t part = 0U; part < 4U; ++part)
        {
            auto invalid = MakeAssignments(false);
            if(mode == 0U)
            {
                invalid.programs[part].structure_id
                    = static_cast<variasynth::StructureId>(0xfeU);
            }
            else if(mode == 1U)
            {
                if(invalid.programs[part].structure_id
                   == variasynth::StructureId::Phasine)
                    invalid.programs[part].phasine.parameters.level
                        = std::numeric_limits<float>::quiet_NaN();
                else
                    invalid.programs[part].modaline.parameters.level
                        = std::numeric_limits<float>::quiet_NaN();
            }
            else
            {
                if(invalid.programs[part].structure_id
                   == variasynth::StructureId::Phasine)
                    invalid.programs[part]
                        .phasine.parameters.distortion_seconds
                        = std::numeric_limits<float>::infinity();
                else
                    invalid.programs[part]
                        .modaline.parameters.decay_seconds
                        = std::numeric_limits<float>::infinity();
            }

            Expect(!engine.PublishPerformance(invalid),
                   "invalid whole snapshot must reject");
            ++rejection_count;
            Expect(AssignmentsEqual(CurrentAssignments(engine), accepted),
                   "rejection must preserve all four Programs byte for byte");
            Expect(engine.Diagnostics().performance_generation == 1U
                       && engine.Diagnostics()
                                  .performance_publication_count
                              == 1U,
                   "rejection must not advance publication state");
        }
    }
    Expect(engine.Diagnostics().rejected_performance_count == rejection_count,
           "whole-snapshot rejection count must include every failed input");

    auto inactive_nonfinite = MakeAssignments(false);
    inactive_nonfinite.programs[1].phasine.parameters.level
        = std::numeric_limits<float>::quiet_NaN();
    Expect(engine.PublishPerformance(inactive_nonfinite),
           "inactive typed payload must not be interpreted during validation");
    Expect(engine.Diagnostics().performance_generation == 2U,
           "accepted inactive-payload bytes must advance generation once");
}

void TestPublicationAffectsOnlyFutureNotes()
{
    TestEngine engine;
    engine.Init(48000.0f);
    for(uint8_t part = 0U; part < 4U; ++part)
        Expect(engine.NoteOn(part, static_cast<uint8_t>(48U + part), 100U),
               "initial product note must start");

    variasynth::VoiceSnapshot before[4];
    for(std::size_t index = 0U; index < 4U; ++index)
        before[index] = engine.Voice(index);

    const auto assignments = MakeAssignments(true);
    Expect(engine.PublishPerformance(assignments),
           "future-note assignment snapshot must publish");
    for(std::size_t index = 0U; index < 4U; ++index)
        Expect(SnapshotEqual(before[index], engine.Voice(index)),
               "publication must not mutate a sounding voice");

    for(uint8_t part = 0U; part < 4U; ++part)
        Expect(engine.NoteOn(part, static_cast<uint8_t>(72U + part), 110U),
               "post-publication note must start");
    for(std::size_t index = 4U; index < 8U; ++index)
    {
        const auto voice = engine.Voice(index);
        const auto expected = assignments.programs[voice.part].structure_id;
        Expect(voice.structure == expected,
               "each future note must use its newly published Program tag");
    }
}

void TestCompletePerformancePublication()
{
    TestEngine engine;
    engine.Init(48000.0f);
    Expect(!engine.CapturePerformance(nullptr),
           "complete Performance capture must reject a null destination");

    for(uint8_t part = 0U; part < 4U; ++part)
        Expect(engine.NoteOn(part, static_cast<uint8_t>(52U + part), 101U),
               "complete-publication sounding voice must start");
    variasynth::VoiceSnapshot before[4];
    for(std::size_t index = 0U; index < 4U; ++index)
        before[index] = engine.Voice(index);

    const auto candidate = MakeCompletePerformance(false);
    Expect(engine.PublishPerformance(candidate),
           "complete Program-plus-motion state must publish once");

    variasynth::PerformanceState captured;
    Expect(engine.CapturePerformance(&captured)
               && PerformanceEqual(captured, candidate),
           "complete publication must be exactly capturable");
    for(std::size_t index = 0U; index < 4U; ++index)
        Expect(SnapshotEqual(before[index], engine.Voice(index)),
               "complete publication must not rebuild a sounding voice");

    variasynth::dsp::StereoMotionConfiguration expected_motion;
    Expect(variasynth::dsp::TryPrepareStereoMotion(
               candidate.stereo_motion, 48000.0f, &expected_motion)
               && engine.MotionState().TargetConfiguration().mix
                      == expected_motion.mix
               && engine.MotionState().TargetConfiguration().phase_increment
                      == expected_motion.phase_increment
               && engine.MotionState().TargetConfiguration().depth_samples
                      == expected_motion.depth_samples,
           "complete publication must install one prepared motion target");
    Expect(engine.Diagnostics().performance_publication_count == 1U
               && engine.Diagnostics().performance_generation == 1U
               && engine.Diagnostics().stereo_motion_publication_count == 1U,
           "complete publication must advance each owned counter once");

    const auto accepted = captured;
    auto invalid = MakeCompletePerformance(true);
    invalid.stereo_motion.rate_hz
        = std::numeric_limits<float>::quiet_NaN();
    Expect(!engine.PublishPerformance(invalid),
           "nonfinite complete motion state must reject");
    invalid = MakeCompletePerformance(true);
    invalid.stereo_motion.mix = 0.5001f;
    Expect(!engine.PublishPerformance(invalid),
           "out-of-domain complete motion state must reject rather than clamp");
    invalid = MakeCompletePerformance(true);
    invalid.midi_channels[2] = 16U;
    Expect(!engine.PublishPerformance(invalid),
           "out-of-domain MIDI receive channel must reject atomically");
    Expect(engine.CapturePerformance(&captured)
               && PerformanceEqual(captured, accepted),
           "failed complete publication must preserve all prior state");
    Expect(engine.Diagnostics().performance_publication_count == 1U
               && engine.Diagnostics().performance_generation == 1U
               && engine.Diagnostics().stereo_motion_publication_count == 1U
               && engine.Diagnostics().rejected_performance_count == 3U,
           "failed complete publications must change only rejection telemetry");
}

void TestMidiChannelMapPublication()
{
    TestEngine engine;
    engine.Init(48000.0f);
    Expect(engine.PartMaskForMidiChannel(0U) == 0x01U
               && engine.PartMaskForMidiChannel(1U) == 0x02U
               && engine.PartMaskForMidiChannel(15U) == 0U,
           "factory Performance must begin with the one-to-one channel map");
    Expect(engine.NoteOn(0U, 60U, 100U)
               && engine.NoteOn(1U, 64U, 100U),
           "mapping boundary fixture voices must start");

    variasynth::PerformanceState mapped;
    Expect(engine.CapturePerformance(&mapped),
           "mapping boundary fixture must capture state");
    mapped.midi_channels[0] = 9U;
    mapped.midi_channels[2] = 9U;
    mapped.midi_channels[3] = 15U;
    Expect(engine.PublishPerformance(mapped),
           "arbitrary and layered MIDI channels must publish");
    Expect(engine.PartMaskForMidiChannel(9U) == 0x05U
               && engine.PartMaskForMidiChannel(1U) == 0x02U
               && engine.PartMaskForMidiChannel(15U) == 0x08U,
           "one MIDI channel must resolve to every assigned Part");
    Expect(!engine.Voice(0U).active && engine.Voice(1U).active,
           "a changed channel must clear only that Part's old note ownership");
}

bool EnginesEqual(const variasynth::Engine& first,
                  const variasynth::Engine& second)
{
    const auto& first_diagnostics  = first.Diagnostics();
    const auto& second_diagnostics = second.Diagnostics();
    bool equal = first_diagnostics.active_voices
                     == second_diagnostics.active_voices
                 && first_diagnostics.note_on_count
                        == second_diagnostics.note_on_count
                 && first_diagnostics.stolen_voice_count
                        == second_diagnostics.stolen_voice_count
                 && first_diagnostics.compatible_retarget_count
                        == second_diagnostics.compatible_retarget_count
                 && first_diagnostics.incompatible_replacement_count
                        == second_diagnostics.incompatible_replacement_count
                 && first_diagnostics.performance_publication_count
                        == second_diagnostics.performance_publication_count
                 && first_diagnostics.performance_generation
                        == second_diagnostics.performance_generation;
    for(std::size_t part = 0U; part < 4U; ++part)
    {
        equal = equal
                && first_diagnostics.active_by_part[part]
                       == second_diagnostics.active_by_part[part];
    }
    for(std::size_t index = 0U; index < 8U; ++index)
        equal = equal
                && SnapshotEqual(first.Voice(index), second.Voice(index));
    return equal;
}

void TestDeterministicRestoreAndInterleaving()
{
    TestEngine first;
    TestEngine second;
    first.Init(48000.0f);
    second.Init(48000.0f);
    for(uint8_t part = 0U; part < 4U; ++part)
        first.SetProgram(part, MakeAssignments(true).programs[part]);

    const auto restored = MakeAssignments(false);
    Expect(first.PublishPerformance(restored)
               && second.PublishPerformance(restored),
           "equal complete snapshots must restore from different prior state");

    variasynth::StereoFrame first_block[48];
    variasynth::StereoFrame second_block[48];
    bool exact  = true;
    bool finite = true;
    for(uint32_t block = 0U; block < 6000U; ++block)
    {
        if(block < 12U)
        {
            const uint8_t part = static_cast<uint8_t>(block & 3U);
            const uint8_t note = static_cast<uint8_t>(44U + block * 3U);
            first.NoteOn(part, note, static_cast<uint8_t>(96U + part));
            second.NoteOn(part, note, static_cast<uint8_t>(96U + part));
        }
        if(block == 24U)
        {
            const auto replacement = MakeAssignments(true);
            first.PublishPerformance(replacement);
            second.PublishPerformance(replacement);
        }
        if(block == 25U)
        {
            first.NoteOn(0U, 84U, 120U);
            second.NoteOn(0U, 84U, 120U);
        }
        if(block == 26U)
        {
            variasynth::VoiceSnapshot first_before[8];
            variasynth::VoiceSnapshot second_before[8];
            for(std::size_t index = 0U; index < 8U; ++index)
            {
                first_before[index]  = first.Voice(index);
                second_before[index] = second.Voice(index);
            }
            const auto publication   = MakeAssignments(false);
            first.PublishPerformance(publication);
            second.PublishPerformance(publication);
            bool voices_unchanged = true;
            for(std::size_t index = 0U; index < 8U; ++index)
            {
                voices_unchanged
                    = voices_unchanged
                      && SnapshotEqual(first_before[index],
                                       first.Voice(index))
                      && SnapshotEqual(second_before[index],
                                       second.Voice(index));
            }
            Expect(voices_unchanged,
                   "publication must not mutate any pending or rendering state");
        }
        if(block == 40U)
        {
            first.PitchBend(0U, 16383U);
            second.PitchBend(0U, 16383U);
            first.NoteOff(0U, 44U);
            second.NoteOff(0U, 44U);
        }
        if(block == 120U)
        {
            for(uint8_t part = 0U; part < 4U; ++part)
            {
                first.AllNotesOff(part);
                second.AllNotesOff(part);
            }
        }

        first.Render(first_block, 48U);
        second.Render(second_block, 48U);
        for(std::size_t frame = 0U; frame < 48U; ++frame)
        {
            exact = exact
                    && first_block[frame].left == second_block[frame].left
                    && first_block[frame].right == second_block[frame].right;
            finite = finite && std::isfinite(first_block[frame].left)
                     && std::isfinite(first_block[frame].right);
        }
        exact = exact && EnginesEqual(first, second);
    }
    Expect(exact,
           "equal restored Performances and later events must remain exact");
    Expect(finite, "Performance interleaving must remain finite");
    Expect(first.Diagnostics().active_voices == 0U
               && second.Diagnostics().active_voices == 0U,
           "Performance interleaving must return both engines to zero");
}

} // namespace

int main()
{
    std::cout << "Performance sizes: Assignments="
              << sizeof(variasynth::PerformanceProgramAssignments)
              << " Complete=" << sizeof(variasynth::PerformanceState)
              << " Engine=" << sizeof(variasynth::Engine)
              << '\n';
    TestStorageAndWholePublication();
    TestInvalidWholeSnapshotsRejectAtomically();
    TestPublicationAffectsOnlyFutureNotes();
    TestCompletePerformancePublication();
    TestMidiChannelMapPublication();
    TestDeterministicRestoreAndInterleaving();
    if(failures == 0)
        std::cout << "Performance publication tests passed\n";
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
