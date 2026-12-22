#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <atomic>
#include <cmath>
#include <functional>

// The one place that knows the skins. The host and every plugin include it; drawing code asks it for the skin and
// paints skin-specific parts through it. The host tells the plugins (other binaries, same process) by DAW_SKIN.
namespace look
{
    enum class Skin { soft = 0, vatra, lumen, linen, ember, porcelain, classic };

    inline Skin fromName (const juce::String& n)
    {
        return n == "vatra" ? Skin::vatra : n == "lumen" ? Skin::lumen : n == "linen" ? Skin::linen
             : n == "ember" ? Skin::ember : n == "porcelain" ? Skin::porcelain : n == "classic" ? Skin::classic : Skin::soft;
    }

    inline const char* name (Skin s)
    {
        static const char* names[] { "soft", "vatra", "lumen", "linen", "ember", "porcelain", "classic" };
        return names[(int) s];
    }

    // The host's skin from DAW_SKIN, looked at a few times a second
    inline Skin skin()
    {
        static std::atomic<int> k { 0 };
        static std::atomic<juce::uint32> checked { 0 };
        const auto now = juce::Time::getMillisecondCounter();
        if (checked.load() == 0 || now - checked.load() > 250)
        {
            checked = now;
            k = (int) fromName (juce::SystemStats::getEnvironmentVariable ("DAW_SKIN", {}));
        }
        return (Skin) k.load();
    }

    const juce::Colour emberAccent (0xffe2601f), porcelainInk (0xff2a2b2e);

    // A soft shadow under a round thing: stacked translucent ellipses
    inline void shadowEllipse (juce::Graphics& g, juce::Rectangle<float> r, float size, float strength, float dy, juce::Colour shade)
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

    // The face of a knob (centre c, radius r) turned to `angle` (clockwise from 12 o'clock). Skins only; the soft look
    // keeps its own face.
    inline void face (juce::Graphics& g, juce::Point<float> c, float r, float angle, Skin s)
    {
        const auto F = [] (juce::uint32 v) { return juce::Colour (v); };
        const auto dx = std::sin (angle), dy = -std::cos (angle);
        const auto line = [&] (juce::Colour col, float from, float to, float width)
        {
            juce::Path p;
            p.startNewSubPath (c.x + dx * r * from, c.y + dy * r * from);
            p.lineTo (c.x + dx * r * to, c.y + dy * r * to);
            g.setColour (col);
            g.strokePath (p, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        const auto radial = [&] (juce::Colour a, juce::Colour b, float ox, float oy, float reach)
        {
            g.setGradientFill (juce::ColourGradient (a, c.x - r * ox, c.y - r * oy, b, c.x - r * ox + r * reach, c.y - r * oy + r * reach, true));
        };
        const auto disc = [&] (float k) { return juce::Rectangle<float> (c.x - r * k, c.y - r * k, r * k * 2.0f, r * k * 2.0f); };

        if (s == Skin::porcelain)   // a white knob, a small dark dot
        {
            shadowEllipse (g, disc (1.0f), 7.0f, 0.55f, 3.5f, F (0xff505a6e));
            radial (F (0xffffffff), F (0xffe6e7ea), 0.35f, 0.6f, 1.6f);
            g.fillEllipse (disc (1.0f));
            g.setColour (juce::Colours::white.withAlpha (0.9f));
            g.drawEllipse (disc (1.0f).reduced (0.5f), 1.0f);
            const auto da = r - juce::jmax (3.5f, r * 0.3f), dr = juce::jmax (1.6f, r * 0.09f);
            g.setColour (porcelainInk);
            g.fillEllipse (c.x + dx * da - dr, c.y + dy * da - dr, dr * 2.0f, dr * 2.0f);
            return;
        }
        if (s == Skin::ember)   // a matte dark knob, a small accent dot
        {
            shadowEllipse (g, disc (1.0f), 5.0f, 0.6f, 3.0f, F (0xff000000));
            radial (F (0xff303030), F (0xff171717), 0.3f, 0.44f, 1.6f);
            g.fillEllipse (disc (1.0f));
            g.setColour (F (0xff0b0b0b));
            g.drawEllipse (disc (1.0f).reduced (0.5f), 1.0f);
            const auto da = r - 4.0f;
            g.setColour (emberAccent);
            g.fillEllipse (c.x + dx * da - 1.2f, c.y + dy * da - 1.2f, 2.4f, 2.4f);
            return;
        }

        for (int i = 3; i >= 1; --i)   // the shadow hugs the knob: a big offset made the face look lower than its scale
        {
            g.setColour ((s == Skin::linen ? F (0xff504632) : F (0xff000000)).withAlpha (0.05f));
            g.fillEllipse (disc (1.0f + (float) i * 0.03f).translated (0.0f, r * 0.01f));
        }
        if (s == Skin::vatra)   // a dark grey knob, an orange mark
        {
            radial (F (0xff5e5e5d), F (0xff2e2e2d), 0.25f, 0.4f, 2.1f);
            g.fillEllipse (disc (0.88f));
            g.setColour (F (0xff222221));
            g.drawEllipse (disc (0.88f), 1.0f);
            g.setColour (juce::Colours::white.withAlpha (0.07f));
            g.drawEllipse (disc (0.6f), 1.0f);
            line (F (0xffc27040), 0.45f, 0.82f, juce::jmax (2.2f, r * 0.12f));
        }
        else if (s == Skin::lumen)   // a black bezel, a pastel cap, a notch
        {
            radial (F (0xff55575d), F (0xff08080a), 0.25f, 0.5f, 2.2f);
            g.fillEllipse (disc (1.0f));
            g.setColour (juce::Colours::white.withAlpha (0.14f));
            g.drawEllipse (disc (1.0f).reduced (0.5f), 1.0f);
            radial (F (0xffb4f0cf), F (0xff4fcf8c), 0.2f, 0.25f, 1.3f);
            g.fillEllipse (disc (0.6f));
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.drawEllipse (disc (0.57f), 1.0f);
            line (F (0xff58d395), 0.62f, 0.98f, juce::jmax (2.6f, r * 0.2f));
        }
        else   // Linen: a light matte knob, a dark line
        {
            g.setColour (F (0xffe2dfda));
            g.fillEllipse (disc (1.0f));
            g.setColour (F (0xffc4bfb5));
            g.drawEllipse (disc (1.0f).reduced (0.5f), 1.0f);
            radial (F (0xffffffff), F (0xffdedbd6), 0.3f, 0.4f, 2.4f);
            g.fillEllipse (disc (0.86f));
            g.setColour (juce::Colours::black.withAlpha (0.08f));
            g.drawEllipse (disc (0.86f), 1.0f);
            line (F (0xff3b3a38), 0.3f, 0.7f, juce::jmax (2.2f, r * 0.1f));
        }
    }

    const juce::Colour vatraAccent (0xffc27040), lumenBlue (0xff5fbdf5);

    // Every colour of a look. The device skins have one palette each (Ember is the dark one); the soft look has a light and a dark.
    struct Palette
    {
        juce::Colour frameTop, frameBottom, bodyTop, bodyBottom, cardTop, cardBottom, ink, inkDim, groove, screenTop, screenBottom, shade;
        juce::Colour insetFill, insetEdge, insetLight, screenEdge;
        bool dark;
        float lift = 1.0f;   // how far a card floats: the soft look lifts its cards with a wide shadow
    };

    inline Palette palette (Skin s, bool dark)
    {
        const auto C = [] (juce::uint32 v) { return juce::Colour (v); };
        switch (s)
        {
            case Skin::porcelain: return { C (0xffe9eaed), C (0xffe1e3e7), C (0xffe4e6ea), C (0xffdfe1e5), C (0xfff6f6f7), C (0xffececee), C (0xff3a3b3e), C (0xff9a9ca1), C (0xffd3d5da), C (0xffdcdee2), C (0xfff0f1f3), C (0xff505a6e),
                                           C (0xffd2d9e6), C (0xffbcc4d4), C (0xfff6f8fc), C (0xffc2cadb), false };
            case Skin::ember:     return { C (0xff1e1e1e), C (0xff191919), C (0xff171717), C (0xff141414), C (0xff1e1e1e), C (0xff191919), C (0xffb9b9b9), C (0xff6c6c6c), C (0xff2c2c2c), C (0xff101010), C (0xff1a1a1a), C (0xff000000),
                                           C (0xff1f1f1f), C (0xff4a4a4a), C (0xff3c3c3c), C (0xff4a4a4a), true };
            case Skin::linen:     return { C (0xffe9e5dd), C (0xffdfdad0), C (0xffe6e1d8), C (0xffdcd7cd), C (0xfff3f1ee), C (0xffe9e6e1), C (0xff4a4846), C (0xff9a9690), C (0xffd3cec5), C (0xffdcd7cd), C (0xffeeebe6), C (0xff504632),
                                           C (0xffd9d4ca), C (0xffc9c4ba), C (0xffffffff), C (0xffc2cadb), false };
            case Skin::lumen:     return { C (0xfff6f6f7), C (0xffe9eaec), C (0xfff1f1f2), C (0xffe5e6e9), C (0xfffbfbfc), C (0xffdcdde1), C (0xff2b2d31), C (0xff85878d), C (0xffc5c7cc), C (0xffdfe0e4), C (0xfff1f1f2), C (0xff202428),
                                           C (0xffd3d5da), C (0xffbfc1c7), C (0xffffffff), C (0xffc2cadb), false };
            case Skin::vatra:     return { C (0xffa6a6a4), C (0xff949492), C (0xffb8b8b6), C (0xffa0a09e), C (0xffcbcbc9), C (0xffb6b6b4), C (0xff1a1a1a), C (0xff4a4a48), C (0xff7e7e7c), C (0xff8f8f8d), C (0xffa8a8a6), C (0xff000000),
                                           C (0xff8d8d8b), C (0xff7a7a78), C (0xffc4c4c2), C (0xffc2cadb), false };
            default: break;
        }
        if (s == Skin::classic)   // the old Light and Dark: bluish greys, a colour per module
        {
            if (dark)
                return { C (0xff3a3a3a), C (0xff323232), C (0xff2d2d2d), C (0xff272727), C (0xff434343), C (0xff393939), C (0xffe2e2e2), C (0xffa2a2a2), C (0xff5b5b5b), C (0xff1d1d1d), C (0xff2a2a2a), C (0xff000000),
                         C (0xff1f1f1f), C (0xff4a4a4a), C (0xff3c3c3c), C (0xff4a4a4a), true };
            return { C (0xffe4e9f2), C (0xffcdd5e3), C (0xfff2f5fa), C (0xffdbe1ec), C (0xfffcfdff), C (0xffe7ebf3), C (0xff2a3140), C (0xff687287), C (0xffbcc4d3), C (0xffdfe5ef), C (0xfff2f5fa), C (0xff1b2438),
                     C (0xffd2d9e6), C (0xffbcc4d4), C (0xfff6f8fc), C (0xffc2cadb), false };
        }
        // The soft look: grey only. Light and Dark share the shapes; the surfaces are turned over
        if (dark)
            return { C (0xff202328), C (0xff1a1c20), C (0xff1b1d21), C (0xff16181c), C (0xff272b31), C (0xff1f2227), C (0xffe8ebf0), C (0xff8c95a3), C (0xff353a42), C (0xff0e0f12), C (0xff1b1d21), C (0xff000000),
                     C (0xff121417), C (0xff2c3037), C (0xff2a2e35), C (0xff2c3037), true, 2.2f };
        return { C (0xffeef0f3), C (0xffe3e6eb), C (0xffeceff3), C (0xffe6e9ee), C (0xfff7f8fa), C (0xffeff1f4), C (0xff262b33), C (0xff7b8493), C (0xffd5d9e0), C (0xffe2e5ea), C (0xfff2f3f5), C (0xff5a6270),
                 C (0xffe3e6eb), C (0xffcdd2da), C (0xffffffff), C (0xffd0d4db), false, 2.2f };
    }

    // The one ink of the soft look's lit things (a lit key, a toggle, a coloured line): dark grey, light grey in Dark
    inline juce::Colour monoInk (bool dark) { return dark ? juce::Colour (0xffb3b9c2) : juce::Colour (0xff5b626c); }

    // The one accent colour of a skin (the soft look keeps one accent per module)
    inline juce::Colour accent (Skin s)
    {
        switch (s)
        {
            case Skin::vatra:     return vatraAccent;
            case Skin::lumen:     return juce::Colour (0xff2f97e6);
            case Skin::linen:     return juce::Colour (0xffd4973a);
            case Skin::ember:     return emberAccent;
            case Skin::porcelain: return juce::Colour (0xff3a3b3e);
            default:              return juce::Colour (0xffff7a2e);
        }
    }

    // Corners are softened, not round: cards and displays ask for more than they get
    inline float soften (float radius) { return juce::jmin (radius, 7.0f); }

    // The soft look has three corner sizes: a card 18, a display 12, anything smaller as asked (a control 9 at most)
    inline float fit (const Palette& p, float radius)
    {
        if (p.lift <= 1.0f)
            return soften (radius);
        return radius >= 14.0f ? 18.0f : radius >= 10.0f ? 12.0f : juce::jmin (radius, 9.0f);
    }

    inline void shadow (juce::Graphics& g, const Palette& p, juce::Rectangle<float> r, float radius, float size, float strength, float dy, bool exact = false)
    {
        size *= 0.3f;
        strength *= 0.6f;
        dy *= 0.5f;
        if (! exact)
            radius = soften (radius);
        constexpr int layers = 2;
        for (int i = layers; i >= 1; --i)
        {
            const float pad = size * (float) i / (float) layers;
            g.setColour (p.shade.withAlpha (strength / (float) layers));
            g.fillRoundedRectangle (r.expanded (pad).translated (0.0f, dy), radius + pad);
        }
    }

    inline void fillGradient (juce::Graphics& g, juce::Rectangle<float> r, float radius, juce::Colour top, juce::Colour bottom, bool exact = false)
    {
        g.setGradientFill (juce::ColourGradient (top, r.getX(), r.getY(), bottom, r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, exact ? radius : soften (radius));
    }

    inline void raised (juce::Graphics& g, const Palette& p, juce::Rectangle<float> r, float radius, float opacity = 1.0f)
    {
        radius = fit (p, radius);
        shadow (g, p, r, radius, 7.0f * p.lift, 0.18f * opacity * (p.lift > 1.0f ? 1.4f : 1.0f), 3.0f * p.lift, true);
        fillGradient (g, r, radius, p.cardTop.withMultipliedAlpha (opacity), p.cardBottom.withMultipliedAlpha (opacity), true);
        g.setColour (p.groove.withMultipliedAlpha (opacity * 0.8f));
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
    }

    inline void inset (juce::Graphics& g, const Palette& p, juce::Rectangle<float> r, float radius)
    {
        radius = fit (p, radius);
        g.setColour (p.insetFill);
        g.fillRoundedRectangle (r, radius);
        g.setColour (p.insetEdge);
        g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
        g.setColour (p.insetLight);
        g.drawLine (r.getX() + radius, r.getBottom() + 0.5f, r.getRight() - radius, r.getBottom() + 0.5f, 1.0f);
    }

    inline void screen (juce::Graphics& g, const Palette& p, juce::Rectangle<float> r, float radius, juce::Colour accent)
    {
        radius = fit (p, radius);
        g.setColour (p.screenEdge);
        g.fillRoundedRectangle (r.expanded (1.0f), radius + 1.0f);
        fillGradient (g, r, radius, p.screenTop, p.screenBottom, true);
        g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.2f), r.getCentreX(), r.getBottom(), accent.withAlpha (0.0f),
                                                 r.getCentreX() - r.getWidth() * 0.55f, r.getBottom(), true));
        g.fillRoundedRectangle (r, radius);
    }

    // The background of a push button (r is the button's rectangle already reduced); `accent` is its lit colour
    inline void pill (juce::Graphics& g, const Palette& p, Skin skin, juce::Rectangle<float> r, juce::Colour base, juce::Colour accent, bool on, bool highlighted, bool down)
    {
        float radius = 6.0f;
        using juce::Colour;
    if (skin == Skin::vatra)   // black keys, lit with their own colour
    {
        shadow (g, p, r, radius, 4.0f, 0.35f, 2.0f);
        if (on)
            fillGradient (g, r, radius, accent.brighter (0.15f), accent.darker (0.2f));
        else
            fillGradient (g, r, radius, juce::Colour (0xff5c5c5b), juce::Colour (0xff3a3a39));
        g.setColour (juce::Colours::white.withAlpha (on ? 0.0f : highlighted ? 0.22f : 0.12f));
        g.drawLine (r.getX() + radius, r.getY() + 0.5f, r.getRight() - radius, r.getY() + 0.5f, 1.0f);
        if (down)
        {
            g.setColour (p.shade.withAlpha (0.25f));
            g.fillRoundedRectangle (r, radius);
        }
        return;
    }
    if (skin == Skin::porcelain)   // white pills with a soft shadow; a lit one is pressed in, light grey
    {
        radius = r.getHeight() * 0.5f;
        if (on)
        {
            fillGradient (g, r, radius, juce::Colour (0xffe0e2e6), juce::Colour (0xffe9eaed));
            g.saveState();
            g.reduceClipRegion (r.toNearestInt());
            for (int i = 0; i < 3; ++i)
            {
                g.setColour (p.shade.withAlpha (0.12f - 0.035f * (float) i));
                g.drawRoundedRectangle (r.translated (0.0f, (float) i + 1.0f), radius, 1.5f);
            }
            g.restoreState();
        }
        else
        {
            shadow (g, p, r, radius, 5.0f, 0.4f, 3.0f);
            fillGradient (g, r, radius, highlighted ? juce::Colour (0xffffffff) : p.cardTop.brighter (0.3f), p.cardBottom);
            g.setColour (juce::Colours::white.withAlpha (0.9f));
            g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.0f);
        }
        if (down)
        {
            g.setColour (p.shade.withAlpha (0.08f));
            g.fillRoundedRectangle (r, radius);
        }
        return;
    }
    if (skin == Skin::ember)   // dark keys with a light top edge; a lit one is pressed in, its text glows
    {
        shadow (g, p, r, radius, 4.0f, 0.4f, 2.0f);
        if (on)
            fillGradient (g, r, radius, juce::Colour (0xff141414), juce::Colour (0xff191919));
        else
            fillGradient (g, r, radius, juce::Colour (0xff2a2a2a), juce::Colour (0xff202020));
        g.setColour (juce::Colour (0xff0e0e0e));
        g.drawRoundedRectangle (r, radius, 1.0f);
        if (! on)
        {
            g.setColour (juce::Colours::white.withAlpha (highlighted ? 0.14f : 0.08f));
            g.drawLine (r.getX() + radius, r.getY() + 1.0f, r.getRight() - radius, r.getY() + 1.0f, 1.0f);
        }
        if (down)
        {
            g.setColour (p.shade.withAlpha (0.25f));
            g.fillRoundedRectangle (r, radius);
        }
        return;
    }
    if (skin == Skin::lumen || skin == Skin::linen)   // pale keys with a soft shadow (Linen: round); a lit one glows (Lumen) or is just coloured
    {
        if (skin == Skin::linen)   // a true pill: the shared helpers soften big radii, so it is drawn here
        {
            radius = r.getHeight() * 0.5f;
            for (int i = 2; i >= 1; --i)
            {
                g.setColour (p.shade.withAlpha (0.1f));
                g.fillRoundedRectangle (r.expanded ((float) i * 0.8f).translated (0.0f, 1.0f), radius + (float) i * 0.8f);
            }
            const auto top = on ? accent.brighter (0.35f) : p.cardTop, bottom = on ? accent : p.cardBottom;
            g.setGradientFill (juce::ColourGradient (top, r.getX(), r.getY(), bottom, r.getX(), r.getBottom(), false));
            g.fillRoundedRectangle (r, radius);
            g.setColour (on ? accent.darker (0.2f) : p.groove);
            g.drawRoundedRectangle (r, radius, 1.0f);
            if (down)
            {
                g.setColour (p.shade.withAlpha (0.12f));
                g.fillRoundedRectangle (r, radius);
            }
            return;
        }
        shadow (g, p, r, radius, 4.0f, 0.3f, 2.0f);
        if (on)
        {
            if (skin == Skin::lumen)
            {
            g.setColour (accent.withAlpha (0.35f));
            g.fillRoundedRectangle (r.expanded (2.0f), radius + 2.0f);
            }
            fillGradient (g, r, radius, accent.brighter (0.35f), accent);
        }
        else
            fillGradient (g, r, radius, p.cardTop, p.cardBottom);
        g.setColour (on ? accent.darker (0.2f) : p.groove);
        g.drawRoundedRectangle (r, radius, 1.0f);
        if (down)
        {
            g.setColour (p.shade.withAlpha (0.12f));
            g.fillRoundedRectangle (r, radius);
        }
        return;
    }
    if (skin == Skin::soft)   // grey only: a raised key, a lit one is a darker (in Dark: lighter) grey with the same soft shadow
    {
        shadow (g, p, r, radius, 6.0f, p.dark ? 0.5f : 0.3f, 3.0f);
        if (on)
            fillGradient (g, r, radius, p.dark ? juce::Colour (0xffc2c8d0) : juce::Colour (0xff5b626c), p.dark ? juce::Colour (0xffa3aab4) : juce::Colour (0xff4a5058));
        else
            fillGradient (g, r, radius, p.cardTop, p.cardBottom);
        g.setColour (p.dark ? juce::Colours::white.withAlpha (on ? 0.0f : 0.07f) : juce::Colours::white.withAlpha (on ? 0.18f : 0.8f));
        g.drawLine (r.getX() + radius, r.getY() + 0.5f, r.getRight() - radius, r.getY() + 0.5f, 1.0f);
        if (down)
        {
            g.setColour (p.shade.withAlpha (0.12f));
            g.fillRoundedRectangle (r, radius);
        }
        return;
    }
    if (on)
        fillGradient (g, r, radius, accent.brighter (0.15f), accent.darker (0.08f));
    else
        fillGradient (g, r, radius, base.interpolatedWith (p.cardTop, 0.4f), p.cardBottom);
    if (highlighted && ! on)
    {
        g.setColour (accent.withAlpha (0.12f));
        g.fillRoundedRectangle (r, radius);
    }
    g.setColour (on ? accent.darker (0.3f) : p.groove);
    g.drawRoundedRectangle (r, radius, 1.0f);
    if (down)
    {
        g.setColour (p.shade.withAlpha (0.08f));
        g.fillRoundedRectangle (r, radius);
    }
    }

    // A linear slider (fader) of the skin: pos is the thumb's position in pixels, accent the track colour of the soft look
    inline void linearSlider (juce::Graphics& g, const Palette& p, Skin skin, int x, int y, int w, int h, float pos, bool vertical, juce::Colour accent, bool enabled)
    {
        using juce::Colour;
        const auto style = vertical ? juce::Slider::LinearVertical : juce::Slider::LinearHorizontal;
    if (skin == Skin::soft)   // no channel: two thin rails (dark below the thumb, light above it), ticks, a small grey bar for a thumb
    {
        const float a = enabled ? 1.0f : 0.4f;
        const auto below = p.dark ? juce::Colour (0xffb3b9c2) : juce::Colour (0xff4a5058), above = p.dark ? juce::Colour (0xff4a5058) : juce::Colour (0xffb3b9c2);
        const auto bar = [&] (juce::Rectangle<float> cap)
        {
            shadow (g, p, cap, 3.0f, 8.0f, 0.5f, 5.0f);
            fillGradient (g, cap, 3.0f, juce::Colour (0xff8b929c).withAlpha (a), juce::Colour (0xff646b75).withAlpha (a));
            g.setColour (juce::Colours::white.withAlpha (0.3f * a));
            g.drawLine (cap.getX() + 3.0f, cap.getY() + 0.5f, cap.getRight() - 3.0f, cap.getY() + 0.5f, 1.0f);
        };
        if (vertical)
        {
            const float cx = (float) x + (float) w * 0.5f, top = (float) y + 6.0f, bottom = (float) (y + h) - 6.0f;
            for (int i = 0; i <= 10 && w >= 30; ++i)
            {
                const float ty = top + (bottom - top) * (float) i / 10.0f, len = i % 5 == 0 ? 5.0f : 3.0f;
                g.setColour (p.inkDim.withAlpha (0.8f * a));
                g.fillRect (cx - 8.0f - len, ty - 0.5f, len, 1.0f);
                g.fillRect (cx + 8.0f, ty - 0.5f, len, 1.0f);
            }
            for (float rx : { cx - 4.0f, cx + 2.0f })
            {
                g.setColour (above.withAlpha (a));
                g.fillRoundedRectangle (rx, top, 2.0f, juce::jmax (0.0f, pos - top), 1.0f);
                g.setColour (below.withAlpha (a));
                g.fillRoundedRectangle (rx, pos, 2.0f, juce::jmax (0.0f, bottom - pos), 1.0f);
            }
            bar (juce::Rectangle<float> (26.0f, 6.0f).withCentre ({ cx, pos }));
        }
        else
        {
            const float cy = (float) y + (float) h * 0.5f, left = (float) x + 6.0f, right = (float) (x + w) - 6.0f;
            g.setColour (below.withAlpha (a));
            g.fillRoundedRectangle (left, cy - 1.0f, juce::jmax (0.0f, pos - left), 2.0f, 1.0f);
            g.setColour (above.withAlpha (a));
            g.fillRoundedRectangle (pos, cy - 1.0f, juce::jmax (0.0f, right - pos), 2.0f, 1.0f);
            bar (juce::Rectangle<float> (6.0f, 20.0f).withCentre ({ pos, cy }));
        }
        return;
    }
    if (style == juce::Slider::LinearVertical && skin == Skin::porcelain)   // a soft p.groove, a light line above the cap and a dark one below, a white pill cap
    {
        const float cx = (float) x + (float) w * 0.5f, top = (float) y + 6.0f, bottom = (float) (y + h) - 6.0f;
        const float a = enabled ? 1.0f : 0.4f;
        const juce::Rectangle<float> rail (cx - 4.0f, top, 8.0f, bottom - top);
        g.setColour (juce::Colour (0xffe2e3e6));
        g.fillRoundedRectangle (rail, 4.0f);
        g.setColour (p.shade.withAlpha (0.18f));
        g.drawRoundedRectangle (rail.reduced (0.5f), 4.0f, 1.0f);
        g.setColour (juce::Colour (0xffcdcfd4));
        g.fillRoundedRectangle (cx - 1.0f, top + 4.0f, 2.0f, bottom - top - 8.0f, 1.0f);
        g.setColour (porcelainInk.withAlpha (0.85f * a));
        g.fillRoundedRectangle (cx - 1.0f, pos, 2.0f, juce::jmax (0.0f, bottom - 4.0f - pos), 1.0f);
        const juce::Rectangle<float> cap (cx - 14.0f, pos - 7.5f, 28.0f, 15.0f);
        shadow (g, p, cap, 7.5f, 7.0f, 0.55f, 4.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffffff), 0.0f, cap.getY(), juce::Colour (0xffececee), 0.0f, cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 7.5f);
        g.setColour (porcelainInk.withAlpha (a));
        g.fillRect (cx - 6.0f, pos - 0.75f, 12.0f, 1.5f);
        return;
    }

    if (style == juce::Slider::LinearVertical && skin == Skin::ember)   // a 2 px rail, a 1 px accent line up to the cap, a dark cap with a thin accent mark
    {
        const float cx = (float) x + (float) w * 0.5f, top = (float) y + 6.0f, bottom = (float) (y + h) - 6.0f;
        const float a = enabled ? 1.0f : 0.4f;
        g.setColour (juce::Colour (0xff0b0b0b));
        g.fillRoundedRectangle (cx - 1.0f, top, 2.0f, bottom - top, 1.0f);
        g.setColour (emberAccent.withAlpha (0.75f * a));
        g.fillRect (cx - 0.5f, pos, 1.0f, juce::jmax (0.0f, bottom - pos));
        const juce::Rectangle<float> cap (cx - 14.0f, pos - 8.0f, 28.0f, 16.0f);
        shadow (g, p, cap, 5.0f, 6.0f, 0.6f, 4.0f);
        fillGradient (g, cap, 5.0f, juce::Colour (0xff333333), juce::Colour (0xff232323));
        g.setColour (juce::Colour (0xff0c0c0c));
        g.drawRoundedRectangle (cap, 5.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.1f));
        g.drawLine (cap.getX() + 5.0f, cap.getY() + 1.5f, cap.getRight() - 5.0f, cap.getY() + 1.5f, 1.0f);
        g.setColour (emberAccent.withAlpha (0.8f * a));
        g.fillRect (cx - 8.0f, pos - 0.5f, 16.0f, 1.0f);
        return;
    }

    if (style == juce::Slider::LinearVertical && skin == Skin::linen)   // a thin dark line with a flat grey cap
    {
        const float cx = (float) x + (float) w * 0.5f;
        g.setColour (juce::Colour (0xff6e6c6a).withAlpha (enabled ? 1.0f : 0.4f));
        g.fillRoundedRectangle (cx - 1.5f, (float) y + 6.0f, 3.0f, (float) h - 12.0f, 1.5f);
        const juce::Rectangle<float> cap (cx - 14.0f, pos - 4.5f, 28.0f, 9.0f);
        shadow (g, p, cap, 2.0f, 4.0f, 0.4f, 2.0f);
        fillGradient (g, cap, 2.0f, juce::Colour (0xff8a8885), juce::Colour (0xff5e5c5a));
        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.drawLine (cx - 6.0f, pos, cx + 6.0f, pos, 1.0f);
        return;
    }

    if (style == juce::Slider::LinearVertical && skin == Skin::lumen)
    {
        const float cx = (float) x + (float) w * 0.5f;
        const float top = (float) y + 6.0f, bottom = (float) (y + h) - 6.0f;
        const juce::Rectangle<float> rail (cx - 3.0f, top, 6.0f, bottom - top);
        g.setColour (juce::Colour (0xffcfd1d6));
        g.fillRoundedRectangle (rail, 3.0f);
        g.setColour (juce::Colours::black.withAlpha (0.12f));
        g.drawRoundedRectangle (rail.reduced (0.5f), 3.0f, 1.0f);
        const auto blue = look::lumenBlue.withAlpha (enabled ? 1.0f : 0.4f);
        g.setColour (blue.withAlpha (0.3f));
        g.fillRoundedRectangle (cx - 5.0f, pos, 10.0f, juce::jmax (0.0f, bottom - pos), 5.0f);
        g.setColour (blue);
        g.fillRoundedRectangle (cx - 3.0f, pos, 6.0f, juce::jmax (0.0f, bottom - pos), 3.0f);
        const juce::Rectangle<float> cap (cx - 8.0f, pos - 7.5f, 16.0f, 15.0f);
        shadow (g, p, cap, 5.0f, 5.0f, 0.5f, 3.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4c52), cap.getCentreX(), cap.getY(), juce::Colour (0xff101114), cap.getCentreX(), cap.getBottom() - 6.0f, true));
        g.fillRoundedRectangle (cap, 5.0f);
        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.drawLine (cap.getX() + 4.0f, cap.getY() + 0.5f, cap.getRight() - 4.0f, cap.getY() + 0.5f, 1.0f);
        const auto pill = cap.reduced (3.5f, 4.5f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff9ad8fa), 0.0f, pill.getY(), juce::Colour (0xff4fb0ee), 0.0f, pill.getBottom(), false));
        g.fillRoundedRectangle (pill, 3.0f);
        return;
    }

    if (style == juce::Slider::LinearVertical && skin == Skin::vatra)
    {
        const float cx = (float) x + (float) w * 0.5f;
        const float top = (float) y + 6.0f, bottom = (float) (y + h) - 6.0f;
        g.setColour (juce::Colour (0xff3a3a39).withAlpha (0.9f));
        g.fillRoundedRectangle (cx - 2.0f, top, 4.0f, bottom - top, 2.0f);
        g.setColour (look::vatraAccent.withAlpha (enabled ? 1.0f : 0.4f));
        g.fillRoundedRectangle (cx - 2.0f, pos, 4.0f, juce::jmax (0.0f, bottom - pos), 2.0f);
        const juce::Rectangle<float> cap (cx - 15.0f, pos - 6.5f, 30.0f, 13.0f);
        shadow (g, p, cap, 6.5f, 8.0f, 0.5f, 5.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5c5c5b), 0.0f, cap.getY(), juce::Colour (0xff383837), 0.0f, cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 6.5f);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawLine (cap.getX() + 6.0f, cap.getY() + 0.5f, cap.getRight() - 6.0f, cap.getY() + 0.5f, 1.0f);
        g.setColour (look::vatraAccent.withAlpha (enabled ? 1.0f : 0.4f));
        g.drawRoundedRectangle (cap.reduced (1.5f), 5.0f, 1.0f);
        return;
    }

    if (style == juce::Slider::LinearVertical)
    {
        const float cx = (float) x + (float) w * 0.5f;
        const juce::Rectangle<float> track ((float) cx - 2.0f, (float) y + 4.0f, 4.0f, (float) h - 8.0f);
        inset (g, p, track, 2.0f);
        const juce::Rectangle<float> thumb (cx - 11.0f, pos - 12.0f, 22.0f, 24.0f);
        shadow (g, p, thumb, 5.0f, 9.0f, 0.45f, 3.0f);
        fillGradient (g, thumb, 5.0f, p.cardTop, p.cardBottom);
        g.setColour (p.groove);
        g.drawRoundedRectangle (thumb, 5.0f, 1.0f);
        g.setColour (p.groove.withAlpha (0.7f));
        for (float dy : { -7.0f, -4.0f, 4.0f, 7.0f })
            g.fillRect (cx - 7.0f, pos + dy, 14.0f, 1.0f);
        g.setColour (accent.withAlpha (enabled ? 1.0f : 0.4f));
        g.fillRoundedRectangle (cx - 9.0f, pos - 1.5f, 18.0f, 3.0f, 1.5f);
        return;
    }

    if (skin == Skin::porcelain)
    {
        const float cy = (float) y + (float) h * 0.5f, left = (float) x + 6.0f, right = (float) (x + w) - 6.0f;
        const float a = enabled ? 1.0f : 0.4f;
        const juce::Rectangle<float> rail (left, cy - 4.0f, right - left, 8.0f);
        g.setColour (juce::Colour (0xffe2e3e6));
        g.fillRoundedRectangle (rail, 4.0f);
        g.setColour (p.shade.withAlpha (0.18f));
        g.drawRoundedRectangle (rail.reduced (0.5f), 4.0f, 1.0f);
        g.setColour (juce::Colour (0xffcdcfd4));
        g.fillRoundedRectangle (left + 4.0f, cy - 1.0f, right - left - 8.0f, 2.0f, 1.0f);
        g.setColour (porcelainInk.withAlpha (0.85f * a));
        g.fillRoundedRectangle (left + 4.0f, cy - 1.0f, juce::jmax (0.0f, pos - left - 4.0f), 2.0f, 1.0f);
        const juce::Rectangle<float> cap (pos - 7.5f, cy - 12.0f, 15.0f, 24.0f);
        shadow (g, p, cap, 7.5f, 7.0f, 0.55f, 4.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffffff), 0.0f, cap.getY(), juce::Colour (0xffececee), 0.0f, cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 7.5f);
        g.setColour (porcelainInk.withAlpha (a));
        g.fillRect (pos - 0.75f, cy - 6.0f, 1.5f, 12.0f);
        return;
    }

    if (skin == Skin::ember)
    {
        const float cy = (float) y + (float) h * 0.5f, left = (float) x + 6.0f, right = (float) (x + w) - 6.0f;
        const float a = enabled ? 1.0f : 0.4f;
        g.setColour (juce::Colour (0xff0b0b0b));
        g.fillRoundedRectangle (left, cy - 1.0f, right - left, 2.0f, 1.0f);
        g.setColour (emberAccent.withAlpha (0.75f * a));
        g.fillRect (left, cy - 0.5f, juce::jmax (0.0f, pos - left), 1.0f);
        const juce::Rectangle<float> cap (pos - 7.0f, cy - 11.0f, 14.0f, 22.0f);
        shadow (g, p, cap, 5.0f, 6.0f, 0.6f, 3.0f);
        fillGradient (g, cap, 5.0f, juce::Colour (0xff333333), juce::Colour (0xff232323));
        g.setColour (juce::Colour (0xff0c0c0c));
        g.drawRoundedRectangle (cap, 5.0f, 1.0f);
        g.setColour (emberAccent.withAlpha (0.8f * a));
        g.fillRect (pos - 0.5f, cy - 6.0f, 1.0f, 12.0f);
        return;
    }

    if (skin == Skin::linen)
    {
        const float cy = (float) y + (float) h * 0.5f, left = (float) x + 6.0f, right = (float) (x + w) - 6.0f;
        g.setColour (juce::Colour (0xff6e6c6a).withAlpha (enabled ? 1.0f : 0.4f));
        g.fillRoundedRectangle (left, cy - 1.5f, right - left, 3.0f, 1.5f);
        const juce::Rectangle<float> cap (pos - 4.5f, cy - 9.0f, 9.0f, 18.0f);
        shadow (g, p, cap, 2.0f, 4.0f, 0.4f, 2.0f);
        fillGradient (g, cap, 2.0f, juce::Colour (0xff8a8885), juce::Colour (0xff5e5c5a));
        return;
    }

    if (skin == Skin::lumen)
    {
        const float cy = (float) y + (float) h * 0.5f, left = (float) x + 8.0f, right = (float) (x + w) - 8.0f;
        g.setColour (juce::Colour (0xffcfd1d6));
        g.fillRoundedRectangle (left, cy - 3.0f, right - left, 6.0f, 3.0f);
        g.setColour (look::lumenBlue.withAlpha (enabled ? 1.0f : 0.4f));
        g.fillRoundedRectangle (left, cy - 3.0f, juce::jmax (0.0f, pos - left), 6.0f, 3.0f);
        const juce::Rectangle<float> cap (pos - 5.5f, cy - 7.0f, 11.0f, 14.0f);
        shadow (g, p, cap, 4.0f, 4.0f, 0.5f, 2.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4c52), cap.getCentreX(), cap.getY(), juce::Colour (0xff101114), cap.getCentreX(), cap.getBottom(), true));
        g.fillRoundedRectangle (cap, 4.0f);
        const auto pill = cap.reduced (2.5f, 4.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff9ad8fa), 0.0f, pill.getY(), juce::Colour (0xff4fb0ee), 0.0f, pill.getBottom(), false));
        g.fillRoundedRectangle (pill, 2.0f);
        return;
    }

    if (skin == Skin::vatra)
    {
        const float cy = (float) y + (float) h * 0.5f, left = (float) x + 6.0f, right = (float) (x + w) - 6.0f;
        g.setColour (juce::Colour (0xff3a3a39).withAlpha (0.9f));
        g.fillRoundedRectangle (left, cy - 2.0f, right - left, 4.0f, 2.0f);
        g.setColour (look::vatraAccent.withAlpha (enabled ? 1.0f : 0.4f));
        g.fillRoundedRectangle (left, cy - 2.0f, juce::jmax (0.0f, pos - left), 4.0f, 2.0f);
        const juce::Rectangle<float> cap (pos - 6.5f, cy - 10.0f, 13.0f, 20.0f);
        shadow (g, p, cap, 6.5f, 6.0f, 0.5f, 3.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5c5c5b), cap.getX(), 0.0f, juce::Colour (0xff383837), cap.getRight(), 0.0f, false));
        g.fillRoundedRectangle (cap, 6.5f);
        g.setColour (look::vatraAccent.withAlpha (enabled ? 1.0f : 0.4f));
        g.drawRoundedRectangle (cap.reduced (1.5f), 5.0f, 1.0f);
        return;
    }

    const float cy = (float) y + (float) h * 0.5f;
    const juce::Rectangle<float> track ((float) x + 2.0f, cy - 2.0f, (float) w - 4.0f, 4.0f);
    inset (g, p, track, 2.0f);
    g.setColour (accent.withAlpha (enabled ? 0.9f : 0.35f));
    g.fillRoundedRectangle (track.getX() + 1.0f, track.getY() + 1.0f, juce::jmax (2.0f, pos - track.getX() - 1.0f), track.getHeight() - 2.0f, 1.0f);
    const juce::Rectangle<float> thumb (pos - 3.0f, cy - 6.0f, 6.0f, 12.0f);
    fillGradient (g, thumb, 3.0f, p.cardTop, p.cardBottom);
    g.setColour (p.groove);
    g.drawRoundedRectangle (thumb, 3.0f, 1.0f);
    }

    // A whole rotary knob of a skin or of the soft look in the square x, y, w, h: scale, arc, face, pointer.
    // pos is 0..1, start and end the angles of the arc (clockwise from 12 o'clock).
    inline void rotary (juce::Graphics& g, const Palette& p, Skin skin, int x, int y, int w, int h, float pos, float start, float end, bool bipolar, juce::Colour accent,
                         const std::function<juce::String (int)>& scaleText = {})
    {
    const float size = (float) juce::jmin (w, h);
    const juce::Point<float> c ((float) x + (float) w * 0.5f, (float) y + (float) h * 0.5f);
    const float outer = size * 0.5f - 2.0f, arcRadius = outer - 3.5f, knob = arcRadius - 3.5f;

    if (skin == Skin::porcelain)   // a white knob, a fine ring of dots, a small dark dot
    {
        const float r = size * 0.5f - 1.0f, k = size * 0.32f;
        const float a = start + (end - start) * pos;
        for (int i = 0; i <= 24 && size >= 30.0f; ++i)
        {
            const float ta = start + (end - start) * (float) i / 24.0f;
            g.setColour (juce::Colour (0xffb4b6bb));
            g.drawLine (c.x + std::sin (ta) * (r - 2.0f), c.y - std::cos (ta) * (r - 2.0f), c.x + std::sin (ta) * r, c.y - std::cos (ta) * r, 0.9f);
        }
        look::face (g, c, k, a, look::Skin::porcelain);
        return;
    }

    if (skin == Skin::ember)   // a matte dark knob, a ring of ticks, a hairline accent arc and a small accent dot
    {
        const float r = size * 0.5f - 1.0f, arcR = r - 5.0f, k = arcR - 4.0f;
        const float a = start + (end - start) * pos;
        for (int i = 0; i <= 12 && size >= 30.0f; ++i)   // a small knob has no room for the ticks
        {
            const float ta = start + (end - start) * (float) i / 12.0f;
            g.setColour (juce::Colour (0xff3a3a3a));
            g.drawLine (c.x + std::sin (ta) * (r - 3.0f), c.y - std::cos (ta) * (r - 3.0f), c.x + std::sin (ta) * r, c.y - std::cos (ta) * r, 1.0f);
        }
        const auto arc = [&] (float from, float to, juce::Colour colour)
        {
            juce::Path path;
            path.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, from, to, true);
            g.setColour (colour);
            g.strokePath (path, juce::PathStrokeType (1.3f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        };
        arc (start, end, juce::Colour (0xff242424));
        const float from = bipolar ? start + (end - start) * 0.5f : start;
        if (std::abs (a - from) > 0.01f)
            arc (juce::jmin (from, a), juce::jmax (from, a), emberAccent.withAlpha (0.85f));
        look::face (g, c, k, a, look::Skin::ember);
        return;
    }

    if (skin == Skin::linen)   // a light matte knob, a thin coloured arc from the middle (or the start), a dark line pointer
    {
        const float r = size * 0.5f - 2.0f, k = r - 6.5f;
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
        shadowEllipse (g, kr.expanded (3.0f), 6.0f, 0.5f, 0.0f, p.shade);
        g.setColour (juce::Colour (0xffe2dfda));
        g.fillEllipse (kr.expanded (3.0f));
        g.setColour (juce::Colour (0xffc4bfb5));
        g.drawEllipse (kr.expanded (3.0f), 1.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, c.x - k * 0.3f, c.y - k * 0.45f, juce::Colour (0xffdedbd6), c.x + k, c.y + k, true));
        g.fillEllipse (kr);
        g.setColour (juce::Colours::black.withAlpha (0.08f));
        g.drawEllipse (kr, 1.0f);
        juce::Path pt;
        pt.addRoundedRectangle (-1.2f, -k + 4.0f, 2.4f, k * 0.5f, 1.2f);
        g.setColour (juce::Colour (0xff3b3a38));
        g.fillPath (pt, juce::AffineTransform::rotation (a).translated (c.x, c.y));
        return;
    }

    if (skin == Skin::lumen)   // a glossy black bezel with a big pastel cap and a notch pointer: blue for big knobs, green for small
    {
        const float r = size * 0.5f - 1.5f, cap = r * 0.6f;
        const bool blue = size > 60.0f;
        const float a = start + (end - start) * pos;
        g.setColour (juce::Colour (0xffb9bbc1));
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, r, r, 0.0f, start, end, true);
        g.strokePath (arc, juce::PathStrokeType (1.0f));
        for (float e : { start, end })
        {
            g.setColour (juce::Colour (0xff7d7f86));
            g.fillEllipse (c.x + std::sin (e) * r - 1.6f, c.y - std::cos (e) * r - 1.6f, 3.2f, 3.2f);
        }
        const float ring = r - 2.0f;
        const juce::Rectangle<float> bez (c.x - ring, c.y - ring, ring * 2.0f, ring * 2.0f);
        shadowEllipse (g, bez, 6.0f, 0.5f, 4.0f, p.shade);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff55575d), c.x - ring * 0.2f, c.y - ring * 0.5f, juce::Colour (0xff08080a), c.x + ring, c.y + ring, true));
        g.fillEllipse (bez);
        g.setColour (juce::Colours::white.withAlpha (0.14f));
        g.drawEllipse (bez.reduced (0.5f), 1.0f);
        const auto top = blue ? juce::Colour (0xffa9e0ff) : juce::Colour (0xffb4f0cf), bottom = blue ? juce::Colour (0xff4eb2f2) : juce::Colour (0xff4fcf8c);
        g.setGradientFill (juce::ColourGradient (top, c.x - cap * 0.3f, c.y - cap * 0.4f, bottom, c.x + cap, c.y + cap, true));
        g.fillEllipse (c.x - cap, c.y - cap, cap * 2.0f, cap * 2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.3f));
        g.drawEllipse (c.x - cap, c.y - cap, cap * 2.0f, cap * 2.0f, 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawEllipse (c.x - cap + 2.0f, c.y - cap + 2.0f, cap * 2.0f - 4.0f, cap * 2.0f - 4.0f, 1.0f);
        juce::Path notch;
        const float w3 = 3.4f + size * 0.02f;
        notch.addTriangle (-w3, -cap + 1.0f, 0.0f, -ring + 1.0f, w3, -cap + 1.0f);
        g.setColour (blue ? juce::Colour (0xff5ec0f7) : juce::Colour (0xff58d395));
        g.fillPath (notch, juce::AffineTransform::rotation (a).translated (c.x, c.y));
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.strokePath (notch, juce::PathStrokeType (0.7f), juce::AffineTransform::rotation (a).translated (c.x, c.y));
        return;
    }

    if (skin == Skin::vatra)   // a matte black knob with an accent pointer and arc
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
            g.setColour (look::vatraAccent);
            g.strokePath (arc, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        const juce::Rectangle<float> kr (c.x - k, c.y - k, k * 2.0f, k * 2.0f);
        shadowEllipse (g, kr, 5.0f, 0.5f, 3.0f, p.shade);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff5e5e5d), c.x - k * 0.3f, c.y - k * 0.44f, juce::Colour (0xff2e2e2d), c.x + k, c.y + k, true));
        g.fillEllipse (kr);
        g.setColour (juce::Colour (0xff222221));
        g.drawEllipse (kr.reduced (0.5f), 1.0f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawEllipse (kr.reduced (3.0f), 1.0f);
        juce::Path pt;
        pt.addRoundedRectangle (-1.3f, -k + 3.0f, 2.6f, k * 0.42f, 1.3f);
        g.setColour (look::vatraAccent);
        g.fillPath (pt, juce::AffineTransform::rotation (a).translated (c.x, c.y));
        return;
    }

    if (skin == Skin::classic)
    {
    // Classic (the old Light and Dark): a dotted scale with numbers around it, an accent arc and a round light knob
    const float radius = size * 0.5f - 2.0f;
    const auto at = [&] (float angle, float r) { return juce::Point<float> (c.x + std::sin (angle) * r, c.y - std::cos (angle) * r); };
    for (int i = 0; i <= 40; ++i)
    {
        const float ta = start + (end - start) * (float) i / 40.0f;
        const bool major = i % 4 == 0;
        const float dot = major ? 1.5f : 1.0f;
        const auto tp = at (ta, radius - 0.5f);
        g.setColour (p.inkDim.withAlpha (major ? 0.55f : 0.28f));
        g.fillEllipse (tp.x - dot, tp.y - dot, dot * 2.0f, dot * 2.0f);
        if (major && scaleText)
        {
            const auto text = scaleText (i / 4);
            if (text.isNotEmpty())
            {
                g.setColour (p.inkDim.withAlpha (0.85f));
                g.setFont (juce::Font (juce::FontOptions (10.0f)));
                g.drawText (text, juce::Rectangle<float> (28.0f, 11.0f).withCentre (at (ta, radius + 10.0f)), juce::Justification::centred, false);
            }
        }
    }

    const float arcR = radius - 6.0f;
    const auto arc = [&] (float from, float to, float thickness, juce::Colour colour)
    {
        juce::Path path;
        path.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, from, to, true);
        g.setColour (colour);
        g.strokePath (path, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    const float a = start + (end - start) * pos;
    arc (start, end, 2.5f, p.inkDim.withAlpha (0.12f));
    const float from = bipolar ? start + (end - start) * 0.5f : start;
    if (std::abs (a - from) > 0.001f)
    {
        arc (juce::jmin (from, a), juce::jmax (from, a), 7.0f, accent.withAlpha (0.2f));
        arc (juce::jmin (from, a), juce::jmax (from, a), 2.5f, accent);
    }

    // The knob: light in the Light look, dark grey (the same surfaces turned over) in the Dark look
    const auto K = [&] (juce::uint32 light, juce::uint32 dark) { return juce::Colour (p.dark ? dark : light); };
    const float r = arcR - 5.0f;
    for (int i = 5; i >= 1; --i)
    {
        const float rr = r + (float) i * r * 0.04f;
        g.setColour (K (0xff1b2438, 0xff000000).withAlpha (0.05f));
        g.fillEllipse (c.x - rr, c.y + r * 0.1f - rr, rr * 2.0f, rr * 2.0f);
    }
    g.setGradientFill (juce::ColourGradient (K (0xffffffff, 0xff454545), c.x - r * 0.3f, c.y - r * 0.4f, K (0xffd5dce8, 0xff1a1d21), c.x - r * 0.3f + r * 1.7f, c.y - r * 0.4f, true));
    g.fillEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f);
    g.setColour (K (0xffffffff, 0xff454545).withAlpha (0.95f));
    g.drawEllipse (c.x - r + 0.5f, c.y - r + 0.5f, r * 2.0f - 1.0f, r * 2.0f - 1.0f, 1.0f);
    const bool big = r >= 20.0f;
    if (big)
    {
        const float in = r * 0.74f;
        g.setGradientFill (juce::ColourGradient (K (0xffdce2ed, 0xff191b1f), c.x, c.y - in, K (0xfff8fafd, 0xff3f4041), c.x, c.y + in, false));
        g.fillEllipse (c.x - in, c.y - in, in * 2.0f, in * 2.0f);
        g.setColour (K (0xff9aa4b8, 0xff757980).withAlpha (0.35f));
        g.drawEllipse (c.x - in, c.y - in, in * 2.0f, in * 2.0f, 1.0f);
    }
    g.setColour (K (0xff2a3347, 0xffcdd0d7));
    g.drawLine (juce::Line<float> (at (a, r * (big ? 0.3f : 0.4f)), at (a, r * (big ? 0.62f : 0.78f))), juce::jmax (2.2f, r * 0.09f));
    return;
    }

    // The soft look (Light and Dark): grey only. A ring of ticks with 0, 5, 10 outside, a grey bezel, a dark ring, a light cap
    // and a light wedge from the cap to the bezel's edge
    {
        const float u = size / 60.0f, a = start + (end - start) * pos;
        const auto at = [&] (float angle, float r) { return juce::Point<float> (c.x + std::sin (angle) * r, c.y - std::cos (angle) * r); };
        for (int i = 0; i <= 10; ++i)
        {
            const float ta = start + (end - start) * (float) i / 10.0f;
            const bool major = i % 5 == 0;
            g.setColour (p.inkDim);
            g.drawLine (juce::Line<float> (at (ta, 25.5f * u), at (ta, (major ? 29.5f : 28.0f) * u)), juce::jmax (0.8f, (major ? 1.2f : 0.8f) * u));
            if (major && scaleText && size >= 44.0f)
            {
                g.setColour (p.inkDim);
                g.setFont (juce::Font (juce::FontOptions (juce::jmax (8.0f, 7.5f * u), juce::Font::bold)));
                g.drawText (scaleText (i), juce::Rectangle<float> (30.0f, 11.0f).withCentre (at (ta, 35.0f * u)), juce::Justification::centred, false);
            }
        }
        const float bz = 20.5f * u;
        const juce::Rectangle<float> bez (c.x - bz, c.y - bz, bz * 2.0f, bz * 2.0f);
        {   // a wide soft shadow below: one radial fade, no steps
            const float R = bz + 16.0f * u, cy = c.y + 7.0f * u;
            juce::ColourGradient fade (p.shade.withAlpha (p.dark ? 0.7f : 0.3f), c.x, cy, p.shade.withAlpha (0.0f), c.x + R, cy, true);
            fade.addColour ((double) (bz - 3.0f * u) / (double) R, p.shade.withAlpha (p.dark ? 0.6f : 0.26f));
            fade.addColour ((double) (bz + 5.0f * u) / (double) R, p.shade.withAlpha (p.dark ? 0.22f : 0.09f));
            g.setGradientFill (fade);
            g.fillEllipse (c.x - R, cy - R, R * 2.0f, R * 2.0f);
        }
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff8b929c), 0.0f, bez.getY(), juce::Colour (0xff646b75), 0.0f, bez.getBottom(), false));
        g.fillEllipse (bez);
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.drawEllipse (bez.reduced (0.4f), 0.8f);
        const float ring = 17.2f * u, cap = 13.5f * u;
        g.setColour (juce::Colour (0xff4a5058));
        g.fillEllipse (c.x - ring, c.y - ring, ring * 2.0f, ring * 2.0f);
        const auto capFill = juce::ColourGradient (juce::Colour (0xffffffff), 0.0f, c.y - cap, juce::Colour (0xffd5d9df), 0.0f, c.y + cap, false);
        juce::Path wedge;
        wedge.startNewSubPath (-7.0f * u, 0.0f);
        wedge.lineTo (-3.0f * u, -19.6f * u);
        wedge.lineTo (3.0f * u, -19.6f * u);
        wedge.lineTo (7.0f * u, 0.0f);
        wedge.closeSubPath();
        const auto rot = juce::AffineTransform::rotation (a).translated (c.x, c.y);
        g.setGradientFill (capFill);
        g.fillPath (wedge.createPathWithRoundedCorners (1.6f * u), rot);
        g.setGradientFill (capFill);
        g.fillEllipse (c.x - cap, c.y - cap, cap * 2.0f, cap * 2.0f);
    }
    }

    // A switch: a rounded track, a round light thumb (light in the dark looks too); `on` colours the track
    inline void toggle (juce::Graphics& g, const Palette& p, juce::Rectangle<float> track, bool on, juce::Colour accent, float opacity = 1.0f, bool highlighted = false)
    {
        const auto radius = track.getHeight() * 0.5f;
        if (p.lift > 1.0f)   // the soft look is grey only
            accent = p.dark ? juce::Colour (0xffb3b9c2) : juce::Colour (0xff5b626c);
        if (on)
        {
            g.setGradientFill (juce::ColourGradient (accent.brighter (0.1f).withMultipliedAlpha (opacity), track.getX(), track.getY(),
                                                     accent.darker (0.1f).withMultipliedAlpha (opacity), track.getX(), track.getBottom(), false));
            g.fillRoundedRectangle (track, radius);
            g.setColour (accent.withAlpha (0.35f * opacity));
            g.drawRoundedRectangle (track.expanded (1.0f), radius + 1.0f, 1.5f);
        }
        else
        {
            g.setColour (p.insetFill.withMultipliedAlpha (opacity));
            g.fillRoundedRectangle (track, radius);
            g.setColour ((highlighted ? p.inkDim : p.insetEdge).withMultipliedAlpha (opacity));
            g.drawRoundedRectangle (track.reduced (0.5f), radius, 1.0f);
        }
        const auto d = track.getHeight() - 4.0f;
        const auto x = on ? track.getRight() - d - 2.0f : track.getX() + 2.0f;
        g.setColour (juce::Colours::black.withAlpha (0.22f * opacity));
        g.fillEllipse (x - 1.0f, track.getY() + 2.0f + 0.5f, d + 2.0f, d + 2.0f);
        g.setColour (juce::Colour (0xfff6f8fc).withMultipliedAlpha (opacity));
        g.fillEllipse (x, track.getY() + 2.0f, d, d);
    }

    // The face of a combo box
    inline void comboFace (juce::Graphics& g, const Palette& p, Skin skin, juce::Rectangle<float> r)
    {
        const auto radius = 6.0f;
        if (skin == Skin::vatra)
            fillGradient (g, r, radius, juce::Colour (0xff5c5c5b), juce::Colour (0xff3a3a39));
        else if (skin == Skin::ember)
            fillGradient (g, r, radius, juce::Colour (0xff2a2a2a), juce::Colour (0xff202020));
        else if (skin == Skin::porcelain)
            fillGradient (g, r, r.getHeight() * 0.5f, p.cardTop.brighter (0.3f), p.cardBottom);
        else
            fillGradient (g, r, radius, p.cardTop, p.cardBottom);
    }

    // One channel of a level meter as rows of small LEDs (Vatra, Lumen, Ember, Porcelain): accent when lit, hot near the top,
    // the held peak as one lit row; r is the channel's rectangle, level and held 0..1
    inline void ledRow (juce::Graphics& g, Skin skin, juce::Rectangle<float> r, float level, float held, bool clipped, bool vertical)
    {
        const auto C = [] (juce::uint32 v) { return juce::Colour (v); };
        constexpr float gap = 2.0f;
        const auto length = vertical ? r.getHeight() : r.getWidth();
        const int n = juce::jmax (1, (int) (length / 6.0f));
        const float pitch = (length + gap) / (float) n;
        for (int i = 0; i < n; ++i)
        {
            const float u = (float) (i + 1) / (float) n;
            const bool on = u <= level + 0.5f / (float) n || (held > 0.02f && u > held - 0.5f / (float) n && u <= held + 0.5f / (float) n);
            const auto seg = vertical ? juce::Rectangle<float> (r.getX(), r.getBottom() - pitch * (float) (i + 1) + gap, r.getWidth(), pitch - gap)
                                      : juce::Rectangle<float> (r.getX() + pitch * (float) i, r.getY(), pitch - gap, r.getHeight());
            g.setColour (! on ? (skin == Skin::lumen ? C (0xffc9cacf) : skin == Skin::ember ? C (0xff262626) : skin == Skin::porcelain ? C (0xffd8dade) : C (0xff5a5a58))
                         : clipped && i == n - 1 ? C (0xffe5484d)
                         : skin == Skin::lumen ? (u > 0.8f ? C (0xffffb020) : C (0xff3fb56f))
                         : skin == Skin::ember ? (u > 0.85f ? C (0xff9a3a2c) : C (0xff6e3a22))
                         : skin == Skin::porcelain ? (u > 0.85f ? C (0xffc4513f) : C (0xff55575c))
                         : u > 0.85f ? C (0xffb8432b) : vatraAccent);
            g.fillRoundedRectangle (seg, 1.0f);
        }
    }

    // Ember and Porcelain set every caption in capitals
    inline bool capsSkin (Skin s) { return s == Skin::ember || s == Skin::porcelain; }

    // Capitals, Cyrillic too (JUCE leaves it to the C locale, which does not know it)
    inline juce::String caps (const juce::String& text)
    {
        juce::String out;
        for (auto c : text.toUpperCase())
            out << (juce::juce_wchar) (c >= 0x430 && c <= 0x44f ? c - 0x20 : c >= 0x450 && c <= 0x45f ? c - 0x50 : c);
        return out;
    }

    // A caption as the current skin wants it
    inline std::string captionText (const std::string& s)
    {
        return capsSkin (skin()) ? caps (juce::String::fromUTF8 (s.c_str())).toStdString() : s;
    }

    // The header of every plugin window: the Redwing mark, the name spaced out, the code on the right
    inline void header (juce::Graphics& g, const Palette& p, juce::Rectangle<float> row, const juce::Image& mark, const juce::String& name, const juce::String& code)
    {
        const float side = juce::jmin (row.getHeight(), 36.0f);
        const auto markBox = juce::Rectangle<float> (row.getX(), row.getCentreY() - side * 0.5f, side, side);
        if (mark.isValid())
            g.drawImage (mark, markBox, juce::RectanglePlacement::stretchToFit);

        auto spaced = [&] (const juce::String& text, juce::Rectangle<float> r, const juce::Font& f, juce::Colour colour, float spacing, bool right)
        {
            float width = -spacing;
            for (auto c : text)
                width += juce::GlyphArrangement::getStringWidth (f, juce::String::charToString (c)) + spacing;
            float x = right ? r.getRight() - width : r.getX();
            const float baseline = r.getCentreY() + (f.getAscent() - f.getDescent()) * 0.5f;
            g.setColour (colour);
            for (auto c : text)
            {
                juce::GlyphArrangement ga;
                const auto one = juce::String::charToString (c);
                ga.addLineOfText (f, one, x, baseline);
                ga.draw (g);
                x += juce::GlyphArrangement::getStringWidth (f, one) + spacing;
            }
        };
        spaced (name, row.withTrimmedLeft (side + 10.0f), juce::Font (juce::FontOptions (18.0f, juce::Font::bold)), p.ink, 2.5f, false);
        spaced (code, row, juce::Font (juce::FontOptions (11.0f, juce::Font::plain)), p.inkDim, 2.0f, true);
    }
}
