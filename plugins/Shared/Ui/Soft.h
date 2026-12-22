#pragma once

#include "Hud.h"

// The soft look of a main window: a dark frame, a light body, raised cards with soft shadows, round knobs with
// dotted scales, dark "screens". The plugin windows keep the Hud look.
namespace Soft
{
    using Hud::alpha;
    using Hud::mulAlpha;
    using Hud::rgb;

    // The colours come from the one palette (look::palette); the dark look maps them in DarkMode
    inline const auto lp = look::palette (look::Skin::soft, false);
    const Color frameTop   = rgb (lp.frameTop.getARGB()), frameBottom = rgb (lp.frameBottom.getARGB()), frameEdge = rgb (0xffffffff);
    const Color bodyTop    = rgb (lp.bodyTop.getARGB()), bodyBottom = rgb (lp.bodyBottom.getARGB());
    const Color cardTop    = rgb (lp.cardTop.getARGB()), cardBottom = rgb (lp.cardBottom.getARGB());
    const Color ink        = rgb (lp.ink.getARGB()), inkDim = rgb (lp.inkDim.getARGB()), groove = rgb (lp.groove.getARGB());
    const Color screenTop  = rgb (lp.screenTop.getARGB()), screenBottom = rgb (lp.screenBottom.getARGB());
    const Color shade      = rgb (0xff1b2438);

    // One accent per module, always the same for a name
    inline Color accentFor (const std::string& name)
    {
        static const Color palette[] { rgb (0xffff7a2e), rgb (0xffffb020), rgb (0xff5fcf6a), rgb (0xff3d9bff), rgb (0xffa35cff), rgb (0xff19c6b7), rgb (0xffff5c8a) };
        unsigned h = 5381;
        for (auto c : name)
            h = h * 33 + (unsigned char) std::tolower ((unsigned char) c);
        return palette[h % (sizeof (palette) / sizeof (palette[0]))];
    }

    // A soft shadow: stacked translucent rounded rectangles, each a bit larger than the last
    inline void shadow (Canvas& g, const Rect& r, float radius, float size, float strength, float dy)
    {
        constexpr int layers = 7;
        for (int i = layers; i >= 1; --i)
        {
            const auto pad = size * (float) i / (float) layers;
            g.FillRect (alpha (shade, strength / (float) layers), r.GetPadded (pad).GetTranslated (0.0f, dy));
        }
    }

    inline void fillGradient (Canvas& g, const Rect& r, float radius, const Color& top, const Color& bottom)
    {
        g.PathRect (r);
        g.PathFill (Paint::CreateLinearGradient (r.MW(), r.T, r.MW(), r.B, { { top, 0.0f }, { bottom, 1.0f } }));
    }

    // A card standing on the body
    inline void raised (Canvas& g, const Rect& r, float radius, float opacity = 1.0f)
    {
        look::raised (g.graphics(), look::palette (look::skin(), DarkMode::active()), r.juce(), radius, opacity);
    }

    // A recess in the body
    inline void inset (Canvas& g, const Rect& r, float radius, bool lit = false, const Color& accent = rgb (0xffff7a2e))
    {
        look::inset (g.graphics(), look::palette (look::skin(), DarkMode::active()), r.juce(), radius);
        if (lit)
            g.DrawRect (alpha (accent, 0.9f), r.GetPadded (-0.5f), nullptr, 1.0f);
    }

    // A light recessed display: the name of a module sits on it, the accent glows at its foot
    inline void screen (Canvas& g, const Rect& r, float radius, const Color& accent, float opacity = 1.0f)
    {
        look::screen (g.graphics(), look::palette (look::skin(), DarkMode::active()), r.juce(), radius, accent.juce());
    }

    // The power symbol: an arc open at the top and a bar
    inline void power (Canvas& g, float cxp, float cyp, float r, const Color& colour, float thickness)
    {
        StrokeOptions round;
        round.mCapOption = Cap::Round;
        g.PathClear();
        g.PathArc (cxp, cyp, r, Hud::rad2deg (0.65f), Hud::rad2deg (cx::twoPi - 0.65f));
        g.PathMoveTo (cxp, cyp - r * 1.25f);
        g.PathLineTo (cxp, cyp - r * 0.2f);
        g.PathStroke (Paint (colour), thickness, round);
    }

    // A round button on a card (power): lit = the accent glows
    inline void roundButton (Canvas& g, float cxp, float cyp, float r, bool lit, const Color& accent, float opacity = 1.0f)
    {
        for (int i = 4; i >= 1; --i)
            g.FillCircle (alpha (shade, 0.06f * opacity), cxp, cyp + r * 0.18f, r + (float) i * 0.9f);
        g.PathCircle (cxp, cyp, r);
        g.PathFill (Paint::CreateLinearGradient (cxp, cyp - r, cxp, cyp + r, { { mulAlpha (rgb (0xffffffff), opacity), 0.0f }, { mulAlpha (rgb (0xffdfe5ee), opacity), 1.0f } }));
        g.DrawCircle (mulAlpha (rgb (0xffffffff), 0.9f * opacity), cxp, cyp, r - 0.5f, nullptr, 1.0f);
        const auto state = rgb (lit ? 0xff5fcf6a : 0xffe5484d);   // every power button: on green, off red, whatever the accent
        power (g, cxp, cyp, r * 0.42f, alpha (state, 0.3f * opacity), r * 0.28f);
        power (g, cxp, cyp, r * 0.42f, mulAlpha (state, opacity), std::max (2.0f, r * 0.12f));
    }

    // A rounded button on the body; active = the accent
    inline void pill (Canvas& g, const Rect& r, int look, bool hover, bool down, bool active, const Color& accent = rgb (0xffff7a2e), float opacity = 1.0f)
    {
        if (const auto sk = look::skin(); sk != look::Skin::soft && sk != look::Skin::classic)   // the device skins: the library's button
        {
            const auto p = look::palette (sk, DarkMode::active());
            look::pill (g.graphics(), p, sk, r.juce().reduced (1.0f), p.cardTop, accent.juce(), active, hover, down);
            return;
        }
        const auto radius = std::min (9.0f, r.H() * 0.32f);
        const auto b = r.GetPadded (-0.5f);
        const auto face = down ? b.GetTranslated (0.0f, 1.0f) : b;
        if (active)
        {
            shadow (g, face, radius, 5.0f, 0.2f * opacity, 2.0f);
            fillGradient (g, face, radius, mulAlpha (Hud::brighter (accent, 0.12f), opacity), mulAlpha (Hud::darker (accent, 0.08f), opacity));
            return;
        }
        shadow (g, face, radius, down ? 2.0f : 4.0f, (down ? 0.12f : 0.2f) * opacity, down ? 0.5f : 1.5f);
        fillGradient (g, face, radius, mulAlpha (rgb (hover ? 0xffffffff : 0xfffbfcfe), opacity), mulAlpha (rgb (down ? 0xffdde3ed : 0xffe9edf4), opacity));
        g.DrawRect (mulAlpha (rgb (0xffffffff), 0.9f * opacity), face, nullptr, 1.0f);
    }

    // A switch: a rounded track and a round thumb. The thumb is light in the dark theme too
    inline void toggle (Canvas& g, const Rect& area, bool on, const Color& accent)
    {
        look::toggle (g.graphics(), look::palette (look::skin(), DarkMode::active()),
                      juce::Rectangle<float> (area.MW() - 18.0f, area.MH() - 9.0f, 36.0f, 18.0f), on, accent.juce());
    }

}
