#pragma once

#include "Theme.h"

namespace daw
{
// A stereo peak meter: bars fall back smoothly, a red tip stays after clipping
class MeterBar : public juce::Component
{
public:
    explicit MeterBar (bool vertical = true) : isVertical (vertical) { setInterceptsMouseClicks (false, false); }

    // Feed it the peaks (linear gain) since the last call
    void setPeaks (float l, float r)
    {
        const float oldL = shownL, oldR = shownR;
        const bool oldClipL = clipL, oldClipR = clipR;
        const float oldHeldL = heldL, oldHeldR = heldR;
        step (shownL, l, clipL);
        step (shownR, r, clipR);
        hold (heldL, ageL, shownL);
        hold (heldR, ageR, shownR);
        if (shownL != oldL || shownR != oldR || heldL != oldHeldL || heldR != oldHeldR || clipL != oldClipL || clipR != oldClipR)   // a silent meter does not repaint
            repaint();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace theme;
        auto area = getLocalBounds().toFloat();
        if (linen())
        {
            lines (g, area);
            return;
        }
        if (hardware())
        {
            leds (g, area);
            return;
        }
        inset (g, area, 2.0f);
        auto bars = area.reduced (1.5f);
        if (isVertical)
        {
            const float half = bars.getWidth() * 0.5f;
            bar (g, bars.removeFromLeft (half).reduced (0.5f, 0.0f), shownL, heldL, clipL);
            bar (g, bars.reduced (0.5f, 0.0f), shownR, heldR, clipR);
        }
        else
        {
            const float half = bars.getHeight() * 0.5f;
            bar (g, bars.removeFromTop (half).reduced (0.0f, 0.5f), shownL, heldL, clipL);
            bar (g, bars.reduced (0.0f, 0.5f), shownR, heldR, clipR);
        }
    }

private:
    // Linen: a thin groove per channel with a coloured fill, green with an amber tip
    void lines (juce::Graphics& g, juce::Rectangle<float> area) const
    {
        const auto one = [&] (juce::Rectangle<float> r, float level, bool clipped)
        {
            const float len = isVertical ? r.getHeight() : r.getWidth();
            auto groove = isVertical ? juce::Rectangle<float> (3.0f, len).withCentre (r.getCentre()) : juce::Rectangle<float> (len, 3.0f).withCentre (r.getCentre());
            g.setColour (theme::rgb (0xffcdc8be));
            g.fillRoundedRectangle (groove, 1.5f);
            const auto fill = isVertical ? groove.withTop (groove.getBottom() - len * level) : groove.withWidth (len * level);
            g.setGradientFill (juce::ColourGradient (clipped ? theme::red : theme::rgb (0xffe4a14b), groove.getX(), groove.getY(),
                                                     theme::rgb (0xff6fbf8f), groove.getX(), groove.getY() + len * 0.4f, false));
            if (! isVertical)
                g.setGradientFill (juce::ColourGradient (theme::rgb (0xff6fbf8f), groove.getX(), 0.0f, clipped ? theme::red : theme::rgb (0xffe4a14b), groove.getRight(), 0.0f, false));
            g.fillRoundedRectangle (fill, 1.5f);
        };
        if (isVertical)
        {
            const float half = area.getWidth() * 0.5f;
            one (area.removeFromLeft (half), shownL, clipL);
            one (area, shownR, clipR);
        }
        else
        {
            const float half = area.getHeight() * 0.5f;
            one (area.removeFromTop (half), shownL, clipL);
            one (area, shownR, clipR);
        }
    }

    // Vatra and Lumen: rows of small LEDs, accent when lit, hot near the top, the held peak as one lit row
    void leds (juce::Graphics& g, juce::Rectangle<float> area) const
    {
        using namespace theme;
        const auto lit = [&] (juce::Rectangle<float> r, float level, float held, bool clipped)
        {
            constexpr float gap = 2.0f;
            const int n = juce::jmax (1, (int) ((isVertical ? r.getHeight() : r.getWidth()) / 6.0f));
            const float pitch = ((isVertical ? r.getHeight() : r.getWidth()) + gap) / (float) n;
            for (int i = 0; i < n; ++i)
            {
                const float u = (float) (i + 1) / (float) n;
                const bool on = u <= level + 0.5f / (float) n || (held > 0.02f && u > held - 0.5f / (float) n && u <= held + 0.5f / (float) n);
                const auto seg = isVertical ? juce::Rectangle<float> (r.getX(), r.getBottom() - pitch * (float) (i + 1) + gap, r.getWidth(), pitch - gap)
                                            : juce::Rectangle<float> (r.getX() + pitch * (float) i, r.getY(), pitch - gap, r.getHeight());
                g.setColour (! on ? (lumen() ? rgb (0xffc9cacf) : rgb (0xff5a5a58)) : clipped && i == n - 1 ? red
                             : lumen() ? (u > 0.8f ? amber : rgb (0xff3fb56f)) : u > 0.85f ? vatraHot : vatraAccent);
                g.fillRoundedRectangle (seg, 1.0f);
            }
        };
        if (isVertical)
        {
            const float half = area.getWidth() * 0.5f;
            lit (area.removeFromLeft (half).reduced (0.5f, 0.0f), shownL, heldL, clipL);
            lit (area.reduced (0.5f, 0.0f), shownR, heldR, clipR);
        }
        else
        {
            const float half = area.getHeight() * 0.5f;
            lit (area.removeFromTop (half).reduced (0.0f, 0.5f), shownL, heldL, clipL);
            lit (area.reduced (0.0f, 0.5f), shownR, heldR, clipR);
        }
    }

    static float toUnit (float gain)
    {
        return juce::jlimit (0.0f, 1.0f, juce::jmap (juce::Decibels::gainToDecibels (gain, -60.0f), -60.0f, 3.0f, 0.0f, 1.0f));
    }

    static void step (float& shown, float peak, bool& clipped)
    {
        const float u = toUnit (peak);
        shown = u > shown ? u : juce::jmax (0.0f, shown - 0.035f);
        if (peak >= 1.0f)
            clipped = true;
    }

    // The loudest of the last second or so stays as a thin line, then falls
    static void hold (float& held, int& age, float shown)
    {
        if (shown >= held)
        {
            held = shown;
            age = 0;
        }
        else if (++age > 30)
            held = juce::jmax (shown, held - 0.02f);
    }

    void bar (juce::Graphics& g, juce::Rectangle<float> r, float level, float held, bool clipped) const
    {
        using namespace theme;
        const auto part = [this, r] (float u) { return isVertical ? r.withTop (r.getBottom() - r.getHeight() * u)
                                                                  : r.withWidth (r.getWidth() * u); };
        juce::ColourGradient colours (green.darker (0.15f), r.getX(), isVertical ? r.getBottom() : r.getY(),
                                      red, isVertical ? r.getX() : r.getRight(), r.getY(), false);
        colours.addColour (0.65, green.brighter (0.2f));
        colours.addColour (0.85, amber);
        g.setGradientFill (colours);
        g.fillRoundedRectangle (part (level), 1.5f);
        if (held > 0.02f)
        {
            g.setColour (held > 0.88f ? red : held > 0.7f ? amber : green);
            const auto line = part (held);
            g.fillRect (isVertical ? line.withHeight (2.0f) : line.withLeft (line.getRight() - 2.0f));
        }
        if (clipped)
        {
            g.setColour (red);
            if (isVertical)
                g.fillRect (r.removeFromTop (3.0f));
            else
                g.fillRect (r.removeFromRight (3.0f));
        }
    }

public:
    void clearClip()
    {
        clipL = clipR = false;
        repaint();
    }

    void mouseDown (const juce::MouseEvent&) override { clearClip(); }

private:
    bool isVertical;
    float shownL = 0.0f, shownR = 0.0f;
    float heldL = 0.0f, heldR = 0.0f;
    int ageL = 0, ageR = 0;
    bool clipL = false, clipR = false;
};
}
