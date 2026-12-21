#pragma once

#include "../../../Shared/Ui/HudBase.h"
#include "../../../Shared/Embedded.h"

// The look shared by our plugins: a futuristic HUD — dark blue background with
// a faint grid, flat cards, cyan lines and a royal-blue accent, chamfered corners, the Bahnschrift font, photo-real knobs.
namespace Hud
{
    const Color accent     = rgb (0xff4c7dff);   // Drums: noble (royal) blue; the effects keep orange, Synth orchid
    const Color accentText = rgb (0xff2f55d0);   // the accent as text on the light body
}

#include "../../../Shared/Ui/HudLight.h"

namespace Hud
{
    inline void drawText (Canvas& g, const TextStyle& t, const char* str, const Rect& r)
    {
        g.DrawText (t, t.mFont == hudFontBold ? look::captionText (str).c_str() : str, r);
    }

    // Button plate (flat, so its edge stays inside the control): lit = the accent tint
    inline void drawPlate (Canvas& g, const Rect& r, bool highlighted, bool down, bool lit = false, float opacity = 1.0f)
    {
        if (SkinUi::plate (g, r, highlighted, down, lit))
            return;
        const auto radius = std::min (9.0f, r.H() * 0.3f);
        if (lit)
        {
            fillGradient (g, r, radius, mulAlpha (rgb (0xffdfe8ff), opacity), mulAlpha (rgb (0xffc7d6ff), opacity));
            g.DrawRect (mulAlpha (accent, opacity), r.GetPadded (-0.5f), nullptr, 1.0f);
            return;
        }
        g.FillRect (mulAlpha (edge, opacity), r);
        fillGradient (g, r.GetPadded (-1.0f), radius - 1.0f, mulAlpha (rgb (highlighted ? 0xffffffff : 0xfffbfcfe), opacity), mulAlpha (rgb (down ? 0xffd5dbe6 : 0xffe9edf4), opacity));
    }
}

// JUCE-style rectangle arithmetic for the hand-made layout (base size 1240 x 800)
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
