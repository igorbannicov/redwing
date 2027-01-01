#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../../plugins/Shared/Look/Look.h"

namespace daw
{
// The soft look of our plugins: a light body, raised cards with soft shadows, round knobs,
// one accent colour per module.
namespace theme
{
inline juce::Colour rgb (juce::uint32 argb) { return juce::Colour (argb); }

// The palette can be switched between the light look and a dark one (setDark), so these are variables
inline bool dark = false;
enum class Mode { light, dark, system };
inline Mode mode = Mode::light;   // what the user chose; with system the look follows the desktop (systemPrefersDark)
bool systemPrefersDark();         // the desktop's choice of the dark look: GNOME's colour scheme on Linux, else JUCE's guess
inline const auto startPalette = look::palette (look::Skin::soft, false);   // the one palette; setDark fills these in again
inline juce::Colour frameTop = startPalette.frameTop, frameBottom = startPalette.frameBottom;
inline juce::Colour bodyTop = startPalette.bodyTop, bodyBottom = startPalette.bodyBottom;
inline juce::Colour cardTop = startPalette.cardTop, cardBottom = startPalette.cardBottom;
inline juce::Colour ink = startPalette.ink, inkDim = startPalette.inkDim, groove = startPalette.groove;
inline juce::Colour screenTop = startPalette.screenTop, screenBottom = startPalette.screenBottom;
inline juce::Colour shade = startPalette.shade;
enum class Skin { soft, vatra, lumen, linen, ember, porcelain, classic };   // the whole look: the soft light/dark one, Vatra (grey panel, dark knobs, orange LEDs) Lumen (pale panel, glossy black knobs with pastel caps) Linen (warm paper, white cards, light knobs with a coloured arc) Ember (near-black, matte knobs, thin orange lines) or Porcelain (white and very calm, white knobs, thin dark lines)
inline Skin skin = Skin::soft;
inline bool vatra() { return skin == Skin::vatra; }
inline bool lumen() { return skin == Skin::lumen; }
inline bool linen() { return skin == Skin::linen; }
inline bool ember() { return skin == Skin::ember; }
inline bool porcelain() { return skin == Skin::porcelain; }
inline bool capsSkin() { return ember() || porcelain(); }   // every caption in spaced capitals
inline bool classic() { return skin == Skin::classic; }   // the old Light and Dark: bluish greys, a colour per module
inline bool hardware() { return skin != Skin::soft && skin != Skin::classic; }   // the skins that look like a device: flat strips, scales, light look
void setDark (bool on);   // the colours of the light or the dark look (the device skins have one palette each; Ember is dark); the look and feel must apply them again
void setSkin (Skin s);    // changes the skin and its palette; the look and feel must apply them again
const juce::Colour vatraAccent = rgb (0xffc27040), vatraHot = rgb (0xffb8432b);
const juce::Colour emberAccent = look::emberAccent, porcelainInk = look::porcelainInk;
const juce::Colour linenAmber = rgb (0xffd4973a), linenGreen = rgb (0xff55a97c);
const juce::Colour lumenBlue = rgb (0xff5fbdf5), lumenBlueDeep = rgb (0xff2f97e6), lumenGreen = rgb (0xff4fcf8c);

// The named colours: the soft look is grey only, so there they all become the one ink grey (setDark fills them in)
inline juce::Colour orange = rgb (0xffff7a2e), amber = rgb (0xffffb020), green = rgb (0xff5fcf6a), blue = rgb (0xff3d9bff);
inline juce::Colour violet = rgb (0xffa35cff), teal = rgb (0xff19c6b7), pink = rgb (0xffff5c8a), red = rgb (0xffe5484d);
// A colour of the soft look turned grey (the other skins keep theirs): track colours, markers, selections
inline juce::Colour grey (juce::Colour c)
{
    return skin == Skin::soft ? look::monoInk (dark).withAlpha (c.getAlpha()) : c;
}

// A soft shadow: stacked translucent rounded rectangles, each a bit larger than the last
void shadow (juce::Graphics& g, juce::Rectangle<float> r, float radius, float size, float strength, float dy);
// The same for a round thing: stacked translucent ellipses
void shadowEllipse (juce::Graphics& g, juce::Rectangle<float> r, float size, float strength, float dy);
void fillGradient (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour top, juce::Colour bottom);
// A card standing on the body
void raised (juce::Graphics& g, juce::Rectangle<float> r, float radius = 8.0f, float opacity = 1.0f);
// A recess in the body
void inset (juce::Graphics& g, juce::Rectangle<float> r, float radius = 6.0f);
// A light recessed display
void screen (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour accent);
void body (juce::Graphics& g, juce::Rectangle<int> r);

juce::String caps (const juce::String&);   // capitals, Cyrillic too (JUCE leaves it to the C locale, which does not know it)
juce::Font font (float height, bool bold = false);
juce::Font mono (float height, bool bold = false);
}

class SoftLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SoftLookAndFeel();
    void applyColours();   // the colours of the current palette, for the standard components

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font&) override;   // the built-in fonts

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float min, float max,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    juce::Button* createDocumentWindowButton (int buttonType) override;   // flat buttons in the skin's ink, no dark plate
    void positionDocumentWindowButtons (juce::DocumentWindow&, int titleBarX, int titleBarY, int titleBarW, int titleBarH,
                                        juce::Button* minimise, juce::Button* maximise, juce::Button* close, bool onLeft) override;
    juce::AlertWindow* createAlertWindow (const juce::String& title, const juce::String& message, const juce::String& button1,
                                          const juce::String& button2, const juce::String& button3, juce::MessageBoxIconType,
                                          int numButtons, juce::Component* associatedComponent) override
    {
        // no big round icon behind the text
        return juce::LookAndFeel_V4::createAlertWindow (title, message, button1, button2, button3, juce::MessageBoxIconType::NoIcon, numButtons, associatedComponent);
    }
    void drawDocumentWindowTitleBar (juce::DocumentWindow&, juce::Graphics&, int w, int h, int titleSpaceX, int titleSpaceW, const juce::Image*, bool onLeft) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int w, int h, bool vertical, int thumbStart, int thumbSize,
                        bool over, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    juce::Font getPopupMenuFont() override { return theme::font (14.5f); }
    juce::Font getLabelFont (juce::Label&) override { return theme::font (13.0f); }
    void drawLabel (juce::Graphics&, juce::Label&) override;   // in Vatra a label with the property "caps" is drawn in spaced capitals

    // A slim menu bar in the colours of the transport bar
    juce::Font getMenuBarFont (juce::MenuBarComponent&, int, const juce::String&) override { return theme::font (13.0f); }
    int getMenuBarItemWidth (juce::MenuBarComponent&, int, const juce::String& text) override
    {
        return (int) juce::GlyphArrangement::getStringWidthInt (theme::font (13.0f), text) + 22;
    }
    void drawMenuBarBackground (juce::Graphics&, int w, int h, bool isMouseOverBar, juce::MenuBarComponent&) override;
    void drawMenuBarItem (juce::Graphics&, int w, int h, int itemIndex, const juce::String& text, bool over, bool open, bool overBar,
                          juce::MenuBarComponent&) override;
};

// A slider that works finer while Shift is held: the wheel steps ten times smaller, and a drag moves the value at about a tenth
// of the usual speed (slower still when the mouse moves slowly)
class FineSlider : public juce::Slider
{
public:
    FineSlider() { fine(); }
    FineSlider (SliderStyle style, TextEntryBoxPosition text) : juce::Slider (style, text) { fine(); }

    bool wheelNeedsCtrl = false;   // without Ctrl the wheel goes to the parent, which scrolls

    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (wheelNeedsCtrl && ! e.mods.isCtrlDown())
        {
            juce::Component::mouseWheelMove (e, w);
            return;
        }

        auto d = w;
        if (e.mods.isShiftDown())
        {
            d.deltaX *= 0.1f;
            d.deltaY *= 0.1f;
        }
        juce::Slider::mouseWheelMove (e, d);
    }

private:
    void fine() { setVelocityModeParameters (0.1, 1, 0.0, true, juce::ModifierKeys::shiftModifier); }
};

// Draws a button as one of the transport icons; toggled buttons light up in the accent colour
class IconButton : public juce::Button
{
public:
    enum class Icon { rewind, play, stop, record, loop, punch, metronome, snap, razor, monitor, plus, menu };

    IconButton (Icon i, juce::Colour accentColour, const juce::String& tip) : juce::Button (tip), icon (i), accent (accentColour)
    {
        setTooltip (tip);
    }

    void setIcon (Icon i) { icon = i; repaint(); }

    std::function<void()> onRightClick;   // a right click does this instead of clicking the button

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            if (onRightClick)
                onRightClick();
            return;
        }
        juce::Button::mouseDown (e);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu())
            juce::Button::mouseUp (e);
    }

private:
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    Icon icon;
    juce::Colour accent;
};

// The round record-arm button: very dark red when off, crimson when armed. A right click calls onRightClick instead.
class ArmButton : public juce::Button
{
public:
    ArmButton() : juce::Button (TRANS ("Arm"))
    {
        setClickingTogglesState (true);
    }

    std::function<void()> onRightClick;

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            if (onRightClick)
                onRightClick();
            return;
        }
        juce::Button::mouseDown (e);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! e.mods.isPopupMenu())
            juce::Button::mouseUp (e);
    }

private:
    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const auto r = getLocalBounds().toFloat().withSizeKeepingCentre (11.0f, 11.0f);
        const bool on = getToggleState();
        auto c = on ? theme::grey (juce::Colour (0xffdc143c)) : theme::hardware() ? juce::Colour (0xff454544) : theme::skin == theme::Skin::soft ? theme::inkDim : juce::Colour (0xff4a0d16);
        if (highlighted || down)
            c = c.brighter (0.15f);
        if (on)
        {
            g.setColour (c.withAlpha (0.35f));
            g.fillEllipse (r.expanded (2.0f));
        }
        if (theme::skin == theme::Skin::soft)   // armed: a solid dot with a halo; not armed: an empty ring
        {
            if (on)
            {
                g.setColour (theme::ink);
                g.fillEllipse (r);
            }
            else
            {
                g.setColour (theme::inkDim);
                g.drawEllipse (r.reduced (1.0f), 1.5f);
            }
            return;
        }
        g.setColour (c);
        g.fillEllipse (r);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawEllipse (r, 1.0f);
    }
};
}
