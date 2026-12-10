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

inline const Tint bg { juce::Colour(0xfff2f5fa) }, panel { juce::Colour(0xfffcfdff) }, edge { juce::Colour(0xffbcc4d3) },
    text { juce::Colour(0xff2a3140) }, dim { juce::Colour(0xff687287) }, accent { juce::Colour(0xffff7a2e) }, hot { juce::Colour(0xffe5484d) };

// the screen the spectrum is drawn on: light, as the scopes of the other plugins
inline const Tint screenLight { juce::Colour(0xffdfe5ef) }, screenDark { juce::Colour(0xfff2f5fa) };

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

// The window: the light body and a bar on top with the mark, the name and a line of the plugin's colour under it
inline void drawWindow(juce::Graphics& g, int width, int barHeight, const std::string& name, Ink colour)
{
    Canvas c(g);
    Soft::fillGradient(c, Rect(0.f, 0.f, (float) width, (float) g.getClipBounds().getBottom()), 0.f, Soft::bodyTop, Soft::bodyBottom);
    const Rect bar(0.f, 0.f, (float) width, (float) barHeight);
    Soft::fillGradient(c, bar, 0.f, Soft::frameTop, Soft::frameBottom);
    c.FillRect(Hud::alpha(colour.c, 0.9f), Rect(0.f, bar.B, (float) width, bar.B + 2.f));
    static const auto load = [](const char* file)
    {
        const auto* f = Embedded::find(Embedded::ui, file);
        return f != nullptr ? juce::ImageFileFormat::loadFrom(f->data, f->size) : juce::Image();
    };
    static const juce::Image light = load("mark-light.png"), plate = load("mark-dark.png");
    const float mark = bar.H() - 8.f;
    g.drawImage(DarkMode::active() ? plate : light, juce::Rectangle<float>(12.f, bar.T + 4.f, mark, mark), juce::RectanglePlacement::centred);
    Hud::spacedRaw(c, Hud::font(bar.H() * 0.42f, true, Soft::ink, Align::Near), name, Rect(12.f + mark + 10.f, bar.T, 240.f, bar.B), 0.14f);
}

inline void drawBar(juce::Graphics& g, juce::Rectangle<float> r, float fraction, Ink c, bool vertical)
{
    Canvas canvas(g);
    Soft::inset(canvas, toRect(r), 3.f);
    fraction = juce::jlimit(0.f, 1.f, fraction);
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
        // a rounded track and a round light thumb (light in the dark theme too)
        const auto area = b.getLocalBounds().toFloat();
        const auto track = juce::Rectangle<float>(34.f, 18.f).withCentre(area.getCentre());
        const bool on = b.getToggleState();
        const float opacity = b.isEnabled() ? 1.f : 0.45f;
        const juce::Colour lit = b.findColour(juce::ToggleButton::tickColourId);
        if (on)
        {
            g.setGradientFill(juce::ColourGradient(lit.brighter(0.1f), track.getX(), track.getY(), lit.darker(0.1f), track.getX(), track.getBottom(), false));
            g.fillRoundedRectangle(track, 9.f);
            g.setColour(lit.withAlpha(0.35f));
            g.drawRoundedRectangle(track.expanded(1.f), 10.f, 1.5f);
        }
        else
        {
            g.setColour(juce::Colour(DarkMode::apply(juce::Colour(0xffd2d9e6))));
            g.fillRoundedRectangle(track, 9.f);
            g.setColour(juce::Colour(DarkMode::apply(juce::Colour(0xffbcc4d4))));
            g.drawRoundedRectangle(track.reduced(0.5f), 9.f, 1.f);
        }
        const float x = on ? track.getRight() - 9.f : track.getX() + 9.f;
        g.setColour(juce::Colours::black.withAlpha(0.22f * opacity));
        g.fillEllipse(x - 8.f, track.getCentreY() - 6.5f, 16.f, 16.f);
        g.setColour(juce::Colour(0xfff6f8fc).withAlpha(opacity));
        g.fillEllipse(x - 7.f, track.getCentreY() - 7.f, 14.f, 14.f);
    }

    // a dial: dotted scale, the arc of the value in the colour of the module, a round light knob with a mark
    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        Canvas c(g);
        const float cx = (float) x + (float) w * 0.5f, cy = (float) y + (float) h * 0.5f;
        const float radius = juce::jmin((float) w, (float) h) * 0.5f - 3.f;
        const auto colour = toColor(s.findColour(juce::Slider::rotarySliderFillColourId));
        const auto tick = toColor(dim);
        const float angle = a0 + pos * (a1 - a0);

        for (int i = 0; i <= 40; ++i)
        {
            const float a = a0 + (float) i / 40.f * (a1 - a0);
            const bool major = i % 4 == 0;
            c.FillCircle(Hud::alpha(tick, major ? 0.55f : 0.28f), cx + std::sin(a) * (radius - 0.5f), cy - std::cos(a) * (radius - 0.5f), major ? 1.5f : 1.f);
        }
        const float arcRadius = radius - 6.f;
        auto arc = [&](float from, float to)
        {
            c.PathClear();
            c.PathArc(cx, cy, arcRadius, Hud::rad2deg(juce::jmin(from, to)), Hud::rad2deg(juce::jmax(from, to)));
        };
        arc(a0, a1);
        c.PathStroke(Paint(Hud::alpha(tick, 0.12f)), 2.5f);
        const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
        const float from = bipolar ? a0 + (a1 - a0) * (float) s.valueToProportionOfLength(0.0) : a0;
        if (std::abs(angle - from) > 0.001f)
        {
            arc(from, angle);
            c.PathStroke(Paint(Hud::alpha(colour, 0.2f)), 7.f);
            arc(from, angle);
            c.PathStroke(Paint(colour), 2.5f);
        }
        Soft::dial(c, cx, cy, arcRadius - 5.f, angle);
    }

    // a groove with the part up to the thumb in the module's colour, and a round thumb
    void drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        if (style != juce::Slider::LinearHorizontal)
        {
            juce::LookAndFeel_V4::drawLinearSlider(g, x, y, w, h, pos, 0.f, 0.f, style, s);
            return;
        }
        Canvas c(g);
        const float cy = (float) y + (float) h * 0.5f;
        const Rect groove((float) x + 4.f, cy - 3.f, (float) (x + w) - 4.f, cy + 3.f);
        Soft::inset(c, groove, 3.f);
        const auto colour = toColor(s.findColour(juce::Slider::trackColourId));
        if (pos > groove.L)
            c.FillRect(colour, Rect(groove.L + 1.f, groove.T + 1.f, juce::jlimit(groove.L + 1.f, groove.R - 1.f, pos), groove.B - 1.f));
        c.FillCircle(Hud::alpha(Soft::shade, 0.25f), pos, cy + 1.5f, 8.f);
        c.PathCircle(pos, cy, 7.f);
        c.PathFill(Paint::CreateLinearGradient(pos, cy - 7.f, pos, cy + 7.f, { { Hud::rgb(0xffffffff), 0.f }, { Hud::rgb(0xffdfe5ee), 1.f } }));
    }
};
}
