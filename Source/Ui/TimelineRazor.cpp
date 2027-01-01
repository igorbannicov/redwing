#include "Timeline.h"

namespace daw
{
using namespace theme;

int TimelineView::razorTrackAt (int y) const
{
    int found = -1;
    for (int i = 0; i < (int) app.project.tracks.size(); ++i)
        if (app.project.visibleRow (i) >= 0 && (found < 0 || laneTop (i) <= y))
            found = i;
    return found;
}

bool TimelineView::razorMouseDown (const juce::MouseEvent& e)
{
    const auto p = e.getPosition();
    if (p.x <= headerWidth || p.y < lanesTop())
        return false;
    const double t = timeAtX ((float) p.x);
    const int track = belowTracks (p) ? -1 : razorTrackAt (p.y);
    if (e.mods.isLeftButtonDown() && app.hasRazor() && track >= 0 && t >= app.razor.start && t < app.razor.end
        && std::find (app.razor.tracks.begin(), app.razor.tracks.end(), app.project.tracks[(size_t) track]->id) != app.razor.tracks.end())
    {
        drag = Drag::razorMove;
        razorTrack = track;
        razorShift = 0.0;
        razorRows = 0;
        grabTime = t;
        return true;
    }
    if (app.hasRazor())
        app.clearRazor();
    if (track >= 0 && ((e.mods.isRightButtonDown() && e.mods.isAltDown()) || (e.mods.isLeftButtonDown() && app.razorTool)))
    {
        drag = Drag::razorDraw;
        razorTrack = track;
        grabTime = juce::jmax (0.0, snapped (t, false));
        return true;
    }
    return false;
}

void TimelineView::razorMouseDrag (const juce::MouseEvent& e)
{
    const double t = timeAtX ((float) e.x);
    const int track = razorTrackAt (e.y);
    if (track < 0 || razorTrack < 0 || razorTrack >= (int) app.project.tracks.size() || ! e.mouseWasDraggedSinceMouseDown())
        return;
    if (drag == Drag::razorDraw)
    {
        std::vector<juce::Uuid> ids;
        for (int i = juce::jmin (track, razorTrack); i <= juce::jmax (track, razorTrack); ++i)
            if (app.project.visibleRow (i) >= 0)
                ids.push_back (app.project.tracks[(size_t) i]->id);
        // Alt is part of the right button's gesture, so it turns the grid off only for the left button
        app.setRazor (grabTime, juce::jmax (0.0, snapped (t, e.mods.isAltDown() && ! e.mods.isRightButtonDown())), ids);
    }
    else
    {
        const auto start = app.razor.start;
        razorShift = juce::jmax (-start, snapped (start + t - grabTime, e.mods.isAltDown()) - start);
        const int rows = app.project.visibleRow (track) - app.project.visibleRow (razorTrack);
        if (! app.razorTargets (rows).empty())   // else it stays on the last tracks that had room
            razorRows = rows;
    }
    repaint();
}

void TimelineView::razorMouseUp (const juce::MouseEvent& e)
{
    if (drag == Drag::razorMove)
    {
        if (e.mouseWasDraggedSinceMouseDown() && ! app.razorMove (razorShift, app.razorTargets (razorRows), e.mods.isCtrlDown() || e.mods.isCommandDown()) && app.notify)
            app.notify (TRANS ("There is nothing in the area"));
    }
    else if (app.razor.end > app.razor.start)
    {
        if (! app.hasRazor())
            app.clearRazor();
        for (int i = 0, last = razorTrackAt (e.y); i < (int) app.project.tracks.size(); ++i)
            if (app.project.tracks[(size_t) i]->frozen && i >= juce::jmin (last, razorTrack) && i <= juce::jmax (last, razorTrack) && app.notify)
            {
                app.notify (TRANS ("This track is frozen: unfreeze it to edit its clips"));
                break;
            }
    }
    repaint();
}

void TimelineView::paintRazor (juce::Graphics& g)
{
    if (! app.hasRazor())
        return;
    juce::Graphics::ScopedSaveState state (g);
    g.reduceClipRegion (lanesArea());
    const auto area = [&] (const std::vector<juce::Uuid>& ids, double shift, float fill)
    {
        const float x1 = xAtTime (app.razor.start + shift), x2 = xAtTime (app.razor.end + shift);
        for (int i = 0; i < (int) app.project.tracks.size(); ++i)
            if (app.project.visibleRow (i) >= 0 && std::find (ids.begin(), ids.end(), app.project.tracks[(size_t) i]->id) != ids.end())
            {
                const juce::Rectangle<float> r (x1, (float) laneTop (i), x2 - x1, (float) trackHeight (i) - 1.0f);
                g.setColour (orange.withAlpha (fill));
                g.fillRect (r);
                g.setColour (orange);
                g.drawRect (r, 1.5f);
            }
    };
    const bool moving = drag == Drag::razorMove && (std::abs (razorShift) > 1.0e-9 || razorRows != 0);
    area (app.razor.tracks, 0.0, moving ? 0.08f : 0.2f);
    if (moving)
        area (app.razorTargets (razorRows), razorShift, 0.3f);
}
}
