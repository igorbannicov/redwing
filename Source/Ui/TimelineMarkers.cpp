#include "Timeline.h"

// Markers and regions on the ruler: drawing, moving, renaming
namespace daw
{
using namespace theme;

namespace
{
constexpr int flagHeight = 12;   // the top row of the ruler holds the markers
const juce::Colour markerColour = rgb (0xffd9534f), regionColour = rgb (0xff8a63d2);

float labelWidth (const Marker& m)
{
    return juce::GlyphArrangement::getStringWidth (font (10.5f, true), m.name) + 8.0f;
}
}

void TimelineView::paintMarkers (juce::Graphics& g)
{
    for (auto& m : app.project.markers)
    {
        const float x = xAtTime (m.time);
        const auto colour = m.isRegion() ? regionColour : markerColour;
        if (m.isRegion())
        {
            const float xe = xAtTime (m.end);
            g.setColour (colour.withAlpha (0.8f));
            g.fillRect (x, (float) rulerHeight - 4.0f, juce::jmax (1.0f, xe - x), 3.0f);
            g.fillRect (xe - 1.0f, 0.0f, 1.0f, (float) flagHeight);
            juce::Path end;
            end.addTriangle (xe, 0.0f, xe - 5.0f, 5.0f, xe, 5.0f);
            g.fillPath (end);
        }
        g.setColour (colour);
        g.fillRect (x - 0.5f, 0.0f, 1.5f, (float) rulerHeight);
        const juce::Rectangle<float> pill (x + 1.0f, 0.0f, labelWidth (m), (float) flagHeight - 1.0f);
        g.fillRect (pill);
        g.setColour (juce::Colours::white);
        g.setFont (font (10.5f, true));
        g.drawText (m.name, pill.toNearestInt().withTrimmedLeft (4), juce::Justification::centredLeft, false);
    }
}

bool TimelineView::markerAt (juce::Point<int> p, juce::Uuid& id, bool& atEnd) const
{
    if (p.y >= flagHeight)
        return false;
    for (int i = (int) app.project.markers.size() - 1; i >= 0; --i)
    {
        auto& m = app.project.markers[(size_t) i];
        const float x = xAtTime (m.time);
        if ((float) p.x >= x - 4.0f && (float) p.x <= x + labelWidth (m) + 1.0f)
        {
            id = m.id;
            atEnd = false;
            return true;
        }
        if (m.isRegion() && std::abs ((float) p.x - xAtTime (m.end)) <= 5.0f)
        {
            id = m.id;
            atEnd = true;
            return true;
        }
    }
    return false;
}

bool TimelineView::markerMouseDown (const juce::MouseEvent& e)
{
    juce::Uuid id;
    bool atEnd = false;
    if (! markerAt (e.getPosition(), id, atEnd))
        return false;
    if (e.mods.isPopupMenu())
    {
        showMarkerMenu (id, e.getScreenPosition());
        return true;
    }
    drag = Drag::markerMove;
    markerId = id;
    markerEnd = atEnd;
    return true;
}

void TimelineView::markerMouseDrag (const juce::MouseEvent& e)
{
    for (auto& m : app.project.markers)
        if (m.id == markerId)
        {
            if (! checkpointed)
            {
                app.project.checkpoint();
                checkpointed = true;
            }
            const double t = juce::jmax (0.0, snapped (timeAtX ((float) e.x), e.mods.isAltDown()));
            if (markerEnd)
                m.end = juce::jmax (m.time + 0.01, t);
            else
            {
                const double length = m.isRegion() ? m.end - m.time : 0.0;   // a region moves as a whole
                m.time = t;
                if (length > 0.0)
                    m.end = t + length;
            }
            std::sort (app.project.markers.begin(), app.project.markers.end(), [] (auto& a, auto& b) { return a.time < b.time; });
            app.project.sendSettings();
            return;
        }
}

bool TimelineView::markerDoubleClick (const juce::MouseEvent& e)
{
    juce::Uuid id;
    bool atEnd = false;
    if (! markerAt (e.getPosition(), id, atEnd))
        return false;
    renameMarker (id);
    return true;
}

void TimelineView::renameMarker (const juce::Uuid& id)
{
    for (auto& m : app.project.markers)
        if (m.id == id)
        {
            auto* w = new juce::AlertWindow (m.isRegion() ? TRANS ("Rename the region") : TRANS ("Rename the marker"), {}, juce::MessageBoxIconType::NoIcon);
            w->addTextEditor ("name", m.name, TRANS ("Name"));
            w->addButton (TRANS ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
            w->addButton (TRANS ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([this, safe = juce::Component::SafePointer<TimelineView> (this), w, id] (int r)
            {
                if (safe == nullptr || r != 1)
                    return;
                for (auto& mk : app.project.markers)
                    if (mk.id == id)
                    {
                        app.project.checkpoint();
                        mk.name = w->getTextEditorContents ("name");
                        app.project.sendSettings();
                    }
            }), true);
            return;
        }
}

void TimelineView::showMarkerMenu (const juce::Uuid& id, juce::Point<int> screen)
{
    const Marker* marker = nullptr;
    for (auto& m : app.project.markers)
        if (m.id == id)
            marker = &m;
    if (marker == nullptr)
        return;
    juce::PopupMenu menu;
    menu.addItem (1, TRANS ("Rename..."));
    menu.addItem (2, TRANS ("Delete"));
    if (marker->isRegion())
    {
        menu.addSeparator();
        menu.addItem (3, TRANS ("Select the region (time selection)"));
        menu.addItem (4, TRANS ("Set the loop to the region"));
        menu.addItem (5, TRANS ("Render the region..."));
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ screen.x, screen.y, 1, 1 }),
                        [this, safe = juce::Component::SafePointer<TimelineView> (this), id] (int r)
    {
        if (safe == nullptr || r == 0)
            return;
        if (r == 1)
        {
            renameMarker (id);
            return;
        }
        for (auto it = app.project.markers.begin(); it != app.project.markers.end(); ++it)
            if (it->id == id)
            {
                const auto m = *it;
                if (r == 2)
                {
                    app.project.checkpoint();
                    app.project.markers.erase (it);
                    app.project.sendSettings();
                }
                else if (r == 3)
                {
                    app.selStart = m.time;
                    app.selEnd = m.end;
                    repaint();
                }
                else if (r == 4)
                {
                    app.selStart = m.time;
                    app.selEnd = m.end;
                    app.project.loopOn = true;
                    app.project.sendSettings();
                }
                else if (r == 5 && app.renderRegion)
                    app.renderRegion (id);
                return;
            }
    });
}
}
