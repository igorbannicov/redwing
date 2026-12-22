#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../../../Shared/Ui/Soft.h"
#include "../../../Shared/Embedded.h"

// The look of the other plugins (Shared/Ui/Soft.h): a light body, raised cards, round dials with a dotted scale, soft
// pills for buttons. The colours go through the host's dark mode when they are used (DarkMode), as everywhere else.
namespace mst::ui
{
// A palette colour: the light one, turned for the dark theme whenever it is drawn with
struct Tint
{
    juce::Colour base;
    operator juce::Colour() const { return DarkMode::apply(base); }
    juce::Colour withAlpha(float a) const { return juce::Colour(*this).withAlpha(a); }
    juce::Colour brighter(float amount = 0.4f) const { return juce::Colour(*this).brighter(amount); }
    juce::Colour darker(float amount = 0.4f) const { return juce::Colour(*this).darker(amount); }
};

inline const auto lightPal = look::palette(look::Skin::soft, false);   // the one palette
inline const Tint bg { lightPal.bodyTop }, panel { lightPal.cardTop }, edge { lightPal.groove },
    text { lightPal.ink }, dim { lightPal.inkDim }, accent { juce::Colour(0xffff7a2e) }, hot { juce::Colour(0xffe5484d) };

// the screen the spectrum is drawn on: light, as the scopes of the other plugins
inline const Tint screenLight { lightPal.screenTop }, screenDark { lightPal.screenBottom };

inline const juce::Colour bandColour[4] = { juce::Colour(0xff3d9bff), juce::Colour(0xff5fcf6a), juce::Colour(0xffffb020), juce::Colour(0xffff5c8a) };
inline const juce::Colour eqColour[6] = { juce::Colour(0xffa35cff), juce::Colour(0xff3d9bff), juce::Colour(0xff19c6b7), juce::Colour(0xff5fcf6a), juce::Colour(0xffffb020), juce::Colour(0xffff5c8a) };

inline juce::Font font(float size, bool bold = false)
{
    return juce::Font(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain));
}
inline juce::Font mono(float size)
{
    return juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), size, juce::Font::plain));
}

inline Rect toRect(juce::Rectangle<float> r) { return Rect(r.getX(), r.getY(), r.getRight(), r.getBottom()); }
inline Color toColor(juce::Colour c) { return Color(c.getAlpha(), c.getRed(), c.getGreen(), c.getBlue()); }
// Canvas turns its colours for the dark theme itself, so a palette colour goes in as the light one
inline Color toColor(const Tint& t) { return toColor(t.base); }

// A colour for the helpers below: a palette colour or a plain one
struct Ink
{
    Color c;
    Ink(const Tint& t) : c(toColor(t)) {}
    Ink(juce::Colour k) : c(toColor(k)) {}
};

// A card standing on the body, with a short line of the module's colour under where its title goes
inline void drawCard(juce::Graphics& g, juce::Rectangle<float> r, Ink colour)
{
    Canvas c(g);
    Soft::raised(c, toRect(r.reduced(1.f)), 6.f);
    c.FillRect(colour.c, Rect(r.getX() + 12.f, r.getY() + 31.f, r.getX() + 36.f, r.getY() + 33.f));
    g.setColour(text);
}

// A light recessed display
inline void drawScreen(juce::Graphics& g, juce::Rectangle<float> r, Ink colour)
{
    Canvas c(g);
    Soft::screen(c, toRect(r), 4.f, colour.c);
}

// A title in capitals with a little space between the letters
inline void drawTitle(juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, Ink colour, bool left = true)
{
    Canvas c(g);
    Hud::spacedRaw(c, Hud::font(12.f, true, colour.c, left ? Align::Near : Align::Center), s.toUpperCase().toStdString(), toRect(r), 0.18f);
}

// The window: the light body and the header band (look::header)
inline void drawWindow(juce::Graphics& g, int width, int barHeight, const std::string& name, Ink colour)
{
    Canvas c(g);
    Soft::fillGradient(c, Rect(0.f, 0.f, (float) width, (float) g.getClipBounds().getBottom()), 0.f, Soft::bodyTop, Soft::bodyBottom);
    const Rect bar(0.f, 0.f, (float) width, (float) barHeight);
    Soft::fillGradient(c, bar, 0.f, Soft::frameTop, Soft::frameBottom);
    static const auto load = [](const char* file)
    {
        const auto* f = Embedded::find(Embedded::ui, file);
        return f != nullptr ? juce::ImageFileFormat::loadFrom(f->data, f->size) : juce::Image();
    };
    static const juce::Image light = load("mark-light.png"), plate = load("mark-dark.png");
    look::header(g, look::palette(look::skin(), DarkMode::active()), { 22.f, 0.f, (float) width - 44.f, (float) barHeight }, DarkMode::active() ? plate : light, name, {});
}

inline void drawBar(juce::Graphics& g, juce::Rectangle<float> r, float fraction, Ink c, bool vertical)
{
    Canvas canvas(g);
    Soft::inset(canvas, toRect(r), 3.f);
    fraction = juce::jlimit(0.f, 1.f, fraction);
    if (const auto sk = look::skin(); sk != look::Skin::soft && sk != look::Skin::classic && sk != look::Skin::linen)   // rows of LEDs
    {
        look::ledRow(g, sk, r.reduced(1.f), fraction, 0.f, false, vertical);
        return;
    }
    const auto fill = vertical ? r.withTrimmedTop(r.getHeight() * (1.f - fraction)) : r.withWidth(r.getWidth() * fraction);
    if (fraction > 0.f)
        canvas.FillRect(c.c, toRect(fill.reduced(1.f)));
}

struct Look : juce::LookAndFeel_V4
{
    Look()
    {
        setColour(juce::Slider::textBoxTextColourId, text);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour(juce::Label::textColourId, text);
        setColour(juce::TextEditor::highlightColourId, accent.withAlpha(0.4f));
        setColour(juce::PopupMenu::backgroundColourId, panel);
        setColour(juce::PopupMenu::textColourId, text);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, accent);
        setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour(juce::TooltipWindow::backgroundColourId, panel);
        setColour(juce::TooltipWindow::textColourId, text);
        setColour(juce::TooltipWindow::outlineColourId, edge);
    }

    juce::Font getTextButtonFont(juce::TextButton&, int h) override { return font(juce::jmin(13.f, (float) h * 0.55f), true); }
    juce::Font getComboBoxFont(juce::ComboBox&) override { return font(13.f, true); }
    juce::Font getPopupMenuFont() override { return font(14.f); }

    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hover, bool down) override
    {
        Canvas c(g);
        const bool on = b.getToggleState();
        const auto lit = b.findColour(juce::TextButton::buttonOnColourId);
        const float opacity = b.isEnabled() ? 1.f : 0.45f;
        Soft::pill(c, toRect(b.getLocalBounds().toFloat()), 0, hover && b.isEnabled(), down, on, toColor(lit), opacity);
    }

    void drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        const bool on = b.getToggleState();
        g.setFont(getTextButtonFont(b, b.getHeight()));
        g.setColour(on ? juce::Colours::white : juce::Colour(text));
        g.setOpacity(b.isEnabled() ? 1.f : 0.45f);
        g.drawFittedText(b.getButtonText(), b.getLocalBounds().reduced(3, 0), juce::Justification::centred, 1);
    }

    void drawComboBox(juce::Graphics& g, int w, int h, bool down, int, int, int, int, juce::ComboBox& box) override
    {
        Canvas c(g);
        Soft::pill(c, Rect(0.f, 0.f, (float) w, (float) h), 0, box.isMouseOver(), down, false, toColor(accent), box.isEnabled() ? 1.f : 0.45f);
        const float x = (float) w - 14.f, y = (float) h * 0.5f;
        c.FillTriangle(toColor(accent), x - 4.f, y - 2.f, x + 4.f, y - 2.f, x, y + 3.f);
    }

    void positionComboBoxText(juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds(8, 1, box.getWidth() - 30, box.getHeight() - 2);
        label.setFont(getComboBoxFont(box));
    }

    void drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool, bool) override
    {
        const auto area = b.getLocalBounds().toFloat();
        const auto track = juce::Rectangle<float>(34.f, 18.f).withCentre(area.getCentre());
        look::toggle(g, SkinUi::palette(), track, b.getToggleState(), b.findColour(juce::ToggleButton::tickColourId), b.isEnabled() ? 1.f : 0.45f);
    }

    // a dial: dotted scale, the arc of the value in the colour of the module, a round light knob with a mark
    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        look::rotary(g, SkinUi::palette(), look::skin(), x, y, w, h, pos, a0, a1, s.getMinimum() < 0 && s.getMaximum() > 0, s.findColour(juce::Slider::rotarySliderFillColourId));
    }

    // a groove with the part up to the thumb in the module's colour, and a round thumb
    void drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        look::linearSlider(g, SkinUi::palette(), look::skin(), x, y, w, h, pos, style == juce::Slider::LinearVertical, s.findColour(juce::Slider::trackColourId), s.isEnabled());
    }
};
}
