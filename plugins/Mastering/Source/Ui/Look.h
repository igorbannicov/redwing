#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace mst::ui
{
inline const juce::Colour bg { 0xff121418 }, panel { 0xff1b1e24 }, edge { 0xff2b2f38 }, text { 0xffdadde3 },
    dim { 0xff8b919c }, accent { 0xffe2a84b }, hot { 0xffe5584f };
inline const juce::Colour bandColour[4] = { juce::Colour(0xff4aa3c9), juce::Colour(0xff5fbf8a), juce::Colour(0xffe2a84b), juce::Colour(0xffd8697f) };

inline const juce::Colour eqColour[6] = { juce::Colour(0xff9b82e8), juce::Colour(0xff4aa3c9), juce::Colour(0xff5fbf8a), juce::Colour(0xffe2a84b), juce::Colour(0xffe0875f), juce::Colour(0xffd8697f) };

inline juce::Font font(float size, bool bold = false)
{
    return juce::Font(juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain));
}
inline juce::Font mono(float size)
{
    return juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), size, juce::Font::plain));
}

struct Look : juce::LookAndFeel_V4
{
    Look()
    {
        setColour(juce::Slider::textBoxTextColourId, text);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour(juce::Label::textColourId, text);
        setColour(juce::TextButton::buttonColourId, panel.brighter(0.12f));
        setColour(juce::TextButton::textColourOffId, dim);
        setColour(juce::TextButton::textColourOnId, bg);
        setColour(juce::TextEditor::highlightColourId, accent.withAlpha(0.4f));
    }

    juce::Font getTextButtonFont(juce::TextButton&, int h) override { return font(juce::jmin(13.f, (float) h * 0.6f), true); }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        auto b = juce::Rectangle<float>((float) x, (float) y, (float) w, (float) h).reduced(5.f);
        const float d = juce::jmin(b.getWidth(), b.getHeight());
        const auto c = b.getCentre();
        const float r = d * 0.5f, lw = 3.5f;
        const auto col = s.findColour(juce::Slider::rotarySliderFillColourId);

        juce::Path track, value;
        track.addCentredArc(c.x, c.y, r - lw, r - lw, 0.f, a0, a1, true);
        g.setColour(edge);
        g.strokePath(track, juce::PathStrokeType(lw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float ang = a0 + pos * (a1 - a0);
        const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
        const float from = bipolar ? a0 + (a1 - a0) * (float) s.valueToProportionOfLength(0.0) : a0;
        value.addCentredArc(c.x, c.y, r - lw, r - lw, 0.f, juce::jmin(from, ang), juce::jmax(from, ang), true);
        g.setColour(col);
        g.strokePath(value, juce::PathStrokeType(lw, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float cr = r - lw * 2.4f;
        g.setColour(panel.brighter(0.06f));
        g.fillEllipse(c.x - cr, c.y - cr, cr * 2, cr * 2);
        g.setColour(text);
        const float px = c.x + std::sin(ang) * cr * 0.85f, py = c.y - std::cos(ang) * cr * 0.85f;
        g.drawLine(c.x + std::sin(ang) * cr * 0.35f, c.y - std::cos(ang) * cr * 0.35f, px, py, 2.f);
    }
};
}
