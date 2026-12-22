#pragma once

#include "Gfx.h"

// What every Hud look is built from: colour helpers, the colours they agree on, text and chamfered shapes
namespace Hud
{
    inline Color rgb (uint32_t argb) { return Color ((int) (argb >> 24), (int) ((argb >> 16) & 0xff), (int) ((argb >> 8) & 0xff), (int) (argb & 0xff)); }

    inline Color alpha (const Color& c, float a) { return Color (cx::clamp (0, 255, (int) std::lround (a * 255.0f)), c.R, c.G, c.B, c.fixed); }

    inline Color mulAlpha (const Color& c, float a) { return Color (cx::clamp (0, 255, (int) std::lround (c.A * a)), c.R, c.G, c.B, c.fixed); }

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

    // The soft light look: a light body, dark text, raised cards, light recessed displays
    const Color background = rgb (0xffe9edf4);

    const Color panel      = rgb (0xffeef1f7);

    const Color cyan       = rgb (0xff2f86d6);

    const Color red        = rgb (0xffff3048);

    const Color text       = rgb (look::palette (look::Skin::soft, false).ink.getARGB());

    const Color dim        = rgb (look::palette (look::Skin::soft, false).inkDim.getARGB());

    const Color white      = rgb (0xffffffff);

    constexpr const char* fontRegular = "hud";

    constexpr const char* fontBold = hudFontBold;

    constexpr float minTextHeight = 13.0f;   // nothing smaller stays readable at 100 % screen scale

    inline TextStyle font (float height, bool bold, const Color& colour, Align align = Align::Center, VAlign valign = VAlign::Middle)
    {
        return TextStyle (std::max (height, minTextHeight) * fontScale, colour, bold ? fontBold : fontRegular, align, valign);
    }

    inline float rad2deg (float r) { return r * 180.0f / cx::pi; }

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

    // Each look defines its own (some translate the text)
    inline void drawText (Canvas& g, const TextStyle& t, const char* str, const Rect& r);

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
    inline float drawWrapped (Canvas& g, const TextStyle& font, const std::string& text, const Rect& r, float lineHeight)
    {
        float y = r.T;
        std::string line;
        auto flush = [&]
        {
            drawText (g, font, line.c_str(), Rect (r.L, y, r.R, y + lineHeight));
            y += lineHeight;
            line.clear();
        };
        for (auto& word : cx::split (text, ' '))
        {
            Rect m;
            if (! line.empty() && g.MeasureText (font, (line + " " + word).c_str(), m) > r.W())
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
}
