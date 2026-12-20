#include "Theme.h"
#include <BinaryData.h>

#if JUCE_WINDOWS
 #include <windows.h>
#endif

namespace daw
{
namespace theme
{
bool systemPrefersDark()
{
#if JUCE_LINUX
    // The colour scheme is what GNOME and Ubuntu set from their Appearance settings; the theme name JUCE looks at changes with it only sometimes
    // popen, not juce::ChildProcess: that one forks, and forking a program this size stalls the audio thread (this runs every 3 s)
    if (auto* gsettings = popen ("/usr/bin/timeout 0.2 /usr/bin/gsettings get org.gnome.desktop.interface color-scheme 2>/dev/null", "r"))
    {
        char scheme[64] {};
        const bool answered = fgets (scheme, sizeof (scheme), gsettings) != nullptr;
        pclose (gsettings);
        if (answered && juce::String (scheme).contains ("prefer-dark"))
            return true;
        if (answered && juce::String (scheme).contains ("prefer-light"))
            return false;
    }
#endif
    return juce::Desktop::getInstance().isDarkModeActive();
}

void setDark (bool on)
{
    on = on && ! hardware();   // the device skins are light panels: logos, plugins and the piano roll take the light look
    dark = on;
    // Our plugins loaded in this process follow the theme through this variable
    const char* skinName = vatra() ? "vatra" : lumen() ? "lumen" : linen() ? "linen" : "soft";   // the look of faders and knobs too
#if JUCE_WINDOWS
    SetEnvironmentVariableW (L"DAW_DARK", on ? L"1" : L"0");
    SetEnvironmentVariableW (L"DAW_SKIN", juce::String (skinName).toWideCharPointer());
#else
    setenv ("DAW_DARK", on ? "1" : "0", 1);
    setenv ("DAW_SKIN", skinName, 1);
#endif
    if (linen())
    {
        frameTop = rgb (0xffe9e5dd); frameBottom = rgb (0xffdfdad0);
        bodyTop = rgb (0xffe6e1d8); bodyBottom = rgb (0xffdcd7cd);
        cardTop = rgb (0xfff3f1ee); cardBottom = rgb (0xffe9e6e1);
        ink = rgb (0xff4a4846); inkDim = rgb (0xff9a9690); groove = rgb (0xffd3cec5);
        screenTop = rgb (0xffdcd7cd); screenBottom = rgb (0xffeeebe6);
        shade = rgb (0xff504632);
    }
    else if (lumen())
    {
        frameTop = rgb (0xfff6f6f7); frameBottom = rgb (0xffe9eaec);
        bodyTop = rgb (0xfff1f1f2); bodyBottom = rgb (0xffe5e6e9);
        cardTop = rgb (0xfffbfbfc); cardBottom = rgb (0xffdcdde1);
        ink = rgb (0xff2b2d31); inkDim = rgb (0xff85878d); groove = rgb (0xffc5c7cc);
        screenTop = rgb (0xffdfe0e4); screenBottom = rgb (0xfff1f1f2);
        shade = rgb (0xff202428);
    }
    else if (vatra())
    {
        frameTop = rgb (0xffa6a6a4); frameBottom = rgb (0xff949492);
        bodyTop = rgb (0xffb8b8b6); bodyBottom = rgb (0xffa0a09e);
        cardTop = rgb (0xffcbcbc9); cardBottom = rgb (0xffb6b6b4);
        ink = rgb (0xff1a1a1a); inkDim = rgb (0xff4a4a48); groove = rgb (0xff7e7e7c);
        screenTop = rgb (0xff8f8f8d); screenBottom = rgb (0xffa8a8a6);
        shade = rgb (0xff000000);
    }
    else if (on)
    {
        frameTop = rgb (0xff3a3a3a); frameBottom = rgb (0xff323232);
        bodyTop = rgb (0xff2d2d2d); bodyBottom = rgb (0xff272727);
        cardTop = rgb (0xff434343); cardBottom = rgb (0xff393939);
        ink = rgb (0xffe2e2e2); inkDim = rgb (0xffa2a2a2); groove = rgb (0xff5b5b5b);
        screenTop = rgb (0xff1d1d1d); screenBottom = rgb (0xff2a2a2a);
        shade = rgb (0xff000000);
    }
    else
    {
        frameTop = rgb (0xffe4e9f2); frameBottom = rgb (0xffcdd5e3);
        bodyTop = rgb (0xfff2f5fa); bodyBottom = rgb (0xffdbe1ec);
        cardTop = rgb (0xfffcfdff); cardBottom = rgb (0xffe7ebf3);
        ink = rgb (0xff2a3140); inkDim = rgb (0xff687287); groove = rgb (0xffbcc4d3);
        screenTop = rgb (0xffdfe5ef); screenBottom = rgb (0xfff2f5fa);
        shade = rgb (0xff1b2438);
    }
}

void setSkin (Skin s)
{
    skin = s;
    setDark (dark);
}

// Corners are softened, not round: cards and displays ask for more than they get
static float soften (float radius) { return juce::jmin (radius, 7.0f); }

void shadow (juce::Graphics& g, juce::Rectangle<float> r, float radius, float size, float strength, float dy)
{
    size *= 0.3f;
    strength *= 0.6f;
    dy *= 0.5f;
    radius = soften (radius);
    constexpr int layers = 2;
    for (int i = layers; i >= 1; --i)
    {
        const float pad = size * (float) i / (float) layers;
        g.setColour (shade.withAlpha (strength / (float) layers));
        g.fillRoundedRectangle (r.expanded (pad).translated (0.0f, dy), radius + pad);
    }
}

void shadowEllipse (juce::Graphics& g, juce::Rectangle<float> r, float size, float strength, float dy)
{
    size *= 0.3f;
    strength *= 0.6f;
    dy *= 0.5f;
    constexpr int layers = 3;
    for (int i = layers; i >= 1; --i)
    {
        g.setColour (shade.withAlpha (strength / (float) layers));
        g.fillEllipse (r.expanded (size * (float) i / (float) layers).translated (0.0f, dy));
    }
}

void fillGradient (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour top, juce::Colour bottom)
{
    radius = soften (radius);
    g.setGradientFill (juce::ColourGradient (top, r.getX(), r.getY(), bottom, r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, radius);
}

void raised (juce::Graphics& g, juce::Rectangle<float> r, float radius, float opacity)
{
    radius = soften (radius);
    shadow (g, r, radius, 7.0f, 0.18f * opacity, 3.0f);
    fillGradient (g, r, radius, cardTop.withMultipliedAlpha (opacity), cardBottom.withMultipliedAlpha (opacity));
    g.setColour (groove.withMultipliedAlpha (opacity * 0.8f));
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
}

void inset (juce::Graphics& g, juce::Rectangle<float> r, float radius)
{
    radius = soften (radius);
    g.setColour (linen() ? rgb (0xffd9d4ca) : lumen() ? rgb (0xffd3d5da) : vatra() ? rgb (0xff8d8d8b) : dark ? rgb (0xff1f1f1f) : rgb (0xffd2d9e6));
    g.fillRoundedRectangle (r, radius);
    g.setColour (linen() ? rgb (0xffc9c4ba) : lumen() ? rgb (0xffbfc1c7) : vatra() ? rgb (0xff7a7a78) : dark ? rgb (0xff4a4a4a) : rgb (0xffbcc4d4));
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
    g.setColour (linen() || lumen() ? rgb (0xffffffff) : vatra() ? rgb (0xffc4c4c2) : dark ? rgb (0xff3c3c3c) : rgb (0xfff6f8fc));
    g.drawLine (r.getX() + radius, r.getBottom() + 0.5f, r.getRight() - radius, r.getBottom() + 0.5f, 1.0f);
}

void screen (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour accent)
{
    radius = soften (radius);
    g.setColour (dark ? rgb (0xff4a4a4a) : rgb (0xffc2cadb));
    g.fillRoundedRectangle (r.expanded (1.0f), radius + 1.0f);
    fillGradient (g, r, radius, screenTop, screenBottom);
    g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.2f), r.getCentreX(), r.getBottom(), accent.withAlpha (0.0f),
                                             r.getCentreX() - r.getWidth() * 0.55f, r.getBottom(), true));
    g.fillRoundedRectangle (r, radius);
}

void body (juce::Graphics& g, juce::Rectangle<int> r)
{
    g.setGradientFill (juce::ColourGradient (bodyTop, 0.0f, (float) r.getY(), bodyBottom, 0.0f, (float) r.getBottom(), false));
    g.fillRect (r);
}

juce::Font font (float height, bool bold)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}

juce::Font mono (float height, bool bold)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), height, bold ? juce::Font::bold : juce::Font::plain));
}
}

SoftLookAndFeel::SoftLookAndFeel()
{
    applyColours();
}

juce::Typeface::Ptr SoftLookAndFeel::getTypefaceForFont (const juce::Font& f)
{
    static const auto load = [] (const char* data, int size) { return juce::Typeface::createSystemTypefaceFor (data, (size_t) size); };
    static const juce::Typeface::Ptr sans[] { load (BinaryData::NotoSansRegular_ttf, BinaryData::NotoSansRegular_ttfSize),
                                              load (BinaryData::NotoSansBold_ttf, BinaryData::NotoSansBold_ttfSize) };
    static const juce::Typeface::Ptr mono[] { load (BinaryData::NotoSansMonoRegular_ttf, BinaryData::NotoSansMonoRegular_ttfSize),
                                              load (BinaryData::NotoSansMonoBold_ttf, BinaryData::NotoSansMonoBold_ttfSize) };

    if (f.getTypefaceName() == juce::Font::getDefaultSansSerifFontName())
        return sans[f.isBold() ? 1 : 0];
    if (f.getTypefaceName() == juce::Font::getDefaultMonospacedFontName())
        return mono[f.isBold() ? 1 : 0];
    return LookAndFeel_V4::getTypefaceForFont (f);
}

void SoftLookAndFeel::applyColours()
{
    using namespace theme;

    setColour (juce::ResizableWindow::backgroundColourId, bodyTop);
    setColour (juce::DocumentWindow::textColourId, ink);
    setColour (juce::Label::textColourId, ink);
    setColour (juce::Label::textWhenEditingColourId, ink);
    setColour (juce::TextButton::buttonColourId, cardTop);
    setColour (juce::TextButton::buttonOnColourId, orange);
    setColour (juce::TextButton::textColourOffId, ink);
    setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    setColour (juce::ToggleButton::textColourId, ink);
    setColour (juce::ToggleButton::tickColourId, orange);
    setColour (juce::ToggleButton::tickDisabledColourId, inkDim);   // the box outline
    setColour (juce::PopupMenu::backgroundColourId, cardTop);
    setColour (juce::PopupMenu::textColourId, ink);
    setColour (juce::PopupMenu::headerTextColourId, inkDim);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, orange.withAlpha (0.85f));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
    setColour (juce::TextEditor::backgroundColourId, screenBottom);
    setColour (juce::TextEditor::textColourId, ink);
    setColour (juce::TextEditor::outlineColourId, groove);
    setColour (juce::TextEditor::focusedOutlineColourId, orange);
    setColour (juce::TextEditor::highlightColourId, orange.withAlpha (0.35f));
    setColour (juce::CaretComponent::caretColourId, ink);
    setColour (juce::ComboBox::backgroundColourId, cardTop);
    setColour (juce::ComboBox::textColourId, ink);
    setColour (juce::ComboBox::outlineColourId, groove);
    setColour (juce::ComboBox::arrowColourId, inkDim);
    setColour (juce::ListBox::backgroundColourId, cardTop);
    setColour (juce::ListBox::outlineColourId, groove);
    setColour (juce::ListBox::textColourId, ink);
    setColour (juce::ScrollBar::thumbColourId, groove);
    setColour (juce::TooltipWindow::backgroundColourId, cardTop);
    setColour (juce::TooltipWindow::textColourId, ink);
    setColour (juce::TooltipWindow::outlineColourId, groove);
    setColour (juce::AlertWindow::backgroundColourId, bodyTop);
    setColour (juce::AlertWindow::textColourId, ink);
    setColour (juce::AlertWindow::outlineColourId, groove);
    setColour (juce::TableHeaderComponent::backgroundColourId, cardBottom);
    setColour (juce::TableHeaderComponent::textColourId, ink);
    setColour (juce::TableHeaderComponent::outlineColourId, groove);
    setColour (juce::Slider::textBoxTextColourId, ink);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::rotarySliderFillColourId, orange);
    setColour (juce::Slider::trackColourId, orange);
    setColour (juce::TextButton::buttonOnColourId, orange);
    if (linen())
    {
        setColour (juce::TextButton::buttonOnColourId, linenAmber);
        setColour (juce::ToggleButton::tickColourId, linenAmber);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, linenAmber);
        setColour (juce::TextEditor::focusedOutlineColourId, linenAmber);
        setColour (juce::TextEditor::highlightColourId, linenAmber.withAlpha (0.35f));
        setColour (juce::Slider::rotarySliderFillColourId, linenAmber);
        setColour (juce::Slider::trackColourId, linenAmber);
    }
    if (lumen())
    {
        setColour (juce::TextButton::buttonOnColourId, lumenGreen);
        setColour (juce::ToggleButton::tickColourId, lumenBlueDeep);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, lumenBlueDeep);
        setColour (juce::TextEditor::focusedOutlineColourId, lumenBlueDeep);
        setColour (juce::TextEditor::highlightColourId, lumenBlue.withAlpha (0.35f));
        setColour (juce::Slider::rotarySliderFillColourId, lumenBlue);
        setColour (juce::Slider::trackColourId, lumenBlue);
    }
    if (vatra())
    {
        setColour (juce::TextButton::buttonOnColourId, vatraAccent);
        setColour (juce::ToggleButton::tickColourId, vatraAccent);
        setColour (juce::TextButton::textColourOffId, rgb (0xffd8d8d8));   // the keys are dark
        setColour (juce::ComboBox::textColourId, rgb (0xffd8d8d8));
        setColour (juce::ComboBox::arrowColourId, rgb (0xffd8d8d8));
        setColour (juce::PopupMenu::highlightedBackgroundColourId, vatraAccent);
        setColour (juce::TextEditor::focusedOutlineColourId, vatraAccent);
        setColour (juce::TextEditor::highlightColourId, vatraAccent.withAlpha (0.35f));
        setColour (juce::Slider::rotarySliderFillColourId, vatraAccent);
        setColour (juce::Slider::trackColourId, vatraAccent);
    }
}

void SoftLookAndFeel::drawLabel (juce::Graphics& g, juce::Label& l)
{
    if (! theme::hardware() || ! (bool) l.getProperties().getWithDefault ("caps", false) || l.isBeingEdited())
    {
        juce::LookAndFeel_V4::drawLabel (g, l);
        return;
    }
    g.setColour (l.findColour (juce::Label::textColourId));
    g.setFont (theme::font (12.0f).withExtraKerningFactor (0.14f));
    g.drawFittedText (l.getText().toUpperCase(), l.getLocalBounds().reduced (2, 0), l.getJustificationType(), 1, 0.7f);
}

juce::Font SoftLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return theme::font (juce::jmin (11.5f, (float) buttonHeight * 0.56f));
}

void SoftLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& base, bool highlighted, bool down)
{
    using namespace theme;
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    float radius = 6.0f;
    const bool on = b.getToggleState();
    const auto accent = b.findColour (juce::TextButton::buttonOnColourId);

    if (vatra())   // black keys, lit with their own colour
    {
        shadow (g, r, radius, 4.0f, 0.35f, 2.0f);
        if (on)
            fillGradient (g, r, radius, accent.brighter (0.15f), accent.darker (0.2f));
        else
            fillGradient (g, r, radius, rgb (0xff5c5c5b), rgb (0xff3a3a39));
        g.setColour (juce::Colours::white.withAlpha (on ? 0.0f : highlighted ? 0.22f : 0.12f));
        g.drawLine (r.getX() + radius, r.getY() + 0.5f, r.getRight() - radius, r.getY() + 0.5f, 1.0f);
        if (down)
        {
            g.setColour (shade.withAlpha (0.25f));
            g.fillRoundedRectangle (r, radius);
        }
        return;
    }
    if (lumen() || linen())   // pale keys with a soft shadow (Linen: round); a lit one glows (Lumen) or is just coloured
    {
        if (linen())   // a true pill: the shared helpers soften big radii, so it is drawn here
        {
            radius = r.getHeight() * 0.5f;
            for (int i = 2; i >= 1; --i)
            {
                g.setColour (shade.withAlpha (0.1f));
                g.fillRoundedRectangle (r.expanded ((float) i * 0.8f).translated (0.0f, 1.0f), radius + (float) i * 0.8f);
            }
            const auto top = on ? accent.brighter (0.35f) : cardTop, bottom = on ? accent : cardBottom;
            g.setGradientFill (juce::ColourGradient (top, r.getX(), r.getY(), bottom, r.getX(), r.getBottom(), false));
            g.fillRoundedRectangle (r, radius);
            g.setColour (on ? accent.darker (0.2f) : groove);
            g.drawRoundedRectangle (r, radius, 1.0f);
            if (down)
            {
                g.setColour (shade.withAlpha (0.12f));
                g.fillRoundedRectangle (r, radius);
            }
            return;
        }
        shadow (g, r, radius, 4.0f, 0.3f, 2.0f);
        if (on)
        {
            if (lumen())
            {
            g.setColour (accent.withAlpha (0.35f));
            g.fillRoundedRectangle (r.expanded (2.0f), radius + 2.0f);
            }
            fillGradient (g, r, radius, accent.brighter (0.35f), accent);
        }
        else
            fillGradient (g, r, radius, cardTop, cardBottom);
        g.setColour (on ? accent.darker (0.2f) : groove);
        g.drawRoundedRectangle (r, radius, 1.0f);
        if (down)
        {
            g.setColour (shade.withAlpha (0.12f));
            g.fillRoundedRectangle (r, radius);
        }
        return;
    }
    if (on)
        fillGradient (g, r, radius, accent.brighter (0.15f), accent.darker (0.08f));
    else
        fillGradient (g, r, radius, base.interpolatedWith (cardTop, 0.4f), cardBottom);
    if (highlighted && ! on)
    {
        g.setColour (accent.withAlpha (0.12f));
        g.fillRoundedRectangle (r, radius);
    }
    g.setColour (on ? accent.darker (0.3f) : groove);
    g.drawRoundedRectangle (r, radius, 1.0f);
    if (down)
    {
        g.setColour (shade.withAlpha (0.08f));
        g.fillRoundedRectangle (r, radius);
    }
}

void SoftLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour (theme::vatra() && ! b.getToggleState() ? theme::rgb (0xffd8d8d8) : b.findColour (b.getToggleState() ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 1), juce::Justification::centred, 1);
}

void SoftLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    using namespace theme;
    const bool on = b.getToggleState();
    const float alpha = b.isEnabled() ? 1.0f : 0.45f, h = juce::jmin (18.0f, (float) b.getHeight() - 2.0f), w = h * 1.75f;
    const juce::Rectangle<float> track (1.0f, ((float) b.getHeight() - h) * 0.5f, w, h);   // a switch
    g.setColour ((on ? green : groove).withMultipliedAlpha (alpha));
    g.fillRoundedRectangle (track, h * 0.5f);
    const float knob = h - 4.0f, x = on ? track.getRight() - knob - 2.0f : track.getX() + 2.0f;
    g.setColour (juce::Colour (0xfff8fafd).withMultipliedAlpha (alpha));
    g.fillEllipse (x, track.getY() + 2.0f, knob, knob);
    if (highlighted)
    {
        g.setColour (ink.withAlpha (0.25f));
        g.drawRoundedRectangle (track, h * 0.5f, 1.0f);
    }
    g.setColour (b.findColour (juce::ToggleButton::textColourId).withMultipliedAlpha (alpha));
    g.setFont (font (13.5f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().withTrimmedLeft ((int) w + 10), juce::Justification::centredLeft, 2);
}

void SoftLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool down, int, int, int, int, juce::ComboBox& box)
{
    using namespace theme;
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
    if (vatra())
        fillGradient (g, r, 6.0f, rgb (0xff5c5c5b), rgb (0xff3a3a39));
    else
        fillGradient (g, r, 6.0f, cardTop, cardBottom);
    g.setColour (box.hasKeyboardFocus (true) || down ? orange : groove);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    juce::Path arrow;
    const float cx = (float) w - 14.0f, cy = (float) h * 0.5f;
    arrow.startNewSubPath (cx - 4.0f, cy - 2.0f);
    arrow.lineTo (cx, cy + 2.5f);
    arrow.lineTo (cx + 4.0f, cy - 2.0f);
    g.setColour (box.findColour (juce::ComboBox::arrowColourId).withAlpha (box.isEnabled() ? 1.0f : 0.4f));
    g.strokePath (arrow, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void SoftLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                        juce::Slider::SliderStyle style, juce::Slider& s)
{
    using namespace theme;
    const auto accent = s.findColour (juce::Slider::trackColourId);
    const bool enabled = s.isEnabled();

    if (style == juce::Slider::LinearVertical && linen())   // a thin dark line with a flat grey cap
    {
        const float cx = (float) x + (float) w * 0.5f;
        g.setColour (rgb (0xff6e6c6a).withAlpha (enabled ? 1.0f : 0.4f));
        g.fillRoundedRectangle (cx - 1.5f, (float) y + 6.0f, 3.0f, (float) h - 12.0f, 1.5f);
        const juce::Rectangle<float> cap (cx - 14.0f, pos - 4.5f, 28.0f, 9.0f);
        shadow (g, cap, 2.0f, 4.0f, 0.4f, 2.0f);
        fillGradient (g, cap, 2.0f, rgb (0xff8a8885), rgb (0xff5e5c5a));
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.drawLine (cx - 6.0f, pos, cx + 6.0f, pos, 1.0f);
        return;
    }

    if (style == juce::Slider::LinearVertical && lumen())
    {
        const float cx = (float) x + (float) w * 0.5f;
        const float top = (float) y + 6.0f, bottom = (float) (y + h) - 6.0f;
        const juce::Rectangle<float> rail (cx - 3.0f, top, 6.0f, bottom - top);
        g.setColour (rgb (0xffcfd1d6));
        g.fillRoundedRectangle (rail, 3.0f);
        g.setColour (juce::Colours::black.withAlpha (0.12f));
        g.drawRoundedRectangle (rail.reduced (0.5f), 3.0f, 1.0f);
        const auto blue = lumenBlue.withAlpha (enabled ? 1.0f : 0.4f);
        g.setColour (blue.withAlpha (0.3f));
        g.fillRoundedRectangle (cx - 5.0f, pos, 10.0f, juce::jmax (0.0f, bottom - pos), 5.0f);
        g.setColour (blue);
        g.fillRoundedRectangle (cx - 3.0f, pos, 6.0f, juce::jmax (0.0f, bottom - pos), 3.0f);
        const juce::Rectangle<float> cap (cx - 8.0f, pos - 7.5f, 16.0f, 15.0f);
        shadow (g, cap, 5.0f, 5.0f, 0.5f, 3.0f);
        g.setGradientFill (juce::ColourGradient (rgb (0xff4a4c52), cap.getCentreX(), cap.getY(), rgb (0xff101114), cap.getCentreX(), cap.getBottom() - 6.0f, true));
        g.fillRoundedRectangle (cap, 5.0f);
        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.drawLine (cap.getX() + 4.0f, cap.getY() + 0.5f, cap.getRight() - 4.0f, cap.getY() + 0.5f, 1.0f);
        const auto pill = cap.reduced (3.5f, 4.5f);
        g.setGradientFill (juce::ColourGradient (rgb (0xff9ad8fa), 0.0f, pill.getY(), rgb (0xff4fb0ee), 0.0f, pill.getBottom(), false));
        g.fillRoundedRectangle (pill, 3.0f);
        return;
    }

    if (style == juce::Slider::LinearVertical && vatra())
    {
        const float cx = (float) x + (float) w * 0.5f;
        const float top = (float) y + 6.0f, bottom = (float) (y + h) - 6.0f;
        g.setColour (juce::Colour (0xff3a3a39).withAlpha (0.9f));
        g.fillRoundedRectangle (cx - 2.0f, top, 4.0f, bottom - top, 2.0f);
        g.setColour (vatraAccent.withAlpha (enabled ? 1.0f : 0.4f));
        g.fillRoundedRectangle (cx - 2.0f, pos, 4.0f, juce::jmax (0.0f, bottom - pos), 2.0f);
        const juce::Rectangle<float> cap (cx - 15.0f, pos - 6.5f, 30.0f, 13.0f);
        shadow (g, cap, 6.5f, 8.0f, 0.5f, 5.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5c5c5b), 0.0f, cap.getY(), juce::Colour (0xff383837), 0.0f, cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 6.5f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawLine (cap.getX() + 6.0f, cap.getY() + 0.5f, cap.getRight() - 6.0f, cap.getY() + 0.5f, 1.0f);
        g.setColour (vatraAccent.withAlpha (enabled ? 1.0f : 0.4f));
        g.drawRoundedRectangle (cap.reduced (1.5f), 5.0f, 1.0f);
        return;
    }

    if (style == juce::Slider::LinearVertical)
    {
        const float cx = (float) x + (float) w * 0.5f;
        const juce::Rectangle<float> groove ((float) cx - 2.0f, (float) y + 4.0f, 4.0f, (float) h - 8.0f);
        inset (g, groove, 2.0f);
        const juce::Rectangle<float> thumb (cx - 11.0f, pos - 12.0f, 22.0f, 24.0f);
        shadow (g, thumb, 5.0f, 9.0f, 0.45f, 3.0f);
        fillGradient (g, thumb, 5.0f, cardTop, cardBottom);
        g.setColour (theme::groove);
        g.drawRoundedRectangle (thumb, 5.0f, 1.0f);
        g.setColour (theme::groove.withAlpha (0.7f));
        for (float dy : { -7.0f, -4.0f, 4.0f, 7.0f })
            g.fillRect (cx - 7.0f, pos + dy, 14.0f, 1.0f);
        g.setColour (accent.withAlpha (enabled ? 1.0f : 0.4f));
        g.fillRoundedRectangle (cx - 9.0f, pos - 1.5f, 18.0f, 3.0f, 1.5f);
        return;
    }

    if (linen())
    {
        const float cy = (float) y + (float) h * 0.5f, left = (float) x + 6.0f, right = (float) (x + w) - 6.0f;
        g.setColour (rgb (0xff6e6c6a).withAlpha (enabled ? 1.0f : 0.4f));
        g.fillRoundedRectangle (left, cy - 1.5f, right - left, 3.0f, 1.5f);
        const juce::Rectangle<float> cap (pos - 4.5f, cy - 9.0f, 9.0f, 18.0f);
        shadow (g, cap, 2.0f, 4.0f, 0.4f, 2.0f);
        fillGradient (g, cap, 2.0f, rgb (0xff8a8885), rgb (0xff5e5c5a));
        return;
    }

    if (lumen())
    {
        const float cy = (float) y + (float) h * 0.5f, left = (float) x + 8.0f, right = (float) (x + w) - 8.0f;
        g.setColour (rgb (0xffcfd1d6));
        g.fillRoundedRectangle (left, cy - 3.0f, right - left, 6.0f, 3.0f);
        g.setColour (lumenBlue.withAlpha (enabled ? 1.0f : 0.4f));
        g.fillRoundedRectangle (left, cy - 3.0f, juce::jmax (0.0f, pos - left), 6.0f, 3.0f);
        const juce::Rectangle<float> cap (pos - 5.5f, cy - 7.0f, 11.0f, 14.0f);
        shadow (g, cap, 4.0f, 4.0f, 0.5f, 2.0f);
        g.setGradientFill (juce::ColourGradient (rgb (0xff4a4c52), cap.getCentreX(), cap.getY(), rgb (0xff101114), cap.getCentreX(), cap.getBottom(), true));
        g.fillRoundedRectangle (cap, 4.0f);
        const auto pill = cap.reduced (2.5f, 4.0f);
        g.setGradientFill (juce::ColourGradient (rgb (0xff9ad8fa), 0.0f, pill.getY(), rgb (0xff4fb0ee), 0.0f, pill.getBottom(), false));
        g.fillRoundedRectangle (pill, 2.0f);
        return;
    }

    if (vatra())
    {
        const float cy = (float) y + (float) h * 0.5f, left = (float) x + 6.0f, right = (float) (x + w) - 6.0f;
        g.setColour (juce::Colour (0xff3a3a39).withAlpha (0.9f));
        g.fillRoundedRectangle (left, cy - 2.0f, right - left, 4.0f, 2.0f);
        g.setColour (vatraAccent.withAlpha (enabled ? 1.0f : 0.4f));
        g.fillRoundedRectangle (left, cy - 2.0f, juce::jmax (0.0f, pos - left), 4.0f, 2.0f);
        const juce::Rectangle<float> cap (pos - 6.5f, cy - 10.0f, 13.0f, 20.0f);
        shadow (g, cap, 6.5f, 6.0f, 0.5f, 3.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5c5c5b), cap.getX(), 0.0f, juce::Colour (0xff383837), cap.getRight(), 0.0f, false));
        g.fillRoundedRectangle (cap, 6.5f);
        g.setColour (vatraAccent.withAlpha (enabled ? 1.0f : 0.4f));
        g.drawRoundedRectangle (cap.reduced (1.5f), 5.0f, 1.0f);
        return;
    }

    const float cy = (float) y + (float) h * 0.5f;
    const juce::Rectangle<float> groove ((float) x + 2.0f, cy - 2.0f, (float) w - 4.0f, 4.0f);
    inset (g, groove, 2.0f);
    g.setColour (accent.withAlpha (enabled ? 0.9f : 0.35f));
    g.fillRoundedRectangle (groove.getX() + 1.0f, groove.getY() + 1.0f, juce::jmax (2.0f, pos - groove.getX() - 1.0f), groove.getHeight() - 2.0f, 1.0f);
    const juce::Rectangle<float> thumb (pos - 3.0f, cy - 6.0f, 6.0f, 12.0f);
    fillGradient (g, thumb, 3.0f, cardTop, cardBottom);
    g.setColour (theme::groove);
    g.drawRoundedRectangle (thumb, 3.0f, 1.0f);
}

void SoftLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    using namespace theme;
    const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);
    const float size = (float) juce::jmin (w, h);
    const juce::Point<float> c ((float) x + (float) w * 0.5f, (float) y + (float) h * 0.5f);
    const float outer = size * 0.5f - 2.0f, arcRadius = outer - 3.5f, knob = arcRadius - 3.5f;
    const bool bipolar = s.getProperties().getWithDefault ("bipolar", false);

    if (linen())   // a light matte knob, a thin coloured arc from the middle (or the start), a dark line pointer
    {
        const float r = size * 0.5f - 2.0f, k = r - 7.0f * juce::jmax (0.7f, size / 58.0f);
        const float a = start + (end - start) * pos;
        const float from = bipolar ? start + (end - start) * 0.5f : start;
        if (std::abs (a - from) > 0.01f)
        {
            juce::Path arc;
            arc.addCentredArc (c.x, c.y, r, r, 0.0f, juce::jmin (from, a), juce::jmax (from, a), true);
            g.setColour (accent);
            g.strokePath (arc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        const juce::Rectangle<float> kr (c.x - k, c.y - k, k * 2.0f, k * 2.0f);
        shadowEllipse (g, kr.expanded (3.0f), 6.0f, 0.5f, 4.0f);
        g.setColour (rgb (0xffe2dfda));
        g.fillEllipse (kr.expanded (3.0f));
        g.setColour (rgb (0xffc4bfb5));
        g.drawEllipse (kr.expanded (3.0f), 1.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, c.x - k * 0.3f, c.y - k * 0.45f, rgb (0xffdedbd6), c.x + k, c.y + k, true));
        g.fillEllipse (kr);
        g.setColour (juce::Colours::black.withAlpha (0.08f));
        g.drawEllipse (kr, 1.0f);
        juce::Path p;
        p.addRoundedRectangle (-1.2f, -k + 4.0f, 2.4f, k * 0.5f, 1.2f);
        g.setColour (rgb (0xff3b3a38));
        g.fillPath (p, juce::AffineTransform::rotation (a).translated (c.x, c.y));
        return;
    }

    if (lumen())   // a glossy black bezel with a big pastel cap and a notch pointer: blue for big knobs, green for small
    {
        const float r = size * 0.5f - 1.5f, cap = r * 0.6f;
        const bool blue = size > 60.0f;
        const float a = start + (end - start) * pos;
        g.setColour (rgb (0xffb9bbc1));
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, r, r, 0.0f, start, end, true);
        g.strokePath (arc, juce::PathStrokeType (1.0f));
        for (float e : { start, end })
        {
            g.setColour (rgb (0xff7d7f86));
            g.fillEllipse (c.x + std::sin (e) * r - 1.6f, c.y - std::cos (e) * r - 1.6f, 3.2f, 3.2f);
        }
        const float ring = r - 2.0f;
        const juce::Rectangle<float> bez (c.x - ring, c.y - ring, ring * 2.0f, ring * 2.0f);
        shadowEllipse (g, bez, 6.0f, 0.5f, 4.0f);
        g.setGradientFill (juce::ColourGradient (rgb (0xff55575d), c.x - ring * 0.2f, c.y - ring * 0.5f, rgb (0xff08080a), c.x + ring, c.y + ring, true));
        g.fillEllipse (bez);
        g.setColour (juce::Colours::white.withAlpha (0.14f));
        g.drawEllipse (bez.reduced (0.5f), 1.0f);
        const auto top = blue ? rgb (0xffa9e0ff) : rgb (0xffb4f0cf), bottom = blue ? rgb (0xff4eb2f2) : rgb (0xff4fcf8c);
        g.setGradientFill (juce::ColourGradient (top, c.x - cap * 0.3f, c.y - cap * 0.4f, bottom, c.x + cap, c.y + cap, true));
        g.fillEllipse (c.x - cap, c.y - cap, cap * 2.0f, cap * 2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.3f));
        g.drawEllipse (c.x - cap, c.y - cap, cap * 2.0f, cap * 2.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawEllipse (c.x - cap + 2.0f, c.y - cap + 2.0f, cap * 2.0f - 4.0f, cap * 2.0f - 4.0f, 1.0f);
        juce::Path notch;
        const float w3 = 3.4f + size * 0.02f;
        notch.addTriangle (-w3, -cap + 1.0f, 0.0f, -ring + 1.0f, w3, -cap + 1.0f);
        g.setColour (blue ? rgb (0xff5ec0f7) : rgb (0xff58d395));
        g.fillPath (notch, juce::AffineTransform::rotation (a).translated (c.x, c.y));
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.strokePath (notch, juce::PathStrokeType (0.7f), juce::AffineTransform::rotation (a).translated (c.x, c.y));
        return;
    }

    if (vatra())   // a matte black knob with an accent pointer and arc
    {
        const float r = size * 0.5f - 1.5f, k = r * 0.67f, arcR = r * 0.83f;
        const float a = start + (end - start) * pos;
        for (int i = 0; i <= 20; ++i)
        {
            const float ta = start + (end - start) * (float) i / 20.0f, l = r * (i % 5 == 0 ? 0.24f : 0.14f);
            g.setColour (juce::Colour (0xff444444));
            g.drawLine (c.x + std::sin (ta) * (r - l), c.y - std::cos (ta) * (r - l), c.x + std::sin (ta) * r, c.y - std::cos (ta) * r, 1.2f);
        }
        const float from = bipolar ? start + (end - start) * 0.5f : start;
        if (std::abs (a - from) > 0.01f)
        {
            juce::Path arc;
            arc.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, juce::jmin (from, a), juce::jmax (from, a), true);
            g.setColour (vatraAccent);
            g.strokePath (arc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        const juce::Rectangle<float> kr (c.x - k, c.y - k, k * 2.0f, k * 2.0f);
        shadowEllipse (g, kr, 5.0f, 0.5f, 3.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5e5e5d), c.x - k * 0.3f, c.y - k * 0.44f, juce::Colour (0xff2e2e2d), c.x + k, c.y + k, true));
        g.fillEllipse (kr);
        g.setColour (juce::Colour (0xff222221));
        g.drawEllipse (kr.reduced (0.5f), 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawEllipse (kr.reduced (3.0f), 1.0f);
        juce::Path p;
        p.addRoundedRectangle (-1.3f, -k + 3.0f, 2.6f, k * 0.42f, 1.3f);
        g.setColour (vatraAccent);
        g.fillPath (p, juce::AffineTransform::rotation (a).translated (c.x, c.y));
        return;
    }

    for (int i = 0; i <= 20; ++i)
    {
        const float a = start + (end - start) * (float) i / 20.0f;
        const float r = i % 5 == 0 ? 1.3f : 0.9f;
        const juce::Point<float> p (c.x + std::sin (a) * (outer - 0.5f), c.y - std::cos (a) * (outer - 0.5f));
        g.setColour (groove.withAlpha (i % 5 == 0 ? 0.9f : 0.5f));
        g.fillEllipse (p.x - r, p.y - r, r * 2.0f, r * 2.0f);
    }

    const auto arc = [&] (float from, float to, float thickness, juce::Colour colour)
    {
        juce::Path path;
        path.addCentredArc (c.x, c.y, arcRadius, arcRadius, 0.0f, from, to, true);
        g.setColour (colour);
        g.strokePath (path, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    const float a = start + (end - start) * pos;
    arc (start, end, 2.0f, groove.withAlpha (0.35f));
    const float from = bipolar ? start + (end - start) * 0.5f : start;
    if (std::abs (a - from) > 0.01f)
    {
        arc (juce::jmin (from, a), juce::jmax (from, a), 5.0f, accent.withAlpha (0.2f));
        arc (juce::jmin (from, a), juce::jmax (from, a), 2.0f, accent);
    }

    const juce::Rectangle<float> k (c.x - knob, c.y - knob, knob * 2.0f, knob * 2.0f);
    shadow (g, k, knob, 4.0f, 0.22f, 2.5f);
    g.setGradientFill (juce::ColourGradient (cardTop, k.getX(), k.getY(), cardBottom, k.getRight(), k.getBottom(), false));
    g.fillEllipse (k);
    g.setColour (groove.withAlpha (0.6f));
    g.drawEllipse (k.reduced (0.5f), 1.0f);

    g.setColour (ink);
    juce::Path p;
    p.addRoundedRectangle (-1.0f, -knob + 1.5f, 2.0f, knob * 0.75f, 1.0f);
    g.fillPath (p, juce::AffineTransform::rotation (a).translated (c.x, c.y));
}

void SoftLookAndFeel::drawMenuBarBackground (juce::Graphics& g, int w, int h, bool, juce::MenuBarComponent&)
{
    using namespace theme;
    fillGradient (g, { 0.0f, 0.0f, (float) w, (float) h }, 0.0f, frameTop, frameTop.interpolatedWith (frameBottom, 0.5f));
    g.setColour (groove.withAlpha (0.6f));
    g.fillRect (0, h - 1, w, 1);
}

void SoftLookAndFeel::drawMenuBarItem (juce::Graphics& g, int w, int h, int, const juce::String& text, bool over, bool open, bool,
                                       juce::MenuBarComponent&)
{
    using namespace theme;
    if (over || open)
    {
        g.setColour (orange.withAlpha (open ? 0.28f : 0.16f));
        g.fillRect (2.0f, 2.0f, (float) w - 4.0f, (float) h - 4.0f);
    }
    g.setColour (ink);
    g.setFont (font (13.0f));
    g.drawFittedText (text, 0, 0, w, h, juce::Justification::centred, 1);
}

namespace
{
// A title-bar button without the dark plate of the stock look: just the glyph, a tint under the pointer
class WindowButton : public juce::Button
{
public:
    explicit WindowButton (int kind) : juce::Button ({}), type (kind) {}

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        using namespace theme;
        auto r = getLocalBounds().toFloat();
        if (over || down)
        {
            g.setColour ((type == juce::DocumentWindow::closeButton ? red : ink).withAlpha (down ? 0.22f : 0.12f));
            g.fillRect (r);
        }
        g.setColour (type == juce::DocumentWindow::closeButton && over ? red : ink);
        const auto c = r.getCentre();
        constexpr float s = 5.0f;
        if (type == juce::DocumentWindow::closeButton)
        {
            g.drawLine (c.x - s, c.y - s, c.x + s, c.y + s, 1.5f);
            g.drawLine (c.x - s, c.y + s, c.x + s, c.y - s, 1.5f);
        }
        else if (type == juce::DocumentWindow::minimiseButton)
            g.drawLine (c.x - s, c.y, c.x + s, c.y, 1.5f);
        else
            g.drawRect (c.x - s, c.y - s, s * 2.0f, s * 2.0f, 1.5f);
    }

private:
    int type;
};
}

juce::Button* SoftLookAndFeel::createDocumentWindowButton (int buttonType)
{
    return new WindowButton (buttonType);
}

void SoftLookAndFeel::positionDocumentWindowButtons (juce::DocumentWindow&, int x, int y, int w, int h,
                                                     juce::Button* minimise, juce::Button* maximise, juce::Button* close, bool onLeft)
{
    const int bw = h + 8;
    auto area = juce::Rectangle<int> (x, y, w, h);
    const auto place = [&] (juce::Button* b)
    {
        if (b != nullptr)
            b->setBounds (onLeft ? area.removeFromLeft (bw) : area.removeFromRight (bw));
    };
    place (close);
    place (maximise);
    place (minimise);
}

void SoftLookAndFeel::drawDocumentWindowTitleBar (juce::DocumentWindow& window, juce::Graphics& g, int w, int h, int titleSpaceX, int titleSpaceW,
                                                  const juce::Image*, bool onLeft)
{
    using namespace theme;
    fillGradient (g, { 0.0f, 0.0f, (float) w, (float) h }, 0.0f, frameTop, frameBottom);
    g.setColour (groove);
    g.fillRect (0, h - 1, w, 1);
    g.setColour (ink);
    g.setFont (font (13.0f, true));
    g.drawText (window.getName(), titleSpaceX, 0, titleSpaceW, h, onLeft ? juce::Justification::centredLeft : juce::Justification::centred, true);
}

void SoftLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    using namespace theme;
    g.fillAll (cardTop);
    g.setColour (groove);
    g.drawRect (0, 0, w, h, 1);
}

void SoftLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical, int thumbStart,
                                     int thumbSize, bool over, bool down)
{
    using namespace theme;
    g.setColour (groove.withAlpha (down ? 1.0f : over ? 0.85f : 0.6f));
    if (vertical)
        g.fillRoundedRectangle ((float) x + 3.0f, (float) thumbStart + 1.0f, (float) w - 6.0f, (float) thumbSize - 2.0f, 1.5f);
    else
        g.fillRoundedRectangle ((float) thumbStart + 1.0f, (float) y + 3.0f, (float) thumbSize - 2.0f, (float) h - 6.0f, 0.0f);
}

void IconButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    using namespace theme;
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = getToggleState();
    const auto accent = vatra() ? vatraAccent : lumen() ? lumenBlueDeep : linen() ? linenAmber : this->accent;   // one accent, one grey glyph

    if (on)   // as in Reaper: just the icon, lit with a colour when it is on
    {
        g.setColour (accent.withAlpha (0.85f));
        g.fillRect (r);
    }
    else if (highlighted || down)
    {
        g.setColour (accent.withAlpha (down ? 0.3f : 0.16f));
        g.fillRect (r);
    }

    const auto c = r.getCentre();
    const float s = juce::jmin (r.getWidth(), r.getHeight()) * 0.3f;
    const auto glyph = on ? juce::Colours::white : (hardware() ? rgb (0xff454544) : icon == Icon::record ? red : icon == Icon::play ? green.darker (0.2f) : ink);
    g.setColour (glyph);

    juce::Path p;
    switch (icon)
    {
        case Icon::rewind:
            p.addRectangle (c.x - s, c.y - s, s * 0.35f, s * 2.0f);
            p.addTriangle (c.x + s, c.y - s, c.x + s, c.y + s, c.x - s * 0.4f, c.y);
            g.fillPath (p);
            break;
        case Icon::play:
            p.addTriangle (c.x - s * 0.8f, c.y - s, c.x - s * 0.8f, c.y + s, c.x + s, c.y);
            g.fillPath (p);
            break;
        case Icon::stop:
            g.fillRoundedRectangle (c.x - s, c.y - s, s * 2.0f, s * 2.0f, 2.0f);
            break;
        case Icon::record:
            g.fillEllipse (c.x - s, c.y - s, s * 2.0f, s * 2.0f);
            break;
        case Icon::loop:
            p.addCentredArc (c.x, c.y, s * 1.05f, s * 0.8f, 0.0f, 0.4f, juce::MathConstants<float>::pi - 0.2f, true);
            p.addCentredArc (c.x, c.y, s * 1.05f, s * 0.8f, 0.0f, juce::MathConstants<float>::pi + 0.4f, juce::MathConstants<float>::twoPi - 0.2f, true);
            g.strokePath (p, juce::PathStrokeType (2.0f));
            break;
        case Icon::metronome:
            p.addTriangle (c.x - s, c.y + s, c.x + s, c.y + s, c.x, c.y - s);
            g.strokePath (p, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved));
            g.drawLine (c.x, c.y + s * 0.5f, c.x + s * 0.55f, c.y - s * 0.6f, 1.8f);
            break;
        case Icon::snap:
            // a grid with a dot on one of its crossings
            for (float k : { -0.33f, 0.33f })
            {
                g.drawLine (c.x + k * s * 2.0f, c.y - s, c.x + k * s * 2.0f, c.y + s, 1.3f);
                g.drawLine (c.x - s, c.y + k * s * 2.0f, c.x + s, c.y + k * s * 2.0f, 1.3f);
            }
            g.fillEllipse (c.x + s * 0.66f - 2.8f, c.y - s * 0.66f - 2.8f, 5.6f, 5.6f);
            break;
        case Icon::monitor:
            p.addCentredArc (c.x, c.y + s * 0.2f, s, s, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
            p.clear();
            p.addRoundedRectangle (c.x - s, c.y - s * 0.3f, s * 0.7f, s * 1.3f, 1.5f);
            p.addRoundedRectangle (c.x + s * 0.3f, c.y - s * 0.3f, s * 0.7f, s * 1.3f, 1.5f);
            g.fillPath (p);
            g.drawEllipse (c.x - s, c.y - s * 1.1f, s * 2.0f, s * 1.8f, 2.0f);
            break;
        case Icon::plus:
            g.fillRoundedRectangle (c.x - s, c.y - 1.2f, s * 2.0f, 2.4f, 1.2f);
            g.fillRoundedRectangle (c.x - 1.2f, c.y - s, 2.4f, s * 2.0f, 1.2f);
            break;
        case Icon::menu:
            for (int i = -1; i <= 1; ++i)
                g.fillRoundedRectangle (c.x - s, c.y + (float) i * s * 0.7f - 1.1f, s * 2.0f, 2.2f, 1.1f);
            break;
    }
}
}
