#pragma once

#include "FxPlugin.h"
#include "Ui/Controls.h"
#include "Lang.h"
#include "HostKey.h"

// Builds an effect's editor: the background with the header (and whatever else a plugin paints on it), knobs on the
// effect's parameters, the power switch, the signal graph. Used by each plugin's buildUi().
class FxBackground;

// The plugin's window: a JUCE editor that owns its controls and redraws the ones that changed
class FxEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit FxEditor (FxPlugin&);
    ~FxEditor() override { stopTimer(); }
    bool keyPressed (const juce::KeyPress& k) override { return forwardKeyToHost (k); }

    // A plugin with several layouts changes the window's size (the background goes along)
    void setWindow (int width, int height)
    {
        static_cast<CControl&> (*controls.front()).SetTargetAndDrawRECTs ({ 0.0f, 0.0f, (float) width, (float) height });
        setSize (width, height);
    }

    template <typename T>
    T& own (T* control)
    {
        controls.emplace_back (control);
        addAndMakeVisible (control);
        return *control;
    }

    FxPlugin& plug;

private:
    void timerCallback() override { CControl::pollTree (*this); }

    std::vector<std::unique_ptr<juce::Component>> controls;
    juce::TooltipWindow tooltips { this, 400 };
};

class FxUi
{
public:
    explicit FxUi (FxEditor& e);

    FxPlugin& plug;
    FxEditor& editor;
    Effect& fx;
    Color accent = Hud::orange;   // the effect's colour (from its name), as in the main window

    Box bounds() const { return { 0, 0, (float) editor.getWidth(), (float) editor.getHeight() }; }

    // The header: name and code (as the hardware-style plate shows them)
    void header (const Box& area, std::string title, std::string code);
    // Extra drawing on the background (frames, captions)
    void paint (std::function<void (Canvas&)> f);

    ParamHooks hooks (int param, double resetValue);
    Knob& knob (int param, std::string label, const Box& r, double resetValue);
    Fader& fader (int param, const Box& r, double resetValue);
    PowerButton& power (int param, const Box& r, std::string caption = "POWER");
    ScopeView& scope (const Box& r);

    template <typename T>
    T& add (T* control, const Box& r)
    {
        control->SetTargetAndDrawRECTs (r.r());
        return editor.own (control);
    }

    // Value text as the knob popups show it: the number and the unit
    std::string valueText (int param) const;

private:
    FxBackground* background = nullptr;
};
