#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "DarkMode.h"
#include "../Common.h"

// The drawing vocabulary on top of juce::Graphics: colours with 0-255 channels, float rectangles with the edges
// L T R B, gradient paints, text styles, and a Canvas with the path calls the look (Hud.h, Soft.h) is drawn with.
// Coordinates are those of the window (or the editor), whatever component paints: CControl moves the origin.

constexpr float fontScale = 0.86f;   // a text size is an em; JUCE sizes the line, which is 1 / fontScale taller

struct Color
{
    int A = 255, R = 0, G = 0, B = 0;
    bool fixed = false;   // drawn as it is, whatever the host's theme (a skin's own colours)

    Color() = default;
    Color (int a, int r, int g, int b, bool isFixed = false) : A (a), R (r), G (g), B (b), fixed (isFixed) {}
    static Color Fixed (juce::uint32 argb) { return { (int) (argb >> 24), (int) ((argb >> 16) & 0xff), (int) ((argb >> 8) & 0xff), (int) (argb & 0xff), true }; }

    static Color FromHSLA (float h, float sat, float l, float a = 1.0f)
    {
        const auto c = juce::Colour::fromHSL (h, sat, l, a);
        return { c.getAlpha(), c.getRed(), c.getGreen(), c.getBlue() };
    }
    bool operator== (const Color& o) const { return A == o.A && R == o.R && G == o.G && B == o.B; }
    juce::Colour juce() const
    {
        const juce::Colour c ((juce::uint8) R, (juce::uint8) G, (juce::uint8) B, (juce::uint8) A);
        return fixed ? c : DarkMode::apply (c);
    }
};

struct Rect
{
    float L = 0, T = 0, R = 0, B = 0;

    Rect() = default;
    Rect (float l, float t, float r, float b) : L (l), T (t), R (r), B (b) {}

    float W() const  { return R - L; }
    float H() const  { return B - T; }
    float MW() const { return (L + R) * 0.5f; }
    float MH() const { return (T + B) * 0.5f; }

    Rect GetPadded (float pad) const { return { L - pad, T - pad, R + pad, B + pad }; }
    Rect GetPadded (float l, float t, float r, float b) const { return { L - l, T - t, R + r, B + b }; }
    Rect GetTranslated (float dx, float dy) const { return { L + dx, T + dy, R + dx, B + dy }; }
    Rect GetHPadded (float pad) const { return { L - pad, T, R + pad, B }; }
    Rect GetVPadded (float pad) const { return { L, T - pad, R, B + pad }; }
    Rect GetHShifted (float dx) const { return { L + dx, T, R + dx, B }; }
    Rect GetVShifted (float dy) const { return { L, T + dy, R, B + dy }; }
    Rect GetFromTop (float n) const { return { L, T, R, T + n }; }
    Rect GetFromBottom (float n) const { return { L, B - n, R, B }; }
    Rect GetFromLeft (float n) const { return { L, T, L + n, B }; }
    Rect GetFromRight (float n) const { return { R - n, T, R, B }; }
    Rect GetReducedFromTop (float n) const { return { L, T + n, R, B }; }
    Rect GetReducedFromBottom (float n) const { return { L, T, R, B - n }; }
    Rect GetReducedFromLeft (float n) const { return { L + n, T, R, B }; }
    Rect GetReducedFromRight (float n) const { return { L, T, R - n, B }; }
    Rect SubRectHorizontal (int n, int i) const { return { L + W() * (float) i / (float) n, T, L + W() * (float) (i + 1) / (float) n, B }; }
    Rect Union (const Rect& o) const { return { std::min (L, o.L), std::min (T, o.T), std::max (R, o.R), std::max (B, o.B) }; }
    Rect GetCentredInside (float w, float h) const { return { MW() - w * 0.5f, MH() - h * 0.5f, MW() + w * 0.5f, MH() + h * 0.5f }; }
    bool Contains (float x, float y) const { return x >= L && x < R && y >= T && y < B; }
    bool Intersects (const Rect& o) const { return L < o.R && o.L < R && T < o.B && o.T < B; }

    juce::Rectangle<float> juce() const { return { L, T, R - L, B - T }; }
    static Rect from (juce::Rectangle<float> r) { return { r.getX(), r.getY(), r.getRight(), r.getBottom() }; }
};

enum class Align { Near, Center, Far };
enum class VAlign { Top, Middle, Bottom };
enum class Cap { Butt, Round };
enum class Join { Miter, Round };

struct StrokeOptions
{
    Cap mCapOption = Cap::Butt;
    Join mJoinOption = Join::Miter;
    bool mPreserve = false;   // keep the path after the stroke (to stroke it again)
};

// A picture (PNG), loaded once
struct Bitmap
{
    juce::Image image;

    int W() const { return image.getWidth(); }
    int H() const { return image.getHeight(); }
    static Bitmap load (const void* data, size_t size) { return { juce::ImageFileFormat::loadFrom (data, size) }; }
};

struct ColorStop { Color mColor; float mOffset; };

struct Paint
{
    enum Kind { solid, linear, radial };
    Kind kind = solid;
    Color colour;
    std::vector<ColorStop> stops;
    float x1 = 0, y1 = 0, x2 = 0, y2 = 0, radius = 0;

    Paint() = default;
    Paint (const Color& c) : colour (c) {}

    static Paint CreateLinearGradient (float x1, float y1, float x2, float y2, std::initializer_list<ColorStop> s)
    {
        Paint p;
        p.kind = linear; p.x1 = x1; p.y1 = y1; p.x2 = x2; p.y2 = y2; p.stops = s;
        return p;
    }
    static Paint CreateRadialGradient (float cx, float cy, float r, std::initializer_list<ColorStop> s)
    {
        Paint p;
        p.kind = radial; p.x1 = cx; p.y1 = cy; p.radius = r; p.stops = s;
        return p;
    }
};

constexpr const char* hudFontBold = "hud-bold";

struct TextStyle
{
    float mSize = 12.0f;
    Color mFGColor;
    std::string mFont;
    Align mAlign = Align::Center;
    VAlign mVAlign = VAlign::Middle;

    TextStyle() = default;
    TextStyle (float size, const Color& c, std::string font, Align a = Align::Center, VAlign v = VAlign::Middle)
        : mSize (size), mFGColor (c), mFont (std::move (font)), mAlign (a), mVAlign (v) {}

    juce::Font font() const
    {
        const bool bold = mFont == hudFontBold;
        return juce::Font (juce::FontOptions ("Bahnschrift", mSize / fontScale, bold ? juce::Font::bold : juce::Font::plain));
    }
};

class Canvas
{
public:
    explicit Canvas (juce::Graphics& graphics) : g (graphics) {}
    ~Canvas() { PathClipRegion(); }

    juce::Graphics& graphics() { return g; }

    void FillRect (const Color& c, const Rect& r)
    {
        g.setColour (c.juce());
        g.fillRect (r.juce());
    }

    void DrawRect (const Color& c, const Rect& r, const void* = nullptr, float thickness = 1.0f)
    {
        juce::Path p;
        p.addRectangle (r.juce());
        g.setColour (c.juce());
        g.strokePath (p, juce::PathStrokeType (thickness));
    }

    void DrawLine (const Color& c, float x1, float y1, float x2, float y2, const void* = nullptr, float thickness = 1.0f)
    {
        g.setColour (c.juce());
        g.drawLine (x1, y1, x2, y2, thickness);
    }

    void FillCircle (const Color& c, float x, float y, float r)
    {
        g.setColour (c.juce());
        g.fillEllipse (x - r, y - r, 2 * r, 2 * r);
    }

    void DrawCircle (const Color& c, float x, float y, float r, const void* = nullptr, float thickness = 1.0f)
    {
        g.setColour (c.juce());
        g.drawEllipse (x - r, y - r, 2 * r, 2 * r, thickness);
    }

    void FillEllipse (const Color& c, const Rect& r)
    {
        g.setColour (c.juce());
        g.fillEllipse (r.juce());
    }

    void FillTriangle (const Color& c, float x1, float y1, float x2, float y2, float x3, float y3)
    {
        juce::Path p;
        p.addTriangle (x1, y1, x2, y2, x3, y3);
        g.setColour (c.juce());
        g.fillPath (p);
    }

    void DrawFittedBitmap (const Bitmap& b, const Rect& r)
    {
        if (b.W() > 0)
            g.drawImage (b.image, r.juce(), juce::RectanglePlacement::stretchToFit);
    }

    // Text
    void DrawText (const TextStyle& t, const char* str, const Rect& r)
    {
        g.setColour (t.mFGColor.juce());
        g.setFont (t.font());
        const auto justification = (t.mAlign == Align::Near ? juce::Justification::left : t.mAlign == Align::Far ? juce::Justification::right
                                                                                                                  : juce::Justification::horizontallyCentred)
                                 | (t.mVAlign == VAlign::Top ? juce::Justification::top : t.mVAlign == VAlign::Bottom ? juce::Justification::bottom
                                                                                                                      : juce::Justification::verticallyCentred);
        g.drawText (juce::String::fromUTF8 (str), r.juce(), justification, false);
    }

    float MeasureText (const TextStyle& t, const char* str, Rect& bounds) const
    {
        juce::GlyphArrangement glyphs;
        glyphs.addLineOfText (t.font(), juce::String::fromUTF8 (str), 0.0f, 0.0f);
        const auto width = glyphs.getBoundingBox (0, -1, false).getWidth();
        bounds = { 0.0f, 0.0f, width, t.mSize / fontScale };
        return width;
    }

    // Paths
    void PathClear() { path.clear(); }
    void PathMoveTo (float x, float y) { path.startNewSubPath (x, y); }
    void PathLineTo (float x, float y) { path.lineTo (x, y); }
    void PathQuadraticBezierTo (float cx, float cy, float x, float y) { path.quadraticTo (cx, cy, x, y); }
    void PathCubicBezierTo (float c1x, float c1y, float c2x, float c2y, float x, float y) { path.cubicTo (c1x, c1y, c2x, c2y, x, y); }
    void PathClose() { path.closeSubPath(); }
    void PathRect (const Rect& r) { path.addRectangle (r.juce()); }
    void PathRoundedRect (const Rect& r, float radius) { path.addRoundedRectangle (r.juce(), radius); }
    void PathCircle (float x, float y, float r) { path.addEllipse (x - r, y - r, 2 * r, 2 * r); }
    void PathEllipse (const Rect& r) { path.addEllipse (r.juce()); }

    // Degrees clockwise from 12 o'clock
    void PathArc (float cx, float cy, float r, float a1, float a2)
    {
        constexpr float toRad = juce::MathConstants<float>::pi / 180.0f;
        path.addCentredArc (cx, cy, r, r, 0.0f, a1 * toRad, a2 * toRad, true);
    }

    void PathStroke (const Paint& p, float thickness, const StrokeOptions& o = {})
    {
        setPaint (p);
        g.strokePath (path, juce::PathStrokeType (thickness, o.mJoinOption == Join::Round ? juce::PathStrokeType::curved : juce::PathStrokeType::beveled,   // JUCE has no miter limit: sharp corners of a jagged line would spike
                                                  o.mCapOption == Cap::Round ? juce::PathStrokeType::rounded : juce::PathStrokeType::butt));
        if (! o.mPreserve)
            path.clear();   // a stroke or a fill uses the path up
    }

    void PathFill (const Paint& p)
    {
        setPaint (p);
        g.fillPath (path);
        path.clear();
    }

    // Only inside r (until PathClipRegion() without one)
    void PathClipRegion (const Rect& r)
    {
        PathClipRegion();
        g.saveState();
        g.reduceClipRegion (r.juce().getSmallestIntegerContainer());
        clipped = true;
    }

    void PathClipRegion()
    {
        if (clipped)
            g.restoreState();
        clipped = false;
    }

private:
    void setPaint (const Paint& p)
    {
        if (p.kind == Paint::solid)
        {
            g.setColour (p.colour.juce());
            return;
        }
        auto first = p.stops.front(), last = p.stops.back();
        juce::ColourGradient gradient = p.kind == Paint::linear
            ? juce::ColourGradient (first.mColor.juce(), p.x1, p.y1, last.mColor.juce(), p.x2, p.y2, false)
            : juce::ColourGradient (first.mColor.juce(), p.x1, p.y1, last.mColor.juce(), p.x1 + p.radius, p.y1, true);
        for (size_t i = 1; i + 1 < p.stops.size(); ++i)
            gradient.addColour ((double) p.stops[i].mOffset, p.stops[i].mColor.juce());
        g.setGradientFill (gradient);
    }

    juce::Graphics& g;
    juce::Path path;
    bool clipped = false;
};

// The device skins' painters from the look library, for Canvas-based controls
namespace SkinUi
{
    inline look::Palette palette() { return look::palette (look::skin(), DarkMode::active()); }

    // A whole rotary knob (scale, arc, face) of the current look around the centre; scaleText gives the numbers
    // around the dial of the soft look (step 0..10; "" = none)
    inline bool rotary (Canvas& g, float cxp, float cyp, float radius, float start, float end, float norm, bool bipolar, const Color& accent,
                        const std::function<juce::String (int)>& scaleText = {})
    {
        const auto sk = look::skin();
        const auto side = 2.0f * (radius + 2.0f);
        look::rotary (g.graphics(), palette(), sk, (int) (cxp - side * 0.5f), (int) (cyp - side * 0.5f), (int) side, (int) side, norm, start, end, bipolar, accent.juce(), scaleText);
        return true;
    }

    // A button plate of a device skin (the plugins' own plates call it)
    inline bool plate (Canvas& g, const Rect& r, bool highlighted, bool down, bool lit)
    {
        const auto sk = look::skin();
        const auto p = palette();
        look::pill (g.graphics(), p, sk, r.juce().reduced (0.5f), p.cardTop, look::accent (sk), lit, highlighted, down);
        return true;
    }

    // The text on a lit plate: the soft look lights a plate dark (light in the dark theme), so its text turns over
    inline Color onLit (const Color& normal)
    {
        if (look::skin() != look::Skin::soft)
            return normal;
        return DarkMode::active() ? Color (255, 0x1b, 0x1d, 0x21, true) : Color (255, 0xf4, 0xf6, 0xf9, true);
    }

    // The dim text of a segment that is not picked: Vatra's plates are dark, so the dim ink of its light cards would vanish on them
    inline Color plateDim (const Color& dim) { return look::skin() == look::Skin::vatra ? Color (255, 0x9a, 0x9a, 0x98, true) : dim; }

    // A fader of a device skin in the rectangle s (the thumb travels between T + 8 and B - 8)
    inline bool fader (Canvas& g, const Rect& s, float pos, bool vertical)
    {
        const auto sk = look::skin();
        const auto a = vertical ? Rect (s.L, s.T + 2.0f, s.R, s.B - 2.0f) : Rect (s.L + 2.0f, s.T, s.R - 2.0f, s.B);
        look::linearSlider (g.graphics(), palette(), sk, (int) a.L, (int) a.T, (int) a.W(), (int) a.H(), pos, vertical, juce::Colour (0xffff7a2e), true);
        return true;
    }
}
