#pragma once

#include "AppState.h"
#include "Knob.h"
#include "Meter.h"
#include "Theme.h"

namespace daw
{
// One channel of the mixer: plugin slots, pan, fader with meter, record/mute/solo. A null track id is the master.
// The pop-up box with the sends of a track (level, pre/post fader, mute, remove)
void showSendsPanel (AppState&, const juce::Uuid& trackId, juce::Rectangle<int> screenArea);

// What a send is, in a few words: "Aux 2 > Reverb", "L > Out 4", "Master"
juce::String describeSend (const Project&, const Send&);

// A button that can be dragged onto another strip to route to it
struct DragButton : juce::TextButton
{
    juce::String payload;   // "send:<track>" or "out:<track>"; empty = not draggable

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (payload.isNotEmpty() && e.getDistanceFromDragStart() > 8)
            if (auto* c = juce::DragAndDropContainer::findParentDragContainerFor (this); c != nullptr && ! c->isDragAndDropActive())
            {
                setState (buttonNormal);
                c->startDragging (payload, this);
                return;
            }
        juce::TextButton::mouseDrag (e);
    }
};

class ChannelStrip : public juce::Component,
                     public juce::DragAndDropTarget
{
public:
    ChannelStrip (AppState&, const juce::Uuid& trackId);

    void refresh();
    int slotCount() const { return (int) slots.size(); }
    void setChainRows (int rows) { if (rows != chainRows) { chainRows = rows; resized(); } }
    void setPeaks (float l, float r) { meter.setPeaks (l, r); }
    void refreshSlotStates();   // a plugin's own Power switch changes without telling the project
    bool isMaster() const { return trackId.isNull(); }

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;   // right-click: MIDI learn for the fader, pan, mute and solo

    // Drag the Sends button onto a strip to send to it, the output button to play through it (onto Master: to the master)
    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override { hover = true; repaint(); }
    void itemDragExit (const SourceDetails&) override { hover = false; repaint(); }
    void itemDropped (const SourceDetails&) override;

    const juce::Uuid trackId;
    static constexpr int stripWidth = 92, slotRows = 6;

private:
    struct SlotButton : DragButton
    {
        std::function<void()> onRightClick;
        void mouseDown (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu() && onRightClick)
                onRightClick();
            else
                DragButton::mouseDown (e);
        }
    };

    Track* track() const { return app.project.findTrack (trackId); }
    juce::Uuid owner() const { return isMaster() ? Project::masterTrackId() : trackId; }   // whose plugin chain the slots show
    void rebuildSlots (const std::vector<PluginSlot>&, juce::Colour);
    void showOutputMenu();
    void showSends();

    AppState& app;
    juce::Label nameLabel, dbLabel;
    std::vector<std::unique_ptr<SlotButton>> slots;
    int chainRows = 0;   // rows of the longest chain in the mixer: every strip keeps that much room, so the faders line up
    juce::TextButton addFx { TRANS ("+ plugin") }, rec { "R" }, mute { "M" }, solo { "S" };
    DragButton outBtn, sendBtn;
    bool hover = false;   // a drag is over the strip
    bool chainFolded = false;   // too short for the plugin list: one button with their number
    juce::Colour chainColour;
    Knob pan;
    FineSlider fader { juce::Slider::LinearVertical, juce::Slider::NoTextBox };
    MeterBar meter { true };
};

class MixerView : public juce::Component,
                  private Project::Listener,
                  private juce::Timer
{
public:
    explicit MixerView (AppState&);
    ~MixerView() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void structureChanged() override;
    void foldersChanged() override { rebuild(); }
    void mixChanged() override;
    void timerCallback() override;
    void rebuild();
    void alignChains();

    AppState& app;
    juce::Viewport viewport;
    juce::Component content;
    std::vector<std::unique_ptr<ChannelStrip>> strips;
    std::unique_ptr<ChannelStrip> master;
};
}
