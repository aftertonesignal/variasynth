#include "engine/machine2_experiment_engine.hpp"

#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <iostream>

namespace
{

bool Require(bool condition, const char* message)
{
    if(condition)
        return true;
    std::cerr << "FAIL: " << message << '\n';
    return false;
}

bool FramesEqual(const variasynth::Machine2StereoFrame* first,
                 const variasynth::Machine2StereoFrame* second,
                 std::size_t frame_count)
{
    for(std::size_t index = 0; index < frame_count; ++index)
    {
        if(first[index].left != second[index].left
           || first[index].right != second[index].right)
            return false;
    }
    return true;
}

bool FramesFinite(const variasynth::Machine2StereoFrame* frames,
                  std::size_t frame_count)
{
    for(std::size_t index = 0; index < frame_count; ++index)
    {
        if(!std::isfinite(frames[index].left)
           || !std::isfinite(frames[index].right))
            return false;
    }
    return true;
}

bool TestAllocationAndNaturalTail()
{
    variasynth::Machine2ExperimentEngine engine;
    engine.Init(48000.0f);
    bool ok = Require(engine.Diagnostics().active_voices == 0U,
                      "init must have no active voices");

    constexpr uint8_t notes[8] = {36, 43, 48, 55, 60, 64, 67, 72};
    for(uint8_t index = 0; index < 8U; ++index)
        engine.NoteOn(index & 3U, notes[index], 96U + index);
    ok &= Require(engine.Diagnostics().active_voices == 8U,
                  "eight strikes must occupy eight slots");
    for(std::size_t part = 0; part < 4U; ++part)
        ok &= Require(engine.Diagnostics().active_by_part[part] == 2U,
                      "fixture must distribute two slots per Part");
    ok &= Require(engine.Diagnostics().stolen_voice_count == 0U,
                  "first eight strikes must not steal");

    variasynth::Machine2StereoFrame frames[512] = {};
    engine.Render(frames, 512U);
    ok &= Require(FramesFinite(frames, 512U),
                  "eight-slot render must remain finite");

    engine.NoteOff(0U, notes[0]);
    ok &= Require(engine.Diagnostics().active_voices == 8U,
                  "note-off must preserve a struck body's natural tail");

    engine.NoteOn(0U, 76U, 110U);
    ok &= Require(engine.Diagnostics().active_voices == 8U,
                  "ninth strike must retain fixed slot capacity");
    ok &= Require(engine.Diagnostics().stolen_voice_count == 1U,
                  "ninth strike must report one oldest-slot replacement");
    return ok;
}

bool TestNextStrikeControls()
{
    variasynth::Machine2ExperimentEngine changed;
    variasynth::Machine2ExperimentEngine control;
    changed.Init(48000.0f);
    control.Init(48000.0f);
    changed.NoteOn(1U, 55U, 104U);
    control.NoteOn(1U, 55U, 104U);

    variasynth::Machine2StereoFrame changed_frames[256] = {};
    variasynth::Machine2StereoFrame control_frames[256] = {};
    changed.Render(changed_frames, 256U);
    control.Render(control_frames, 256U);
    bool ok = Require(FramesEqual(changed_frames, control_frames, 256U),
                      "identical strikes must render identically");

    changed.ControlChange(1U, 1U, 127U);
    changed.ControlChange(1U, 16U, 127U);
    changed.ControlChange(1U, 17U, 127U);
    changed.Render(changed_frames, 256U);
    control.Render(control_frames, 256U);
    ok &= Require(FramesEqual(changed_frames, control_frames, 256U),
                  "controls must not mutate active modal coefficients");

    changed.NoteOn(1U, 62U, 112U);
    control.NoteOn(1U, 62U, 112U);
    changed.Render(changed_frames, 256U);
    control.Render(control_frames, 256U);
    ok &= Require(!FramesEqual(changed_frames, control_frames, 256U),
                  "changed controls must affect the next strike");
    ok &= Require(FramesFinite(changed_frames, 256U),
                  "changed next-strike render must remain finite");
    return ok;
}

bool TestPartPanicAndPitchBendBoundary()
{
    variasynth::Machine2ExperimentEngine engine;
    engine.Init(48000.0f);
    engine.NoteOn(0U, 48U, 110U);
    engine.NoteOn(1U, 52U, 110U);
    engine.NoteOn(2U, 55U, 110U);
    engine.PitchBend(2U, 16383U);

    bool ok = Require(engine.Diagnostics().active_voices == 3U,
                      "three strikes must be active before panic");
    engine.ControlChange(1U, 123U, 0U);
    ok &= Require(engine.Diagnostics().active_voices == 2U,
                  "Part panic must stop only the addressed Part");
    ok &= Require(engine.Diagnostics().active_by_part[1] == 0U,
                  "Part panic must clear addressed ownership");

    engine.NoteOn(2U, 60U, 100U);
    ok &= Require(engine.Diagnostics().active_by_part[2] == 2U,
                  "pitch bend must not disturb existing tail ownership");
    engine.AllNotesOff(0U);
    engine.AllNotesOff(2U);
    ok &= Require(engine.Diagnostics().active_voices == 0U,
                  "all addressed Part panics must return to zero voices");

    variasynth::Machine2StereoFrame frames[128] = {};
    engine.Render(frames, 128U);
    ok &= Require(FramesFinite(frames, 128U),
                  "post-panic output must remain finite");
    return ok;
}

} // namespace

int main()
{
    bool ok = true;
    ok &= TestAllocationAndNaturalTail();
    ok &= TestNextStrikeControls();
    ok &= TestPartPanicAndPitchBendBoundary();
    if(ok)
        std::cout << "Machine 2 experiment engine tests passed\n";
    return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
