#pragma once

#include "AppState.h"
#include "Theme.h"

namespace daw
{
// The tempo field: while typing it holds the bare number, all selected, so " BPM" cannot get into what is typed
class BpmSlider : public FineSlider
{
public:
    using FineSlider::FineSlider;

    void lookAndFeelChanged() override
    {
        // see-through in the field; the editor takes the same colour made opaque, so it must not be transparent black
        setColour (textBoxBackgroundColourId, theme::cardTop.withAlpha (0.0f));
        FineSlider::lookAndFeelChanged();   // makes a new text box
        for (auto* child : getChildren())
            if (auto* label = dynamic_cast<juce::Label*> (child))
                label->onEditorShow = [label]
                {
                    auto* editor = label->getCurrentTextEditor();
                    editor->setText (label->getText().upToFirstOccurrenceOf (" ", false, false), false);
                    editor->setColour (juce::TextEditor::highlightedTextColourId, theme::ink);   // white by default
                    editor->selectAll();
                };
    }
};

class TransportBar : public juce::Component,
                     private Project::Listener,
                     private juce::Timer
{
public:
    explicit TransportBar (AppState&);
    ~TransportBar() override;

    IconButton addButton { IconButton::Icon::plus, theme::blue, TRANS ("Add a track or import files") };

    std::function<void (const juce::String&)> onMessage;   // where the messages go (the status line)
    void setMessage (const juce::String&);

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void resized() override;

private:
    void settingsChanged() override { syncButtons(); }
    void timerCallback() override;
    void syncButtons();
    void showTimeSignatureMenu();
    void showBranchMenu();
    void showMetronomeMenu();
    void lookAndFeelChanged() override { bpm.setColour (juce::Slider::textBoxTextColourId, theme::ink); }   // the palette may have changed   // count-in, sound and volume of the click
    bool bpmHeld = false;   // the tempo field is being dragged: it applies on release
    juce::Rectangle<int> resizedTimeBox;

    AppState& app;
    IconButton rewind { IconButton::Icon::rewind, theme::blue, TRANS ("Go to start (Home)") };
    IconButton play { IconButton::Icon::play, theme::green, TRANS ("Play / stop (Space), pause (Enter)") };
    IconButton stop { IconButton::Icon::stop, theme::blue, TRANS ("Stop (press again to go to the start)") };
    IconButton record { IconButton::Icon::record, theme::red, TRANS ("Record on the armed tracks (Ctrl+R)") };
    IconButton loop { IconButton::Icon::loop, theme::blue, TRANS ("Repeat (R); Shift-drag on the ruler sets the region") };
    IconButton punch { IconButton::Icon::punch, theme::red, TRANS ("Punch in/out: record only inside the time selection, the rest plays") };
    IconButton metronome { IconButton::Icon::metronome, theme::amber, TRANS ("Metronome (M)") };
    IconButton razor { IconButton::Icon::razor, theme::orange, TRANS ("Razor: drag over the tracks to mark an area, then move, copy, cut, delete or split just that part (Alt + right drag does it without the button)") };
    IconButton snap { IconButton::Icon::snap, theme::teal, TRANS ("Snap to grid (hold Alt to bypass)") };
    IconButton monitor { IconButton::Icon::monitor, theme::violet, TRANS ("Monitor the input of armed tracks") };
    juce::TextButton tap { "TAP" };   // click it in time with the music: sets the tempo
    std::vector<double> tapTimes;     // seconds of the recent clicks
    juce::TextButton timeSig { "4/4" };
    juce::TextButton branch;   // the project branch you are in; click for the list, a new branch, merge
    juce::ComboBox gridSize;   // the timeline grid, next to the snap button
    juce::ComboBox polyGrid;   // the second time signature, item id = beats * 100 + note value, 1 = off
    BpmSlider bpm { juce::Slider::IncDecButtons, juce::Slider::TextBoxLeft };

    juce::String status;
};
}
