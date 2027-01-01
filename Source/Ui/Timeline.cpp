#include "Timeline.h"
#include "PitchEditor.h"
#include "PluginMenu.h"
#include "ScorePrint.h"

namespace daw
{
using namespace theme;

// ============================================================== MasterHeader

MasterHeader::MasterHeader (AppState& a) : app (a)
{
    nameLabel.setFont (font (12.0f, true));
    nameLabel.setText (TRANS ("Master"), juce::dontSendNotification);
    nameLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (nameLabel);

    vol.setRange (-60.0, 12.0, 0.1);
    vol.setSkewFactorFromMidPoint (-12.0);
    vol.setDoubleClickReturnValue (true, 0.0);
    vol.setColour (juce::Slider::trackColourId, orange);
    vol.setTooltip (TRANS ("Master volume (Ctrl+wheel)"));
    vol.wheelNeedsCtrl = true;
    vol.onValueChange = [this]
    {
        app.project.masterDb = (float) vol.getValue();
        app.project.sendMix();
    };
    addAndMakeVisible (vol);

    fx.setTooltip (TRANS ("Plugins"));
    fx.setColour (juce::TextButton::buttonOnColourId, orange);
    fx.onClick = [this] { if (app.openPluginEditor) app.openPluginEditor (Project::masterTrackId(), juce::Uuid::null()); };
    addAndMakeVisible (fx);
    addAndMakeVisible (meter);
    refresh();
}

void MasterHeader::refresh()
{
    vol.setValue (app.project.masterDb, juce::dontSendNotification);
    const auto count = app.project.masterTrack.plugins.size();
    fx.setButtonText (count == 0 ? TRANS ("FX") : TRANS ("FX ") + juce::String ((int) count));
    fx.setToggleState (count > 0, juce::dontSendNotification);
    repaint();
}

void MasterHeader::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (3.0f, 2.0f);
    if (! hardware() || linen() || ember() || porcelain())
        raised (g, r, 8.0f);
    g.setColour (orange);
    g.fillRect (r.getX(), r.getY(), 3.0f, r.getHeight());
}

void MasterHeader::resized()
{
    auto r = getLocalBounds().reduced (3, 2).withTrimmedLeft (10);
    meter.setBounds (r.removeFromRight (14).reduced (0, 2));
    r.removeFromRight (6);
    r.reduce (2, 1);
    fx.setBounds (r.removeFromRight (34));
    r.removeFromRight (3);
    nameLabel.setBounds (r.removeFromLeft (r.getWidth() * 2 / 5));
    vol.setBounds (r);
}

// ============================================================== TrackHeader

TrackHeader::TrackHeader (AppState& a, const juce::Uuid& id) : trackId (id), app (a)
{
    nameLabel.setFont (font (12.0f, true));
    nameLabel.setEditable (false, true);
    nameLabel.setMinimumHorizontalScale (1.0f);
    nameLabel.onTextChange = [this]
    {
        if (auto* t = track())
        {
            t->name = nameLabel.getText();
            app.project.sendMix();
        }
    };
    nameLabel.addMouseListener (this, false);   // the name is where a track is naturally grabbed to drag it
    addAndMakeVisible (nameLabel);

    auto toggle = [this] (juce::TextButton& b, juce::Colour on, const juce::String& tip)
    {
        b.setClickingTogglesState(true);
        b.setColour (juce::TextButton::buttonOnColourId, on);
        b.setTooltip (tip);
        addAndMakeVisible (b);
    };
    rec.setColour (juce::TextButton::buttonOnColourId, red);
    addAndMakeVisible (rec);
    toggle (mute, orange, TRANS ("Mute"));
    toggle (solo, green, TRANS ("Solo"));

    rec.onRightClick = [this] { showInputMenu(); };
    rec.onClick = [this]
    {
        if (track() != nullptr)
        {
            for (auto* t : targets())
                t->armed = rec.getToggleState();
            app.project.sendMix();
        }
    };
    mute.onClick = [this]
    {
        if (track() != nullptr)
        {
            for (auto* t : targets())
                t->mute = mute.getToggleState();
            app.project.sendMix();
        }
    };
    solo.onClick = [this]
    {
        if (track() != nullptr)
        {
            for (auto* t : targets())
                t->solo = solo.getToggleState();
            app.project.sendMix();
        }
    };

    vol.setRange (-60.0, 12.0, 0.1);
    vol.setSkewFactorFromMidPoint (-12.0);
    vol.setDoubleClickReturnValue (true, 0.0);
    vol.setColour (juce::Slider::trackColourId, blue);
    vol.setTooltip (TRANS ("Volume (Ctrl+wheel)"));
    vol.wheelNeedsCtrl = pan.wheelNeedsCtrl = true;
    vol.onDragStart = [this] { app.automationTouch (trackId, "volume", true); };
    vol.onDragEnd = [this] { app.automationTouch (trackId, "volume", false); };
    pan.onDragStart = [this] { app.automationTouch (trackId, "pan", true); };
    pan.onDragEnd = [this] { app.automationTouch (trackId, "pan", false); };
    vol.onValueChange = [this]
    {
        if (auto* t = track())
        {
            const auto value = (float) vol.getValue(), delta = value - t->volumeDb;
            for (auto* x : targets())   // the others move by the same amount
                x->volumeDb = x == t ? value : juce::jlimit (-60.0f, 12.0f, x->volumeDb + delta);
            app.project.sendMix();
        }
    };
    addAndMakeVisible (vol);

    pan.setPanMode();
    pan.setTooltip (pan.getTooltip() + TRANS (", Ctrl+wheel"));
    pan.onValueChange = [this]
    {
        if (auto* t = track())
        {
            const auto value = (float) pan.getValue(), delta = value - t->pan;
            for (auto* x : targets())
                x->pan = x == t ? value : juce::jlimit (-1.0f, 1.0f, x->pan + delta);
            app.project.sendMix();
        }
    };
    addAndMakeVisible (pan);

    env.setTooltip (TRANS ("Automation: choose the envelopes to show under the track"));
    env.onClick = [this] { showEnvelopeMenu(); };
    addAndMakeVisible (env);

    fx.setTooltip (TRANS ("Plugins"));
    fx.onClick = [this] { if (app.openPluginEditor) app.openPluginEditor (trackId, juce::Uuid::null()); };
    addAndMakeVisible (fx);
    addAndMakeVisible (meter);

    fold.setTooltip (TRANS ("The tracks inside: full height, half height, hidden"));
    fold.onClick = [this]
    {
        if (auto* t = track())
        {
            t->clickFold();
            app.project.sendFolders();
        }
    };
    addChildComponent (fold);
    refresh();
}

void TrackHeader::refresh()
{
    auto* t = track();
    if (t == nullptr)
        return;
    nameLabel.setText (t->name, juce::dontSendNotification);
    rec.setToggleState (t->armed, juce::dontSendNotification);
    mute.setToggleState (t->mute, juce::dontSendNotification);
    solo.setToggleState (t->solo, juce::dontSendNotification);
    vol.setValue (t->volumeDb, juce::dontSendNotification);
    pan.setValue (t->pan, juce::dontSendNotification);
    fold.setVisible (app.project.isFolder (trackId));
    fold.setToggleState (! t->collapsed, juce::dontSendNotification);
    fold.half = t->halfFolded;
    fold.repaint();
    resized();
    fx.setButtonText (t->plugins.empty() ? TRANS ("FX") : TRANS ("FX ") + juce::String ((int) t->plugins.size()));
    fx.payload = t->plugins.empty() ? juce::String() : pluginmenu::chainDragText (trackId);
    fx.setToggleState (! t->plugins.empty(), juce::dontSendNotification);
    fx.setColour (juce::TextButton::buttonOnColourId, grey (t->colour));
    vol.setColour (juce::Slider::trackColourId, grey (t->colour));
    rec.setTooltip (TRANS ("Arm for recording. Right click: input (") + juce::String (t->input == Track::Input::midi ? TRANS ("MIDI in")
                         : t->inputStereo ? TRANS ("In ") + juce::String (t->inputChannel + 1) + "+" + juce::String (t->inputChannel + 2)
                                          : TRANS ("In ") + juce::String (t->inputChannel + 1)) + ")");
    repaint();
}

void TrackHeader::paint (juce::Graphics& g)
{
    auto* t = track();
    if (t == nullptr)
        return;
    auto r = getLocalBounds().toFloat().reduced (3.0f, 2.0f);
    if (hardware())   // no card: the panel, a line below, the track's colour at the left
    {
        const bool sel = app.isTrackSelected (trackId);
        if (sel)
        {
            g.setColour ((ember() ? juce::Colours::white : juce::Colours::black).withAlpha (ember() ? 0.05f : 0.1f));
            g.fillRect (getLocalBounds().toFloat().withTrimmedBottom (1.0f));
        }
        if (t->frozen)
        {
            g.setColour (grey (juce::Colour (0xff4a90c8)).withAlpha (0.18f));
            g.fillRect (getLocalBounds().toFloat().withTrimmedBottom (1.0f));
        }
        g.setColour (juce::Colours::black.withAlpha (0.15f));
        g.fillRect (0.0f, (float) getHeight() - 1.0f, (float) getWidth(), 1.0f);
        g.setColour (grey (t->colour));
        g.fillRect (0.0f, 0.0f, 4.0f, (float) getHeight() - 1.0f);
        for (size_t i = 0; i < app.project.tracks.size(); ++i)
            if (app.project.tracks[i]->id == trackId)
            {
                g.setColour (juce::Colours::black.withAlpha (0.07f));
                g.setFont (mono (r.getHeight() * 0.85f, true));
                g.drawFittedText (juce::String (i + 1), r.toNearestInt().withTrimmedLeft (10), juce::Justification::centredLeft, 1, 0.4f);
            }
        g.setColour (orange);
        if (dropZone == 1)
            g.fillRoundedRectangle (r.getX(), 0.0f, r.getWidth(), 4.0f, 2.0f);
        else if (dropZone == 3)
            g.fillRoundedRectangle (r.getX(), (float) getHeight() - 4.0f, r.getWidth(), 4.0f, 2.0f);
        else if (dropZone == 2)
            g.drawRoundedRectangle (r.reduced (1.0f), 8.0f, 3.0f);
    }
    else
    {
    raised (g, r, 8.0f);
    if (t->frozen)
    {
        g.setColour (grey (juce::Colour (0xff4a90c8)).withAlpha (0.18f));
        g.fillRoundedRectangle (r, 8.0f);
    }
    const bool chosen = app.isTrackSelected (trackId);
    g.setGradientFill (juce::ColourGradient (grey (t->colour).withAlpha (chosen ? 0.42f : 0.24f), r.getX(), 0.0f,
                                             grey (t->colour).withAlpha (chosen ? 0.12f : 0.0f), r.getX() + r.getWidth() * 0.75f, 0.0f, false));
    g.fillRoundedRectangle (r, 7.0f);
    g.setColour (grey (t->colour));
    g.fillRoundedRectangle (r.getX(), r.getY(), 5.0f, r.getHeight(), 2.5f);
    // the number of the track in the project, from 1: big, a little lighter than the header, part of its look (the controls are over it)
    for (size_t i = 0; i < app.project.tracks.size(); ++i)
        if (app.project.tracks[i]->id == trackId)
        {
            g.setColour (juce::Colours::white.withAlpha (dark ? 0.07f : 0.55f));
            g.setFont (mono (r.getHeight() * 0.85f, true));
            g.drawFittedText (juce::String (i + 1), r.toNearestInt().withTrimmedLeft (10), juce::Justification::centredLeft, 1, 0.4f);
        }
    if (app.isTrackSelected (trackId))
    {
        g.setColour (grey (t->colour).withAlpha (0.7f));
        g.drawRoundedRectangle (r, 8.0f, 1.6f);
    }
    g.setColour (orange);
    if (dropZone == 1)
        g.fillRoundedRectangle (r.getX(), 0.0f, r.getWidth(), 4.0f, 2.0f);
    else if (dropZone == 3)
        g.fillRoundedRectangle (r.getX(), (float) getHeight() - 4.0f, r.getWidth(), 4.0f, 2.0f);
    else if (dropZone == 2)
        g.drawRoundedRectangle (r.reduced (1.0f), 8.0f, 3.0f);
    }

    g.setColour (inkDim);
    g.setFont (mono (juce::jlimit (10.0f, 18.0f, 10.0f * (float) getHeight() / 60.0f), true));
    if (t->frozen && ! panText.isEmpty())
    {
        g.setColour (grey (juce::Colour (0xff2f6fa3)));
        g.drawText (TRANS ("FROZEN"), panText, juce::Justification::centredLeft, false);
        g.setColour (inkDim);
    }
    if (! volText.isEmpty())
        g.drawText (t->volumeDb <= -59.9f ? juce::String ("-inf") : juce::String (t->volumeDb, 1) + TRANS (" dB"), volText, juce::Justification::centredRight, false);
    if (! panText.isEmpty())
        g.drawText (std::abs (t->pan) < 0.005f ? juce::String ("C") : (t->pan < 0.0f ? "L" : "R") + juce::String ((int) std::round (std::abs (t->pan) * 100.0f)),
                    panText, juce::Justification::centredRight, false);
}

void TrackHeader::mouseDrag (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || e.getDistanceFromDragStart() < 8)
        return;
    if (auto* c = juce::DragAndDropContainer::findParentDragContainerFor (this); c != nullptr && ! c->isDragAndDropActive())
        c->startDragging ("track:" + trackId.toString(), this);
}

bool TrackHeader::isInterestedInDragSource (const SourceDetails& d)
{
    if (pluginmenu::isDrag (d.description))
        return true;
    const auto text = d.description.toString();
    if (! text.startsWith ("track:"))
        return false;
    const juce::Uuid source (text.fromFirstOccurrenceOf (":", false, false));
    auto* t = track();
    if (t == nullptr)
        return false;
    for (auto& s : groupIds (source))   // none of the dragged tracks may go into itself or its own contents
        if (s == trackId || app.project.isInside (*t, s))
            return false;
    return true;
}

void TrackHeader::itemDragMove (const SourceDetails& d)
{
    if (pluginmenu::isDrag (d.description))   // a plugin goes into the track: the whole header lights up
    {
        if (dropZone != 2)
        {
            dropZone = 2;
            repaint();
        }
        return;
    }
    const float y = d.localPosition.y / (float) juce::jmax (1, getHeight());
    const int zone = y < 0.25f ? 1 : y > 0.75f ? 3 : 2;
    if (zone != dropZone)
    {
        dropZone = zone;
        repaint();
    }
}

void TrackHeader::itemDropped (const SourceDetails& d)
{
    const juce::Uuid source (d.description.toString().fromFirstOccurrenceOf (":", false, false));
    const auto zone = dropZone;
    dropZone = 0;
    repaint();
    if (pluginmenu::isDrag (d.description))
    {
        pluginmenu::drop (app, d.description, trackId);
        return;
    }
    // the headers are rebuilt by the move, so do it after this call has returned
    juce::MessageManager::callAsync ([&app = app, sources = groupIds (source), target = trackId, zone]
    {
        app.project.checkpoint();
        auto anchor = target;
        for (auto& s : sources)
        {
            auto* t = app.project.findTrack (s);
            if (t == nullptr || std::any_of (sources.begin(), sources.end(), [&] (auto& other) { return other != s && app.project.isInside (*t, other); }))
                continue;   // a track inside a dragged folder goes with it
            if (zone == 2)
                app.project.setFolder (s, target);
            else
            {
                app.project.moveBeside (s, anchor, zone == 3);
                if (zone == 3)
                    anchor = s;   // the next one goes after this one, so that the order stays
            }
        }
    });
}

void TrackHeader::resized()
{
    auto r = getLocalBounds().reduced (3, 2).withTrimmedLeft (10);
    meter.setBounds (r.removeFromRight (14).reduced (0, 2));
    r.removeFromRight (6);
    r.reduce (2, 1);

    // inside a half folded folder (or squeezed by Ctrl + wheel): one row. Name, M, S and volume stay; record, FX and pan
    // join them, in that order, as far as the width allows
    const bool tiny = getHeight() < 40;
    mute.setVisible (true);
    solo.setVisible (true);
    if (tiny)
    {
        if (fold.isVisible())
        {
            fold.setBounds (r.removeFromLeft (14));
            r.removeFromLeft (2);
        }
        const int size = juce::jmin (18, r.getHeight());
        nameLabel.setBounds (r.removeFromLeft (r.getWidth() / 3));
        auto button = [&] (juce::Component& c, int w)
        {
            c.setBounds (r.removeFromRight (w).withSizeKeepingCentre (w, size));
            r.removeFromRight (2);
        };
        button (solo, size);
        button (mute, size);
        bool enough = true;
        auto extra = [&] (juce::Component& c, int w)
        {
            enough = enough && r.getWidth() - w - 2 >= 36;   // what is left for the volume
            c.setVisible (enough);
            if (enough)
                button (c, w);
        };
        extra (rec, size);
        extra (fx, 34);
        extra (pan, size);
        vol.setVisible (true);
        vol.setBounds (r);
        env.setVisible (false);
        volText = panText = {};
        return;
    }
    rec.setVisible (true);

    const float k = juce::jlimit (1.0f, juce::jmax (1.0f, (float) getWidth() / 160.0f), (float) getHeight() / 60.0f);   // a taller track has bigger controls, as the width allows
    auto scaled = [k] (int v) { return (int) std::round ((float) v * k); };
    auto row1 = r.removeFromTop (juce::jmin (scaled (18), r.getHeight()));
    if (fold.isVisible())
    {
        fold.setBounds (row1.removeFromLeft (scaled (16)));
        row1.removeFromLeft (2);
    }
    solo.setBounds (row1.removeFromRight (scaled (18)));
    row1.removeFromRight (1);
    mute.setBounds (row1.removeFromRight (scaled (18)));
    row1.removeFromRight (1);
    rec.setBounds (row1.removeFromRight (scaled (18)));
    row1.removeFromRight (3);
    nameLabel.setBounds (row1);

    // what does not fit in a short track is hidden
    r.removeFromTop (2);
    const bool room = r.getHeight() >= 12;
    pan.setVisible (r.getHeight() >= 26);
    if (pan.isVisible())
    {
        const int size = juce::jmin (r.getHeight(), scaled (26));
        pan.setBounds (r.removeFromRight (size).withSizeKeepingCentre (size, size));
        r.removeFromRight (3);
    }
    vol.setVisible (room);
    auto volRow = r.removeFromTop (scaled (12));
    volText = room ? volRow.removeFromRight (scaled (46)) : juce::Rectangle<int>();   // the value is written next to the slider
    vol.setBounds (volRow);
    r.removeFromTop (2);
    fx.setVisible (r.getHeight() >= 14);
    env.setVisible (fx.isVisible());
    auto row3 = r.removeFromTop (scaled (16));
    fx.setBounds (row3.removeFromLeft (scaled (34)));
    row3.removeFromLeft (2);
    env.setBounds (row3.removeFromLeft (scaled (34)));
    panText = fx.isVisible() && pan.isVisible() ? row3 : juce::Rectangle<int>();
}

std::vector<Track*> TrackHeader::targets() const
{
    std::vector<Track*> list;
    if (app.isTrackSelected (trackId))
        for (auto& id : app.trackSelection())
            if (auto* t = app.project.findTrack (id))
                list.push_back (t);
    if (list.empty())
        if (auto* t = track())
            list.push_back (t);
    return list;
}

std::vector<juce::Uuid> TrackHeader::groupIds (const juce::Uuid& source) const
{
    auto chosen = app.trackSelection();
    if (std::find (chosen.begin(), chosen.end(), source) == chosen.end())
        chosen = { source };
    return chosen;
}

void TrackHeader::mouseDown (const juce::MouseEvent& e)
{
    collapseOnUp = false;
    if (e.mods.isPopupMenu())
    {
        if (! app.isTrackSelected (trackId))
            app.selectTrack (trackId);
        showMenu();
    }
    else if (e.mods.isCtrlDown() || e.mods.isCommandDown())
        app.toggleTrack (trackId);
    else if (e.mods.isShiftDown())
        app.selectTrackRange (trackId);
    else if (app.isTrackSelected (trackId) && app.trackSelection().size() > 1)
        collapseOnUp = true;
    else
        app.selectTrack (trackId);
}

void TrackHeader::mouseUp (const juce::MouseEvent& e)
{
    if (collapseOnUp && ! e.mouseWasDraggedSinceMouseDown())
        app.selectTrack (trackId);
    collapseOnUp = false;
}

namespace
{
void tell (const AppState& app, const juce::String& error)
{
    if (error.isNotEmpty() && app.notify)
        app.notify (error);
}

void askSubproject (AppState& app, const std::vector<juce::Uuid>& ids)
{
    const auto plan = app.planSubproject (ids);
    if (plan.error.isNotEmpty())
    {
        tell (app, plan.error);
        return;
    }
    auto text = TRANS ("The tracks become a session of their own and play here as one clip. Double-click the clip to open it.");
    if (! plan.cut.isEmpty())
    {
        constexpr int most = 12;
        text << "\n\n" << TRANS ("These connections to other tracks will be cut:") << "\n" << plan.cut.joinIntoString ("\n", 0, most);
        if (plan.cut.size() > most)
            text << "\n... +" << plan.cut.size() - most;
    }
    auto* w = new juce::AlertWindow (TRANS ("Move to a subproject"), text, juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", app.project.findTrack (plan.tracks.front())->name, TRANS ("Name"));
    w->addButton (TRANS ("Move"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (TRANS ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([&app, ids, w] (int r)
    {
        if (r != 1)
            return;
        juce::MessageManager::callAsync ([&app, ids, name = w->getTextEditorContents ("name")]   // after the window has closed
        {
            tell (app, app.makeSubproject (ids, name));
        });
    }), true);
}
}

void TrackHeader::showMenu()
{
    auto* t = track();
    if (t == nullptr)
        return;
    const auto group = groupIds (trackId);
    juce::PopupMenu menu;
    menu.addItem (1, TRANS ("Rename"));
    juce::PopupMenu colours;
    for (int i = 0; i < 7; ++i)
        colours.addColouredItem (10 + i, TRANS ("Colour ") + juce::String (i + 1), Project::trackColour (i));
    menu.addSubMenu (TRANS ("Colour"), colours);
    menu.addItem (2, TRANS ("Plugins..."));
    menu.addSeparator();
    menu.addItem (6, t->frozen ? TRANS ("Unfreeze track") : TRANS ("Freeze track (render it with its plugins)"));
    menu.addItem (8, TRANS ("Bounce in place (to a new track; the time selection or all the clips)"));
    menu.addItem (35, group.size() > 1 ? TRANS ("Move the chosen tracks to a subproject...") : TRANS ("Move to a subproject..."));
    menu.addItem (7, group.size() > 1 ? TRANS ("Save the chosen tracks as a template...") : TRANS ("Save as a track template..."));
    menu.addItem (32, TRANS ("Detect chords"), ! t->clips.empty());
    if (std::any_of (t->clips.begin(), t->clips.end(), [] (auto& c) { return c.showChords || ! c.chords.empty(); }))
        menu.addItem (33, TRANS ("Remove chords"));
    if (! t->eq.empty())
        menu.addItem (30, TRANS ("Clear the EQ cuts (from the mix doctor)"));
    menu.addSeparator();
    menu.addItem (34, group.size() > 1 ? TRANS ("Duplicate the chosen tracks") : TRANS ("Duplicate track"));
    menu.addItem (9, TRANS ("Make a summing stack with this track (drag more tracks onto it)"));
    menu.addItem (4, TRANS ("Add track inside (folder)"));
    const auto outputs = app.engine->extraOutputs (trackId);
    juce::PopupMenu outputMenu;
    for (int i = 0; i < outputs.size(); ++i)
    {
        const bool used = std::any_of (app.project.tracks.begin(), app.project.tracks.end(),
                                       [&] (auto& o) { return o->fedBy == trackId && o->fedBus == i + 1; });
        outputMenu.addItem (8000 + i, outputs[i], ! used, used);
    }
    if (! outputs.isEmpty())
        menu.addSubMenu (TRANS ("New track for an instrument output"), outputMenu);
    std::vector<std::pair<juce::Uuid, int>> feeds;   // every instrument output this track could play
    juce::PopupMenu feedMenu;
    for (auto& other : app.project.tracks)
    {
        if (other->id == trackId)
            continue;
        const auto names = app.engine->extraOutputs (other->id);
        for (int i = 0; i < names.size(); ++i)
        {
            const bool current = t->fedBy == other->id && t->fedBus == i + 1;
            feeds.push_back ({ other->id, i + 1 });
            feedMenu.addItem (9000 + (int) feeds.size() - 1, other->name + ": " + names[i],
                              current || app.project.canRoute (other->id, trackId), current);
        }
    }
    if (! feeds.empty())
        menu.addSubMenu (TRANS ("Play an instrument output on this track"), feedMenu);
    juce::PopupMenu folders;
    for (auto& other : app.project.tracks)
        if (other->id != trackId && ! app.project.isInside (*other, trackId))
            folders.addItem (300 + (int) (&other - &app.project.tracks[0]), other->name, true, t->parent == other->id);
    if (app.project.tracks.size() > 1)
        menu.addSubMenu (TRANS ("Move into folder"), folders);
    juce::PopupMenu editGroups;
    for (int i = 0; i <= 8; ++i)
        editGroups.addItem (7000 + i, i == 0 ? TRANS ("None") : TRANS ("Group ") + juce::String (i), true, t->editGroup == i);
    menu.addSubMenu (TRANS ("Edit group (clips cut, moved and comped together)"), editGroups);
    if (! t->parent.isNull())
        menu.addItem (5, TRANS ("Take out of folder"));
    menu.addSeparator();
    menu.addItem (3, group.size() > 1 ? TRANS ("Delete the chosen tracks") : TRANS ("Delete track"));
    if (app.project.isFolder (trackId))
        menu.addItem (31, TRANS ("Delete track with the tracks inside"));

    const auto id = trackId;
    menu.showMenuAsync ({}, [this, id, group, outputs, feeds, safe = juce::Component::SafePointer<TrackHeader> (this)] (int result)
    {
        if (safe == nullptr)
            return;
        auto* tr = app.project.findTrack (id);
        if (tr == nullptr || result == 0)
            return;
        if (result >= 9000)
        {
            const auto [source, bus] = feeds[(size_t) (result - 9000)];
            const bool current = tr->fedBy == source && tr->fedBus == bus;   // picking the ticked one takes it away
            app.project.setOutputFeed (id, current ? juce::Uuid::null() : source, bus);
        }
        else if (result >= 8000)
            app.project.addOutputTrack (id, result - 8000 + 1, outputs[result - 8000]);
        else if (result >= 7000)
        {
            app.project.checkpoint();
            for (auto& member : group)
                if (auto* x = app.project.findTrack (member))
                    x->editGroup = result - 7000;
            app.project.sendMix();
        }
        else if (result == 1)
            nameLabel.showEditor();
        else if (result >= 10 && result < 17)
        {
            for (auto& member : group)
                if (auto* x = app.project.findTrack (member))
                    x->colour = Project::trackColour (result - 10);
            app.project.sendMix();
            app.project.sendClips();
            refresh();
        }
        else if (result == 2 && app.openPluginEditor)
            app.openPluginEditor (id, juce::Uuid::null());
        else if (result == 30)
            app.clearTrackEq (id);
        else if (result == 32)
            app.detectChords (id);
        else if (result == 33)
            app.removeChords (id);
        else if (result == 7)
        {
            auto* w = new juce::AlertWindow (TRANS ("Track template"), TRANS ("The track with its plugins, volume and pan is kept for new projects"), juce::MessageBoxIconType::NoIcon);
            w->addTextEditor ("name", tr->name, TRANS ("Name"));
            w->addButton (TRANS ("Save"), 1, juce::KeyPress (juce::KeyPress::returnKey));
            w->addButton (TRANS ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([this, group, safe, w] (int r)
            {
                if (safe == nullptr || r != 1)
                    return;
                const auto error = app.saveTrackTemplate (group, w->getTextEditorContents ("name"));
                if (app.notify)
                    app.notify (error.isEmpty() ? TRANS ("Template saved") : error);
            }), true);
        }
        else if (result == 6)
        {
            if (tr->frozen)
                app.unfreezeTrack (id);
            else
                juce::MessageManager::callAsync ([this, id, safe] { if (safe != nullptr) app.freezeTrack (id); });   // after the menu has closed
        }
        else if (result == 9)
            app.stackTrack (id);
        else if (result == 34)
            app.duplicateTracks (group);
        else if (result == 35)
            askSubproject (app, group);
        else if (result == 8)
            juce::MessageManager::callAsync ([this, id, safe] { if (safe != nullptr) app.bounceInPlace (id); });   // after the menu has closed
        else if (result == 3 || result == 31)
        {
            app.deleteTracks (group, result == 31);
        }
        else if (result == 4)
        {
            tr->collapsed = false;
            app.project.addTrackInFolder (id);
        }
        else if (result == 5)
        {
            app.project.checkpoint();
            app.project.setFolder (id, app.project.findTrack (tr->parent) != nullptr ? app.project.findTrack (tr->parent)->parent : juce::Uuid::null());
        }
        else if (result >= 300 && result - 300 < (int) app.project.tracks.size())
        {
            app.project.checkpoint();
            const auto folder = app.project.tracks[(size_t) (result - 300)]->id;
            for (auto& member : group)
                if (auto* x = app.project.findTrack (member); x != nullptr && member != folder && ! app.project.isInside (*app.project.findTrack (folder), member))
                    if (std::none_of (group.begin(), group.end(), [&] (auto& o) { return o != member && app.project.isInside (*x, o); }))   // a track inside a chosen folder goes with it
                        app.project.setFolder (member, folder);
        }
    });
}

namespace
{
// The LFO of one thing of a track in a call-out: it changes the project as you move a control. Its source is a wave or the loudness
// of another track.
class LfoBox : public juce::Component
{
public:
    using Sources = std::vector<std::pair<juce::String, juce::String>>;   // track id, name

    LfoBox (Modulator start, const Sources& others, std::function<void (const Modulator&)> change, std::function<void()> removeIt)
        : m (std::move (start)), tracks (others), onChange (std::move (change)), onRemove (std::move (removeIt))
    {
        const bool volume = m.target == "volume";
        source.addItem (TRANS ("Wave"), 1);
        for (size_t i = 0; i < tracks.size(); ++i)
            source.addItem (TRANS ("Loudness of ") + tracks[i].second, (int) i + 2);
        int chosen = 1;
        for (size_t i = 0; i < tracks.size(); ++i)
            if (tracks[i].first == m.source)
                chosen = (int) i + 2;
        source.setSelectedId (chosen, juce::dontSendNotification);
        source.setTooltip (TRANS ("What moves it: a wave, or how loud another track is"));
        source.onChange = [this]
        {
            const int id = source.getSelectedId();
            m.source = id >= 2 ? tracks[(size_t) id - 2].first : juce::String();
            layout();
            push();
        };
        shape.addItemList ({ TRANS ("Sine"), TRANS ("Triangle"), TRANS ("Saw"), TRANS ("Square"), TRANS ("Random steps") }, 1);
        shape.setSelectedId (m.shape + 1, juce::dontSendNotification);
        shape.onChange = [this] { m.shape = shape.getSelectedId() - 1; push(); };
        sync.setButtonText (TRANS ("Follow the tempo"));
        sync.setToggleState (m.sync, juce::dontSendNotification);
        sync.onClick = [this]
        {
            m.sync = sync.getToggleState();
            m.rate = 1.0;
            setupRate();
            push();
        };
        invert.setButtonText (TRANS ("Louder lowers it"));
        invert.setToggleState (m.invert, juce::dontSendNotification);
        invert.onClick = [this] { m.invert = invert.getToggleState(); push(); };
        setup (rate, rateLabel, TRANS ("Rate"), 0.0, 1.0, 0.0, "");
        setupRate();
        setup (depth, depthLabel, TRANS ("Depth"), 0.0, volume ? 24.0 : 100.0, volume ? m.depth : m.depth * 100.0, volume ? " dB" : " %");
        depth.setNumDecimalPlacesToDisplay (volume ? 1 : 0);
        setup (center, centerLabel, TRANS ("Centre"), 0.0, 100.0, m.center * 100.0, " %");
        setup (phase, phaseLabel, TRANS ("Phase"), 0.0, 100.0, m.phase * 100.0, " %");
        setup (attack, attackLabel, TRANS ("Attack"), 1.0, 2000.0, m.attack, " ms");
        setup (release, releaseLabel, TRANS ("Release"), 1.0, 5000.0, m.release, " ms");
        attack.setSkewFactorFromMidPoint (100.0);
        release.setSkewFactorFromMidPoint (400.0);
        rate.onValueChange = [this] { m.rate = rate.getValue(); push(); };
        depth.onValueChange = [this, volume] { m.depth = volume ? depth.getValue() : depth.getValue() / 100.0; push(); };
        center.onValueChange = [this] { m.center = center.getValue() / 100.0; push(); };
        phase.onValueChange = [this] { m.phase = phase.getValue() / 100.0; push(); };
        attack.onValueChange = [this] { m.attack = attack.getValue(); push(); };
        release.onValueChange = [this] { m.release = release.getValue(); push(); };
        on.setButtonText (TRANS ("On"));
        on.setToggleState (m.on, juce::dontSendNotification);
        on.onClick = [this] { m.on = on.getToggleState(); push(); };
        removeButton.setButtonText (TRANS ("Remove"));
        removeButton.onClick = [this]
        {
            onRemove();
            if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
                box->dismiss();
        };
        title.setText (TRANS ("LFO") + ": " + m.name, juce::dontSendNotification);
        title.setColour (juce::Label::textColourId, ink);
        title.setFont (title.getFont().boldened());
        for (auto* c : std::initializer_list<juce::Component*> { &title, &source, &shape, &sync, &invert, &on, &removeButton })
            addAndMakeVisible (c);
        layout();
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (10);
        title.setBounds (r.removeFromTop (24));
        r.removeFromTop (4);
        if (tracks.size() > 0)
        {
            source.setBounds (r.removeFromTop (26));
            r.removeFromTop (4);
        }
        const bool follows = m.source.isNotEmpty();
        auto row = [&r] (juce::Label& l, juce::Slider& s)
        {
            auto line = r.removeFromTop (26);
            l.setBounds (line.removeFromLeft (62));
            s.setBounds (line);
            r.removeFromTop (2);
        };
        if (! follows)
        {
            shape.setBounds (r.removeFromTop (26));
            r.removeFromTop (4);
            sync.setBounds (r.removeFromTop (24));
            r.removeFromTop (4);
            row (rateLabel, rate);
        }
        else
        {
            invert.setBounds (r.removeFromTop (24));
            r.removeFromTop (4);
        }
        row (depthLabel, depth);
        if (m.isParam())
            row (centerLabel, center);
        if (! follows)
            row (phaseLabel, phase);
        else
        {
            row (attackLabel, attack);
            row (releaseLabel, release);
        }
        r.removeFromTop (4);
        auto bottom = r.removeFromTop (28);
        removeButton.setBounds (bottom.removeFromRight (90));
        on.setBounds (bottom);
    }

private:
    // what shows depends on the source; the box is as tall as it needs
    void layout()
    {
        const bool follows = m.source.isNotEmpty(), param = m.isParam();
        source.setVisible (! tracks.empty());
        for (auto* c : std::initializer_list<juce::Component*> { &shape, &sync, &rateLabel, &rate, &phaseLabel, &phase })
            c->setVisible (! follows);
        for (auto* c : std::initializer_list<juce::Component*> { &invert, &attackLabel, &attack, &releaseLabel, &release })
            c->setVisible (follows);
        center.setVisible (param);
        centerLabel.setVisible (param);
        int rows = 1 + (param ? 1 : 0);   // depth, centre
        int height = 20 + 24 + 4 + (tracks.empty() ? 0 : 30) + 4 + 28;
        if (follows)
            height += 28 + 28 * (rows + 2);
        else
            height += 30 + 28 + 28 * (rows + 2);
        setSize (320, height);
    }

    void setup (juce::Slider& s, juce::Label& l, const juce::String& text, double lo, double hi, double value, const juce::String& suffix)
    {
        s.setSliderStyle (juce::Slider::LinearHorizontal);
        s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 72, 20);
        s.setRange (lo, hi, hi > 50.0 ? 1.0 : 0.01);
        s.setValue (value, juce::dontSendNotification);
        s.setTextValueSuffix (suffix);
        l.setText (text, juce::dontSendNotification);
        l.setColour (juce::Label::textColourId, ink);
        addAndMakeVisible (s);
        addAndMakeVisible (l);
    }

    void setupRate()
    {
        rate.setRange (m.minRate(), m.maxRate(), m.sync ? 0.0625 : 0.01);
        rate.setSkewFactorFromMidPoint (m.sync ? 4.0 : 2.0);
        rate.setTextValueSuffix (m.sync ? TRANS (" beats") : " Hz");
        rate.setValue (m.rate, juce::dontSendNotification);
        rate.setTooltip (m.sync ? TRANS ("Beats in one cycle") : TRANS ("Cycles in a second"));
    }

    void push() { onChange (m); }

    Modulator m;
    Sources tracks;
    std::function<void (const Modulator&)> onChange;
    std::function<void()> onRemove;
    juce::Label title, rateLabel, depthLabel, centerLabel, phaseLabel, attackLabel, releaseLabel;
    juce::ComboBox source, shape;
    juce::ToggleButton sync, invert, on;
    juce::Slider rate, depth, center, phase, attack, release;
    juce::TextButton removeButton;
};
}

void TrackHeader::showEnvelopeMenu()
{
    auto* t = track();
    if (t == nullptr)
        return;

    struct Item { juce::String target, name; };
    std::vector<Item> items;
    auto shown = [t] (const juce::String& target)
    {
        auto it = std::find_if (t->envelopes.begin(), t->envelopes.end(), [&] (auto& e) { return e.target == target; });
        return it != t->envelopes.end() && it->shown;
    };
    juce::PopupMenu menu;
    menu.addSectionHeader (TRANS ("Automation mode"));
    const juce::String modes[] { TRANS ("Trim/Read (envelopes are added to the fader)"), TRANS ("Read"), TRANS ("Touch"), TRANS ("Latch"), TRANS ("Write") };
    for (int m = 0; m < 5; ++m)
        menu.addItem (5000 + m, modes[m], true, t->autoMode == m);
    menu.addItem (6000, TRANS ("Show take lanes"), true, t->takeLanes);
    menu.addSectionHeader (TRANS ("Show envelope"));
    for (auto& [target, name] : { std::pair<const char*, juce::String> { "volume", TRANS ("Volume") }, { "pan", TRANS ("Pan") }, { "mute", TRANS ("Mute") } })
    {
        items.push_back ({ target, name });
        menu.addItem ((int) items.size(), name, true, shown (target));
    }
    for (auto& slot : t->plugins)
        if (auto* instance = app.engine->getPluginInstance (slot.id))
        {
            juce::PopupMenu sub;
            auto& params = instance->getParameters();
            for (int i = 0; i < params.size(); ++i)
                if (params[i]->isAutomatable())
                {
                    const auto target = "plugin:" + slot.id.toString() + ":" + juce::String (i);
                    items.push_back ({ target, slot.desc.name + ": " + params[i]->getName (40) });
                    sub.addItem ((int) items.size(), params[i]->getName (40), true, shown (target));
                }
            if (sub.getNumItems() > 0)
                menu.addSubMenu (slot.desc.name, sub);
        }

    // the same things again, for an LFO
    std::vector<Item> lfoItems;
    auto lfoOn = [t] (const juce::String& target)
    {
        auto it = std::find_if (t->modulators.begin(), t->modulators.end(), [&] (auto& m) { return m.target == target; });
        return it != t->modulators.end() && it->on;
    };
    menu.addSectionHeader (TRANS ("LFO"));
    for (auto& [target, name] : { std::pair<const char*, juce::String> { "volume", TRANS ("Volume") }, { "pan", TRANS ("Pan") } })
    {
        lfoItems.push_back ({ target, name });
        menu.addItem (10000 + (int) lfoItems.size(), name, true, lfoOn (target));
    }
    for (auto& slot : t->plugins)
        if (auto* instance = app.engine->getPluginInstance (slot.id))
        {
            juce::PopupMenu sub;
            auto& params = instance->getParameters();
            for (int i = 0; i < params.size(); ++i)
                if (params[i]->isAutomatable())
                {
                    const auto target = "plugin:" + slot.id.toString() + ":" + juce::String (i);
                    lfoItems.push_back ({ target, slot.desc.name + ": " + params[i]->getName (40) });
                    sub.addItem (10000 + (int) lfoItems.size(), params[i]->getName (40), true, lfoOn (target));
                }
            if (sub.getNumItems() > 0)
                menu.addSubMenu (slot.desc.name + " (LFO)", sub);
        }

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&env), [this, id = trackId, items, lfoItems] (int result)
    {
        auto* tr = app.project.findTrack (id);
        if (tr != nullptr && result > 10000 && result - 10001 < (int) lfoItems.size())
        {
            const auto& item = lfoItems[(size_t) result - 10001];
            Modulator start;
            if (auto it = std::find_if (tr->modulators.begin(), tr->modulators.end(), [&] (auto& m) { return m.target == item.target; }); it != tr->modulators.end())
                start = *it;
            else
            {
                start.target = item.target;
                start.name = item.name;
                start.depth = item.target == "volume" ? 3.0 : 0.25;
                if (start.isParam())
                {
                    const auto parts = juce::StringArray::fromTokens (item.target, ":", "");
                    if (auto* instance = app.engine->getPluginInstance (juce::Uuid (parts[1])); instance != nullptr && parts[2].getIntValue() < instance->getParameters().size())
                        start.center = instance->getParameters()[parts[2].getIntValue()]->getValue();
                }
            }
            auto started = std::make_shared<bool> (false);   // one undo step for the whole sitting with the box
            LfoBox::Sources others;
            for (auto& o : app.project.tracks)
                if (o->id != id && ! app.project.isFolder (o->id))
                    others.emplace_back (o->id.toString(), o->name);
            juce::CallOutBox::launchAsynchronously (std::make_unique<LfoBox> (start, others,
                [this, id, started] (const Modulator& m)
                {
                    auto* x = app.project.findTrack (id);
                    if (x == nullptr)
                        return;
                    if (! *started)
                    {
                        app.project.checkpoint();
                        *started = true;
                    }
                    auto at = std::find_if (x->modulators.begin(), x->modulators.end(), [&] (auto& o) { return o.target == m.target; });
                    if (at == x->modulators.end())
                    {
                        x->modulators.push_back (m);
                        x->modulators.back().id = juce::Uuid();
                    }
                    else
                    {
                        const auto keep = at->id;
                        *at = m;
                        at->id = keep;
                    }
                    app.project.sendAutomation();
                },
                [this, id, target = item.target]
                {
                    if (auto* x = app.project.findTrack (id))
                    {
                        app.project.checkpoint();
                        std::erase_if (x->modulators, [&] (auto& o) { return o.target == target; });
                        app.project.sendAutomation();
                    }
                }), env.getScreenBounds(), nullptr);
            return;
        }
        if (tr != nullptr && result == 6000)
        {
            tr->takeLanes = ! tr->takeLanes;
            app.project.sendAutomation();
            return;
        }
        if (tr != nullptr && result >= 5000 && result < 5005)
        {
            tr->autoMode = result - 5000;
            app.project.sendAutomation();
            return;
        }
        if (tr == nullptr || result < 1 || result > (int) items.size())
            return;
        const auto& item = items[(size_t) result - 1];
        auto it = std::find_if (tr->envelopes.begin(), tr->envelopes.end(), [&] (auto& e) { return e.target == item.target; });
        if (it != tr->envelopes.end())
            it->shown = ! it->shown;
        else
        {
            Envelope e;
            e.target = item.target;
            e.name = item.name;
            tr->envelopes.push_back (std::move (e));
        }
        app.project.sendAutomation();
    });
}

void TrackHeader::showInputMenu()
{
    auto* t = track();
    if (t == nullptr)
        return;

    juce::StringArray names;
    if (auto* device = app.engine->deviceManager.getCurrentAudioDevice())
        names = device->getInputChannelNames();
    const int active = names.size();
    const bool audio = t->input == Track::Input::audio;

    juce::PopupMenu menu;
    menu.addSectionHeader (TRANS ("Audio input"));
    if (active == 0)
        menu.addItem (1, TRANS ("No input channels"), false);
    for (int i = 0; i < active; ++i)
        menu.addItem (100 + i, TRANS ("Mono: ") + names[i], true, audio && ! t->inputStereo && t->inputChannel == i);
    for (int i = 0; i + 1 < active; i += 2)
        menu.addItem (200 + i, TRANS ("Stereo: ") + names[i] + " + " + names[i + 1], true, audio && t->inputStereo && t->inputChannel == i);
    menu.addSectionHeader (TRANS ("MIDI input"));
    menu.addItem (300, TRANS ("MIDI keyboards (all devices)"), true, ! audio);

    const auto id = trackId;
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&rec), [this, id] (int result)
    {
        auto* tr = app.project.findTrack (id);
        if (tr == nullptr || result < 100)
            return;
        tr->moreInputs.clear();   // the menu chooses the one input of the track
        if (result == 300)
            tr->input = Track::Input::midi;
        else
        {
            tr->input = Track::Input::audio;
            tr->inputStereo = result >= 200;
            tr->inputChannel = result % 100;
        }
        app.project.sendMix();
        refresh();
    });
}

// ============================================================== TimelineView

TimelineView::TimelineView (AppState& a) : app (a)
{
    app.project.listeners.add (this);
    app.selectionChanged.addChangeListener (this);
    app.mediaLoaded.addChangeListener (this);

    headerWidth = juce::jlimit (200, 520, app.props.getUserSettings()->getIntValue ("headerWidth", 230));
    hBar.addListener (this);
    vBar.addListener (this);
    addChildComponent (masterHeader);
    addChildComponent (backButton);
    backButton.onClick = [this] { juce::MessageManager::callAsync ([this, safe = juce::Component::SafePointer<TimelineView> (this)] { if (safe != nullptr) tell (app, app.closeSubproject()); }); };
    addAndMakeVisible (hBar);
    addAndMakeVisible (vBar);
    hBar.setAutoHide (false);
    vBar.setAutoHide (false);

    rebuildHeaders();
    startTimerHz (30);
}

TimelineView::~TimelineView()
{
    app.project.listeners.remove (this);
    app.selectionChanged.removeChangeListener (this);
    app.mediaLoaded.removeChangeListener (this);
}

double TimelineView::playhead() const { return app.engine->getPositionSeconds(); }

juce::Rectangle<int> TimelineView::lanesArea() const
{
    return { headerWidth, lanesTop(), juce::jmax (0, getWidth() - headerWidth - barSize), juce::jmax (0, getHeight() - lanesTop() - barSize) };
}

int TimelineView::shownEnvelopes (const Track& t) const
{
    return (int) std::count_if (t.envelopes.begin(), t.envelopes.end(), [] (auto& e) { return e.shown; });
}

int TimelineView::laneTop (int index) const
{
    if (app.project.visibleRow (index) < 0)
        return -1000000;   // a track in a closed folder is off the screen
    int y = lanesTop() - scrollY;
    for (int i = 0; i < index; ++i)
        if (app.project.visibleRow (i) >= 0)
            y += blockHeight (i);
    return y;
}

int TimelineView::contentHeight() const
{
    int h = 0;
    for (int i = 0; i < (int) app.project.tracks.size(); ++i)
        if (app.project.visibleRow (i) >= 0)
            h += blockHeight (i);
    return h;
}

int TimelineView::trackIndexAt (int y) const   // only the track's own lane, not its envelope lanes
{
    if (y < lanesTop())
        return -1;
    int top = lanesTop() - scrollY;
    for (int i = 0; i < (int) app.project.tracks.size(); ++i)
    {
        if (app.project.visibleRow (i) < 0)
            continue;
        if (y >= top && y < top + trackHeight (i))
            return i;
        top += blockHeight (i);
    }
    return -1;
}

int TimelineView::trackEdgeAt (juce::Point<int> p) const
{
    if (p.y < lanesTop())
        return -1;
    for (int i = 0; i < (int) app.project.tracks.size(); ++i)
        if (app.project.visibleRow (i) >= 0 && ! app.project.halvedByFolder (*app.project.tracks[(size_t) i]) && std::abs (p.y - (laneTop (i) + trackHeight (i))) <= 3)
            return i;
    return -1;
}

juce::Rectangle<float> TimelineView::clipRect (int trackIndex, const Clip& c) const
{
    const float x1 = xAtTime (c.start), x2 = xAtTime (c.end());
    return { x1, (float) laneTop (trackIndex) + 4.0f, juce::jmax (2.0f, x2 - x1), (float) trackHeight (trackIndex) - 8.0f };
}

bool TimelineView::hitClip (juce::Point<int> p, Track*& track, Clip*& clip, int& trackIndex) const
{
    trackIndex = trackIndexAt (p.y);
    if (trackIndex < 0 || p.x < headerWidth)
        return false;
    track = app.project.tracks[(size_t) trackIndex].get();
    for (auto it = track->clips.rbegin(); it != track->clips.rend(); ++it)
        if (clipRect (trackIndex, *it).contains (p.toFloat()))
        {
            clip = &*it;
            return true;
        }
    return false;
}

double TimelineView::gridStep (double at) const
{
    const auto seg = app.project.tempoAt (at);
    const double spb = seg.secondsPerBeat();
    if (app.project.gridDiv > 0)
    {
        const double step = spb * (double) seg.den / (double) app.project.gridDiv;
        return seg.glide ? juce::jmin (step, spb) : step;   // every beat of a gradual change has its own tempo
    }
    if (seg.glide)
        return spb * (0.125 * spb * pps >= 14.0 ? 0.125 : 0.25 * spb * pps >= 14.0 ? 0.25 : 0.5 * spb * pps >= 14.0 ? 0.5 : 1.0);
    for (double beats : { 0.125, 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0, 32.0, 64.0 })
        if (beats * spb * pps >= 14.0)
            return beats * spb;
    return 128.0 * spb;
}

double TimelineView::snapped (double t, bool bypass) const
{
    if (! app.project.snap || bypass)
        return t;
    const double step = gridStep (t);
    const auto seg = app.project.tempoAt (t);
    const double from = seg.start;   // the grid starts again at every tempo change
    auto best = from + std::round ((t - from) / step) * step;
    if (app.project.polyNum > 0 && ! seg.glide)   // the second signature: its beats run from the start of the tempo segment
    {
        const double beat = app.project.polyBeat (seg);
        const auto other = from + std::round ((t - from) / beat) * beat;
        if (std::abs (other - t) < std::abs (best - t))
            best = other;
    }
    return best;
}

void TimelineView::setScroll (double sec, int y)
{
    const int content = contentHeight();
    scrollSec = juce::jmax (0.0, sec);
    scrollY = juce::jlimit (0, juce::jmax (0, content - lanesArea().getHeight()), y);
    updateScrollBars();
    layoutHeaders();
    repaint();
}

void TimelineView::updateScrollBars()
{
    const auto lanes = lanesArea();
    const double visible = (double) lanes.getWidth() / pps;
    hBar.setRangeLimits (0.0, juce::jmax (60.0, app.project.length() + 30.0, scrollSec + visible));
    hBar.setCurrentRange (scrollSec, visible, juce::dontSendNotification);
    const double content = (double) contentHeight();
    vBar.setRangeLimits (0.0, juce::jmax (content, (double) lanes.getHeight()));
    vBar.setCurrentRange ((double) scrollY, (double) lanes.getHeight(), juce::dontSendNotification);
}

void TimelineView::scrollBarMoved (juce::ScrollBar* bar, double start)
{
    if (bar == &hBar)
        setScroll (start, scrollY);
    else
        setScroll (scrollSec, (int) start);
}

void TimelineView::rebuildHeaders()
{
    masterHeader.refresh();
    headers.clear();
    for (auto& t : app.project.tracks)
    {
        headers.push_back (std::make_unique<TrackHeader> (app, t->id));
        addAndMakeVisible (*headers.back());
    }
    layoutHeaders();
    updateScrollBars();
    repaint();
}

void TimelineView::openSubproject (const juce::Uuid& clipId)   // the song goes, so not while a click on its clip is handled
{
    juce::MessageManager::callAsync ([this, clipId, safe = juce::Component::SafePointer<TimelineView> (this)]
    {
        if (safe != nullptr)
            tell (app, app.openSubproject (clipId));
    });
}

void TimelineView::layoutHeaders()
{
    backButton.setBounds (6, 2, juce::jmin (130, headerWidth / 2), rulerHeight - 5);
    const auto lanes = lanesArea();
    masterHeader.setVisible (app.project.showMasterTrack);
    masterHeader.setBounds (0, rulerHeight, headerWidth - 4, masterRowHeight);
    masterHeader.toFront (false);   // above the track headers that are scrolled under it
    for (size_t i = 0; i < headers.size(); ++i)
    {
        const int top = laneTop ((int) i);
        const int indent = juce::jmin (3, app.project.depth (*app.project.tracks[i])) * 14;
        const int h = trackHeight ((int) i);
        headers[i]->setBounds (indent, top, headerWidth - 4 - indent, h);
        headers[i]->setVisible (top + h > lanesTop() && top < lanes.getBottom());
    }
}

void TimelineView::foldersChanged()
{
    for (auto& h : headers)
        h->refresh();
    setScroll (scrollSec, scrollY);
    updateScrollBars();
}

void TimelineView::structureChanged()
{
    const auto song = app.project.parentSession();
    backButton.setVisible (song != juce::File());
    backButton.setButtonText (juce::String::fromUTF8 ("\xe2\x80\xb9 ") + song.getParentDirectory().getFileName());
    backButton.setTooltip (TRANS ("Back to the song; the subproject is rendered if it changed"));
    rebuildHeaders();
    setScroll (scrollSec, scrollY);
}

void TimelineView::mixChanged()
{
    masterHeader.refresh();
    for (auto& h : headers)
        h->refresh();
    repaint();
}

void TimelineView::resized()
{
    hBar.setBounds (headerWidth, getHeight() - barSize, getWidth() - headerWidth - barSize, barSize);
    vBar.setBounds (getWidth() - barSize, lanesTop(), barSize, getHeight() - lanesTop() - barSize);
    setScroll (scrollSec, scrollY);
}

void TimelineView::timerCallback()
{
    for (auto& h : headers)
    {
        auto p = app.engine->takePeaks (h->trackId);
        app.peaks[h->trackId.toString()] = p;
        h->setPeaks (p.first, p.second);
    }
    app.masterPeaks = app.engine->takeMasterPeaks();
    masterHeader.setPeaks (app.masterPeaks.first, app.masterPeaks.second);

    const auto sel = app.hasTimeSelection() ? std::make_pair (app.selStart, app.selEnd) : std::make_pair (0.0, 0.0);
    if (sel != shownSelection)
    {
        shownSelection = sel;
        if (app.project.loopOn)   // Repeat plays the time selection; without one, the whole project
        {
            app.project.loopStart = sel.first;
            app.project.loopEnd = sel.second;
            app.project.sendSettings();
        }
        if (app.project.punchOn)   // the punch is the time selection too
        {
            app.project.punchStart = sel.first;
            app.project.punchEnd = sel.second;
        }
    }

    const double ph = playhead();
    if (app.engine->isPlaying() && following)
    {
        const double visible = (double) lanesArea().getWidth() / pps;
        if (ph > scrollSec + visible - 0.05 * visible || ph < scrollSec)
            setScroll (juce::jmax (0.0, ph - visible * 0.1), scrollY);
    }

    const int x = (int) xAtTime (ph);
    if (x != lastPlayheadX)
    {
        repaint (lastPlayheadX - 30, 0, 38, getHeight());
        repaint (x - 30, 0, 38, getHeight());
        lastPlayheadX = x;
    }
    if (app.engine->isRecording())   // only the take in progress changes
    {
        const int x1 = (int) xAtTime (ph - app.engine->recordingLength()) - 3, x2 = (int) xAtTime (ph) + 3;
        repaint (lanesArea().getIntersection (juce::Rectangle<int> (x1, 0, x2 - x1, getHeight())));
    }
}

// ---------------------------------------------------------------- painting

void TimelineView::paintGrid (juce::Graphics& g, juce::Rectangle<int> area)
{
    const double t0 = timeAtX ((float) area.getX()), t1 = timeAtX ((float) area.getRight());
    for (auto& seg : app.project.tempoSegments())
    {
        if (seg.end <= t0 || seg.start >= t1)
            continue;
        const double spb = seg.secondsPerBeat();
        const double pxBeat = pps * spb;
        const double num = (double) seg.num;
        const double stepBeats = pxBeat >= 10.0 ? 1.0 : pxBeat * num >= 10.0 ? num : pxBeat * num * 4.0 >= 10.0 ? num * 4.0 : num * 16.0;
        if (seg.glide && stepBeats > 1.0 && (seg.firstBeat != 0 || seg.firstBar % (juce::int64) (stepBeats / num) != 0))
            continue;   // no line on this beat of a gradual change
        const auto first = (juce::int64) std::floor ((juce::jmax (t0, seg.start) - seg.start) / spb / stepBeats);
        const auto last = (juce::int64) std::ceil ((juce::jmin (t1, seg.end) - seg.start) / spb / stepBeats);

        for (auto i = first; i <= last; ++i)
        {
            const double beat = (double) i * stepBeats;
            const double time = seg.start + beat * spb;
            if (time >= seg.end - 1.0e-9)
                break;
            const float x = xAtTime (time);
            const bool bar = std::fmod (beat + (double) seg.firstBeat, num) == 0.0;
            g.setColour (ink.withAlpha (bar ? 0.16f : 0.06f));
            g.fillRect (x, (float) area.getY(), 1.0f, (float) area.getHeight());
            const int div = app.project.gridDiv;
            if (div > 0)   // the chosen grid: its lines inside this stretch, when there is room for them
            {
                const double sub = (double) seg.den / (double) div;   // in beats
                if (sub < stepBeats && pxBeat * sub >= 6.0)
                {
                    g.setColour (ink.withAlpha (0.03f));
                    for (double b = beat + sub; b < beat + stepBeats - 1.0e-9 && seg.start + b * spb < seg.end; b += sub)
                        g.fillRect (xAtTime (seg.start + b * spb), (float) area.getY(), 1.0f, (float) area.getHeight());
                }
            }
            else if (stepBeats == 1.0 && pxBeat / 4.0 >= 12.0)
            {
                g.setColour (ink.withAlpha (0.03f));
                for (int q = 1; q < 4; ++q)
                    g.fillRect (x + (float) (pxBeat * q / 4.0), (float) area.getY(), 1.0f, (float) area.getHeight());
            }
        }

        if (app.project.polyNum > 0 && ! seg.glide)   // the second time signature: its bars strong, its beats light when there is room
        {
            const double beat = app.project.polyBeat (seg);
            const bool beats = beat * pps >= 6.0;
            for (auto k = (juce::int64) std::floor ((juce::jmax (t0, seg.start) - seg.start) / beat); seg.start + (double) k * beat < juce::jmin (t1, seg.end - 1.0e-9); ++k)
            {
                const bool bar = k % app.project.polyNum == 0;
                if (! bar && ! beats)
                    continue;
                g.setColour (teal.withAlpha (bar ? 0.6f : 0.25f));
                g.fillRect (xAtTime (seg.start + (double) k * beat), (float) area.getY(), 1.0f, (float) area.getHeight());
            }
        }
    }
}

namespace
{
// One row of the fade shape menu: a small picture of the curve, ticked when it is the current one
class FadeShapeItem : public juce::PopupMenu::CustomComponent
{
public:
    FadeShapeItem (int s, bool in, bool current) : shape (s), fadeIn (in), ticked (current) {}

    void getIdealSize (int& w, int& h) override
    {
        w = 200;
        h = 34;
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        if (isItemHighlighted())
        {
            g.setColour (orange.withAlpha (0.16f));
            g.fillRect (r);
        }
        if (ticked)
        {
            juce::Path tick;
            tick.startNewSubPath (14.0f, r.getCentreY());
            tick.lineTo (19.0f, r.getCentreY() + 5.0f);
            tick.lineTo (27.0f, r.getCentreY() - 6.0f);
            g.setColour (ink);
            g.strokePath (tick, juce::PathStrokeType (2.0f));
        }

        auto icon = r.withTrimmedLeft (38.0f).reduced (0.0f, 4.0f).withTrimmedRight (14.0f);
        g.setColour (cardTop);
        g.fillRect (icon);
        juce::Path area, curve;
        const int n = 24;
        for (int k = 0; k <= n; ++k)
        {
            const float t = (float) k / (float) n, x = icon.getX() + icon.getWidth() * t;
            const float y = icon.getBottom() - fadeGain (shape, fadeIn ? t : 1.0f - t) * icon.getHeight();
            if (k == 0)
            {
                area.startNewSubPath (x, icon.getY());
                curve.startNewSubPath (x, y);
                area.lineTo (x, y);
            }
            else
            {
                area.lineTo (x, y);
                curve.lineTo (x, y);
            }
        }
        area.closeSubPath();
        g.setColour (groove);
        g.fillPath (area);
        g.setColour (ink);
        g.strokePath (curve, juce::PathStrokeType (1.2f));
        g.drawRect (icon, 1.0f);
    }

private:
    int shape;
    bool fadeIn, ticked;
};
}

int TimelineView::fadeZone (juce::Point<int> p, int trackIndex, const Clip& c) const
{
    if (c.type != Clip::Type::audio)
        return 0;
    const auto r = clipRect (trackIndex, c);
    if ((float) p.y > r.getY() + 24.0f)
        return 0;
    if ((float) p.x <= r.getX() + juce::jmax (16.0f, (float) (c.fadeIn * pps) + 10.0f))
        return 1;
    if ((float) p.x >= r.getRight() - juce::jmax (16.0f, (float) (c.fadeOut * pps) + 10.0f))
        return 2;
    return 0;
}

void TimelineView::showFadeMenu (const juce::Uuid& clipId, bool in, juce::Point<int> where)
{
    auto* c = app.project.findClip (clipId);
    if (c == nullptr)
        return;
    const int current = in ? c->fadeInShape : c->fadeOutShape;
    const bool lowPass = in ? c->fadeInLowPass : c->fadeOutLowPass;

    juce::PopupMenu menu;
    for (int s = 0; s < numFadeShapes; ++s)
        menu.addCustomItem (s + 1, std::make_unique<FadeShapeItem> (s, in, s == current), nullptr);
    menu.addSeparator();
    menu.addItem (20, TRANS ("Low pass fade"), true, lowPass);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ where.x, where.y, 1, 1 }),
                        [this, safe = juce::Component::SafePointer<TimelineView> (this), clipId, in] (int r)
    {
        if (safe == nullptr || r == 0)
            return;
        auto* clip = app.project.findClip (clipId);
        if (clip == nullptr)
            return;
        app.project.checkpoint();
        if (r >= 1 && r <= numFadeShapes)
            (in ? clip->fadeInShape : clip->fadeOutShape) = r - 1;
        else if (r == 20)
            (in ? clip->fadeInLowPass : clip->fadeOutLowPass) = ! (in ? clip->fadeInLowPass : clip->fadeOutLowPass);
        app.project.sendClips();
    });
}

juce::Point<float> TimelineView::fadeHandle (int trackIndex, const Clip& c, bool in) const
{
    const auto r = clipRect (trackIndex, c);
    const float y = r.getY() + 11.0f;
    return in ? juce::Point<float> (r.getX() + (float) (c.fadeIn * pps) + 5.0f, y)
              : juce::Point<float> (r.getRight() - (float) (c.fadeOut * pps) - 5.0f, y);
}

juce::Rectangle<float> TimelineView::clipLabel (int trackIndex, const Clip& c) const
{
    const auto r = clipRect (trackIndex, c);
    return { juce::jmax (r.getX() + (c.type == Clip::Type::audio ? 18.0f : 7.0f), (float) lanesArea().getX() + 5.0f), r.getY() + (r.getHeight() >= 34.0f ? 0.0f : 2.0f), 320.0f, 16.0f };
}

juce::Rectangle<float> TimelineView::fxButton (int trackIndex, const Clip& c) const
{
    const auto box = clipLabel (trackIndex, c).removeFromLeft (22.0f);
    return c.type == Clip::Type::audio && box.getRight() + 12.0f <= clipRect (trackIndex, c).getRight() ? box : juce::Rectangle<float>();
}

bool TimelineView::hitFxButton (juce::Point<int> p, juce::Uuid& clipId) const
{
    Track* t = nullptr;
    Clip* c = nullptr;
    int idx = 0;
    if (! lanesArea().contains (p) || ! hitClip (p, t, c, idx) || t->frozen || hitFadeHandle (p, idx, *c) != 0 || ! fxButton (idx, *c).contains (p.toFloat()))
        return false;
    clipId = c->id;
    return true;
}

int TimelineView::hitFadeHandle (juce::Point<int> p, int trackIndex, const Clip& c) const
{
    if (c.type != Clip::Type::audio)
        return 0;
    for (bool in : { true, false })
        if (fadeHandle (trackIndex, c, in).getDistanceFrom (p.toFloat()) <= 8.0f)
            return in ? 1 : 2;
    return 0;
}

void TimelineView::paintCrossfades (juce::Graphics& g, const Track& track, int trackIndex)
{
    std::vector<const Clip*> audio;
    for (auto& c : track.clips)
        if (c.type == Clip::Type::audio)
            audio.push_back (&c);
    std::sort (audio.begin(), audio.end(), [] (auto* a, auto* b) { return a->start < b->start; });

    for (size_t i = 0; i < audio.size(); ++i)
        for (size_t j = i + 1; j < audio.size(); ++j)
        {
            const auto& a = *audio[i];
            const auto& b = *audio[j];
            if (b.start >= a.end())
                break;
            if (b.start > a.start && b.end() > a.end())
            {
                const float x1 = xAtTime (b.start), x2 = xAtTime (a.end());
                const float top = (float) laneTop (trackIndex) + 22.0f, bottom = (float) laneTop (trackIndex) + (float) trackHeight (trackIndex) - 6.0f;
                g.setColour (juce::Colours::white.withAlpha (0.45f));
                g.fillRect (x1, top, x2 - x1, bottom - top);
                g.setColour (ink.withAlpha (0.75f));
                juce::Path out, in;
                out.startNewSubPath (x1, top);   // the first clip fades out ...
                in.startNewSubPath (x1, bottom); // ... while the second fades in
                for (int k = 1; k <= 16; ++k)
                {
                    const float t = (float) k / 16.0f, x = x1 + (x2 - x1) * t;
                    const float g1 = fadeGain (a.fadeOutShape, 1.0f - t, true), g2 = fadeGain (b.fadeInShape, t, true);
                    out.lineTo (x, bottom - (bottom - top) * g1);
                    in.lineTo (x, bottom - (bottom - top) * g2);
                }
                g.strokePath (out, juce::PathStrokeType (1.6f));
                g.strokePath (in, juce::PathStrokeType (1.6f));
            }
        }
}

void TimelineView::paintStretchMarkers (juce::Graphics& g, const juce::Rectangle<float>& r, const Clip& c)
{
    juce::Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (r.toNearestInt());
    g.setColour (orange);
    for (auto& m : c.stretch)
    {
        const float x = xAtTime (c.start + m.pos);
        if (x < r.getX() || x > r.getRight())
            continue;
        g.fillRect (x - 0.5f, r.getY() + 3.0f, 1.0f, r.getHeight() - 6.0f);
        juce::Path flag;   // the handle at the bottom
        flag.addTriangle (x - 5.0f, r.getBottom() - 1.0f, x + 5.0f, r.getBottom() - 1.0f, x, r.getBottom() - 10.0f);
        g.fillPath (flag);
    }
}

int TimelineView::hitStretchMarker (juce::Point<int> p, int trackIndex, const Clip& c) const
{
    if (c.type != Clip::Type::audio)
        return -1;
    const auto r = clipRect (trackIndex, c);
    if ((float) p.y < r.getBottom() - 16.0f)
        return -1;
    for (size_t i = 0; i < c.stretch.size(); ++i)
        if (std::abs (xAtTime (c.start + c.stretch[i].pos) - (float) p.x) <= 5.0f)
            return (int) i;
    return -1;
}

std::vector<std::pair<juce::Rectangle<float>, Chord>> TimelineView::chordBoxes (int trackIndex, const Clip& c) const
{
    std::vector<std::pair<juce::Rectangle<float>, Chord>> boxes;
    const auto r = clipRect (trackIndex, c);
    const auto nameFont = font (12.0f, true);
    float free = r.getX();   // a name that would cover the one before it is left out until the view is zoomed in
    for (auto& ch : clipChords (app.project, c))
    {
        const float x = xAtTime (c.start + ch.start) + 1.0f;
        const float w = juce::GlyphArrangement::getStringWidth (nameFont, ch.name) + 8.0f;
        if (x < free || x > (float) lanesArea().getRight())
            continue;
        boxes.push_back ({ { x, r.getY() + juce::jmin (19.0f, r.getHeight() - 16.0f), w, 15.0f }, ch });
        free = x + w + 2.0f;
    }
    return boxes;
}

bool TimelineView::chordAt (juce::Point<int> p, int trackIndex, const Clip& c, Chord& found) const
{
    for (auto& [box, chord] : chordBoxes (trackIndex, c))
        if (box.contains (p.toFloat()))
        {
            found = chord;
            return true;
        }
    return false;
}

void TimelineView::editChord (const juce::Uuid& clipId, double pos, const juce::String& current)
{
    auto* w = new juce::AlertWindow (TRANS ("Chord"), TRANS ("An empty name removes the chord"), juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", current);
    w->addButton (TRANS ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (TRANS ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, safe = juce::Component::SafePointer<TimelineView> (this), clipId, pos, current, w] (int r)
    {
        const auto name = w->getTextEditorContents ("name").trim();
        if (safe != nullptr && r == 1 && name != current)
            app.setChord (clipId, pos, name);
    }), true);
    w->getTextEditor ("name")->grabKeyboardFocus();
    w->getTextEditor ("name")->selectAll();
}

void TimelineView::paintClip (juce::Graphics& g, const Track& track, int trackIndex, const Clip& c)
{
    const auto lanes = lanesArea();
    auto r = clipRect (trackIndex, c);
    if (r.getRight() < (float) lanes.getX() || r.getX() > (float) lanes.getRight())
        return;

    const bool sel = app.isSelected (c.id);
    const auto colour = grey (track.colour);
    
    const float radius = juce::jmin (6.0f, r.getWidth() * 0.5f);
    const float band = r.getHeight() >= 34.0f ? 16.0f : 0.0f;   // the name's strip, when there is room for it
    juce::Path shape;
    shape.addRoundedRectangle (r, radius);
    g.setColour (cardTop);
    g.fillPath (shape);
    g.setGradientFill (juce::ColourGradient (colour.withAlpha (sel ? 0.62f : 0.46f), 0.0f, r.getY(),
                                             colour.withAlpha (sel ? 0.36f : 0.22f), 0.0f, r.getBottom(), false));
    g.fillPath (shape);
    if (band > 0.0f)
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (shape);
        g.setColour (dark ? colour.darker (0.25f) : colour);
        g.fillRect (r.withHeight (band));
    }

    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (r.toNearestInt());

        auto body = r.withTrimmedTop (band).reduced (0.0f, 3.0f);
        g.setColour (ink.withAlpha (0.18f));
        g.fillRect (r.getX(), body.getCentreY(), r.getWidth(), 1.0f);   // the zero line


        const auto xa = juce::jmax (body.getX(), (float) lanes.getX() - 2.0f), xb = juce::jmin (body.getRight(), (float) lanes.getRight() + 2.0f);
        if (xb > xa)
        {
            if (c.type == Clip::Type::audio)
            {
                const auto stretched = ! c.processed() ? juce::File() : app.project.stretchFile (c);   // the rendered sound, once it is made
                const bool rendered = stretched.existsAsFile();
                auto m = app.media.get (rendered ? stretched : c.file);
                if (m->ready)
                {
                    const bool spectral = app.project.clipSpectrum;
                    if (spectral)
                        app.media.needSpectrogram (m);
                    const bool spectrumReady = spectral && m->specState == 2;
                    auto drawMedia = [&] (juce::Graphics& gg, juce::Rectangle<int> area, double from, double to, float gain)
                    {
                        if (spectrumReady)
                            m->drawSpectrum (gg, area, from, to, gain);
                        else
                            m->draw (gg, area, from, to, gain);
                    };
                    g.setColour ((dark ? colour.brighter (0.5f) : colour.darker (0.55f)).withAlpha (0.9f));
                    const bool scaleAfter = spectrumReady && body.getHeight() >= 24.0f;
                    if (c.audioLoops())   // the file again and again: each repeat drawn from its start, with a mark where it begins
                    {
                        const double period = (double) m->length / m->rate;
                        const double dt1 = timeAtX (xb) - c.start;
                        for (double a = timeAtX (xa) - c.start; a < dt1;)
                        {
                            const double k = std::floor ((c.offset + a) / period);
                            const double wrap = (k + 1.0) * period - c.offset;
                            const double b = juce::jmin (dt1, wrap);
                            const float x0 = xAtTime (c.start + a), x1 = xAtTime (c.start + b);
                            if (x1 - x0 >= 0.5f)
                                drawMedia (g, juce::Rectangle<float> (x0, body.getY(), x1 - x0, body.getHeight()).toNearestInt(),
                                         (c.offset + a - k * period) * m->rate, (c.offset + b - k * period) * m->rate, juce::jmin (c.gain, 8.0f));
                            if (wrap < dt1 && wrap < c.length)
                                g.fillRect (xAtTime (c.start + wrap), body.getY(), 1.0f, body.getHeight());
                            if (b <= a)
                                break;
                            a = b;
                        }
                    }
                    else if (rendered || ! c.processed())
                    {
                        const double base = rendered ? 0.0 : c.offset;
                        const double from = (base + (timeAtX (xa) - c.start)) * m->rate;
                        const double to = (base + (timeAtX (xb) - c.start)) * m->rate;
                        drawMedia (g, juce::Rectangle<float> (xa, body.getY(), xb - xa, body.getHeight()).toNearestInt(), from, to,
                                 juce::jmin (c.gain, 8.0f));
                    }
                    else   // not rendered yet: the original, warped section by section to follow the markers
                    {
                        std::vector<double> edges { 0.0 };
                        for (auto& sm : c.stretch)
                            edges.push_back (sm.pos);
                        edges.push_back (juce::jmax (c.length, edges.back() + 1.0));
                        for (size_t i = 0; i + 1 < edges.size(); ++i)
                        {
                            const float x0 = juce::jmax (xa, xAtTime (c.start + edges[i])), x1 = juce::jmin (xb, xAtTime (c.start + edges[i + 1]));
                            if (x1 - x0 < 1.0f)
                                continue;
                            drawMedia (g, juce::Rectangle<float> (x0, body.getY(), x1 - x0, body.getHeight()).toNearestInt(),
                                     c.sourceAt (timeAtX (x0) - c.start) * m->rate, c.sourceAt (timeAtX (x1) - c.start) * m->rate, juce::jmin (c.gain, 8.0f));
                        }
                    }
                    if (scaleAfter)   // the pitch scale: a faint line and a label at the left edge of what is visible of the clip
                    {
                        const bool tall = body.getHeight() >= 80.0f;
                        const float x = juce::jmax (body.getX(), (float) lanes.getX()) + 2.0f;
                        g.setFont (font (9.0f));
                        std::vector<float> drawn;   // a label too close to one already drawn is left out, the main ones first
                        for (const double hz : { 1000.0, 100.0, 10000.0, 500.0, 200.0, 2000.0, 5000.0, 20000.0 })
                        {
                            const bool decade = hz == 100.0 || hz == 1000.0 || hz == 10000.0;
                            const double u = m->hzHeight (hz);
                            if (u <= 0.04 || u >= 0.97 || (! decade && ! tall))
                                continue;
                            const float y = body.getBottom() - (float) u * body.getHeight();
                            if (std::any_of (drawn.begin(), drawn.end(), [y] (float d) { return std::abs (d - y) < 13.0f; }))
                                continue;
                            drawn.push_back (y);
                            g.setColour (juce::Colours::white.withAlpha (decade ? 0.22f : 0.12f));
                            g.fillRect (xa, y, xb - xa, 1.0f);
                            const auto label = hz >= 1000.0 ? juce::String (hz / 1000.0, 0) + " k" : juce::String (hz, 0);
                            const juce::Rectangle<float> box (x, juce::jmax (body.getY(), y - 10.0f), 28.0f, 10.0f);   // above its line, but inside the picture
                            g.setColour (juce::Colours::black.withAlpha (0.7f));
                            g.drawText (label, box.translated (1.0f, 1.0f), juce::Justification::centredLeft, false);
                            g.setColour (juce::Colours::white.withAlpha (0.85f));
                            g.drawText (label, box, juce::Justification::centredLeft, false);
                        }
                    }
                }
                else
                {
                    g.setColour (inkDim);
                    g.setFont (font (11.0f));
                    g.drawText (m->tooBig ? TRANS ("not enough memory for this file") : m->failed ? TRANS ("cannot read file") : "loading...", body, juce::Justification::centred);
                }
            }
            else if (! c.notes.empty())
            {
                int lo = 127, hi = 0;
                for (auto& n : c.notes)
                {
                    lo = juce::jmin (lo, n.note);
                    hi = juce::jmax (hi, n.note);
                }
                const float rows = (float) juce::jmax (12, hi - lo + 1);
                const float h = body.getHeight() / rows;
                const auto ink2 = dark ? colour.brighter (0.6f) : colour.darker (0.55f);   // the notes, seen on either look
                g.setColour (ink2);
                for (auto& n : c.notes)
                {
                    const float nx = xAtTime (c.start + n.start), nw = juce::jmax (2.0f, (float) (n.length * pps));
                    g.fillRect (nx, body.getBottom() - (float) (n.note - lo + 1) * h, nw, juce::jmax (1.5f, h - 1.0f));
                }
                if (c.loopLength > 0.0)   // the repeats of the pattern, and a mark where each begins
                {
                    g.setColour (ink2.withAlpha (0.8f));
                    for (auto& n : c.repeatedNotes())
                    {
                        const float nx = xAtTime (c.start + n.start), nw = juce::jmax (2.0f, (float) (n.length * pps));
                        g.fillRect (nx, body.getBottom() - (float) (n.note - lo + 1) * h, nw, juce::jmax (1.5f, h - 1.0f));
                    }
                    g.setColour (ink.withAlpha (0.35f));
                    for (int k = 1; c.loopOrigin + k * c.loopLength < c.length && k < 2000; ++k)
                        g.fillRect (xAtTime (c.start + c.loopOrigin + k * c.loopLength), body.getY(), 1.0f, body.getHeight());
                }
            }
        }
    }

    // MIDI clips lying on each other play every note twice or more: hatch the shared part and count the clips
    if (c.type == Clip::Type::midi)
    {
        int stacked = 1;
        for (auto& o : track.clips)
        {
            if (o.id == c.id || o.type != Clip::Type::midi || o.end() <= c.start || o.start >= c.end())
                continue;
            ++stacked;
            const auto shared = r.getIntersection ({ xAtTime (o.start), r.getY(), (float) (o.length * pps), r.getHeight() });
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (shared.toNearestInt());
            g.setColour (red.withAlpha (0.55f));
            for (float x = shared.getX() - shared.getHeight(); x < shared.getRight(); x += 7.0f)
                g.drawLine (x, shared.getBottom(), x + shared.getHeight(), shared.getY(), 1.5f);
        }
        if (stacked > 1)
        {
            const juce::Rectangle<float> badge (juce::jmax (r.getX(), (float) lanes.getX()) + 3.0f, r.getY() + 3.0f, 30.0f, 15.0f);
            g.setColour (red);
            g.fillRoundedRectangle (badge, 3.0f);
            g.setColour (juce::Colours::white);
            g.setFont (font (11.0f, true));
            g.drawText (juce::String (juce::CharPointer_UTF8 ("\xc3\x97")) + juce::String (stacked), badge, juce::Justification::centred);
        }
    }

    if (c.type == Clip::Type::audio)
        paintStretchMarkers (g, r, c);

    if (c.type == Clip::Type::audio)
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (r.toNearestInt());
        const auto body = r.reduced (0.0f, 3.0f);
        const float fin = (float) (c.fadeIn * pps), fout = (float) (c.fadeOut * pps);
        auto shadeFade = [&] (float x0, float x1, int shape, bool in, bool lowPass)
        {
            juce::Path area, curve;
            const int n = 28;
            for (int k = 0; k <= n; ++k)
            {
                const float t = (float) k / (float) n, x = x0 + (x1 - x0) * t;
                const float y = body.getBottom() - fadeGain (shape, in ? t : 1.0f - t) * body.getHeight();
                if (k == 0)
                {
                    area.startNewSubPath (x, body.getY());
                    curve.startNewSubPath (x, y);
                    area.lineTo (x, y);
                }
                else
                {
                    area.lineTo (x, y);
                    curve.lineTo (x, y);
                }
            }
            area.closeSubPath();
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.fillPath (area);
            g.setColour (lowPass ? violet : colour.darker (0.5f));
            g.strokePath (curve, juce::PathStrokeType (1.4f));
        };
        if (fin > 1.5f)
            shadeFade (r.getX(), r.getX() + fin, c.fadeInShape, true, c.fadeInLowPass);
        if (fout > 1.5f)
            shadeFade (r.getRight() - fout, r.getRight(), c.fadeOutShape, false, c.fadeOutLowPass);
        for (bool in : { true, false })
        {
            const auto h = fadeHandle (trackIndex, c, in);
            g.setColour (juce::Colours::white.withAlpha (sel ? 1.0f : 0.7f));
            g.fillEllipse (h.x - 4.5f, h.y - 4.5f, 9.0f, 9.0f);
            g.setColour (colour.darker (0.5f));
            g.drawEllipse (h.x - 4.5f, h.y - 4.5f, 9.0f, 9.0f, 1.2f);
        }
    }

    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (r.toNearestInt());
        const auto onBand = (dark ? colour.darker (0.25f) : colour).getPerceivedBrightness() > 0.55f ? juce::Colour (0xff17202c) : juce::Colours::white;
        g.setColour (band > 0.0f ? onBand : ink.withAlpha (0.9f));
        g.setFont (font (12.0f, true));
        auto label = clipLabel (trackIndex, c);
        const bool hover = c.id == hoverClip;
        if (const auto button = fxButton (trackIndex, c); ! button.isEmpty() && (hover || ! c.plugins.empty()))   // always there when the clip has plugins
        {
            label.removeFromLeft (button.getWidth());
            const auto mark = button.withSizeKeepingCentre (20.0f, 12.0f);
            if (hover)
            {
                juce::Graphics::ScopedSaveState fill (g);
                g.setOpacity (hoverFx ? 0.45f : 0.2f);
                g.fillRoundedRectangle (mark, 3.0f);
            }
            g.drawRoundedRectangle (mark, 3.0f, 1.0f);
            g.setFont (font (9.0f, true));
            g.drawText ("FX", mark, juce::Justification::centred, false);
            g.setFont (font (12.0f, true));
            label.removeFromLeft (4.0f);
        }
        if (app.project.subprojectOf (c) != juce::File())
        {
            const auto mark = label.removeFromLeft (26.0f).withSizeKeepingCentre (26.0f, 12.0f);
            g.drawRoundedRectangle (mark, 3.0f, 1.0f);
            g.setFont (font (9.0f, true));
            g.drawText ("SUB", mark, juce::Justification::centred, false);
            g.setFont (font (12.0f, true));
            label.removeFromLeft (4.0f);
        }
        g.drawText (c.name, label, juce::Justification::centredLeft, false);
    }

    if (const auto boxes = chordBoxes (trackIndex, c); ! boxes.empty())
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (r.toNearestInt());
        g.setFont (font (12.0f, true));
        for (auto& [box, chord] : boxes)
        {
            g.setColour (cardTop.withAlpha (0.92f));
            g.fillRoundedRectangle (box, 4.0f);
            g.setColour (ink);
            g.drawText (chord.name, box, juce::Justification::centred, false);
        }
    }

    g.setColour (sel ? juce::Colours::white : colour.darker (0.25f).withAlpha (0.8f));
    g.drawRoundedRectangle (r.reduced (0.5f), radius, sel ? 2.0f : 1.0f);
    if (sel)
    {
        g.setColour (colour.darker (0.4f));
        g.drawRoundedRectangle (r.reduced (1.8f), juce::jmax (0.0f, radius - 1.5f), 1.0f);
        g.setColour (colour.withAlpha (0.35f));
        g.drawRoundedRectangle (r.expanded (1.5f), radius + 1.5f, 3.0f);
    }
}

void TimelineView::paintRuler (juce::Graphics& g)
{
    const auto w = getWidth();
    fillGradient (g, { 0.0f, 0.0f, (float) w, (float) rulerHeight }, 0.0f, frameTop, frameBottom);
    g.setColour (dark ? juce::Colour (0xff262626) : juce::Colours::white);
    g.fillRect (0, 0, w, 1);
    g.setColour (groove);
    g.fillRect (0, rulerHeight - 1, w, 1);

    g.setColour (inkDim);
    g.setFont (font (12.0f, true));
    const int nameX = backButton.isVisible() ? backButton.getRight() + 8 : 14;
    g.drawText (app.project.name, nameX, 0, headerWidth - 6 - nameX, rulerHeight - 2, juce::Justification::centredLeft, true);

    juce::Graphics::ScopedSaveState s (g);
    g.reduceClipRegion (headerWidth, 0, w - headerWidth - barSize, rulerHeight);

    const double t0 = timeAtX ((float) headerWidth), t1 = timeAtX ((float) w);

    for (auto& seg : app.project.tempoSegments())
    {
        if (seg.end <= t0 || seg.start >= t1)
            continue;
        const double barSec = seg.secondsPerBar(), pxBeat = pps * seg.secondsPerBeat();
        const int beatsPerBar = seg.num;
        int step = 1;
        while (pxBeat * beatsPerBar * step < 60.0)
            step *= 2;
        if (seg.glide && (seg.firstBeat != 0 || seg.firstBar % step != 0))
        {
            if (pxBeat >= 12.0 && step == 1)
            {
                g.setColour (ink.withAlpha (0.3f));
                g.fillRect (xAtTime (seg.start), (float) rulerHeight - 7.0f, 1.0f, 6.0f);
            }
            continue;
        }
        const auto firstBar = (juce::int64) std::floor ((juce::jmax (t0, seg.start) - seg.start) / barSec / step) * step;
        for (auto b = firstBar; seg.start + (double) b * barSec <= juce::jmin (t1, seg.end - 1.0e-9); b += step)
        {
            const double time = seg.start + (double) b * barSec;
            const float x = xAtTime (time);
            g.setColour (ink.withAlpha (0.55f));
            g.fillRect (x, (float) rulerHeight - 12.0f, 1.0f, 11.0f);
            g.setColour (ink);
            g.setFont (font (11.0f, true));
            g.drawText (juce::String (seg.firstBar + b + 1), (int) x + 3, 0, 40, 12, juce::Justification::centredLeft, false);
            const int secs = (int) time;
            g.setColour (inkDim);
            g.setFont (font (9.0f));
            g.drawText (juce::String (secs / 60) + ":" + juce::String (secs % 60).paddedLeft ('0', 2), (int) x + 3, 12, 50, 10, juce::Justification::centredLeft, false);
            if (pxBeat >= 12.0 && step == 1 && ! seg.glide)
                for (int q = 1; q < beatsPerBar; ++q)
                {
                    g.setColour (ink.withAlpha (0.3f));
                    g.fillRect (x + (float) (pxBeat * q), (float) rulerHeight - 7.0f, 1.0f, 6.0f);
                }
        }

        if (seg.start > 0.0 && ! seg.joined)   // a tempo change: a flag with the new tempo and time signature
        {
            const float x = xAtTime (seg.start);
            const auto text = juce::String (seg.bpm, seg.bpm == std::floor (seg.bpm) ? 0 : 1) + "  " + juce::String (seg.num) + "/" + juce::String (seg.den);
            g.setColour (orange);
            g.fillRect (x - 1.0f, 0.0f, 2.0f, (float) rulerHeight);
            g.setFont (mono (9.5f, true));
            const auto flag = juce::Rectangle<float> (x + 2.0f, (float) rulerHeight - 11.0f, 78.0f, 10.0f);
            g.fillRect (flag);
            g.setColour (juce::Colours::white);
            g.drawText (text, flag.toNearestInt(), juce::Justification::centred, false);
        }
    }

    paintMarkers (g);
}

void TimelineView::paint (juce::Graphics& g)
{
    body (g, getLocalBounds());
    const auto lanes = lanesArea();
    auto& tracks = app.project.tracks;

    g.setGradientFill (juce::ColourGradient (frameTop, 0.0f, 0.0f, frameBottom, 0.0f, (float) getHeight(), false));
    g.fillRect (0, rulerHeight, headerWidth, getHeight() - rulerHeight);
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (0, rulerHeight, headerWidth, getHeight() - rulerHeight - barSize);
        for (size_t i = 0; i < tracks.size(); ++i)   // the names of the envelope lanes
        {
            int y = laneTop ((int) i) + trackHeight ((int) i);
            if (app.project.visibleRow ((int) i) < 0)
                continue;
            for (auto& e : tracks[i]->envelopes)
                if (e.shown)
                {
                    paintEnvelopeLabel (g, *tracks[i], e, { 0, y, headerWidth, envHeightOf (e) });
                    y += envHeightOf (e);
                }
            paintTakeLaneLabels (g, (int) i);
        }
    }

    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (lanes);

        for (size_t i = 0; i < tracks.size(); ++i)
        {
            const int top = laneTop ((int) i);
            if (top + blockHeight ((int) i) < lanes.getY() || top > lanes.getBottom())
                continue;
            g.setColour (juce::Colours::white.withAlpha (dark ? (i % 2 == 0 ? 0.05f : 0.0f) : (i % 2 == 0 ? 0.32f : 0.14f)));
            const int h = trackHeight ((int) i);
            g.fillRect (lanes.getX(), top, lanes.getWidth(), h);
            g.setColour (groove.withAlpha (0.7f));
            g.fillRect (lanes.getX(), top + h - 1, lanes.getWidth(), 1);
            int y = top + h;
            for (auto& e : tracks[i]->envelopes)
                if (e.shown)
                {
                    paintEnvelopeLane (g, *tracks[i], e, { 0, y, getWidth() - barSize, envHeightOf (e) });
                    y += envHeightOf (e);
                }
            paintTakeLanes (g, (int) i);
        }

        paintGrid (g, lanes);

        for (size_t i = 0; i < tracks.size(); ++i)
        {
            const int top = laneTop ((int) i);
            const int h = trackHeight ((int) i);
            if (top + h < lanes.getY() || top > lanes.getBottom())
                continue;
            for (auto& c : tracks[i]->clips)
                paintClip (g, *tracks[i], (int) i, c);
            if (tracks[i]->frozen)
            {
                g.setColour (ink.withAlpha (0.14f));
                g.fillRect (lanes.getX(), top, lanes.getWidth(), h - 1);
                g.setColour (ink.withAlpha (0.7f));
                g.setFont (font (12.0f, true));
                g.drawText (TRANS ("FROZEN: unfreeze the track to edit it"), lanes.getX() + 40, top + 2, 400, 14, juce::Justification::centredLeft, false);
            }
            paintCrossfades (g, *tracks[i], (int) i);

            if (app.engine->isRecording() && tracks[i]->armed)
            {
                const double len = app.engine->recordingLength(), start = playhead() - len;
                const float x1 = xAtTime (start), x2 = xAtTime (start + len);
                g.setColour (red.withAlpha (0.2f));
                g.fillRoundedRectangle (x1, (float) top + 4.0f, juce::jmax (2.0f, x2 - x1), (float) h - 8.0f, 2.0f);
                g.setColour (red.withAlpha (0.8f));
                g.drawRoundedRectangle (x1, (float) top + 4.0f, juce::jmax (2.0f, x2 - x1), (float) h - 8.0f, 2.0f, 1.5f);

                const auto peaks = app.engine->recordingPeaks (tracks[i]->id);   // the level so far
                if (! peaks.empty())
                {
                    const double perPeak = (double) Engine::peakStep / app.engine->getSampleRate();
                    const float mid = (float) top + (float) h * 0.5f, half = (float) h * 0.5f - 6.0f;
                    g.setColour (red.withAlpha (0.9f));
                    for (float px = juce::jmax (x1, (float) lanes.getX()); px < juce::jmin (x2, (float) lanes.getRight()); px += 1.0f)
                    {
                        const int a = (int) ((timeAtX (px) - start) / perPeak), b = (int) ((timeAtX (px + 1.0f) - start) / perPeak);
                        float m = 0.0f;
                        for (int k = juce::jmax (0, a); k <= juce::jmin (b, (int) peaks.size() - 1); ++k)
                            m = juce::jmax (m, peaks[(size_t) k]);
                        const float h = juce::jmax (0.5f, juce::jmin (1.0f, m) * half);
                        g.fillRect (px, mid - h, 1.0f, h * 2.0f);
                    }
                }
            }
        }

        if (tracks.empty())
        {
            g.setColour (inkDim);
            g.setFont (font (16.0f));
            g.drawText (TRANS ("Add a track with the + button, or drop audio and MIDI files here"), lanes, juce::Justification::centred);
        }
    }

    if (app.project.showMasterTrack)
    {
        g.setColour (juce::Colours::white.withAlpha (dark ? 0.05f : 0.32f));
        g.fillRect (lanes.getX(), rulerHeight, lanes.getWidth(), masterRowHeight);
        g.setColour (groove.withAlpha (0.7f));
        g.fillRect (lanes.getX(), lanesTop() - 1, lanes.getWidth(), 1);
    }
    paintRuler (g);
}

void TimelineView::paintOverChildren (juce::Graphics& g)
{
    paintRazor (g);
    if (app.hasTimeSelection())
    {
        const float xa = juce::jmax ((float) headerWidth, xAtTime (app.selStart)), xb = juce::jmin ((float) (getWidth() - barSize), xAtTime (app.selEnd));
        if (xb > xa)
        {
            g.setColour (blue.withAlpha (0.14f));
            g.fillRect (xa, (float) rulerHeight, xb - xa, (float) (getHeight() - rulerHeight - barSize));
            g.setColour (blue.withAlpha (0.45f));
            g.fillRect (xa, (float) rulerHeight - 6.0f, xb - xa, 5.0f);
            g.fillRect (xa, (float) rulerHeight, 1.0f, (float) (getHeight() - rulerHeight - barSize));
            g.fillRect (xb - 1.0f, (float) rulerHeight, 1.0f, (float) (getHeight() - rulerHeight - barSize));
        }
    }

    const float x = xAtTime (playhead());
    if (x < (float) headerWidth || x > (float) (getWidth() - barSize))
        return;
    if (app.engine->isPlaying())   // a short wake behind the moving line
    {
        g.setGradientFill (juce::ColourGradient (orange.withAlpha (0.0f), x - 26.0f, 0.0f, orange.withAlpha (0.26f), x, 0.0f, false));
        const float left = juce::jmax ((float) headerWidth, x - 26.0f);
        g.fillRect (left, (float) rulerHeight, x - left, (float) (getHeight() - rulerHeight - barSize));
    }
    g.setColour (orange);
    g.fillRect (x - 0.5f, 0.0f, 2.0f, (float) (getHeight() - barSize));
    juce::Path p;
    p.addTriangle (x - 6.0f, 1.0f, x + 7.0f, 1.0f, x + 0.5f, 11.0f);
    g.fillPath (p);
}

// ---------------------------------------------------------------- mouse

void TimelineView::mouseExit (const juce::MouseEvent&)
{
    if (hoverClip.isNull())
        return;
    hoverClip = juce::Uuid::null();
    hoverFx = false;
    repaint();
}

void TimelineView::mouseMove (const juce::MouseEvent& e)
{
    lastMouseX = (float) e.x;
    Track* t = nullptr;
    Clip* c = nullptr;
    int idx = 0;
    auto cursor = juce::MouseCursor::NormalCursor;
    EnvLane edge;
    juce::Uuid fxClip, over = juce::Uuid::null();
    if (lanesArea().contains (e.getPosition()) && hitClip (e.getPosition(), t, c, idx) && c->type == Clip::Type::audio && ! t->frozen)
        over = c->id;
    const bool onFx = hitFxButton (e.getPosition(), fxClip);
    if (over != hoverClip || onFx != hoverFx)
    {
        hoverClip = over;
        hoverFx = onFx;
        repaint();
    }
    if (std::abs (e.x - headerWidth) <= 4)
        cursor = juce::MouseCursor::LeftRightResizeCursor;
    else if (onFx)
        cursor = juce::MouseCursor::PointingHandCursor;
    else if (envEdgeAt (e.getPosition(), edge) || trackEdgeAt (e.getPosition()) >= 0)
        cursor = juce::MouseCursor::UpDownResizeCursor;
    else if (hitClip (e.getPosition(), t, c, idx))
    {
        auto r = clipRect (idx, *c);
        if (hitFadeHandle (e.getPosition(), idx, *c) != 0
            || (r.getWidth() > 20.0f && (e.x < r.getX() + 6.0f || e.x > r.getRight() - 6.0f)))
            cursor = juce::MouseCursor::LeftRightResizeCursor;
    }
    setMouseCursor (cursor);
}

void TimelineView::mouseDown (const juce::MouseEvent& e)
{
    const auto p = e.getPosition();
    drag = Drag::none;
    if (const int i = trackEdgeAt (p); i >= 0 && std::abs (p.x - headerWidth) > 4 && ! e.mods.isPopupMenu())   // drag it to size the track
    {
        drag = Drag::trackResize;
        envTrackId = app.project.tracks[(size_t) i]->id;
        return;
    }
    originals.clear();
    checkpointed = false;
    if (std::abs (p.x - headerWidth) <= 4)
    {
        drag = Drag::resizeHeader;
        return;
    }
    if (juce::Uuid clip; e.mods.isLeftButtonDown() && ! e.mods.isPopupMenu() && hitFxButton (p, clip))
    {
        if (app.openPluginEditor)
            app.openPluginEditor (clip, juce::Uuid::null());
        return;
    }
    if (razorMouseDown (e))
        return;
    if (belowTracks (p) && e.mods.isPopupMenu())
    {
        if (onEmptyMenu)
            onEmptyMenu (e.getScreenPosition(), snapped (timeAtX ((float) juce::jmax (headerWidth, p.x)), false));
        return;
    }
    if (p.y >= rulerHeight && (takeMouseDown (e) || envMouseDown (e)))
        return;
    if (p.x < headerWidth)
        return;

    if (p.y < rulerHeight && markerMouseDown (e))
        return;
    if (p.y < rulerHeight)
    {
        const auto flag = [&]   // a click on a tempo flag (or its line) opens its tempo and time signature
        {
            for (auto& m : app.project.tempoMarkers)
            {
                const float x = xAtTime (m.time);
                if (std::abs ((float) p.x - x) <= 4.0f || (p.x >= x && (float) p.x <= x + 82.0f && p.y >= rulerHeight - 12))
                    return m.time;
            }
            return -1.0;
        }();
        if (e.mods.isPopupMenu())
            showTempoMenu (e);
        else if (flag >= 0.0 && ! e.mods.isShiftDown())
            editTempo (flag);
        else   // a click moves the playhead and clears the time selection, a drag makes a new one
        {
            app.selStart = app.selEnd = 0.0;
            drag = Drag::timeSelect;
            grabTime = snapped (timeAtX ((float) p.x), false);
            app.engine->setPosition (timeAtX ((float) p.x));
            repaint();
        }
        return;
    }

    Track* track = nullptr;
    Clip* clip = nullptr;
    int idx = 0;
    if (hitClip (p, track, clip, idx) && track->frozen)
    {
        if (app.notify)
            app.notify (TRANS ("This track is frozen: unfreeze it to edit its clips"));
        return;
    }
    if (hitClip (p, track, clip, idx))
    {
        if (e.mods.isPopupMenu())
            if (const int zone = fadeZone (p, idx, *clip); zone != 0)
            {
                app.select (clip->id, false);
                showFadeMenu (clip->id, zone == 1, e.getScreenPosition());
                return;
            }

        if (const int handle = hitFadeHandle (p, idx, *clip); handle != 0 && ! e.mods.isPopupMenu())
        {
            app.select (clip->id, false);
            primary = clip->id;
            drag = handle == 1 ? Drag::fadeIn : Drag::fadeOut;
            return;
        }

        if (const int marker = hitStretchMarker (p, idx, *clip); marker >= 0)
        {
            app.select (clip->id, false);
            if (e.mods.isPopupMenu())
            {
                showClipMenu (e.getScreenPosition(), clip->id, timeAtX ((float) p.x), marker);
                return;
            }
            primary = clip->id;
            stretchIndex = marker;
            drag = Drag::stretchMarker;
            return;
        }

        const bool additive = e.mods.isShiftDown() || e.mods.isCtrlDown();
        if (! app.isSelected (clip->id) || additive)
            app.select (clip->id, additive);
        if (! app.isSelected (clip->id))
            return;
        if (Chord chord; e.mods.isPopupMenu() && chordAt (p, idx, *clip, chord))
        {
            juce::PopupMenu menu;
            menu.addItem (1, TRANS ("Edit chord..."));
            menu.addItem (2, TRANS ("Remove this chord"));
            menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ e.getScreenX(), e.getScreenY(), 1, 1 }),
                                [this, safe = juce::Component::SafePointer<TimelineView> (this), id = clip->id, chord] (int r)
            {
                if (safe != nullptr && r == 1)
                    editChord (id, chord.start, chord.name);
                else if (safe != nullptr && r == 2)
                    app.setChord (id, chord.start, {});
            });
            return;
        }
        if (e.mods.isPopupMenu())
        {
            showClipMenu (e.getScreenPosition(), clip->id, timeAtX ((float) p.x), -1);
            return;
        }

        const auto r = clipRect (idx, *clip);
        drag = Drag::move;
        if (r.getWidth() > 20.0f)
        {
            if ((float) p.x < r.getX() + 6.0f)
                drag = Drag::trimLeft;
            else if ((float) p.x > r.getRight() - 6.0f)
                drag = Drag::trimRight;
        }
        primary = clip->id;
        grabTime = timeAtX ((float) p.x);
        for (auto& id : app.selectedClips)
        {
            Track* owner = nullptr;
            if (auto* c = app.project.findClip (id, &owner))
                originals.push_back ({ id, c->start, c->length, c->offset, c->notes, c->stretch, owner->id });
        }
        return;
    }

    app.clearSelection();
    if (idx >= 0)
        app.selectTrack (app.project.tracks[(size_t) idx]->id);
    if (e.mods.isPopupMenu())
        showLaneMenu (e);
    else if (! app.engine->isRecording())
        app.engine->setPosition (timeAtX ((float) p.x));
    for (auto& h : headers)
        h->repaint();
}

void TimelineView::mouseDrag (const juce::MouseEvent& e)
{
    const double t = timeAtX ((float) e.x);
    auto find = [this] (const juce::Uuid& id) -> Original* { for (auto& o : originals) if (o.id == id) return &o; return nullptr; };

    switch (drag)
    {
        case Drag::none: break;
        case Drag::resizeHeader:
            headerWidth = juce::jlimit (200, 520, e.x);
            resized();
            repaint();
            break;
        case Drag::scrub:
            app.engine->setPosition (juce::jmax (0.0, t));
            break;
        case Drag::move:
        {
            auto* po = find (primary);
            if (po == nullptr)
                break;
            if (! checkpointed && e.mouseWasDraggedSinceMouseDown())
            {
                app.project.checkpoint();
                checkpointed = true;
            }
            double minStart = 1.0e12;
            for (auto& o : originals)
                minStart = juce::jmin (minStart, o.start);
            const double dt = juce::jmax (-minStart, snapped (po->start + (t - grabTime), e.mods.isAltDown()) - po->start);
            for (auto& o : originals)
                if (auto* c = app.project.findClip (o.id))
                    c->start = o.start + dt;
            // all the dragged clips move by as many (visible) tracks as the grabbed one, if each of them has a place to go
            if (const int idx = trackIndexAt (e.y); idx >= 0)
            {
                auto rowOf = [this] (const juce::Uuid& id)
                {
                    for (int i = 0; i < (int) app.project.tracks.size(); ++i)
                        if (app.project.tracks[(size_t) i]->id == id)
                            return app.project.visibleRow (i);
                    return -1;
                };
                const int shift = app.project.visibleRow (idx) - rowOf (po->track);
                std::vector<std::pair<juce::Uuid, juce::Uuid>> moves;   // clip, track
                for (auto& o : originals)
                {
                    const int row = rowOf (o.track), to = row < 0 ? -1 : app.project.trackAtRow (row + shift);
                    if (row >= 0 && row + shift >= 0 && row + shift < app.project.visibleCount() && to >= 0
                        && (shift == 0 || ! app.project.tracks[(size_t) to]->frozen))
                        moves.push_back ({ o.id, app.project.tracks[(size_t) to]->id });
                }
                if (rowOf (po->track) >= 0 && moves.size() == originals.size())
                {
                    for (auto& [clip, to] : moves)
                        app.project.moveClipToTrack (clip, to);
                    app.selectedTrack = app.project.tracks[(size_t) idx]->id;
                }
            }
            app.project.sendClips();
            break;
        }
        case Drag::envPoint:
            envMouseDrag (e);
            break;
        case Drag::markerMove:
            markerMouseDrag (e);
            break;
        case Drag::takeSwipe:
            takeMouseDrag (e);
            break;
        case Drag::razorDraw:
        case Drag::razorMove:
            razorMouseDrag (e);
            break;
        case Drag::trackResize:
            for (int i = 0; i < (int) app.project.tracks.size(); ++i)
                if (auto& tr = *app.project.tracks[(size_t) i]; tr.id == envTrackId)
                {
                    tr.height = juce::jlimit (minTrackHeight, 400, e.y - laneTop (i));
                    app.project.sendAutomation();   // lays the tracks out again and marks the project changed
                }
            break;
        case Drag::envResize:
            if (EnvLane lane; envLaneOf (envTrackId, envId, lane))
                if (auto* tr = app.project.findTrack (envTrackId))
                {
                    tr->envelopes[(size_t) lane.env].height = juce::jlimit (24, 600, e.y - lane.area.getY());
                    app.project.sendAutomation();   // lays the tracks out again and marks the project changed
                }
            break;
        case Drag::timeSelect:
            if (e.getDistanceFromDragStart() > 4)
            {
                const double other = snapped (juce::jmax (0.0, t), e.mods.isAltDown());
                app.selStart = juce::jmin (grabTime, other);
                app.selEnd = juce::jmax (grabTime, other);
                repaint();
            }
            break;
        case Drag::stretchMarker:
        {
            auto* c = app.project.findClip (primary);
            if (c == nullptr || stretchIndex < 0 || stretchIndex >= (int) c->stretch.size())
                break;
            if (! checkpointed)
            {
                app.project.checkpoint();
                checkpointed = true;
            }
            const double lo = (stretchIndex > 0 ? c->stretch[(size_t) stretchIndex - 1].pos : 0.0) + 0.02;
            const double hi = juce::jmin (stretchIndex + 1 < (int) c->stretch.size() ? c->stretch[(size_t) stretchIndex + 1].pos - 0.02 : 1.0e9, c->length - 0.02);
            const double was = c->stretch[(size_t) stretchIndex].pos, now = juce::jlimit (lo, juce::jmax (lo, hi), snapped (t, e.mods.isAltDown()) - c->start);
            for (auto& id : app.groupClips (primary))   // the same marker of the clips edited together
                if (auto* o = app.project.findClip (id); o != nullptr && stretchIndex < (int) o->stretch.size() && std::abs (o->stretch[(size_t) stretchIndex].pos - was) < 0.001)
                    o->stretch[(size_t) stretchIndex].pos = now;
            app.project.sendClips();
            break;
        }
        case Drag::trimLeft:
        {
            auto* po = find (primary);
            auto* c = app.project.findClip (primary);
            if (po == nullptr || c == nullptr)
                break;
            if (! checkpointed)
            {
                app.project.checkpoint();
                checkpointed = true;
            }
            const auto together = app.groupClips (primary);
            double delta = snapped (t, e.mods.isAltDown()) - po->start;
            for (auto& id : together)
                if (auto* o = find (id))
                {
                    delta = juce::jmax (delta, -o->start);
                    if (c->type == Clip::Type::audio)
                        delta = juce::jmax (delta, -o->offset);
                    delta = juce::jmin (delta, o->length - 0.02);
                }
            for (auto& id : together)
            {
                po = find (id);
                c = app.project.findClip (id);
                if (po == nullptr || c == nullptr)
                    continue;
                c->start = po->start + delta;
                c->length = po->length - delta;
                if (c->type == Clip::Type::audio)
                {
                    Clip before;   // the clip as it was, cut at the new start: its own offset and markers
                    before.length = po->length;
                    before.offset = po->offset;
                    before.stretch = po->stretch;
                    before.trimStart (delta);
                    c->offset = before.offset;
                    c->stretch = std::move (before.stretch);
                }
                else
                {
                    const auto offsetBefore = c->offset;
                    c->offset = po->offset + delta;   // for the chords
                    c->loopOrigin -= c->offset - offsetBefore;   // the pattern of a looping clip stays where it was
                    c->notes = po->notes;
                    for (auto& n : c->notes)
                        n.start -= delta;
                }
            }
            app.project.sendClips();
            break;
        }
        case Drag::fadeIn:
        case Drag::fadeOut:
        {
            auto* c = app.project.findClip (primary);
            if (c == nullptr)
                break;
            if (! checkpointed)
            {
                app.project.checkpoint();
                checkpointed = true;
            }
            for (auto& id : app.groupClips (primary))
                if (c = app.project.findClip (id); c == nullptr)
                    continue;
                else if (drag == Drag::fadeIn)
                    c->fadeIn = juce::jlimit (0.001, juce::jmax (0.001, c->length - c->fadeOut), t - c->start - 5.0 / pps);
                else
                    c->fadeOut = juce::jlimit (0.001, juce::jmax (0.001, c->length - c->fadeIn), c->end() - t - 5.0 / pps);
            app.project.sendClips();
            break;
        }
        case Drag::trimRight:
        {
            auto* po = find (primary);
            Track* owner = nullptr;
            auto* c = app.project.findClip (primary, &owner);
            if (po == nullptr || c == nullptr)
                break;
            if (! checkpointed)
            {
                app.project.checkpoint();
                checkpointed = true;
            }
            const auto together = app.groupClips (primary);
            double len = juce::jmax (0.02, snapped (t, e.mods.isAltDown()) - po->start);
            for (auto& id : together)   // stretched sound ends with its file: the shortest one of the group counts
                if (auto* o = app.project.findClip (id); o != nullptr && o->type == Clip::Type::audio && o->processed())
                    if (auto m = app.media.get (o->file); m->ready)
                        len = juce::jmin (len, o->stretch.empty() ? (double) m->length / m->rate - o->offset : o->stretch.back().pos + (double) m->length / m->rate - o->stretch.back().src);
            for (auto& id : together)
            {
                po = find (id);
                c = app.project.findClip (id, &owner);
                if (po == nullptr || c == nullptr)
                    continue;
                if (c->type == Clip::Type::midi && c->loopLength <= 0.0)   // from now on pulling the clip out repeats what it holds
                {
                    c->loopLength = po->length;
                    c->loopOrigin = 0.0;
                }
                if (c->type == Clip::Type::audio && ! c->processed())
                    if (auto m = app.media.get (c->file); m->ready)   // past the end of the file the sound starts again
                        c->loopLength = len > (double) m->length / m->rate - c->offset + 1.0e-6 ? (double) m->length / m->rate : 0.0;
                const double oldEnd = c->end();
                c->length = len;
                if (id == primary || app.project.rippleMode == 1)
                    app.project.ripple (owner->id, oldEnd, c->end() - oldEnd, together);   // ripple editing moves what follows
            }
            app.project.sendClips();
            break;
        }
    }
}

void TimelineView::mouseUp (const juce::MouseEvent& e)
{
    if (drag == Drag::resizeHeader)
        app.props.getUserSettings()->setValue ("headerWidth", headerWidth);
    if (drag == Drag::takeSwipe)
        takeMouseUp (e);
    if (drag == Drag::razorDraw || drag == Drag::razorMove)
        razorMouseUp (e);
    if (drag == Drag::move && originals.size() == 1 && e.mouseWasDraggedSinceMouseDown()
        && lanesArea().contains (e.getPosition()) && e.y - lanesTop() + scrollY >= contentHeight())
    {
        // dropped below the last track: the clip goes to a new track
        const auto clipId = primary;
        drag = Drag::none;
        originals.clear();
        auto& added = app.project.addTrack();
        app.project.moveClipToTrack (clipId, added.id);
        app.selectedTrack = added.id;
        app.project.sendClips();
        return;
    }
    drag = Drag::none;
    originals.clear();
}

void TimelineView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (const int i = trackEdgeAt (e.getPosition()); i >= 0)   // back to the usual height
    {
        app.project.tracks[(size_t) i]->height = 0;
        app.project.sendAutomation();
        return;
    }
    if (markerDoubleClick (e) || envDoubleClick (e))
        return;
    if (juce::Uuid clip; hitFxButton (e.getPosition(), clip))   // the first click opened the plugins
        return;
    if (belowTracks (e.getPosition()))
    {
        if (! e.mods.isPopupMenu())
            app.selectTrack (app.project.addTrack().id);
        return;
    }
    Track* track = nullptr;
    Clip* clip = nullptr;
    int idx = 0;
    if (hitClip (e.getPosition(), track, clip, idx))
    {
        if (Chord chord; chordAt (e.getPosition(), idx, *clip, chord))
            editChord (clip->id, chord.start, chord.name);
        else if (clip->type == Clip::Type::midi && app.openPianoRoll)
            app.openPianoRoll (clip->id);
        else if (app.project.subprojectOf (*clip) != juce::File())
            openSubproject (clip->id);
        else if (clip->type == Clip::Type::audio)
            PitchEditor::show (app, clip->id);
    }
    else if (idx >= 0)
        createMidiClip (*app.project.tracks[(size_t) idx], snapped (timeAtX ((float) e.x), false));
}

void TimelineView::showItemProperties()
{
    double pitch = 0.0;
    bool any = false;
    for (auto& id : app.selectedClips)
        if (auto* c = app.project.findClip (id))
        {
            if (! any)
                pitch = c->pitch;
            any = true;
        }
    if (! any)
    {
        if (app.notify)
            app.notify (TRANS ("Select a clip first"));
        return;
    }
    auto* w = new juce::AlertWindow (TRANS ("Item properties"), TRANS ("For the selected clips"), juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("rate", "1.0", TRANS ("Playback rate: 2 is twice as fast, 0.5 half speed (the clip gets shorter or longer)"));
    w->addTextEditor ("pitch", juce::String (pitch, 2), TRANS ("Pitch in semitones (audio clips; the length stays)"));
    w->addButton (TRANS ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (TRANS ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, safe = juce::Component::SafePointer<TimelineView> (this), w] (int r)
    {
        if (safe == nullptr || r != 1)
            return;
        const double rate = w->getTextEditorContents ("rate").getDoubleValue();
        app.setItemProperties (rate > 0.0 ? rate : 1.0, w->getTextEditorContents ("pitch").getDoubleValue());
    }), true);
}

void TimelineView::addStretchMarkerAtMouse()
{
    const auto p = getMouseXYRelative();
    Track* track = nullptr;
    Clip* clip = nullptr;
    int idx = 0;
    if (! lanesArea().contains (p) || ! hitClip (p, track, clip, idx))
    {
        app.addStretchMarker (playhead());   // the mouse is elsewhere (a menu, another panel): at the playhead
        return;
    }
    if (! app.isSelected (clip->id))
        app.select (clip->id, false);
    app.addStretchMarker (snapped (timeAtX ((float) p.x), false));
}

void TimelineView::createMidiClip (Track& track, double at)
{
    app.project.checkpoint();
    Clip c;
    c.type = Clip::Type::midi;
    c.name = TRANS ("MIDI clip");
    c.start = juce::jmax (0.0, at);
    c.length = app.project.secondsPerBar();
    const auto id = c.id;
    track.clips.push_back (std::move (c));
    app.project.sendClips();
    app.select (id, false);
    if (app.openPianoRoll)
        app.openPianoRoll (id);
}

void TimelineView::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (e.mods.isCtrlDown() && (e.x < headerWidth || e.mods.isShiftDown()))   // as in Reaper: the height of the tracks
    {
        const int old = laneHeight;
        laneHeight = juce::jlimit (24, 260, (int) std::round (laneHeight * (w.deltaY > 0 ? 1.1 : 1.0 / 1.1)));
        if (laneHeight != old)
        {
            const int row = (e.y - lanesTop() + scrollY);   // keep the track under the mouse where it is
            setScroll (scrollSec, (int) std::round ((double) row * laneHeight / old) - (e.y - lanesTop()));
        }
    }
    else if (e.mods.isCtrlDown())
    {
        const double anchor = timeAtX ((float) e.x);
        pps = juce::jlimit (2.0, 3000.0, pps * (w.deltaY > 0 ? 1.15 : 1.0 / 1.15));
        setScroll (anchor - (e.x - headerWidth) / pps, scrollY);
    }
    else if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))
    {
        const double d = (e.mods.isShiftDown() ? w.deltaY : w.deltaX);
        setScroll (scrollSec - d * 400.0 / pps, scrollY);
    }
    else
        setScroll (scrollSec, scrollY - (int) (w.deltaY * 300.0f));
}

void TimelineView::zoomBy (double factor)
{
    const double ph = playhead();
    const double visible = (double) lanesArea().getWidth() / pps;
    const double anchor = (ph >= scrollSec && ph <= scrollSec + visible) ? ph : scrollSec + visible * 0.5;
    const double frac = (anchor - scrollSec) / visible;
    pps = juce::jlimit (2.0, 3000.0, pps * factor);
    const double newVisible = (double) lanesArea().getWidth() / pps;
    setScroll (anchor - frac * newVisible, scrollY);
}

void TimelineView::zoomToFit()
{
    const double len = juce::jmax (8.0, app.project.length() * 1.05);
    pps = juce::jlimit (2.0, 3000.0, (double) lanesArea().getWidth() / len);
    setScroll (0.0, 0);
}

// ---------------------------------------------------------------- menus & drops

void TimelineView::showClipMenu (juce::Point<int> where, const juce::Uuid& clipId, double time, int marker)
{
    juce::PopupMenu menu;
    if (const auto* c = app.project.findClip (clipId); c != nullptr && app.project.subprojectOf (*c) != juce::File())
        menu.addItem (55, TRANS ("Open the subproject"));
    menu.addItem (45, TRANS ("Add a chord here..."));
    menu.addSeparator();
    menu.addItem (1, TRANS ("Split at playhead"));
    menu.addItem (46, TRANS ("Split at transients"));
    menu.addItem (30, TRANS ("Glue clips"));
    menu.addItem (31, TRANS ("Heal splits"));
    menu.addItem (2, TRANS ("Duplicate"));
    menu.addItem (3, TRANS ("Copy"));
    menu.addItem (9, TRANS ("Cut"));
    menu.addItem (4, TRANS ("Delete"));
    menu.addSeparator();
    menu.addItem (5, TRANS ("Normalize"));
    menu.addItem (32, TRANS ("Reverse item as new take"));
    menu.addItem (41, TRANS ("Render item as a new take"));
    menu.addItem (42, TRANS ("Audio to MIDI (notes on a new MIDI track)"));
    menu.addItem (53, TRANS ("Pitch editor (move single notes)..."));
    menu.addItem (43, TRANS ("Separate stems: drums, bass, vocals, other"));
    menu.addItem (44, TRANS ("Separate stems: 6, with guitar and piano"));
    menu.addItem (38, TRANS ("Item properties (rate, pitch)..."));
    if (auto* chain = app.project.findChain (clipId))
        menu.addItem (54, TRANS ("Clip plugins..."), ! app.project.chainLocked (clipId), ! chain->empty());
    menu.addItem (33, TRANS ("Next take"));
    menu.addItem (39, TRANS ("Combine the selected clips as takes"));
    menu.addItem (40, TRANS ("Export the MIDI clips to a .mid file..."));
    menu.addItem (47, TRANS ("Export the MIDI clips as a score (MusicXML)..."));
    menu.addItem (48, TRANS ("Save the score as a PDF..."));
    menu.addItem (49, TRANS ("Print the score"));
    menu.addItem (50, TRANS ("Export the MIDI clips as a tab (Guitar Pro)..."));
    menu.addItem (51, TRANS ("Save the tab as a PDF..."));
    menu.addItem (52, TRANS ("Print the tab"));
    juce::PopupMenu gain;
    gain.addItem (6, TRANS ("-3 dB"));
    gain.addItem (7, TRANS ("+3 dB"));
    gain.addItem (8, TRANS ("Reset"));
    menu.addSubMenu (TRANS ("Clip gain"), gain);
    juce::PopupMenu fades;
    fades.addItem (11, TRANS ("3 ms (default)"));
    fades.addItem (12, TRANS ("50 ms"));
    fades.addItem (13, TRANS ("250 ms"));
    fades.addItem (14, "1 s");
    menu.addSubMenu (TRANS ("Fade in and out"), fades);
    menu.addSeparator();
    menu.addItem (37, TRANS ("Auto stretch markers (beats to the grid)"));
    menu.addItem (34, TRANS ("Add stretch marker here"));
    menu.addItem (35, TRANS ("Delete this stretch marker"), marker >= 0);
    menu.addItem (36, TRANS ("Remove all stretch markers"));

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ where.x, where.y, 1, 1 }), [this, safe = juce::Component::SafePointer<TimelineView> (this), clipId, time, marker] (int r)
    {
        if (safe == nullptr || r == 0)
            return;
        switch (r)
        {
            case 45:
                if (auto* c = app.project.findClip (clipId))   // at the start of the beat under the mouse
                {
                    double beat = c->start;
                    for (double b : beatsBetween (app.project, c->start, c->end()))
                        if (b <= time)
                            beat = juce::jmax (beat, b);
                    editChord (clipId, beat - c->start, {});
                }
                break;
            case 37: app.autoStretchSelected(); break;
            case 46: app.splitAtTransients(); break;
            case 34: app.addStretchMarker (snapped (time, false)); break;
            case 35:
                if (auto* c = app.project.findClip (clipId); c != nullptr && marker >= 0 && marker < (int) c->stretch.size())
                {
                    app.project.checkpoint();
                    c->stretch.erase (c->stretch.begin() + marker);
                    app.project.sendClips();
                }
                break;
            case 36:
            {
                app.project.checkpoint();
                for (auto& id : app.selectedClips)
                    if (auto* c = app.project.findClip (id))
                        c->stretch.clear();
                app.project.sendClips();
                break;
            }
            case 1: app.splitAt (playhead()); break;
            case 2: app.duplicateSelected(); break;
            case 3: app.copySelected(); break;
            case 4: app.deleteSelected(); break;
            case 9: app.cutSelected(); break;
            case 32: app.reverseSelectedAsTake(); break;
            case 41:
                for (auto id : app.selectedClips)
                    app.renderAsNewTake (id, -1);
                break;
            case 42: app.audioToMidiSelected(); break;
            case 53:
                if (! app.selectedClips.empty())
                    PitchEditor::show (app, app.selectedClips.front());
                break;
            case 43: app.separateStemsSelected (false); break;
            case 44: app.separateStemsSelected (true); break;
            case 54: if (app.openPluginEditor) app.openPluginEditor (clipId, juce::Uuid::null()); break;
            case 55: openSubproject (clipId); break;
            case 38: showItemProperties(); break;
            case 39: app.combineAsTakes(); break;
            case 40:
            {
                auto chooser = std::make_shared<juce::FileChooser> (TRANS ("Export MIDI"), juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile ("clip.mid"), "*.mid");
                chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                      [this, chooser] (const juce::FileChooser& c)
                {
                    if (c.getResult() == juce::File())
                        return;
                    const auto error = app.exportMidi (c.getResult().withFileExtension ("mid"));
                    if (app.notify)
                        app.notify (error.isEmpty() ? TRANS ("Exported ") + c.getResult().getFileName() : error);
                });
                break;
            }
            case 47:
            {
                auto chooser = std::make_shared<juce::FileChooser> (TRANS ("Export MusicXML"), juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile ("score.musicxml"), "*.musicxml");
                chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                      [this, chooser] (const juce::FileChooser& c)
                {
                    if (c.getResult() == juce::File())
                        return;
                    const auto error = app.exportMusicXml (c.getResult().withFileExtension ("musicxml"), app.selectedClips);
                    if (app.notify)
                        app.notify (error.isEmpty() ? TRANS ("Exported ") + c.getResult().getFileName() : error);
                });
                break;
            }
            case 48:
            {
                auto chooser = std::make_shared<juce::FileChooser> (TRANS ("Save the score as a PDF"), juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile ("score.pdf"), "*.pdf");
                chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                      [this, chooser] (const juce::FileChooser& c)
                {
                    if (c.getResult() == juce::File() || app.selectedClips.empty())
                        return;
                    const auto error = writeScorePdf (app, app.selectedClips.front(), c.getResult().withFileExtension ("pdf"));
                    if (app.notify)
                        app.notify (error.isEmpty() ? TRANS ("Saved ") + c.getResult().getFileName() : error);
                });
                break;
            }
            case 49:
            {
                if (app.selectedClips.empty())
                    break;
                const auto error = printScore (app, app.selectedClips.front());
                if (app.notify)
                    app.notify (error.isEmpty() ? TRANS ("Sent to the printer") : error);
                break;
            }
            case 50:
            {
                auto chooser = std::make_shared<juce::FileChooser> (TRANS ("Export Guitar Pro"), juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile ("tab.gp"), "*.gp");
                chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                      [this, chooser] (const juce::FileChooser& c)
                {
                    if (c.getResult() == juce::File())
                        return;
                    const auto error = app.exportTab (c.getResult().withFileExtension ("gp"), app.selectedClips);
                    if (app.notify)
                        app.notify (error.isEmpty() ? TRANS ("Exported ") + c.getResult().getFileName() : error);
                });
                break;
            }
            case 51:
            {
                auto chooser = std::make_shared<juce::FileChooser> (TRANS ("Save the tab as a PDF"), juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile ("tab.pdf"), "*.pdf");
                chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                                      [this, chooser] (const juce::FileChooser& c)
                {
                    if (c.getResult() == juce::File() || app.selectedClips.empty())
                        return;
                    const auto error = writeScorePdf (app, app.selectedClips.front(), c.getResult().withFileExtension ("pdf"), true);
                    if (app.notify)
                        app.notify (error.isEmpty() ? TRANS ("Saved ") + c.getResult().getFileName() : error);
                });
                break;
            }
            case 52:
            {
                if (app.selectedClips.empty())
                    break;
                const auto error = printScore (app, app.selectedClips.front(), true);
                if (app.notify)
                    app.notify (error.isEmpty() ? TRANS ("Sent to the printer") : error);
                break;
            }
            case 33: app.nextTakeSelected(); break;
            case 5: app.normalizeSelected(); break;
            case 30: app.glueSelected(); break;
            case 31: app.healSelected(); break;
            default:
            {
                app.project.checkpoint();
                for (auto& id : app.selectedClips)
                    if (auto* c = app.project.findClip (id))
                    {
                        if (r == 6) c->gain *= 0.7079f;
                        if (r == 7) c->gain *= 1.4125f;
                        if (r == 8) c->gain = 1.0f;
                        if (r >= 11)
                            c->fadeIn = c->fadeOut = r == 11 ? 0.003 : r == 12 ? 0.05 : r == 13 ? 0.25 : 1.0;
                    }
                app.project.sendClips();
            }
        }
    });
}

void TimelineView::showTempoMenu (const juce::MouseEvent& e)
{
    const double t = timeAtX ((float) e.x);
    const double at = app.project.nearestBarLine (t);   // a change starts a new bar

    int hit = -1;   // an existing change under the mouse
    for (size_t i = 0; i < app.project.tempoMarkers.size(); ++i)
        if (std::abs (xAtTime (app.project.tempoMarkers[i].time) - (float) e.x) < 8.0f)
            hit = (int) i;

    juce::PopupMenu menu;
    if (hit >= 0)
    {
        menu.addItem (1, TRANS ("Edit this tempo / time signature change..."));
        menu.addItem (2, TRANS ("Delete this change"));
    }
    else
        menu.addItem (1, TRANS ("Tempo / time signature change here..."));
    menu.addItem (3, TRANS ("Tempo / time signature for the selected range..."), app.hasTimeSelection());
    menu.addItem (4, TRANS ("Gradual tempo change over the selected range..."), app.hasTimeSelection());

    const double hitTime = hit >= 0 ? app.project.tempoMarkers[(size_t) hit].time : at;
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ e.getScreenX(), e.getScreenY(), 1, 1 }),
                        [this, safe = juce::Component::SafePointer<TimelineView> (this), hitTime, hit] (int r)
    {
        if (safe == nullptr || r == 0)
            return;
        if (r == 1)
            editTempo (hitTime);
        else if (r == 3)
            insertTempoAtPlayhead();   // the selected range
        else if (r == 4)
            editGlide (app.project.nearestBarLine (app.selStart), app.project.nearestBarLine (app.selEnd));
        else if (hit >= 0 && hit < (int) app.project.tempoMarkers.size())
        {
            app.project.tempoMarkers.erase (app.project.tempoMarkers.begin() + hit);
            app.project.sendSettings();
        }
    });
}

namespace
{
// Whether the "Clips from here on" choice of a tempo dialog is one that moves the clips
bool box0Follows (juce::AlertWindow* w)
{
    auto* box = w->getComboBoxComponent ("follow");
    return box != nullptr && box->getSelectedItemIndex() > 0;
}
}

void TimelineView::insertTempoAtPlayhead()
{
    if (app.hasTimeSelection())
        editTempo (app.project.nearestBarLine (app.selStart), app.project.nearestBarLine (app.selEnd));
    else
        editTempo (app.project.nearestBarLine (playhead()));
}

void TimelineView::editTempo (double time, double end)
{
    const bool range = end > time + 1.0e-6;
    if (range && std::any_of (app.project.tempoMarkers.begin(), app.project.tempoMarkers.end(), [=] (auto& m) { return m.time > time + 1.0e-6 && m.time < end - 1.0e-6; }))
    {
        if (app.notify)
            app.notify (TRANS ("There are tempo changes inside the selection: remove them first"));
        return;
    }
    const auto seg = app.project.tempoAt (time);
    if (seg.glide)
    {
        if (app.notify)
            app.notify (TRANS ("The tempo changes gradually here: delete that change (at its end) first"));
        return;
    }
    const auto after = app.project.tempoAt (end);   // what the tempo was where the range ends: it comes back there
    auto barOf = [&] (double t) { const auto s = app.project.tempoAt (t); return s.firstBar + (juce::int64) std::llround ((t - s.barOrigin()) / s.secondsPerBar()) + 1; };
    auto* w = new juce::AlertWindow (TRANS ("Tempo and time signature"), range ? TRANS ("From bar ") + juce::String (barOf (time)) + TRANS (" to bar ") + juce::String (barOf (end))
                                                                        : TRANS ("From bar ") + juce::String (barOf (time)) + TRANS (" on"), juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("bpm", juce::String (seg.bpm, 2), TRANS ("Tempo (BPM)"));
    w->addTextEditor ("sig", juce::String (seg.num) + "/" + juce::String (seg.den), TRANS ("Time signature (for example 3/4 or 6/8)"));
    w->addTextEditor ("groups", seg.groups, TRANS ("Accents (for example 2+2+3; empty: as the metronome is set)"));
    const juce::StringArray follow { TRANS ("Stay where they are (in time)"), TRANS ("Move with the tempo (keep their bars and beats)"), TRANS ("Move with the tempo and stretch the audio to fit") };
    w->addComboBox ("follow", follow, TRANS ("Clips from here on (when the tempo changes)"));
    w->addButton (TRANS ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (TRANS ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, safe = juce::Component::SafePointer<TimelineView> (this), w, time, end, range, seg, after] (int r)
    {
        if (safe == nullptr || r != 1)
            return;
        const double bpm = juce::jlimit (20.0, 400.0, w->getTextEditorContents ("bpm").getDoubleValue());
        const auto sig = w->getTextEditorContents ("sig");
        const int num = sig.upToFirstOccurrenceOf ("/", false, false).getIntValue(), den = sig.fromFirstOccurrenceOf ("/", false, false).getIntValue();
        const bool denOk = den == 1 || den == 2 || den == 4 || den == 8 || den == 16 || den == 32;
        if (num < 1 || num > 32 || ! denOk)
        {
            if (app.notify)
                app.notify (TRANS ("Time signature: 1-32 beats over 1, 2, 4, 8, 16 or 32"));
            return;
        }
        const auto groups = w->getTextEditorContents ("groups").trim();
        if (groups.isNotEmpty() && ! Project::beatGroups (groups, num))
        {
            if (app.notify)
                app.notify (TRANS ("The accents must add up to the beats of the bar: ") + juce::String (num));
            return;
        }
        auto& p = app.project;
        p.checkpoint();   // the tempo map and the clips come back together with undo
        if (auto* box = w->getComboBoxComponent ("follow"); box != nullptr && box->getSelectedItemIndex() > 0)
        {
            p.followTempo (time, range ? end : seg.end, seg.bpm / bpm, box->getSelectedItemIndex() == 2);
            p.sendClips();
        }
        const double endNow = range ? end + (box0Follows (w) ? (end - time) * (seg.bpm / bpm - 1.0) : 0.0) : 0.0;
        if (time < 1.0e-6)
        {
            p.bpm = bpm;
            p.timeSigNum = num;
            p.timeSigDen = den;
            p.startGroups = groups;
        }
        else
        {
            auto it = std::find_if (p.tempoMarkers.begin(), p.tempoMarkers.end(), [time] (auto& m) { return std::abs (m.time - time) < 1.0e-6; });
            if (it == p.tempoMarkers.end())
            {
                p.tempoMarkers.push_back ({ time, bpm, num, den, false, groups });
                std::sort (p.tempoMarkers.begin(), p.tempoMarkers.end(), [] (auto& a, auto& b) { return a.time < b.time; });
            }
            else
                *it = { time, bpm, num, den, it->glide, groups };
        }
        if (range)   // the old tempo comes back where the range ends
        {
            auto it = std::find_if (p.tempoMarkers.begin(), p.tempoMarkers.end(), [endNow] (auto& m) { return std::abs (m.time - endNow) < 1.0e-6; });
            const TempoMarker back { endNow, after.bpm, after.num, after.den, false, after.groups };
            if (it == p.tempoMarkers.end())
            {
                p.tempoMarkers.push_back (back);
                std::sort (p.tempoMarkers.begin(), p.tempoMarkers.end(), [] (auto& a, auto& b) { return a.time < b.time; });
            }
            else
                *it = back;
        }
        p.sendSettings();
    }), true);
}

void TimelineView::editGlide (double time, double end)
{
    const auto seg = app.project.tempoAt (time + 1.0e-6);
    auto* w = new juce::AlertWindow (TRANS ("Gradual tempo change"), TRANS ("The tempo moves a little on every beat of the selected bars, starting from ") + juce::String (seg.bpm, 2) + " BPM", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("bpm", juce::String (seg.bpm, 2), TRANS ("Tempo at the end (BPM)"));
    w->addComboBox ("follow", { TRANS ("Stay where they are (in time)"), TRANS ("Move with the tempo (keep their bars and beats)"), TRANS ("Move with the tempo and stretch the audio to fit") },
                    TRANS ("Clips from here on (when the tempo changes)"));
    w->getComboBoxComponent ("follow")->setSelectedItemIndex (1);
    w->addButton (TRANS ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (TRANS ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, safe = juce::Component::SafePointer<TimelineView> (this), w, time, end] (int r)
    {
        if (safe == nullptr || r != 1)
            return;
        const double bpm = juce::jlimit (20.0, 400.0, w->getTextEditorContents ("bpm").getDoubleValue());
        if (! app.project.glideTempo (time, end, bpm, w->getComboBoxComponent ("follow")->getSelectedItemIndex()) && app.notify)
            app.notify (TRANS ("Select at least one bar without other tempo changes, and give a different tempo"));
    }), true);
}

void TimelineView::showLaneMenu (const juce::MouseEvent& e)
{
    const int idx = trackIndexAt (e.y);
    juce::PopupMenu menu;
    menu.addItem (1, TRANS ("Paste here"));
    menu.addItem (2, TRANS ("New MIDI clip here"), idx >= 0);
    const double at = snapped (timeAtX ((float) e.x), false);
    const auto id = idx >= 0 ? app.project.tracks[(size_t) idx]->id : juce::Uuid::null();

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ e.getScreenX(), e.getScreenY(), 1, 1 }),
                        [this, safe = juce::Component::SafePointer<TimelineView> (this), at, id] (int r)
    {
        if (safe == nullptr)
            return;
        if (r == 1)
            app.paste (at);
        else if (r == 2)
            if (auto* t = app.project.findTrack (id))
                createMidiClip (*t, at);
    });
}

void TimelineView::filesDropped (const juce::StringArray& files, int x, int y)
{
    const double at = juce::jmax (0.0, timeAtX ((float) x));
    const int idx = trackIndexAt (y);
    bool first = true;
    for (auto& path : files)
    {
        const juce::File f (path);
        if (f.hasFileExtension ("musicxml;xml;mxl"))
        {
            if (auto error = app.importMusicXml (f, at); error.isNotEmpty() && app.notify)
                app.notify (error);
            continue;
        }
        if (f.hasFileExtension ("gp;gp3;gp4;gp5;gtp;gpx"))
        {
            if (auto error = app.importGuitarPro (f, at); error.isNotEmpty() && app.notify)
                app.notify (error);
            continue;
        }
        if (f.hasFileExtension ("mid;midi"))
        {
            app.importMidiFile (f, at);
            continue;
        }
        Track* t = nullptr;
        if (first && idx >= 0)
            t = app.project.tracks[(size_t) idx].get();
        if (t == nullptr)
        {
            t = &app.project.addTrack();
            t->name = f.getFileNameWithoutExtension();
        }
        app.importAudio (f, *t, at);
        first = false;
    }
}
}
