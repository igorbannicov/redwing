#pragma once

#include "AppState.h"
#include "Theme.h"
#include <juce_audio_utils/juce_audio_utils.h>

namespace daw
{
// A MIDI keyboard on screen. It plays (and records) into the armed MIDI tracks; with none armed, into the selected track
class KeyboardPanel : public juce::Component,
                      private juce::MidiKeyboardState::Listener,
                      private juce::Timer
{
public:
    explicit KeyboardPanel (AppState& a) : app (a)
    {
        keys.clearKeyMappings();   // the computer keys stay with the shortcuts
        keys.setWantsKeyboardFocus (false);
        keys.setLowestVisibleKey (0);
        state.addListener (this);
        target.setFont (theme::font (12.0f));
        addAndMakeVisible (target);
        addAndMakeVisible (keys);
        startTimerHz (4);
    }

    ~KeyboardPanel() override { state.removeListener (this); }

    void paint (juce::Graphics& g) override { theme::body (g, getLocalBounds()); }

    // All 128 notes (75 white keys) always fill the width; the keys grow with it, and the panel is as tall as they are
    static constexpr int whiteKeys = 75, margin = 4, titleHeight = 18;
    static int keyHeightFor (int panelWidth) { return juce::jlimit (60, 220, (int) ((float) (panelWidth - 2 * margin) / (float) whiteKeys * 6.5f)); }
    static int heightFor (int panelWidth) { return 2 * margin + titleHeight + keyHeightFor (panelWidth); }

    void resized() override
    {
        auto r = getLocalBounds().reduced (margin);
        target.setBounds (r.removeFromTop (titleHeight));
        keys.setKeyWidth ((float) r.getWidth() / (float) whiteKeys);
        keys.setBounds (r.withHeight (juce::jmin (r.getHeight(), keyHeightFor (getWidth()))));
    }

    void visibilityChanged() override
    {
        if (! isVisible())
            state.allNotesOff (0);
    }

private:
    bool armed() const
    {
        return std::any_of (app.project.tracks.begin(), app.project.tracks.end(),
                            [] (auto& t) { return t->armed && t->input == Track::Input::midi; });
    }

    void handleNoteOn (juce::MidiKeyboardState*, int, int note, float velocity) override
    {
        noteTarget[(size_t) note] = armed() ? juce::Uuid::null() : app.selectedTrack;
        send (note, juce::MidiMessage::noteOn (1, note, velocity));
    }

    void handleNoteOff (juce::MidiKeyboardState*, int, int note, float) override { send (note, juce::MidiMessage::noteOff (1, note)); }

    void send (int note, juce::MidiMessage m)
    {
        const auto& track = noteTarget[(size_t) note];   // the note ends where it began
        m.setTimeStamp (juce::Time::getMillisecondCounterHiRes() * 0.001);
        if (track.isNull())
            app.engine->handleIncomingMidiMessage (nullptr, m);
        else
            app.engine->sendLiveMidi (track, m);
    }

    void timerCallback() override
    {
        if (! isShowing())
            return;
        const auto* t = app.project.findTrack (app.selectedTrack);
        target.setText (armed() ? TRANS ("Plays the armed MIDI tracks")
                        : t != nullptr ? TRANS ("Plays: ") + t->name : TRANS ("Select a track with an instrument"),
                        juce::dontSendNotification);
    }

    AppState& app;
    juce::MidiKeyboardState state;
    juce::MidiKeyboardComponent keys { state, juce::MidiKeyboardComponent::horizontalKeyboard };
    juce::Label target;
    std::array<juce::Uuid, 128> noteTarget {};
};
}
