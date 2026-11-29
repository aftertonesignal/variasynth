#include "controller_theme.hpp"

#include <algorithm>
#include <array>
#include <cmath>

namespace variasynth
{
namespace controller
{
namespace ui
{
namespace
{

juce::NormalisableRange<double> MakeEditorRange(
    const EditorControlDescriptor& descriptor)
{
    const double minimum = descriptor.minimum;
    const double maximum = descriptor.maximum;
    const double interval = descriptor.step;
    const double midpoint = descriptor.skew_midpoint;
    const bool has_logarithmic_midpoint
        = descriptor.curve == EditorValueCurve::Logarithmic
          && minimum > 0.0 && midpoint > minimum
          && midpoint < maximum;
    if(!has_logarithmic_midpoint)
        return {minimum, maximum, interval};

    // Split the logarithmic range around its declared musical midpoint.
    // JUCE's one-piece power skew also honours the midpoint, but compresses
    // the lower end of very wide time ranges into an impractical dead zone.
    juce::NormalisableRange<double> range(
        minimum,
        maximum,
        [midpoint](double start, double end, double proportion) {
            const double position = juce::jlimit(0.0, 1.0, proportion);
            if(position <= 0.5)
            {
                return start
                       * std::exp(std::log(midpoint / start)
                                  * (position / 0.5));
            }
            return midpoint
                   * std::exp(std::log(end / midpoint)
                              * ((position - 0.5) / 0.5));
        },
        [midpoint](double start, double end, double value) {
            const double clamped = juce::jlimit(start, end, value);
            if(clamped <= midpoint)
            {
                return 0.5 * std::log(clamped / start)
                       / std::log(midpoint / start);
            }
            return 0.5
                   + 0.5 * std::log(clamped / midpoint)
                         / std::log(end / midpoint);
        });
    range.interval = interval;
    return range;
}

juce::Font MakeFont(const juce::String& face,
                    float height,
                    int style,
                    float tracking)
{
    juce::Font font(juce::FontOptions(face, height, style));
    font.setExtraKerningFactor(tracking);
    return font;
}

void DrawCardGrain(juce::Graphics& g,
                   const juce::Path& clip,
                   juce::Rectangle<float> bounds)
{
    juce::Graphics::ScopedSaveState saved(g);
    g.reduceClipRegion(clip);
    const int64_t seed
        = static_cast<int64_t>(std::lround(bounds.getX() * 31.0f)) * 65537
          + static_cast<int64_t>(std::lround(bounds.getY() * 29.0f))
          + static_cast<int64_t>(std::lround(bounds.getWidth() * 17.0f));
    juce::Random random(seed);
    const int count = juce::jmax(
        32, static_cast<int>(bounds.getWidth() * bounds.getHeight() / 2100.0f));
    for(int index = 0; index < count; ++index)
    {
        const float x = bounds.getX()
                        + random.nextFloat() * bounds.getWidth();
        const float y = bounds.getY()
                        + random.nextFloat() * bounds.getHeight();
        const float diameter = 0.35f + random.nextFloat() * 1.25f;
        const auto ink = index % 5 == 0 ? Palette::Terracotta()
                                        : Palette::Forest();
        g.setColour(ink.withAlpha(0.018f + random.nextFloat() * 0.025f));
        g.fillEllipse(x, y, diameter, diameter);
    }
}

void DrawRaisedPath(juce::Graphics& g,
                    const juce::Path& path,
                    juce::Colour fill,
                    float alpha)
{
    juce::DropShadow(
        Palette::Forest().withAlpha(0.16f * alpha), 7, {3, 5})
        .drawForPath(g, path);
    juce::DropShadow(
        Palette::Forest().withAlpha(0.15f * alpha), 2, {1, 2})
        .drawForPath(g, path);
    g.setColour(fill.withMultipliedAlpha(alpha));
    g.fillPath(path);
    g.setColour(Palette::PaperLight().withAlpha(0.72f * alpha));
    g.strokePath(path, juce::PathStrokeType(0.9f));
}

std::array<uint8_t, 7> DotGlyph(juce::juce_wchar character)
{
    switch(static_cast<char>(DotMatrixCharacter(character)))
    {
        case 'A': return {{14, 17, 17, 31, 17, 17, 17}};
        case 'B': return {{30, 17, 17, 30, 17, 17, 30}};
        case 'C': return {{14, 17, 16, 16, 16, 17, 14}};
        case 'D': return {{28, 18, 17, 17, 17, 18, 28}};
        case 'E': return {{31, 16, 16, 30, 16, 16, 31}};
        case 'F': return {{31, 16, 16, 30, 16, 16, 16}};
        case 'G': return {{14, 17, 16, 23, 17, 17, 15}};
        case 'H': return {{17, 17, 17, 31, 17, 17, 17}};
        case 'I': return {{31, 4, 4, 4, 4, 4, 31}};
        case 'J': return {{7, 2, 2, 2, 18, 18, 12}};
        case 'K': return {{17, 18, 20, 24, 20, 18, 17}};
        case 'L': return {{16, 16, 16, 16, 16, 16, 31}};
        case 'M': return {{17, 27, 21, 21, 17, 17, 17}};
        case 'N': return {{17, 25, 21, 19, 17, 17, 17}};
        case 'O': return {{14, 17, 17, 17, 17, 17, 14}};
        case 'P': return {{30, 17, 17, 30, 16, 16, 16}};
        case 'Q': return {{14, 17, 17, 17, 21, 18, 13}};
        case 'R': return {{30, 17, 17, 30, 20, 18, 17}};
        case 'S': return {{15, 16, 16, 14, 1, 1, 30}};
        case 'T': return {{31, 4, 4, 4, 4, 4, 4}};
        case 'U': return {{17, 17, 17, 17, 17, 17, 14}};
        case 'V': return {{17, 17, 17, 17, 17, 10, 4}};
        case 'W': return {{17, 17, 17, 21, 21, 21, 10}};
        case 'X': return {{17, 17, 10, 4, 10, 17, 17}};
        case 'Y': return {{17, 17, 10, 4, 4, 4, 4}};
        case 'Z': return {{31, 1, 2, 4, 8, 16, 31}};
        case '0': return {{14, 17, 19, 21, 25, 17, 14}};
        case '1': return {{4, 12, 4, 4, 4, 4, 14}};
        case '2': return {{14, 17, 1, 2, 4, 8, 31}};
        case '3': return {{30, 1, 1, 14, 1, 1, 30}};
        case '4': return {{2, 6, 10, 18, 31, 2, 2}};
        case '5': return {{31, 16, 16, 30, 1, 1, 30}};
        case '6': return {{14, 16, 16, 30, 17, 17, 14}};
        case '7': return {{31, 1, 2, 4, 8, 8, 8}};
        case '8': return {{14, 17, 17, 14, 17, 17, 14}};
        case '9': return {{14, 17, 17, 15, 1, 1, 14}};
        case '-': return {{0, 0, 0, 31, 0, 0, 0}};
        case '/': return {{1, 1, 2, 4, 8, 16, 16}};
        case '.': return {{0, 0, 0, 0, 0, 12, 12}};
        case ':': return {{0, 12, 12, 0, 12, 12, 0}};
        case '+': return {{0, 4, 4, 31, 4, 4, 0}};
        case '>': return {{16, 8, 4, 2, 4, 8, 16}};
        case '<': return {{1, 2, 4, 8, 4, 2, 1}};
        case '[': return {{14, 8, 8, 8, 8, 8, 14}};
        case ']': return {{14, 2, 2, 2, 2, 2, 14}};
        case ' ': return {{0, 0, 0, 0, 0, 0, 0}};
        default: return {{14, 17, 2, 4, 4, 0, 4}};
    }
}

float DotTextWidth(const juce::String& text, float dot_size)
{
    const float pitch = dot_size * 1.55f;
    const float glyph = pitch * 4.0f + dot_size;
    const float spacing = pitch * 1.35f;
    return text.isEmpty()
               ? 0.0f
               : static_cast<float>(text.length()) * (glyph + spacing)
                     - spacing;
}

} // namespace

juce::juce_wchar DotMatrixCharacter(juce::juce_wchar character)
{
    if(character >= 'a' && character <= 'z')
        return static_cast<juce::juce_wchar>(character - 'a' + 'A');
    if(character < 0x80)
        return character;
    // Latin-1 letters, upper case then lower case, folded to a base letter.
    // The two arithmetic signs in the block (U+00D7, U+00F7) have no base.
    static const char kLatin1Fold[]
        = "AAAAAAACEEEEIIIIDNOOOOO?OUUUUYTS"
          "AAAAAAACEEEEIIIIDNOOOOO?OUUUUYTY";
    if(character >= 0xc0 && character <= 0xff)
        return static_cast<juce::juce_wchar>(
            kLatin1Fold[static_cast<std::size_t>(character - 0xc0)]);
    return '?';
}

juce::Colour Palette::Paper() { return juce::Colour(0xfff1ece2); }
juce::Colour Palette::PaperLight() { return juce::Colour(0xfff7f3ea); }
juce::Colour Palette::Card() { return juce::Colour(0xfff3ede3); }
juce::Colour Palette::Forest() { return juce::Colour(0xff1f352b); }
juce::Colour Palette::BodyInk() { return juce::Colour(0xff3d4741); }
juce::Colour Palette::Indigo() { return juce::Colour(0xff222854); }
juce::Colour Palette::Terracotta() { return juce::Colour(0xffb06b45); }
juce::Colour Palette::Sage() { return juce::Colour(0xffacada5); }
juce::Colour Palette::Sand() { return juce::Colour(0xffcdc6b5); }
juce::Colour Palette::Ochre() { return juce::Colour(0xffdda25f); }
juce::Colour Palette::DisplayGlass() { return juce::Colour(0xff10201b); }
juce::Colour Palette::DisplayAmber() { return juce::Colour(0xffefa25b); }
juce::Colour Palette::DisplaySeaGlass() { return juce::Colour(0xff87d8c1); }
juce::Colour Palette::DisplayCell() { return juce::Colour(0xff385048); }

juce::Font DisplayFont(float height, bool bold)
{
    return MakeFont("Avenir Next",
                    height,
                    bold ? juce::Font::bold : juce::Font::plain,
                    -0.012f);
}

juce::Font LabelFont(float height, bool bold)
{
    return MakeFont("Avenir Next Condensed",
                    height,
                    bold ? juce::Font::bold : juce::Font::plain,
                    0.075f);
}

juce::Font ValueFont(float height)
{
    return MakeFont("Iowan Old Style", height, juce::Font::plain, -0.01f);
}

juce::Image CreatePaperTexture(int width, int height)
{
    juce::Image image(juce::Image::ARGB,
                      juce::jmax(1, width),
                      juce::jmax(1, height),
                      true);
    juce::Graphics g(image);
    juce::ColourGradient ground(Palette::PaperLight(),
                                0.0f,
                                0.0f,
                                Palette::Paper(),
                                static_cast<float>(width),
                                static_cast<float>(height),
                                false);
    ground.addColour(0.52, juce::Colour(0xfff0eadf));
    g.setGradientFill(ground);
    g.fillAll();

    juce::Random random(0x564152494153594eLL);
    const int specks = juce::jmax(500, width * height / 420);
    for(int index = 0; index < specks; ++index)
    {
        const float x = random.nextFloat() * static_cast<float>(width);
        const float y = random.nextFloat() * static_cast<float>(height);
        const float size = 0.3f + random.nextFloat() * 1.6f;
        const juce::Colour tone
            = index % 11 == 0 ? Palette::Terracotta()
              : index % 7 == 0 ? Palette::Sand()
                               : Palette::Forest();
        g.setColour(tone.withAlpha(0.012f + random.nextFloat() * 0.025f));
        g.fillEllipse(x, y, size, size * (0.65f + random.nextFloat()));
    }
    for(int index = 0; index < 48; ++index)
    {
        const float x = random.nextFloat() * static_cast<float>(width);
        const float y = random.nextFloat() * static_cast<float>(height);
        const float size = 4.0f + random.nextFloat() * 18.0f;
        g.setColour(Palette::Sand().withAlpha(0.012f));
        g.fillEllipse(x, y, size, size * 0.7f);
    }
    return image;
}

void DrawMaterialCard(juce::Graphics& g,
                      juce::Rectangle<float> bounds,
                      float radius,
                      bool selected,
                      juce::Colour surface)
{
    juce::Path path;
    path.addRoundedRectangle(bounds, radius);

    juce::DropShadow(
        Palette::Forest().withAlpha(selected ? 0.17f : 0.12f),
        selected ? 15 : 12,
        {4, selected ? 9 : 7})
        .drawForPath(g, path);
    juce::DropShadow(
        Palette::Forest().withAlpha(selected ? 0.22f : 0.16f), 3, {1, 3})
        .drawForPath(g, path);

    // A narrow translated under-face remains visible at the lower edge. It
    // gives the card literal paper thickness in addition to cast shadow.
    g.setColour(surface.darker(0.065f).withAlpha(0.72f));
    g.fillPath(path, juce::AffineTransform::translation(0.0f, 2.1f));

    juce::ColourGradient face(surface.brighter(0.045f),
                              bounds.getCentreX(),
                              bounds.getY(),
                              surface.darker(0.025f),
                              bounds.getCentreX(),
                              bounds.getBottom(),
                              false);
    face.addColour(0.38, surface);
    g.setGradientFill(face);
    g.fillPath(path);
    DrawCardGrain(g, path, bounds);

    g.setColour(Palette::PaperLight().withAlpha(0.92f));
    g.strokePath(path, juce::PathStrokeType(1.15f));

    juce::Path lower_edge;
    lower_edge.startNewSubPath(bounds.getX() + radius,
                               bounds.getBottom() - 0.75f);
    lower_edge.lineTo(bounds.getRight() - radius,
                      bounds.getBottom() - 0.75f);
    lower_edge.cubicTo(bounds.getRight() - radius * 0.3f,
                       bounds.getBottom() - 0.75f,
                       bounds.getRight() - 0.75f,
                       bounds.getBottom() - radius * 0.3f,
                       bounds.getRight() - 0.75f,
                       bounds.getBottom() - radius);
    g.setColour(Palette::Forest().withAlpha(0.10f));
    g.strokePath(lower_edge, juce::PathStrokeType(1.0f));

    if(selected)
    {
        g.setColour(Palette::Indigo().withAlpha(0.95f));
        g.strokePath(path, juce::PathStrokeType(1.8f));
        auto inner = bounds.reduced(3.0f);
        g.setColour(Palette::PaperLight().withAlpha(0.62f));
        g.drawRoundedRectangle(inner, juce::jmax(2.0f, radius - 3.0f), 0.75f);
    }
}

void DrawDisplayGlass(juce::Graphics& g,
                      juce::Rectangle<float> bounds,
                      float radius,
                      bool focused)
{
    juce::Path glass;
    glass.addRoundedRectangle(bounds, radius);
    // The display is a raised hardware enclosure with inset dark glass. Use
    // the same broad-plus-contact shadow hierarchy as the material cards so
    // its silhouette stays rounded and dimensional instead of reading as a
    // flat, offset rectangle.
    juce::DropShadow(Palette::Forest().withAlpha(0.17f), 14, {4, 8})
        .drawForPath(g, glass);
    juce::DropShadow(Palette::Forest().withAlpha(0.25f), 4, {1, 3})
        .drawForPath(g, glass);
    g.setColour(Palette::PaperLight().darker(0.11f));
    g.fillRoundedRectangle(bounds.expanded(2.0f), radius + 2.0f);

    juce::ColourGradient face(Palette::DisplayGlass().brighter(0.05f),
                              bounds.getX(),
                              bounds.getY(),
                              Palette::DisplayGlass().darker(0.12f),
                              bounds.getRight(),
                              bounds.getBottom(),
                              false);
    face.addColour(0.42, Palette::DisplayGlass());
    g.setGradientFill(face);
    g.fillPath(glass);
    g.setColour((focused ? Palette::DisplayAmber()
                         : Palette::DisplaySeaGlass())
                    .withAlpha(focused ? 0.34f : 0.14f));
    g.strokePath(glass, juce::PathStrokeType(focused ? 1.2f : 0.8f));

    juce::Path reflection;
    reflection.startNewSubPath(bounds.getX() + radius,
                               bounds.getY() + 2.5f);
    reflection.lineTo(bounds.getRight() - radius,
                      bounds.getY() + 2.5f);
    g.setColour(Palette::PaperLight().withAlpha(0.12f));
    g.strokePath(reflection, juce::PathStrokeType(0.9f));
    g.setColour(Palette::Forest().darker(0.3f).withAlpha(0.72f));
    g.drawRoundedRectangle(bounds.reduced(2.0f), radius - 1.0f, 1.0f);
}

void DrawDotMatrixText(juce::Graphics& g,
                       const juce::String& text,
                       juce::Rectangle<float> bounds,
                       float dot_size,
                       juce::Colour active,
                       juce::Justification justification,
                       float alpha)
{
    if(bounds.isEmpty() || dot_size <= 0.0f || alpha <= 0.0f)
        return;
    const auto uppercase = text.toUpperCase();
    const float pitch = dot_size * 1.55f;
    const float glyph_width = pitch * 4.0f + dot_size;
    const float spacing = pitch * 1.35f;
    const float width = DotTextWidth(uppercase, dot_size);
    float x = bounds.getX();
    if(justification.testFlags(juce::Justification::horizontallyCentred))
        x = bounds.getCentreX() - width * 0.5f;
    else if(justification.testFlags(juce::Justification::right))
        x = bounds.getRight() - width;
    const float glyph_height = pitch * 6.0f + dot_size;
    const float y = bounds.getCentreY() - glyph_height * 0.5f;

    juce::Graphics::ScopedSaveState saved(g);
    g.reduceClipRegion(bounds.toNearestInt());
    auto characters = uppercase.getCharPointer();
    while(!characters.isEmpty())
    {
        const auto glyph = DotGlyph(characters.getAndAdvance());
        for(int row = 0; row < 7; ++row)
        {
            for(int column = 0; column < 5; ++column)
            {
                const float cell_x = x + static_cast<float>(column) * pitch;
                const float cell_y = y + static_cast<float>(row) * pitch;
                const auto cell = juce::Rectangle<float>(
                    cell_x, cell_y, dot_size, dot_size);
                g.setColour(Palette::DisplayCell().withAlpha(0.18f * alpha));
                g.fillRoundedRectangle(cell, dot_size * 0.18f);
                if((glyph[static_cast<std::size_t>(row)]
                    & (1U << static_cast<uint8_t>(4 - column))) != 0U)
                {
                    g.setColour(active.withAlpha(0.10f * alpha));
                    g.fillEllipse(cell.expanded(dot_size * 0.58f));
                    g.setColour(active.withMultipliedAlpha(alpha));
                    g.fillRoundedRectangle(cell, dot_size * 0.18f);
                }
            }
        }
        x += glyph_width + spacing;
    }
}

void DrawInsetWell(juce::Graphics& g,
                   juce::Rectangle<float> bounds,
                   float radius)
{
    juce::Path path;
    path.addRoundedRectangle(bounds, radius);
    g.setColour(Palette::Forest().withAlpha(0.075f));
    g.fillPath(path, juce::AffineTransform::translation(0.0f, 1.0f));
    juce::ColourGradient face(Palette::Paper().darker(0.015f),
                              bounds.getX(),
                              bounds.getY(),
                              Palette::PaperLight(),
                              bounds.getRight(),
                              bounds.getBottom(),
                              false);
    g.setGradientFill(face);
    g.fillPath(path);
    g.setColour(Palette::Forest().withAlpha(0.12f));
    g.drawRoundedRectangle(bounds, radius, 0.8f);
    g.setColour(Palette::PaperLight().withAlpha(0.7f));
    g.drawLine(bounds.getX() + radius,
               bounds.getBottom() - 0.6f,
               bounds.getRight() - radius,
               bounds.getBottom() - 0.6f,
               0.8f);
}

void DrawTerrazzoFragment(juce::Graphics& g,
                          juce::Point<float> centre,
                          float size,
                          float rotation,
                          juce::Colour colour)
{
    juce::Path fragment;
    fragment.startNewSubPath(-0.54f * size, -0.18f * size);
    fragment.lineTo(-0.18f * size, -0.55f * size);
    fragment.lineTo(0.47f * size, -0.28f * size);
    fragment.lineTo(0.56f * size, 0.24f * size);
    fragment.lineTo(0.05f * size, 0.52f * size);
    fragment.lineTo(-0.46f * size, 0.32f * size);
    fragment.closeSubPath();
    fragment.applyTransform(
        juce::AffineTransform::rotation(rotation).translated(
            centre.x, centre.y));
    juce::DropShadow(Palette::Forest().withAlpha(0.13f), 2, {1, 2})
        .drawForPath(g, fragment);
    g.setColour(colour.withAlpha(0.84f));
    g.fillPath(fragment);
    g.setColour(Palette::PaperLight().withAlpha(0.55f));
    g.strokePath(fragment, juce::PathStrokeType(0.75f));
}

void DrawMachineGlyph(juce::Graphics& g,
                      StructureId structure,
                      juce::Rectangle<float> bounds,
                      float alpha)
{
    juce::Graphics::ScopedSaveState saved(g);
    g.reduceClipRegion(bounds.toNearestInt());
    const auto centre = bounds.getCentre();
    const float size = juce::jmin(bounds.getWidth(), bounds.getHeight());

    if(structure == StructureId::Modaline
       || structure == StructureId::Glassine)
    {
        juce::Path rear;
        rear.addEllipse(centre.x - size * 0.10f,
                        centre.y - size * 0.43f,
                        size * 0.55f,
                        size * 0.55f);
        DrawRaisedPath(g, rear, Palette::Sand(), alpha);

        juce::Path half;
        half.addPieSegment(centre.x - size * 0.43f,
                           centre.y - size * 0.05f,
                           size * 0.75f,
                           size * 0.75f,
                           juce::MathConstants<float>::pi,
                           juce::MathConstants<float>::twoPi,
                           0.0f);
        DrawRaisedPath(g,
                       half,
                       structure == StructureId::Glassine
                           ? Palette::Indigo()
                           : Palette::Forest(),
                       alpha);

        juce::Path disc;
        disc.addEllipse(centre.x - size * 0.42f,
                        centre.y - size * 0.08f,
                        size * 0.44f,
                        size * 0.44f);
        DrawRaisedPath(g, disc, Palette::Terracotta(), alpha);
        if(structure == StructureId::Glassine)
        {
            g.setColour(Palette::Ochre().withAlpha(alpha));
            g.drawLine(bounds.getX() + size * 0.08f,
                       bounds.getBottom() - size * 0.12f,
                       bounds.getRight() - size * 0.05f,
                       bounds.getY() + size * 0.16f,
                       juce::jmax(1.0f, size * 0.035f));
        }
        return;
    }

    if(structure == StructureId::Stringline)
    {
        juce::Path bridge;
        bridge.addRoundedRectangle(bounds.reduced(size * 0.10f,
                                                  size * 0.30f),
                                   size * 0.10f);
        DrawRaisedPath(g, bridge, Palette::Terracotta(), alpha);
        for(int line = -2; line <= 2; ++line)
        {
            const float y
                = centre.y + static_cast<float>(line) * size * 0.085f;
            juce::Path string;
            string.startNewSubPath(bounds.getX() + size * 0.04f, y);
            string.quadraticTo(centre.x,
                               y + (line % 2 == 0 ? -1.0f : 1.0f)
                                       * size * 0.12f,
                               bounds.getRight() - size * 0.04f,
                               y);
            g.setColour(Palette::Indigo().withAlpha(0.74f * alpha));
            g.strokePath(string, juce::PathStrokeType(1.1f));
        }
        return;
    }

    juce::Path outer;
    outer.addEllipse(bounds.reduced(size * 0.08f));
    DrawRaisedPath(g, outer, Palette::Indigo(), alpha);
    juce::Path inner;
    inner.addEllipse(bounds.reduced(size * 0.26f));
    DrawRaisedPath(g, inner, Palette::Ochre(), alpha);
    g.setColour(Palette::PaperLight().withAlpha(alpha));
    juce::Path phase;
    phase.startNewSubPath(bounds.getX() + size * 0.14f, centre.y);
    phase.cubicTo(centre.x - size * 0.18f,
                  centre.y - size * 0.34f,
                  centre.x + size * 0.18f,
                  centre.y + size * 0.34f,
                  bounds.getRight() - size * 0.14f,
                  centre.y);
    g.strokePath(phase, juce::PathStrokeType(size * 0.035f));
}

juce::String FormatEditorValue(const EditorControlDescriptor& descriptor,
                               double value)
{
    if(descriptor.id == EditorControlId::FilterEnabled)
        return value >= 0.5 ? "ON" : "OFF";
    if(descriptor.id == EditorControlId::Pan)
    {
        if(std::abs(value) < 0.005)
            return "C";
        return juce::String(value < 0.0 ? "L " : "R ")
               + juce::String(std::abs(value) * 100.0, 0);
    }
    double displayed = value * descriptor.display_scale;
    const double visible_step
        = static_cast<double>(descriptor.step)
          * static_cast<double>(descriptor.display_scale);
    if(std::abs(displayed) < visible_step * 0.5)
        displayed = 0.0;
    juce::String text
        = descriptor.decimals == 0U
              ? juce::String(static_cast<int64_t>(std::llround(displayed)))
              : juce::String(displayed,
                             static_cast<int>(descriptor.decimals));
    if(descriptor.unit != nullptr && descriptor.unit[0] != '\0')
        text += juce::String(" ") + descriptor.unit;
    return text;
}

EditorialButton::EditorialButton(const juce::String& text, Style style)
    : juce::Button(text), style_(style)
{
    setTitle(text);
    setWantsKeyboardFocus(true);
}

void EditorialButton::paintButton(juce::Graphics& g,
                                  bool is_mouse_over,
                                  bool is_button_down)
{
    auto bounds = getLocalBounds().toFloat().reduced(1.0f);
    const float alpha = isEnabled() ? 1.0f : 0.38f;
    if(style_ == Style::Display || style_ == Style::DisplayFilled)
    {
        const bool compact_key = bounds.getHeight() <= 12.0f;
        const bool active = getToggleState()
                            || style_ == Style::DisplayFilled;
        g.setColour(Palette::DisplayCell().withAlpha(
            (is_mouse_over ? 0.42f : 0.24f) * alpha));
        g.fillRoundedRectangle(
            bounds.translated(0.0f, is_button_down ? 1.0f : 0.0f),
            4.0f);
        if(active)
        {
            g.setColour(Palette::DisplayAmber().withAlpha(0.11f * alpha));
            g.fillRoundedRectangle(bounds.reduced(1.0f), 3.0f);
        }
        const auto ink = active ? Palette::DisplayAmber()
                                : Palette::DisplaySeaGlass();
        g.setColour(ink.withAlpha((active ? 0.78f : 0.42f) * alpha));
        g.drawRoundedRectangle(bounds, 4.0f, active ? 1.0f : 0.75f);
        DrawDotMatrixText(g,
                          getButtonText(),
                          compact_key ? bounds.reduced(3.0f, 2.0f)
                                      : bounds.reduced(5.0f, 3.0f),
                          compact_key ? 0.60f : 0.68f,
                          ink,
                          juce::Justification::centred,
                          alpha);
        return;
    }
    if(style_ == Style::Filled)
    {
        juce::Path path;
        path.addRoundedRectangle(bounds, 9.0f);
        juce::DropShadow(Palette::Forest().withAlpha(0.16f * alpha),
                         5,
                         {1, is_button_down ? 1 : 3})
            .drawForPath(g, path);
        g.setColour(Palette::Indigo().withMultipliedAlpha(alpha));
        g.fillPath(path);
        if(is_mouse_over)
        {
            g.setColour(Palette::PaperLight().withAlpha(0.08f));
            g.fillPath(path);
        }
        g.setColour(Palette::PaperLight().withMultipliedAlpha(alpha));
    }
    else if(style_ == Style::Outline)
    {
        if(is_mouse_over || getToggleState())
        {
            g.setColour(Palette::PaperLight().withAlpha(0.62f * alpha));
            g.fillRoundedRectangle(bounds, 9.0f);
        }
        g.setColour(Palette::Indigo().withMultipliedAlpha(alpha));
        g.drawRoundedRectangle(bounds, 9.0f, 1.25f);
    }
    else
    {
        if(getToggleState())
        {
            g.setColour(Palette::Terracotta().withMultipliedAlpha(alpha));
            g.fillRect(bounds.getX(), bounds.getBottom() - 2.0f,
                       bounds.getWidth(), 2.0f);
        }
        else if(is_mouse_over)
        {
            g.setColour(Palette::Indigo().withAlpha(0.07f * alpha));
            g.fillRoundedRectangle(bounds, 5.0f);
        }
        g.setColour(Palette::Indigo().withMultipliedAlpha(alpha));
    }
    g.setFont(LabelFont(style_ == Style::Text ? 13.0f : 12.0f, true));
    g.drawFittedText(getButtonText().toUpperCase(),
                     getLocalBounds().reduced(8, 2),
                     juce::Justification::centred,
                     1,
                     0.72f);
}

MidiMapRow::MidiMapRow(uint8_t part)
    : part_(juce::jmin<uint8_t>(part, 3U)), midi_channel_(part_)
{
    setName("Part " + juce::String(static_cast<int>(part_ + 1U))
            + " MIDI receive channel");
    setWantsKeyboardFocus(true);
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void MidiMapRow::SetContent(uint8_t midi_channel,
                            StructureId machine,
                            const juce::String& patch,
                            bool selected)
{
    midi_channel = juce::jmin<uint8_t>(midi_channel, 15U);
    if(midi_channel_ == midi_channel && machine_ == machine
       && patch_ == patch && selected_ == selected)
        return;
    midi_channel_ = midi_channel;
    machine_ = machine;
    patch_ = patch;
    selected_ = selected;
    setTitle("Part " + juce::String(static_cast<int>(part_ + 1U))
             + ", MIDI channel "
             + juce::String(static_cast<int>(midi_channel_ + 1U)));
    repaint();
}

void MidiMapRow::paint(juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced(1.0f);
    const float alpha = isEnabled() ? 1.0f : 0.46f;
    const auto active_amber = Palette::DisplayAmber().brighter(0.14f);
    const auto active_glass = Palette::DisplaySeaGlass().brighter(0.20f);
    g.setColour((selected_ ? active_amber
                           : Palette::DisplayCell())
                    .withAlpha(selected_ ? 0.20f * alpha
                                         : 0.24f * alpha));
    g.fillRoundedRectangle(bounds, 4.0f);
    g.setColour((selected_ ? active_amber
                           : Palette::DisplayCell())
                    .withAlpha((selected_ ? 0.92f : 0.52f) * alpha));
    g.drawRoundedRectangle(bounds, 4.0f, selected_ ? 1.2f : 0.7f);

    DrawDotMatrixText(g,
                      "P" + juce::String(static_cast<int>(part_ + 1U)),
                      {bounds.getX() + 10.0f,
                       bounds.getY() + 8.0f,
                       34.0f,
                      12.0f},
                      0.70f,
                      selected_ ? active_amber
                                : Palette::DisplaySeaGlass(),
                      juce::Justification::centredLeft,
                      (selected_ ? 1.0f : 0.58f) * alpha);

    decrement_bounds_ = {bounds.getX() + 49.0f,
                         bounds.getY() + 5.0f,
                         28.0f,
                         bounds.getHeight() - 10.0f};
    increment_bounds_ = {bounds.getX() + 139.0f,
                         bounds.getY() + 5.0f,
                         28.0f,
                         bounds.getHeight() - 10.0f};
    if(selected_)
    {
        g.setColour(active_amber.withAlpha(0.09f * alpha));
        g.fillRoundedRectangle(decrement_bounds_, 3.0f);
        g.fillRoundedRectangle(increment_bounds_, 3.0f);
    }
    g.setColour((selected_ ? active_amber : Palette::DisplayCell())
                    .withAlpha((selected_ ? 0.88f : 0.50f) * alpha));
    g.drawRoundedRectangle(decrement_bounds_, 3.0f, 0.8f);
    g.drawRoundedRectangle(increment_bounds_, 3.0f, 0.8f);
    DrawDotMatrixText(g,
                      "<",
                      decrement_bounds_,
                      0.64f,
                      selected_ ? active_amber : Palette::DisplayAmber(),
                      juce::Justification::centred,
                      (selected_ ? 1.0f : 0.46f) * alpha);
    DrawDotMatrixText(g,
                      ">",
                      increment_bounds_,
                      0.64f,
                      selected_ ? active_amber : Palette::DisplayAmber(),
                      juce::Justification::centred,
                      (selected_ ? 1.0f : 0.46f) * alpha);
    DrawDotMatrixText(g,
                      "CH "
                          + juce::String(
                                static_cast<int>(midi_channel_ + 1U))
                                .paddedLeft('0', 2),
                      {bounds.getX() + 80.0f,
                       bounds.getY() + 7.0f,
                       57.0f,
                       14.0f},
                      0.72f,
                      selected_ ? active_glass
                                : Palette::DisplaySeaGlass(),
                      juce::Justification::centred,
                      (selected_ ? 1.0f : 0.62f) * alpha);
    DrawDotMatrixText(g,
                      EditorStructureName(machine_),
                      {bounds.getX() + 181.0f,
                       bounds.getY() + 6.0f,
                       100.0f,
                       11.0f},
                      0.58f,
                      selected_ ? active_amber
                                : Palette::DisplaySeaGlass(),
                      juce::Justification::centredLeft,
                      (selected_ ? 1.0f : 0.60f) * alpha);
    DrawDotMatrixText(g,
                      patch_.toUpperCase(),
                      {bounds.getX() + 181.0f,
                       bounds.getY() + 20.0f,
                       bounds.getWidth() - 192.0f,
                       10.0f},
                      0.50f,
                      selected_ ? active_glass
                                : Palette::DisplaySeaGlass(),
                      juce::Justification::centredLeft,
                      (selected_ ? 0.94f : 0.48f) * alpha);

    if(hasKeyboardFocus(true))
    {
        g.setColour((selected_ ? active_amber
                               : Palette::DisplaySeaGlass())
                        .withAlpha((selected_ ? 0.96f : 0.72f) * alpha));
        g.drawRoundedRectangle(bounds.reduced(2.0f), 3.0f, 0.8f);
    }
}

void MidiMapRow::ChangeChannel(int delta)
{
    const int changed = juce::jlimit(
        0, 15, static_cast<int>(midi_channel_) + delta);
    if(changed == midi_channel_)
        return;
    if(onSelected)
        onSelected();
    if(onChannelChanged)
        onChannelChanged(static_cast<uint8_t>(changed));
}

void MidiMapRow::mouseDown(const juce::MouseEvent& event)
{
    grabKeyboardFocus();
    if(decrement_bounds_.contains(event.position))
        ChangeChannel(-1);
    else if(increment_bounds_.contains(event.position))
        ChangeChannel(1);
    else if(onSelected)
        onSelected();
}

void MidiMapRow::mouseWheelMove(
    const juce::MouseEvent&,
    const juce::MouseWheelDetails& wheel)
{
    if(wheel.deltaY != 0.0f)
        ChangeChannel(wheel.deltaY > 0.0f ? 1 : -1);
}

bool MidiMapRow::keyPressed(const juce::KeyPress& key)
{
    if(key == juce::KeyPress::leftKey)
        ChangeChannel(-1);
    else if(key == juce::KeyPress::rightKey)
        ChangeChannel(1);
    else if(key == juce::KeyPress::returnKey
            || key == juce::KeyPress::spaceKey)
    {
        if(onSelected)
            onSelected();
    }
    else
        return false;
    return true;
}

MachineChoice::MachineChoice(StructureId structure)
    : juce::Button(EditorStructureName(structure)), structure_(structure)
{
    setTitle(EditorStructureName(structure));
    setWantsKeyboardFocus(true);
}

void MachineChoice::paintButton(juce::Graphics& g,
                                bool is_mouse_over,
                                bool is_button_down)
{
    auto bounds = getLocalBounds().toFloat().reduced(2.0f);
    const bool selected = getToggleState();
    const float alpha = isEnabled() ? 1.0f : 0.58f;
    if(selected)
        DrawMaterialCard(g,
                         bounds.translated(0.0f, is_button_down ? 1.0f : 0.0f),
                         11.0f,
                         true,
                         Palette::PaperLight());
    else if(is_mouse_over)
    {
        g.setColour(Palette::PaperLight().withAlpha(0.58f * alpha));
        g.fillRoundedRectangle(bounds, 10.0f);
    }

    DrawMachineGlyph(g,
                     structure_,
                     bounds.removeFromTop(bounds.getHeight() * 0.48f)
                         .reduced(18.0f, 5.0f),
                     alpha);
    g.setColour(Palette::Forest().withMultipliedAlpha(alpha));
    g.setFont(DisplayFont(16.0f, true));
    g.drawFittedText(EditorStructureName(structure_),
                     bounds.removeFromTop(25.0f).toNearestInt(),
                     juce::Justification::centred,
                     1,
                     0.65f);
    g.setColour((selected ? Palette::Indigo() : Palette::BodyInk())
                    .withMultipliedAlpha(alpha));
    g.setFont(LabelFont(9.5f, true));
    g.drawFittedText(EditorStructureEyebrow(structure_),
                     bounds.reduced(3.0f, 0.0f).toNearestInt(),
                     juce::Justification::centredTop,
                     2,
                     0.62f);
}

ParameterSlider::ParameterSlider(EditorControlId id)
    : descriptor_(FindEditorControlDescriptor(id))
{
    jassert(descriptor_ != nullptr);
    setSliderStyle(juce::Slider::LinearHorizontal);
    setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
    setNormalisableRange(MakeEditorRange(*descriptor_));
    setName(descriptor_->label);
    setWantsKeyboardFocus(true);
    // The entire parameter row is the drag target. Relative motion avoids the
    // thumb springing toward the initial click, and a consistent full-scale
    // distance makes narrow and wide family columns feel alike.
    setSliderSnapsToMousePosition(false);
    setMouseDragSensitivity(160);
    setMouseCursor(juce::MouseCursor::LeftRightResizeCursor);
}

LibraryDismissArea::LibraryDismissArea()
    : juce::Button("Dismiss patch library")
{
    setTitle("Close patch browser");
    setWantsKeyboardFocus(false);
    setAccessible(false);
}

PatchAperture::PatchAperture() : juce::Button("Patch library")
{
    setWantsKeyboardFocus(true);
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void PatchAperture::SetContent(const juce::String& collection,
                               const juce::String& scope,
                               const juce::String& name,
                               const juce::String& machine,
                               int part,
                               const juce::String& state,
                               bool drifted,
                               bool open)
{
    collection_ = collection;
    scope_ = scope;
    name_ = name;
    machine_ = machine;
    part_ = juce::jlimit(1, 4, part);
    state_ = state;
    drifted_ = drifted;
    open_ = open;
    repaint();
}

void PatchAperture::SetMidiMap(
    const std::array<uint8_t, 4>& channels,
    const std::array<StructureId, 4>& machines,
    bool midi_mode)
{
    midi_channels_ = channels;
    midi_machines_ = machines;
    midi_mode_ = midi_mode;
    repaint();
}

void PatchAperture::paintButton(juce::Graphics& g,
                                bool is_mouse_over,
                                bool is_button_down)
{
    const auto bounds = getLocalBounds().toFloat().reduced(3.0f);
    if(is_mouse_over || is_button_down)
    {
        g.setColour(Palette::DisplayAmber().withAlpha(
            is_button_down ? 0.12f : 0.055f));
        g.fillRoundedRectangle(bounds.reduced(2.0f), 6.0f);
    }
    if(!open_ && hasKeyboardFocus(true))
    {
        g.setColour(Palette::DisplayAmber().withAlpha(0.34f));
        g.drawRoundedRectangle(bounds, 8.0f, 1.2f);
    }

    const auto active_part_index
        = static_cast<std::size_t>(part_ - 1);
    DrawDotMatrixText(g,
                      "PART " + juce::String(part_) + " / CH "
                          + juce::String(static_cast<int>(
                                midi_channels_[active_part_index]
                                + 1U)),
                      juce::Rectangle<float>(open_
                                                 ? bounds.getRight()
                                                       - 218.0f
                                                 : bounds.getRight()
                                                       - 102.0f,
                                             bounds.getY() + 9.0f,
                                             open_ ? 105.0f : 91.0f,
                                             10.0f),
                      0.64f,
                      Palette::DisplayAmber(),
                      juce::Justification::centredRight,
                      0.88f);
    // The persistent page keys own the first row of the compact display.
    // Content begins below them; the expanded surface paints its own single
    // context row so no small labels share or straddle a baseline.
    const auto name_bounds = juce::Rectangle<float>(
        bounds.getX() + 11.0f,
        bounds.getY() + 32.0f,
        bounds.getWidth() - 22.0f,
        18.0f);
    if(!open_ && midi_mode_)
    {
        DrawDotMatrixText(g,
                          "MIDI INPUT MAP",
                          name_bounds,
                          1.05f,
                          Palette::DisplaySeaGlass().brighter(0.18f),
                          juce::Justification::centredLeft,
                          0.96f);
        const float map_y = bounds.getBottom() - 33.0f;
        const float column_width = (bounds.getWidth() - 22.0f) * 0.5f;
        for(uint8_t part = 0U; part < 4U; ++part)
        {
            const float column = static_cast<float>(part % 2U);
            const float row = static_cast<float>(part / 2U);
            DrawDotMatrixText(
                g,
                "P" + juce::String(static_cast<int>(part + 1U))
                    + "  CH "
                    + juce::String(
                          static_cast<int>(midi_channels_[part] + 1U))
                          .paddedLeft('0', 2)
                    + "  " + EditorStructureName(midi_machines_[part]),
                {name_bounds.getX() + column * column_width,
                 map_y + row * 16.0f,
                 column_width - 8.0f,
                 10.0f},
                0.54f,
                part + 1U == static_cast<uint8_t>(part_)
                    ? Palette::DisplayAmber()
                    : Palette::DisplaySeaGlass(),
                juce::Justification::centredLeft,
                part + 1U == static_cast<uint8_t>(part_) ? 0.88f
                                                         : 0.62f);
        }
    }
    else if(!open_)
    {
        DrawDotMatrixText(g,
                          name_,
                          name_bounds,
                          1.50f,
                          Palette::DisplaySeaGlass().brighter(0.20f),
                          juce::Justification::centredLeft,
                          1.0f);
    }
    if(drifted_ && !midi_mode_ && !open_)
    {
        // A small lens sits at the Patch name's superscript position. The
        // halo plus bright core remains legible without changing the loaded
        // artifact's name or overloading the device-sync status below.
        const float centre_x = juce::jmin(
            name_bounds.getRight() - 3.5f,
            name_bounds.getX()
                + DotTextWidth(name_.toUpperCase(), 1.50f) + 7.0f);
        const float centre_y = name_bounds.getY() + 2.8f;
        g.setColour(Palette::Terracotta().withAlpha(0.22f));
        g.fillEllipse(centre_x - 4.0f,
                      centre_y - 4.0f,
                      8.0f,
                      8.0f);
        g.setColour(Palette::DisplayAmber().withAlpha(0.96f));
        g.fillEllipse(centre_x - 1.8f,
                      centre_y - 1.8f,
                      3.6f,
                      3.6f);
        g.setColour(Palette::DisplaySeaGlass().withAlpha(0.48f));
        g.drawEllipse(centre_x - 2.6f,
                      centre_y - 2.6f,
                      5.2f,
                      5.2f,
                      0.7f);
    }
    if(!open_ && !midi_mode_)
    {
        DrawDotMatrixText(
            g,
            collection_ + " / " + scope_ + " / "
                + (scope_ == "PERFORMANCE" ? "4 PARTS" : machine_),
            juce::Rectangle<float>(bounds.getX() + 11.0f,
                                   bounds.getBottom() - 33.0f,
                                   270.0f,
                                   10.0f),
            0.58f,
            Palette::DisplaySeaGlass(),
            juce::Justification::centredLeft,
            0.68f);
        DrawDotMatrixText(
            g,
            "STATE / " + state_,
            juce::Rectangle<float>(bounds.getRight() - 155.0f,
                                   bounds.getBottom() - 33.0f,
                                   144.0f,
                                   10.0f),
            0.58f,
            state_ == "EDITED" ? Palette::DisplayAmber()
                                : Palette::DisplaySeaGlass(),
            juce::Justification::centredRight,
            0.68f);
        juce::String channel_map;
        for(std::size_t part = 0U; part < midi_channels_.size(); ++part)
        {
            if(part != 0U)
                channel_map += "  ";
            channel_map += "P" + juce::String(static_cast<int>(part + 1U))
                           + ":"
                           + juce::String(static_cast<int>(
                                 midi_channels_[part] + 1U))
                                 .paddedLeft('0', 2);
        }
        DrawDotMatrixText(
            g,
            channel_map,
            juce::Rectangle<float>(bounds.getX() + 11.0f,
                                   bounds.getBottom() - 15.0f,
                                   300.0f,
                                   10.0f),
            0.58f,
            Palette::DisplaySeaGlass(),
            juce::Justification::centredLeft,
            0.72f);
        DrawDotMatrixText(
            g,
            "BROWSE >",
            juce::Rectangle<float>(bounds.getRight() - 96.0f,
                                   bounds.getBottom() - 15.0f,
                                   85.0f,
                                   10.0f),
            0.58f,
            Palette::DisplaySeaGlass(),
            juce::Justification::centredRight,
            0.68f);
    }
}

LibraryDisplay::LibraryDisplay()
{
    setWantsKeyboardFocus(true);
}

void LibraryDisplay::SetRows(std::vector<Row> rows,
                             const juce::String& title,
                             const juce::String& empty_message)
{
    rows_ = std::move(rows);
    title_ = title;
    empty_message_ = empty_message;
    first_visible_row_ = 0;
    EnsureSelectedVisible();
    repaint();
}

int LibraryDisplay::SelectedRow() const
{
    for(std::size_t index = 0U; index < rows_.size(); ++index)
    {
        if(rows_[index].selected)
            return static_cast<int>(index);
    }
    return rows_.empty() ? -1 : 0;
}

void LibraryDisplay::paint(juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    auto header = bounds.reduced(7.0f, 4.0f).removeFromTop(14.0f);
    DrawDotMatrixText(g,
                      title_,
                      header,
                      0.72f,
                      Palette::DisplayAmber());

    const int capacity = VisibleRowCapacity();
    const int visible_end = juce::jmin(
        static_cast<int>(rows_.size()), first_visible_row_ + capacity);
    const juce::String position
        = rows_.empty()
              ? juce::String("0 ITEMS")
              : juce::String(first_visible_row_ + 1).paddedLeft('0', 2)
                    + "-"
                    + juce::String(visible_end).paddedLeft('0', 2)
                    + " / "
                    + juce::String(static_cast<int>(rows_.size()))
                          .paddedLeft('0', 2);
    DrawDotMatrixText(g,
                      position,
                      header,
                      0.62f,
                      Palette::DisplaySeaGlass(),
                      juce::Justification::centredRight,
                      0.72f);

    row_bounds_.clear();
    auto content = bounds.reduced(7.0f, 4.0f);
    content.removeFromTop(18.0f);
    auto selected_area = content.removeFromBottom(30.0f);
    content.removeFromBottom(3.0f);
    const auto rows_viewport = content;
    auto rows_area = rows_viewport;
    if(rows_.empty())
    {
        DrawDotMatrixText(g,
                          empty_message_,
                          rows_area.reduced(8.0f),
                          1.05f,
                          Palette::DisplaySeaGlass(),
                          juce::Justification::centred,
                          0.72f);
        return;
    }

    constexpr float row_height = 24.0f;
    for(int index = first_visible_row_; index < visible_end; ++index)
    {
        auto row = rows_area.removeFromTop(row_height);
        row_bounds_.push_back(row);
        const auto& item = rows_[static_cast<std::size_t>(index)];
        const bool selected = item.selected;
        if(selected)
        {
            g.setColour(Palette::DisplayAmber().withAlpha(0.11f));
            g.fillRoundedRectangle(row.reduced(2.0f), 3.5f);
            g.setColour(Palette::DisplayAmber().withAlpha(0.52f));
            g.drawRoundedRectangle(row.reduced(2.0f), 3.5f, 0.8f);
        }
        const auto colour = selected ? Palette::DisplayAmber()
                                     : Palette::DisplaySeaGlass();
        DrawDotMatrixText(g,
                          selected ? ">" + item.number
                                   : " " + item.number,
                          row.withWidth(56.0f).reduced(7.0f, 3.0f),
                          0.70f,
                          colour,
                          juce::Justification::centredLeft,
                          selected ? 1.0f : 0.70f);
        DrawDotMatrixText(g,
                          item.name,
                          juce::Rectangle<float>(row.getX() + 57.0f,
                                                 row.getY() + 3.0f,
                                                 row.getWidth() - 162.0f,
                                                 row.getHeight() - 6.0f),
                          0.78f,
                          colour,
                          juce::Justification::centredLeft,
                          selected ? 1.0f : 0.78f);
        DrawDotMatrixText(g,
                          item.detail,
                          juce::Rectangle<float>(row.getRight() - 106.0f,
                                                 row.getY() + 4.0f,
                                                 96.0f,
                                                 row.getHeight() - 8.0f),
                          0.66f,
                          selected ? Palette::DisplayAmber()
                                   : Palette::DisplaySeaGlass(),
                          juce::Justification::centredRight,
                          selected ? 0.90f : 0.58f);
    }

    if(static_cast<int>(rows_.size()) > capacity)
    {
        const auto track = juce::Rectangle<float>(
                                                  rows_viewport.getRight()
                                                      - 4.0f,
                                                  rows_viewport.getY() + 3.0f,
                                                  2.0f,
                                                  rows_viewport.getHeight()
                                                      - 6.0f);
        g.setColour(Palette::DisplayCell().withAlpha(0.62f));
        g.fillRoundedRectangle(track, 1.0f);
        const float visible_fraction
            = static_cast<float>(capacity)
              / static_cast<float>(rows_.size());
        const float thumb_height = juce::jmax(
            24.0f, track.getHeight() * visible_fraction);
        const int maximum_first
            = static_cast<int>(rows_.size()) - capacity;
        const float scroll_fraction
            = maximum_first <= 0
                  ? 0.0f
                  : static_cast<float>(first_visible_row_)
                        / static_cast<float>(maximum_first);
        const auto thumb = juce::Rectangle<float>(
            track.getX() - 1.0f,
            track.getY()
                + (track.getHeight() - thumb_height) * scroll_fraction,
            4.0f,
            thumb_height);
        g.setColour(Palette::DisplayAmber().withAlpha(0.74f));
        g.fillRoundedRectangle(thumb, 2.0f);
    }

    const int selected_index = SelectedRow();
    if(selected_index >= 0
       && selected_index < static_cast<int>(rows_.size()))
    {
        const auto& selected
            = rows_[static_cast<std::size_t>(selected_index)];
        auto panel = selected_area.reduced(1.0f, 0.5f);
        g.setColour(Palette::DisplayCell().withAlpha(0.18f));
        g.fillRoundedRectangle(panel, 4.0f);
        panel = panel.reduced(7.0f, 2.0f);
        auto name_line = panel.removeFromTop(12.0f);
        DrawDotMatrixText(g,
                          "> " + selected.name,
                          name_line.withTrimmedRight(112.0f),
                          0.62f,
                          Palette::DisplayAmber(),
                          juce::Justification::centredLeft,
                          0.90f);
        DrawDotMatrixText(g,
                          selected.detail,
                          name_line,
                          0.66f,
                          Palette::DisplaySeaGlass(),
                          juce::Justification::centredRight,
                          0.72f);
        auto context_line = panel.removeFromTop(11.0f);
        DrawDotMatrixText(g,
                          selected.source,
                          context_line.withTrimmedRight(172.0f),
                          0.49f,
                          Palette::DisplaySeaGlass(),
                          juce::Justification::centredLeft,
                          0.58f);
        DrawDotMatrixText(g,
                          selected.action,
                          context_line,
                          0.49f,
                          Palette::DisplayAmber(),
                          juce::Justification::centredRight,
                          0.70f);
    }
}

void LibraryDisplay::mouseDown(const juce::MouseEvent& event)
{
    grabKeyboardFocus();
    const int row = RowAt(event.position);
    if(row >= 0)
        SelectRow(row);
}

void LibraryDisplay::mouseDoubleClick(const juce::MouseEvent& event)
{
    const int row = RowAt(event.position);
    if(row < 0)
        return;
    SelectRow(row);
    if(onRowActivated)
        onRowActivated(row);
}

void LibraryDisplay::mouseWheelMove(
    const juce::MouseEvent& event,
    const juce::MouseWheelDetails& wheel)
{
    juce::ignoreUnused(event);
    if(std::abs(wheel.deltaY) > 0.001f)
        ScrollBy(wheel.deltaY < 0.0f ? 1 : -1);
}

bool LibraryDisplay::keyPressed(const juce::KeyPress& key)
{
    if(rows_.empty())
        return false;
    const int current = juce::jmax(0, SelectedRow());
    if(key == juce::KeyPress::upKey)
    {
        SelectRow(juce::jmax(0, current - 1));
        return true;
    }
    if(key == juce::KeyPress::downKey)
    {
        SelectRow(juce::jmin(static_cast<int>(rows_.size()) - 1,
                             current + 1));
        return true;
    }
    if(key == juce::KeyPress::pageUpKey)
    {
        SelectRow(juce::jmax(0, current - VisibleRowCapacity()));
        return true;
    }
    if(key == juce::KeyPress::pageDownKey)
    {
        SelectRow(juce::jmin(static_cast<int>(rows_.size()) - 1,
                             current + VisibleRowCapacity()));
        return true;
    }
    if(key == juce::KeyPress::homeKey)
    {
        SelectRow(0);
        return true;
    }
    if(key == juce::KeyPress::endKey)
    {
        SelectRow(static_cast<int>(rows_.size()) - 1);
        return true;
    }
    if(key == juce::KeyPress::returnKey)
    {
        if(onRowActivated)
            onRowActivated(current);
        return true;
    }
    return false;
}

int LibraryDisplay::RowAt(juce::Point<float> position) const
{
    for(std::size_t index = 0U; index < row_bounds_.size(); ++index)
    {
        if(row_bounds_[index].contains(position))
            return first_visible_row_ + static_cast<int>(index);
    }
    return -1;
}

int LibraryDisplay::VisibleRowCapacity() const
{
    auto content = getLocalBounds().toFloat();
    content = content.reduced(7.0f, 4.0f);
    content.removeFromTop(18.0f);
    content.removeFromBottom(30.0f);
    content.removeFromBottom(3.0f);
    return juce::jmax(1,
                      static_cast<int>(std::floor(
                          content.getHeight() / 24.0f)));
}

void LibraryDisplay::EnsureSelectedVisible()
{
    if(rows_.empty())
    {
        first_visible_row_ = 0;
        return;
    }
    const int capacity = VisibleRowCapacity();
    const int maximum_first = juce::jmax(
        0, static_cast<int>(rows_.size()) - capacity);
    const int selected = juce::jmax(0, SelectedRow());
    if(selected < first_visible_row_)
        first_visible_row_ = selected;
    else if(selected >= first_visible_row_ + capacity)
        first_visible_row_ = selected - capacity + 1;
    first_visible_row_ = juce::jlimit(
        0, maximum_first, first_visible_row_);
}

void LibraryDisplay::ScrollBy(int rows)
{
    const int maximum_first = juce::jmax(
        0,
        static_cast<int>(rows_.size()) - VisibleRowCapacity());
    const int next = juce::jlimit(
        0, maximum_first, first_visible_row_ + rows);
    if(next == first_visible_row_)
        return;
    first_visible_row_ = next;
    repaint();
}

void LibraryDisplay::SelectRow(int row)
{
    if(row < 0 || row >= static_cast<int>(rows_.size()))
        return;
    for(std::size_t index = 0U; index < rows_.size(); ++index)
        rows_[index].selected = static_cast<int>(index) == row;
    EnsureSelectedVisible();
    repaint();
    if(onRowSelected)
        onRowSelected(row);
}

void ParameterSlider::paint(juce::Graphics& g)
{
    const float alpha = isEnabled() ? 1.0f : 0.56f;
    const auto local_bounds = getLocalBounds().toFloat();
    const float compact = juce::jlimit(0.72f, 1.0f,
                                       local_bounds.getHeight() / 54.0f);

    // Establish the lane first, then fit both text bands into the space above
    // it. This makes the separation geometric rather than dependent on paint
    // order or a font's particular descender metrics.
    constexpr float kTrackHeight = 5.0f;
    constexpr float kTrackBottomClearance = 7.0f;
    constexpr float kTrackSideClearance = 5.0f;
    const auto track = juce::Rectangle<float>(
        local_bounds.getX() + kTrackSideClearance,
        local_bounds.getBottom() - kTrackBottomClearance - kTrackHeight,
        local_bounds.getWidth() - 2.0f * kTrackSideClearance,
        kTrackHeight);
    const auto heading = juce::Rectangle<float>(
        local_bounds.getX(),
        local_bounds.getY(),
        local_bounds.getWidth(),
        14.0f * compact);
    g.setColour(Palette::BodyInk().withMultipliedAlpha(alpha));
    g.setFont(LabelFont(9.5f * compact, true));
    g.drawFittedText(juce::String(descriptor_->label).toUpperCase(),
                     heading.toNearestInt(),
                     juce::Justification::centredLeft,
                     1,
                     0.72f);
    g.setColour((descriptor_->lifecycle == EditorLifecycle::Live
                     ? Palette::Terracotta()
                     : Palette::Indigo())
                    .withMultipliedAlpha(alpha * 0.86f));
    g.setFont(LabelFont(8.0f * compact, true));
    g.drawFittedText(EditorLifecycleText(descriptor_->lifecycle),
                     heading.toNearestInt(),
                     juce::Justification::centredRight,
                     1,
                     0.72f);

    const auto value_area = juce::Rectangle<float>(
        local_bounds.getX(),
        heading.getBottom(),
        local_bounds.getWidth(),
        juce::jmax(1.0f, track.getY() - heading.getBottom() - 1.25f));
    g.setColour(Palette::Forest().withMultipliedAlpha(alpha));
    g.setFont(ValueFont(juce::jmin(21.0f * compact,
                                   value_area.getHeight() * 0.92f)));
    g.drawFittedText(FormatEditorValue(*descriptor_, getValue()),
                     value_area.toNearestInt(),
                     juce::Justification::centredLeft,
                     1,
                     0.72f);

    // Keep the complete handle and its lower shadow inside the component clip.
    // Dense parameter rows previously centred the lane only a few pixels above
    // the lower edge, shaving the circular handle at the component boundary.
    DrawInsetWell(g, track, track.getHeight() * 0.5f);
    // Draw from the Slider's own NormalisableRange. Using a separate true-log
    // transform here made the visible handle disagree with JUCE's skewed mouse
    // mapping; Phasine Attack's 0.2--4000 ms span exposed that as an apparently
    // immovable control.
    const float normalized = juce::jlimit(
        0.0f,
        1.0f,
        static_cast<float>(valueToProportionOfLength(getValue())));
    auto active = track.reduced(1.5f);
    active.setWidth(juce::jmax(1.0f, active.getWidth() * normalized));
    g.setColour(Palette::Terracotta().withMultipliedAlpha(alpha * 0.84f));
    g.fillRoundedRectangle(active, active.getHeight() * 0.5f);

    const float knob_x = track.getX() + normalized * track.getWidth();
    juce::Path knob;
    knob.addEllipse(knob_x - 4.5f, track.getCentreY() - 4.5f, 9.0f, 9.0f);
    juce::DropShadow(Palette::Forest().withAlpha(0.20f * alpha), 3, {1, 2})
        .drawForPath(g, knob);
    juce::ColourGradient knob_face(Palette::PaperLight(),
                                   knob_x - 2.0f,
                                   track.getCentreY() - 3.0f,
                                   Palette::Sand(),
                                   knob_x + 2.0f,
                                   track.getCentreY() + 4.0f,
                                   false);
    g.setGradientFill(knob_face);
    g.fillPath(knob);
    g.setColour(Palette::Indigo().withMultipliedAlpha(alpha));
    g.strokePath(knob, juce::PathStrokeType(0.9f));
}

} // namespace ui
} // namespace controller
} // namespace variasynth
