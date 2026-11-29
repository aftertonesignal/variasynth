#include "plugin_processor.hpp"
#include "controller_theme.hpp"
#include "engine/factory_defaults.hpp"
#include "protocol/state_protocol.hpp"

#include <juce_events/juce_events.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <iterator>
#include <memory>

namespace
{

void Expect(bool condition, const char* message)
{
    if(condition)
        return;
    std::cerr << "FAIL: " << message << '\n';
    std::exit(1);
}

void SetRoutePart(VariasynthControlProcessor& processor, int part)
{
    auto* parameter = processor.ParameterStateForUi().getParameter(
        VariasynthControlProcessor::kRoutePartParameterId);
    Expect(parameter != nullptr, "route parameter must exist");
    parameter->setValueNotifyingHost(parameter->convertTo0to1(
        static_cast<float>(part)));
}

float RoutePart(const VariasynthControlProcessor& processor)
{
    const auto* value = processor.ParameterStateForUi().getRawParameterValue(
        VariasynthControlProcessor::kRoutePartParameterId);
    return value == nullptr ? -1.0f : value->load();
}

juce::AudioBuffer<float> EmptyAudioBlock(int samples = 64)
{
    return juce::AudioBuffer<float>(0, samples);
}

variasynth::PerformanceState MakeFactoryPerformance()
{
    variasynth::PerformanceState performance;
    for(uint8_t part = 0U; part < 4U; ++part)
        performance.programs[part]
            = variasynth::MakeFactoryDefaultProgram(part);
    return performance;
}

void TestProcessorRoutingAndOwnership()
{
    VariasynthControlProcessor processor;
    SetRoutePart(processor, 0);
    processor.prepareToPlay(48000.0, 64);

    auto audio = EmptyAudioBlock();
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(16, 60, uint8_t{100}), 4);
    processor.processBlock(audio, midi);
    Expect(midi.getNumEvents() == 1,
           "one input note-on must produce one routed event");
    auto first = (*midi.begin()).getMessage();
    Expect(first.isNoteOn() && first.getChannel() == 1
               && first.getTimeStamp() == 4.0,
           "input channel must map to selected Part without moving its offset");

    SetRoutePart(processor, 1);
    midi.clear();
    processor.processBlock(audio, midi);
    Expect(midi.getNumEvents() == 1,
           "live route change must emit one old-Part cleanup");
    first = (*midi.begin()).getMessage();
    Expect(first.isController() && first.getChannel() == 1
               && first.getControllerNumber() == 123,
           "route cleanup must precede commitment to the new Part");

    midi.clear();
    midi.addEvent(juce::MidiMessage::noteOn(2, 60, uint8_t{110}), 2);
    midi.addEvent(juce::MidiMessage::noteOff(2, 60), 8);
    midi.addEvent(juce::MidiMessage::noteOff(2, 60), 12);
    processor.processBlock(audio, midi);
    Expect(midi.getNumEvents() == 2,
           "late old-route note-off must be consumed without losing new note");
    auto iterator = midi.begin();
    const auto new_note = (*(iterator++)).getMessage();
    const auto new_note_off = (*iterator).getMessage();
    Expect(new_note.isNoteOn() && new_note.getChannel() == 2
               && new_note_off.isNoteOff()
               && new_note_off.getChannel() == 2
               && new_note_off.getTimeStamp() == 12.0,
           "new note lifecycle must remain owned by Part 2");
}

void TestProcessorPanic()
{
    VariasynthControlProcessor processor;
    processor.prepareToPlay(48000.0, 64);
    processor.RequestPanic();

    auto audio = EmptyAudioBlock();
    juce::MidiBuffer midi;
    processor.processBlock(audio, midi);
    Expect(midi.getNumEvents() == 5,
           "Panic button request must emit bounded five-message transaction");
    auto iterator = midi.begin();
    const auto global = (*(iterator++)).getMessage();
    Expect(global.isController() && global.getControllerNumber() == 120,
           "Panic transaction must begin with global CC 120");
    for(int part = 1; part <= 4; ++part)
    {
        const auto cleanup = (*(iterator++)).getMessage();
        Expect(cleanup.isController() && cleanup.getChannel() == part
                   && cleanup.getControllerNumber() == 123,
               "Panic must retain pre-CC-120 firmware compatibility");
    }
}

void TestProcessorNeverReturnsDeviceReplies()
{
    namespace protocol = variasynth::protocol;
    VariasynthControlProcessor processor;
    processor.prepareToPlay(48000.0, 64);

    // What a host delivers when the instrument's MIDI output is routed back
    // into this track: the device's own reply, alongside ordinary traffic.
    protocol::Frame reply;
    protocol::Frame request;
    protocol::SysExMessage reply_bytes;
    protocol::SysExMessage request_bytes;
    Expect(protocol::MakePerformanceStateResponse(
               7U, 3U, MakeFactoryPerformance(), &reply)
               && protocol::EncodeSysEx(reply, &reply_bytes)
               && protocol::MakeDiscoverRequest(8U, &request)
               && protocol::EncodeSysEx(request, &request_bytes),
           "loopback fixture must encode one reply and one request");
    const uint8_t foreign[] = {0xf0U, 0x7eU, 0x7fU, 0x06U, 0x01U, 0xf7U};

    auto audio = EmptyAudioBlock();
    juce::MidiBuffer midi;
    midi.addEvent(reply_bytes.bytes.data(),
                  static_cast<int>(reply_bytes.size), 1);
    midi.addEvent(request_bytes.bytes.data(),
                  static_cast<int>(request_bytes.size), 2);
    midi.addEvent(foreign, static_cast<int>(sizeof(foreign)), 3);
    midi.addEvent(juce::MidiMessage::noteOn(1, 60, uint8_t{100}), 4);
    processor.processBlock(audio, midi);

    Expect(midi.getNumEvents() == 3,
           "a device reply must not be sent back toward the device");
    auto iterator = midi.begin();
    const auto passed_request = *(iterator++);
    const auto passed_foreign = *(iterator++);
    const auto passed_note = *iterator;
    Expect(passed_request.samplePosition == 2
               && passed_request.numBytes
                      == static_cast<int>(request_bytes.size)
               && std::equal(request_bytes.bytes.begin(),
                             request_bytes.bytes.begin()
                                 + passed_request.numBytes,
                             passed_request.data)
               && passed_foreign.samplePosition == 3
               && passed_foreign.numBytes
                      == static_cast<int>(sizeof(foreign))
               && std::equal(std::begin(foreign),
                             std::end(foreign),
                             passed_foreign.data)
               && passed_note.getMessage().isNoteOn(),
           "requests, foreign SysEx and notes must still pass byte-for-byte");
}

void TestPartSelectionIsOneHostGesture()
{
    struct GestureLog final : juce::AudioProcessorParameter::Listener
    {
        void parameterValueChanged(int, float) override
        {
            if(open)
                ++changes_inside;
            else
                ++changes_outside;
        }
        void parameterGestureChanged(int, bool starting) override
        {
            open = starting;
            ++(starting ? begins : ends);
        }
        bool open = false;
        int begins = 0;
        int ends = 0;
        int changes_inside = 0;
        int changes_outside = 0;
    };

    VariasynthControlProcessor processor;
    auto* parameter = processor.ParameterStateForUi().getParameter(
        VariasynthControlProcessor::kRoutePartParameterId);
    Expect(parameter != nullptr, "route parameter must exist");
    GestureLog log;
    parameter->addListener(&log);
    processor.SelectPartForUi(2U);
    parameter->removeListener(&log);
    Expect(log.begins == 1 && log.ends == 1 && log.changes_inside == 1
               && log.changes_outside == 0 && !log.open
               && processor.SelectedPartForUi() == 2U,
           "selecting a Part must reach the host as one complete gesture");
}

void TestDotMatrixCharacterFolding()
{
    using variasynth::controller::ui::DotMatrixCharacter;
    Expect(DotMatrixCharacter('A') == 'A' && DotMatrixCharacter('a') == 'A'
               && DotMatrixCharacter('7') == '7'
               && DotMatrixCharacter(' ') == ' ',
           "the display's own alphabet must pass through");
    Expect(DotMatrixCharacter(0x00c9) == 'E'
               && DotMatrixCharacter(0x00f6) == 'O'
               && DotMatrixCharacter(0x00df) == 'S',
           "accented Latin-1 letters must fold to their base letter");
    // U+0141 narrows to 0x41 and U+9418 to 0x18; neither is that character.
    Expect(DotMatrixCharacter(0x0141) == '?'
               && DotMatrixCharacter(0x9418) == '?'
               && DotMatrixCharacter(0x00d7) == '?',
           "a character without a glyph must not be drawn as another one");
}

void TestVersionedStateValidation()
{
    VariasynthControlProcessor source;
    SetRoutePart(source, 3);
    variasynth::PerformanceState project;
    Expect(source.ReadProjectPerformanceForUi(&project),
           "processor must expose its complete project Performance");
    project.programs[2].phasine.parameters.distortion = 0.61f;
    Expect(source.StoreProjectPerformanceForUi(project),
           "valid project Performance must stage for host persistence");
    juce::MemoryBlock valid;
    source.getStateInformation(valid);

    VariasynthControlProcessor restored;
    restored.setStateInformation(valid.getData(),
                                 static_cast<int>(valid.getSize()));
    Expect(RoutePart(restored) == 3.0f,
           "complete supported controller state must round-trip");
    variasynth::PerformanceState restored_project;
    Expect(restored.ReadProjectPerformanceForUi(&restored_project)
               && variasynth::protocol::PerformanceFingerprint(
                      restored_project)
                      == variasynth::protocol::PerformanceFingerprint(project),
           "schema-two controller state must round-trip the exact Performance");

    auto xml = VariasynthControlProcessor::getXmlFromBinary(
        valid.getData(), static_cast<int>(valid.getSize()));
    Expect(xml != nullptr, "valid state must decode for rejection fixtures");
    auto tree = juce::ValueTree::fromXml(*xml);
    tree.setProperty("schema_version", 99, nullptr);
    juce::MemoryBlock wrong_version;
    if(const auto wrong_xml = tree.createXml(); wrong_xml != nullptr)
        VariasynthControlProcessor::copyXmlToBinary(*wrong_xml,
                                                   wrong_version);

    SetRoutePart(restored, 1);
    restored.setStateInformation(wrong_version.getData(),
                                 static_cast<int>(wrong_version.getSize()));
    Expect(RoutePart(restored) == 1.0f,
           "unsupported state version must leave current state untouched");
    Expect(restored.ReadProjectPerformanceForUi(&restored_project)
               && variasynth::protocol::PerformanceFingerprint(
                      restored_project)
                      == variasynth::protocol::PerformanceFingerprint(project),
           "unsupported state version must not partially replace Performance");

    tree = juce::ValueTree::fromXml(*xml);
    tree.removeAllChildren(nullptr);
    juce::MemoryBlock partial;
    if(const auto partial_xml = tree.createXml(); partial_xml != nullptr)
        VariasynthControlProcessor::copyXmlToBinary(*partial_xml, partial);
    restored.setStateInformation(partial.getData(),
                                 static_cast<int>(partial.getSize()));
    Expect(RoutePart(restored) == 1.0f,
           "partial state must leave current state untouched");

    tree = juce::ValueTree::fromXml(*xml);
    tree.setProperty("schema_version", "01", nullptr);
    juce::MemoryBlock wrong_type;
    if(const auto wrong_type_xml = tree.createXml(); wrong_type_xml != nullptr)
        VariasynthControlProcessor::copyXmlToBinary(*wrong_type_xml,
                                                   wrong_type);
    restored.setStateInformation(wrong_type.getData(),
                                 static_cast<int>(wrong_type.getSize()));
    Expect(RoutePart(restored) == 1.0f,
           "noncanonical schema version must fail closed");

    tree = juce::ValueTree::fromXml(*xml);
    const auto payload = tree.getProperty("project_performance");
    const auto* payload_bytes = payload.getBinaryData();
    Expect(payload_bytes != nullptr,
           "schema-two state must carry a binary Performance payload");
    juce::MemoryBlock corrupted(*payload_bytes);
    static_cast<uint8_t*>(corrupted.getData())[19] ^= 0x01U;
    tree.setProperty("project_performance", juce::var(corrupted), nullptr);
    juce::MemoryBlock corrupt_payload;
    if(const auto corrupt_xml = tree.createXml(); corrupt_xml != nullptr)
        VariasynthControlProcessor::copyXmlToBinary(*corrupt_xml,
                                                   corrupt_payload);
    restored.setStateInformation(corrupt_payload.getData(),
                                 static_cast<int>(corrupt_payload.getSize()));
    Expect(RoutePart(restored) == 1.0f
               && restored.ReadProjectPerformanceForUi(&restored_project)
               && variasynth::protocol::PerformanceFingerprint(
                      restored_project)
                      == variasynth::protocol::PerformanceFingerprint(project),
           "corrupt project payload must fail before any partial restore");

    tree = juce::ValueTree::fromXml(*xml);
    tree.setProperty("schema_version", "1", nullptr);
    tree.removeProperty("performance_schema", nullptr);
    tree.removeProperty("project_performance", nullptr);
    tree.removeProperty("performance_crc32", nullptr);
    juce::MemoryBlock legacy;
    if(const auto legacy_xml = tree.createXml(); legacy_xml != nullptr)
        VariasynthControlProcessor::copyXmlToBinary(*legacy_xml, legacy);
    restored.setStateInformation(legacy.getData(),
                                 static_cast<int>(legacy.getSize()));
    Expect(RoutePart(restored) == 3.0f
               && restored.ReadProjectPerformanceForUi(&restored_project)
               && variasynth::protocol::PerformanceFingerprint(
                      restored_project)
                      == variasynth::protocol::PerformanceFingerprint(
                          MakeFactoryPerformance()),
           "schema-one route-only state must migrate to the factory Performance");
}

void TestStandaloneStateBoundary()
{
    VariasynthControlProcessor processor;
    Expect(!processor.HasStandaloneStateTransport(),
           "test/VST processor must not open the standalone device path");
    Expect(!processor.DeviceStateReadyForUi()
               && !processor.DeviceStateTransactionActiveForUi(),
           "test/VST processor must not claim device authority or an update");
    Expect(processor.DeviceStateStatusText()
                   == "VST3 device return path not enabled",
           "non-standalone status must name the intentionally closed path");
    variasynth::Program program;
    Expect(!processor.ReadSelectedProgram(&program)
               && !processor.RequestSelectedProgram(program),
           "VST/test processor must not expose or mutate device Program state");
#if JUCE_MAC
    Expect(VariasynthControlProcessor::
               StandaloneStatePacketizationSelfTest(),
           "Standalone maximum state frame must use 255-byte packetization");
#endif
}

void TestPerformanceMidiMapSurface()
{
    using variasynth::StructureId;
    using variasynth::controller::ui::MachineChoice;
    using variasynth::controller::ui::MidiMapRow;

    VariasynthControlProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor(
        processor.createEditor());
    Expect(editor != nullptr,
           "MIDI Part-map editor fixture must construct");

    std::array<MidiMapRow*, 4> routes = {};
    MachineChoice* glassine = nullptr;
    for(int index = 0; index < editor->getNumChildComponents(); ++index)
    {
        auto* child = editor->getChildComponent(index);
        if(auto* route = dynamic_cast<MidiMapRow*>(child);
           route != nullptr && route->Part() < routes.size())
            routes[route->Part()] = route;
        if(auto* machine = dynamic_cast<MachineChoice*>(child);
           machine != nullptr
           && machine->Structure() == StructureId::Glassine)
            glassine = machine;
    }

    constexpr StructureId factory_machines[] = {
        StructureId::Modaline,
        StructureId::Stringline,
        StructureId::Phasine,
        StructureId::Glassine,
    };
    for(std::size_t part = 0U; part < routes.size(); ++part)
    {
        Expect(routes[part] != nullptr
                   && routes[part]->MidiChannel() == part
                   && routes[part]->Machine() == factory_machines[part],
               "Performance map must expose each default channel and Machine");
    }
    Expect(static_cast<bool>(routes[2]->onSelected)
               && static_cast<bool>(routes[2]->onChannelChanged),
           "every display row must select its Part and edit its channel");

    const auto* destination_parameter
        = processor.ParameterStateForUi().getParameter(
            VariasynthControlProcessor::kRoutePartParameterId);
    Expect(destination_parameter != nullptr
               && destination_parameter->getName(128)
                      == "Target Part",
           "Bitwig's native parameter must remain a Part target, not a second map");

    routes[2]->onSelected();
    routes[2]->onChannelChanged(10U);
    Expect(processor.SelectedPartForUi() == 2U
               && routes[2]->MidiChannel() == 10U
               && destination_parameter->getCurrentValueAsText()
                      == "Part 3",
           "one display row must select Part 3 and assign MIDI channel 11");
    Expect(glassine != nullptr && static_cast<bool>(glassine->onClick),
           "Machine catalog must expose Glassine for the selected route");
    glassine->onClick();
    Expect(routes[2]->Machine() == StructureId::Glassine,
           "changing the selected Part's Machine must update its map row immediately");

    processor.prepareToPlay(48000.0, 64);
    auto audio = EmptyAudioBlock();
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(16, 64, uint8_t{100}), 5);
    processor.processBlock(audio, midi);
    Expect(midi.getNumEvents() == 1
               && (*midi.begin()).getMessage().isNoteOn()
               && (*midi.begin()).getMessage().getChannel() == 11,
           "Target Part 3 must follow the Performance's assigned MIDI channel 11");
}

void TestDisconnectedEditorPreviewInteraction()
{
    using variasynth::controller::ui::EditorialButton;
    using variasynth::controller::ui::MachineChoice;
    using variasynth::controller::ui::ParameterSlider;
    using variasynth::controller::ui::PatchAperture;

    VariasynthControlProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor(
        processor.createEditor());
    Expect(editor != nullptr,
           "disconnected editor preview must construct");

    ParameterSlider* preview_slider = nullptr;
    PatchAperture* aperture = nullptr;
    EditorialButton* revert = nullptr;
    EditorialButton* apply = nullptr;
    int enabled_machine_choices = 0;
    for(int index = 0; index < editor->getNumChildComponents(); ++index)
    {
        auto* child = editor->getChildComponent(index);
        if(auto* slider = dynamic_cast<ParameterSlider*>(child))
        {
            Expect(slider->isEnabled(),
                   "local preview parameters must remain interactive");
            if(preview_slider == nullptr)
                preview_slider = slider;
        }
        if(auto* candidate = dynamic_cast<PatchAperture*>(child))
            aperture = candidate;
        if(auto* machine = dynamic_cast<MachineChoice*>(child))
        {
            Expect(machine->isEnabled(),
                   "local preview Machine cards must remain interactive");
            ++enabled_machine_choices;
        }
        if(auto* button = dynamic_cast<EditorialButton*>(child))
        {
            if(button->getTitle() == "Revert")
                revert = button;
            else if(button->getTitle() == "Apply")
                apply = button;
        }
    }

    Expect(preview_slider != nullptr && aperture != nullptr
               && aperture->DisplayedName() == "Rainplate"
               && !aperture->IsDrifted()
               && enabled_machine_choices == 4,
           "local preview must expose the complete active Program surface");
    Expect(revert != nullptr && !revert->isEnabled()
               && apply != nullptr && !apply->isEnabled()
               && apply->getButtonText() == "Apply"
               && !apply->isVisible(),
           "clean preview must retain a closed device-write boundary");

    const auto& descriptor = preview_slider->Descriptor();
    const bool at_minimum
        = std::abs(preview_slider->getValue() - descriptor.minimum)
          <= static_cast<double>(descriptor.step) * 0.25;
    const double changed
        = at_minimum ? descriptor.maximum : descriptor.minimum;
    const auto changed_control = preview_slider->ControlId();
    preview_slider->setValue(changed, juce::sendNotificationSync);
    Expect(revert->isEnabled() && !apply->isEnabled(),
           "preview edits must be revertible without becoming device writes");
    Expect(aperture->DisplayedName() == "Rainplate"
               && aperture->IsDrifted(),
           "editing a loaded Patch must preserve its name and illuminate drift");
    variasynth::PerformanceState persisted_preview;
    Expect(processor.ReadProjectPerformanceForUi(&persisted_preview),
           "preview edit must publish a project Performance snapshot");
    float persisted_value = 0.0f;
    Expect(variasynth::controller::ReadEditorControl(
               persisted_preview.programs[0],
               changed_control,
               &persisted_value)
               && std::abs(static_cast<double>(persisted_value) - changed)
                      <= static_cast<double>(descriptor.step) * 0.25,
           "project Performance must contain the exact edited control");

    editor.reset();
    editor.reset(processor.createEditor());
    ParameterSlider* recalled_slider = nullptr;
    for(int index = 0; index < editor->getNumChildComponents(); ++index)
    {
        if(auto* candidate = dynamic_cast<ParameterSlider*>(
               editor->getChildComponent(index));
           candidate != nullptr
           && candidate->ControlId() == changed_control)
        {
            recalled_slider = candidate;
            break;
        }
    }
    Expect(recalled_slider != nullptr
               && std::abs(recalled_slider->getValue() - changed)
                      <= static_cast<double>(descriptor.step) * 0.25,
           "reopened editor must recall the staged project Performance");
}

void TestPhasineAttackInteractionCurve()
{
    using variasynth::controller::EditorControlId;
    using variasynth::controller::ui::ParameterSlider;

    VariasynthControlProcessor processor;
    processor.SelectPartForUi(2U);
    std::unique_ptr<juce::AudioProcessorEditor> editor(
        processor.createEditor());
    Expect(editor != nullptr,
           "Phasine editor interaction fixture must construct");

    ParameterSlider* attack = nullptr;
    for(int index = 0; index < editor->getNumChildComponents(); ++index)
    {
        if(auto* candidate = dynamic_cast<ParameterSlider*>(
               editor->getChildComponent(index));
           candidate != nullptr
           && candidate->ControlId() == EditorControlId::PhasineAttack)
        {
            attack = candidate;
            break;
        }
    }
    Expect(attack != nullptr && attack->isEnabled(),
           "Phasine Attack must be an enabled editable slider");

    const auto& descriptor = attack->Descriptor();
    Expect(!attack->getSliderSnapsToMousePosition()
               && attack->getMouseDragSensitivity() == 160,
           "parameter rows must use predictable relative dragging");
    Expect(std::abs(attack->valueToProportionOfLength(
                        descriptor.skew_midpoint)
                    - 0.5)
               < 1.0e-6,
           "Attack interaction curve must place its declared midpoint at the visual midpoint");
    const double low_end_after_ten_pixels
        = attack->proportionOfLengthToValue(10.0 / 160.0);
    Expect(low_end_after_ten_pixels
               > static_cast<double>(descriptor.minimum)
                     + static_cast<double>(descriptor.step),
           "Attack must leave its minimum within ten pixels of relative drag travel");

    attack->setValue(descriptor.minimum, juce::sendNotificationSync);
    const auto down_time = juce::Time::getCurrentTime();
    const auto down_position = juce::Point<float>(
        static_cast<float>(attack->getWidth() - 2),
        static_cast<float>(attack->getHeight() / 2));
    const auto mouse_source
        = juce::Desktop::getInstance().getMainMouseSource();
    const juce::MouseEvent mouse_down(
        mouse_source,
        down_position,
        juce::ModifierKeys::leftButtonModifier,
        0.0f,
        0.0f,
        0.0f,
        0.0f,
        0.0f,
        attack,
        attack,
        down_time,
        down_position,
        down_time,
        1,
        false);
    attack->mouseDown(mouse_down);
    Expect(std::abs(attack->getValue() - descriptor.minimum)
               <= static_cast<double>(descriptor.step) * 0.25,
           "pressing anywhere in a parameter row must not spring its value toward the pointer");
    const juce::MouseEvent mouse_drag(
        mouse_source,
        down_position.translated(10.0f, 0.0f),
        juce::ModifierKeys::leftButtonModifier,
        0.0f,
        0.0f,
        0.0f,
        0.0f,
        0.0f,
        attack,
        attack,
        down_time,
        down_position,
        down_time,
        1,
        true);
    attack->mouseDrag(mouse_drag);
    Expect(attack->getValue()
               > static_cast<double>(descriptor.minimum)
                     + static_cast<double>(descriptor.step) * 0.5,
           "a ten-pixel Attack drag from minimum must produce visible value feedback");
    const juce::MouseEvent mouse_up(
        mouse_source,
        down_position.translated(10.0f, 0.0f),
        juce::ModifierKeys(),
        0.0f,
        0.0f,
        0.0f,
        0.0f,
        0.0f,
        attack,
        attack,
        down_time,
        down_position,
        down_time,
        1,
        true);
    attack->mouseUp(mouse_up);

    const double before
        = attack->valueToProportionOfLength(attack->getValue());
    attack->setValue(0.1, juce::sendNotificationSync);
    const double after
        = attack->valueToProportionOfLength(attack->getValue());

    variasynth::PerformanceState project;
    float stored_attack = 0.0f;
    Expect(after > before + 0.1
               && processor.ReadProjectPerformanceForUi(&project)
               && variasynth::controller::ReadEditorControl(
                   project.programs[2],
                   EditorControlId::PhasineAttack,
                   &stored_attack)
               && std::abs(stored_attack - 0.1f) < 0.00005f,
           "drag-equivalent Attack movement must advance visibly and persist into the Phasine draft");
}

void TestPatchLibraryDisclosure()
{
    using variasynth::controller::ui::EditorialButton;
    using variasynth::controller::ui::LibraryDismissArea;
    using variasynth::controller::ui::LibraryDisplay;
    using variasynth::controller::ui::MidiMapRow;
    using variasynth::controller::ui::ParameterSlider;
    using variasynth::controller::ui::PatchAperture;

    VariasynthControlProcessor processor;
    std::unique_ptr<juce::AudioProcessorEditor> editor(
        processor.createEditor());
    Expect(editor != nullptr,
           "editor with patch library must construct");
    editor->setVisible(true);

    PatchAperture* aperture = nullptr;
    LibraryDisplay* display = nullptr;
    EditorialButton* patch_scope = nullptr;
    EditorialButton* performance_scope = nullptr;
    EditorialButton* save_as = nullptr;
    EditorialButton* overwrite = nullptr;
    EditorialButton* load = nullptr;
    EditorialButton* apply = nullptr;
    EditorialButton* close_browser = nullptr;
    EditorialButton* patch_page = nullptr;
    EditorialButton* midi_map_page = nullptr;
    LibraryDismissArea* dismiss_area = nullptr;
    MidiMapRow* part_one_midi = nullptr;
    int visible_sliders = 0;
    int enabled_sliders = 0;
    int total_sliders = 0;
    juce::Rectangle<int> first_slider_bounds;
    for(int index = 0; index < editor->getNumChildComponents(); ++index)
    {
        auto* child = editor->getChildComponent(index);
        if(auto* candidate = dynamic_cast<PatchAperture*>(child))
            aperture = candidate;
        if(auto* candidate = dynamic_cast<LibraryDisplay*>(child))
            display = candidate;
        if(auto* candidate = dynamic_cast<LibraryDismissArea*>(child))
            dismiss_area = candidate;
        if(auto* candidate = dynamic_cast<MidiMapRow*>(child);
           candidate != nullptr && candidate->Part() == 0U)
            part_one_midi = candidate;
        if(auto* candidate = dynamic_cast<EditorialButton*>(child))
        {
            const auto text = candidate->getButtonText();
            if(text == "Patches")
                patch_scope = candidate;
            else if(text == "Performances")
                performance_scope = candidate;
            else if(text == "Save As")
                save_as = candidate;
            else if(text == "Overwrite")
                overwrite = candidate;
            else if(text == "Load Patch")
                load = candidate;
            else if(text == "Apply")
                apply = candidate;
            else if(text == "Close X")
                close_browser = candidate;
            else if(text == "Patch")
                patch_page = candidate;
            else if(text == "MIDI Map")
                midi_map_page = candidate;
        }
        if(auto* slider = dynamic_cast<ParameterSlider*>(child))
        {
            if(first_slider_bounds.isEmpty())
                first_slider_bounds = slider->getBounds();
            ++total_sliders;
            if(slider->isVisible())
                ++visible_sliders;
            if(slider->isEnabled())
                ++enabled_sliders;
        }
    }
    Expect(aperture != nullptr && aperture->isVisible()
               && display != nullptr && !display->isVisible()
               && dismiss_area != nullptr && !dismiss_area->isVisible()
               && patch_page != nullptr && patch_page->isVisible()
               && midi_map_page != nullptr && midi_map_page->isVisible()
               && patch_page->getWidth() == 56
               && patch_page->getHeight() == 14
               && midi_map_page->getWidth() == 56
               && midi_map_page->getHeight() == 14
               && total_sliders > 0 && visible_sliders == total_sliders,
           "compact aperture must keep both display modes available while leaving the Program editor visible");
    Expect(aperture->getX() == 44 && aperture->getY() == 89
               && aperture->getWidth() == 480
               && aperture->getHeight() == 104,
           "collapsed library must retain the expanded status-display footprint");

    Expect(static_cast<bool>(aperture->onClick),
           "patch aperture must expose a disclosure action");
    aperture->onClick();
    visible_sliders = 0;
    enabled_sliders = 0;
    bool first_slider_stayed_fixed = false;
    for(int index = 0; index < editor->getNumChildComponents(); ++index)
    {
        if(auto* slider = dynamic_cast<ParameterSlider*>(
               editor->getChildComponent(index));
           slider != nullptr)
        {
            if(slider->getBounds() == first_slider_bounds)
                first_slider_stayed_fixed = true;
            if(slider->isVisible())
                ++visible_sliders;
            if(slider->isEnabled())
                ++enabled_sliders;
        }
    }
    Expect(editor->getComponentAt(600, 350) == dismiss_area,
           "outside browser pixels must resolve to the consuming dismissal layer");
    Expect(editor->getComponentAt(45, 350) != dismiss_area,
           "browser interior pixels must remain above the dismissal layer");
    Expect(display->isVisible() && visible_sliders == total_sliders
               && enabled_sliders == 0 && display->SelectedRow() == 0
               && dismiss_area->isVisible()
               && dismiss_area->getBounds() == editor->getLocalBounds()
               && first_slider_stayed_fixed && aperture->getY() == 89
               && aperture->getWidth() == 480
               && aperture->getHeight() == 62,
           "opening the library must overlay, not displace, the Program surface");
    Expect(patch_scope != nullptr && performance_scope != nullptr
               && save_as != nullptr && overwrite != nullptr
               && load != nullptr && apply != nullptr
               && part_one_midi != nullptr
               && close_browser != nullptr && close_browser->isVisible()
               && close_browser->getWidth() == patch_page->getWidth()
               && close_browser->getHeight() == patch_page->getHeight()
               && close_browser->getWidth() == midi_map_page->getWidth()
               && close_browser->getHeight() == midi_map_page->getHeight()
               && save_as->isVisible() && overwrite->isVisible()
               && apply->isVisible()
               && apply->getBounds().getCentre().x
                      < display->getBounds().getRight()
               && apply->getBounds().getCentre().y
                      < 409
               && !overwrite->isEnabled(),
           "open browser must contain Load, Apply, Save As, and guarded overwrite actions inside the display");

    // A Part Patch is nested inside the working Performance. Loading it must
    // not reset a MIDI-map edit made immediately beforehand.
    part_one_midi->onChannelChanged(12U);
    Expect(display->keyPressed(juce::KeyPress(juce::KeyPress::downKey)),
           "Patch preservation fixture must select a different Patch");
    load->onClick();
    variasynth::PerformanceState patch_with_midi_map;
    Expect(processor.ReadProjectPerformanceForUi(&patch_with_midi_map)
               && patch_with_midi_map.midi_channels[0] == 12U,
           "loading a Part Patch must preserve its pending MIDI channel assignment");
    display->keyPressed(juce::KeyPress(juce::KeyPress::homeKey));
    Expect(display->keyPressed(juce::KeyPress(juce::KeyPress::downKey))
               && display->SelectedRow() == 1,
           "expanded library must support deterministic keyboard selection");
    performance_scope->onClick();
    Expect(save_as->isVisible() && overwrite->isVisible()
               && load->getButtonText() == "Load Performance"
               && !overwrite->isEnabled() && display->SelectedRow() == 0,
           "Performance scope must reuse the same compact management actions");
    patch_scope->onClick();

    Expect(static_cast<bool>(dismiss_area->onClick),
           "open library must install an outside-click dismissal action");
    dismiss_area->onClick();
    Expect(!display->isVisible() && !dismiss_area->isVisible(),
           "the first click outside the browser must consume itself and collapse the overlay");

    aperture->onClick();
    Expect(display->isVisible() && dismiss_area->isVisible(),
           "the browser must reopen after click-away dismissal");

    close_browser->onClick();
    visible_sliders = 0;
    for(int index = 0; index < editor->getNumChildComponents(); ++index)
    {
        if(auto* slider = dynamic_cast<ParameterSlider*>(
               editor->getChildComponent(index));
           slider != nullptr && slider->isVisible())
            ++visible_sliders;
    }
    Expect(!display->isVisible() && visible_sliders == total_sliders,
           "closing the library must restore the complete Program surface");
}

void TestLibraryDisplayScrollingAndActivation()
{
    using variasynth::controller::ui::LibraryDisplay;

    LibraryDisplay display;
    display.setBounds(0, 0, 760, 260);
    std::vector<LibraryDisplay::Row> rows;
    for(int index = 0; index < 20; ++index)
    {
        LibraryDisplay::Row row;
        row.number = juce::String(index + 1).paddedLeft('0', 2);
        row.name = "Patch " + juce::String(index + 1);
        row.detail = "MODALINE";
        row.source = "USER / SAVED FILE";
        row.action = "TO PART 1";
        row.selected = index == 0;
        rows.push_back(row);
    }
    int activated = -1;
    display.onRowActivated = [&activated](int row) { activated = row; };
    display.SetRows(std::move(rows),
                    "USER / PATCHES",
                    "NO USER PATCHES");

    Expect(display.SelectedRow() == 0 && display.FirstVisibleRow() == 0,
           "scrolling display must start with the selected first row visible");
    Expect(display.keyPressed(
               juce::KeyPress(juce::KeyPress::pageDownKey))
               && display.SelectedRow() > 0
               && display.FirstVisibleRow() > 0,
           "page-down must move by one fixed viewport and scroll it");
    Expect(display.keyPressed(juce::KeyPress(juce::KeyPress::endKey))
               && display.SelectedRow() == 19
               && display.FirstVisibleRow() > 0,
           "end must reveal and select the final fixed-height row");
    Expect(display.keyPressed(juce::KeyPress(juce::KeyPress::homeKey))
               && display.SelectedRow() == 0
               && display.FirstVisibleRow() == 0,
           "home must restore the first row and viewport");
    Expect(display.keyPressed(
               juce::KeyPress(juce::KeyPress::returnKey))
               && activated == 0,
           "return must activate the selected library entry");
}

bool RenderEditorSnapshot(const juce::String& destination,
                          uint8_t part,
                          bool library_open,
                          bool midi_map_open,
                          bool midi_map_collapsed,
                          bool edited)
{
    VariasynthControlProcessor processor;
    processor.SelectPartForUi(part);
    std::unique_ptr<juce::AudioProcessorEditor> editor(
        processor.createEditor());
    if(editor == nullptr)
        return false;
    editor->setSize(1240, 820);
    if(edited)
    {
        for(int index = 0; index < editor->getNumChildComponents(); ++index)
        {
            if(auto* slider
                   = dynamic_cast<variasynth::controller::ui::ParameterSlider*>(
                       editor->getChildComponent(index));
               slider != nullptr)
            {
                const auto& descriptor = slider->Descriptor();
                const bool at_maximum
                    = std::abs(slider->getValue() - descriptor.maximum)
                      <= static_cast<double>(descriptor.step) * 0.25;
                slider->setValue(at_maximum ? descriptor.minimum
                                            : descriptor.maximum,
                                 juce::sendNotificationSync);
                break;
            }
        }
    }
    if(library_open)
    {
        for(int index = 0; index < editor->getNumChildComponents(); ++index)
        {
            if(auto* aperture
                   = dynamic_cast<variasynth::controller::ui::PatchAperture*>(
                       editor->getChildComponent(index));
               aperture != nullptr && aperture->onClick)
            {
                aperture->onClick();
                break;
            }
        }
    }
    if(midi_map_open || midi_map_collapsed)
    {
        for(int index = 0; index < editor->getNumChildComponents(); ++index)
        {
            if(auto* button
               = dynamic_cast<variasynth::controller::ui::EditorialButton*>(
                   editor->getChildComponent(index));
               button != nullptr && button->getButtonText() == "MIDI Map"
               && button->onClick)
            {
                button->onClick();
                break;
            }
        }
    }
    if(midi_map_collapsed)
    {
        for(int index = 0; index < editor->getNumChildComponents(); ++index)
        {
            if(auto* aperture
                   = dynamic_cast<variasynth::controller::ui::PatchAperture*>(
                       editor->getChildComponent(index));
               aperture != nullptr && aperture->onClick)
            {
                aperture->onClick();
                break;
            }
        }
    }
    const auto image = editor->createComponentSnapshot(
        editor->getLocalBounds(), true, 1.0f);
    if(!image.isValid())
        return false;

    const juce::File file(destination);
    std::unique_ptr<juce::FileOutputStream> output(
        file.createOutputStream());
    if(output == nullptr || !output->openedOk())
        return false;
    return juce::PNGImageFormat().writeImageToStream(image, *output);
}

} // namespace

int main(int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juce_runtime;
    TestProcessorRoutingAndOwnership();
    TestProcessorPanic();
    TestProcessorNeverReturnsDeviceReplies();
    TestPartSelectionIsOneHostGesture();
    TestDotMatrixCharacterFolding();
    TestVersionedStateValidation();
    TestStandaloneStateBoundary();
    TestPerformanceMidiMapSurface();
    TestDisconnectedEditorPreviewInteraction();
    TestPhasineAttackInteractionCurve();
    TestLibraryDisplayScrollingAndActivation();
    TestPatchLibraryDisclosure();
    if((argc == 3 || argc == 4)
       && (juce::String(argv[1]) == "--render"
           || juce::String(argv[1]) == "--render-library"
           || juce::String(argv[1]) == "--render-midi-map"
           || juce::String(argv[1]) == "--render-midi-map-collapsed"
           || juce::String(argv[1]) == "--render-drift"))
    {
        const bool library_open
            = juce::String(argv[1]) == "--render-library";
        const bool edited
            = juce::String(argv[1]) == "--render-drift";
        const bool midi_map_open
            = juce::String(argv[1]) == "--render-midi-map";
        const bool midi_map_collapsed
            = juce::String(argv[1]) == "--render-midi-map-collapsed";
        const int part = argc == 4 ? juce::String(argv[3]).getIntValue() : 1;
        Expect(part >= 1 && part <= 4
                   && RenderEditorSnapshot(
                       argv[2],
                       static_cast<uint8_t>(part - 1),
                       library_open,
                       midi_map_open,
                       midi_map_collapsed,
                       edited),
               "editor snapshot must render to the requested PNG");
    }
    std::cout << "variasynth_controller_plugin_tests: pass\n";
    return 0;
}
