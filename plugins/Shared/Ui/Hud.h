#pragma once

#include "HudBase.h"
#include "../Lang.h"

// The look of the effect plugins: a futuristic HUD — dark blue background with a faint grid, neon cyan
// and orange, chamfered corners, the Bahnschrift font, photo-real knobs with HUD rings.
namespace Hud
{
    const Color accent     = rgb (0xffff7a1a);   // the effects: orange (Drums royal blue, Synth orchid)
    const Color orange     = accent;
    const Color warning    = rgb (0xffc62828);   // red text on the light body

    constexpr float fontScale = ::fontScale;

    inline void drawText (Canvas& g, const TextStyle& t, const char* str, const Rect& r)
    {
        g.DrawText (t, str, r);
    }

    // Window background: dark blue gradient, a cyan glow from the top, faint grid
    inline void drawBackground (Canvas& g, const Rect& b)
    {
        g.PathRect (b);
        g.PathFill (Paint::CreateLinearGradient (b.MW(), b.T, b.MW(), b.B, { { brighter (background, 0.15f), 0.0f }, { darker (background, 0.4f), 1.0f } }));
        g.PathRect (b);
        g.PathFill (Paint::CreateRadialGradient (b.MW(), b.T, b.H() / 2.0f, { { alpha (cyan, 0.07f), 0.0f }, { alpha (cyan, 0.0f), 1.0f } }));

        const auto grid = alpha (cyan, 0.02f);
        for (float x = 12.0f; x < b.R; x += 24.0f)
            g.FillRect (grid, Rect (std::floor (x), b.T, std::floor (x) + 1.0f, b.B));
        for (float y = 12.0f; y < b.B; y += 24.0f)
            g.FillRect (grid, Rect (b.L, std::floor (y), b.R, std::floor (y) + 1.0f));
    }

    // Text with extra letter spacing (kerning as a fraction of the height), aligned as the font says
    // spacedRaw draws as given (product names); spacedText translates
    inline void spacedRaw (Canvas& g, const TextStyle& f, const std::string& s, const Rect& r, float kerning)
    {
        // By characters (UTF-8 sequences, so Cyrillic and Romanian letters stay whole)
        std::vector<std::string> chars;
        for (size_t i = 0; i < s.size();)
        {
            const auto lead = (unsigned char) s[i];
            const size_t n = lead >= 0xf0 ? 4 : lead >= 0xe0 ? 3 : lead >= 0xc0 ? 2 : 1;
            chars.push_back (s.substr (i, n));
            i += n;
        }
        std::vector<float> widths;
        float total = 0.0f;
        const auto gap = f.mSize / fontScale * kerning;
        for (const auto& c : chars)
        {
            Rect m;
            widths.push_back (c == " " ? f.mSize * 0.3f : g.MeasureText (f, c.c_str(), m));   // a lone space measures 0
            total += widths.back() + gap;
        }
        total -= gap;
        auto x = f.mAlign == Align::Near ? r.L : f.mAlign == Align::Far ? r.R - total : r.MW() - total / 2.0f;
        auto left = f;
        left.mAlign = Align::Near;
        for (size_t i = 0; i < chars.size(); ++i)
        {
            drawText (g, left, chars[i].c_str(), Rect (x, r.T, x + widths[i] + 2.0f, r.B));
            x += widths[i] + gap;
        }
    }

    inline void spacedText (Canvas& g, const TextStyle& f, const std::string& s, const Rect& r, float kerning)
    {
        spacedRaw (g, f, tr (s), r, kerning);
    }

    // A module's header: the name with a glow, the code on the right, a line under them fading out
    inline void drawHeader (Canvas& g, const Rect& area, const std::string& title, const std::string& code)
    {
        const auto size = area.H() * 0.62f;
        for (auto [dx, dy] : { std::pair<float, float> { -2.0f, 0.0f }, { 2.0f, 0.0f }, { 0.0f, -2.0f }, { 0.0f, 2.0f } })
            spacedRaw (g, font (size, true, alpha (accent, 0.12f), Align::Near), title, area.GetTranslated (dx, dy), 0.14f);
        spacedRaw (g, font (size, true, text, Align::Near), title, area, 0.14f);
        spacedRaw (g, font (11.0f, false, alpha (cyan, 0.8f), Align::Far, VAlign::Bottom), code, area, 0.2f);

        const auto y = area.B + 3.0f;
        g.PathRect (Rect (area.L, y, area.R, y + 1.0f));
        g.PathFill (Paint::CreateLinearGradient (area.L, y, area.R, y, { { accent, 0.0f }, { alpha (accent, 0.0f), 1.0f } }));
    }

    // The name under a knob
    inline void drawKnobLabel (Canvas& g, const Rect& knob, const std::string& name, const Color& ink = text)
    {
        // A translation is often longer than the English name: set it tighter so neighbours do not run into each other
        const auto shown = look::captionText (tr (name));
        const auto f = font (12.0f, true, ink);
        Rect m;
        const auto tight = shown != name && ! look::capsSkin (look::skin()) && g.MeasureText (f, shown.c_str(), m) > knob.W();
        spacedRaw (g, f, shown, Rect (knob.L - 20.0f, knob.B + 2.0f, knob.R + 20.0f, knob.B + 18.0f), tight ? 0.0f : 0.25f);
    }

    // A light recessed screen with a small coloured caption at the top (graphs, meters, file names)
    inline void drawFrame (Canvas& g, const Rect& r, const Color& colour, const std::string& label = {})
    {
        g.FillRect (rgb (look::palette (look::Skin::soft, false).screenEdge.getARGB()), r.GetPadded (1.0f));
        g.PathRect (r);
        g.PathFill (Paint::CreateLinearGradient (r.MW(), r.T, r.MW(), r.B, { { rgb (look::palette (look::Skin::soft, false).screenTop.getARGB()), 0.0f }, { rgb (look::palette (look::Skin::soft, false).screenBottom.getARGB()), 1.0f } }));
        if (! label.empty())
        {
            const Rect caption (r.L + 16.0f, r.T + 5.0f, r.R - 16.0f, r.T + 18.0f);
            spacedText (g, font (11.0f, true, alpha (colour, 0.8f), Align::Near), label, caption, 0.2f);
        }
    }

    // Button plate: flat fill, edge only on hover; lit = selected (accent colour)
    inline void drawPlate (Canvas& g, const Rect& r, bool highlighted, bool down, bool lit = false, float opacity = 1.0f)
    {
        const auto cut = std::min (5.0f, r.H() / 3.0f);
        fillChamfered (g, r, cut, mulAlpha (lit ? alpha (accent, 0.25f) : brighter (panel, down ? 0.5f : 0.25f), opacity));
        if (lit || highlighted)
            strokeChamfered (g, r, cut, mulAlpha (lit ? alpha (accent, 0.9f) : alpha (cyan, 0.5f), opacity));
    }

}

// JUCE-style rectangle arithmetic for the hand-made layouts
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
