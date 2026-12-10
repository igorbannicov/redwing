#pragma once

#include "AppState.h"
#include "Theme.h"

namespace daw
{
// The routing of the whole project as a rack: a module for every track, the master, the sound card's inputs and outputs and the MIDI
// input, each with sockets; a cable joins an output socket to an input one. Drag from an output socket to an input one to patch;
// right click a cable for its menu, right drag across cables to cut them, double click a send to set its level.
class RoutingView : public juce::Component,
                    private Project::Listener
{
public:
    explicit RoutingView (AppState&);
    ~RoutingView() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class Canvas;
    class Holder;

    void structureChanged() override;
    void mixChanged() override;
    void foldersChanged() override;

    AppState& app;
    void layoutCanvas();
    void zoomAt (juce::Point<float> anchor, float factor);

    juce::Viewport viewport;
    float zoom = 1.0f;
    std::unique_ptr<Canvas> canvas;
    std::unique_ptr<Holder> holder;
};
}
