#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <atomic>
#include <cmath>
#include <map>
#include "../Look/Look.h"

// The dark look inside the host. The host sets the environment variable DAW_DARK to 1 in its own process while its dark
// theme is on; plug-ins loaded there see it (the same process, so the same environment), anywhere else it is not set
// and nothing changes. Every colour the look draws with goes through apply() (Color::juce() in Gfx.h): light neutrals
// turn dark, dark ones light, saturated accents stay (the dark ones lifted so that they read on a dark body).
namespace DarkMode
{
    struct State
    {
        std::atomic<bool> on { false };
        std::atomic<int> generation { 0 };   // counts switches
        std::atomic<int> skin { 0 };         // look::Skin as a number: the host's DAW_SKIN
        std::atomic<juce::uint32> checked { 0 };
    };

    inline State& state() { static State s; return s; }

    // The environment is looked at a few times a second, not on every colour
    inline void refresh()
    {
        auto& s = state();
        const auto now = juce::Time::getMillisecondCounter();
        if (s.checked.load() != 0 && now - s.checked.load() < 250)
            return;
        s.checked = now;
        const bool v = juce::SystemStats::getEnvironmentVariable ("DAW_DARK", {}) == "1";
        const int k = (int) look::fromName (juce::SystemStats::getEnvironmentVariable ("DAW_SKIN", {}));
        if (v != s.on.load() || k != s.skin.load())
        {
            s.on = v;
            s.skin = k;
            ++s.generation;
        }
    }

    // 0 soft (light or dark), 1 vatra, 2 lumen, 3 linen
    inline int skin() { refresh(); return state().skin.load(); }

    inline bool active() { refresh(); return state().on.load(); }

    // True once per switch for each key (a window), so that the window repaints
    inline bool changed (const void* key)
    {
        refresh();
        static std::map<const void*, int> seen;
        auto& s = seen[key];
        const auto g = state().generation.load();
        if (s == g)
            return false;
        s = g;
        return true;
    }

    // A skin has its own neutrals. The soft light palette is mapped onto them by lightness: text, grooves, body, cards.
    // Saturated accents stay (Vatra has one accent of its own).
    inline juce::Colour applySkin (juce::Colour c, int k)
    {
        struct Ramp { juce::uint32 ink, inkDim, groove, bodyBottom, bodyTop, card, shade, accent; };
        static const Ramp ramps[] {
            {},
            { 0xff1a1a1a, 0xff4a4a48, 0xff7e7e7c, 0xffa0a09e, 0xffb8b8b6, 0xffcbcbc9, 0xff000000, 0xffc27040 },   // Vatra
            { 0xff2b2d31, 0xff85878d, 0xffc5c7cc, 0xffe5e6e9, 0xfff1f1f2, 0xfffbfbfc, 0xff202428, 0xff2f97e6 },             // Lumen
            { 0xff4a4846, 0xff9a9690, 0xffd3cec5, 0xffdcd7cd, 0xffe6e1d8, 0xfff3f1ee, 0xff504632, 0xffd4973a },             // Linen
            { 0xffb9b9b9, 0xff6c6c6c, 0xff2c2c2c, 0xff141414, 0xff171717, 0xff1e1e1e, 0xff000000, 0xffe2601f },   // Ember
            { 0xff3a3b3e, 0xff9a9ca1, 0xffd3d5da, 0xffdfe1e5, 0xffe4e6ea, 0xfff6f6f7, 0xff505a6e, 0xff3a3b3e } };          // Porcelain
        const auto& r = ramps[k];
        if (c.getRed() == 0x1b && c.getGreen() == 0x24 && c.getBlue() == 0x38)   // the shadow colour
            return juce::Colour (r.shade).withAlpha (c.getAlpha());

        const auto hi = std::max ({ c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue() }), lo = std::min ({ c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue() });
        const auto l = (hi + lo) * 0.5f, chroma = hi - lo;
        if (chroma > 0.3f && r.accent != 0)   // an accent of the soft look: Vatra's one colour, lightness kept roughly
            return juce::Colour (r.accent).withAlpha (c.getAlpha());
        if (chroma > 0.18f)
            return c;

        const float at[] { 0.0f, 0.2f, 0.47f, 0.78f, 0.88f, 0.93f, 0.98f, 1.0f };
        const juce::uint32 to[] { r.ink, r.ink, r.inkDim, r.groove, r.bodyBottom, r.bodyTop, r.card, r.card };
        size_t i = 0;
        while (i + 2 < std::size (at) && l > at[i + 1])
            ++i;
        const auto t = juce::jlimit (0.0f, 1.0f, (l - at[i]) / (at[i + 1] - at[i]));
        return juce::Colour (to[i]).interpolatedWith (juce::Colour (to[i + 1]), t).withAlpha (c.getAlpha());
    }

    inline juce::Colour apply0 (juce::Colour c);
    inline juce::Colour grey (juce::Colour c, bool dark);

    inline juce::Colour apply (juce::Colour c)
    {
        refresh();
        const auto k = state().skin.load();
        if (k != 0 && k != (int) look::Skin::classic)
            return applySkin (c, k);
        static const auto soft = look::palette (look::Skin::soft, false);
        static const look::Palette targets[] { look::palette (look::Skin::soft, true), look::palette (look::Skin::classic, false), look::palette (look::Skin::classic, true) };
        // A colour the soft light palette holds goes to the same field of the palette in use (the dark soft one, or the classic one),
        // so every plugin shows one look
        const auto& to = k != 0 ? targets[active() ? 2 : 1] : targets[0];
        if (k != 0 || active())
        {
            const auto same = [&] (juce::Colour a) { return a.getARGB() == (c.withAlpha (a.getAlpha())).getARGB(); };
            const std::pair<juce::Colour, juce::Colour> fields[] {
                { soft.frameTop, to.frameTop }, { soft.frameBottom, to.frameBottom }, { soft.bodyTop, to.bodyTop }, { soft.bodyBottom, to.bodyBottom },
                { soft.cardTop, to.cardTop }, { soft.cardBottom, to.cardBottom }, { soft.ink, to.ink }, { soft.inkDim, to.inkDim }, { soft.groove, to.groove },
                { soft.screenTop, to.screenTop }, { soft.screenBottom, to.screenBottom }, { soft.screenEdge, to.screenEdge } };
            for (const auto& [from, target] : fields)
                if (same (from))
                    return target.withAlpha (c.getAlpha());
        }
        return k != 0 ? apply0 (c) : grey (apply0 (c), active());
    }

    // The soft look is grey only: a saturated colour becomes the one ink grey, a neutral stays as the palette has it
    inline juce::Colour grey (juce::Colour c, bool dark)
    {
        const auto hi = std::max ({ c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue() }), lo = std::min ({ c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue() });
        if (hi - lo > 0.12f)
            return look::monoInk (dark).withAlpha (c.getAlpha());
        return c;
    }

    inline juce::Colour apply0 (juce::Colour c)
    {
        if (! active())
            return c;

        const auto r = c.getFloatRed(), g = c.getFloatGreen(), b = c.getFloatBlue();
        const auto hi = std::max ({ r, g, b }), lo = std::min ({ r, g, b });
        const auto l = (hi + lo) * 0.5f, chroma = hi - lo;

        if (c.getRed() == 0x1b && c.getGreen() == 0x24 && c.getBlue() == 0x38)   // the shadow colour stays a shadow
            return juce::Colour ((juce::uint8) 0, (juce::uint8) 0, (juce::uint8) 0, c.getAlpha());

        // The neutrals. Text and lines turn over (dark becomes light); the surfaces keep their order (a card lighter than
        // the body, a recess darker), so the light surfaces map upwards from the darkest recesses
        static const float from[] { 0.00f, 0.20f, 0.47f, 0.70f, 0.78f, 0.86f, 0.90f, 0.93f, 0.96f, 0.98f, 1.00f };
        static const float to[]   { 0.95f, 0.84f, 0.64f, 0.45f, 0.36f, 0.12f, 0.11f, 0.17f, 0.20f, 0.25f, 0.27f };
        size_t k = 0;
        while (k + 2 < std::size (from) && l > from[k + 1])
            ++k;
        const auto ln = to[k] + (to[k + 1] - to[k]) * juce::jlimit (0.0f, 1.0f, (l - from[k]) / (from[k + 1] - from[k]));
        const auto lift = std::max (0.0f, 0.58f - l);                // the accents: only the dark ones come up
        const auto w = juce::jlimit (0.0f, 1.0f, (chroma - 0.18f) / 0.2f);
        auto channel = [&] (float v)
        {
            const auto neutral = ln + (v - l) * 0.35f;
            return juce::jlimit (0.0f, 1.0f, neutral + (v + lift - neutral) * w);
        };
        return juce::Colour::fromFloatRGBA (channel (r), channel (g), channel (b), c.getFloatAlpha());
    }
}
