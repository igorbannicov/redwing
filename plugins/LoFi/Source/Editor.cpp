#include "Editor.h"

namespace
{
const char* const typeIds[decay::numTypes] = { "stutter", "reverse", "crush", "stop", "gate" };
const char* const typeLabels[decay::numTypes] = { "Stutter", "Reverse", "Bit crush", "Tape stop", "Gate" };
}

LoFiEditor::LoFiEditor (LoFiProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&look);
    wasDark = soft::dark();
    look.applyColours();

    auto bind = [this] (soft::Knob& k, const char* id)
    {
        addAndMakeVisible (k);
        sliderAttach.push_back (std::make_unique<SA> (proc.apvts, id, k.slider));
    };
    bind (vinyl, "vinyl"); bind (crackle, "crackle"); bind (wow, "wow"); bind (warp, "warp"); bind (tone, "tone");
    bind (glitch, "glitch"); bind (chaos, "chaos"); bind (mix, "mix"); bind (level, "level");
    level.slider.setTextValueSuffix (" dB");

    for (int k = 0; k < decay::numTypes; ++k)
    {
        typeButtons[k].setButtonText (typeLabels[k]);
        typeButtons[k].setClickingTogglesState (true);
        typeButtons[k].setColour (juce::TextButton::buttonOnColourId, soft::pink);
        addAndMakeVisible (typeButtons[k]);
        buttonAttach.push_back (std::make_unique<BA> (proc.apvts, typeIds[k], typeButtons[k]));
    }
    syncButton.setClickingTogglesState (true);
    syncButton.setColour (juce::TextButton::buttonOnColourId, soft::pink);
    addAndMakeVisible (syncButton);
    buttonAttach.push_back (std::make_unique<BA> (proc.apvts, "sync", syncButton));

    rerollButton.setColour (juce::TextButton::buttonOnColourId, soft::pink);
    addAndMakeVisible (rerollButton);
    rerollButton.onClick = [this]
    {
        if (auto* seed = proc.apvts.getParameter ("seed"))
            seed->setValueNotifyingHost (seed->convertTo0to1 ((float) juce::Random::getSystemRandom().nextInt (1000)));
    };

    setWantsKeyboardFocus (true);   // keys reach a plugin window only through the component that has the focus
    setSize (1200, 470);
    startTimerHz (15);
    timerCallback();
}

LoFiEditor::~LoFiEditor() { setLookAndFeel (nullptr); }

void LoFiEditor::paint (juce::Graphics& g)
{
    soft::paintWindow (g, getWidth(), getHeight(), "LO-FI", "LF-01", soft::pink);
    soft::screen (g, screenArea, soft::pink);
    soft::card (g, vinylCard, "WORN RECORD", soft::pink);
    soft::card (g, glitchCard, "GLITCH", soft::pink);
    soft::card (g, outputCard, "OUTPUT", soft::pink);

    const auto& pal = soft::pal();
    const auto inner = screenArea.reduced (18.0f, 0.0f);
    g.setColour (pal.ink);
    g.setFont (soft::font (15.0f, true));
    g.drawText (status, inner.toNearestInt(), juce::Justification::centredLeft, true);
    soft::drawSpaced (g, soft::tr ("SEED ") + juce::String ((int) proc.apvts.getRawParameterValue ("seed")->load()), inner, soft::font (13.0f, true), pal.inkDim, 2.4f,
                      juce::Justification::centredRight);
}

void LoFiEditor::resized()
{
    screenArea = { 22.0f, 92.0f, (float) getWidth() - 44.0f, 50.0f };

    int x = 22;
    for (auto& b : typeButtons)
    {
        b.setBounds (x, 156, 100, 40);
        x += 108;
    }
    syncButton.setBounds (x + 6, 156, 90, 40);
    rerollButton.setBounds (getWidth() - 22 - 126, 156, 126, 40);

    const float top = 214.0f, h = 212.0f, gap = 14.0f;
    vinylCard = { 22.0f, top, 600.0f, h };
    glitchCard = { vinylCard.getRight() + gap, top, 370.0f, h };
    outputCard = { glitchCard.getRight() + gap, top, (float) getWidth() - 22.0f - (glitchCard.getRight() + gap), h };

    const int knobTop = (int) top + 56, knobH = 150, kw = 110;
    auto place = [&] (soft::Knob& k, const juce::Rectangle<float>& card, int index, int count)
    {
        const float slot = (card.getWidth() - 24.0f) / (float) count;
        k.setBounds ((int) (card.getX() + 12.0f + slot * (float) index + (slot - kw) / 2.0f), knobTop, kw, knobH);
    };
    place (vinyl, vinylCard, 0, 5); place (crackle, vinylCard, 1, 5); place (wow, vinylCard, 2, 5); place (warp, vinylCard, 3, 5); place (tone, vinylCard, 4, 5);
    place (glitch, glitchCard, 0, 3); place (chaos, glitchCard, 1, 3); place (mix, glitchCard, 2, 3);
    place (level, outputCard, 0, 1);
}

void LoFiEditor::timerCallback()
{
    if (soft::dark() != wasDark)
    {
        wasDark = soft::dark();
        look.applyColours();
        sendLookAndFeelChange();
    }
    const int count = proc.engine.eventCount.load();
    juce::String s = soft::tr ("Waiting for a glitch");
    if (count > 0)
    {
        const float beats = (float) proc.engine.lastBeats100.load() / 100.0f;
        s = juce::String (proc.engine.active.load() != 0 ? soft::tr ("NOW: ") : soft::tr ("LAST: ")) + soft::tr (decay::kindName (proc.engine.lastKind.load())) + ", "
            + juce::String (beats, 2) + soft::tr (beats == 1.0f ? " beat" : " beats");
    }
    if (proc.engine.warpActive.load() != 0)
        s = soft::tr ("NOW: Slowdown");
    else if (count == 0 && proc.engine.warpCount.load() > 0)
        s = soft::tr ("LAST: Slowdown");
    status = s;
    repaint (screenArea.toNearestInt());
}
