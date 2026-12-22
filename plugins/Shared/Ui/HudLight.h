#pragma once

#include "HudBase.h"
#include "DarkMode.h"

// The soft light look (Drums, Synth): a light body, raised cards, light recessed displays.
// Before including it: Hud::accent and the plugin's Embedded namespace (for the Redwing mark).
namespace Hud
{
    // The colours come from the one palette (look::palette); the dark look maps them in DarkMode
    inline const auto lightPal = look::palette (look::Skin::soft, false);
    const Color frameTop   = rgb (lightPal.frameTop.getARGB()), frameBottom = rgb (lightPal.frameBottom.getARGB());

    const Color cardTop    = rgb (lightPal.cardTop.getARGB()), cardBottom  = rgb (lightPal.cardBottom.getARGB());

    const Color screenTop  = rgb (lightPal.screenTop.getARGB()), screenBottom = rgb (lightPal.screenBottom.getARGB());

    const Color groove     = rgb (lightPal.groove.getARGB()), edge = rgb (lightPal.screenEdge.getARGB()), shade = rgb (0xff1b2438);

    inline void fillGradient (Canvas& g, const Rect& r, float, const Color& top, const Color& bottom)
    {
        g.PathRect (r);
        g.PathFill (Paint::CreateLinearGradient (r.MW(), r.T, r.MW(), r.B, { { top, 0.0f }, { bottom, 1.0f } }));
    }

    // A soft shadow: stacked translucent rounded rectangles, each a bit larger than the last. Only for what is drawn
    // by a control that covers the shadow's reach (a control draws inside its own rectangle).
    inline void shadow (Canvas& g, const Rect& r, float, float size, float strength, float dy)
    {
        constexpr int layers = 7;
        for (int i = layers; i >= 1; --i)
        {
            const auto pad = size * (float) i / (float) layers;
            g.FillRect (alpha (shade, strength / (float) layers), r.GetPadded (pad).GetTranslated (0.0f, dy));
        }
    }

    // A card standing on the body
    inline void raised (Canvas& g, const Rect& r, float radius, float opacity = 1.0f)
    {
        look::raised (g.graphics(), look::palette (look::skin(), DarkMode::active()), r.juce(), radius, opacity);
    }

    // A light recess: the displays draw into it
    inline void inset (Canvas& g, const Rect& r, float radius, bool lit = false, float opacity = 1.0f)
    {
        look::inset (g.graphics(), look::palette (look::skin(), DarkMode::active()), r.juce(), radius);
        if (lit)
            g.DrawRect (mulAlpha (accent, opacity), r.GetPadded (-0.5f), nullptr, 1.0f);
    }

    // The window: a light body, no grid
    inline void drawBackground (Canvas& g, const Rect& b)
    {
        g.PathRect (b);
        g.PathFill (Paint::CreateLinearGradient (b.MW(), b.T, b.MW(), b.B, { { frameTop, 0.0f }, { frameBottom, 1.0f } }));
    }

    // The Redwing mark for the current look (a ring on the light one, a plate on the dark one)
    inline const Bitmap& mark()
    {
        static const auto load = [] (const char* name)
        {
            const auto* f = Embedded::find (Embedded::ui, name);
            return f != nullptr ? Bitmap::load (f->data, f->size) : Bitmap();
        };
        static const Bitmap light = load ("mark-light.png"), plate = load ("mark-dark.png");
        return DarkMode::active() ? plate : light;
    }

    // The top band of a window, the same as in every other plugin: 36 high, the mark and the name
    constexpr float headerBand = 36.0f;
    inline void paintHeaderBand (juce::Graphics& g, float width, const char* title)
    {
        const auto p = look::palette (look::skin(), DarkMode::active());
        g.setGradientFill (juce::ColourGradient (p.frameTop, 0.0f, 0.0f, p.frameBottom, 0.0f, headerBand, false));
        g.fillRect (0.0f, 0.0f, width, headerBand);
        look::header (g, p, { 22.0f, 0.0f, width - 44.0f, headerBand }, mark().image, title, {});
    }

    // A window of a base size with the band on top (Synth, Drums): its height, the contents scaled to the width and moved below the band
    inline int windowHeight (int baseHeight) { return baseHeight + (int) headerBand; }
    inline void scaleContent (juce::Component& content, int width, int baseWidth)
    {
        const auto s = (float) width / (float) baseWidth;
        content.setTransform (juce::AffineTransform::scale (s).translated (0.0f, headerBand * s));
    }
    inline void paintScaledBand (juce::Graphics& g, int width, int baseWidth, const char* title)
    {
        g.addTransform (juce::AffineTransform::scale ((float) width / (float) baseWidth));
        paintHeaderBand (g, (float) baseWidth, title);
    }

    // Section card: raised, with a small caption at the top
    inline void drawFrame (Canvas& g, const Rect& r, const Color&, const std::string& label = {})
    {
        raised (g, r, 16.0f);
        if (! label.empty())
        {
            const Rect caption (r.L + 16.0f, r.T + 5.0f, r.R - 16.0f, r.T + 19.0f);
            drawText (g, font (12.0f, true, dim, Align::Near), look::captionText (label).c_str(), caption);
        }
    }
}
