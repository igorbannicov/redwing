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
    on = ember() || (on && ! hardware());   // the device skins are light panels (Ember is the dark one): logos, plugins and the piano roll follow
    dark = on;
    // Our plugins loaded in this process follow the theme through this variable
    const char* skinName = look::name ((look::Skin) (int) skin);   // the look of faders and knobs too
#if JUCE_WINDOWS
    SetEnvironmentVariableW (L"DAW_DARK", on ? L"1" : L"0");
    SetEnvironmentVariableW (L"DAW_SKIN", juce::String (skinName).toWideCharPointer());
#else
    setenv ("DAW_DARK", on ? "1" : "0", 1);
    setenv ("DAW_SKIN", skinName, 1);
#endif
    const auto p = look::palette ((look::Skin) (int) skin, on);
    frameTop = p.frameTop; frameBottom = p.frameBottom; bodyTop = p.bodyTop; bodyBottom = p.bodyBottom;
    cardTop = p.cardTop; cardBottom = p.cardBottom; ink = p.ink; inkDim = p.inkDim; groove = p.groove;
    screenTop = p.screenTop; screenBottom = p.screenBottom; shade = p.shade;
    orange = grey (rgb (0xffff7a2e)); amber = grey (rgb (0xffffb020)); green = grey (rgb (0xff5fcf6a)); blue = grey (rgb (0xff3d9bff));
    violet = grey (rgb (0xffa35cff)); teal = grey (rgb (0xff19c6b7)); pink = grey (rgb (0xffff5c8a)); red = grey (rgb (0xffe5484d));
}

void setSkin (Skin s)
{
    skin = s;
    setDark (dark);
}

static look::Palette pal() { return look::palette ((look::Skin) (int) skin, dark); }

void shadow (juce::Graphics& g, juce::Rectangle<float> r, float radius, float size, float strength, float dy)
{
    look::shadow (g, pal(), r, radius, size, strength, dy);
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
    look::fillGradient (g, r, radius, top, bottom);
}

void raised (juce::Graphics& g, juce::Rectangle<float> r, float radius, float opacity)
{
    look::raised (g, pal(), r, radius, opacity);
}

void inset (juce::Graphics& g, juce::Rectangle<float> r, float radius)
{
    look::inset (g, pal(), r, radius);
}

void screen (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour accent)
{
    look::screen (g, pal(), r, radius, accent);
}

void body (juce::Graphics& g, juce::Rectangle<int> r)
{
    g.setGradientFill (juce::ColourGradient (bodyTop, 0.0f, (float) r.getY(), bodyBottom, 0.0f, (float) r.getBottom(), false));
    g.fillRect (r);
}

juce::String caps (const juce::String& text)
{
    return look::caps (text);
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
    if (porcelain())
    {
        setColour (juce::TextButton::buttonOnColourId, porcelainInk);
        setColour (juce::ToggleButton::tickColourId, porcelainInk);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, rgb (0xff3a3b3e));
        setColour (juce::TextEditor::focusedOutlineColourId, porcelainInk);
        setColour (juce::TextEditor::highlightColourId, porcelainInk.withAlpha (0.2f));
        setColour (juce::Slider::rotarySliderFillColourId, porcelainInk);
        setColour (juce::Slider::trackColourId, porcelainInk);
    }
    if (ember())
    {
        setColour (juce::TextButton::buttonOnColourId, emberAccent);
        setColour (juce::ToggleButton::tickColourId, emberAccent);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, emberAccent.withAlpha (0.7f));
        setColour (juce::TextEditor::focusedOutlineColourId, emberAccent);
        setColour (juce::TextEditor::highlightColourId, emberAccent.withAlpha (0.35f));
        setColour (juce::Slider::rotarySliderFillColourId, emberAccent);
        setColour (juce::Slider::trackColourId, emberAccent);
    }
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
    if (theme::capsSkin() && ! l.isBeingEdited())   // every caption in spaced capitals
    {
        g.setColour (l.findColour (juce::Label::textColourId));
        g.setFont (l.getFont().withExtraKerningFactor (theme::porcelain() ? 0.1f : 0.08f));
        g.drawFittedText (theme::caps (l.getText()), l.getLocalBounds().reduced (2, 0), l.getJustificationType(), 1, 0.7f);
        return;
    }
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
    const bool on = b.getToggleState();
    const auto accent = b.findColour (juce::TextButton::buttonOnColourId);

    look::pill (g, pal(), (look::Skin) (int) skin, r, base, accent, on, highlighted, down);
}

void SoftLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (getTextButtonFont (b, b.getHeight()));
    if (theme::capsSkin())
    {
        const bool on = b.getToggleState();
        const auto lit = b.findColour (juce::TextButton::buttonOnColourId);
        g.setColour (on ? (theme::porcelain() ? lit.darker (0.3f) : lit) : theme::ink);
        g.drawFittedText (theme::caps (b.getButtonText()), b.getLocalBounds().reduced (4, 1), juce::Justification::centred, 1);
        return;
    }
    g.setColour (theme::vatra() && ! b.getToggleState() ? theme::rgb (0xffd8d8d8) : b.findColour (b.getToggleState() ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 1), juce::Justification::centred, 1);
}

void SoftLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    using namespace theme;
    const float alpha = b.isEnabled() ? 1.0f : 0.45f, h = juce::jmin (18.0f, (float) b.getHeight() - 2.0f), w = h * 1.75f;
    const juce::Rectangle<float> track (1.0f, ((float) b.getHeight() - h) * 0.5f, w, h);   // a switch
    look::toggle (g, pal(), track, b.getToggleState(), green, alpha, highlighted);
    g.setColour (b.findColour (juce::ToggleButton::textColourId).withMultipliedAlpha (alpha));
    g.setFont (font (13.5f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().withTrimmedLeft ((int) w + 10), juce::Justification::centredLeft, 2);
}

void SoftLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool down, int, int, int, int, juce::ComboBox& box)
{
    using namespace theme;
    const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
    look::comboFace (g, pal(), (look::Skin) (int) skin, r);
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

    look::linearSlider (g, pal(), (look::Skin) (int) skin, x, y, w, h, pos, style == juce::Slider::LinearVertical, accent, enabled);
}

void SoftLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    look::rotary (g, theme::pal(), (look::Skin) (int) theme::skin, x, y, w, h, pos, start, end, s.getProperties().getWithDefault ("bipolar", false),
                  s.findColour (juce::Slider::rotarySliderFillColourId));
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
    g.drawFittedText (capsSkin() ? caps (text) : text, 0, 0, w, h, juce::Justification::centred, 1);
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
    const auto accent = vatra() ? vatraAccent : lumen() ? lumenBlueDeep : linen() ? linenAmber : grey (this->accent);   // one accent, one grey glyph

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
    const auto glyph = on ? (skin == Skin::soft && dark ? rgb (0xff1b1d21) : juce::Colours::white) : (hardware() ? rgb (0xff454544) : icon == Icon::record ? red : icon == Icon::play ? green.darker (0.2f) : ink);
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
        case Icon::punch:   // the punch region: two brackets round a dot
            p.startNewSubPath (c.x - s * 0.5f, c.y - s); p.lineTo (c.x - s, c.y - s); p.lineTo (c.x - s, c.y + s); p.lineTo (c.x - s * 0.5f, c.y + s);
            p.startNewSubPath (c.x + s * 0.5f, c.y - s); p.lineTo (c.x + s, c.y - s); p.lineTo (c.x + s, c.y + s); p.lineTo (c.x + s * 0.5f, c.y + s);
            g.strokePath (p, juce::PathStrokeType (1.8f));
            g.fillEllipse (c.x - s * 0.32f, c.y - s * 0.32f, s * 0.64f, s * 0.64f);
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
        case Icon::razor:   // a blade with its slot
            g.drawRoundedRectangle (c.x - s, c.y - s * 0.6f, s * 2.0f, s * 1.2f, 2.0f, 1.8f);
            g.drawLine (c.x - s * 0.5f, c.y, c.x + s * 0.5f, c.y, 1.8f);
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
