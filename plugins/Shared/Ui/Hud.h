#pragma once

#include "Gfx.h"
#include "../Lang.h"

// The look of the effect plugins: a futuristic HUD — dark blue background with a faint grid, neon cyan
// and orange, chamfered corners, the Bahnschrift font, photo-real knobs with HUD rings.
namespace Hud
{
    inline Color rgb (uint32_t argb) { return Color ((int) (argb >> 24), (int) ((argb >> 16) & 0xff), (int) ((argb >> 8) & 0xff), (int) (argb & 0xff)); }
    inline Color alpha (const Color& c, float a) { return Color (cx::clamp (0, 255, (int) std::lround (a * 255.0f)), c.R, c.G, c.B); }
    inline Color mulAlpha (const Color& c, float a) { return Color (cx::clamp (0, 255, (int) std::lround (c.A * a)), c.R, c.G, c.B); }

    // Lighter / darker by an amount like JUCE's brighter() / darker()
    inline Color brighter (const Color& c, float amount)
    {
        const auto k = 1.0f / (1.0f + amount);
        auto f = [k] (int v) { return cx::clamp (0, 255, (int) std::lround (255.0f - (255.0f - (float) v) * k)); };
        return Color (c.A, f (c.R), f (c.G), f (c.B));
    }
    inline Color darker (const Color& c, float amount)
    {
        const auto k = 1.0f / (1.0f + amount);
        return Color (c.A, (int) std::lround (c.R * k), (int) std::lround (c.G * k), (int) std::lround (c.B * k));
    }

    // Like JUCE's interpolatedWith(): t = 0 gives a, 1 gives b
    inline Color mix (const Color& a, const Color& b, float t)
    {
        auto f = [t] (int x, int y) { return cx::clamp (0, 255, (int) std::lround ((float) x + ((float) y - (float) x) * t)); };
        return Color (f (a.A, b.A), f (a.R, b.R), f (a.G, b.G), f (a.B, b.B));
    }

    // Like JUCE's withRotatedHue() (hue in HSB, amount in turns)
    inline Color rotateHue (const Color& c, float amount)
    {
        const auto r = c.R / 255.0f, g = c.G / 255.0f, b = c.B / 255.0f;
        const auto hi = std::max ({ r, g, b }), lo = std::min ({ r, g, b }), d = hi - lo;
        if (d <= 0.0f)
            return c;
        auto h = hi == r ? (g - b) / d : hi == g ? 2.0f + (b - r) / d : 4.0f + (r - g) / d;   // 0..6
        h = std::fmod (h / 6.0f + amount + 2.0f, 1.0f) * 6.0f;
        const auto s = d / hi, v = hi;
        const auto i = (int) h;
        const auto f = h - (float) i;
        const auto p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
        const float rgb[6][3] { { v, t, p }, { q, v, p }, { p, v, t }, { p, q, v }, { t, p, v }, { v, p, q } };
        const auto* o = rgb[i % 6];
        return Color (c.A, (int) std::lround (o[0] * 255), (int) std::lround (o[1] * 255), (int) std::lround (o[2] * 255));
    }

    const Color background = rgb (0xffe9edf4);
    const Color panel      = rgb (0xffeef1f7);
    const Color cyan       = rgb (0xff2f86d6);
    const Color accent     = rgb (0xffff7a1a);   // the effects: orange (Drums royal blue, Synth orchid)
    const Color orange     = accent;
    const Color red        = rgb (0xffff3048);
    const Color warning    = rgb (0xffc62828);   // red text on the light body
    const Color text       = rgb (0xff2a3140);
    const Color dim        = rgb (0xff687287);
    const Color white      = rgb (0xffffffff);

    constexpr const char* fontRegular = "hud";
    constexpr const char* fontBold = hudFontBold;
    constexpr float fontScale = ::fontScale;
    constexpr float minTextHeight = 13.0f;   // nothing smaller stays readable at 100 % screen scale

    inline TextStyle font (float height, bool bold, const Color& colour, Align align = Align::Center, VAlign valign = VAlign::Middle)
    {
        return TextStyle (std::max (height, minTextHeight) * fontScale, colour, bold ? fontBold : fontRegular, align, valign);
    }

    inline float rad2deg (float r) { return r * 180.0f / cx::pi; }

    inline void drawText (Canvas& g, const TextStyle& t, const char* str, const Rect& r)
    {
        g.DrawText (t, str, r);
    }

    // Right-pointing arrow (the font has no arrow glyph)
    inline void drawArrow (Canvas& g, float x1, float y, float x2, const Color& c, float width = 1.4f)
    {
        StrokeOptions o;
        o.mCapOption = Cap::Round;
        o.mJoinOption = Join::Round;
        g.PathClear();
        g.PathMoveTo (x1, y);
        g.PathLineTo (x2, y);
        g.PathMoveTo (x2 - 4.0f, y - 3.5f);
        g.PathLineTo (x2, y);
        g.PathLineTo (x2 - 4.0f, y + 3.5f);
        g.PathStroke (Paint (c), width, o);
    }

    // Rectangle with the top-left and bottom-right corners cut off, as the current path
    inline void chamfered (Canvas& g, const Rect& r, float cut)
    {
        g.PathClear();
        g.PathMoveTo (r.L + cut, r.T);
        g.PathLineTo (r.R, r.T);
        g.PathLineTo (r.R, r.B - cut);
        g.PathLineTo (r.R - cut, r.B);
        g.PathLineTo (r.L, r.B);
        g.PathLineTo (r.L, r.T + cut);
        g.PathClose();
    }

    inline void fillChamfered (Canvas& g, const Rect& r, float cut, const Color& c)
    {
        chamfered (g, r, cut);
        g.PathFill (Paint (c));
    }

    inline void strokeChamfered (Canvas& g, const Rect& r, float cut, const Color& c, float width = 1.0f)
    {
        chamfered (g, r, cut);
        g.PathStroke (Paint (c), width);
    }

    // Neon line: a wide faint glow under a thin bright line. makePath (re)builds the path each pass.
    template <typename MakePath>
    void neonStroke (Canvas& g, MakePath&& makePath, const Color& colour, float width, Cap cap = Cap::Butt)
    {
        StrokeOptions o;
        o.mCapOption = cap;
        o.mJoinOption = Join::Round;
        const std::pair<float, float> passes[] { { 0.12f, width * 5.0f }, { 0.3f, width * 2.5f }, { 1.0f, width } };
        for (auto& [a, w] : passes)
        {
            g.PathClear();
            makePath();
            g.PathStroke (Paint (mulAlpha (colour, a)), w, o);
        }
    }

    // Fill with a gradient of any number of stops, along x (or y if `vertical`) from `from` to `to`. NanoVG gradients
    // take two colours, so each stretch between two stops is filled on its own, clipped to its band of `bounds`.
    template <typename MakePath>
    void fillStops (Canvas& g, MakePath&& makePath, const Rect& bounds, bool vertical, float from, float to,
                    std::initializer_list<ColorStop> stops)
    {
        const std::vector<ColorStop> s (stops);
        for (size_t i = 0; i + 1 < s.size(); ++i)
        {
            const auto a = from + (to - from) * s[i].mOffset, b = from + (to - from) * s[i + 1].mOffset;
            auto lo = std::min (a, b), hi = std::max (a, b);
            if (i == 0)                (a < b ? lo : hi) = vertical ? (a < b ? bounds.T : bounds.B) : (a < b ? bounds.L : bounds.R);
            if (i + 2 == s.size())     (a < b ? hi : lo) = vertical ? (a < b ? bounds.B : bounds.T) : (a < b ? bounds.R : bounds.L);
            g.PathClipRegion (vertical ? Rect (bounds.L, lo, bounds.R, hi) : Rect (lo, bounds.T, hi, bounds.B));
            g.PathClear();
            makePath();
            g.PathFill (vertical ? Paint::CreateLinearGradient (0.0f, a, 0.0f, b, { { s[i].mColor, 0.0f }, { s[i + 1].mColor, 1.0f } })
                                 : Paint::CreateLinearGradient (a, 0.0f, b, 0.0f, { { s[i].mColor, 0.0f }, { s[i + 1].mColor, 1.0f } }));
        }
        g.PathClipRegion();
    }

    // Text wrapped at word boundaries into lines of `lineHeight`, from the top of r; returns the height used
    inline float drawWrapped (Canvas& g, const TextStyle& f, const std::string& str, const Rect& r, float lineHeight)
    {
        float y = r.T;
        std::string line;
        auto flush = [&]
        {
            drawText (g, f, line.c_str(), Rect (r.L, y, r.R, y + lineHeight));
            y += lineHeight;
            line.clear();
        };
        for (auto& word : cx::split (str, ' '))
        {
            Rect m;
            if (! line.empty() && g.MeasureText (f, (line + " " + word).c_str(), m) > r.W())
                flush();
            line = line.empty() ? word : line + " " + word;
        }
        if (! line.empty())
            flush();
        return y - r.T;
    }

    // Dashed outline of the chamfered rectangle (NanoVG draws no dashes)
    inline void dashChamfered (Canvas& g, const Rect& r, float cut, const Color& c, float width, float dash, float gap)
    {
        const float pts[][2] { { r.L + cut, r.T }, { r.R, r.T }, { r.R, r.B - cut }, { r.R - cut, r.B }, { r.L, r.B }, { r.L, r.T + cut }, { r.L + cut, r.T } };
        float phase = 0.0f;   // distance into the current dash + gap period
        for (int i = 0; i < 6; ++i)
        {
            const auto x0 = pts[i][0], y0 = pts[i][1], dx = pts[i + 1][0] - x0, dy = pts[i + 1][1] - y0;
            const auto len = std::hypot (dx, dy);
            for (float d = 0.0f; d < len;)
            {
                const auto inDash = phase < dash;
                const auto step = std::min (len - d, inDash ? dash - phase : dash + gap - phase);
                if (inDash)
                    g.DrawLine (c, x0 + dx * d / len, y0 + dy * d / len, x0 + dx * (d + step) / len, y0 + dy * (d + step) / len, nullptr, width);
                d += step;
                phase = std::fmod (phase + step, dash + gap);
            }
        }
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
        const auto shown = tr (name);
        const auto f = font (12.0f, true, ink);
        Rect m;
        const auto tight = shown != name && g.MeasureText (f, shown.c_str(), m) > knob.W();
        spacedRaw (g, f, shown, Rect (knob.L - 20.0f, knob.B + 2.0f, knob.R + 20.0f, knob.B + 18.0f), tight ? 0.0f : 0.25f);
    }

    // A light recessed screen with a small coloured caption at the top (graphs, meters, file names)
    inline void drawFrame (Canvas& g, const Rect& r, const Color& colour, const std::string& label = {})
    {
        g.FillRect (rgb (0xffc2cadb), r.GetPadded (1.0f));
        g.PathRect (r);
        g.PathFill (Paint::CreateLinearGradient (r.MW(), r.T, r.MW(), r.B, { { rgb (0xffdfe5ef), 0.0f }, { rgb (0xfff2f5fa), 1.0f } }));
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
