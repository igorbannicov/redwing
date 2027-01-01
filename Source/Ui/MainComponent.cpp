#include "MainComponent.h"
#include <BinaryData.h>
#include "Api/Api.h"
#include "MarkerList.h"
#include "MixDoctor.h"
#include "TroubleSpotWindow.h"
#include "OptionsWindow.h"
#include "DockableWindow.h"

namespace daw
{
using namespace theme;

// A docked panel (mixer, piano roll, routing, keyboard) in a window of its own; closing the window docks it again
class PanelWindow : public DockableWindow,
                    public juce::DragAndDropContainer
{
public:
    PanelWindow (AppState& a, const juce::String& title, juce::Component& panel, std::function<void()> closed)
        : DockableWindow (title, bodyTop, juce::DocumentWindow::allButtons), app (a), onClosed (std::move (closed))
    {
        setContentNonOwned (&panel, true);
        setResizable (true, false);
        setResizeLimits (480, 220, 4000, 3000);
        centreWithSize (1000, 420);
        setVisible (true);
    }

    ~PanelWindow() override { clearContentComponent(); }

    void closeButtonPressed() override { juce::MessageManager::callAsync ([this] { onClosed(); }); }
    bool keyPressed (const juce::KeyPress& k) override { return app.transportKey && app.transportKey (k); }

private:
    AppState& app;
    std::function<void()> onClosed;
    juce::TooltipWindow tips { this, 600 };
};

MainComponent::MainComponent() : transport (app), timeline (app), mixer (app), roll (app), routing (app), plugins (app), keyboard (app), pitchEditor (app)
{
    {
        auto* settings = app.props.getUserSettings();
        const auto saved = settings->getValue ("themeMode");   // "darkTheme" is what 0.9.2 and earlier saved
        theme::mode = saved == "system" ? theme::Mode::system
                    : saved == "dark" || (saved.isEmpty() && settings->getBoolValue ("darkTheme", false)) ? theme::Mode::dark
                    : theme::Mode::light;
        const auto skin = settings->getValue ("themeSkin");
        theme::skin = skin == "vatra" ? theme::Skin::vatra : skin == "lumen" ? theme::Skin::lumen : skin == "linen" ? theme::Skin::linen : skin == "ember" ? theme::Skin::ember : skin == "porcelain" ? theme::Skin::porcelain : skin == "classic" ? theme::Skin::classic : theme::Skin::soft;
        theme::setDark (theme::mode == theme::Mode::system ? theme::systemPrefersDark() : theme::mode == theme::Mode::dark);
        if (theme::mode == theme::Mode::system)
            startTimer (3000);
    }
    laf.applyColours();
    juce::LookAndFeel::setDefaultLookAndFeel (&laf);
    juce::Typeface::clearTypefaceCache();   // the members above have cached the system font already
    setLookAndFeel (&laf);

    addAndMakeVisible (menuBar);
    addAndMakeVisible (transport);
    transport.sendLookAndFeelChange();   // it was made before the theme was set, and the tempo field keeps the ink it had then
    addAndMakeVisible (timeline);
    addAndMakeVisible (mixer);
    addChildComponent (roll);
    addChildComponent (routing);
    addChildComponent (keyboard);
    addChildComponent (pitchEditor);
    addAndMakeVisible (divider);
    for (auto* b : { &bottomIcon, &detachIcon })
        addAndMakeVisible (*b);   // after the menu bar: they sit on its right end
    bottomIcon.setTooltip (TRANS ("Bottom panel"));
    bottomIcon.onClick = [this] { setDock (dock == Dock::hidden ? firstDocked() : Dock::hidden); };
    detachIcon.setTooltip (TRANS ("Open the shown panel in a window of its own; close the window to dock it back"));
    detachIcon.onClick = [this] { detach (dock); };
    constexpr PictureButton::Icon viewIcons[] { PictureButton::mixer, PictureButton::pianoRoll, PictureButton::routing, PictureButton::keyboard, PictureButton::pitch };   // as the Dock values
    for (int v = 0; v < viewCount; ++v)
    {
        tabs[v] = std::make_unique<PictureButton> (viewIcons[v], viewName ((Dock) v));
        tabs[v]->onClick = [this, v] { setDock ((Dock) v); };
        addAndMakeVisible (*tabs[v]);
    }
    addAndMakeVisible (statusLine);
    app.selectionChanged.addChangeListener (this);

    transport.addButton.onClick = [this] { showAddMenu (juce::PopupMenu::Options().withTargetComponent (&transport.addButton)); };
    timeline.onEmptyMenu = [this] (juce::Point<int> screen, double time)
    {
        showAddMenu (juce::PopupMenu::Options().withTargetScreenArea ({ screen.x, screen.y, 1, 1 }), time);
    };

    app.notify = [this] (const juce::String& m) { statusLine.show (m); };
    transport.onMessage = [this] (const juce::String& m) { statusLine.show (m); };
    app.renderRegion = [this] (const juce::Uuid& id) { renderMix (id); };
    app.openPluginEditor = [this] (const juce::Uuid& t, const juce::Uuid& s) { plugins.show (t, s); };
    app.releasePluginEditor = [this] (const juce::Uuid& s) { plugins.release (s); };
    app.engine->onFuse = [this] (const juce::String& track)
    {
        const auto title = TRANS ("Safety fuse");
        if (track.isNotEmpty())
        {
            const auto text = track + ": " + TRANS ("too loud, the track is muted. Lower it, then unmute.");
            transport.setMessage (title + " - " + text);
            juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::WarningIcon)
                                              .withTitle (title).withMessage (text).withButton ("OK").withAssociatedComponent (this), nullptr);
            return;
        }
        juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::WarningIcon)
                                          .withTitle (title).withMessage (TRANS ("The output got too loud and is silent. Stop what causes it, then turn the sound back on."))
                                          .withButton (TRANS ("Turn sound on")).withAssociatedComponent (this),
                                      [this] (int) { app.engine->resetOutputFuse(); });
    };
    app.closePluginWindows = [this] (const juce::Uuid& t) { plugins.closeFor (t); };
    app.transportKey = [this] (const juce::KeyPress& k)
    {
        const auto command = app.shortcuts.find (k);
        if (! command || (*command != miPlay && *command != miPlayPause && *command != miStop && *command != miRecord
                         && *command != miUndo && *command != miRedo))
            return false;
        menuItemSelected (*command, 0);
        return true;
    };
    app.midiControl.runCommand = [this] (int command) { menuItemSelected (command, 0); };
    app.project.trackWillBeRemoved = [this] (const juce::Uuid& t) { plugins.closeFor (t); };
    app.showPluginManager = [this] { OptionsWindow::show (app, OptionsWindow::Page::plugins); };
    app.showAudioSettings = [this] { OptionsWindow::show (app, OptionsWindow::Page::audio); };
    app.setThemeMode = [this] (int mode)
    {
        if (mode >= 3)
            setClassic (mode == 4);
        else
            setThemeMode ((theme::Mode) juce::jlimit (0, 2, mode));
    };
    app.setRemoteControl = [this] (bool on) -> juce::String
    {
        if (on && api == nullptr)
            startApi (47615);
        else if (! on)
        {
            api.reset();
            transport.setMessage (TRANS ("Remote control off"));
        }
        return on && api == nullptr ? TRANS ("Could not start the remote control") : juce::String();
    };
    app.remoteControlPort = [this] { return api != nullptr ? api->serverPort() : 0; };
    app.showNotation = [this] (int mode) { roll.setNotationShown (mode); };
    app.openPitchEditor = [this] (const juce::Uuid& id)
    {
        pitchEditor.setClip (id);
        dockHeight = juce::jmax (dockHeight, 400);   // the toolbar needs room
        setDock (Dock::pitch);
    };
    app.openPianoRoll = [this] (const juce::Uuid& id)
    {
        roll.setClip (id);
        setDock (Dock::roll);
    };

    setWantsKeyboardFocus (true);
    addMouseListener (this, true);
    setSize (1440, 880);
    restorePanels();
    if (app.deviceError.isNotEmpty())
        transport.setMessage (TRANS ("Audio device: ") + app.deviceError);
}

MainComponent::~MainComponent()
{
    app.selectionChanged.removeChangeListener (this);
    app.midiControl.runCommand = nullptr;
    app.midiControl.onLearned = nullptr;
    plugins.closeAll();
    setLookAndFeel (nullptr);
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

void MainComponent::setThemeMode (theme::Mode mode)
{
    theme::mode = mode;
    app.props.getUserSettings()->setValue ("themeMode", mode == theme::Mode::system ? "system" : mode == theme::Mode::dark ? "dark" : "light");
    app.props.saveIfNeeded();
    if (mode == theme::Mode::system)
        startTimer (3000);
    else
        stopTimer();
    const bool leavingVatra = theme::hardware() || theme::classic();   // a choice of light or dark brings the soft look back
    if (leavingVatra)
    {
        theme::skin = theme::Skin::soft;
        app.props.getUserSettings()->setValue ("themeSkin", "soft");
        app.props.saveIfNeeded();
    }
    applyDark (mode == theme::Mode::system ? theme::systemPrefersDark() : mode == theme::Mode::dark, leavingVatra);
}

void MainComponent::setSkin (theme::Skin s)
{
    theme::skin = s;
    app.props.getUserSettings()->setValue ("themeSkin", s == theme::Skin::vatra ? "vatra" : s == theme::Skin::lumen ? "lumen" : s == theme::Skin::linen ? "linen" : s == theme::Skin::ember ? "ember" : s == theme::Skin::porcelain ? "porcelain" : s == theme::Skin::classic ? "classic" : "soft");
    app.props.saveIfNeeded();
    applyDark (theme::dark, true);
}

void MainComponent::setClassic (bool dark)
{
    theme::mode = dark ? theme::Mode::dark : theme::Mode::light;
    theme::skin = theme::Skin::classic;
    auto* settings = app.props.getUserSettings();
    settings->setValue ("themeMode", dark ? "dark" : "light");
    settings->setValue ("themeSkin", "classic");
    app.props.saveIfNeeded();
    stopTimer();
    applyDark (dark, true);
}

void MainComponent::applyDark (bool on, bool force)
{
    on = theme::ember() || (on && ! theme::hardware());
    if (on == theme::dark && ! force)
        return;
    theme::setDark (on);
    laf.applyColours();
    sendLookAndFeelChange();
    plugins.themeChanged();
    repaint();
    // the other windows (options, marker list...) are not inside this component: their boxes and buttons keep the old colours until told
    auto& desktop = juce::Desktop::getInstance();
    for (int i = desktop.getNumComponents(); --i >= 0;)
        if (auto* window = desktop.getComponent (i))
        {
            window->sendLookAndFeelChange();
            window->repaint();
        }
}

void MainComponent::timerCallback()
{
    applyDark (theme::systemPrefersDark());
}

void MainComponent::showOptions (int page)
{
    OptionsWindow::show (app, (OptionsWindow::Page) juce::jlimit (0, 3, page));
}

void MainComponent::startApi (int port)
{
    Api::Hooks hooks;
    hooks.menuCommand = [this] (int command) { menuItemSelected (command, 0); };
    static const juce::StringArray viewIds { "mixer", "roll", "routing", "keyboard", "pitch", "hidden" };   // as the Dock values
    hooks.setDock = [this] (const juce::String& d)
    {
        setDock ((Dock) viewIds.indexOf (d));
    };
    hooks.dock = [this]
    {
        return viewIds[(int) dock];
    };
    hooks.screenshot = [this] { return createComponentSnapshot (getLocalBounds(), true, 1.0f); };
    api = std::make_unique<Api> (app, std::move (hooks));
    juce::String error;
    if (api->startServer (port, error))
        transport.setMessage (TRANS ("Remote control on 127.0.0.1:") + juce::String (api->serverPort()));
    else
    {
        transport.setMessage (TRANS ("Remote control failed: ") + error);
        api.reset();
    }
}

bool MainComponent::prepareToQuit()
{
    app.engine->stop();
    plugins.closeAll();
    app.saveNow();
    if (app.project.isUntitled() && ! app.project.tracks.empty())
    {
        leaveSession ([] { juce::JUCEApplication::quit(); });
        return false;
    }
    app.discardUntitled();
    return true;
}

void MainComponent::openSession (const juce::File& f)
{
    if (f.isAChildOf (app.project.folder))   // its own file or backup
        app.openSession (f);
    else
        leaveSession ([this, f] { app.openSession (f); });
}

void MainComponent::leaveSession (std::function<void()> then)
{
    if (! app.project.isUntitled() || app.project.tracks.empty())
    {
        app.discardUntitled();
        then();
        return;
    }
    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle (TRANS ("Save the session?"))
                                      .withMessage (TRANS ("This session was never saved. If you don't save it, it is deleted."))
                                      .withButton (TRANS ("Save")).withButton (TRANS ("Don't save")).withButton (TRANS ("Cancel"))
                                      .withAssociatedComponent (this),
                                  [this, then, safe = juce::Component::SafePointer<MainComponent> (this)] (int r)
    {
        if (safe == nullptr)
            return;
        if (r == 1)
            saveAsDialog (then);
        else if (r == 2)
        {
            app.discardUntitled();
            then();
        }
    });
}

void MainComponent::saveAsDialog (std::function<void()> then)
{
    const auto name = app.project.isUntitled() ? juce::String (TRANS ("Untitled")) : app.project.name;
    Project::sessionsRoot().createDirectory();
    chooser = std::make_shared<juce::FileChooser> (TRANS ("Save the session as"), Project::sessionsRoot().getNonexistentChildFile (name, {}), "*");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles, [this, then] (const juce::FileChooser& c)
    {
        if (c.getResult() == juce::File())
            return;
        const auto error = app.saveAs (c.getResult());
        transport.setMessage (error.isEmpty() ? TRANS ("Saved ") + app.project.name : error);
        if (error.isEmpty() && then)
            then();
    });
}

void MainComponent::paint (juce::Graphics& g)
{
    body (g, getLocalBounds());
}

juce::Component& MainComponent::panelOf (Dock d)
{
    juce::Component* views[] { &mixer, &roll, &routing, &keyboard, &pitchEditor };   // as the Dock values
    return *views[(int) d];
}

juce::String MainComponent::viewName (Dock d) const
{
    const juce::String names[] { TRANS ("Mixer"), TRANS ("Piano roll"), TRANS ("Routing"), TRANS ("Keyboard"), TRANS ("Pitch editor") };
    return names[(int) d];
}

MainComponent::Dock MainComponent::firstDocked() const
{
    for (int v = 0; v < viewCount; ++v)
        if (floating[v] == nullptr)
            return (Dock) v;
    return Dock::hidden;
}

void MainComponent::detach (Dock d)
{
    if (d == Dock::hidden)
        return;
    if (floating[(int) d] != nullptr)
    {
        floating[(int) d]->toFront (true);
        return;
    }
    floating[(int) d] = std::make_unique<PanelWindow> (app, viewName (d), panelOf (d), [this, d] { dockBack (d); });
    floating[(int) d]->onHeaderDrag = [this, d] (juce::Point<int> screen, bool released)
    {
        const int panel = panelUnder (screen, released);
        if (released && panel >= 0)   // later: the window goes, and it is still handling the mouse
            juce::MessageManager::callAsync ([safe = SafePointer<MainComponent> (this), d]
            {
                if (safe != nullptr && safe->floating[(int) d] != nullptr)
                    safe->putIn (d);
            });
    };
    if (dock == d)
        dock = Dock::hidden;
    applyPanels();
}

void MainComponent::dockBack (Dock d)
{
    floating[(int) d]->clearContentComponent();
    addChildComponent (panelOf (d));
    floating[(int) d].reset();
    setDock (d);
}

void MainComponent::setDock (Dock d)
{
    if (d != Dock::hidden && floating[(int) d] != nullptr)   // that panel has a window: bring it forward
    {
        floating[(int) d]->toFront (true);
        return;
    }
    dock = d;
    applyPanels();
}

bool MainComponent::tabShown (Dock d) const
{
    if (d != Dock::roll && d != Dock::pitch)
        return true;
    if (dock == d || floating[(int) d] != nullptr)
        return true;
    for (auto& id : app.selectedClips)
        if (auto* c = app.project.findClip (id))
            if (c->type == (d == Dock::roll ? Clip::Type::midi : Clip::Type::audio))
                return true;
    return false;
}

void MainComponent::updateTabs()
{
    resized();
}

void MainComponent::applyPanels()
{
    for (int v = 0; v < viewCount; ++v)
        panelOf ((Dock) v).setVisible (floating[v] != nullptr || dock == (Dock) v);
    bottomIcon.setToggleState (dock != Dock::hidden, juce::dontSendNotification);
    detachIcon.setEnabled (dock != Dock::hidden);
    for (int v = 0; v < viewCount; ++v)
        tabs[v]->setToggleState (dock == (Dock) v, juce::dontSendNotification);
    app.props.getUserSettings()->setValue ("panels", juce::String (dock == Dock::hidden ? 4 : dock == Dock::pitch ? 5 : (int) dock) + " " + juce::String (dockHeight));
    resized();
}

void MainComponent::restorePanels()
{
    const auto saved = juce::StringArray::fromTokens (app.props.getUserSettings()->getValue ("panels"), " ", "");
    if (saved.size() == 2)
    {
        const int d = juce::jlimit (0, 5, saved[0].getIntValue());   // 4 was always "hidden"; the pitch editor is 5
        dock = d == 4 ? Dock::hidden : d == 5 ? Dock::pitch : (Dock) d;
        dockHeight = juce::jlimit (160, 2000, saved[1].getIntValue());
    }
    applyPanels();
}

void MainComponent::putIn (Dock d)
{
    if (floating[(int) d] != nullptr)
        return dockBack (d);
    setDock (d);
}

int MainComponent::panelUnder (juce::Point<int> screen, bool released)
{
    const bool over = bottomDrop.contains (getLocalPoint (nullptr, screen));
    const auto show = released || ! over ? juce::Rectangle<int>() : bottomDrop;
    if (show != dropArea)
    {
        dropArea = show;
        repaint();
    }
    return over ? 2 : -1;
}

void MainComponent::paintOverChildren (juce::Graphics& g)
{
    if (dropArea.isEmpty())
        return;
    g.setColour (orange.withAlpha (0.25f));
    g.fillRect (dropArea);
    g.setColour (orange);
    g.drawRect (dropArea, 2);
}

void MainComponent::setDockHeight (int h)
{
    dockHeight = juce::jlimit (160, juce::jmax (160, getHeight() - 360), h);
    if (dock == Dock::hidden)
        dock = firstDocked();
    applyPanels();
}

void MainComponent::resized()
{
    auto r = getLocalBounds();
    menuBar.setBounds (r.removeFromTop (20));
    auto icons = menuBar.getBounds().withTrimmedRight (8);
    for (auto* b : { &detachIcon, &bottomIcon })
    {
        b->setBounds (icons.removeFromRight (26));
        if (b == &detachIcon)
            icons.removeFromRight (10);
    }
    transport.setBounds (r.removeFromTop (28));

    auto bar = r.removeFromBottom (30).reduced (8, 3);
    for (auto d : { Dock::roll, Dock::mixer, Dock::routing, Dock::keyboard, Dock::pitch })
    {
        tabs[(int) d]->setVisible (tabShown (d));
        if (! tabShown (d))
            continue;
        tabs[(int) d]->setBounds (bar.removeFromLeft (32));
        bar.removeFromLeft (4);
    }
    bar.removeFromLeft (8);
    statusLine.setBounds (bar);

    // where a window dragged by its header lands: the bottom panel, or a strip along the edge where a closed one would open
    const int dockRoom = dock == Dock::keyboard && floating[(int) Dock::keyboard] == nullptr ? KeyboardPanel::heightFor (getWidth()) : dockHeight;   // the keyboard sets its own height
    bottomDrop = r.withTrimmedTop (r.getHeight() - (dock != Dock::hidden ? dockRoom : 60)).withBottom (getHeight());
    if (dock != Dock::hidden)
    {
        auto dockArea = r.removeFromBottom (dockRoom);
        if (floating[(int) dock] == nullptr)
            panelOf (dock).setBounds (dockArea);
        divider.setBounds (r.removeFromBottom (8));
    }
    divider.setVisible (dock != Dock::hidden);
    timeline.setBounds (r);
}

void MainComponent::mouseDown (const juce::MouseEvent& e)
{
    if (dynamic_cast<juce::TextEditor*> (e.originalComponent) == nullptr && e.originalComponent->findParentComponentOfClass<juce::TextEditor>() == nullptr)   // NOSONAR: a mouse event always has its component
        if (! hasKeyboardFocus (true) || dynamic_cast<juce::Label*> (e.originalComponent) == nullptr)
            if (dynamic_cast<PianoRoll*> (e.originalComponent) == nullptr && e.originalComponent->findParentComponentOfClass<PianoRoll>() == nullptr
                && e.originalComponent->findParentComponentOfClass<PitchEditor>() == nullptr)   // the pitch editor keeps its keys (Delete cuts notes, not clips)
                grabKeyboardFocus();
}

bool MainComponent::keyPressed (const juce::KeyPress& k)
{
    // The same path as the menus: the key map says which command a key runs (see Shortcuts.cpp for the defaults)
    if (auto command = app.shortcuts.find (k))
    {
        if (*command == miTroubleSpot && app.engine->isPlaying() && ! app.engine->isRecording())
        {
            if (! spotWatch.isTimerRunning())   // the key repeats while it is held
            {
                humKey = k.getKeyCode();
                humFrom = app.engine->getPositionSeconds();
                spotWatch.tick = [this] { troubleSpotReleased(); };
                spotWatch.startTimer (30);
            }
            return true;
        }
        menuItemSelected (*command, 0);
        return true;
    }
    if (k == juce::KeyPress::escapeKey && app.hasRazor())
    {
        app.clearRazor();
        return true;
    }
    return false;
}

void MainComponent::showTroubleSpot()
{
    if (app.hasTimeSelection())
        TroubleSpotWindow::show (app, app.selStart, app.selEnd);
    else if (app.notify)
        app.notify (TRANS ("Hold the key while the project plays, or select a piece of time first"));
}

void MainComponent::troubleSpotReleased()
{
    if (juce::KeyPress::isKeyCurrentlyDown (humKey))
        return;
    spotWatch.stopTimer();
    auto& engine = *app.engine;
    const double to = engine.getPositionSeconds();
    // one reacts a little late, and a short tap means "that just now": half a second earlier, at least a second and a half
    const double from = juce::jmax (0.0, juce::jmin (humFrom - 0.5, to - 1.5));
    engine.stop();
    engine.setPosition (engine.playStart);
    TroubleSpotWindow::show (app, from, to);
}

void MainComponent::togglePlayStop()
{
    auto& engine = *app.engine;
    if (engine.isPlaying())
    {
        engine.stop();
        engine.setPosition (engine.playStart);   // the cursor goes back to where playback began
    }
    else
    {
        engine.togglePlay();
    }
}

void MainComponent::addTrack()
{
    auto& t = app.project.addTrack();
    app.selectTrack (t.id);
}

void MainComponent::addDrumKit()
{
    app.selectTrack (app.project.addDrumKit().id);
}

juce::PopupMenu MainComponent::templateMenu()
{
    templateFiles = AppState::templatesFolder().findChildFiles (juce::File::findFiles, false, "*.aptrack");
    juce::PopupMenu templates;
    const auto factory = AppState::factoryTemplates();
    for (int i = 0; i < factory.size(); ++i)
        templates.addItem (7900 + i, factory[i]);
    templates.addSeparator();
    for (int i = 0; i < templateFiles.size(); ++i)
        templates.addItem (7000 + i, templateFiles[i].getFileNameWithoutExtension());
    if (templateFiles.isEmpty())
        templates.addItem (7999, TRANS ("No templates yet: right click a track to save one"), false);
    return templates;
}

void MainComponent::showAddMenu (const juce::PopupMenu::Options& options, double pasteAt)
{
    juce::PopupMenu m;
    m.addItem (1, TRANS ("New track"));
    m.addItem (2, TRANS ("New drum kit (folder with a track for each drum)"));
    m.addSubMenu (TRANS ("New track from a template"), templateMenu());
    m.addItem (5, app.hasTimeSelection() ? TRANS ("Click track over the selected range") : TRANS ("Click track"));
    m.addItem (3, TRANS ("Import audio or MIDI files..."));
    if (pasteAt >= 0.0)
    {
        m.addSeparator();
        m.addItem (4, TRANS ("Paste here"));
    }
    m.showMenuAsync (options, [this, pasteAt] (int r)
    {
        if (r == 1)
            addTrack();
        else if (r == 2)
            addDrumKit();
        else if (r == 3)
            importFiles();
        else if (r == 4)
            app.paste (pasteAt);
        else if (r == 5)
            app.addClickTrack (app.hasTimeSelection() ? app.selStart : 0.0, app.hasTimeSelection() ? app.selEnd : 0.0);
        else if (r >= 7000)
            menuItemSelected (r, 0);
    });
}

namespace
{
void addMenuItem (juce::PopupMenu& m, int id, const juce::String& text, const juce::String& shortcut = {}, bool enabled = true, bool ticked = false)
{
    juce::PopupMenu::Item item (text);
    item.itemID = id;
    item.isEnabled = enabled;
    item.isTicked = ticked;
    item.shortcutKeyDescription = shortcut;
    m.addItem (item);
}
}

juce::PopupMenu MainComponent::getMenuForIndex (int index, const juce::String&)
{
    juce::PopupMenu m;
    auto& p = app.project;
    auto sc = [this] (int command)   // the first key of a command, for the menu
    {
        auto& keys = app.shortcuts.keysFor (command);
        return keys.empty() ? juce::String() : Shortcuts::describe (keys.front());
    };
    const bool hasSelection = ! app.selectedClips.empty(), inSubproject = p.parentSession() != juce::File();
    switch (index)
    {
        case 0:
            addMenuItem (m, miNewSession, TRANS ("New session"), sc (miNewSession));
            addMenuItem (m, miOpenSession, TRANS ("Open session..."), sc (miOpenSession));
            {
                recentFiles = app.recentSessions();
                juce::PopupMenu recent;
                for (int i = 0; i < recentFiles.size(); ++i)
                {
                    const juce::File f (recentFiles[i]);
                    recent.addItem (8000 + i, f.getParentDirectory().getFileName() + "  (" + f.getParentDirectory().getParentDirectory().getFileName() + ")");
                }
                if (recentFiles.isEmpty())
                    recent.addItem (8000, TRANS ("(none)"), false);
                m.addSubMenu (TRANS ("Open recent"), recent);
            }
            if (inSubproject)
                addMenuItem (m, miBackToSong, TRANS ("Back to the song"), sc (miBackToSong));
            addMenuItem (m, miSave, TRANS ("Save"), sc (miSave));
            addMenuItem (m, miSaveAs, TRANS ("Save as..."), sc (miSaveAs), ! inSubproject);
            addMenuItem (m, miRenameSession, TRANS ("Rename session..."), sc (miRenameSession), ! inSubproject);
            addMenuItem (m, miSavePackage, TRANS ("Save as one file (.redwingz)..."), sc (miSavePackage), ! inSubproject);
            addMenuItem (m, miRestoreBackup, TRANS ("Restore from a backup..."), sc (miRestoreBackup));
            m.addSeparator();
            addMenuItem (m, miImport, TRANS ("Import audio or MIDI files..."), sc (miImport));
            addMenuItem (m, miRender, TRANS ("Render mix to WAV, FLAC or MP3..."), sc (miRender));
            addMenuItem (m, miMixDoctor, TRANS ("Mix doctor (analyse the mix)..."), sc (miMixDoctor));
            addMenuItem (m, miTroubleSpot, TRANS ("Trouble Spot (the time selection)"), sc (miTroubleSpot));
            addMenuItem (m, miCompareReference, TRANS ("Compare the mix with a reference song..."), sc (miCompareReference));
            m.addSeparator();
            addMenuItem (m, miOptions, TRANS ("Options..."), sc (miOptions));
            m.addSeparator();
            addMenuItem (m, miQuit, TRANS ("Exit"), "Alt+F4");
            break;
        case 1:
            addMenuItem (m, miUndo, TRANS ("Undo"), sc (miUndo));
            addMenuItem (m, miRedo, TRANS ("Redo"), sc (miRedo));
            m.addSeparator();
            addMenuItem (m, miCut, TRANS ("Cut clips"), sc (miCut), hasSelection);
            addMenuItem (m, miCopy, TRANS ("Copy clips"), sc (miCopy), hasSelection);
            addMenuItem (m, miPaste, TRANS ("Paste at the playhead"), sc (miPaste));
            addMenuItem (m, miDuplicate, TRANS ("Duplicate clips"), sc (miDuplicate), hasSelection);
            addMenuItem (m, miDelete, TRANS ("Delete clips"), sc (miDelete), hasSelection);
            addMenuItem (m, miSplit, TRANS ("Split at the playhead"), sc (miSplit));
            addMenuItem (m, miGlue, TRANS ("Glue clips"), sc (miGlue), hasSelection);
            addMenuItem (m, miHeal, TRANS ("Heal splits"), sc (miHeal), hasSelection);
            addMenuItem (m, miSelectAll, TRANS ("Select all clips"), sc (miSelectAll));
            m.addSeparator();
            addMenuItem (m, miNormalize, TRANS ("Normalize clips"), sc (miNormalize), hasSelection);
            addMenuItem (m, miReverseTake, TRANS ("Reverse clips as a new take"), sc (miReverseTake), hasSelection);
            addMenuItem (m, miNextTake, TRANS ("Next take"), sc (miNextTake), hasSelection);
            addMenuItem (m, miPrevTake, TRANS ("Previous take"), sc (miPrevTake), hasSelection);
            addMenuItem (m, miItemProperties, TRANS ("Item properties (rate, pitch)..."), sc (miItemProperties), hasSelection);
            addMenuItem (m, miRippleCycle, p.rippleMode == 0 ? TRANS ("Ripple editing: off") : p.rippleMode == 1 ? TRANS ("Ripple editing: this track") : TRANS ("Ripple editing: all tracks"), sc (miRippleCycle));
            addMenuItem (m, miAddStretchMarker, TRANS ("Add a stretch marker at the playhead"), sc (miAddStretchMarker), hasSelection);
            addMenuItem (m, miAutoStretch, TRANS ("Auto stretch markers"), sc (miAutoStretch), hasSelection);
            addMenuItem (m, miSmartTempo, TRANS ("Smart Tempo: find the tempo of the clip..."), sc (miSmartTempo), hasSelection);
            addMenuItem (m, miTempoMarker, TRANS ("Tempo / time signature change at the playhead..."), sc (miTempoMarker));
            m.addSeparator();
            addMenuItem (m, miNewTrack, TRANS ("New track"), sc (miNewTrack));
            addMenuItem (m, miNewDrumKit, TRANS ("New drum kit (folder)"), sc (miNewDrumKit));
            m.addSubMenu (TRANS ("New track from a template"), templateMenu());
            addMenuItem (m, miDuplicateTrack, app.trackSelection().size() > 1 ? TRANS ("Duplicate the selected tracks") : TRANS ("Duplicate the selected track"), sc (miDuplicateTrack), ! app.trackSelection().empty());
            addMenuItem (m, miRemoveTrack, app.trackSelection().size() > 1 ? TRANS ("Remove the selected tracks") : TRANS ("Remove the selected track"), sc (miRemoveTrack), ! app.trackSelection().empty());
            break;
        case 2:
            addMenuItem (m, miMixer, TRANS ("Mixer"), sc (miMixer), true, dock == Dock::mixer);
            addMenuItem (m, miRoll, TRANS ("Piano roll"), sc (miRoll), true, dock == Dock::roll);
            addMenuItem (m, miRouting, TRANS ("Routing"), sc (miRouting), true, dock == Dock::routing);
            addMenuItem (m, miKeyboard, TRANS ("Keyboard"), sc (miKeyboard), true, dock == Dock::keyboard);
            addMenuItem (m, miPitchEditor, TRANS ("Pitch editor"), sc (miPitchEditor), true, dock == Dock::pitch);
            addMenuItem (m, miHideDock, TRANS ("Hide the bottom panel"), sc (miHideDock), true, dock == Dock::hidden);
            addMenuItem (m, miDetachPanel, TRANS ("Bottom panel into its own window"), sc (miDetachPanel), dock != Dock::hidden);
            addMenuItem (m, miMasterTrack, TRANS ("Master track in the track list"), sc (miMasterTrack), true, p.showMasterTrack);
            addMenuItem (m, miSpectrogram, TRANS ("Spectrogram in audio clips"), sc (miSpectrogram), true, p.clipSpectrum);
            m.addSeparator();
            addMenuItem (m, miZoomIn, TRANS ("Zoom in"), sc (miZoomIn));
            addMenuItem (m, miZoomOut, TRANS ("Zoom out"), sc (miZoomOut));
            addMenuItem (m, miZoomFit, TRANS ("Zoom to fit the project"), sc (miZoomFit));
            addMenuItem (m, miFollow, TRANS ("Follow the playhead"), sc (miFollow), true, timeline.isFollowing());
            m.addSeparator();
            addMenuItem (m, miSnap, TRANS ("Snap to grid"), sc (miSnap), true, p.snap);
            addMenuItem (m, miMetronome, TRANS ("Metronome"), sc (miMetronome), true, p.metronome);
            m.addSeparator();
            {
                juce::PopupMenu themes;
                themes.addItem (miThemeLight, TRANS ("Light"), true, ! theme::hardware() && ! theme::classic() && theme::mode == theme::Mode::light);
                themes.addItem (miThemeDark, TRANS ("Dark"), true, ! theme::hardware() && ! theme::classic() && theme::mode == theme::Mode::dark);
                themes.addItem (miThemeSystem, TRANS ("Follow the system theme"), true, ! theme::hardware() && ! theme::classic() && theme::mode == theme::Mode::system);
                themes.addItem (miThemeClassicLight, TRANS ("Classic light"), true, theme::classic() && theme::mode == theme::Mode::light);
                themes.addItem (miThemeClassicDark, TRANS ("Classic dark"), true, theme::classic() && theme::mode == theme::Mode::dark);
                themes.addItem (miThemeVatra, "Vatra", true, theme::vatra());
                themes.addItem (miThemeLumen, "Lumen", true, theme::lumen());
                themes.addItem (miThemeLinen, "Linen", true, theme::linen());
                themes.addItem (miThemeEmber, "Ember", true, theme::ember());
                themes.addItem (miThemePorcelain, "Porcelain", true, theme::porcelain());
                m.addSubMenu (TRANS ("Theme"), themes);
            }
            addMenuItem (m, miLoop, TRANS ("Repeat (loop)"), sc (miLoop), true, p.loopOn);
            addMenuItem (m, miPunch, TRANS ("Punch in/out"), sc (miPunch), true, p.punchOn);
            break;
        case 3:
            addMenuItem (m, miPlay, TRANS ("Play / stop"), sc (miPlay));
            addMenuItem (m, miPlayPause, TRANS ("Play / pause"), sc (miPlayPause));
            addMenuItem (m, miStop, TRANS ("Stop"), sc (miStop));
            addMenuItem (m, miRecord, TRANS ("Record"), sc (miRecord), true, app.engine->isRecording());
            m.addSeparator();
            addMenuItem (m, miToStart, TRANS ("Go to start"), sc (miToStart));
            addMenuItem (m, miToEnd, TRANS ("Go to end"), sc (miToEnd));
            m.addSeparator();
            addMenuItem (m, miInsertMarker, TRANS ("Insert a marker"), sc (miInsertMarker));
            addMenuItem (m, miInsertRegion, TRANS ("Insert a region from the time selection"), sc (miInsertRegion), app.hasTimeSelection());
            addMenuItem (m, miMarkerList, TRANS ("Markers and regions list..."), sc (miMarkerList));
            addMenuItem (m, miPrevMarker, TRANS ("Go to the previous marker"), sc (miPrevMarker));
            addMenuItem (m, miNextMarker, TRANS ("Go to the next marker"), sc (miNextMarker));
            break;
        case 4:
            addMenuItem (m, miShortcuts, TRANS ("Keyboard shortcuts"), sc (miShortcuts));
            addMenuItem (m, miAbout, TRANS ("About Redwing"), sc (miAbout));
            break;
        default: break;
    }
    return m;
}

void MainComponent::menuItemSelected (int id, int)
{
    auto& p = app.project;
    auto& engine = *app.engine;
    if (id >= 7000 && id < 7000 + templateFiles.size())
    {
        app.addTrackFromTemplate (templateFiles[id - 7000]);
        return;
    }
    if (id >= 7900 && id < 7900 + AppState::factoryTemplates().size())
    {
        app.addFactoryTemplate (AppState::factoryTemplates()[id - 7900]);
        return;
    }
    if (id >= 8000 && id < 8000 + recentFiles.size())
    {
        openSession (juce::File (recentFiles[id - 8000]));
        return;
    }
    switch (id)
    {
        case miNewSession: leaveSession ([this] { app.newSession(); }); break;
        case miOpenSession: openSessionDialog(); break;
        case miSave:
            if (app.project.isUntitled())
                saveAsDialog();
            else
            {
                app.saveNow();
                transport.setMessage (TRANS ("Saved"));
            }
            break;
        case miBackToSong: if (const auto error = app.closeSubproject(); error.isNotEmpty()) transport.setMessage (error); break;
        case miSaveAs: saveAsDialog(); break;
        case miRenameSession: renameSessionDialog(); break;
        case miSavePackage: savePackageDialog(); break;
        case miRestoreBackup: restoreBackupDialog(); break;
        case miImport: importFiles(); break;
        case miRender: renderMix(); break;
        case miOptions: OptionsWindow::show (app, OptionsWindow::Page::audio); break;
        case miQuit: juce::JUCEApplication::getInstance()->systemRequestedQuit(); break;
        case miUndo: if (! p.undo()) transport.setMessage (TRANS ("Nothing to undo")); break;
        case miRedo: if (! p.redo()) transport.setMessage (TRANS ("Nothing to redo")); break;
        case miCut: app.hasRazor() ? app.razorCut() : app.cutSelected(); break;
        case miCopy: app.hasRazor() ? app.razorCopy() : app.copySelected(); break;
        case miPaste: app.paste (engine.getPositionSeconds()); break;
        case miDuplicate: app.duplicateSelected(); break;
        case miDelete: app.hasRazor() ? app.razorDelete() : app.deleteSelected(); break;
        case miSplit:
            if (app.hasRazor())
                app.razorSplit();
            else if (app.hasTimeSelection())   // at both edges of the time selection
            {
                app.splitAt (app.selEnd);
                app.splitAt (app.selStart);
            }
            else
                app.splitAt (engine.getPositionSeconds());
            break;
        case miGlue: app.glueSelected(); break;
        case miHeal: app.healSelected(); break;
        case miNormalize: app.normalizeSelected(); break;
        case miReverseTake: app.reverseSelectedAsTake(); break;
        case miNextTake: app.nextTakeSelected(); break;
        case miPrevTake: app.previousTakeSelected(); break;
        case miAddStretchMarker: timeline.addStretchMarkerAtMouse(); break;
        case miAutoStretch: app.autoStretchSelected(); break;
        case miSmartTempo: app.smartTempo(); break;
        case miTempoMarker: timeline.insertTempoAtPlayhead(); break;
        case miSelectAll:
            app.clearSelection();
            for (auto& t : p.tracks)
                for (auto& c : t->clips)
                    app.selectedClips.push_back (c.id);
            app.selectionChanged.sendChangeMessage();
            break;
        case miNewTrack: addTrack(); break;
        case miNewDrumKit: addDrumKit(); break;
        case miRemoveTrack: app.deleteTracks (app.trackSelection()); break;
        case miDuplicateTrack: app.duplicateTracks (app.trackSelection()); break;
        case miMixer: setDock (Dock::mixer); break;
        case miToggleMixer: setDock (dock == Dock::mixer ? Dock::hidden : Dock::mixer); break;
        case miKeyboard: setDock (Dock::keyboard); break;
        case miPitchEditor: setDock (Dock::pitch); break;
        case miDetachPanel: detach (dock); break;
        case miRoll: setDock (Dock::roll); break;
        case miRouting: setDock (Dock::routing); break;
        case miHideDock: setDock (dock == Dock::hidden ? firstDocked() : Dock::hidden); break;
        case miZoomIn: timeline.zoomBy (1.3); break;
        case miZoomOut: timeline.zoomBy (1.0 / 1.3); break;
        case miZoomFit: timeline.zoomToFit(); break;
        case miFollow: timeline.setFollowing (! timeline.isFollowing()); break;
        case miSnap: p.snap = ! p.snap; p.sendSettings(); break;
        case miItemProperties: timeline.showItemProperties(); break;
        case miRippleCycle:
            p.rippleMode = (p.rippleMode + 1) % 3;
            p.sendSettings();
            transport.setMessage (p.rippleMode == 0 ? TRANS ("Ripple editing off") : p.rippleMode == 1 ? TRANS ("Ripple editing: the track") : TRANS ("Ripple editing: all tracks"));
            break;
        case miInsertMarker: app.insertMarker (engine.getPositionSeconds()); break;
        case miInsertRegion: app.insertRegion(); break;
        case miMarkerList: MarkerList::show (app); break;
        case miMixDoctor: MixDoctor::show (app); break;
        case miCompareReference: MixDoctor::show (app, true); break;
        case miTroubleSpot: showTroubleSpot(); break;
        case miNextMarker: app.goToMarker (true); break;
        case miPrevMarker: app.goToMarker (false); break;
        case miDarkTheme: setThemeMode (theme::dark ? theme::Mode::light : theme::Mode::dark); break;
        case miThemeLight: setThemeMode (theme::Mode::light); break;
        case miThemeDark: setThemeMode (theme::Mode::dark); break;
        case miThemeSystem: setThemeMode (theme::Mode::system); break;
        case miThemeVatra: setSkin (theme::Skin::vatra); break;
        case miThemeLumen: setSkin (theme::Skin::lumen); break;
        case miThemeLinen: setSkin (theme::Skin::linen); break;
        case miThemeEmber: setSkin (theme::Skin::ember); break;
        case miThemePorcelain: setSkin (theme::Skin::porcelain); break;
        case miThemeClassicLight: setClassic (false); break;
        case miThemeClassicDark: setClassic (true); break;
        case miMasterTrack: p.showMasterTrack = ! p.showMasterTrack; p.sendSettings(); break;
        case miSpectrogram: p.clipSpectrum = ! p.clipSpectrum; p.sendSettings(); break;
        case miMetronome: p.metronome = ! p.metronome; p.sendSettings(); break;
        case miLoop: p.loopOn = ! p.loopOn; p.sendSettings(); break;
        case miPunch:
            p.punchOn = ! p.punchOn;
            if (p.punchOn)
            {
                p.punchStart = app.hasTimeSelection() ? app.selStart : 0.0;
                p.punchEnd = app.hasTimeSelection() ? app.selEnd : 0.0;
            }
            p.sendSettings();
            break;
        case miPlay: togglePlayStop(); break;
        case miPlayPause: engine.togglePlay(); break;
        case miStop: engine.stop(); break;
        case miRecord: toggleRecord(); break;
        case miToStart: engine.setPosition (0.0); break;
        case miToEnd: engine.setPosition (p.length()); break;
        case miShortcuts: OptionsWindow::show (app, OptionsWindow::Page::shortcuts); break;
        case miAbout:
        {
            auto* w = new juce::AlertWindow (TRANS ("About Redwing"),
                "Redwing " + juce::String (JUCE_APPLICATION_VERSION_STRING) + "\n" + TRANS ("A multitrack studio with VST3 hosting.") + "\n" + TRANS ("Built with JUCE."),
                juce::MessageBoxIconType::NoIcon);
            auto* mark = new juce::ImageComponent();
            mark->setImage (theme::dark ? juce::ImageFileFormat::loadFrom (BinaryData::markdark_png, BinaryData::markdark_pngSize)
                                        : juce::ImageFileFormat::loadFrom (BinaryData::marklight_png, BinaryData::marklight_pngSize));
            mark->setSize (144, 144);
            w->addCustomComponent (mark);
#if JUCE_WINDOWS
            auto* asio = new juce::ImageComponent();
            asio->setImage (juce::ImageFileFormat::loadFrom (BinaryData::asiocompatiblelogo_png, BinaryData::asiocompatiblelogo_pngSize));
            asio->setSize (96, 90);
            w->addCustomComponent (asio);
            w->addTextBlock ("ASIO is a registered trademark of Steinberg Media Technologies GmbH.");
#endif
            w->addButton (TRANS ("OK"), 0, juce::KeyPress (juce::KeyPress::returnKey));
            w->enterModalState (true, nullptr, true);
            break;
        }
        default: break;
    }
}

void MainComponent::openSessionDialog()
{
    chooser = std::make_shared<juce::FileChooser> (TRANS ("Open a session"), Project::sessionsRoot(), "session.redwing;*.redwing;*.redwingz");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c)
    {
        if (c.getResult().existsAsFile())
            openSession (c.getResult());
    });
}

void MainComponent::savePackageDialog()
{
    chooser = std::make_shared<juce::FileChooser> (TRANS ("Save the session as one file"), Project::sessionsRoot().getChildFile (app.project.name + ".redwingz"), "*.redwingz");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& c)
    {
        if (c.getResult() == juce::File())
            return;
        const auto error = app.savePackage (c.getResult().withFileExtension ("redwingz"));
        transport.setMessage (error.isEmpty() ? TRANS ("Saved ") + c.getResult().getFileName() : error);
    });
}

void MainComponent::renameSessionDialog()
{
    auto* w = new juce::AlertWindow (TRANS ("Rename the session"), {}, juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", app.project.name, TRANS ("Name"));
    w->addButton (TRANS ("OK"), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (TRANS ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, safe = juce::Component::SafePointer<MainComponent> (this), w] (int r)
    {
        if (safe == nullptr || r != 1)
            return;
        if (app.project.rename (w->getTextEditorContents ("name")))
            app.saveNow();
        else
            transport.setMessage (TRANS ("Couldn't rename the session"));
    }), true);
}

void MainComponent::restoreBackupDialog()
{
    chooser = std::make_shared<juce::FileChooser> (TRANS ("Restore a backup of this session"), app.project.folder.getChildFile ("Backups"), "*.redwing");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& c)
    {
        if (c.getResult().existsAsFile())
            app.openSession (c.getResult());
    });
}

void MainComponent::toggleRecord()
{
    if (app.engine->isRecording())
    {
        app.engine->stop();
        app.engine->setPosition (app.engine->playStart);
    }
    else
    {
        app.engine->playStart = app.engine->getPositionSeconds();
        if (! app.engine->startRecording())
            transport.setMessage (TRANS ("Arm a track first: press the R button on the track"));
    }
}

void MainComponent::importFiles()
{
    chooser = std::make_shared<juce::FileChooser> (TRANS ("Import audio or MIDI"), juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                   "*.wav;*.aif;*.aiff;*.flac;*.ogg;*.mp3;*.m4a;*.mid;*.midi;*.musicxml;*.xml;*.mxl;*.gp;*.gp3;*.gp4;*.gp5;*.gtp;*.gpx");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectMultipleItems | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& c)
    {
        const double at = app.engine->getPositionSeconds();
        for (auto& f : c.getResults())
        {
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
            auto& t = app.project.addTrack();
            t.name = f.getFileNameWithoutExtension();
            app.importAudio (f, t, at);
        }
    });
}

void MainComponent::renderMix (const juce::Uuid& region)
{
    if (app.project.length() <= 0.0 && app.project.markers.empty())
    {
        transport.setMessage (TRANS ("Nothing to render yet"));
        return;
    }

    // what can be rendered: the project, the time selection, the loop, each region
    juce::StringArray ranges { TRANS ("The whole project") };
    std::vector<std::pair<double, double>> bounds { { 0.0, 0.0 } };
    int preselect = 0;
    if (app.hasTimeSelection())
    {
        preselect = ranges.size();
        ranges.add (TRANS ("The time selection"));
        bounds.push_back ({ app.selStart, app.selEnd });
    }
    for (auto& m : app.project.markers)
        if (m.isRegion())
        {
            if (m.id == region)
                preselect = ranges.size();
            ranges.add (TRANS ("Region: ") + m.name);
            bounds.push_back ({ m.time, m.end });
        }

    auto* settings = app.props.getUserSettings();
    auto* w = new juce::AlertWindow (TRANS ("Render"), TRANS ("Choose what to render and how"), juce::MessageBoxIconType::NoIcon);
    w->addComboBox ("range", ranges, TRANS ("What to render"));
    w->addComboBox ("rate", { TRANS ("As the audio device"), "44100 Hz", "48000 Hz", "88200 Hz", "96000 Hz" }, TRANS ("Sample rate"));
    w->addComboBox ("bits", { TRANS ("16 bit (dithered)"), TRANS ("24 bit"), TRANS ("32 bit float") }, TRANS ("Bit depth (WAV; FLAC up to 24 bit)"));
    w->addComboBox ("files", { TRANS ("One file: the mix"), TRANS ("One file for each track (stems)") }, TRANS ("Files"));
    w->getComboBoxComponent ("range")->setSelectedItemIndex (preselect);
    w->getComboBoxComponent ("rate")->setSelectedItemIndex (settings->getIntValue ("renderRate", 0));
    w->getComboBoxComponent ("bits")->setSelectedItemIndex (settings->getIntValue ("renderBits", 1));
    w->getComboBoxComponent ("files")->setSelectedItemIndex (0);
    w->addButton (TRANS ("Render..."), 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton (TRANS ("Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([this, safe = juce::Component::SafePointer<MainComponent> (this), w, bounds] (int r)
    {
        if (safe == nullptr || r != 1)
            return;
        const int range = w->getComboBoxComponent ("range")->getSelectedItemIndex();
        const int rate = w->getComboBoxComponent ("rate")->getSelectedItemIndex();
        const int bits = w->getComboBoxComponent ("bits")->getSelectedItemIndex();
        const bool stems = w->getComboBoxComponent ("files")->getSelectedItemIndex() == 1;
        app.props.getUserSettings()->setValue ("renderRate", rate);
        app.props.getUserSettings()->setValue ("renderBits", bits);

        AppState::RenderSettings rs;
        rs.start = bounds[(size_t) juce::jlimit (0, (int) bounds.size() - 1, range)].first;
        rs.end = bounds[(size_t) juce::jlimit (0, (int) bounds.size() - 1, range)].second;
        rs.sampleRate = rate == 0 ? 0.0 : std::array<double, 5> { 0.0, 44100.0, 48000.0, 88200.0, 96000.0 }[(size_t) rate];
        rs.bits = bits == 0 ? 16 : bits == 1 ? 24 : 32;
        rs.stems = stems;

        const auto start = juce::File::getSpecialLocation (juce::File::userDesktopDirectory).getChildFile (juce::File::createLegalFileName (app.project.name) + ".wav");
        chooser = std::make_shared<juce::FileChooser> (stems ? TRANS ("Render the tracks (the file name starts each stem)") : TRANS ("Render the mix (.wav, .flac or .mp3)"), start, "*.wav;*.flac;*.mp3");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this, rs] (const juce::FileChooser& c)
        {
            auto file = c.getResult();
            if (file == juce::File())
                return;
            if (! file.hasFileExtension ("wav;flac;mp3"))
                file = file.withFileExtension ("wav");
            app.renderMix (file, rs, [this, file] (bool ok, float peak, const juce::String& error)
            {
                if (ok)
                    transport.setMessage (TRANS ("Rendered ") + file.getFileName() + TRANS ("   peak ") + juce::String (juce::Decibels::gainToDecibels (peak), 1) + TRANS (" dB"));
                else
                    transport.setMessage (error.isNotEmpty() ? error : TRANS ("Render failed"));
            });
        });
    }), true);
}
}
