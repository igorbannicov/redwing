#include "Timeline.h"

// The automation lanes under a track: drawing, and editing the points with the mouse
namespace daw
{
using namespace theme;

namespace
{
constexpr int pointSize = 7;
}

bool TimelineView::envLaneAt (juce::Point<int> p, EnvLane& out) const
{
    if (p.y < lanesTop())
        return false;
    int top = lanesTop() - scrollY;
    for (int i = 0; i < (int) app.project.tracks.size(); ++i)
    {
        if (app.project.visibleRow (i) < 0)
            continue;
        int y = top + trackHeight (i);
        auto& envs = app.project.tracks[(size_t) i]->envelopes;
        for (int k = 0; k < (int) envs.size(); ++k)
            if (envs[(size_t) k].shown)
            {
                if (p.y >= y && p.y < y + envHeightOf (envs[(size_t) k]))
                {
                    out = { i, k, { 0, y, getWidth() - barSize, envHeightOf (envs[(size_t) k]) } };
                    return true;
                }
                y += envHeightOf (envs[(size_t) k]);
            }
        top += blockHeight (i);
    }
    return false;
}

bool TimelineView::envEdgeAt (juce::Point<int> p, EnvLane& out) const
{
    for (int dy : { 0, -3, 3 })   // the edge is a few pixels either side of the line
    {
        EnvLane lane;
        if (envLaneAt ({ p.x, p.y + dy }, lane) && std::abs (p.y - lane.area.getBottom()) <= 3)
        {
            out = lane;
            return true;
        }
    }
    return false;
}

bool TimelineView::envLaneOf (const juce::Uuid& trackId, const juce::Uuid& envId, EnvLane& out) const
{
    for (int i = 0; i < (int) app.project.tracks.size(); ++i)
    {
        auto& t = *app.project.tracks[(size_t) i];
        if (t.id != trackId)
            continue;
        int y = laneTop (i) + trackHeight (i);
        for (int k = 0; k < (int) t.envelopes.size(); ++k)
            if (t.envelopes[(size_t) k].shown)
            {
                if (t.envelopes[(size_t) k].id == envId)
                {
                    out = { i, k, { 0, y, getWidth() - barSize, envHeightOf (t.envelopes[(size_t) k]) } };
                    return true;
                }
                y += envHeightOf (t.envelopes[(size_t) k]);
            }
    }
    return false;
}

float TimelineView::envY (const Envelope& e, double value, const juce::Rectangle<int>& lane) const
{
    const float f = (float) ((value - e.minValue()) / (e.maxValue() - e.minValue()));
    return (float) lane.getBottom() - 4.0f - juce::jlimit (0.0f, 1.0f, f) * (float) (lane.getHeight() - 8);
}

double TimelineView::envValueAt (const Envelope& e, int y, const juce::Rectangle<int>& lane) const
{
    const double f = juce::jlimit (0.0, 1.0, (double) ((float) lane.getBottom() - 4.0f - (float) y) / (double) juce::jmax (1, lane.getHeight() - 8));
    double v = e.minValue() + f * (e.maxValue() - e.minValue());
    if (e.target == "mute")
        v = v > 0.5 ? 1.0 : 0.0;
    return v;
}

int TimelineView::hitEnvPoint (const Envelope& e, const juce::Rectangle<int>& lane, juce::Point<int> p) const
{
    for (int i = (int) e.points.size() - 1; i >= 0; --i)
        if (std::abs (xAtTime (e.points[(size_t) i].time) - (float) p.x) <= 5.0f && std::abs (envY (e, e.points[(size_t) i].value, lane) - (float) p.y) <= 6.0f)
            return i;
    return -1;
}

juce::String TimelineView::envText (const Track&, const Envelope& e, double v) const
{
    if (e.target == "volume")
        return v <= -59.5 ? juce::String ("-inf") : juce::String (v, 1) + TRANS (" dB");
    if (e.target == "pan")
        return std::abs (v) < 0.005 ? juce::String ("C") : (v < 0.0 ? "L" : "R") + juce::String ((int) std::round (std::abs (v) * 100.0));
    if (e.target == "mute")
        return v > 0.5 ? TRANS ("Muted") : TRANS ("On");
    const auto parts = juce::StringArray::fromTokens (e.target, ":", "");
    if (parts.size() == 3)
        if (auto* instance = app.engine->getPluginInstance (juce::Uuid (parts[0 + 1])))
        {
            auto& params = instance->getParameters();
            if (const int index = parts[2].getIntValue(); index >= 0 && index < params.size())
                return params[index]->getText ((float) v, 14) + " " + params[index]->getLabel();
        }
    return juce::String (v, 2);
}

void TimelineView::paintEnvelopeLane (juce::Graphics& g, const Track& t, const Envelope& e, const juce::Rectangle<int>& lane)
{
    const auto lanes = lanesArea();
    if (lane.getBottom() < lanes.getY() || lane.getY() > lanes.getBottom())
        return;
    const int x0 = headerWidth, x1 = lane.getRight();
    g.setColour (grey (t.colour).withAlpha (0.1f));
    g.fillRect (x0, lane.getY(), x1 - x0, lane.getHeight());
    g.setColour (groove.withAlpha (0.7f));
    g.fillRect (x0, lane.getBottom() - 1, x1 - x0, 1);

    if (e.target == "volume" || e.target == "pan")   // the unity line
    {
        g.setColour (ink.withAlpha (0.18f));
        g.fillRect ((float) x0, envY (e, 0.0, lane), (float) (x1 - x0), 1.0f);
    }

    if (e.points.empty())
    {
        g.setColour (inkDim);
        g.setFont (font (11.0f));
        g.drawText (TRANS ("Double-click to add a point"), x0 + 8, lane.getY(), 300, lane.getHeight(), juce::Justification::centredLeft, false);
        return;
    }

    juce::Path curve;
    bool first = true;
    for (int x = juce::jmax (x0, lanes.getX()); x <= juce::jmin (x1, lanes.getRight()); x += 2)
    {
        const float y = envY (e, e.valueAt (timeAtX ((float) x)), lane);
        if (first)
            curve.startNewSubPath ((float) x, y);
        else
            curve.lineTo ((float) x, y);
        first = false;
    }
    g.setColour (dark ? grey (t.colour).brighter (0.5f) : grey (t.colour).darker (0.5f));
    g.strokePath (curve, juce::PathStrokeType (1.5f));

    for (size_t i = 0; i < e.points.size(); ++i)
    {
        const float x = xAtTime (e.points[i].time), y = envY (e, e.points[i].value, lane);
        if (x < (float) x0 - 6.0f || x > (float) x1 + 6.0f)
            continue;
        const bool dragged = drag == Drag::envPoint && envId == e.id && envPoint == (int) i;
        g.setColour (dragged ? orange : dark ? grey (t.colour).brighter (0.7f) : grey (t.colour).darker (0.7f));
        g.fillRect (x - pointSize * 0.5f, y - pointSize * 0.5f, (float) pointSize, (float) pointSize);
        g.setColour (cardTop);
        g.drawRect (x - pointSize * 0.5f, y - pointSize * 0.5f, (float) pointSize, (float) pointSize, 1.0f);
        if (dragged)
        {
            g.setColour (ink);
            g.setFont (mono (11.0f, true));
            g.drawText (envText (t, e, e.points[i].value), (int) x + 8, (int) y - 16, 120, 14, juce::Justification::centredLeft, false);
        }
    }
}

void TimelineView::paintEnvelopeLabel (juce::Graphics& g, const Track& t, const Envelope& e, const juce::Rectangle<int>& lane)
{
    g.setColour (grey (t.colour).withAlpha (0.12f));
    g.fillRect (lane);
    g.setColour (grey (t.colour));
    g.fillRect (lane.getX() + 2, lane.getY(), 3, lane.getHeight());
    g.setColour (groove.withAlpha (0.7f));
    g.fillRect (lane.getX(), lane.getBottom() - 1, lane.getWidth(), 1);
    g.setColour (ink);
    g.setFont (font (11.5f, true));
    g.drawText (e.name.isNotEmpty() ? e.name : e.target, lane.getX() + 12, lane.getY() + 2, lane.getWidth() - 20, 16, juce::Justification::centredLeft, true);
    if (t.autoMode != 0)
    {
        const juce::String names[] { "", TRANS ("Read"), TRANS ("Touch"), TRANS ("Latch"), TRANS ("Write") };
        g.setColour (t.autoMode >= 2 ? red : inkDim);
        g.setFont (mono (10.0f, true));
        g.drawText (names[t.autoMode], lane.getRight() - 52, lane.getY() + 3, 48, 12, juce::Justification::centredRight, false);
    }
    if (lane.getHeight() >= 34)
    {
        g.setColour (inkDim);
        g.setFont (mono (11.0f, true));
        g.drawText (envText (t, e, e.valueAt (playhead())), lane.getX() + 12, lane.getY() + 18, lane.getWidth() - 20, 14, juce::Justification::centredLeft, false);
    }
}

void TimelineView::addEnvPoint (const juce::Uuid& trackId, const juce::Uuid& envId, double time, double value)
{
    auto* t = app.project.findTrack (trackId);
    if (t == nullptr)
        return;
    for (auto& e : t->envelopes)
        if (e.id == envId)
        {
            app.project.checkpoint();
            const EnvPoint p { juce::jmax (0.0, time), juce::jlimit (e.minValue(), e.maxValue(), value), e.target == "mute" ? 1 : 0 };
            e.points.insert (std::upper_bound (e.points.begin(), e.points.end(), p, [] (auto& a, auto& b) { return a.time < b.time; }), p);
            app.project.sendAutomation();
            return;
        }
}

bool TimelineView::envMouseDown (const juce::MouseEvent& e)
{
    EnvLane lane;
    const auto p = e.getPosition();
    if (envEdgeAt (p, lane) && ! e.mods.isPopupMenu())   // the bottom edge: drag it to size the lane
    {
        auto& edgeTrack = *app.project.tracks[(size_t) lane.track];
        drag = Drag::envResize;
        envTrackId = edgeTrack.id;
        envId = edgeTrack.envelopes[(size_t) lane.env].id;
        return true;
    }
    if (! envLaneAt (p, lane))
        return false;
    auto& track = *app.project.tracks[(size_t) lane.track];
    auto& env = track.envelopes[(size_t) lane.env];
    app.selectTrack (track.id);

    if (p.x < headerWidth)   // the name of the lane
    {
        if (e.mods.isPopupMenu())
            showEnvMenu (track.id, env.id, e.getScreenPosition(), -1, 0.0, 0.0);
        return true;
    }
    const int point = hitEnvPoint (env, lane.area, p);
    if (e.mods.isPopupMenu())
    {
        showEnvMenu (track.id, env.id, e.getScreenPosition(), point, snapped (timeAtX ((float) p.x), false), envValueAt (env, p.y, lane.area));
        return true;
    }
    if (point >= 0)
    {
        drag = Drag::envPoint;
        envTrackId = track.id;
        envId = env.id;
        envPoint = point;
        repaint();
    }
    else if (! app.engine->isRecording())
        app.engine->setPosition (timeAtX ((float) p.x));
    return true;
}

void TimelineView::envMouseDrag (const juce::MouseEvent& e)
{
    EnvLane lane;
    auto* t = app.project.findTrack (envTrackId);
    if (t == nullptr || ! envLaneOf (envTrackId, envId, lane))
        return;
    auto& env = t->envelopes[(size_t) lane.env];
    if (envPoint < 0 || envPoint >= (int) env.points.size())
        return;
    if (! checkpointed)
    {
        app.project.checkpoint();
        checkpointed = true;
    }
    auto& pt = env.points[(size_t) envPoint];
    const double lo = envPoint > 0 ? env.points[(size_t) envPoint - 1].time + 0.001 : 0.0;
    const double hi = envPoint + 1 < (int) env.points.size() ? env.points[(size_t) envPoint + 1].time - 0.001 : 1.0e9;
    pt.time = juce::jlimit (lo, juce::jmax (lo, hi), snapped (timeAtX ((float) e.x), e.mods.isAltDown()));
    pt.value = envValueAt (env, e.y, lane.area);
    app.project.sendAutomation();
    repaint();
}

bool TimelineView::envDoubleClick (const juce::MouseEvent& e)
{
    EnvLane lane;
    const auto p = e.getPosition();
    if (! envLaneAt (p, lane) || p.x < headerWidth)
        return false;
    auto& track = *app.project.tracks[(size_t) lane.track];
    auto& env = track.envelopes[(size_t) lane.env];
    if (hitEnvPoint (env, lane.area, p) < 0)
        addEnvPoint (track.id, env.id, snapped (timeAtX ((float) p.x), false), envValueAt (env, p.y, lane.area));
    return true;
}

void TimelineView::showEnvMenu (const juce::Uuid& trackId, const juce::Uuid& envId, juce::Point<int> screen, int point, double time, double value)
{
    juce::PopupMenu menu;
    int shape = 0;
    if (auto* t = app.project.findTrack (trackId))
        for (auto& e : t->envelopes)
            if (e.id == envId && point >= 0 && point < (int) e.points.size())
                shape = e.points[(size_t) point].shape;
    if (point >= 0)
    {
        menu.addItem (1, TRANS ("Delete point"));
        menu.addItem (2, TRANS ("Straight line to the next point"), true, shape == 0);
        menu.addItem (3, TRANS ("Square (jump to the next value)"), true, shape == 1);
        menu.addItem (4, TRANS ("Smooth (slow start and end)"), true, shape == 2);
    }
    else
        menu.addItem (5, TRANS ("Add point here"), time > 0.0 || value != 0.0);
    menu.addSeparator();
    menu.addItem (6, TRANS ("Clear all points"));
    menu.addItem (7, TRANS ("Hide this lane"));
    menu.addItem (8, TRANS ("Delete the envelope"));

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ screen.x, screen.y, 1, 1 }),
                        [this, safe = juce::Component::SafePointer<TimelineView> (this), trackId, envId, point, time, value] (int r)
    {
        if (safe == nullptr || r == 0)
            return;
        auto* t = app.project.findTrack (trackId);
        if (t == nullptr)
            return;
        auto it = std::find_if (t->envelopes.begin(), t->envelopes.end(), [&] (auto& e) { return e.id == envId; });
        if (it == t->envelopes.end())
            return;
        if (r == 5)
        {
            addEnvPoint (trackId, envId, time, value);
            return;
        }
        app.project.checkpoint();
        if (r == 1 && point >= 0 && point < (int) it->points.size())
            it->points.erase (it->points.begin() + point);
        else if (r >= 2 && r <= 4 && point >= 0 && point < (int) it->points.size())
            it->points[(size_t) point].shape = r - 2;
        else if (r == 6)
            it->points.clear();
        else if (r == 7)
            it->shown = false;
        else if (r == 8)
            t->envelopes.erase (it);
        app.project.sendAutomation();
    });
}
}
