#include "plugin_editor.hpp"

#include "engine/factory_defaults.hpp"
#include "factory_library_content.hpp"
#include "plugin_processor.hpp"
#include "program_editor_model.hpp"

#include <algorithm>
#include <iterator>

namespace
{

namespace ui = variasynth::controller::ui;
using variasynth::StructureId;
using variasynth::controller::EditorControlFamily;

constexpr StructureId kMachineOrder[] = {
    StructureId::Modaline,
    StructureId::Stringline,
    StructureId::Phasine,
    StructureId::Glassine,
};

int FamilyIndex(EditorControlFamily family)
{
    switch(family)
    {
        case EditorControlFamily::Excitation: return 0;
        case EditorControlFamily::Resonance: return 1;
        case EditorControlFamily::Output: return 2;
    }
    return 0;
}

using variasynth::controller::MakeFactoryPerformance;

} // namespace

VariasynthControlEditor::VariasynthControlEditor(
    VariasynthControlProcessor& owner)
    : juce::AudioProcessorEditor(owner), processor_(owner)
{
    setOpaque(true);

    for(uint8_t part = 0U; part < part_select_buttons_.size(); ++part)
    {
        part_select_buttons_[part] = std::make_unique<EditorialButton>(
            "P" + juce::String(static_cast<int>(part + 1U)),
            EditorialButton::Style::Display);
        part_select_buttons_[part]->onClick
            = [this, part] { SelectPart(part); };
        addChildComponent(*part_select_buttons_[part]);

        midi_map_rows_[part] = std::make_unique<MidiMapRow>(part);
        midi_map_rows_[part]->onSelected
            = [this, part] { SelectPart(part); };
        midi_map_rows_[part]->onChannelChanged
            = [this, part](uint8_t channel) {
                  ChangeMidiChannel(part, channel);
              };
        addChildComponent(*midi_map_rows_[part]);
    }

    for(std::size_t index = 0U; index < machine_buttons_.size(); ++index)
    {
        const auto structure = kMachineOrder[index];
        machine_buttons_[index]
            = std::make_unique<MachineChoice>(structure);
        machine_buttons_[index]->onClick
            = [this, structure] { SelectMachine(structure); };
        addAndMakeVisible(*machine_buttons_[index]);
    }

    panic_button_.onClick = [this] { processor_.RequestPanic(); };
    reconnect_button_.onClick
        = [this] { processor_.RequestDeviceStateReconnect(); };
    revert_button_.onClick = [this] { RevertDraft(); };
    apply_button_.onClick = [this] { ApplyDraft(); };
    patch_aperture_.onClick
        = [this] { SetLibraryOpen(!library_open_); };
    patch_page_button_.onClick = [this] {
        SetDisplayPage(DisplayPage::PatchLibrary, true);
    };
    midi_map_page_button_.onClick = [this] {
        SetDisplayPage(DisplayPage::MidiMap, true);
    };
    library_dismiss_area_.onClick
        = [this] { SetLibraryOpen(false); };
    close_library_button_.onClick
        = [this] { SetLibraryOpen(false); };
    close_library_button_.setTitle("Close patch browser");
    factory_collection_button_.onClick = [this] {
        SetLibraryCollection(LibraryCollection::Factory);
    };
    user_collection_button_.onClick = [this] {
        SetLibraryCollection(LibraryCollection::User);
    };
    project_collection_button_.onClick = [this] {
        SetLibraryCollection(LibraryCollection::Project);
    };
    patch_scope_button_.onClick = [this] {
        SetLibraryKind(LibraryArtifactKind::Patch);
    };
    performance_scope_button_.onClick = [this] {
        SetLibraryKind(LibraryArtifactKind::Performance);
    };
    load_library_button_.onClick = [this] {
        LoadSelectedLibraryEntry();
    };
    save_as_button_.onClick = [this] {
        if(library_kind_ == LibraryArtifactKind::Patch)
            SaveCurrentPatch();
        else
            SaveCurrentPerformance();
    };
    overwrite_library_button_.onClick
        = [this] { OverwriteCurrentLibraryEntry(); };
    library_display_.onRowSelected
        = [this](int row) { SelectLibraryRow(row); };
    library_display_.onRowActivated = [this](int row) {
        SelectLibraryRow(row);
        LoadSelectedLibraryEntry();
    };
    addAndMakeVisible(panic_button_);
    addAndMakeVisible(reconnect_button_);
    addAndMakeVisible(revert_button_);
    addAndMakeVisible(apply_button_);
    addAndMakeVisible(patch_aperture_);
    addAndMakeVisible(patch_page_button_);
    addAndMakeVisible(midi_map_page_button_);
    addChildComponent(library_dismiss_area_);
    library_hit_shield_.setInterceptsMouseClicks(true, true);
    addChildComponent(library_hit_shield_);
    addChildComponent(library_display_);
    addChildComponent(close_library_button_);
    addChildComponent(factory_collection_button_);
    addChildComponent(user_collection_button_);
    addChildComponent(project_collection_button_);
    addChildComponent(patch_scope_button_);
    addChildComponent(performance_scope_button_);
    addChildComponent(load_library_button_);
    addChildComponent(save_as_button_);
    addChildComponent(overwrite_library_button_);
    addChildComponent(library_name_editor_);

    library_name_editor_.setTextToShowWhenEmpty(
        "Name this sound", ui::Palette::Sage());
    library_name_editor_.setFont(ui::DisplayFont(14.0f));
    library_name_editor_.setColour(
        juce::TextEditor::backgroundColourId, ui::Palette::DisplayGlass());
    library_name_editor_.setColour(
        juce::TextEditor::textColourId, ui::Palette::DisplaySeaGlass());
    library_name_editor_.setColour(
        juce::TextEditor::outlineColourId, ui::Palette::DisplayCell());
    library_name_editor_.setColour(
        juce::TextEditor::focusedOutlineColourId,
        ui::Palette::DisplayAmber());
    library_name_editor_.setColour(
        juce::TextEditor::highlightColourId,
        ui::Palette::DisplayAmber().withAlpha(0.25f));
    library_name_editor_.setColour(
        juce::TextEditor::highlightedTextColourId,
        ui::Palette::DisplayGlass());
    library_name_editor_.setIndents(10, 2);
    // A name is stored as at most this many UTF-8 bytes. Limiting characters
    // stops the common overrun; a save still reports one that slips through.
    library_name_editor_.setInputRestrictions(static_cast<int>(
        variasynth::controller::kMaximumLibraryNameBytes));
    library_name_editor_.onTextChange = [this] { ClearLibraryNotice(); };

    setSize(kBaseWidth, kBaseHeight);
    paper_texture_ = ui::CreatePaperTexture(kBaseWidth, kBaseHeight);
    InitializeLocalPerformance();
    ResetForSelectedPart(processor_.SelectedPartForUi());
    RefreshLibraryRows();
    SetLibraryOpen(false);
    startTimerHz(8);
}

void VariasynthControlEditor::paint(juce::Graphics& g)
{
    if(paper_texture_.isValid())
        g.drawImage(paper_texture_, getLocalBounds().toFloat());
    else
        g.fillAll(ui::Palette::Paper());

    // Sparse pieces sit in the same directional light field as the cards.
    // Their placement is deterministic and avoids every control hit region.
    ui::DrawTerrazzoFragment(
        g, {612.0f, 150.0f}, 9.0f, 0.28f, ui::Palette::Sage());
    ui::DrawTerrazzoFragment(
        g, {622.0f, 214.0f}, 5.0f, -0.46f, ui::Palette::Ochre());
    ui::DrawTerrazzoFragment(
        g, {1213.0f, 138.0f}, 7.0f, 0.51f, ui::Palette::Sand());
    ui::DrawTerrazzoFragment(
        g, {1221.0f, 250.0f}, 5.0f, -0.18f, ui::Palette::Sage());
    ui::DrawTerrazzoFragment(
        g, {1198.0f, 345.0f}, 13.0f, -0.38f, ui::Palette::Terracotta());
    ui::DrawTerrazzoFragment(
        g, {600.0f, 393.0f}, 7.0f, 0.72f, ui::Palette::Ochre());
    ui::DrawTerrazzoFragment(
        g, {692.0f, 403.0f}, 6.0f, -0.66f, ui::Palette::Sand());
    ui::DrawTerrazzoFragment(
        g, {807.0f, 411.0f}, 4.5f, 0.33f, ui::Palette::Terracotta());
    ui::DrawTerrazzoFragment(
        g, {35.0f, 604.0f}, 12.0f, -0.15f, ui::Palette::Sand());
    ui::DrawTerrazzoFragment(
        g, {423.0f, 506.0f}, 5.5f, 0.18f, ui::Palette::Sage());
    ui::DrawTerrazzoFragment(
        g, {815.0f, 586.0f}, 7.0f, -0.37f, ui::Palette::Ochre());
    ui::DrawTerrazzoFragment(
        g, {1205.0f, 705.0f}, 8.0f, 0.55f, ui::Palette::Indigo());
    ui::DrawTerrazzoFragment(
        g, {401.0f, 729.0f}, 4.5f, -0.22f, ui::Palette::Terracotta());
    ui::DrawTerrazzoFragment(
        g, {794.0f, 741.0f}, 5.0f, 0.60f, ui::Palette::Sage());

    PaintHeader(g);
    if(!library_open_)
    {
        // Paint the compact enclosure in the editor rather than inside the
        // aperture child: a component clips its own cast shadow, which turns
        // a soft rounded shadow into an angular strip at the child bounds.
        ui::DrawDisplayGlass(
            g,
            patch_aperture_.getBounds().toFloat().reduced(3.0f),
            8.0f,
            false);
    }
    PaintHero(g);
    PaintParameterFamilies(g);
    if(library_open_)
        PaintLibrary(g);
    PaintFooter(g);
}

void VariasynthControlEditor::resized()
{
    machine_card_bounds_ = {696.0f, 89.0f, 500.0f, 184.0f};
    patch_aperture_.setBounds(library_open_
                                  ? juce::Rectangle<int>(41, 89, 480, 62)
                                  : juce::Rectangle<int>(44, 89, 480, 104));
    auto choices = machine_card_bounds_.reduced(18.0f);
    choices.removeFromTop(46.0f);
    const float choice_gap = 6.0f;
    const float choice_width
        = (choices.getWidth() - choice_gap * 3.0f) / 4.0f;
    for(auto& button : machine_buttons_)
    {
        button->setBounds(choices.removeFromLeft(choice_width)
                              .toNearestInt());
        choices.removeFromLeft(choice_gap);
    }
    constexpr float card_left = 44.0f;
    constexpr float card_right = 1196.0f;
    constexpr float gutter = 20.0f;
    const float card_width
        = (card_right - card_left - gutter * 2.0f) / 3.0f;
    for(int index = 0; index < 3; ++index)
    {
        family_card_bounds_[static_cast<std::size_t>(index)] = {
            card_left
                + static_cast<float>(index) * (card_width + gutter),
            430.0f,
            card_width,
            310.0f,
        };
    }

    // The hardware-scale aperture grows into a bounded floating display over
    // the parameter surface. It does not reflow or replace the editor below.
    library_card_bounds_ = {41.0f, 89.0f, 480.0f, 320.0f};
    library_dismiss_area_.setBounds(getLocalBounds());
    library_hit_shield_.setBounds(
        library_card_bounds_.toNearestInt());
    // The display's three mode/action keys share one hardware-sized geometry.
    // Their positions remain fixed between the compact and expanded states so
    // opening the display feels like revealing more of one device, not
    // replacing it with a second interface.
    constexpr int display_key_width = 56;
    constexpr int display_key_height = 14;
    patch_page_button_.setBounds(
        53, 99, display_key_width, display_key_height);
    midi_map_page_button_.setBounds(
        115, 99, display_key_width, display_key_height);
    close_library_button_.setBounds(
        453, 99, display_key_width, display_key_height);
    int part_selector_x = 280;
    for(auto& button : part_select_buttons_)
    {
        button->setBounds(part_selector_x, 124, 52, 22);
        part_selector_x += 58;
    }
    int midi_row_y = 143;
    for(auto& row : midi_map_rows_)
    {
        row->setBounds(53, midi_row_y, 456, 42);
        midi_row_y += 47;
    }
    factory_collection_button_.setBounds(53, 154, 72, 22);
    user_collection_button_.setBounds(131, 154, 54, 22);
    project_collection_button_.setBounds(191, 154, 76, 22);
    patch_scope_button_.setBounds(280, 154, 87, 22);
    performance_scope_button_.setBounds(373, 154, 136, 22);
    library_display_.setBounds(53, 182, 456, 139);
    load_library_button_.setBounds(53, 327, 132, 28);
    apply_button_.setBounds(
        display_page_ == DisplayPage::PatchLibrary
            ? juce::Rectangle<int>(191, 327, 124, 28)
            : juce::Rectangle<int>(397, 367, 112, 28));
    library_name_editor_.setBounds(53, 367, 180, 28);
    save_as_button_.setBounds(239, 367, 126, 28);
    overwrite_library_button_.setBounds(371, 367, 138, 28);

    reconnect_button_.setBounds(686, 772, 104, 32);
    panic_button_.setBounds(800, 769, 118, 38);
    revert_button_.setBounds(925, 767, 105, 36);
    PositionParameterControls();

    if(!paper_texture_.isValid()
       || paper_texture_.getWidth() != getWidth()
       || paper_texture_.getHeight() != getHeight())
        paper_texture_ = ui::CreatePaperTexture(getWidth(), getHeight());
}

void VariasynthControlEditor::timerCallback()
{
    const uint8_t selected = processor_.SelectedPartForUi();
    if(selected != selected_part_)
        ResetForSelectedPart(selected);

    // Everything this poll can change on the page. Painting the editor is
    // dozens of blurred shadows, so it is redrawn only when one of these
    // moved, not on every tick of an idle window.
    const auto draft_before = draft_performance_;
    const auto authority_before = authoritative_performance_;
    const auto generation_before = project_performance_generation_;
    const bool flags_before[] = {has_authority_,
                                 update_pending_,
                                 draft_dirty_,
                                 performance_proposal_,
                                 part_sequence_active_};
    PollProjectPerformance();
    PollDeviceAuthority();
    SetEditorEnabledState();
    const bool flags_after[] = {has_authority_,
                                update_pending_,
                                draft_dirty_,
                                performance_proposal_,
                                part_sequence_active_};
    const auto device_status = processor_.DeviceStateStatusText();
    const bool changed
        = !std::equal(std::begin(flags_before),
                      std::end(flags_before),
                      std::begin(flags_after))
          || device_status != shown_device_status_
          || generation_before != project_performance_generation_
          || !variasynth::controller::SameEditorPerformance(
              draft_before, draft_performance_)
          || !variasynth::controller::SameEditorPerformance(
              authority_before, authoritative_performance_);
    shown_device_status_ = device_status;
    if(changed)
        repaint();
}

void VariasynthControlEditor::SelectPart(uint8_t part)
{
    if(part >= 4U)
        return;
    processor_.SelectPartForUi(part);
    ResetForSelectedPart(part);
}

void VariasynthControlEditor::ChangeMidiChannel(uint8_t part,
                                                uint8_t midi_channel)
{
    if(update_pending_ || part >= 4U || midi_channel >= 16U
       || draft_performance_.midi_channels[part] == midi_channel)
        return;
    if(part != selected_part_)
        SelectPart(part);
    draft_performance_.midi_channels[part] = midi_channel;
    performance_proposal_
        = !variasynth::controller::SameEditorPerformance(
            draft_performance_, authoritative_performance_);
    performance_identifier_.clear();
    PublishProjectPerformance();
    SyncControlsFromDraft();
    SetEditorEnabledState();
    UpdatePatchAperture();
    repaint();
}

void VariasynthControlEditor::ResetForSelectedPart(uint8_t part)
{
    selected_part_ = juce::jmin<uint8_t>(part, 3U);
    draft_dirty_ = !variasynth::controller::SameEditorProgram(
        DraftProgram(), AuthoritativeProgram());
    RebuildParameterControls();
    SyncControlsFromDraft();
    UpdatePatchAperture();
    SetEditorEnabledState();
    repaint();
}

void VariasynthControlEditor::RebuildParameterControls()
{
    parameter_sliders_.clear();
    const auto append = [this](variasynth::controller::EditorControlList list) {
        for(std::size_t index = 0U; index < list.size; ++index)
        {
            const auto id = list.data[index];
            auto slider = std::make_unique<ParameterSlider>(id);
            slider->onValueChange = [this, id, raw = slider.get()] {
                if(!syncing_controls_)
                    ChangeControl(id, raw->getValue());
            };
            addAndMakeVisible(*slider);
            slider->setVisible(true);
            parameter_sliders_.push_back(std::move(slider));
        }
    };
    append(variasynth::controller::MachineEditorControls(
        DraftProgram().structure_id));
    append(variasynth::controller::CommonEditorControls());
    PositionParameterControls();
    if(library_open_)
        RaiseLibraryOverlay();
}

void VariasynthControlEditor::PositionParameterControls()
{
    for(int family_index = 0; family_index < 3; ++family_index)
    {
        std::vector<ParameterSlider*> family;
        for(auto& slider : parameter_sliders_)
        {
            if(FamilyIndex(slider->Family()) == family_index)
                family.push_back(slider.get());
        }
        if(family.empty())
            continue;

        auto area = family_card_bounds_[static_cast<std::size_t>(family_index)]
                        .reduced(22.0f);
        // Dense five-row families still need a true text band above each
        // lane. The former 68-pixel card header forced the value baseline
        // into the track even though the handle itself remained in bounds.
        area.removeFromTop(56.0f);
        area.removeFromBottom(5.0f);

        const bool two_columns
            = family_index == FamilyIndex(EditorControlFamily::Output);
        const int columns = two_columns ? 2 : 1;
        const int rows = static_cast<int>(
            (family.size() + static_cast<std::size_t>(columns) - 1U)
            / static_cast<std::size_t>(columns));
        const float column_gap = two_columns ? 18.0f : 0.0f;
        const float row_gap = 4.0f;
        const float width
            = (area.getWidth()
               - column_gap * static_cast<float>(columns - 1))
              / static_cast<float>(columns);
        const float height
            = (area.getHeight()
               - row_gap * static_cast<float>(rows - 1))
              / static_cast<float>(rows);
        for(std::size_t index = 0U; index < family.size(); ++index)
        {
            const int column = two_columns
                                   ? static_cast<int>(index)
                                         / rows
                                   : 0;
            const int row = two_columns
                                ? static_cast<int>(index) % rows
                                : static_cast<int>(index);
            family[index]->setBounds(
                juce::Rectangle<float>(area.getX()
                                           + static_cast<float>(column)
                                                 * (width + column_gap),
                                       area.getY()
                                           + static_cast<float>(row)
                                                 * (height + row_gap),
                                       width,
                                       height)
                    .toNearestInt());
        }
    }
}

void VariasynthControlEditor::SyncControlsFromDraft()
{
    syncing_controls_ = true;
    for(auto& slider : parameter_sliders_)
    {
        float value = 0.0f;
        if(variasynth::controller::ReadEditorControl(
               DraftProgram(), slider->ControlId(), &value))
            slider->setValue(value, juce::dontSendNotification);
    }
    syncing_controls_ = false;

    for(auto& button : machine_buttons_)
        button->setToggleState(button->Structure()
                                   == DraftProgram().structure_id,
                               juce::dontSendNotification);
    for(uint8_t part = 0U; part < midi_map_rows_.size(); ++part)
    {
        juce::String patch_name = "UNSAVED";
        if(!patch_identifiers_[part].empty())
        {
            if(const auto* entry
               = library_.FindByIdentifier(patch_identifiers_[part]);
               entry != nullptr)
            {
                patch_name = juce::String::fromUTF8(
                    entry->artifact.name.data(),
                    static_cast<int>(entry->artifact.name.size()));
            }
        }
        midi_map_rows_[part]->SetContent(
            draft_performance_.midi_channels[part],
            draft_performance_.programs[part].structure_id,
            patch_name,
            part == selected_part_);
        part_select_buttons_[part]->setToggleState(
            part == selected_part_, juce::dontSendNotification);
    }
    patch_page_button_.setToggleState(
        display_page_ == DisplayPage::PatchLibrary,
        juce::dontSendNotification);
    midi_map_page_button_.setToggleState(
        display_page_ == DisplayPage::MidiMap,
        juce::dontSendNotification);
}

void VariasynthControlEditor::SetEditorEnabledState()
{
    // The complete editor remains useful as a local design preview when the
    // device return path is unavailable. Only Apply requires authoritative
    // state; reconnect always replaces a preview draft with device truth.
    const bool interactive = !update_pending_;
    for(auto& button : part_select_buttons_)
        button->setEnabled(interactive);
    for(auto& row : midi_map_rows_)
        row->setEnabled(interactive);
    for(auto& slider : parameter_sliders_)
        slider->setEnabled(interactive && !library_open_);
    for(auto& button : machine_buttons_)
    {
        button->setVisible(true);
        button->setEnabled(interactive && !library_open_);
    }
    revert_button_.setEnabled(
        interactive && (draft_dirty_ || performance_proposal_));
    apply_button_.setButtonText("Apply");
    // Apply delivers every unapplied change, so it is offered whenever any
    // Part differs from the device, not only the Part on screen.
    apply_button_.setEnabled(
        has_authority_ && interactive && AnyUnappliedDifference());
    reconnect_button_.setEnabled(processor_.HasStandaloneStateTransport()
                                  && !update_pending_);
    save_as_button_.setEnabled(interactive);
    overwrite_library_button_.setEnabled(
        interactive && CurrentLibraryArtifactWritableForScope()
        && CurrentLibraryArtifactDrifted());
    load_library_button_.setEnabled(
        interactive && !visible_library_entries_.empty());
    UpdatePatchAperture();
}

void VariasynthControlEditor::SelectMachine(StructureId structure)
{
    if(update_pending_ || structure == DraftProgram().structure_id)
        return;
    if(variasynth::controller::SetEditorStructure(
           &DraftProgram(), structure))
    {
        draft_dirty_ = !variasynth::controller::SameEditorProgram(
            DraftProgram(), AuthoritativeProgram());
        PublishProjectPerformance();
        RebuildParameterControls();
        SyncControlsFromDraft();
        SetEditorEnabledState();
        repaint();
    }
}

void VariasynthControlEditor::ChangeControl(
    variasynth::controller::EditorControlId id,
    double value)
{
    if(update_pending_)
        return;
    if(variasynth::controller::WriteEditorControl(
           &DraftProgram(), id, value))
    {
        draft_dirty_ = !variasynth::controller::SameEditorProgram(
            DraftProgram(), AuthoritativeProgram());
        PublishProjectPerformance();
        SyncControlsFromDraft();
        SetEditorEnabledState();
        repaint();
    }
}

void VariasynthControlEditor::RevertDraft()
{
    if(update_pending_)
        return;
    bool rematched_complete_performance = false;
    const bool structure_changed
        = DraftProgram().structure_id != AuthoritativeProgram().structure_id;
    if(performance_proposal_)
    {
        draft_performance_ = authoritative_performance_;
        performance_proposal_ = false;
        performance_identifier_.clear();
        for(uint8_t part = 0U; part < 4U; ++part)
            MatchLibraryIdentityForPart(part);
        rematched_complete_performance = true;
    }
    DraftProgram() = AuthoritativeProgram();
    draft_dirty_ = false;
    if(!rematched_complete_performance
       && performance_identifier_.empty())
    {
        const auto* loaded = CurrentLibraryEntry();
        if(loaded == nullptr
           || loaded->artifact.kind != LibraryArtifactKind::Patch
           || !variasynth::controller::SameEditorProgram(
               loaded->artifact.program, DraftProgram()))
            MatchLibraryIdentityForPart(selected_part_);
    }
    PublishProjectPerformance();
    if(structure_changed)
        RebuildParameterControls();
    SyncControlsFromDraft();
    SetEditorEnabledState();
    repaint();
}

void VariasynthControlEditor::ApplyDraft()
{
    if(!has_authority_ || update_pending_ || !AnyUnappliedDifference())
        return;
    if(SendNextApplyStep())
    {
        SetEditorEnabledState();
        repaint();
    }
}

bool VariasynthControlEditor::AnyUnappliedDifference() const
{
    return !variasynth::controller::SameEditorPerformance(
        draft_performance_, authoritative_performance_);
}

bool VariasynthControlEditor::SendNextApplyStep()
{
    using variasynth::controller::ApplyStepKind;
    const auto step = variasynth::controller::NextApplyStep(
        draft_performance_, authoritative_performance_,
        performance_proposal_);
    bool requested = false;
    part_sequence_active_ = false;
    if(step.kind == ApplyStepKind::Performance)
    {
        requested = processor_.RequestPerformanceForUi(draft_performance_);
    }
    else if(step.kind == ApplyStepKind::Program)
    {
        requested = processor_.RequestProgramForUi(
            step.part, draft_performance_.programs[step.part]);
        part_sequence_active_ = requested;
        sequence_part_ = step.part;
    }
    if(requested)
        update_pending_ = true;
    return requested;
}

void VariasynthControlEditor::PollDeviceAuthority()
{
    variasynth::PerformanceState incoming;
    if(!processor_.ReadPerformanceForUi(&incoming))
    {
        const bool transaction_still_active
            = update_pending_
              && processor_.DeviceStateTransactionActiveForUi();
        if((has_authority_ && !update_pending_)
           || (update_pending_ && !transaction_still_active))
        {
            has_authority_ = false;
            update_pending_ = false;
            part_sequence_active_ = false;
            // Preserve the complete last visible proposal as an explicitly
            // local preview. Reconnect will replace it with device truth.
            authoritative_performance_ = draft_performance_;
            draft_dirty_ = false;
            performance_proposal_ = false;
        }
        return;
    }

    if(!has_authority_
       || !variasynth::controller::SameEditorPerformance(
           incoming, authoritative_performance_))
    {
        const bool acknowledged_update = update_pending_;
        const bool structure_changed
            = incoming.programs[selected_part_].structure_id
              != DraftProgram().structure_id;
        authoritative_performance_ = incoming;
        has_authority_ = true;
        update_pending_ = false;
        if(acknowledged_update && part_sequence_active_)
        {
            // One Part of a several-Part Apply has landed. Adopting the
            // device's reply as the draft here would discard the edits on
            // the Parts not yet sent, so the draft is kept and the next
            // changed Part goes out. If the Part just sent did not take,
            // the sequence stops and device truth wins below.
            const bool landed
                = variasynth::controller::SameEditorProgram(
                    draft_performance_.programs[sequence_part_],
                    incoming.programs[sequence_part_]);
            part_sequence_active_ = false;
            if(landed && AnyUnappliedDifference())
            {
                SendNextApplyStep();
                draft_dirty_
                    = !variasynth::controller::SameEditorProgram(
                        DraftProgram(), AuthoritativeProgram());
                PublishProjectPerformance();
                SyncControlsFromDraft();
                return;
            }
        }
        draft_performance_ = incoming;
        draft_dirty_ = false;
        performance_proposal_ = false;
        if(!acknowledged_update)
        {
            // A reconnect or unsolicited authoritative state has no durable
            // library identity attached. An acknowledgement of our own Apply
            // does: keep that identity so synchronization does not masquerade
            // as loading a different preset.
            performance_identifier_.clear();
            for(uint8_t part = 0U; part < 4U; ++part)
                MatchLibraryIdentityForPart(part);
        }
        PublishProjectPerformance();
        if(structure_changed)
            RebuildParameterControls();
        SyncControlsFromDraft();
    }
    else if(update_pending_)
    {
        // A complete reconciliation can legitimately return the old state
        // after an interrupted or rejected transaction. Device truth wins.
        draft_performance_ = incoming;
        draft_dirty_ = false;
        performance_proposal_ = false;
        performance_identifier_.clear();
        update_pending_ = false;
        part_sequence_active_ = false;
        for(uint8_t part = 0U; part < 4U; ++part)
            MatchLibraryIdentityForPart(part);
        PublishProjectPerformance();
        SyncControlsFromDraft();
    }
}

void VariasynthControlEditor::PollProjectPerformance()
{
    const uint64_t generation
        = processor_.ProjectPerformanceGenerationForUi();
    if(generation == project_performance_generation_
       || has_authority_ || update_pending_)
        return;

    variasynth::PerformanceState incoming;
    if(!processor_.ReadProjectPerformanceForUi(&incoming))
        return;
    const bool structure_changed
        = incoming.programs[selected_part_].structure_id
          != DraftProgram().structure_id;
    authoritative_performance_ = incoming;
    draft_performance_ = incoming;
    draft_dirty_ = false;
    performance_proposal_ = false;
    performance_identifier_.clear();
    project_performance_generation_ = generation;
    for(uint8_t part = 0U; part < 4U; ++part)
        MatchLibraryIdentityForPart(part);
    library_.SetProjectPerformance(
        "Current Project", draft_performance_);
    if(structure_changed)
        RebuildParameterControls();
    SyncControlsFromDraft();
    RefreshLibraryRows();
    UpdatePatchAperture();
}

void VariasynthControlEditor::PublishProjectPerformance()
{
    if(!processor_.StoreProjectPerformanceForUi(draft_performance_))
        return;
    project_performance_generation_
        = processor_.ProjectPerformanceGenerationForUi();
    library_.SetProjectPerformance(
        "Current Project", draft_performance_);
    if(library_open_
       && library_collection_ == LibraryCollection::Project)
        RefreshLibraryRows();
}

variasynth::Program& VariasynthControlEditor::DraftProgram()
{
    return draft_performance_.programs[selected_part_];
}

const variasynth::Program& VariasynthControlEditor::DraftProgram() const
{
    return draft_performance_.programs[selected_part_];
}

const variasynth::Program&
VariasynthControlEditor::AuthoritativeProgram() const
{
    return authoritative_performance_.programs[selected_part_];
}

void VariasynthControlEditor::InitializeLocalPerformance()
{
    if(!processor_.ReadProjectPerformanceForUi(
           &authoritative_performance_))
        authoritative_performance_ = MakeFactoryPerformance();
    draft_performance_ = authoritative_performance_;
    processor_.StoreProjectPerformanceForUi(draft_performance_);
    project_performance_generation_
        = processor_.ProjectPerformanceGenerationForUi();
    for(uint8_t part = 0U; part < 4U; ++part)
        MatchLibraryIdentityForPart(part);
    library_.SetProjectPerformance(
        "Current Project", draft_performance_);
}

void VariasynthControlEditor::MatchLibraryIdentityForPart(uint8_t part)
{
    if(part >= 4U)
        return;
    patch_identifiers_[part].clear();
    const LibraryCollection collections[] = {
        LibraryCollection::Factory,
        LibraryCollection::User,
        LibraryCollection::Project,
    };
    for(const auto collection : collections)
    {
        const auto entries = library_.Find(
            collection, LibraryArtifactKind::Patch);
        for(const auto* entry : entries)
        {
            if(entry != nullptr
               && variasynth::controller::SameEditorProgram(
                   entry->artifact.program,
                   draft_performance_.programs[part]))
            {
                patch_identifiers_[part] = entry->artifact.identifier;
                return;
            }
        }
    }
}

const VariasynthControlEditor::LibraryEntry*
VariasynthControlEditor::CurrentLibraryEntry() const
{
    if(!performance_identifier_.empty())
        return library_.FindByIdentifier(performance_identifier_);
    if(selected_part_ < patch_identifiers_.size())
        return library_.FindByIdentifier(
            patch_identifiers_[selected_part_]);
    return nullptr;
}

bool VariasynthControlEditor::CurrentLibraryArtifactIsPerformance() const
{
    if(const auto* entry = CurrentLibraryEntry(); entry != nullptr)
        return entry->artifact.kind
               == LibraryArtifactKind::Performance;
    return !performance_identifier_.empty() || performance_proposal_;
}

bool VariasynthControlEditor::CurrentLibraryArtifactDrifted() const
{
    const auto* entry = CurrentLibraryEntry();
    if(entry == nullptr)
        return false;
    if(entry->artifact.kind == LibraryArtifactKind::Performance)
    {
        return !variasynth::controller::SameEditorPerformance(
            entry->artifact.performance, draft_performance_);
    }
    return !variasynth::controller::SameEditorProgram(
        entry->artifact.program, DraftProgram());
}

bool VariasynthControlEditor::CurrentLibraryArtifactWritableForScope() const
{
    const auto* entry = CurrentLibraryEntry();
    return entry != nullptr
           && entry->collection == LibraryCollection::User
           && !entry->read_only
           && entry->artifact.kind == library_kind_;
}

juce::String VariasynthControlEditor::CollectionName(
    LibraryCollection collection)
{
    switch(collection)
    {
        case LibraryCollection::Factory: return "FACTORY";
        case LibraryCollection::User: return "USER";
        case LibraryCollection::Project: return "PROJECT";
    }
    return "LIBRARY";
}

juce::String VariasynthControlEditor::CurrentCollectionName() const
{
    if(const auto* entry = CurrentLibraryEntry(); entry != nullptr)
        return CollectionName(entry->collection);
    return draft_dirty_ || performance_proposal_ ? "EDITED" : "LOCAL";
}

juce::String VariasynthControlEditor::CurrentPatchName() const
{
    if(const auto* entry = CurrentLibraryEntry(); entry != nullptr)
        return juce::String::fromUTF8(
            entry->artifact.name.data(),
            static_cast<int>(entry->artifact.name.size()));
    return performance_proposal_ ? "Unsaved Performance"
                                 : "Unsaved Patch";
}

void VariasynthControlEditor::UpdatePatchAperture()
{
    if(selected_part_ >= 4U)
        return;
    const juce::String state
        = update_pending_ ? "UPDATING"
          : draft_dirty_ || performance_proposal_ ? "EDITED"
          : has_authority_ ? "SYNCED"
                           : "LOCAL";
    patch_aperture_.SetContent(
        CurrentCollectionName(),
        CurrentLibraryArtifactIsPerformance() ? "PERFORMANCE"
                                              : "PATCH",
        CurrentPatchName(),
        variasynth::controller::EditorStructureName(
            DraftProgram().structure_id),
        static_cast<int>(selected_part_ + 1U),
        state,
        CurrentLibraryArtifactDrifted(),
        library_open_);
    std::array<uint8_t, 4> channels = {};
    std::array<StructureId, 4> machines = {};
    for(uint8_t part = 0U; part < 4U; ++part)
    {
        channels[part] = draft_performance_.midi_channels[part];
        machines[part]
            = draft_performance_.programs[part].structure_id;
    }
    patch_aperture_.SetMidiMap(
        channels,
        machines,
        display_page_ == DisplayPage::MidiMap);
}

void VariasynthControlEditor::SetLibraryOpen(bool open)
{
    library_open_ = open;
    if(!open)
        library_notice_.clear();
    const bool patch_open
        = open && display_page_ == DisplayPage::PatchLibrary;
    const bool midi_open
        = open && display_page_ == DisplayPage::MidiMap;
    library_dismiss_area_.setVisible(open);
    library_hit_shield_.setVisible(open);
    // Patch and MIDI Map are persistent soft pages of the instrument display,
    // not global header controls. They remain reachable in the compact state;
    // choosing either page expands that same display into its working surface.
    patch_page_button_.setVisible(true);
    midi_map_page_button_.setVisible(true);
    library_display_.setVisible(patch_open);
    close_library_button_.setVisible(open);
    apply_button_.setVisible(open);
    factory_collection_button_.setVisible(patch_open);
    user_collection_button_.setVisible(patch_open);
    project_collection_button_.setVisible(patch_open);
    patch_scope_button_.setVisible(patch_open);
    performance_scope_button_.setVisible(patch_open);
    load_library_button_.setVisible(patch_open);
    save_as_button_.setVisible(patch_open);
    overwrite_library_button_.setVisible(patch_open);
    library_name_editor_.setVisible(patch_open);
    for(auto& button : part_select_buttons_)
        button->setVisible(patch_open);
    for(auto& row : midi_map_rows_)
        row->setVisible(midi_open);
    if(patch_open)
        RefreshLibraryRows();
    resized();
    SetEditorEnabledState();
    if(open)
        RaiseLibraryOverlay();
    UpdatePatchAperture();
    repaint();
}

void VariasynthControlEditor::SetDisplayPage(DisplayPage page, bool open)
{
    display_page_ = page;
    SetLibraryOpen(open);
    SyncControlsFromDraft();
}

void VariasynthControlEditor::RaiseLibraryOverlay()
{
    // This full-editor transparent button consumes the first outside click.
    // The card shield and every browser control are then raised above it, so
    // interaction inside the display remains local to the display.
    library_dismiss_area_.toFront(false);
    library_hit_shield_.toFront(false);
    patch_aperture_.toFront(false);
    patch_page_button_.toFront(false);
    midi_map_page_button_.toFront(false);
    factory_collection_button_.toFront(false);
    user_collection_button_.toFront(false);
    project_collection_button_.toFront(false);
    patch_scope_button_.toFront(false);
    performance_scope_button_.toFront(false);
    library_display_.toFront(false);
    library_name_editor_.toFront(false);
    load_library_button_.toFront(false);
    save_as_button_.toFront(false);
    overwrite_library_button_.toFront(false);
    apply_button_.toFront(false);
    for(auto& button : part_select_buttons_)
        button->toFront(false);
    for(auto& row : midi_map_rows_)
        row->toFront(false);
    close_library_button_.toFront(false);
}

void VariasynthControlEditor::SetLibraryCollection(
    LibraryCollection collection)
{
    library_collection_ = collection;
    if(collection == LibraryCollection::User)
        library_.ReloadUser();
    selected_library_row_ = 0;
    RefreshLibraryRows();
}

void VariasynthControlEditor::SetLibraryKind(
    LibraryArtifactKind kind)
{
    library_kind_ = kind;
    selected_library_row_ = 0;
    RefreshLibraryRows();
}

void VariasynthControlEditor::RefreshLibraryRows()
{
    visible_library_entries_ = library_.Find(
        library_collection_, library_kind_);
    const std::string& current_identifier
        = library_kind_ == LibraryArtifactKind::Patch
              ? patch_identifiers_[selected_part_]
              : performance_identifier_;
    for(std::size_t index = 0U;
        index < visible_library_entries_.size();
        ++index)
    {
        if(visible_library_entries_[index] != nullptr
           && visible_library_entries_[index]->artifact.identifier
                  == current_identifier)
        {
            selected_library_row_ = static_cast<int>(index);
            break;
        }
    }
    if(visible_library_entries_.empty())
        selected_library_row_ = -1;
    else
        selected_library_row_ = juce::jlimit(
            0,
            static_cast<int>(visible_library_entries_.size()) - 1,
            selected_library_row_);

    std::vector<LibraryDisplay::Row> rows;
    rows.reserve(visible_library_entries_.size());
    for(std::size_t index = 0U;
        index < visible_library_entries_.size();
        ++index)
    {
        const auto* entry = visible_library_entries_[index];
        if(entry == nullptr)
            continue;
        LibraryDisplay::Row row;
        row.number = juce::String(static_cast<int>(index + 1U))
                         .paddedLeft('0', 2);
        row.name = juce::String::fromUTF8(
            entry->artifact.name.data(),
            static_cast<int>(entry->artifact.name.size()));
        row.detail
            = library_kind_ == LibraryArtifactKind::Patch
                  ? juce::String(
                      variasynth::controller::EditorStructureName(
                          entry->artifact.program.structure_id))
                  : juce::String("4 PARTS");
        row.source = CollectionName(library_collection_)
                     + (entry->read_only ? " / READ ONLY"
                                         : " / SAVED FILE");
        row.action
            = library_kind_ == LibraryArtifactKind::Patch
                  ? "TO PART "
                        + juce::String(static_cast<int>(selected_part_ + 1U))
                  : juce::String("4 PARTS + MIDI");
        row.selected = static_cast<int>(index) == selected_library_row_;
        rows.push_back(row);
    }
    const auto kind_name
        = library_kind_ == LibraryArtifactKind::Patch
              ? juce::String("PATCHES")
              : juce::String("PERFORMANCES");
    library_display_.SetRows(
        std::move(rows),
        CollectionName(library_collection_) + " / " + kind_name,
        library_collection_ == LibraryCollection::User
            ? "NO USER " + kind_name
            : "NO " + kind_name);

    factory_collection_button_.setToggleState(
        library_collection_ == LibraryCollection::Factory,
        juce::dontSendNotification);
    user_collection_button_.setToggleState(
        library_collection_ == LibraryCollection::User,
        juce::dontSendNotification);
    project_collection_button_.setToggleState(
        library_collection_ == LibraryCollection::Project,
        juce::dontSendNotification);
    patch_scope_button_.setToggleState(
        library_kind_ == LibraryArtifactKind::Patch,
        juce::dontSendNotification);
    performance_scope_button_.setToggleState(
        library_kind_ == LibraryArtifactKind::Performance,
        juce::dontSendNotification);
    load_library_button_.setButtonText(
        library_kind_ == LibraryArtifactKind::Patch
            ? "Load Patch"
            : "Load Performance");
    const bool patch_open
        = library_open_ && display_page_ == DisplayPage::PatchLibrary;
    save_as_button_.setVisible(patch_open);
    overwrite_library_button_.setVisible(patch_open);
    library_name_editor_.setTextToShowWhenEmpty(
        library_kind_ == LibraryArtifactKind::Patch
            ? "Name this Patch"
            : "Name this Performance",
        ui::Palette::DisplaySeaGlass().withAlpha(0.52f));
    load_library_button_.setEnabled(!visible_library_entries_.empty()
                                     && !update_pending_);
    save_as_button_.setEnabled(!update_pending_);
    overwrite_library_button_.setEnabled(
        !update_pending_ && CurrentLibraryArtifactWritableForScope()
        && CurrentLibraryArtifactDrifted());
}

void VariasynthControlEditor::SelectLibraryRow(int row)
{
    if(row < 0 || row >= static_cast<int>(visible_library_entries_.size()))
        return;
    selected_library_row_ = row;
    ClearLibraryNotice();
    const auto* entry = visible_library_entries_[static_cast<std::size_t>(row)];
    if(entry != nullptr)
    {
        const auto name = juce::String::fromUTF8(
            entry->artifact.name.data(),
            static_cast<int>(entry->artifact.name.size()));
        library_name_editor_.setText(name + " Copy", false);
    }
}

void VariasynthControlEditor::LoadSelectedLibraryEntry()
{
    if(update_pending_ || selected_library_row_ < 0
       || selected_library_row_
              >= static_cast<int>(visible_library_entries_.size()))
        return;
    const auto* entry = visible_library_entries_[
        static_cast<std::size_t>(selected_library_row_)];
    if(entry == nullptr)
        return;

    ClearLibraryNotice();
    const auto old_structure = DraftProgram().structure_id;
    if(entry->artifact.kind == LibraryArtifactKind::Patch)
    {
        // A Patch replaces only the selected Part's Program. Preserve the
        // complete working Performance around it, including unapplied MIDI
        // channel assignments and edits on the other three Parts.
        performance_identifier_.clear();
        DraftProgram() = entry->artifact.program;
        patch_identifiers_[selected_part_] = entry->artifact.identifier;
        draft_dirty_ = !variasynth::controller::SameEditorProgram(
            DraftProgram(), AuthoritativeProgram());
    }
    else
    {
        draft_performance_ = entry->artifact.performance;
        performance_identifier_ = entry->artifact.identifier;
        performance_proposal_
            = !variasynth::controller::SameEditorPerformance(
                draft_performance_, authoritative_performance_);
        for(uint8_t part = 0U; part < 4U; ++part)
            MatchLibraryIdentityForPart(part);
        draft_dirty_ = !variasynth::controller::SameEditorProgram(
            DraftProgram(), AuthoritativeProgram());
    }
    PublishProjectPerformance();
    if(old_structure != DraftProgram().structure_id)
        RebuildParameterControls();
    SyncControlsFromDraft();
    SetEditorEnabledState();
    UpdatePatchAperture();
    repaint();
}

void VariasynthControlEditor::SaveCurrentPatch()
{
    auto name = library_name_editor_.getText().trim();
    if(name.isEmpty())
        name = CurrentPatchName() + " Copy";
    const auto result = library_.SaveUserPatch(
        name.toStdString(), DraftProgram());
    if(!ReportLibraryResult(result.status))
        return;
    performance_identifier_.clear();
    patch_identifiers_[selected_part_] = result.identifier;
    library_collection_ = LibraryCollection::User;
    library_kind_ = LibraryArtifactKind::Patch;
    library_name_editor_.clear();
    RefreshLibraryRows();
    SetEditorEnabledState();
    repaint();
}

void VariasynthControlEditor::SaveCurrentPerformance()
{
    auto name = library_name_editor_.getText().trim();
    if(name.isEmpty())
        name = "Performance Copy";
    const auto result = library_.SaveUserPerformance(
        name.toStdString(), draft_performance_);
    if(!ReportLibraryResult(result.status))
        return;
    performance_identifier_ = result.identifier;
    library_collection_ = LibraryCollection::User;
    library_kind_ = LibraryArtifactKind::Performance;
    library_name_editor_.clear();
    RefreshLibraryRows();
    SetEditorEnabledState();
    repaint();
}

void VariasynthControlEditor::OverwriteCurrentLibraryEntry()
{
    if(update_pending_ || !CurrentLibraryArtifactWritableForScope()
       || !CurrentLibraryArtifactDrifted())
        return;
    const auto* entry = CurrentLibraryEntry();
    if(entry == nullptr)
        return;
    const auto identifier = entry->artifact.identifier;
    const auto kind = entry->artifact.kind;
    const auto result
        = kind == LibraryArtifactKind::Patch
              ? library_.OverwriteUserPatch(identifier, DraftProgram())
              : library_.OverwriteUserPerformance(identifier,
                                                  draft_performance_);
    if(!ReportLibraryResult(result.status))
        return;

    if(kind == LibraryArtifactKind::Patch)
    {
        performance_identifier_.clear();
        patch_identifiers_[selected_part_] = result.identifier;
    }
    else
    {
        performance_identifier_ = result.identifier;
    }
    library_collection_ = LibraryCollection::User;
    library_kind_ = kind;
    library_name_editor_.clear();
    RefreshLibraryRows();
    SetEditorEnabledState();
    repaint();
}

bool VariasynthControlEditor::ReportLibraryResult(
    variasynth::controller::LibraryStoreStatus status)
{
    using Status = variasynth::controller::LibraryStoreStatus;
    // A save that did nothing must say so; a silent return reads as success.
    switch(status)
    {
        case Status::Ok: library_notice_.clear(); break;
        case Status::InvalidArtifact:
            library_notice_ = "NOT SAVED / NAME TOO LONG OR INVALID";
            break;
        case Status::NotWritable:
            library_notice_ = "NOT SAVED / ENTRY IS READ-ONLY";
            break;
        case Status::DirectoryError:
            library_notice_ = "NOT SAVED / LIBRARY FOLDER UNAVAILABLE";
            break;
        case Status::WriteError:
            library_notice_ = "NOT SAVED / FILE WRITE FAILED";
            break;
        case Status::VerificationError:
            library_notice_ = "NOT SAVED / FILE FAILED VERIFICATION";
            break;
    }
    if(status != Status::Ok)
        repaint();
    return status == Status::Ok;
}

void VariasynthControlEditor::ClearLibraryNotice()
{
    if(library_notice_.isEmpty())
        return;
    library_notice_.clear();
    repaint();
}

void VariasynthControlEditor::PaintHeader(juce::Graphics& g)
{
    g.setColour(ui::Palette::Forest());
    g.drawLine(0.0f, 71.5f, static_cast<float>(getWidth()), 71.5f, 1.1f);

    juce::Path mark;
    mark.addEllipse(44.0f, 19.0f, 34.0f, 34.0f);
    g.setColour(ui::Palette::Forest().withAlpha(0.10f));
    g.fillPath(mark);
    g.setColour(ui::Palette::Forest());
    g.strokePath(mark, juce::PathStrokeType(1.2f));
    for(int index = 0; index < 3; ++index)
    {
        const float y = 27.0f + static_cast<float>(index) * 8.0f;
        g.drawLine(51.0f,
                   y,
                   70.0f,
                   y + static_cast<float>(index - 1) * 3.0f,
                   1.3f);
    }

    g.setFont(ui::DisplayFont(20.0f, true));
    g.drawText("VARIASYNTH",
               juce::Rectangle<float>(91.0f, 16.0f, 180.0f, 25.0f),
               juce::Justification::centredLeft);
    g.setFont(ui::LabelFont(10.0f, true));
    g.setColour(ui::Palette::BodyInk());
    g.drawText("FOUR-PART MELODY MACHINE",
               juce::Rectangle<float>(92.0f, 40.0f, 230.0f, 16.0f),
               juce::Justification::centredLeft);

}

void VariasynthControlEditor::PaintHero(juce::Graphics& g)
{
    const auto structure = DraftProgram().structure_id;
    g.setColour(ui::Palette::Indigo());
    g.setFont(ui::LabelFont(12.0f, true));
    const juce::String context
        = "MACHINE  /  "
          + juce::String(
                variasynth::controller::EditorStructureName(structure))
                .toUpperCase()
          + "  /  "
          + variasynth::controller::EditorStructureEyebrow(structure);
    g.drawText(context,
               juce::Rectangle<float>(44.0f, 207.0f, 500.0f, 20.0f),
               juce::Justification::centredLeft);
    g.setColour(ui::Palette::Terracotta());
    g.fillRect(44.0f, 234.0f, 74.0f, 2.0f);

    g.setColour(ui::Palette::Forest());
    g.setFont(ui::DisplayFont(36.0f, true));
    g.drawFittedText(variasynth::controller::EditorStructureStatement(
                     structure),
                     juce::Rectangle<int>(44, 247, 550, 50),
                     juce::Justification::topLeft,
                     2,
                     0.72f);
    g.setColour(ui::Palette::BodyInk());
    g.setFont(ui::DisplayFont(15.5f));
    g.drawFittedText(variasynth::controller::EditorStructureDescription(
                         structure),
                     juce::Rectangle<int>(44, 305, 548, 40),
                     juce::Justification::topLeft,
                     2,
                     0.78f);
    ui::DrawMaterialCard(
        g, machine_card_bounds_, 17.0f, true, ui::Palette::Card());
    g.setColour(ui::Palette::Forest());
    g.setFont(ui::LabelFont(12.0f, true));
    g.drawText("MACHINES",
               juce::Rectangle<float>(machine_card_bounds_.getX() + 26.0f,
                                      machine_card_bounds_.getY() + 18.0f,
                                      250.0f,
                                      19.0f),
               juce::Justification::centredLeft);
    g.setColour(ui::Palette::BodyInk());
    g.setFont(ui::DisplayFont(12.5f));
    g.drawText(
        "Select the sound-generating Machine assigned to Part "
            + juce::String(static_cast<int>(selected_part_ + 1U)) + ".",
        juce::Rectangle<float>(machine_card_bounds_.getX() + 26.0f,
                               machine_card_bounds_.getY() + 40.0f,
                               450.0f,
                               18.0f),
        juce::Justification::centredLeft);
}

void VariasynthControlEditor::PaintParameterFamilies(juce::Graphics& g)
{
    g.setColour(ui::Palette::Indigo());
    g.setFont(ui::LabelFont(12.0f, true));
    g.drawText("PARAMETER FAMILIES",
               juce::Rectangle<float>(44.0f, 367.0f, 220.0f, 20.0f),
               juce::Justification::centredLeft);
    g.setColour(ui::Palette::Terracotta());
    g.fillRect(44.0f, 394.0f, 74.0f, 2.0f);
    g.setColour(ui::Palette::BodyInk());
    g.setFont(ui::DisplayFont(13.5f));
    g.drawText("Shape the gesture, the material, then its place in the mix.",
               juce::Rectangle<float>(134.0f, 383.0f, 520.0f, 22.0f),
               juce::Justification::centredLeft);

    const EditorControlFamily families[] = {
        EditorControlFamily::Excitation,
        EditorControlFamily::Resonance,
        EditorControlFamily::Output,
    };
    for(std::size_t index = 0U; index < family_card_bounds_.size(); ++index)
    {
        const auto bounds = family_card_bounds_[index];
        ui::DrawMaterialCard(g, bounds, 17.0f);
        g.setColour(ui::Palette::Forest());
        g.setFont(ui::DisplayFont(18.0f, true));
        g.drawText(variasynth::controller::EditorControlFamilyName(
                       families[index]),
                   bounds.reduced(22.0f)
                       .removeFromTop(25.0f),
                   juce::Justification::centredLeft);
        g.setColour(ui::Palette::Indigo());
        g.setFont(ui::LabelFont(9.5f, true));
        g.drawFittedText(
            variasynth::controller::EditorControlFamilyDescription(
                families[index]),
            bounds.reduced(22.0f)
                .withTrimmedTop(29.0f)
                .removeFromTop(18.0f)
                .toNearestInt(),
            juce::Justification::centredLeft,
            1,
            0.72f);

        const auto glyph_bounds
            = juce::Rectangle<float>(bounds.getRight() - 74.0f,
                                     bounds.getY() + 12.0f,
                                     54.0f,
                                     54.0f);
        const auto glyph_structure
            = index == 0U ? DraftProgram().structure_id
              : index == 1U ? DraftProgram().structure_id
                            : StructureId::Phasine;
        ui::DrawMachineGlyph(g, glyph_structure, glyph_bounds, 0.34f);
    }
}

void VariasynthControlEditor::PaintLibrary(juce::Graphics& g)
{
    ui::DrawDisplayGlass(g, library_card_bounds_, 10.0f, false);

    if(display_page_ == DisplayPage::MidiMap)
    {
        ui::DrawDotMatrixText(
            g,
            "MIDI INPUT / PART ASSIGNMENTS",
            juce::Rectangle<float>(53.0f, 123.0f, 300.0f, 11.0f),
            0.58f,
            ui::Palette::DisplayAmber(),
            juce::Justification::centredLeft,
            0.82f);
        ui::DrawDotMatrixText(
            g,
            "CLICK A ROW TO EDIT THAT PART  /  ARROWS OR WHEEL CHANGE CHANNEL",
            juce::Rectangle<float>(53.0f, 338.0f, 456.0f, 11.0f),
            0.43f,
            ui::Palette::DisplaySeaGlass(),
            juce::Justification::centredLeft,
            0.62f);
        ui::DrawDotMatrixText(
            g,
            "DUPLICATE CHANNELS LAYER PARTS  /  APPLY PERFORMANCE COMMITS MAP",
            juce::Rectangle<float>(53.0f, 359.0f, 456.0f, 11.0f),
            0.43f,
            ui::Palette::DisplayAmber(),
            juce::Justification::centredLeft,
            0.68f);
        return;
    }

    // One device display grows from the collapsed aperture. Bank/type
    // navigation, the scrollable list, selection context, naming, and actions
    // follow vertically inside the same bounded surface.
    ui::DrawDotMatrixText(g,
                          library_kind_ == LibraryArtifactKind::Patch
                              ? "PATCH TO PART "
                                    + juce::String(static_cast<int>(
                                          selected_part_ + 1U))
                              : "PERFORMANCE / 4 PARTS + MIDI",
                          juce::Rectangle<float>(53.0f,
                                                 129.0f,
                                                 190.0f,
                                                 10.0f),
                          0.48f,
                          ui::Palette::DisplaySeaGlass(),
                          juce::Justification::centredLeft,
                          0.66f);
    g.setColour(ui::Palette::DisplayCell().withAlpha(0.68f));
    g.drawHorizontalLine(179, 53.0f, 509.0f);
    g.drawVerticalLine(273, 153.0f, 178.0f);
    ui::DrawDotMatrixText(g,
                           library_kind_ == LibraryArtifactKind::Patch
                               ? "SAVE PATCH AS"
                               : "SAVE PERFORMANCE AS",
                           juce::Rectangle<float>(53.0f,
                                                  357.0f,
                                                  190.0f,
                                                  9.0f),
                           0.46f,
                           ui::Palette::DisplaySeaGlass(),
                           juce::Justification::centredLeft,
                           0.52f);
}

void VariasynthControlEditor::PaintFooter(juce::Graphics& g)
{
    g.setColour(ui::Palette::Forest());
    g.drawLine(0.0f, 757.5f, static_cast<float>(getWidth()), 757.5f, 1.0f);

    g.setFont(ui::LabelFont(10.0f, true));
    const bool other_parts_unapplied
        = has_authority_ && !draft_dirty_ && !performance_proposal_
          && AnyUnappliedDifference();
    g.setColour(update_pending_ || draft_dirty_ || performance_proposal_
                        || other_parts_unapplied
                        || library_notice_.isNotEmpty()
                    ? ui::Palette::Terracotta()
                    : ui::Palette::Forest());
    const juce::String transaction
        = library_notice_.isNotEmpty() ? library_notice_
          : update_pending_
              ? (performance_proposal_ ? "PERFORMANCE UPDATE PENDING"
                                       : "PART UPDATE PENDING")
          : performance_proposal_ && has_authority_
              ? "PERFORMANCE READY TO APPLY"
          : performance_proposal_ ? "PERFORMANCE LOADED"
          : draft_dirty_ && has_authority_
              ? "PART EDITS READY TO APPLY"
          : draft_dirty_  ? "PATCH LOADED"
          : other_parts_unapplied ? "OTHER PARTS READY TO APPLY"
                          : has_authority_ ? "PART MATCHES DEVICE"
                                           : "DEVICE WRITES CLOSED";
    g.fillEllipse(44.0f, 783.0f, 6.0f, 6.0f);
    g.drawFittedText(transaction,
                     juce::Rectangle<int>(62, 773, 245, 27),
                     juce::Justification::centredLeft,
                     1,
                     0.7f);

    g.setColour(ui::Palette::BodyInk());
    if(processor_.HasStandaloneStateTransport())
    {
        g.setFont(ui::DisplayFont(11.5f));
        g.drawFittedText(processor_.DeviceStateStatusText(),
                         juce::Rectangle<int>(326, 771, 340, 30),
                         juce::Justification::centredLeft,
                         1,
                         0.62f);
    }
    else
    {
        g.setFont(ui::LabelFont(9.5f, true));
        g.drawFittedText(
            "BITWIG: ONE PLUGIN PER TRACK / BEFORE HARDWARE INSTRUMENT\nROUTES TO PART "
                + juce::String(static_cast<int>(selected_part_ + 1U))
                + " / MIDI CH "
                + juce::String(static_cast<int>(
                      draft_performance_.midi_channels[selected_part_]
                      + 1U)),
            juce::Rectangle<int>(326, 767, 340, 38),
            juce::Justification::centredLeft,
            2,
            0.72f);
    }
}
