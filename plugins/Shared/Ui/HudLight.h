#pragma once

#include "HudBase.h"
#include "DarkMode.h"

// The soft light look (Drums, Synth): a light body, raised cards, light recessed displays.
// Before including it: Hud::accent and the plugin's Embedded namespace (for the Redwing mark).
namespace Hud
{
    const Color frameTop   = rgb (0xffe4e9f2), frameBottom = rgb (0xffcdd5e3);

    const Color cardTop    = rgb (0xfffcfdff), cardBottom  = rgb (0xffe7ebf3);

    const Color screenTop  = rgb (0xffdfe5ef), screenBottom = rgb (0xfff2f5fa);

    const Color groove     = rgb (0xffbcc4d3), edge = rgb (0xffc2cadb), shade = rgb (0xff1b2438);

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
    inline void raised (Canvas& g, const Rect& r, float, float opacity = 1.0f)
    {
        shadow (g, r, 0.0f, 7.0f, 0.18f * opacity, 3.0f);
        g.FillRect (mulAlpha (white, 0.9f * opacity), r.GetTranslated (-1.5f, -1.5f));
        fillGradient (g, r, 0.0f, mulAlpha (cardTop, opacity), mulAlpha (cardBottom, opacity));
        g.DrawRect (mulAlpha (white, 0.9f * opacity), r.GetPadded (-0.5f), nullptr, 1.0f);
    }

    // A light recess: the displays draw into it
    inline void inset (Canvas& g, const Rect& r, float, bool lit = false, float opacity = 1.0f)
    {
        g.FillRect (mulAlpha (edge, opacity), r);
        fillGradient (g, r.GetPadded (-1.0f), 0.0f, mulAlpha (screenTop, opacity), mulAlpha (screenBottom, opacity));
        if (lit)
            g.DrawRect (mulAlpha (accent, opacity), r.GetPadded (-0.5f), nullptr, 1.0f);
    }

    // The face of a knob (radius r) turned to `angle` (clockwise from 12 o'clock): a raised disc with a dished top
    // and a dark mark
    inline void dial (Canvas& g, float cxp, float cyp, float r, float angle)
    {
        if (const auto sk = look::skin(); sk != look::Skin::soft)
        {
            look::face (g.graphics(), { cxp, cyp }, r, angle, sk);
            return;
        }
        for (int i = 3; i >= 1; --i)
            g.FillCircle (alpha (shade, 0.05f), cxp, cyp + r * 0.1f, r + (float) i * r * 0.04f);
        g.PathCircle (cxp, cyp, r);
        g.PathFill (Paint::CreateRadialGradient (cxp - r * 0.3f, cyp - r * 0.4f, r * 1.7f, { { white, 0.0f }, { rgb (0xffd5dce8), 1.0f } }));
        g.DrawCircle (alpha (white, 0.95f), cxp, cyp, r - 0.5f, nullptr, 1.0f);
        const auto big = r >= 18.0f;
        if (big)
        {
            g.PathCircle (cxp, cyp, r * 0.74f);
            g.PathFill (Paint::CreateLinearGradient (cxp, cyp - r * 0.74f, cxp, cyp + r * 0.74f, { { rgb (0xffdce2ed), 0.0f }, { rgb (0xfff8fafd), 1.0f } }));
            g.DrawCircle (alpha (rgb (0xff9aa4b8), 0.35f), cxp, cyp, r * 0.74f, nullptr, 1.0f);
        }
        const auto dx = std::sin (angle), dy = -std::cos (angle);
        StrokeOptions round;
        round.mCapOption = Cap::Round;
        g.PathClear();
        g.PathMoveTo (cxp + dx * r * (big ? 0.3f : 0.4f), cyp + dy * r * (big ? 0.3f : 0.4f));
        g.PathLineTo (cxp + dx * r * (big ? 0.62f : 0.78f), cyp + dy * r * (big ? 0.62f : 0.78f));
        g.PathStroke (Paint (text), std::max (2.2f, r * 0.09f), round);
    }

    // The window: a light body, no grid
    inline void drawBackground (Canvas& g, const Rect& b)
    {
        g.PathRect (b);
        g.PathFill (Paint::CreateLinearGradient (b.MW(), b.T, b.MW(), b.B, { { frameTop, 0.0f }, { frameBottom, 1.0f } }));
    }

    // The name; a line under it fading out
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

    inline void drawHeader (Canvas& g, const Rect& area, const char* title)
    {
        drawText (g, font (area.H() * 0.62f, true, text, Align::Near), title, area);

        const auto y = area.B + 3.0f;
        g.PathRect (Rect (area.L, y, area.R, y + 1.0f));
        g.PathFill (Paint::CreateLinearGradient (area.L, y, area.R, y, { { accent, 0.0f }, { alpha (accent, 0.0f), 1.0f } }));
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
