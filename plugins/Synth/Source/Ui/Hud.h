#pragma once

#include "../../../Shared/Ui/HudBase.h"

// The look shared by our plugins: a futuristic HUD — dark blue background with
// a faint grid, flat cards, cyan and orchid (pink-violet) accents, chamfered corners, the Bahnschrift font, photo-real knobs.
#include "Lang.h"

namespace Hud
{
    const Color accent     = rgb (0xffd45cff);   // between pink and violet; the effects and Drums keep orange
    const Color accentText = rgb (0xff9a2fd0);   // the accent as text on the light body
}

#include "../../../Shared/Ui/HudLight.h"

namespace Hud
{
    inline void drawText (Canvas& g, const TextStyle& t, const char* str, const Rect& r)
    {
        g.DrawText (t, t.mFont == hudFontBold ? look::captionText (tr (str)).c_str() : tr (str), r);
    }

    // Five-pointed star (favourites)
    inline void drawStar (Canvas& g, float cxp, float cyp, float r, const Color& c)
    {
        g.PathClear();
        for (int i = 0; i < 10; ++i)
        {
            const auto a = (float) i * cx::pi / 5.0f;
            const auto rr = i % 2 == 0 ? r : r * 0.42f;
            const auto x = cxp + std::sin (a) * rr, y = cyp - std::cos (a) * rr;
            i == 0 ? g.PathMoveTo (x, y) : g.PathLineTo (x, y);
        }
        g.PathClose();
        g.PathFill (Paint (c));
    }

    // Button plate (flat, so its edge stays inside the control): lit = the accent tint
    inline void drawPlate (Canvas& g, const Rect& r, bool highlighted, bool down, bool lit = false, float opacity = 1.0f)
    {
        if (SkinUi::plate (g, r, highlighted, down, lit))
            return;
        if (lit)
        {
            fillGradient (g, r, 0.0f, mulAlpha (rgb (0xfff1d8fb), opacity), mulAlpha (rgb (0xffe6bdf8), opacity));
            g.DrawRect (mulAlpha (accent, opacity), r.GetPadded (-0.5f), nullptr, 1.0f);
            return;
        }
        g.FillRect (mulAlpha (edge, opacity), r);
        fillGradient (g, r.GetPadded (-1.0f), 0.0f, mulAlpha (rgb (highlighted ? 0xffffffff : 0xfffbfcfe), opacity), mulAlpha (rgb (down ? 0xffd5dbe6 : 0xffe9edf4), opacity));
    }

    inline bool isWave (const std::string& s) { return s == "saw" || s == "square" || s == "tri" || s == "sine"; }

    inline void drawWave (Canvas& g, const Rect& r, const std::string& kind, const Color& colour)
    {
        const auto l = r.L, t = r.T, w = r.W(), h = r.H(), mid = r.MH(), b = r.B, right = r.R;
        g.PathClear();
        if (kind == "saw")
        {
            g.PathMoveTo (l, b); g.PathLineTo (l + w * 0.5f, t); g.PathLineTo (l + w * 0.5f, b); g.PathLineTo (right, t);
        }
        else if (kind == "square")
        {
            g.PathMoveTo (l, b); g.PathLineTo (l, t); g.PathLineTo (l + w * 0.5f, t); g.PathLineTo (l + w * 0.5f, b);
            g.PathLineTo (right, b); g.PathLineTo (right, t);
        }
        else if (kind == "tri")
        {
            g.PathMoveTo (l, b); g.PathLineTo (l + w * 0.25f, t); g.PathLineTo (l + w * 0.75f, b); g.PathLineTo (right, t);
        }
        else
        {
            g.PathMoveTo (l, mid);
            for (int i = 1; i <= 32; ++i)
            {
                const auto x = (float) i / 32.0f;
                g.PathLineTo (l + w * x, mid - std::sin (x * cx::twoPi) * h * 0.5f);
            }
        }
        StrokeOptions o;
        o.mCapOption = Cap::Round;
        o.mJoinOption = Join::Round;
        g.PathStroke (Paint (colour), 1.8f, o);
    }
}

// JUCE-style rectangle arithmetic for the hand-made layout (base size 1240 x 880)
struct Box
{
    float x = 0, y = 0, w = 0, h = 0;

    Box() = default;
    Box (float x_, float y_, float w_, float h_) : x (x_), y (y_), w (w_), h (h_) {}

    Rect r() const { return Rect (x, y, x + w, y + h); }
    float right() const  { return x + w; }
    float bottom() const { return y + h; }
    float cx() const     { return x + w / 2; }
    float cy() const     { return y + h / 2; }

    Box removeFromTop (float n)    { n = std::min (n, h); Box b (x, y, w, n); y += n; h -= n; return b; }
    Box removeFromBottom (float n) { n = std::min (n, h); h -= n; return { x, y + h, w, n }; }
    Box removeFromLeft (float n)   { n = std::min (n, w); Box b (x, y, n, h); x += n; w -= n; return b; }
    Box removeFromRight (float n)  { n = std::min (n, w); w -= n; return { x + w, y, n, h }; }

    Box withSizeKeepingCentre (float nw, float nh) const { return { x + (w - nw) / 2, y + (h - nh) / 2, nw, nh }; }
    Box reduced (float dx, float dy) const { return { x + dx, y + dy, std::max (0.0f, w - 2 * dx), std::max (0.0f, h - 2 * dy) }; }
    Box reduced (float d) const { return reduced (d, d); }
    Box withTrimmedTop (float n) const    { return { x, y + n, w, h - n }; }
    Box withTrimmedBottom (float n) const { return { x, y, w, h - n }; }
    Box withTrimmedLeft (float n) const   { return { x + n, y, w - n, h }; }
    Box withTrimmedRight (float n) const  { return { x, y, w - n, h }; }
    Box withHeight (float n) const { return { x, y, w, n }; }
    Box withWidth (float n) const  { return { x, y, n, h }; }
    Box withY (float n) const      { return { x, n, w, h }; }
    Box translated (float dx, float dy) const { return { x + dx, y + dy, w, h }; }
};
