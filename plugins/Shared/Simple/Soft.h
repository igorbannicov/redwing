#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <atomic>
#include <cmath>
#include "../Catalogue.h"
#include "../Embedded.h"

// The soft look of our plugins for plain JUCE components: a light body, a header with a spaced name,
// raised cards with soft shadows and an accent under the title, round knobs with a dotted scale, switches, pills.
// Inside the host's dark theme (the environment variable DAW_DARK=1) the palette turns dark.
// The same file is in Guitar and Bass: keep them in step.
namespace soft
{
// English is the key, translations are Shared's Resources/lang/<code>.txt
inline juce::String tr (const juce::String& english)
{
    static const auto table = []
    {
        const auto name = Catalogue::chosen() + ".txt";
        for (int i = 0; i < Embedded::ui.count; ++i)
            if (name == Embedded::ui.files[i].name)
                return Catalogue::parse (std::string ((const char*) Embedded::ui.files[i].data, Embedded::ui.files[i].size));
        return std::map<std::string, std::string>();
    }();
    const auto it = table.find (english.toStdString());
    return it == table.end() ? english : juce::String::fromUTF8 (it->second.c_str());
}

struct Palette
{
    juce::Colour frameTop, frameBottom, bodyTop, bodyBottom, cardTop, cardBottom, ink, inkDim, groove, screenTop, screenBottom, shade, highlight, well;
};

inline const Palette lightPalette { juce::Colour (0xffe4e9f2), juce::Colour (0xffcdd5e3), juce::Colour (0xfff2f5fa), juce::Colour (0xffdbe1ec),
                                    juce::Colour (0xfffcfdff), juce::Colour (0xffe7ebf3), juce::Colour (0xff2a3140), juce::Colour (0xff687287),
                                    juce::Colour (0xffbcc4d3), juce::Colour (0xffdfe5ef), juce::Colour (0xfff2f5fa), juce::Colour (0xff1b2438),
                                    juce::Colour (0xffffffff), juce::Colour (0xffd2d9e6) };
inline const Palette darkPalette { juce::Colour (0xff3a3a3a), juce::Colour (0xff323232), juce::Colour (0xff2d2d2d), juce::Colour (0xff272727),
                                   juce::Colour (0xff434343), juce::Colour (0xff393939), juce::Colour (0xffe2e2e2), juce::Colour (0xffa2a2a2),
                                   juce::Colour (0xff5b5b5b), juce::Colour (0xff1d1d1d), juce::Colour (0xff2a2a2a), juce::Colour (0xff000000),
                                   juce::Colour (0xff4a4a4a), juce::Colour (0xff1f1f1f) };

// True while the host's dark theme is on (looked at a few times a second)
inline bool dark()
{
    static std::atomic<bool> on { false };
    static std::atomic<juce::uint32> checked { 0 };
    const auto now = juce::Time::getMillisecondCounter();
    if (checked.load() == 0 || now - checked.load() > 250)
    {
        checked = now;
        on = juce::SystemStats::getEnvironmentVariable ("DAW_DARK", {}) == "1";
    }
    return on.load();
}

// The host's skin (DAW_SKIN): 0 soft, 1 vatra, 2 lumen, 3 linen; looked at a few times a second
inline int skin()
{
    static std::atomic<int> k { 0 };
    static std::atomic<juce::uint32> checked { 0 };
    const auto now = juce::Time::getMillisecondCounter();
    if (checked.load() == 0 || now - checked.load() > 250)
    {
        checked = now;
        const auto name = juce::SystemStats::getEnvironmentVariable ("DAW_SKIN", {});
        k = name == "vatra" ? 1 : name == "lumen" ? 2 : name == "linen" ? 3 : 0;
    }
    return k.load();
}

inline const Palette vatraPalette { juce::Colour (0xffa6a6a4), juce::Colour (0xff949492), juce::Colour (0xffb8b8b6), juce::Colour (0xffa0a09e),
                                    juce::Colour (0xffcbcbc9), juce::Colour (0xffb6b6b4), juce::Colour (0xff1a1a1a), juce::Colour (0xff4a4a48),
                                    juce::Colour (0xff7e7e7c), juce::Colour (0xff8f8f8d), juce::Colour (0xffa8a8a6), juce::Colour (0xff000000),
                                    juce::Colour (0xffc4c4c2), juce::Colour (0xff8d8d8b) };
inline const Palette lumenPalette { juce::Colour (0xfff6f6f7), juce::Colour (0xffe9eaec), juce::Colour (0xfff1f1f2), juce::Colour (0xffe5e6e9),
                                    juce::Colour (0xfffbfbfc), juce::Colour (0xffdcdde1), juce::Colour (0xff2b2d31), juce::Colour (0xff85878d),
                                    juce::Colour (0xffc5c7cc), juce::Colour (0xffdfe0e4), juce::Colour (0xfff1f1f2), juce::Colour (0xff202428),
                                    juce::Colour (0xffffffff), juce::Colour (0xffd3d5da) };
inline const Palette linenPalette { juce::Colour (0xffe9e5dd), juce::Colour (0xffdfdad0), juce::Colour (0xffe6e1d8), juce::Colour (0xffdcd7cd),
                                    juce::Colour (0xfff3f1ee), juce::Colour (0xffe9e6e1), juce::Colour (0xff4a4846), juce::Colour (0xff9a9690),
                                    juce::Colour (0xffd3cec5), juce::Colour (0xffdcd7cd), juce::Colour (0xffeeebe6), juce::Colour (0xff504632),
                                    juce::Colour (0xffffffff), juce::Colour (0xffd9d4ca) };

inline const Palette& pal()
{
    switch (skin())
    {
        case 1: return vatraPalette;
        case 2: return lumenPalette;
        case 3: return linenPalette;
        default: return dark() ? darkPalette : lightPalette;
    }
}

// The Redwing mark shown in front of the plugin name: a ring that reads on the light look, a plate on the dark one
inline const juce::Image& mark()
{
    static const auto load = [] (const char* name)
    {
        const auto* f = Embedded::find (Embedded::ui, name);
        return f != nullptr ? juce::ImageFileFormat::loadFrom (f->data, f->size) : juce::Image();
    };
    static const juce::Image light = load ("mark-light.png"), plate = load ("mark-dark.png");
    return dark() ? plate : light;
}

const juce::Colour orange { 0xffff7a2e }, amber { 0xffffb020 }, green { 0xff5fcf6a }, blue { 0xff3d9bff }, violet { 0xffa35cff }, teal { 0xff19c6b7 }, pink { 0xffff5c8a };

#if JUCE_WINDOWS
constexpr const char* uiFont = "Segoe UI";
#else
constexpr const char* uiFont = "Noto Sans";   // a missing font gives NaN metrics on Linux
#endif

inline juce::Font font (float height, bool bold = false)
{
    return juce::Font (juce::FontOptions (uiFont, height, bold ? juce::Font::bold : juce::Font::plain));
}

// Text with space between the letters, as on the module titles; drawSpaced translates, drawRaw does not (product names)
inline void drawRaw (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r, const juce::Font& f, juce::Colour colour,
                        float spacing, juce::Justification j = juce::Justification::centredLeft)
{
    float width = -spacing;
    for (auto c : text)
        width += juce::GlyphArrangement::getStringWidth (f, juce::String::charToString (c)) + spacing;
    float x = r.getX();
    if (j.testFlags (juce::Justification::horizontallyCentred))
        x = r.getCentreX() - width * 0.5f;
    else if (j.testFlags (juce::Justification::right))
        x = r.getRight() - width;
    const float baseline = r.getCentreY() + (f.getAscent() - f.getDescent()) * 0.5f;
    g.setColour (colour);
    for (auto c : text)
    {
        juce::GlyphArrangement ga;
        const auto s = juce::String::charToString (c);
        ga.addLineOfText (f, s, x, baseline);
        ga.draw (g);
        x += juce::GlyphArrangement::getStringWidth (f, s) + spacing;
    }
}

inline void drawSpaced (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r, const juce::Font& f, juce::Colour colour,
                        float spacing, juce::Justification j = juce::Justification::centredLeft)
{
    drawRaw (g, tr (text), r, f, colour, spacing, j);
}

inline void shadow (juce::Graphics& g, juce::Rectangle<float> r, float radius, float size, float strength, float dy)
{
    constexpr int layers = 7;
    for (int i = layers; i >= 1; --i)
    {
        const float pad = size * (float) i / (float) layers;
        g.setColour (pal().shade.withAlpha (strength / (float) layers));
        g.fillRoundedRectangle (r.expanded (pad).translated (0.0f, dy), radius + pad);
    }
}

inline void gradient (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour top, juce::Colour bottom)
{
    g.setGradientFill (juce::ColourGradient (top, r.getX(), r.getY(), bottom, r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, radius);
}

// A card standing on the body
inline void raised (juce::Graphics& g, juce::Rectangle<float> r, float radius = 3.0f)
{
    const auto& p = pal();
    shadow (g, r, radius, 7.0f, 0.18f, 3.0f);
    gradient (g, r, radius, p.cardTop, p.cardBottom);
    g.setColour (p.highlight.withAlpha (0.9f));
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
}

// A recess in the body
inline void inset (juce::Graphics& g, juce::Rectangle<float> r, float radius = 3.0f)
{
    const auto& p = pal();
    g.setColour (p.well);
    g.fillRoundedRectangle (r, radius);
    g.setColour (p.groove);
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
}

// A light recessed display with the accent glowing at its foot
inline void screen (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour accent, float radius = 3.0f)
{
    const auto& p = pal();
    g.setColour (p.groove);
    g.fillRoundedRectangle (r.expanded (1.0f), radius + 1.0f);
    gradient (g, r, radius, p.screenTop, p.screenBottom);
    g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.2f), r.getCentreX(), r.getBottom(), accent.withAlpha (0.0f), r.getCentreX() - r.getWidth() * 0.55f, r.getBottom(), true));
    g.fillRoundedRectangle (r, radius);
}

// A card with its title and the accent underneath
inline void card (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, juce::Colour accent)
{
    raised (g, r);
    drawSpaced (g, title, { r.getX() + 22.0f, r.getY() + 12.0f, r.getWidth() - 44.0f, 22.0f }, font (14.0f, true), pal().ink, 2.4f);
    g.setColour (accent);
    g.fillRoundedRectangle (r.getX() + 22.0f, r.getY() + 36.0f, 22.0f, 3.0f, 1.5f);
}

// The window: body, then the header band with the spaced name, a code on the right and a coloured line under it
inline void paintWindow (juce::Graphics& g, int width, int height, const juce::String& name, const juce::String& code, juce::Colour line, int headerHeight = 76)
{
    const auto& p = pal();
    g.setGradientFill (juce::ColourGradient (p.bodyTop, 0.0f, 0.0f, p.bodyBottom, 0.0f, (float) height, false));
    g.fillAll();
    g.setGradientFill (juce::ColourGradient (p.frameTop, 0.0f, 0.0f, p.frameBottom, 0.0f, (float) headerHeight, false));
    g.fillRect (0, 0, width, headerHeight);
    g.setColour (line);
    g.fillRect (0, headerHeight - 2, width, 2);
    const float markSize = 54.0f;
    g.drawImage (mark(), juce::Rectangle<float> (22.0f, ((float) headerHeight - 2.0f - markSize) / 2.0f, markSize, markSize), juce::RectanglePlacement::stretchToFit);
    drawRaw (g, name, { 22.0f + markSize + 14.0f, 14.0f, (float) width * 0.6f, (float) headerHeight - 26.0f }, font (26.0f, true), p.ink, 7.0f);
    drawSpaced (g, code, { (float) width - 220.0f, 14.0f, 198.0f, (float) headerHeight - 26.0f }, font (15.0f), p.inkDim, 4.0f, juce::Justification::centredRight);
}

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel()
    {
        setDefaultSansSerifTypefaceName (uiFont);
        applyColours();
    }

    void applyColours()
    {
        const auto& p = pal();
        setColour (juce::ResizableWindow::backgroundColourId, p.bodyTop);
        setColour (juce::Label::textColourId, p.ink);
        setColour (juce::ComboBox::textColourId, p.ink);
        setColour (juce::ComboBox::arrowColourId, orange);
        setColour (juce::PopupMenu::backgroundColourId, p.cardTop);
        setColour (juce::PopupMenu::textColourId, p.ink);
        setColour (juce::PopupMenu::headerTextColourId, p.inkDim);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, orange.withAlpha (0.85f));
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour (juce::TextButton::textColourOffId, p.ink);
        setColour (juce::ToggleButton::textColourId, p.inkDim);
        setColour (juce::AlertWindow::backgroundColourId, p.bodyTop);
        setColour (juce::AlertWindow::textColourId, p.ink);
    }

    juce::Font getLabelFont (juce::Label&) override { return font (13.0f); }
    juce::Font getPopupMenuFont() override { return font (14.5f); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (15.0f, true); }
    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return font (juce::jmin (13.0f, (float) h * 0.5f), true); }

    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
    {
        g.fillAll (pal().cardTop);
        g.setColour (pal().groove);
        g.drawRect (0, 0, w, h, 1);
    }

    // A pill with the text in the middle and an orange arrow
    void drawComboBox (juce::Graphics& g, int w, int h, bool down, int, int, int, int, juce::ComboBox& box) override
    {
        const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (2.0f);
        pill (g, r, box.isMouseOver (true), down, false, orange);
        juce::Path arrow;
        const float cx = r.getRight() - 16.0f, cy = r.getCentreY();
        arrow.addTriangle (cx - 5.0f, cy - 2.5f, cx + 5.0f, cy - 2.5f, cx, cy + 3.5f);
        g.setColour (box.findColour (juce::ComboBox::arrowColourId));
        g.fillPath (arrow);
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (8, 1, box.getWidth() - 34, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
        label.setJustificationType (juce::Justification::centred);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool highlighted, bool down) override
    {
        const bool on = b.getToggleState();
        pill (g, b.getLocalBounds().toFloat().reduced (2.0f), highlighted, down, on, b.findColour (juce::TextButton::buttonOnColourId));
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        drawSpaced (g, b.getButtonText().toUpperCase(), b.getLocalBounds().toFloat(), getTextButtonFont (b, b.getHeight()),
                    b.getToggleState() ? juce::Colours::white : pal().ink, 1.6f, juce::Justification::centred);
    }

    // A switch with its label to the right
    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool) override
    {
        const auto r = b.getLocalBounds().toFloat();
        const auto accent = b.findColour (juce::ToggleButton::tickColourId);
        const juce::Rectangle<float> track (r.getX() + 2.0f, r.getCentreY() - 9.0f, 36.0f, 18.0f);
        if (b.getToggleState())
        {
            gradient (g, track, 9.0f, accent.brighter (0.1f), accent.darker (0.1f));
            g.setColour (accent.withAlpha (0.35f));
            g.drawRoundedRectangle (track.expanded (1.5f), 10.0f, 1.5f);
        }
        else
            inset (g, track, 9.0f);
        const float x = b.getToggleState() ? track.getRight() - 9.0f : track.getX() + 9.0f;
        g.setColour (pal().shade.withAlpha (0.25f));
        g.fillEllipse (x - 8.0f, r.getCentreY() - 6.5f, 16.0f, 16.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, x, r.getCentreY() - 7.0f, juce::Colour (0xffdfe5ee), x, r.getCentreY() + 7.0f, false));
        g.fillEllipse (x - 7.0f, r.getCentreY() - 7.0f, 14.0f, 14.0f);
        drawSpaced (g, b.getButtonText().toUpperCase(), r.withTrimmedLeft (48.0f), font (12.5f, true), highlighted ? pal().ink : pal().inkDim, 2.0f);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s) override
    {
        const auto& p = pal();
        const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);
        const float size = (float) juce::jmin (w, h);
        const juce::Point<float> c ((float) x + (float) w * 0.5f, (float) y + (float) h * 0.5f);
        const float outer = size * 0.5f - 3.0f, face = outer * 0.74f;
        const float a = start + (end - start) * pos;

        if (const auto sk = skin(); sk != 0)   // the host's skin: Vatra dark grey, Lumen black bezel with a pastel cap, Linen light matte
        {
            const float r = size * 0.5f - 2.0f;
            if (sk == 3 || sk == 1)
            {
                const float rr = r, kk = r * (sk == 1 ? 0.67f : 0.74f);
                juce::Path arc;
                arc.addCentredArc (c.x, c.y, rr, rr, 0.0f, start, a, true);
                g.setColour (sk == 1 ? juce::Colour (0xffc27040) : accent);
                g.strokePath (arc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                const juce::Rectangle<float> kr (c.x - kk, c.y - kk, kk * 2.0f, kk * 2.0f);
                for (int i = 3; i >= 1; --i)
                {
                    g.setColour (p.shade.withAlpha (0.08f));
                    g.fillEllipse (kr.expanded ((float) i * 1.6f).translated (0.0f, 0.6f));
                }
                if (sk == 1)
                    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5e5e5d), c.x - kk * 0.3f, c.y - kk * 0.44f, juce::Colour (0xff2e2e2d), c.x + kk, c.y + kk, true));
                else
                {
                    g.setColour (juce::Colour (0xffe2dfda));
                    g.fillEllipse (kr.expanded (3.0f));
                    g.setColour (juce::Colour (0xffc4bfb5));   // an even edge all round: the knob reads as a disc centred on its scale
                    g.drawEllipse (kr.expanded (3.0f), 1.0f);
                    g.setGradientFill (juce::ColourGradient (juce::Colours::white, c.x - kk * 0.3f, c.y - kk * 0.45f, juce::Colour (0xffdedbd6), c.x + kk, c.y + kk, true));
                }
                g.fillEllipse (kr);
                g.setColour (juce::Colours::black.withAlpha (sk == 1 ? 0.5f : 0.08f));
                g.drawEllipse (kr, 1.0f);
                juce::Path tick;
                tick.addRoundedRectangle (-1.3f, -kk + 3.0f, 2.6f, kk * 0.45f, 1.3f);
                g.setColour (sk == 1 ? juce::Colour (0xffc27040) : juce::Colour (0xff3b3a38));
                g.fillPath (tick, juce::AffineTransform::rotation (a).translated (c.x, c.y));
            }
            else
            {
                const float cap = r * 0.6f, ring = r - 2.0f;
                const juce::Rectangle<float> bez (c.x - ring, c.y - ring, ring * 2.0f, ring * 2.0f);
                for (int i = 3; i >= 1; --i)
                {
                    g.setColour (p.shade.withAlpha (0.1f));
                    g.fillEllipse (bez.expanded ((float) i * 1.6f).translated (0.0f, 0.8f));
                }
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xff55575d), c.x - ring * 0.2f, c.y - ring * 0.5f, juce::Colour (0xff08080a), c.x + ring, c.y + ring, true));
                g.fillEllipse (bez);
                g.setGradientFill (juce::ColourGradient (juce::Colour (0xffb4f0cf), c.x - cap * 0.3f, c.y - cap * 0.4f, juce::Colour (0xff4fcf8c), c.x + cap, c.y + cap, true));
                g.fillEllipse (c.x - cap, c.y - cap, cap * 2.0f, cap * 2.0f);
                juce::Path notch;
                notch.addTriangle (-3.4f, -cap + 1.0f, 0.0f, -ring + 1.0f, 3.4f, -cap + 1.0f);
                g.setColour (juce::Colour (0xff58d395));
                g.fillPath (notch, juce::AffineTransform::rotation (a).translated (c.x, c.y));
            }
            return;
        }

        // the dotted scale, with the lit part in the accent as an arc
        for (int i = 0; i <= 20; ++i)
        {
            const float t = start + (end - start) * (float) i / 20.0f;
            g.setColour (p.groove);
            g.fillEllipse (c.x + std::sin (t) * outer - 1.2f, c.y - std::cos (t) * outer - 1.2f, 2.4f, 2.4f);
        }
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, outer * 0.9f, outer * 0.9f, 0.0f, start, a, true);
        g.setColour (accent.withAlpha (0.25f));
        g.strokePath (arc, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (accent);
        g.strokePath (arc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // the raised disc with a dished top and a dark mark
        const juce::Rectangle<float> k (c.x - face, c.y - face, face * 2.0f, face * 2.0f);
        shadow (g, k, face, 4.0f, 0.2f, 2.5f);
        g.setGradientFill (juce::ColourGradient (p.highlight, c.x - face * 0.3f, c.y - face * 0.4f, p.cardBottom.darker (0.1f), c.x + face, c.y + face, true));
        g.fillEllipse (k);
        g.setColour (p.highlight.withAlpha (0.95f));
        g.drawEllipse (k.reduced (0.5f), 1.0f);
        const auto dish = k.reduced (face * 0.26f);
        g.setGradientFill (juce::ColourGradient (p.cardBottom, dish.getX(), dish.getY(), p.cardTop, dish.getX(), dish.getBottom(), false));
        g.fillEllipse (dish);
        g.setColour (p.inkDim.withAlpha (0.35f));
        g.drawEllipse (dish, 1.0f);
        juce::Path tick;
        tick.addRoundedRectangle (-1.4f, -face * 0.64f, 2.8f, face * 0.36f, 1.4f);
        g.setColour (p.ink);
        g.fillPath (tick, juce::AffineTransform::rotation (a).translated (c.x, c.y));
    }

    // A rounded button on the body; lit = the accent
    static void pill (juce::Graphics& g, juce::Rectangle<float> r, bool hover, bool down, bool lit, juce::Colour accent)
    {
        const auto& p = pal();
        const float radius = juce::jmin (9.0f, r.getHeight() * 0.32f);
        const auto face = down ? r.translated (0.0f, 1.0f) : r;
        if (lit)
        {
            shadow (g, face, radius, 5.0f, 0.2f, 2.0f);
            gradient (g, face, radius, accent.brighter (0.12f), accent.darker (0.08f));
            return;
        }
        shadow (g, face, radius, down ? 2.0f : 4.0f, down ? 0.12f : 0.2f, down ? 0.5f : 1.5f);
        gradient (g, face, radius, hover ? p.highlight : p.cardTop, down ? p.cardBottom.darker (0.05f) : p.cardBottom);
        g.setColour (p.highlight.withAlpha (0.9f));
        g.drawRoundedRectangle (face.reduced (0.5f), radius, 1.0f);
    }
};

// A knob with its caption (spaced capitals) and its value underneath; a click on it (no drag) types the value
class Knob : public juce::Component, private juce::Slider::Listener
{
public:
    Knob (const juce::String& captionText, juce::Colour accentColour) : caption (captionText), accent (accentColour)
    {
        slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
        slider.setVelocityModeParameters (0.1, 1, 0.0, true, juce::ModifierKeys::shiftModifier);
        slider.addListener (this);
        slider.addMouseListener (this, false);
        addAndMakeVisible (slider);
    }

    void mouseDown (const juce::MouseEvent&) override { ++clickId; }   // cancels a field that was about to open

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.eventComponent != &slider || e.mouseWasDraggedSinceMouseDown() || e.mods.isPopupMenu() || e.getNumberOfClicks() != 1)
            return;
        juce::Timer::callAfterDelay (juce::MouseEvent::getDoubleClickTimeout() + 40,   // a double-click resets instead
                                     [safe = juce::Component::SafePointer<Knob> (this), id = clickId]
                                     {
                                         if (safe != nullptr && safe->clickId == id)
                                             safe->typeValue();
                                     });
    }

    juce::Slider slider;

    void resized() override
    {
        const int d = juce::jmin (getWidth(), getHeight() - 44);
        slider.setBounds ((getWidth() - d) / 2, 0, d, d);
    }

    void paint (juce::Graphics& g) override
    {
        const auto& p = pal();
        const float top = (float) slider.getBottom();
        drawSpaced (g, caption.toUpperCase(), { 0.0f, top + 2.0f, (float) getWidth(), 20.0f }, font (12.5f, true), p.inkDim, 2.6f, juce::Justification::centred);
        g.setColour (p.inkDim);
        g.setFont (font (13.0f));
        g.drawText (slider.getTextFromValue (slider.getValue()), 0, (int) top + 20, getWidth(), 20, juce::Justification::centred);
    }

private:
    void sliderValueChanged (juce::Slider*) override { repaint(); }

    void typeValue()
    {
        entry = std::make_unique<juce::TextEditor>();
        entry->setFont (font (13.0f));
        entry->setJustification (juce::Justification::centred);
        entry->setColour (juce::TextEditor::outlineColourId, accent);
        entry->setText (slider.getTextFromValue (slider.getValue()), false);
        entry->setBounds (0, slider.getBottom() + 18, getWidth(), 24);
        entry->onReturnKey = [this] { endEntry (true); };
        entry->onEscapeKey = [this] { endEntry (false); };
        entry->onFocusLost = [this] { endEntry (true); };
        addAndMakeVisible (*entry);
        entry->grabKeyboardFocus();
        entry->selectAll();
    }

    void endEntry (bool accept)
    {
        if (entry == nullptr)
            return;
        auto finished = std::move (entry);
        if (accept)
            slider.setValue (slider.getValueFromText (finished->getText().replaceCharacter (',', '.')), juce::sendNotificationSync);
        juce::MessageManager::callAsync ([finished = std::make_shared<std::unique_ptr<juce::TextEditor>> (std::move (finished))] {});   // not deleted inside its own callback
    }

    juce::String caption;
    juce::Colour accent;
    std::unique_ptr<juce::TextEditor> entry;
    int clickId = 0;
};
}
