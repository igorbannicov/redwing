#include "Timeline.h"

// Take lanes: the other takes of the clips of a track, shown under it. Pick one to play, or pick one for a part (comping).
namespace daw
{
using namespace theme;

int TimelineView::takeLaneCount (const Track& t) const
{
    if (! t.takeLanes)
        return 0;
    size_t most = 0;
    for (auto& c : t.clips)
        most = juce::jmax (most, c.takes.size());
    return (int) most;
}

int TimelineView::takeLanesTop (int index) const
{
    int y = laneTop (index) + trackHeight (index);
    for (auto& e : app.project.tracks[(size_t) index]->envelopes)
        if (e.shown)
            y += envHeightOf (e);
    return y;
}

void TimelineView::paintTakeLanes (juce::Graphics& g, int index)
{
    auto& t = *app.project.tracks[(size_t) index];
    const int n = takeLaneCount (t);
    const auto lanes = lanesArea();
    int y = takeLanesTop (index);
    for (int k = 0; k < n; ++k, y += envHeight())
    {
        if (y + envHeight() < lanes.getY() || y > lanes.getBottom())
            continue;
        g.setColour (grey (t.colour).withAlpha (0.07f));
        g.fillRect (lanes.getX(), y, lanes.getWidth(), envHeight());
        g.setColour (groove.withAlpha (0.7f));
        g.fillRect (lanes.getX(), y + envHeight() - 1, lanes.getWidth(), 1);
        for (auto& c : t.clips)
        {
            if ((int) c.takes.size() <= k || c.type != Clip::Type::audio)
                continue;
            const auto& take = c.takes[(size_t) k];
            const float x1 = xAtTime (c.start), x2 = xAtTime (c.end());
            if (x2 < (float) lanes.getX() || x1 > (float) lanes.getRight())
                continue;
            const juce::Rectangle<float> r (x1, (float) y + 2.0f, juce::jmax (2.0f, x2 - x1), (float) envHeight() - 4.0f);
            g.setColour (grey (t.colour).withAlpha (0.18f));
            g.fillRect (r);
            auto m = app.media.get (take.file);
            if (m->ready)
            {
                juce::Graphics::ScopedSaveState s (g);
                g.reduceClipRegion (r.toNearestInt().getIntersection (lanes));
                const float xa = juce::jmax (r.getX(), (float) lanes.getX()), xb = juce::jmin (r.getRight(), (float) lanes.getRight());
                if (xb > xa)
                {
                    g.setColour ((dark ? grey (t.colour).brighter (0.5f) : grey (t.colour).darker (0.55f)).withAlpha (0.85f));
                    m->draw (g, juce::Rectangle<float> (xa, r.getY() + 1.0f, xb - xa, r.getHeight() - 2.0f).toNearestInt(),
                             (take.offset + (timeAtX (xa) - c.start)) * m->rate, (take.offset + (timeAtX (xb) - c.start)) * m->rate, juce::jmin (c.gain, 8.0f));
                }
            }
            g.setColour (grey (t.colour).darker (0.2f).withAlpha (0.7f));
            g.drawRect (r, 1.0f);
        }
    }
    if (app.hasTimeSelection() && n > 0)   // the part that a pick will take
    {
        const float xa = xAtTime (app.selStart), xb = xAtTime (app.selEnd);
        g.setColour (blue.withAlpha (0.12f));
        g.fillRect (xa, (float) takeLanesTop (index), xb - xa, (float) (n * envHeight()));
    }
}

void TimelineView::paintTakeLaneLabels (juce::Graphics& g, int index)
{
    auto& t = *app.project.tracks[(size_t) index];
    const int n = takeLaneCount (t);
    int y = takeLanesTop (index);
    for (int k = 0; k < n; ++k, y += envHeight())
    {
        g.setColour (grey (t.colour).withAlpha (0.08f));
        g.fillRect (0, y, headerWidth, envHeight());
        g.setColour (grey (t.colour));
        g.fillRect (2, y, 3, envHeight());
        g.setColour (groove.withAlpha (0.7f));
        g.fillRect (0, y + envHeight() - 1, headerWidth, 1);
        g.setColour (ink);
        g.setFont (font (11.5f, true));
        g.drawText (TRANS ("Take ") + juce::String (k + 2), 12, y + 2, headerWidth - 20, 16, juce::Justification::centredLeft, false);
        g.setColour (inkDim);
        g.setFont (font (10.0f));
        g.drawText (TRANS ("drag along: use part, up/down: move"), 12, y + 17, headerWidth - 20, 13, juce::Justification::centredLeft, false);
    }
}

bool TimelineView::takeLaneAt (juce::Point<int> p, int& trackIndex, int& lane, Clip*& clip) const
{
    if (p.y < lanesTop())
        return false;
    for (int i = 0; i < (int) app.project.tracks.size(); ++i)
    {
        if (app.project.visibleRow (i) < 0)
            continue;
        auto& t = *app.project.tracks[(size_t) i];
        const int n = takeLaneCount (t);
        const int top = takeLanesTop (i);
        if (n > 0 && p.y >= top && p.y < top + n * envHeight())
        {
            trackIndex = i;
            lane = (p.y - top) / envHeight();
            clip = nullptr;
            for (auto& c : app.project.tracks[(size_t) i]->clips)
                if (timeAtX ((float) p.x) >= c.start && timeAtX ((float) p.x) < c.end() && (int) c.takes.size() > lane)
                    clip = &c;
            return true;
        }
    }
    return false;
}

void TimelineView::takeMouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() <= 4)
        return;
    int ti = 0, lane = 0;
    Clip* under = nullptr;
    Track* owner = nullptr;
    app.project.findClip (swipeClip, &owner);
    // up or down out of its lane: the take itself is being dragged
    if (! takeCarried && std::abs (e.getDistanceFromDragStartY()) > 8
        && ! (takeLaneAt (e.getPosition(), ti, lane, under) && app.project.tracks[(size_t) ti].get() == owner && lane == swipeLane))
    {
        takeCarried = true;
        app.selStart = app.selEnd = 0.0;
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        repaint();
    }
    if (takeCarried)
        return;
    const double a = snapped (juce::jmax (0.0, grabTime), e.mods.isAltDown()), b = snapped (juce::jmax (0.0, timeAtX ((float) e.x)), e.mods.isAltDown());
    app.selStart = juce::jmin (a, b);   // shown as the time selection while swiping
    app.selEnd = juce::jmax (a, b);
    repaint();
}

void TimelineView::takeMouseUp (const juce::MouseEvent& e)
{
    const auto clipId = swipeClip;
    const int lane = swipeLane;
    if (takeCarried)
    {
        setMouseCursor (juce::MouseCursor::NormalCursor);
        int ti = 0, other = 0;
        Clip* under = nullptr;
        if (takeLaneAt (e.getPosition(), ti, other, under))
        {
            if (under != nullptr && under->id == clipId)
                app.swapTakes (clipId, lane, other);
        }
        else if (const int idx = trackIndexAt (e.y); idx >= 0 && e.x >= headerWidth)
        {
            Track* owner = nullptr;
            if (auto* c = app.project.findClip (clipId, &owner))
            {
                const double at = juce::jmax (0.0, snapped (c->start + timeAtX ((float) e.x) - grabTime, e.mods.isAltDown()));
                auto& target = *app.project.tracks[(size_t) idx];
                if (&target == owner && timeAtX ((float) e.x) >= c->start && timeAtX ((float) e.x) < c->end())
                    app.useTake (clipId, lane);   // dropped onto its own clip: it plays
                else
                    app.moveTake (clipId, lane, target.id, at);
            }
        }
    }
    else if (e.getDistanceFromDragStart() > 4 && app.hasTimeSelection())
    {
        const double from = app.selStart, to = app.selEnd;
        app.selStart = app.selEnd = 0.0;
        app.useTakeForRange (clipId, lane, from, to);
    }
    else
        app.useTake (clipId, lane);
    repaint();
}

bool TimelineView::takeMouseDown (const juce::MouseEvent& e)
{
    int ti = 0, lane = 0;
    Clip* clip = nullptr;
    if (! takeLaneAt (e.getPosition(), ti, lane, clip))
        return false;
    app.selectTrack (app.project.tracks[(size_t) ti]->id);
    if (clip == nullptr || e.x < headerWidth)
        return true;
    const auto clipId = clip->id;
    if (! e.mods.isPopupMenu())
    {
        if (app.hasTimeSelection() && e.mods.isShiftDown())
            app.useTakeForRange (clipId, lane, app.selStart, app.selEnd);
        else
        {
            // a click plays the whole take, a drag takes the part under it (swipe comping); decided when the mouse is let go
            drag = Drag::takeSwipe;
            takeCarried = false;
            swipeClip = clipId;
            swipeLane = lane;
            grabTime = timeAtX ((float) e.x);
        }
        return true;
    }
    juce::PopupMenu menu;
    menu.addItem (1, TRANS ("Play this take"));
    menu.addItem (2, TRANS ("Use this take for the time selection (Shift-click)"), app.hasTimeSelection());
    menu.addItem (4, TRANS ("Render as a new take"));
    menu.addItem (3, TRANS ("Delete this take"));
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ e.getScreenX(), e.getScreenY(), 1, 1 }),
                        [this, safe = juce::Component::SafePointer<TimelineView> (this), clipId, lane] (int r)
    {
        if (safe == nullptr)
            return;
        if (r == 1)
            app.useTake (clipId, lane);
        else if (r == 2)
            app.useTakeForRange (clipId, lane, app.selStart, app.selEnd);
        else if (r == 4)
            app.renderAsNewTake (clipId, lane);
        else if (r == 3)
            if (auto* c = app.project.findClip (clipId); c != nullptr && lane < (int) c->takes.size())
            {
                app.project.checkpoint();
                c->takes.erase (c->takes.begin() + lane);
                app.project.sendClips();
            }
    });
    return true;
}
}
