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
