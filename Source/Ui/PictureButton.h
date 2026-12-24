#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace daw
{
// A button with a drawn picture for its face; what it does is told by its tooltip
class PictureButton : public juce::Button
{
public:
    enum Icon { mixer, pianoRoll, routing, keyboard, add, trash, up, down, quantize, humanize, pitch,
                squareSelect, split, timeMove, snap, join, reset, vibrato, tremolo, drift, glide, gain };

    PictureButton (Icon i, const juce::String& tip = {}) : juce::Button ({}), icon (i) { setTooltip (tip); }

    void paintButton (juce::Graphics& g, bool over, bool down_) override
    {
        const bool on = getToggleState();
        getLookAndFeel().drawButtonBackground (g, *this, findColour (on ? juce::TextButton::buttonOnColourId : juce::TextButton::buttonColourId), over, down_);
        const float side = juce::jmin ((float) getWidth(), (float) getHeight()) - 8.0f;
        const auto box = getLocalBounds().toFloat().withSizeKeepingCentre (side, side);
        g.setColour (findColour (on ? juce::TextButton::textColourOnId : juce::TextButton::textColourOffId).withMultipliedAlpha (isEnabled() ? 1.0f : 0.35f));
        g.strokePath (shape(), juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                      juce::AffineTransform::scale (side / 16.0f).translated (box.getX(), box.getY()));
    }

private:
    juce::Path shape() const   // in a square of 16
    {
        juce::Path p;
        auto line = [&p] (float x1, float y1, float x2, float y2) { p.startNewSubPath (x1, y1); p.lineTo (x2, y2); };
        switch (icon)
        {
            case mixer:
                for (int i = 0; i < 3; ++i)
                {
                    const float x = 3.0f + 5.0f * (float) i, y = i == 1 ? 4.0f : 9.0f;
                    line (x, 1.0f, x, 15.0f);
                    p.addRoundedRectangle (x - 1.8f, y, 3.6f, 2.6f, 1.0f);
                }
                break;
            case pianoRoll:
                p.addRoundedRectangle (1.0f, 2.0f, 14.0f, 12.0f, 2.0f);
                line (3.5f, 5.0f, 7.5f, 5.0f);
                line (8.0f, 8.0f, 12.5f, 8.0f);
                line (5.0f, 11.0f, 9.0f, 11.0f);
                break;
            case routing:
                p.addEllipse (1.0f, 2.0f, 4.0f, 4.0f);
                p.addEllipse (11.0f, 10.0f, 4.0f, 4.0f);
                p.startNewSubPath (5.0f, 4.0f);
                p.cubicTo (11.0f, 4.0f, 5.0f, 12.0f, 11.0f, 12.0f);
                break;
            case keyboard:
                p.addRoundedRectangle (1.0f, 3.0f, 14.0f, 10.0f, 1.5f);
                for (float x : { 5.7f, 10.3f })
                {
                    line (x, 8.0f, x, 13.0f);
                    p.addRectangle (x - 1.0f, 3.0f, 2.0f, 5.0f);
                }
                break;
            case pitch:
                for (int i = 0; i < 3; ++i)
                    p.addRoundedRectangle (1.5f + 4.0f * (float) i, 9.0f - 3.0f * (float) (i == 1 ? 2 : i == 2 ? 1 : 0), 4.0f, 2.6f, 1.0f);
                break;
            case add:
                line (8.0f, 2.0f, 8.0f, 14.0f);
                line (2.0f, 8.0f, 14.0f, 8.0f);
                break;
            case trash:
                line (2.0f, 4.0f, 14.0f, 4.0f);
                line (6.0f, 2.0f, 10.0f, 2.0f);
                p.startNewSubPath (3.5f, 4.0f);
                p.lineTo (4.5f, 14.5f);
                p.lineTo (11.5f, 14.5f);
                p.lineTo (12.5f, 4.0f);
                break;
            case up:
            case down:
            {
                const float tip = icon == up ? 5.0f : 11.0f, foot = 16.0f - tip;
                p.startNewSubPath (3.0f, foot);
                p.lineTo (8.0f, tip);
                p.lineTo (13.0f, foot);
                break;
            }
            case quantize:
            case snap:       // a magnet: notes are pulled to the grid
                p.startNewSubPath (3.0f, 2.0f);
                p.lineTo (3.0f, 9.0f);
                p.cubicTo (3.0f, 16.0f, 13.0f, 16.0f, 13.0f, 9.0f);
                p.lineTo (13.0f, 2.0f);
                line (1.5f, 5.0f, 4.5f, 5.0f);
                line (11.5f, 5.0f, 14.5f, 5.0f);
                break;
            case humanize:   // a loose wavy line
                p.startNewSubPath (1.0f, 9.0f);
                p.cubicTo (4.0f, 1.0f, 6.0f, 15.0f, 9.0f, 8.0f);
                p.cubicTo (11.0f, 3.0f, 13.0f, 12.0f, 15.0f, 6.0f);
                break;
            case squareSelect:   // an arrow pointer
                p.startNewSubPath (3.0f, 1.5f);
                p.lineTo (3.0f, 12.5f);
                p.lineTo (6.0f, 9.5f);
                p.lineTo (8.5f, 14.5f);
                p.lineTo (10.5f, 13.5f);
                p.lineTo (8.0f, 8.5f);
                p.lineTo (12.0f, 8.5f);
                p.closeSubPath();
                break;
            case split:      // a cut line with an arrow to each side
                line (8.0f, 1.0f, 8.0f, 15.0f);
                p.startNewSubPath (5.0f, 5.5f); p.lineTo (2.0f, 8.0f); p.lineTo (5.0f, 10.5f);
                p.startNewSubPath (11.0f, 5.5f); p.lineTo (14.0f, 8.0f); p.lineTo (11.0f, 10.5f);
                break;
            case timeMove:   // an arrow both ways
                line (2.0f, 8.0f, 14.0f, 8.0f);
                p.startNewSubPath (5.0f, 5.0f); p.lineTo (2.0f, 8.0f); p.lineTo (5.0f, 11.0f);
                p.startNewSubPath (11.0f, 5.0f); p.lineTo (14.0f, 8.0f); p.lineTo (11.0f, 11.0f);
                break;
            case join:       // two bars and a bridge
                p.addRoundedRectangle (1.0f, 4.5f, 5.5f, 7.0f, 1.5f);
                p.addRoundedRectangle (9.5f, 4.5f, 5.5f, 7.0f, 1.5f);
                line (6.5f, 8.0f, 9.5f, 8.0f);
                break;
            case reset:      // a circular arrow
                p.addCentredArc (8.0f, 8.0f, 5.5f, 5.5f, 0.0f, 0.9f, 5.6f, true);
                p.startNewSubPath (4.4f, 0.8f); p.lineTo (4.4f, 3.8f); p.lineTo (7.4f, 3.8f);
                break;
            case vibrato:    // a regular wave
                p.startNewSubPath (1.0f, 8.0f);
                p.cubicTo (2.0f, 2.0f, 4.0f, 2.0f, 5.0f, 8.0f);
                p.cubicTo (6.0f, 14.0f, 8.0f, 14.0f, 9.0f, 8.0f);
                p.cubicTo (10.0f, 2.0f, 12.0f, 2.0f, 13.0f, 8.0f);
                p.lineTo (15.0f, 11.0f);
                break;
            case tremolo:    // bars that swell and fade
                for (int i = 0; i < 5; ++i)
                {
                    const float x = 2.0f + 3.0f * (float) i, h = (i == 2 ? 6.0f : i == 1 || i == 3 ? 3.5f : 1.5f);
                    line (x, 8.0f - h, x, 8.0f + h);
                }
                break;
            case drift:      // a wobbling line that leans away
                p.startNewSubPath (1.0f, 4.0f);
                p.cubicTo (3.0f, 2.0f, 4.0f, 8.0f, 7.0f, 7.0f);
                p.cubicTo (9.0f, 6.5f, 10.0f, 12.0f, 15.0f, 12.0f);
                break;
            case glide:      // a slide from one pitch to another
                p.startNewSubPath (1.0f, 12.0f);
                p.lineTo (4.0f, 12.0f);
                p.cubicTo (8.0f, 12.0f, 8.0f, 4.0f, 12.0f, 4.0f);
                p.lineTo (15.0f, 4.0f);
                break;
            case gain:       // a speaker with a wave
                p.startNewSubPath (2.0f, 6.0f);
                p.lineTo (5.0f, 6.0f); p.lineTo (9.0f, 3.0f); p.lineTo (9.0f, 13.0f); p.lineTo (5.0f, 10.0f); p.lineTo (2.0f, 10.0f);
                p.closeSubPath();
                p.addCentredArc (9.0f, 8.0f, 4.5f, 4.5f, 0.0f, 0.9f, 2.2f, true);
                break;
        }
        return p;
    }

    const Icon icon;
};
}
