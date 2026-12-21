#include "Editor.h"

TransientShaperEditor::TransientShaperEditor (TransientShaperProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);
    wasDark = soft::dark();
    look.applyColours();

    auto bind = [this] (soft::Knob& k, const char* id)
    {
        addAndMakeVisible (k);
        sliderAttach.push_back (std::make_unique<SA> (proc.apvts, id, k.slider));
        k.slider.setDoubleClickReturnValue (true, juce::String (id) == "mix" ? 1.0 : 0.0);
    };
    bind (attack, "attack"); bind (sustain, "sustain"); bind (output, "output"); bind (mix, "mix");

    speedAttach = std::make_unique<juce::ParameterAttachment> (*proc.apvts.getParameter ("speed"), [this] (float v)
    {
        for (int k = 0; k < 3; ++k)
            speedButtons[k].setToggleState (k == (int) v, juce::dontSendNotification);
    });
    const char* const names[] = { "Fast", "Normal", "Slow" };
    for (int k = 0; k < 3; ++k)
    {
        speedButtons[k].setButtonText (names[k]);
        speedButtons[k].setColour (juce::TextButton::buttonOnColourId, soft::orange);
        speedButtons[k].onClick = [this, k] { speedAttach->setValueAsCompleteGesture ((float) k); };
        addAndMakeVisible (speedButtons[k]);
    }
    speedAttach->sendInitialUpdate();

    clipButton.setClickingTogglesState (true);
    clipButton.setColour (juce::TextButton::buttonOnColourId, soft::orange);
    addAndMakeVisible (clipButton);
    clipAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "clip", clipButton);

    setWantsKeyboardFocus (true);   // keys reach a plugin window only through the component that has the focus
    setSize (680, 500);
    startTimerHz (30);
}

TransientShaperEditor::~TransientShaperEditor() { setLookAndFeel (nullptr); }

// The last 4 seconds: the input level as grey bars, the applied gain as the accent line (0 dB in the middle, +-18 dB)
void TransientShaperEditor::paint (juce::Graphics& g)
{
    soft::paintWindow (g, getWidth(), getHeight(), "TRANSIENT SHAPER", "TS-01", soft::orange);
    soft::screen (g, screenArea, soft::orange);
    soft::card (g, shapeCard, "SHAPE", soft::orange);
    soft::card (g, outputCard, "OUTPUT", soft::orange);

    const auto& pal = soft::pal();
    const auto r = screenArea.reduced (10.0f);
    const int size = ares::Engine::historySize, start = proc.engine.historyPos.load();
    const float step = r.getWidth() / (float) size;
    juce::Path curve;
    for (int i = 0; i < size; ++i)
    {
        const int k = (start + i) % size;
        const float x = r.getX() + step * (float) i;
        const float level = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (proc.engine.peakHistory[k].load()) + 48.0f) / 48.0f);
        g.setColour (pal.inkDim.withAlpha (0.3f));
        g.fillRect (x, r.getBottom() - level * r.getHeight(), step, level * r.getHeight());
        const float y = r.getCentreY() - juce::jlimit (-1.0f, 1.0f, proc.engine.gainHistory[k].load() / 18.0f) * r.getHeight() * 0.5f;
        i == 0 ? curve.startNewSubPath (x, y) : curve.lineTo (x, y);
    }
    g.setColour (pal.groove);
    g.drawHorizontalLine ((int) r.getCentreY(), r.getX(), r.getRight());
    g.setColour (soft::tone (soft::orange));
    g.strokePath (curve, juce::PathStrokeType (2.0f));
    soft::drawSpaced (g, "GAIN", r.withHeight (16.0f), soft::font (12.0f, true), pal.inkDim, 2.4f);
}

void TransientShaperEditor::resized()
{
    screenArea = { 22.0f, 94.0f, (float) getWidth() - 44.0f, 140.0f };

    for (int k = 0; k < 3; ++k)
        speedButtons[k].setBounds (22 + 108 * k, 248, 100, 40);
    clipButton.setBounds (getWidth() - 22 - 126, 248, 126, 40);

    shapeCard = { 22.0f, 302.0f, 311.0f, 180.0f };
    outputCard = { shapeCard.getRight() + 14.0f, 302.0f, 311.0f, 180.0f };

    const int top = 348;
    attack.setBounds (55, top, 100, 126); sustain.setBounds (200, top, 100, 126);
    output.setBounds (380, top, 100, 126); mix.setBounds (525, top, 100, 126);
}

void TransientShaperEditor::timerCallback()
{
    if (soft::dark() != wasDark)
    {
        wasDark = soft::dark();
        look.applyColours();
        sendLookAndFeelChange();
        repaint();
    }
    repaint (screenArea.toNearestInt());
}
