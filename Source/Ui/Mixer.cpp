#include "Mixer.h"
#include "PluginMenu.h"

namespace daw
{
using namespace theme;

namespace
{
// Names of the device output channels that are switched on, in the order the engine uses them
juce::StringArray activeOutputs (AppState& app)
{
    juce::StringArray names;
    if (auto* d = app.engine->deviceManager.getCurrentAudioDevice())
    {
        const auto all = d->getOutputChannelNames();
        const auto on = d->getActiveOutputChannels();
        for (int i = 0; i < all.size(); ++i)
            if (on[i])
                names.add (all[i]);
    }
    return names;
}

juce::String pairText (int channel) { return juce::String (channel + 1) + "+" + juce::String (channel + 2); }

// The routing of one track (sends: level, pre/post fader, mute) in a pop-up box
class SendsPanel : public juce::Component
{
public:
    SendsPanel (AppState& a, const juce::Uuid& id) : app (a), trackId (id)
    {
        addBtn.onClick = [this] { showAddMenu(); };
        addAndMakeVisible (addBtn);
        rebuild();
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (8);
        addBtn.setBounds (r.removeFromTop (26).removeFromLeft (110));
        for (auto& row : rows)
        {
            r.removeFromTop (4);
            row->setBounds (r.removeFromTop (26));
        }
    }

private:
    struct Row : juce::Component
    {
        juce::Uuid sendId;
        juce::Label name;
        juce::Slider level { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
        juce::TextButton pre { TRANS ("Pre") }, mute { "M" }, remove { "x" };

        void resized() override
        {
            auto r = getLocalBounds();
            name.setBounds (r.removeFromLeft (84));
            remove.setBounds (r.removeFromRight (26));
            r.removeFromRight (4);
            mute.setBounds (r.removeFromRight (26));
            r.removeFromRight (4);
            pre.setBounds (r.removeFromRight (36));
            r.removeFromRight (4);
            level.setBounds (r);
        }
    };

    Track* track() const { return app.project.findTrack (trackId); }

    Send* find (const juce::Uuid& sendId) const
    {
        if (auto* t = track())
            for (auto& s : t->sends)
                if (s.id == sendId)
                    return &s;
        return nullptr;
    }

    void showAddMenu()
    {
        auto* t = track();
        if (t == nullptr)
            return;
        juce::PopupMenu menu;
        int shown = 0;
        for (auto& other : app.project.tracks)
        {
            const bool used = std::any_of (t->sends.begin(), t->sends.end(), [&] (auto& s) { return s.dest == other->id; });
            if (used || ! app.project.canRoute (trackId, other->id))
                continue;
            menu.addItem (100 + (int) (&other - &app.project.tracks[0]), other->name);
            ++shown;
        }
        if (shown == 0)
            menu.addItem (1, TRANS ("No track to send to"), false);
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&addBtn), [safe = SafePointer<SendsPanel> (this)] (int result)
        {
            if (safe == nullptr || result < 100)
                return;
            auto* tr = safe->track();
            if (tr == nullptr || result - 100 >= (int) safe->app.project.tracks.size())
                return;
            Send s;
            s.dest = safe->app.project.tracks[(size_t) (result - 100)]->id;
            tr->sends.push_back (s);
            safe->app.project.sendStructure();
            safe->rebuild();
        });
    }

    void rebuild()
    {
        rows.clear();
        if (auto* t = track())
            for (auto& s : t->sends)
            {
                auto row = std::make_unique<Row>();
                row->sendId = s.id;
                row->name.setText (describeSend (app.project, s), juce::dontSendNotification);
                row->name.setFont (font (13.0f));
                row->level.setRange (-60.0, 12.0, 0.1);
                row->level.setSkewFactorFromMidPoint (-12.0);
                row->level.setDoubleClickReturnValue (true, 0.0);
                row->level.setTextValueSuffix (TRANS (" dB"));
                row->level.setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 20);
                row->level.setValue (s.db, juce::dontSendNotification);
                row->pre.setClickingTogglesState (true);
                row->pre.setToggleState (s.preFader, juce::dontSendNotification);
                row->pre.setTooltip (TRANS ("Send before the fader (on) or after it (off)"));
                row->mute.setClickingTogglesState (true);
                row->mute.setToggleState (s.mute, juce::dontSendNotification);
                row->mute.setColour (juce::TextButton::buttonOnColourId, orange);
                const auto id = s.id;
                auto* r = row.get();
                row->level.onValueChange = [this, id, r]
                {
                    if (auto* send = find (id))
                    {
                        send->db = (float) r->level.getValue();
                        app.project.sendMix();
                    }
                };
                row->mute.onClick = [this, id, r]
                {
                    if (auto* send = find (id))
                    {
                        send->mute = r->mute.getToggleState();
                        app.project.sendMix();
                    }
                };
                row->pre.onClick = [this, id, r]
                {
                    if (auto* send = find (id))
                    {
                        send->preFader = r->pre.getToggleState();
                        app.project.sendStructure();
                    }
                };
                row->remove.onClick = [this, id]
                {
                    if (auto* tr = track())
                        std::erase_if (tr->sends, [&] (auto& send) { return send.id == id; });
                    app.project.sendStructure();
                    juce::MessageManager::callAsync ([safe = SafePointer<SendsPanel> (this)] { if (safe != nullptr) safe->rebuild(); });
                };
                row->addAndMakeVisible (row->name);
                row->addAndMakeVisible (row->level);
                row->addAndMakeVisible (row->pre);
                row->addAndMakeVisible (row->mute);
                row->addAndMakeVisible (row->remove);
                addAndMakeVisible (*row);
                rows.push_back (std::move (row));
            }
        setSize (380, 16 + 26 + (int) rows.size() * 30);
    }

    AppState& app;
    const juce::Uuid trackId;
    juce::TextButton addBtn { TRANS ("+ Add send") };
    std::vector<std::unique_ptr<Row>> rows;
};
}

ChannelStrip::ChannelStrip (AppState& a, const juce::Uuid& id) : trackId (id), app (a)
{
    nameLabel.setFont (font (13.5f, true));
    nameLabel.setJustificationType (juce::Justification::centred);
    nameLabel.setEditable (false, ! isMaster());
    nameLabel.getProperties().set ("caps", true);
    nameLabel.onTextChange = [this]
    {
        if (auto* t = track())
        {
            t->name = nameLabel.getText();
            app.project.sendMix();
        }
    };
    addAndMakeVisible (nameLabel);

    dbLabel.setFont (mono (12.0f, true));
    dbLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (dbLabel);

    fader.setRange (-60.0, 12.0, 0.1);
    fader.setSkewFactorFromMidPoint (-12.0);
    fader.setDoubleClickReturnValue (true, 0.0);
    fader.setColour (juce::Slider::trackColourId, isMaster() ? orange : blue);
    if (! isMaster())
    {
        fader.onDragStart = [this] { app.automationTouch (trackId, "volume", true); };
        fader.onDragEnd = [this] { app.automationTouch (trackId, "volume", false); };
    }
    fader.onValueChange = [this]
    {
        const float db = (float) fader.getValue();
        if (isMaster())
            app.project.masterDb = db;
        else if (auto* t = track())
            t->volumeDb = db;
        dbLabel.setText (db <= -59.9f ? "-inf" : juce::String (db, 1) + TRANS (" dB"), juce::dontSendNotification);
        app.project.sendMix();
    };
    addAndMakeVisible (fader);
    addAndMakeVisible (meter);
    outBtn.setTooltip (TRANS ("Output: where this plays (master, another track, or device outputs). Drag it onto a track to play through it."));
    if (! isMaster())
    {
        outBtn.payload = "out:" + trackId.toString();
        sendBtn.payload = "send:" + trackId.toString();
        sendBtn.setTooltip (TRANS ("Sends. Drag it onto a track to send to it."));
    }
    outBtn.onClick = [this] { showOutputMenu(); };
    addAndMakeVisible (outBtn);

    if (! isMaster())
    {
        pan.setPanMode();
        pan.onDragStart = [this] { app.automationTouch (trackId, "pan", true); };
        pan.onDragEnd = [this] { app.automationTouch (trackId, "pan", false); };
        pan.onValueChange = [this]
        {
            if (auto* t = track())
            {
                t->pan = (float) pan.getValue();
                app.project.sendMix();
            }
        };
        addAndMakeVisible (pan);

        auto toggle = [this] (juce::TextButton& b, juce::Colour on)
        {
            b.setClickingTogglesState (true);
            b.setColour (juce::TextButton::buttonOnColourId, on);
            addAndMakeVisible (b);
        };
        toggle (rec, red);
        toggle (mute, orange);
        toggle (solo, green);
        rec.onClick = [this] { if (auto* t = track()) { t->armed = rec.getToggleState(); app.project.sendMix(); } };
        mute.onClick = [this] { if (auto* t = track()) { t->mute = mute.getToggleState(); app.project.sendMix(); } };
        solo.onClick = [this] { if (auto* t = track()) { t->solo = solo.getToggleState(); app.project.sendMix(); } };

        sendBtn.onClick = [this] { showSends(); };
        addAndMakeVisible (sendBtn);
    }
    addFx.onClick = [this]
    {
        if (chainFolded && ! slots.empty() && app.openPluginEditor)
            app.openPluginEditor (owner(), juce::Uuid::null());
        else
            pluginmenu::showAddMenu (app, owner(), &addFx);
    };
    addAndMakeVisible (addFx);
    refresh();
}

void ChannelStrip::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        return;
    struct Item { const char* what; juce::String text; };
    std::vector<Item> items { { "vol", TRANS ("MIDI learn: volume") } };
    if (! isMaster())
    {
        items.push_back ({ "pan", TRANS ("MIDI learn: pan") });
        items.push_back ({ "mute", TRANS ("MIDI learn: mute") });
        items.push_back ({ "solo", TRANS ("MIDI learn: solo") });
    }
    juce::PopupMenu menu;
    for (size_t i = 0; i < items.size(); ++i)
    {
        const auto bound = app.midiControl.describe (MidiControl::trackTarget (items[i].what, trackId));
        menu.addItem (1 + (int) i, items[i].text + (bound.isNotEmpty() ? "  (" + bound + ")" : juce::String()), true, app.midiControl.isLearning (MidiControl::trackTarget (items[i].what, trackId)));
    }
    menu.addSeparator();
    menu.addItem (100, TRANS ("Remove the MIDI controls of this strip"));
    menu.showMenuAsync (juce::PopupMenu::Options(), [safe = SafePointer<ChannelStrip> (this), items] (int result)
    {
        if (safe == nullptr || result == 0)
            return;
        auto& midi = safe->app.midiControl;
        if (result == 100)
        {
            for (auto& it : items)
                midi.unbind (MidiControl::trackTarget (it.what, safe->trackId));
            return;
        }
        const auto target = MidiControl::trackTarget (items[(size_t) result - 1].what, safe->trackId);
        if (midi.isLearning (target))
            midi.cancelLearn();
        else
        {
            midi.learn (target);
            safe->app.notify (TRANS ("Move a knob or press a key on your MIDI controller"));
        }
    });
}

juce::String describeSend (const Project& project, const Send& s)
{
    juce::String where;
    if (s.to == Send::To::master)
        where = TRANS ("Master");
    else if (s.to == Send::To::hardware)
        where = s.mono != 0 ? TRANS ("Out ") + juce::String (s.toChannel + 1)
                            : TRANS ("Out ") + juce::String (s.toChannel + 1) + "+" + juce::String (s.toChannel + 2);
    else
    {
        auto* dest = project.findTrack (s.dest);
        where = (dest != nullptr ? dest->name : juce::String ("?")) + (s.toChannel == 2 ? TRANS (" (sidechain)") : juce::String());
    }
    juce::String from;
    if (s.srcBus != 0)
        from = TRANS ("Aux ") + juce::String (s.srcBus + 1) + " > ";
    if (s.mono != 0)
        from += (s.mono == 1 ? TRANS ("L") : TRANS ("R")) + juce::String (" > ");
    return from + where;
}

void ChannelStrip::refresh()
{
    if (isMaster())
    {
        nameLabel.setText (TRANS ("Master"), juce::dontSendNotification);
        fader.setValue (app.project.masterDb, juce::dontSendNotification);
        dbLabel.setText (juce::String (app.project.masterDb, 1) + TRANS (" dB"), juce::dontSendNotification);
        outBtn.setButtonText (pairText (app.project.masterOut));
        rebuildSlots (app.project.masterTrack.plugins, orange);
        return;
    }

    auto* t = track();
    if (t == nullptr)
        return;
    nameLabel.setText (t->name, juce::dontSendNotification);
    fader.setValue (t->volumeDb, juce::dontSendNotification);
    fader.setColour (juce::Slider::trackColourId, grey (t->colour));
    dbLabel.setText (t->volumeDb <= -59.9f ? "-inf" : juce::String (t->volumeDb, 1) + TRANS (" dB"), juce::dontSendNotification);
    pan.setValue (t->pan, juce::dontSendNotification);
    rec.setToggleState (t->armed, juce::dontSendNotification);
    mute.setToggleState (t->mute, juce::dontSendNotification);
    solo.setToggleState (t->solo, juce::dontSendNotification);
    if (t->out.kind == Output::Kind::hardware)
        outBtn.setButtonText (pairText (t->out.channel));
    else if (auto* bus = t->out.kind == Output::Kind::track ? app.project.findTrack (t->out.track) : nullptr)
        outBtn.setButtonText (bus->name);
    else if (t->out.kind == Output::Kind::none)
        outBtn.setButtonText (TRANS ("None"));
    else
        outBtn.setButtonText (TRANS ("Master"));
    sendBtn.setButtonText (t->sends.empty() ? TRANS ("Sends") : TRANS ("Sends (") + juce::String ((int) t->sends.size()) + ")");

    rebuildSlots (t->plugins, grey (t->colour));
}

void ChannelStrip::refreshSlotStates()
{
    auto* t = app.project.findTrack (owner());
    if (t == nullptr || t->plugins.size() != slots.size())
        return;
    for (size_t i = 0; i < slots.size(); ++i)
        slots[i]->setToggleState (app.engine->isSlotOn (t->plugins[i]) && ! app.engine->pluginFailed (t->plugins[i].id), juce::dontSendNotification);
}

void ChannelStrip::rebuildSlots (const std::vector<PluginSlot>& plugins, juce::Colour colour)
{
    slots.clear();
    chainColour = colour;
    for (auto& s : plugins)
    {
        auto b = std::make_unique<SlotButton>();
        const auto id = s.id;
        const bool missing = app.engine->pluginFailed (id);
        b->setButtonText (s.desc.name);
        b->payload = pluginmenu::dragText (owner(), id);
        b->setClickingTogglesState (false);
        b->setToggleState (app.engine->isSlotOn (s) && ! missing, juce::dontSendNotification);
        b->setColour (juce::TextButton::buttonOnColourId, colour);
        b->setTooltip (missing ? TRANS ("Plugin is missing - right-click to remove") : TRANS ("Click to open, right-click for more"));
        b->onClick = [this, id]
        {
            if (app.openPluginEditor)
                app.openPluginEditor (owner(), id);
        };
        b->onRightClick = [this, id, p = b.get()] { pluginmenu::showSlotMenu (app, owner(), id, p); };
        addAndMakeVisible (*b);
        slots.push_back (std::move (b));
    }
    resized();
    repaint();
}

void ChannelStrip::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (3.0f, 2.0f);
    const auto* t = track();
    const auto colour = t != nullptr ? grey (t->colour) : orange;
    if (hardware())   // no card: the panel itself, a thin line between strips, a small mark in the track's colour (Linen: a soft white card)
    {
        if (linen() || ember() || porcelain())
            raised (g, r, 9.0f);
        else
        {
            g.setColour (juce::Colours::black.withAlpha (0.12f));
            g.fillRect (0.0f, 8.0f, 1.0f, (float) getHeight() - 16.0f);
        }
        g.setColour (colour);
        g.fillRoundedRectangle (r.getX() + 8.0f, r.getY() + 4.0f, r.getWidth() - 16.0f, 3.0f, 1.5f);
        g.setColour (inkDim);
        if (pan.isVisible())
        {
            g.setFont (font (9.5f).withExtraKerningFactor (0.14f));
            g.drawText ("PAN", pan.getBounds().withY (pan.getBottom()).withHeight (11), juce::Justification::centred, false);
        }
        if (fader.isVisible())   // the dB scale beside the fader
        {
            const float cx = (float) fader.getBounds().getCentreX();
            g.setFont (font (9.0f));
            float lastY = -100.0f;
            for (float db : { 0.0f, 6.0f, -6.0f, -12.0f, -24.0f, -48.0f })
            {
                const float y = (float) fader.getY() + (float) fader.getPositionOfValue (db);
                if (std::abs (y - lastY) < 11.0f)   // a short fader keeps only the marks that fit
                    continue;
                lastY = y;
                g.setColour ((ember() ? juce::Colours::white : juce::Colours::black).withAlpha (ember() ? 0.12f : porcelain() ? 0.2f : 0.35f));
                g.fillRect (cx - 12.0f, y, 24.0f, 1.0f);
                g.setColour (inkDim);
                g.drawText (db > 0 ? "+" + juce::String ((int) db) : juce::String ((int) db),
                            juce::Rectangle<float> ((float) fader.getX(), y - 6.0f, cx - 15.0f - (float) fader.getX(), 12.0f), juce::Justification::centredRight, false);
            }
        }
        for (size_t i = 0; ! isMaster() && i < app.project.tracks.size(); ++i)
            if (app.project.tracks[i]->id == trackId)
            {
                g.setColour (juce::Colours::black.withAlpha (0.07f));
                g.setFont (mono (r.getHeight() * 0.3f, true));
                g.drawFittedText (juce::String (i + 1), r.toNearestInt().withTrimmedTop (10).withTrimmedLeft (6).withHeight (r.getHeight() * 0.3f), juce::Justification::topLeft, 1, 0.4f);
            }
        if (hover)
        {
            g.setColour (green);
            g.drawRoundedRectangle (r, 8.0f, 3.0f);
        }
        return;
    }
    raised (g, r, 8.0f);
    // the strip's colour glows down from its top, and faintly back up from its foot
    g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.42f), 0.0f, r.getY(), colour.withAlpha (0.0f), 0.0f, r.getY() + 70.0f, false));
    g.fillRoundedRectangle (r.withHeight (70.0f), 7.0f);
    g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.0f), 0.0f, r.getBottom() - 90.0f, colour.withAlpha (0.18f), 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r.withTop (r.getBottom() - 90.0f), 7.0f);
    g.setColour (colour);
    g.fillRoundedRectangle (r.getX() + 8.0f, r.getY() + 4.0f, r.getWidth() - 16.0f, 4.0f, 2.0f);
    // the number of the track in the project, from 1: big, a little lighter than the strip, part of its look (the controls are over it)
    for (size_t i = 0; ! isMaster() && i < app.project.tracks.size(); ++i)
        if (app.project.tracks[i]->id == trackId)
        {
            g.setColour (juce::Colours::white.withAlpha (dark ? 0.07f : 0.55f));
            g.setFont (mono (r.getHeight() * 0.3f, true));
            g.drawFittedText (juce::String (i + 1), r.toNearestInt().withTrimmedTop (10).withTrimmedLeft (6).withHeight (r.getHeight() * 0.3f), juce::Justification::topLeft, 1, 0.4f);
        }
    if (hover)
    {
        g.setColour (green);
        g.drawRoundedRectangle (r, 8.0f, 3.0f);
    }
}

void ChannelStrip::resized()
{
    auto r = getLocalBounds().reduced (4, 3);
    r.removeFromTop (4);
    nameLabel.setBounds (r.removeFromTop (18));
    r.removeFromTop (2);

    // A short strip gives up its controls, the least used first, so that the fader stays long enough to work:
    // the plugin list (folded into one button), output and sends, the dB value, pan, the plugin button.
    // Name, fader, meter and R M S always stay.
    int spare = r.getHeight() - 64 - (isMaster() ? 0 : 22);
    bool enough = true;
    auto fits = [&] (int h)
    {
        enough = enough && spare >= h;
        if (enough)
            spare -= h;
        return enough;
    };
    const bool showFx = fits (18);
    const bool showPan = ! isMaster() && fits (hardware() ? 44 : 33);
    const bool showDb = fits (18);
    const bool showRouting = fits (21);
    const int listRows = juce::jmax ((int) slots.size(), chainRows);
    const bool showList = fits (18 * listRows);

    chainFolded = ! showList && ! slots.empty();
    addFx.setButtonText (chainFolded ? "FX " + juce::String ((int) slots.size()) : TRANS ("+ plugin"));
    addFx.setColour (juce::TextButton::buttonOnColourId, chainColour);
    addFx.setToggleState (chainFolded, juce::dontSendNotification);

    for (auto& s : slots)
    {
        s->setVisible (showList);
        if (showList)
            s->setBounds (r.removeFromTop (18).reduced (0, 1));
    }
    addFx.setVisible (showFx);
    if (showFx)
        addFx.setBounds (r.removeFromTop (18).reduced (0, 1));
    if (showList)
        r.removeFromTop (18 * (listRows - (int) slots.size()));   // the room a longer chain on another strip takes

    pan.setVisible (showPan);
    outBtn.setVisible (showRouting);
    sendBtn.setVisible (showRouting && ! isMaster());
    if (showPan)
    {
        r.removeFromTop (1);
        pan.setBounds (r.removeFromTop (32).withSizeKeepingCentre (32, 32));
        if (hardware())
            r.removeFromTop (11);   // the word PAN under the knob
    }
    if (showRouting)
    {
        r.removeFromTop (3);
        auto routing = r.removeFromTop (18).reduced (0, 1);
        if (isMaster())
            outBtn.setBounds (routing);
        else
        {
            outBtn.setBounds (routing.removeFromLeft (routing.getWidth() / 2 - 1));
            routing.removeFromLeft (2);
            sendBtn.setBounds (routing);
        }
    }

    if (! isMaster())
    {
        auto buttons = r.removeFromBottom (20);
        r.removeFromBottom (2);
        const int bw = (buttons.getWidth() - 4) / 3;
        rec.setBounds (buttons.removeFromLeft (bw));
        buttons.removeFromLeft (2);
        mute.setBounds (buttons.removeFromLeft (bw));
        buttons.removeFromLeft (2);
        solo.setBounds (buttons);
    }
    dbLabel.setVisible (showDb);
    if (showDb)
        dbLabel.setBounds (r.removeFromBottom (18));
    fader.setPopupDisplayEnabled (! showDb, false, getTopLevelComponent());   // the value is still seen while dragging
    r.removeFromBottom (2);

    meter.setBounds (r.removeFromRight (12).reduced (0, 4));
    r.removeFromRight (4);
    fader.setBounds (r);
}

void ChannelStrip::showOutputMenu()
{
    const auto names = activeOutputs (app);
    juce::PopupMenu menu;
    auto* t = track();
    if (t != nullptr)
    {
        menu.addItem (1, TRANS ("Master"), t->out.kind == Output::Kind::master || app.project.canRoute (trackId, Project::masterTrackId()),
                      t->out.kind == Output::Kind::master);
        menu.addItem (4, TRANS ("None (plays through its sends only)"), true, t->out.kind == Output::Kind::none);
        menu.addSectionHeader (TRANS ("Track (bus)"));
        int shown = 0;
        for (auto& other : app.project.tracks)
            if (app.project.canRoute (trackId, other->id))
            {
                menu.addItem (100 + (int) (&other - &app.project.tracks[0]), other->name, true,
                              t->out.kind == Output::Kind::track && t->out.track == other->id);
                ++shown;
            }
        if (shown == 0)
            menu.addItem (2, TRANS ("No other track"), false);
    }
    menu.addSectionHeader (TRANS ("Device output"));
    for (int i = 0; i + 1 < names.size(); i += 2)
        menu.addItem (200 + i, names[i] + " + " + names[i + 1], true,
                      isMaster() ? app.project.masterOut == i : (t != nullptr && t->out.kind == Output::Kind::hardware && t->out.channel == i));
    if (names.size() < 4)
        menu.addItem (3, TRANS ("More outputs: switch them on in Options"), false);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&outBtn), [safe = SafePointer<ChannelStrip> (this)] (int result)
    {
        if (safe == nullptr || (result < 100 && result != 1 && result != 4))
            return;
        auto& project = safe->app.project;
        if (safe->isMaster())
            project.masterOut = result - 200;
        else if (auto* tr = safe->track())
        {
            if (result == 1)
                tr->out = {};
            else if (result == 4)
            {
                tr->out = {};
                tr->out.kind = Output::Kind::none;
            }
            else if (result >= 200)
            {
                tr->out.kind = Output::Kind::hardware;
                tr->out.channel = result - 200;
            }
            else if (result - 100 < (int) project.tracks.size())
            {
                tr->out.kind = Output::Kind::track;
                tr->out.track = project.tracks[(size_t) (result - 100)]->id;
            }
        }
        project.sendStructure();
    });
}

bool ChannelStrip::isInterestedInDragSource (const SourceDetails& d)
{
    if (pluginmenu::isDrag (d.description))
        return true;
    const auto text = d.description.toString();
    const auto kind = text.upToFirstOccurrenceOf (":", false, false);
    const juce::Uuid source (text.fromFirstOccurrenceOf (":", false, false));
    if (source == trackId || (kind != "out" && kind != "send"))
        return false;
    if (isMaster())
        return kind == "out" && app.project.canRoute (source, trackId);
    return app.project.canRoute (source, trackId);
}

void ChannelStrip::itemDropped (const SourceDetails& d)
{
    hover = false;
    repaint();
    if (pluginmenu::isDrag (d.description))
    {
        pluginmenu::drop (app, d.description, owner());
        return;
    }
    const auto text = d.description.toString();
    const auto kind = text.upToFirstOccurrenceOf (":", false, false);
    const juce::Uuid source (text.fromFirstOccurrenceOf (":", false, false));
    // the strips are rebuilt by the change, so do it after this call has returned
    juce::MessageManager::callAsync ([&app = app, kind, source, target = trackId]
    {
        if (kind == "send")
            app.project.addSend (source, target);
        else
        {
            app.project.checkpoint (false, false, false, true);
            if (! app.project.routeOutput (source, target))
                app.project.discardCheckpoint();
        }
    });
}

void showSendsPanel (AppState& app, const juce::Uuid& trackId, juce::Rectangle<int> screenArea)
{
    juce::CallOutBox::launchAsynchronously (std::make_unique<SendsPanel> (app, trackId), screenArea, nullptr);
}

void ChannelStrip::showSends()
{
    showSendsPanel (app, trackId, sendBtn.getScreenBounds());
}

// ---------------------------------------------------------------- MixerView

MixerView::MixerView (AppState& a) : app (a)
{
    app.project.listeners.add (this);
    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (false, true);
    addAndMakeVisible (viewport);
    rebuild();
    startTimerHz (30);
}

MixerView::~MixerView()
{
    app.project.listeners.remove (this);
}

void MixerView::paint (juce::Graphics& g)
{
    body (g, getLocalBounds());
}

void MixerView::resized()
{
    const int w = ChannelStrip::stripWidth;
    master->setBounds (getWidth() - w - 6, 0, w, getHeight());
    viewport.setBounds (0, 0, getWidth() - w - 12, getHeight());
    content.setSize (juce::jmax (viewport.getWidth(), (int) strips.size() * w), viewport.getMaximumVisibleHeight());
    for (size_t i = 0; i < strips.size(); ++i)
        strips[i]->setBounds ((int) i * w, 0, w, content.getHeight());
}

void MixerView::rebuild()
{
    strips.clear();
    content.removeAllChildren();
    for (auto& t : app.project.tracks)
    {
        if (app.project.hiddenByFolder (*t))
            continue;
        strips.push_back (std::make_unique<ChannelStrip> (app, t->id));
        content.addAndMakeVisible (*strips.back());
    }
    if (master == nullptr)
    {
        master = std::make_unique<ChannelStrip> (app, juce::Uuid::null());
        addAndMakeVisible (*master);
    }
    master->refresh();   // its plugin chain changes with the project too
    alignChains();
    resized();
}

void MixerView::alignChains()
{
    int rows = master->slotCount();
    for (auto& s : strips)
        rows = juce::jmax (rows, s->slotCount());
    for (auto& s : strips)
        s->setChainRows (rows);
    master->setChainRows (rows);
}

void MixerView::structureChanged() { rebuild(); }

void MixerView::mixChanged()
{
    for (auto& s : strips)
        s->refresh();
    master->refresh();
    alignChains();
}

void MixerView::timerCallback()
{
    if (! isShowing())
        return;
    for (auto& s : strips)
    {
        auto p = app.peaks[s->trackId.toString()];
        s->setPeaks (p.first, p.second);
        s->refreshSlotStates();
    }
    master->setPeaks (app.masterPeaks.first, app.masterPeaks.second);
}
}
