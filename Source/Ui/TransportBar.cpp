#include "TransportBar.h"
#include <BinaryData.h>

namespace daw
{
using namespace theme;

TransportBar::TransportBar (AppState& a) : app (a)
{
    app.project.listeners.add (this);

    for (auto* b : { &rewind, &play, &stop, &record, &loop, &punch, &metronome, &snap, &razor, &monitor })
        addAndMakeVisible (*b);
    addAndMakeVisible (addButton);
    for (auto* b : { &loop, &punch, &metronome, &snap, &razor, &monitor, &play, &record })
        b->setClickingTogglesState (false);

    rewind.onClick = [this]
    {
        app.engine->setPosition (app.project.loopOn ? app.project.loopStart : 0.0);
    };
    play.onClick = [this] { app.engine->togglePlay(); syncButtons(); };
    stop.onClick = [this]
    {
        const bool wasRunning = app.engine->isPlaying();
        app.engine->stop();
        if (! wasRunning)
            app.engine->setPosition (0.0);
        syncButtons();
    };
    record.onClick = [this]
    {
        if (app.engine->isRecording())
            app.engine->stop();
        else if (! app.engine->startRecording())
            setMessage (TRANS ("Arm a track first: press R on the track"));
        syncButtons();
    };
    loop.onClick = [this]
    {
        app.project.loopOn = ! app.project.loopOn;
        if (app.project.loopOn)   // Repeat plays the time selection; without one, the whole project
        {
            app.project.loopStart = app.hasTimeSelection() ? app.selStart : 0.0;
            app.project.loopEnd = app.hasTimeSelection() ? app.selEnd : 0.0;
        }
        app.project.sendSettings();
    };
    punch.onClick = [this]
    {
        app.project.punchOn = ! app.project.punchOn;
        if (app.project.punchOn)   // the punch is the time selection, like Repeat
        {
            app.project.punchStart = app.hasTimeSelection() ? app.selStart : 0.0;
            app.project.punchEnd = app.hasTimeSelection() ? app.selEnd : 0.0;
            if (! app.hasTimeSelection())
                setMessage (TRANS ("Punch: select a stretch of time first (drag on the ruler)"));
        }
        app.project.sendSettings();
    };
    metronome.onClick = [this] { app.project.metronome = ! app.project.metronome; app.project.sendSettings(); };
    metronome.setTooltip (TRANS ("Metronome (M). Right click: count-in before recording, sound, volume"));
    metronome.onRightClick = [this] { showMetronomeMenu(); };
    snap.onClick = [this] { app.project.snap = ! app.project.snap; app.project.sendSettings(); };
    razor.onClick = [this] { app.razorTool = ! app.razorTool; syncButtons(); };
    gridSize.addItem (TRANS ("Auto"), 1);   // item id: the divisor, 1 = follow the zoom
    for (int d = 2; d <= 64; d *= 2)
        gridSize.addItem ("1/" + juce::String (d), d);
    gridSize.setTooltip (TRANS ("Grid of the timeline (Auto follows the zoom)"));
    gridSize.onChange = [this]
    {
        const int id = gridSize.getSelectedId();
        app.project.gridDiv = id > 1 ? id : 0;
        app.project.sendSettings();
    };
    addAndMakeVisible (gridSize);
    polyGrid.addItem (TRANS ("2nd time signature: off"), 1);   // item id: beats * 100 + note value
    for (auto [n, d] : commonSignatures())
        polyGrid.addItem (TRANS ("2nd time signature: ") + juce::String (n) + "/" + juce::String (d), n * 100 + d);
    polyGrid.setTooltip (TRANS ("A second time signature laid over the first, at the same tempo (4/4 over 7/8). Its bar lines are drawn in teal; things snap to the nearest line of either grid"));
    polyGrid.onChange = [this]
    {
        const int id = polyGrid.getSelectedId();
        app.project.polyNum = id > 1 ? id / 100 : 0;
        app.project.polyDen = id > 1 ? id % 100 : 4;
        app.project.sendSettings();
    };
    addAndMakeVisible (polyGrid);
    monitor.onClick = [this] { app.project.monitor = ! app.project.monitor; app.project.sendSettings(); };

    bpm.setRange (20.0, 300.0, 0.5);
    bpm.setIncDecButtonsMode (juce::Slider::incDecButtonsDraggable_Vertical);
    bpm.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 60, 18);
    bpm.setTextBoxIsEditable (true);
    bpm.setTextValueSuffix (TRANS (" BPM"));
    bpm.setNumDecimalPlacesToDisplay (1);
    bpm.setColour (juce::Slider::textBoxTextColourId, ink);
    bpm.lookAndFeelChanged();
    bpm.setTooltip (TRANS ("Tempo at the start: type a value, click the arrows or drag up and down. Right click the ruler for a change later on"));
    bpm.onDragStart = [this] { bpmHeld = true; };
    bpm.onDragEnd = [this]
    {
        bpmHeld = false;
        app.project.setStartTempo (bpm.getValue());
    };
    bpm.onValueChange = [this]
    {
        if (! bpmHeld)
            app.project.setStartTempo (bpm.getValue());
    };
    addAndMakeVisible (bpm);
    tap.setTooltip (TRANS ("Tap the tempo: click in time with the music (the tempo is set from the last clicks)"));
    tap.onClick = [this]
    {
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        if (! tapTimes.empty() && now - tapTimes.back() > 2.0)
            tapTimes.clear();
        tapTimes.push_back (now);
        if (tapTimes.size() > 8)
            tapTimes.erase (tapTimes.begin());
        if (tapTimes.size() >= 2)
            bpm.setValue (juce::jlimit (20.0, 300.0, 60.0 * double (tapTimes.size() - 1) / (tapTimes.back() - tapTimes.front())));
    };
    addAndMakeVisible (tap);

    timeSig.setTooltip (TRANS ("Time signature: click to change"));
    timeSig.onClick = [this] { showTimeSignatureMenu(); };
    addAndMakeVisible (timeSig);
    branch.setTooltip (TRANS ("Project branches: other versions of the arrangement in this session"));
    branch.onClick = [this] { showBranchMenu(); };
    addAndMakeVisible (branch);

    syncButtons();
    startTimerHz (20);
}

TransportBar::~TransportBar()
{
    app.project.listeners.remove (this);
}

namespace
{
// A small box to type a time signature such as 7/8
class SignatureBox : public juce::Component
{
public:
    explicit SignatureBox (std::function<void (int, int)> apply) : onApply (std::move (apply))
    {
        edit.setText ("7/8", false);
        edit.setJustification (juce::Justification::centred);
        edit.setFont (theme::mono (16.0f, true));
        edit.onReturnKey = [this]
        {
            const auto text = edit.getText().trim();
            const int slash = text.indexOfChar ('/');
            const int n = slash > 0 ? text.substring (0, slash).getIntValue() : 0, d = slash > 0 ? text.substring (slash + 1).getIntValue() : 0;
            if (n >= 1 && n <= 32 && (d == 1 || d == 2 || d == 4 || d == 8 || d == 16 || d == 32))
                onApply (n, d);
            close();
        };
        edit.onEscapeKey = [this] { close(); };
        addAndMakeVisible (edit);
        setSize (110, 34);
    }

    void resized() override { edit.setBounds (getLocalBounds().reduced (4)); }
    void parentHierarchyChanged() override
    {
        if (getParentComponent() != nullptr)
        {
            edit.grabKeyboardFocus();
            edit.selectAll();
        }
    }

private:
    void close()
    {
        if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
            box->dismiss();
    }

    juce::TextEditor edit;
    std::function<void (int, int)> onApply;
};
}

void TransportBar::showTimeSignatureMenu()
{
    static const int common[][2] { { 2, 4 }, { 3, 4 }, { 4, 4 }, { 5, 4 }, { 6, 4 }, { 7, 4 }, { 2, 2 }, { 3, 2 }, { 3, 8 }, { 5, 8 }, { 6, 8 }, { 7, 8 }, { 9, 8 }, { 12, 8 } };
    juce::PopupMenu menu;
    for (auto& s : common)
        menu.addItem (s[0] * 100 + s[1], juce::String (s[0]) + "/" + juce::String (s[1]), true, s[0] == app.project.timeSigNum && s[1] == app.project.timeSigDen);
    menu.addSeparator();
    menu.addItem (1, TRANS ("Other..."));

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&timeSig), [this, safe = juce::Component::SafePointer<TransportBar> (this)] (int r)
    {
        if (safe == nullptr || r == 0)
            return;
        auto set = [this] (int n, int d)
        {
            app.project.timeSigNum = n;
            app.project.timeSigDen = d;
            app.project.sendSettings();
        };
        if (r == 1)
            juce::CallOutBox::launchAsynchronously (std::make_unique<SignatureBox> (set), timeSig.getScreenBounds(), nullptr);
        else
            set (r / 100, r % 100);
    });
}

void TransportBar::showBranchMenu()
{
    auto& pr = app.project;
    auto ask = [this] (const juce::String& title, const juce::String& initial, std::function<void (const juce::String&)> done)
    {
        auto* w = new juce::AlertWindow (title, {}, juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", initial, TRANS ("Name"));
        w->addButton (TRANS ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
        w->addButton (TRANS ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([w, done] (int r)
        {
            if (r == 1)
                done (w->getTextEditorContents ("name"));
        }), true);
    };
    auto safe = juce::Component::SafePointer<TransportBar> (this);
    auto refresh = [safe] { if (safe != nullptr) safe->syncButtons(); };

    juce::PopupMenu menu;
    for (auto& b : pr.branches)
    {
        const auto id = b.id;
        menu.addItem (b.name, true, b.id == pr.currentBranch, [this, id, refresh]
        {
            app.switchBranch (id);
            refresh();
        });
    }
    if (! pr.branches.empty())
        menu.addSeparator();
    menu.addItem (TRANS ("New branch from here..."), [this, ask, refresh]
    {
        ask (TRANS ("New branch"), {}, [this, refresh] (const juce::String& name)
        {
            app.createBranch (name);
            refresh();
        });
    });

    if (! pr.branches.empty())
    {
        const auto current = pr.currentBranch;
        juce::String currentName;
        for (auto& b : pr.branches)
            if (b.id == current)
                currentName = b.name;
        menu.addItem (TRANS ("Rename this branch..."), [this, ask, refresh, current, currentName]
        {
            ask (TRANS ("Rename the branch"), currentName, [this, refresh, current] (const juce::String& name)
            {
                app.project.renameBranch (current, name);
                refresh();
            });
        });

        juce::PopupMenu merge, remove;
        for (auto& b : pr.branches)
        {
            if (b.id == current)
                continue;
            const auto from = b.id;
            remove.addItem (b.name, [this, from, refresh]
            {
                app.project.deleteBranch (from);
                refresh();
            });
            juce::PopupMenu tracks;
            if (auto* ts = b.data["tracks"].getArray())
                for (auto& tv : *ts)
                {
                    const auto track = juce::Uuid (tv["id"].toString());
                    juce::PopupMenu parts;
                    auto take = [this, from, track, refresh] (int bits)
                    {
                        app.mergeBranch (from, track, bits);
                        refresh();
                    };
                    parts.addItem (TRANS ("Everything"), [take] { take (Project::mergeClips | Project::mergeChain | Project::mergeMix); });
                    parts.addSeparator();
                    parts.addItem (TRANS ("Clips and automation"), [take] { take (Project::mergeClips); });
                    parts.addItem (TRANS ("Plugin chain"), [take] { take (Project::mergeChain); });
                    parts.addItem (TRANS ("Fader, pan, EQ, mute, solo"), [take] { take (Project::mergeMix); });
                    tracks.addSubMenu (tv["name"].toString(), parts);
                }
            merge.addSubMenu (b.name, tracks);
        }
        if (pr.branches.size() > 1)
        {
            menu.addSubMenu (TRANS ("Take a track from..."), merge);
            menu.addSubMenu (TRANS ("Delete a branch"), remove);
        }
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&branch));
}

void TransportBar::setMessage (const juce::String& m)
{
    if (onMessage)
        onMessage (m);
}

void TransportBar::syncButtons()
{
    play.setToggleState (app.engine->isPlaying() && ! app.engine->isRecording(), juce::dontSendNotification);
    record.setToggleState (app.engine->isRecording(), juce::dontSendNotification);
    loop.setToggleState (app.project.loopOn, juce::dontSendNotification);
    punch.setToggleState (app.project.punchOn, juce::dontSendNotification);
    metronome.setToggleState (app.project.metronome, juce::dontSendNotification);
    snap.setToggleState (app.project.snap, juce::dontSendNotification);
    razor.setToggleState (app.razorTool, juce::dontSendNotification);
    gridSize.setSelectedId (juce::jmax (1, app.project.gridDiv), juce::dontSendNotification);
    polyGrid.setSelectedId (app.project.polyNum > 0 ? app.project.polyNum * 100 + app.project.polyDen : 1, juce::dontSendNotification);
    monitor.setToggleState (app.project.monitor, juce::dontSendNotification);
    timeSig.setButtonText (juce::String (app.project.timeSigNum) + "/" + juce::String (app.project.timeSigDen));
    {
        juce::String name = TRANS ("Branches");
        for (auto& b : app.project.branches)
            if (b.id == app.project.currentBranch)
                name = b.name;
        branch.setButtonText (name);
    }
    if (! bpmHeld && std::abs (bpm.getValue() - app.project.bpm) > 1.0e-6)
        bpm.setValue (app.project.bpm, juce::dontSendNotification);
}

void TransportBar::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
        return;
    // right click on the bar: choose which buttons it shows
    auto hidden = juce::StringArray::fromTokens (app.props.getUserSettings()->getValue ("toolbarHidden"), ",", "");
    const std::pair<const char*, juce::String> items[] { { "tempo", TRANS ("Tempo") }, { "timesig", TRANS ("Time signature") }, { "loop", TRANS ("Repeat") }, { "punch", TRANS ("Punch in/out") },
                                                        { "metronome", TRANS ("Metronome") }, { "snap", TRANS ("Snap") }, { "razor", TRANS ("Razor") }, { "monitor", TRANS ("Monitor") } };
    juce::PopupMenu menu;
    menu.addSectionHeader (TRANS ("Show in the toolbar"));
    for (int i = 0; i < 8; ++i)
        menu.addItem (1 + i, items[i].second, true, ! hidden.contains (items[i].first));
    menu.showMenuAsync ({}, [this, hidden, items] (int r) mutable
    {
        if (r < 1 || r > 8)
            return;
        const juce::String key = items[r - 1].first;
        if (hidden.contains (key))
            hidden.removeString (key);
        else
            hidden.add (key);
        app.props.getUserSettings()->setValue ("toolbarHidden", hidden.joinIntoString (","));
        app.props.saveIfNeeded();
        resized();
    });
}

void TransportBar::showMetronomeMenu()
{
    auto& p = app.project;
    juce::PopupMenu menu;
    menu.addSectionHeader (TRANS ("Count-in before recording"));
    for (int bars : { 0, 1, 2, 4 })
        menu.addItem (100 + bars, bars == 0 ? TRANS ("None") : juce::String (bars) + (bars == 1 ? TRANS (" bar") : TRANS (" bars")), true, p.countInBars == bars);
    menu.addSectionHeader (TRANS ("Sound"));
    menu.addItem (200, TRANS ("Beep"), true, p.clickSound == 0);
    menu.addItem (201, TRANS ("Click"), true, p.clickSound == 1);
    menu.addSectionHeader (TRANS ("Volume"));
    menu.addItem (300, TRANS ("Quiet"), true, p.clickDb < -14.0f);
    menu.addItem (301, TRANS ("Normal"), true, p.clickDb >= -14.0f && p.clickDb < -6.0f);
    menu.addItem (302, TRANS ("Loud"), true, p.clickDb >= -6.0f);
    menu.addSeparator();
    menu.addItem (400, TRANS ("Accent the first beat of a bar"), true, p.clickAccent);
    menu.addItem (401, TRANS ("Accents inside the bar...") + (p.clickGroups.isNotEmpty() ? "  (" + p.clickGroups + ")" : juce::String()), true, p.accentMask (p.timeSigNum) != 0);
    menu.addItem (402, TRANS ("Click the 2nd time signature too") + (p.polyNum > 0 ? "  (" + juce::String (p.polyNum) + "/" + juce::String (p.polyDen) + ")" : juce::String()), p.polyNum > 0, p.clickPoly);
    juce::PopupMenu outputs;
    outputs.addItem (500, TRANS ("With the master"), true, p.clickOut < 0);
    const auto names = app.outputNames();
    for (int i = 0; i + 1 < names.size(); i += 2)
        outputs.addItem (501 + i, juce::String (i + 1) + "+" + juce::String (i + 2) + "  " + names[i], true, p.clickOut == i);
    menu.addSubMenu (TRANS ("Click output"), outputs);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&metronome), [this] (int r)
    {
        auto& pr = app.project;
        if (r >= 100 && r < 200)
            pr.countInBars = r - 100;
        else if (r == 200 || r == 201)
            pr.clickSound = r - 200;
        else if (r >= 300 && r <= 302)
            pr.clickDb = r == 300 ? -18.0f : r == 301 ? -9.0f : -3.0f;
        else if (r == 400)
            pr.clickAccent = ! pr.clickAccent;
        else if (r == 402)
            pr.clickPoly = ! pr.clickPoly;
        else if (r >= 500)
            pr.clickOut = r - 501;
        else if (r == 401)
        {
            auto* w = new juce::AlertWindow (TRANS ("Accents inside the bar"), TRANS ("How the beats of a bar are grouped, for example 2+2+3 for 7/8. Several, with commas: each time signature takes the one that fills its bar."),
                                             juce::MessageBoxIconType::NoIcon);
            w->addTextEditor ("groups", pr.clickGroups, TRANS ("Groups"));
            w->addTextEditor ("poly", pr.clickPolyGroups, TRANS ("Groups of the 2nd time signature"));
            w->addButton (TRANS ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
            w->addButton (TRANS ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w, safe = juce::Component::SafePointer<TransportBar> (this)] (int ok)
            {
                if (safe == nullptr || ok != 1)
                    return;
                app.project.clickGroups = w->getTextEditorContents ("groups").trim();
                app.project.clickPolyGroups = w->getTextEditorContents ("poly").trim();
                app.project.sendSettings();
            }), true);
            return;
        }
        else
            return;
        pr.sendSettings();
    });
}

void TransportBar::timerCallback()
{
    syncButtons();
    auto* device = app.engine->deviceManager.getCurrentAudioDevice();
    const auto oldStatus = status;
    status = device != nullptr ? juce::String (device->getCurrentSampleRate() / 1000.0, 1) + TRANS (" kHz   ") + juce::String (device->getCurrentBufferSizeSamples())
                                     + TRANS (" smp   CPU ") + juce::String ((int) std::round (app.engine->deviceManager.getCpuUsage() * 100.0)) + TRANS ("%\nDelay in ")
                                     + juce::String (device->getInputLatencyInSamples() * 1000.0 / device->getCurrentSampleRate(), 1) + TRANS (" ms / out ")
                                     + juce::String (device->getOutputLatencyInSamples() * 1000.0 / device->getCurrentSampleRate(), 1) + TRANS (" ms")
                                     + "   XRUN " + juce::String (app.engine->deviceManager.getXRunCount())
                               : juce::String (TRANS ("No audio device"));
    if (status != oldStatus)
        repaint (getWidth() - 360, 0, 360, getHeight());
    repaint (resizedTimeBox);
}

void TransportBar::paint (juce::Graphics& g)
{
    fillGradient (g, getLocalBounds().toFloat(), 0.0f, frameTop, frameBottom);
    g.setColour (dark ? juce::Colour (0xff262626) : juce::Colours::white);
    g.fillRect (0, 0, getWidth(), 1);
    g.setColour (groove);
    g.fillRect (0, getHeight() - 1, getWidth(), 1);

    const auto box = resizedTimeBox.toFloat();
    screen (g, box, 2.0f, app.engine->isRecording() ? red : orange);
    const double pos = app.engine->getPositionSeconds();
    const int mins = (int) (pos / 60.0);
    const double secs = pos - mins * 60.0;
    g.setColour (ink);
    g.setFont (mono (14.0f, true));

    const auto seg = app.project.tempoAt (pos);
    const double spb = seg.secondsPerBeat();
    const double since = (pos - seg.barOrigin()) / spb;   // beats since the bar line the tempo runs from
    const auto beats = (int) std::floor (since);
    // one line as in Reaper: bars.beats.hundredths / minutes:seconds
    g.drawText (juce::String (seg.firstBar + beats / seg.num + 1) + "." + juce::String (beats % seg.num + 1) + "." + juce::String ((int) ((since - beats) * 100.0)).paddedLeft ('0', 2)
                    + " / " + juce::String (mins) + ":" + juce::String (secs, 3).paddedLeft ('0', 6),
                box.toNearestInt(), juce::Justification::centred, false);

    g.setFont (font (12.5f));
    // The Redwing logo at the very end of the bar, after the status text
    static const juce::Image wordLight = juce::ImageFileFormat::loadFrom (BinaryData::wordmarklight_png, BinaryData::wordmarklight_pngSize),
                             wordDark = juce::ImageFileFormat::loadFrom (BinaryData::wordmarkdark_png, BinaryData::wordmarkdark_pngSize);
    const float logoH = (float) getHeight() - 6.0f, logoW = logoH * 3.0f;
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (dark ? wordDark : wordLight, juce::Rectangle<float> ((float) getWidth() - logoW - 10.0f, 3.0f, logoW, logoH), juce::RectanglePlacement::stretchToFit);

    auto right = getLocalBounds().removeFromRight (350 + (int) logoW + 10).reduced (12, 6);
    right.removeFromRight ((int) logoW + 6);
    g.setColour (inkDim);
    g.drawFittedText (status, right, juce::Justification::centredRight, 2);
}

void TransportBar::resized()
{
    auto r = getLocalBounds().reduced (4, 2);
    const auto hidden = juce::StringArray::fromTokens (app.props.getUserSettings()->getValue ("toolbarHidden"), ",", "");
    auto shown = [&hidden] (const char* key) { return ! hidden.contains (key); };
    addButton.setBounds (r.removeFromLeft (r.getHeight()));
    r.removeFromLeft (28);

    const int s = r.getHeight();
    for (auto* b : { &rewind, &stop, &play, &record })
    {
        b->setBounds (r.removeFromLeft (s + 2));
        r.removeFromLeft (2);
    }
    r.removeFromLeft (14);
    resizedTimeBox = r.removeFromLeft (170);
    r.removeFromLeft (6);

    bpm.setVisible (shown ("tempo"));
    if (bpm.isVisible())
    {
        bpm.setBounds (r.removeFromLeft (112));
        r.removeFromLeft (4);
        tap.setBounds (r.removeFromLeft (40).withSizeKeepingCentre (40, 20));
        r.removeFromLeft (8);
    }
    tap.setVisible (bpm.isVisible());
    timeSig.setVisible (shown ("timesig"));
    if (timeSig.isVisible())
        timeSig.setBounds (r.removeFromLeft (36).withSizeKeepingCentre (36, 20));
    r.removeFromLeft (8);
    branch.setBounds (r.removeFromLeft (110).withSizeKeepingCentre (110, 20));
    r.removeFromLeft (14);

    const std::pair<juce::Button*, const char*> icons[] { { &loop, "loop" }, { &punch, "punch" }, { &metronome, "metronome" }, { &snap, "snap" }, { &razor, "razor" }, { &monitor, "monitor" } };
    for (auto& [b, key] : icons)
    {
        b->setVisible (shown (key));
        if (b->isVisible())
        {
            b->setBounds (r.removeFromLeft (s + 2));
            r.removeFromLeft (2);
        }
    }
    // the grid boxes of the snap button follow all the buttons, so the buttons stay together
    gridSize.setVisible (snap.isVisible());
    polyGrid.setVisible (snap.isVisible());
    if (snap.isVisible())
    {
        r.removeFromLeft (6);
        gridSize.setBounds (r.removeFromLeft (70).withSizeKeepingCentre (70, 24));
        r.removeFromLeft (4);
        polyGrid.setBounds (r.removeFromLeft (200).withSizeKeepingCentre (200, 24));
    }
}
}
