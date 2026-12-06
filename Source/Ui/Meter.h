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
        step (shownL, l, clipL);
        step (shownR, r, clipR);
        if (shownL != oldL || shownR != oldR || clipL != oldClipL || clipR != oldClipR)   // a silent meter does not repaint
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
            bar (g, bars.removeFromLeft (half).reduced (0.5f, 0.0f), shownL, clipL);
            bar (g, bars.reduced (0.5f, 0.0f), shownR, clipR);
        }
        else
        {
            const float half = bars.getHeight() * 0.5f;
            bar (g, bars.removeFromTop (half).reduced (0.0f, 0.5f), shownL, clipL);
            bar (g, bars.reduced (0.0f, 0.5f), shownR, clipR);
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

    void bar (juce::Graphics& g, juce::Rectangle<float> r, float level, bool clipped) const
    {
        using namespace theme;
        auto lit = isVertical ? r.withTop (r.getBottom() - r.getHeight() * level) : r.withWidth (r.getWidth() * level);
        const auto top = level > 0.88f ? red : level > 0.7f ? amber : green;
        g.setColour (top);
        g.fillRoundedRectangle (lit, 1.5f);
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
    bool clipL = false, clipR = false;
};
}
