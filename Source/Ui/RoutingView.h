#pragma once

#include "AppState.h"
#include "Theme.h"

namespace daw
{
// The routing of the whole project as a graph: a box for every track, the master and the device output pairs; a wire for every
// output and send. Drag from a box's output dot (filled) to set where it plays, from its send dot (hollow) to add a send.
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
