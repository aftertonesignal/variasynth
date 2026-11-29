#pragma once

#include "controller_theme.hpp"
#include "engine/structure_program.hpp"
#include "patch_library.hpp"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <memory>
#include <string>
#include <vector>

class VariasynthControlProcessor;

class VariasynthControlEditor final : public juce::AudioProcessorEditor,
                                      private juce::Timer
{
  public:
    explicit VariasynthControlEditor(VariasynthControlProcessor& owner);
    ~VariasynthControlEditor() override = default;

    void paint(juce::Graphics& g) override;
    void resized() override;

  private:
    using EditorialButton = variasynth::controller::ui::EditorialButton;
    using MidiMapRow = variasynth::controller::ui::MidiMapRow;
    using MachineChoice = variasynth::controller::ui::MachineChoice;
    using ParameterSlider = variasynth::controller::ui::ParameterSlider;
    using LibraryDismissArea
        = variasynth::controller::ui::LibraryDismissArea;
    using PatchAperture = variasynth::controller::ui::PatchAperture;
    using LibraryDisplay = variasynth::controller::ui::LibraryDisplay;
    using LibraryCollection = variasynth::controller::LibraryCollection;
    using LibraryArtifactKind = variasynth::controller::LibraryArtifactKind;
    using LibraryEntry = variasynth::controller::LibraryEntry;

    static constexpr int kBaseWidth = 1240;
    static constexpr int kBaseHeight = 820;

    VariasynthControlProcessor& processor_;
    enum class DisplayPage : uint8_t
    {
        PatchLibrary,
        MidiMap,
    };

    std::array<std::unique_ptr<MachineChoice>, 4> machine_buttons_;
    std::array<std::unique_ptr<EditorialButton>, 4> part_select_buttons_;
    std::array<std::unique_ptr<MidiMapRow>, 4> midi_map_rows_;
    EditorialButton patch_page_button_{
        "Patch", EditorialButton::Style::Display};
    EditorialButton midi_map_page_button_{
        "MIDI Map", EditorialButton::Style::Display};
    EditorialButton panic_button_{"Panic all Parts",
                                   EditorialButton::Style::Outline};
    EditorialButton reconnect_button_{"Reconnect",
                                       EditorialButton::Style::Outline};
    EditorialButton revert_button_{"Revert",
                                    EditorialButton::Style::Outline};
    EditorialButton apply_button_{"Apply",
                                   EditorialButton::Style::DisplayFilled};
    PatchAperture patch_aperture_;
    LibraryDismissArea library_dismiss_area_;
    juce::Component library_hit_shield_;
    LibraryDisplay library_display_;
    EditorialButton close_library_button_{
        "Close X", EditorialButton::Style::DisplayFilled};
    EditorialButton factory_collection_button_{
        "Factory", EditorialButton::Style::Display};
    EditorialButton user_collection_button_{
        "User", EditorialButton::Style::Display};
    EditorialButton project_collection_button_{
        "Project", EditorialButton::Style::Display};
    EditorialButton patch_scope_button_{
        "Patches", EditorialButton::Style::Display};
    EditorialButton performance_scope_button_{
        "Performances", EditorialButton::Style::Display};
    EditorialButton load_library_button_{
        "Load Patch", EditorialButton::Style::DisplayFilled};
    EditorialButton save_as_button_{
        "Save As", EditorialButton::Style::Display};
    EditorialButton overwrite_library_button_{
        "Overwrite", EditorialButton::Style::Display};
    juce::TextEditor library_name_editor_;
    std::vector<std::unique_ptr<ParameterSlider>> parameter_sliders_;
    variasynth::controller::PatchLibrary library_;

    juce::Image paper_texture_;
    juce::Rectangle<float> machine_card_bounds_;
    juce::Rectangle<float> library_card_bounds_;
    std::array<juce::Rectangle<float>, 3> family_card_bounds_{};

    variasynth::PerformanceState authoritative_performance_{};
    variasynth::PerformanceState draft_performance_{};
    std::array<std::string, 4> patch_identifiers_{};
    std::string performance_identifier_;
    std::vector<const LibraryEntry*> visible_library_entries_;
    uint64_t project_performance_generation_ = 0U;
    uint8_t selected_part_ = 0xffU;
    int selected_library_row_ = 0;
    LibraryCollection library_collection_ = LibraryCollection::Factory;
    LibraryArtifactKind library_kind_ = LibraryArtifactKind::Patch;
    bool has_authority_ = false;
    bool draft_dirty_ = false;
    bool performance_proposal_ = false;
    bool update_pending_ = false;
    // An Apply that changes several Parts sends them one Program at a time.
    // While it runs the draft keeps the edits that are still to be sent.
    bool part_sequence_active_ = false;
    uint8_t sequence_part_ = 0U;
    // Why the last library save did nothing, shown until the next action.
    juce::String library_notice_;
    juce::String shown_device_status_;
    bool syncing_controls_ = false;
    bool library_open_ = false;
    DisplayPage display_page_ = DisplayPage::PatchLibrary;

    void timerCallback() override;
    void SelectPart(uint8_t part);
    void ChangeMidiChannel(uint8_t part, uint8_t midi_channel);
    void ResetForSelectedPart(uint8_t part);
    void RebuildParameterControls();
    void PositionParameterControls();
    void SyncControlsFromDraft();
    void SetEditorEnabledState();
    void SelectMachine(variasynth::StructureId structure);
    void ChangeControl(variasynth::controller::EditorControlId id,
                       double value);
    void RevertDraft();
    void ApplyDraft();
    bool AnyUnappliedDifference() const;
    bool SendNextApplyStep();
    bool ReportLibraryResult(
        variasynth::controller::LibraryStoreStatus status);
    void ClearLibraryNotice();
    void PollDeviceAuthority();
    void PollProjectPerformance();
    void PublishProjectPerformance();
    variasynth::Program& DraftProgram();
    const variasynth::Program& DraftProgram() const;
    const variasynth::Program& AuthoritativeProgram() const;
    void InitializeLocalPerformance();
    void MatchLibraryIdentityForPart(uint8_t part);
    const LibraryEntry* CurrentLibraryEntry() const;
    bool CurrentLibraryArtifactIsPerformance() const;
    bool CurrentLibraryArtifactDrifted() const;
    bool CurrentLibraryArtifactWritableForScope() const;
    void UpdatePatchAperture();
    void SetLibraryOpen(bool open);
    void SetDisplayPage(DisplayPage page, bool open);
    void RaiseLibraryOverlay();
    void SetLibraryCollection(LibraryCollection collection);
    void SetLibraryKind(LibraryArtifactKind kind);
    void RefreshLibraryRows();
    void SelectLibraryRow(int row);
    void LoadSelectedLibraryEntry();
    void SaveCurrentPatch();
    void SaveCurrentPerformance();
    void OverwriteCurrentLibraryEntry();
    juce::String CurrentPatchName() const;
    juce::String CurrentCollectionName() const;
    static juce::String CollectionName(LibraryCollection collection);

    void PaintHeader(juce::Graphics& g);
    void PaintHero(juce::Graphics& g);
    void PaintParameterFamilies(juce::Graphics& g);
    void PaintLibrary(juce::Graphics& g);
    void PaintFooter(juce::Graphics& g);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VariasynthControlEditor)
};
