#pragma once

#include "../../../Shared/Ui/Gfx.h"

// The look shared by our plugins: a futuristic HUD — dark blue background with
// a faint grid, flat cards, cyan and orchid (pink-violet) accents, chamfered corners, the Bahnschrift font, photo-real knobs.
#include "Lang.h"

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

    // The soft light look: a light body, dark text, raised cards, light recessed displays
    const Color background = rgb (0xffe9edf4);
    const Color panel      = rgb (0xffeef1f7);
    const Color cyan       = rgb (0xff2f86d6);
    const Color accent     = rgb (0xffd45cff);   // between pink and violet; the effects and Drums keep orange
    const Color accentText = rgb (0xff9a2fd0);   // the accent as text on the light body
    const Color red        = rgb (0xffff3048);
    const Color text       = rgb (0xff2a3140);
    const Color dim        = rgb (0xff687287);
    const Color white      = rgb (0xffffffff);
    const Color frameTop   = rgb (0xffe4e9f2), frameBottom = rgb (0xffcdd5e3);
    const Color cardTop    = rgb (0xfffcfdff), cardBottom  = rgb (0xffe7ebf3);
    const Color screenTop  = rgb (0xffdfe5ef), screenBottom = rgb (0xfff2f5fa);
    const Color groove     = rgb (0xffbcc4d3), edge = rgb (0xffc2cadb), shade = rgb (0xff1b2438);

    constexpr const char* fontRegular = "hud";
    constexpr const char* fontBold = "hud-bold";
    constexpr float minTextHeight = 13.0f;   // nothing smaller stays readable at 100 % screen scale

    inline TextStyle font (float height, bool bold, const Color& colour, Align align = Align::Center, VAlign valign = VAlign::Middle)
    {
        return TextStyle (std::max (height, minTextHeight) * fontScale, colour, bold ? fontBold : fontRegular, align, valign);
    }

    inline float rad2deg (float r) { return r * 180.0f / cx::pi; }

    inline void drawText (Canvas& g, const TextStyle& t, const char* str, const Rect& r)
    {
        g.DrawText (t, tr (str), r);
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

    // Window background: dark blue gradient, a cyan glow from the top, faint grid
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
            drawText (g, font (12.0f, true, dim, Align::Near), label.c_str(), caption);
        }
    }

    // Button plate (flat, so its edge stays inside the control): lit = the accent tint
    inline void drawPlate (Canvas& g, const Rect& r, bool highlighted, bool down, bool lit = false, float opacity = 1.0f)
    {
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
