#pragma once

#include "program_editor_model.hpp"

#include <juce_gui_basics/juce_gui_basics.h>

#include <array>
#include <functional>
#include <vector>

namespace variasynth
{
namespace controller
{
namespace ui
{

struct Palette
{
    static juce::Colour Paper();
    static juce::Colour PaperLight();
    static juce::Colour Card();
    static juce::Colour Forest();
    static juce::Colour BodyInk();
    static juce::Colour Indigo();
    static juce::Colour Terracotta();
    static juce::Colour Sage();
    static juce::Colour Sand();
    static juce::Colour Ochre();
    static juce::Colour DisplayGlass();
    static juce::Colour DisplayAmber();
    static juce::Colour DisplaySeaGlass();
    static juce::Colour DisplayCell();
};

juce::Font DisplayFont(float height, bool bold = false);
juce::Font LabelFont(float height, bool bold = false);
juce::Font ValueFont(float height);

juce::Image CreatePaperTexture(int width, int height);
void DrawMaterialCard(juce::Graphics& g,
                      juce::Rectangle<float> bounds,
                      float radius,
                      bool selected = false,
                      juce::Colour surface = Palette::Card());
void DrawInsetWell(juce::Graphics& g,
                   juce::Rectangle<float> bounds,
                   float radius);
void DrawDisplayGlass(juce::Graphics& g,
                      juce::Rectangle<float> bounds,
                      float radius,
                      bool focused = false);
/**
 * The character the dot-matrix display shows for `character`.
 *
 * The display has glyphs for upper-case ASCII letters, digits, and a little
 * punctuation. Accented Latin-1 letters fold to their base letter; anything
 * else without a glyph becomes '?'. Narrowing the code point instead would
 * draw an unrelated letter (U+0141 as 'A').
 */
juce::juce_wchar DotMatrixCharacter(juce::juce_wchar character);

void DrawDotMatrixText(juce::Graphics& g,
                       const juce::String& text,
                       juce::Rectangle<float> bounds,
                       float dot_size,
                       juce::Colour active,
                       juce::Justification justification
                           = juce::Justification::centredLeft,
                       float alpha = 1.0f);
void DrawTerrazzoFragment(juce::Graphics& g,
                          juce::Point<float> centre,
                          float size,
                          float rotation,
                          juce::Colour colour);
void DrawMachineGlyph(juce::Graphics& g,
                      StructureId structure,
                      juce::Rectangle<float> bounds,
                      float alpha = 1.0f);
juce::String FormatEditorValue(const EditorControlDescriptor& descriptor,
                               double value);

class EditorialButton : public juce::Button
{
  public:
    enum class Style : uint8_t
    {
        Text,
        Outline,
        Filled,
        Display,
        DisplayFilled,
    };

    EditorialButton(const juce::String& text, Style style);
    void paintButton(juce::Graphics& g,
                     bool is_mouse_over,
                     bool is_button_down) override;

  private:
    Style style_;
};

class MidiMapRow final : public juce::Component
{
  public:
    explicit MidiMapRow(uint8_t part);

    uint8_t Part() const { return part_; }
    uint8_t MidiChannel() const { return midi_channel_; }
    StructureId Machine() const { return machine_; }
    void SetContent(uint8_t midi_channel,
                    StructureId machine,
                    const juce::String& patch,
                    bool selected);
    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseWheelMove(
        const juce::MouseEvent& event,
        const juce::MouseWheelDetails& wheel) override;
    bool keyPressed(const juce::KeyPress& key) override;

    std::function<void()> onSelected;
    std::function<void(uint8_t)> onChannelChanged;

  private:
    void ChangeChannel(int delta);

    uint8_t part_ = 0U;
    uint8_t midi_channel_ = 0U;
    StructureId machine_ = StructureId::Modaline;
    juce::String patch_;
    bool selected_ = false;
    juce::Rectangle<float> decrement_bounds_;
    juce::Rectangle<float> increment_bounds_;
};

class MachineChoice final : public juce::Button
{
  public:
    explicit MachineChoice(StructureId structure);
    StructureId Structure() const { return structure_; }
    void paintButton(juce::Graphics& g,
                     bool is_mouse_over,
                     bool is_button_down) override;

  private:
    StructureId structure_;
};

class ParameterSlider final : public juce::Slider
{
  public:
    explicit ParameterSlider(EditorControlId id);

    EditorControlId ControlId() const { return descriptor_->id; }
    EditorControlFamily Family() const { return descriptor_->family; }
    const EditorControlDescriptor& Descriptor() const
    {
        return *descriptor_;
    }

    void paint(juce::Graphics& g) override;

  private:
    const EditorControlDescriptor* descriptor_ = nullptr;
};

class LibraryDismissArea final : public juce::Button
{
  public:
    LibraryDismissArea();

    void paintButton(juce::Graphics&,
                     bool,
                     bool) override
    {
    }
};

class PatchAperture final : public juce::Button
{
  public:
    PatchAperture();

    void SetContent(const juce::String& collection,
                    const juce::String& scope,
                    const juce::String& name,
                    const juce::String& machine,
                    int part,
                    const juce::String& state,
                    bool drifted,
                    bool open);
    void SetMidiMap(
        const std::array<uint8_t, 4>& channels,
        const std::array<StructureId, 4>& machines,
        bool midi_mode);
    const juce::String& DisplayedName() const { return name_; }
    bool IsDrifted() const { return drifted_; }
    void paintButton(juce::Graphics& g,
                     bool is_mouse_over,
                     bool is_button_down) override;

  private:
    juce::String collection_;
    juce::String scope_;
    juce::String name_;
    juce::String machine_;
    juce::String state_;
    int part_ = 1;
    bool drifted_ = false;
    bool open_ = false;
    bool midi_mode_ = false;
    std::array<uint8_t, 4> midi_channels_{{0U, 1U, 2U, 3U}};
    std::array<StructureId, 4> midi_machines_{{
        StructureId::Modaline,
        StructureId::Stringline,
        StructureId::Phasine,
        StructureId::Glassine,
    }};
};

class LibraryDisplay final : public juce::Component
{
  public:
    struct Row
    {
        juce::String number;
        juce::String name;
        juce::String detail;
        juce::String source;
        juce::String action;
        bool selected = false;
    };

    LibraryDisplay();
    void SetRows(std::vector<Row> rows,
                 const juce::String& title,
                 const juce::String& empty_message);
    int SelectedRow() const;
    int FirstVisibleRow() const { return first_visible_row_; }
    void paint(juce::Graphics& g) override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDoubleClick(const juce::MouseEvent& event) override;
    void mouseWheelMove(
        const juce::MouseEvent& event,
        const juce::MouseWheelDetails& wheel) override;
    bool keyPressed(const juce::KeyPress& key) override;

    std::function<void(int)> onRowSelected;
    std::function<void(int)> onRowActivated;

  private:
    int RowAt(juce::Point<float> position) const;
    int VisibleRowCapacity() const;
    void EnsureSelectedVisible();
    void ScrollBy(int rows);
    void SelectRow(int row);

    std::vector<Row> rows_;
    std::vector<juce::Rectangle<float>> row_bounds_;
    juce::String title_;
    juce::String empty_message_;
    int first_visible_row_ = 0;
};

} // namespace ui
} // namespace controller
} // namespace variasynth
