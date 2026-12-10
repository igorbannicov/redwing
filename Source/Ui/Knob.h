#pragma once

#include "Theme.h"

namespace daw
{
// A rotary knob: drag to change, double-click to reset to the default, a single click (without dragging) opens a small box to
// type the value.
class Knob : public FineSlider,
             private juce::Timer
{
public:
    Knob()
    {
        setSliderStyle (juce::Slider::RotaryVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    }

    // -1 (left) .. +1 (right), shown as L 30 / C / R 30, centre is the default
    void setPanMode()
    {
        setRange (-1.0, 1.0, 0.01);
        setDoubleClickReturnValue (true, 0.0);
        getProperties().set ("bipolar", true);
        setColour (juce::Slider::rotarySliderFillColourId, theme::orange);
        format = [] (double v)
        {
            const int percent = (int) std::round (std::abs (v) * 100.0);
            return percent == 0 ? juce::String ("C") : juce::String (v < 0 ? "L " : "R ") + juce::String (percent);
        };
        parse = [] (const juce::String& text, double& out)
        {
            auto t = text.trim().toUpperCase();
            if (t.isEmpty())
                return false;
            double sign = 1.0;
            if (t.startsWith ("L")) { sign = -1.0; t = t.substring (1); }
            else if (t.startsWith ("R")) { t = t.substring (1); }
            else if (t == "C") { out = 0.0; return true; }
            if (t.trim().isEmpty() || ! t.containsAnyOf ("0123456789"))
                return false;
            out = juce::jlimit (-1.0, 1.0, sign * t.getDoubleValue() / 100.0);
            return true;
        };
        setTooltip (TRANS ("Pan: drag to change, click to type a value, double-click to centre"));
    }

    std::function<juce::String (double)> format;
    std::function<bool (const juce::String&, double&)> parse;

    void mouseDown (const juce::MouseEvent& e) override
    {
        stopTimer();
        juce::Slider::mouseDown (e);
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        juce::Slider::mouseUp (e);
        if (! e.mouseWasDraggedSinceMouseDown() && ! e.mods.isPopupMenu() && format)
            startTimer (juce::MouseEvent::getDoubleClickTimeout() + 40);   // wait: it may be the first half of a double-click
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        stopTimer();
        juce::Slider::mouseDoubleClick (e);
    }

private:
    class ValueBox : public juce::Component
    {
    public:
        ValueBox (Knob& k) : knob (&k)
        {
            edit.setText (k.format (k.getValue()), false);
            edit.setJustification (juce::Justification::centred);
            edit.setFont (theme::mono (16.0f, true));
            edit.onReturnKey = [this] { apply(); };
            edit.onEscapeKey = [this] { close(); };
            addAndMakeVisible (edit);
            setSize (96, 34);
        }

        void resized() override { edit.setBounds (getLocalBounds().reduced (4)); }

        void parentHierarchyChanged() override
        {
            if (getParentComponent() != nullptr)
            {
                edit.grabKeyboardFocus();
                edit.selectAll();
            }
        }

    private:
        void apply()
        {
            double v = 0.0;
            if (knob != nullptr && knob->parse (edit.getText(), v))
                knob->setValue (v, juce::sendNotificationSync);
            close();
        }

        void close()
        {
            if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
                box->dismiss();
        }

        juce::TextEditor edit;
        juce::Component::SafePointer<Knob> knob;
    };

    void timerCallback() override
    {
        stopTimer();
        if (isShowing())
            juce::CallOutBox::launchAsynchronously (std::make_unique<ValueBox> (*this), getScreenBounds(), nullptr);
    }
};
}
