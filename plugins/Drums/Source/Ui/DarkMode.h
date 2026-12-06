#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <atomic>
#include <cmath>
#include <map>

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
        if (v != s.on.load())
        {
            s.on = v;
            ++s.generation;
        }
    }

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

    inline juce::Colour apply (juce::Colour c)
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
