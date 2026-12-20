#pragma once

#include "Hud.h"

// The soft look of a main window: a dark frame, a light body, raised cards with soft shadows, round knobs with
// dotted scales, dark "screens". The plugin windows keep the Hud look.
namespace Soft
{
    using Hud::alpha;
    using Hud::mulAlpha;
    using Hud::rgb;

    const Color frameTop   = rgb (0xffe4e9f2), frameBottom = rgb (0xffcdd5e3), frameEdge = rgb (0xffffffff);
    const Color bodyTop    = rgb (0xfff2f5fa), bodyBottom = rgb (0xffdbe1ec);
    const Color cardTop    = rgb (0xfffcfdff), cardBottom = rgb (0xffe7ebf3);
    const Color ink        = rgb (0xff2a3140), inkDim = rgb (0xff687287), groove = rgb (0xffbcc4d3);
    const Color screenTop  = rgb (0xffdfe5ef), screenBottom = rgb (0xfff2f5fa);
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
        shadow (g, r, radius, 7.0f, 0.18f * opacity, 3.0f);
        g.FillRect (mulAlpha (rgb (0xffffffff), 0.9f * opacity), r.GetTranslated (-1.5f, -1.5f));
        fillGradient (g, r, radius, mulAlpha (cardTop, opacity), mulAlpha (cardBottom, opacity));
        g.DrawRect (mulAlpha (rgb (0xffffffff), 0.9f * opacity), r.GetPadded (-0.5f), nullptr, 1.0f);
    }

    // A recess in the body
    inline void inset (Canvas& g, const Rect& r, float radius, bool lit = false, const Color& accent = rgb (0xffff7a2e))
    {
        g.FillRect (rgb (0xffd2d9e6), r);
        g.DrawRect (lit ? alpha (accent, 0.9f) : rgb (0xffbcc4d4), r.GetPadded (-0.5f), nullptr, 1.0f);
        g.DrawLine (rgb (0xfff6f8fc), r.L + radius, r.B + 0.5f, r.R - radius, r.B + 0.5f, nullptr, 1.0f);
    }

    // A light recessed display: the name of a module sits on it, the accent glows at its foot
    inline void screen (Canvas& g, const Rect& r, float radius, const Color& accent, float opacity = 1.0f)
    {
        g.FillRect (mulAlpha (rgb (0xffc2cadb), opacity), r.GetPadded (1.0f));
        fillGradient (g, r, radius, mulAlpha (screenTop, opacity), mulAlpha (screenBottom, opacity));
        g.PathRect (r);
        g.PathFill (Paint::CreateRadialGradient (r.MW(), r.B, r.W() * 0.55f, { { alpha (accent, 0.2f * opacity), 0.0f }, { alpha (accent, 0.0f), 1.0f } }));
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
        const Rect track (area.MW() - 18.0f, area.MH() - 9.0f, area.MW() + 18.0f, area.MH() + 9.0f);
        if (on)
        {
            g.PathClear();
            g.PathRoundedRect (track, 9.0f);
            g.PathFill (Paint::CreateLinearGradient (track.MW(), track.T, track.MW(), track.B, { { Hud::brighter (accent, 0.1f), 0.0f }, { Hud::darker (accent, 0.1f), 1.0f } }));
            g.PathClear();
            g.PathRoundedRect (track.GetPadded (1.0f), 10.0f);
            g.PathStroke (Paint (alpha (accent, 0.35f)), 1.5f);
        }
        else
        {
            g.PathClear();
            g.PathRoundedRect (track, 9.0f);
            g.PathFill (Paint (rgb (0xffd2d9e6)));
            g.PathClear();
            g.PathRoundedRect (track.GetPadded (-0.5f), 9.0f);
            g.PathStroke (Paint (rgb (0xffbcc4d4)), 1.0f);
        }
        const auto x = on ? track.R - 9.0f : track.L + 9.0f;
        auto& j = g.graphics();   // not through the dark theme: the thumb stays light
        j.setColour (juce::Colours::black.withAlpha (0.22f));
        j.fillEllipse (x - 8.0f, area.MH() - 6.5f, 16.0f, 16.0f);
        j.setColour (juce::Colour (0xfff6f8fc));
        j.fillEllipse (x - 7.0f, area.MH() - 7.0f, 14.0f, 14.0f);
    }

    // The faces of the host's skins (Vatra, Lumen, Linen), in their own colours whatever the theme
    inline void skinDial (Canvas& g, float cxp, float cyp, float r, float angle, int skin)
    {
        const auto F = [] (juce::uint32 c) { return Color::Fixed (c); };
        const auto fa = [] (juce::uint32 c, float a) { return alpha (Color::Fixed (c), a); };
        const auto dx = std::sin (angle), dy = -std::cos (angle);
        StrokeOptions round;
        round.mCapOption = Cap::Round;
        const auto line = [&] (const Color& c, float from, float to, float width)
        {
            g.PathClear();
            g.PathMoveTo (cxp + dx * r * from, cyp + dy * r * from);
            g.PathLineTo (cxp + dx * r * to, cyp + dy * r * to);
            g.PathStroke (Paint (c), width, round);
        };
        for (int i = 3; i >= 1; --i)   // the shadow hugs the knob: a big offset made the face look lower than its scale
            g.FillCircle (fa (skin == 3 ? 0xff504632 : 0xff000000, 0.05f), cxp, cyp + r * 0.01f, r + (float) i * r * 0.03f);
        if (skin == 1)   // Vatra: a dark grey knob, an orange mark
        {
            g.PathCircle (cxp, cyp, r * 0.88f);
            g.PathFill (Paint::CreateRadialGradient (cxp - r * 0.25f, cyp - r * 0.4f, r * 1.5f, { { F (0xff5e5e5d), 0.0f }, { F (0xff2e2e2d), 1.0f } }));
            g.DrawCircle (F (0xff222221), cxp, cyp, r * 0.88f, nullptr, 1.0f);
            g.DrawCircle (fa (0xffffffff, 0.07f), cxp, cyp, r * 0.6f, nullptr, 1.0f);
            line (F (0xffc27040), 0.45f, 0.82f, std::max (2.2f, r * 0.12f));
        }
        else if (skin == 2)   // Lumen: a black bezel, a pastel cap, a notch
        {
            g.PathCircle (cxp, cyp, r);
            g.PathFill (Paint::CreateRadialGradient (cxp - r * 0.25f, cyp - r * 0.5f, r * 1.6f, { { F (0xff55575d), 0.0f }, { F (0xff08080a), 1.0f } }));
            g.DrawCircle (fa (0xffffffff, 0.14f), cxp, cyp, r - 0.5f, nullptr, 1.0f);
            g.PathCircle (cxp, cyp, r * 0.6f);
            g.PathFill (Paint::CreateRadialGradient (cxp - r * 0.2f, cyp - r * 0.25f, r * 0.9f, { { F (0xffb4f0cf), 0.0f }, { F (0xff4fcf8c), 1.0f } }));
            g.DrawCircle (fa (0xffffffff, 0.35f), cxp, cyp, r * 0.57f, nullptr, 1.0f);
            line (F (0xff58d395), 0.62f, 0.98f, std::max (2.6f, r * 0.2f));
        }
        else   // Linen: a light matte knob, a dark line
        {
            g.FillCircle (F (0xffe2dfda), cxp, cyp, r);
            g.DrawCircle (F (0xffc4bfb5), cxp, cyp, r - 0.5f, nullptr, 1.0f);
            g.PathCircle (cxp, cyp, r * 0.86f);
            g.PathFill (Paint::CreateRadialGradient (cxp - r * 0.3f, cyp - r * 0.4f, r * 1.7f, { { F (0xffffffff), 0.0f }, { F (0xffdedbd6), 1.0f } }));
            g.DrawCircle (fa (0xff000000, 0.08f), cxp, cyp, r * 0.86f, nullptr, 1.0f);
            line (F (0xff3b3a38), 0.3f, 0.7f, std::max (2.2f, r * 0.1f));
        }
    }

    // The face of a knob (radius r) turned to `angle` (clockwise from 12 o'clock): a raised disc with a dished top
    // and a dark mark
    inline void dial (Canvas& g, float cxp, float cyp, float r, float angle)
    {
        if (const auto skin = DarkMode::skin(); skin != 0)
        {
            skinDial (g, cxp, cyp, r, angle, skin);
            return;
        }
        for (int i = 5; i >= 1; --i)
            g.FillCircle (alpha (shade, 0.05f), cxp, cyp + r * 0.1f, r + (float) i * r * 0.04f);
        g.PathCircle (cxp, cyp, r);
        g.PathFill (Paint::CreateRadialGradient (cxp - r * 0.3f, cyp - r * 0.4f, r * 1.7f, { { rgb (0xffffffff), 0.0f }, { rgb (0xffd5dce8), 1.0f } }));
        g.DrawCircle (alpha (rgb (0xffffffff), 0.95f), cxp, cyp, r - 0.5f, nullptr, 1.0f);
        const auto big = r >= 20.0f;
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
        g.PathStroke (Paint (ink), std::max (2.2f, r * 0.09f), round);
    }
}
