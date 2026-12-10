#include "OptionsWindow.h"
#include "Core/Language.h"
#include "Theme.h"
#include <juce_audio_utils/juce_audio_utils.h>
#if JUCE_WINDOWS
 #include <BinaryData.h>
#endif

namespace daw
{
using namespace theme;

namespace
{
// A list of strings drawn in the soft style
struct StringList : juce::ListBoxModel
{
    std::function<int()> count;
    std::function<juce::String (int)> text;
    std::function<void()> onSelect;

    int getNumRows() override { return count(); }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (row >= count())   // the list box also paints the empty rows below the last one
            return;
        if (selected)
        {
            g.setColour (orange.withAlpha (0.2f));
            g.fillRect (0, 0, w, h);
        }
        g.setColour (ink);
        g.setFont (font (13.5f));
        g.drawText (text (row), 8, 0, w - 12, h, juce::Justification::centredLeft, true);
    }
    void selectedRowsChanged (int) override
    {
        if (onSelect)
            onSelect();
    }
};

class AudioPage : public juce::Component
{
public:
    explicit AudioPage (AppState& a)
        : selector (a.engine->deviceManager, 0, 64, 0, 2, true, false, false, false)
    {
        addAndMakeVisible (selector);
#if JUCE_WINDOWS
        asio.setImage (juce::ImageFileFormat::loadFrom (BinaryData::asiocompatiblelogo_png, BinaryData::asiocompatiblelogo_pngSize));
        note.setText ("ASIO is a registered trademark of Steinberg Media Technologies GmbH.", juce::dontSendNotification);
        note.setFont (font (12.0f, false));
        addAndMakeVisible (asio);
        addAndMakeVisible (note);
#endif
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (12);
#if JUCE_WINDOWS
        auto foot = r.removeFromBottom (48);
        asio.setBounds (foot.removeFromLeft (52));
        note.setBounds (foot.reduced (8, 0));
#endif
        selector.setBounds (r);
    }

private:
    juce::AudioDeviceSelectorComponent selector;
#if JUCE_WINDOWS
    juce::ImageComponent asio;
    juce::Label note;
#endif
};

class PluginsPage : public juce::Component, private juce::ChangeListener
{
public:
    explicit PluginsPage (AppState& a) : app (a)
    {
        caption.setText (TRANS ("Plugin folders (the standard VST3 folders are always scanned too)"), juce::dontSendNotification);
        caption.setFont (font (13.0f, true));
        addAndMakeVisible (caption);

        folderModel.count = [this] { return app.pluginFolders.size(); };
        folderModel.text = [this] (int i) { return app.pluginFolders[i]; };
        folders.setModel (&folderModel);
        folders.setRowHeight (24);
        addAndMakeVisible (folders);

        addFolder.onClick = [this]
        {
            chooser = std::make_shared<juce::FileChooser> (TRANS ("Add a plugin folder"), juce::File::getSpecialLocation (juce::File::userHomeDirectory));
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this] (const juce::FileChooser& c)
            {
                if (c.getResult().isDirectory())
                {
                    app.pluginFolders.addIfNotAlreadyThere (c.getResult().getFullPathName());
                    app.savePluginFolders();
                    folders.updateContent();
                    folders.repaint();
                }
            });
        };
        removeFolder.onClick = [this]
        {
            const int row = folders.getSelectedRow();
            if (row >= 0 && row < app.pluginFolders.size())
            {
                app.pluginFolders.remove (row);
                app.savePluginFolders();
                folders.updateContent();
                folders.repaint();
            }
        };
        scan.setColour (juce::TextButton::buttonColourId, orange.withAlpha (0.25f));
        scan.onClick = [this]
        {
            status.setText (app.scanPlugins(), juce::dontSendNotification);
            refresh();
        };
        clear.onClick = [this]
        {
            app.knownPlugins.clear();
            status.setText (TRANS ("The list is empty. Press Scan for plugins."), juce::dontSendNotification);
            refresh();
        };
        for (auto* b : { &addFolder, &removeFolder, &scan, &clear })
            addAndMakeVisible (*b);

        pluginModel.count = [this] { return types.size(); };
        pluginModel.text = [this] (int i)
        {
            auto& d = types.getReference (i);
            return d.name + "   -   " + (d.manufacturerName.isEmpty() ? juce::String (TRANS ("unknown")) : d.manufacturerName) + "   -   "
                   + d.pluginFormatName + (d.isInstrument ? TRANS ("   -   instrument") : "");
        };
        plugins.setModel (&pluginModel);
        plugins.setRowHeight (24);
        addAndMakeVisible (plugins);

        status.setFont (font (13.0f));
        status.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (status);
        addAndMakeVisible (listCaption);
        listCaption.setFont (font (13.0f, true));

        app.knownPlugins.addChangeListener (this);
        refresh();
        if (types.isEmpty())
            status.setText (TRANS ("No plugins yet. Press Scan for plugins (only VST3 is supported)."), juce::dontSendNotification);
    }

    ~PluginsPage() override { app.knownPlugins.removeChangeListener (this); }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12);
        caption.setBounds (r.removeFromTop (22));
        folders.setBounds (r.removeFromTop (100));
        r.removeFromTop (8);
        auto row = r.removeFromTop (30);
        addFolder.setBounds (row.removeFromLeft (120));
        row.removeFromLeft (8);
        removeFolder.setBounds (row.removeFromLeft (120));
        scan.setBounds (row.removeFromRight (170));
        r.removeFromTop (10);
        listCaption.setBounds (r.removeFromTop (22));
        auto bottom = r.removeFromBottom (30);
        clear.setBounds (bottom.removeFromRight (120));
        status.setBounds (bottom);
        r.removeFromBottom (6);
        plugins.setBounds (r);
    }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }

    void refresh()
    {
        types = app.knownPlugins.getTypes();
        std::sort (types.begin(), types.end(), [] (auto& a, auto& b) { return a.name.compareIgnoreCase (b.name) < 0; });
        listCaption.setText (TRANS ("Plugins found: ") + juce::String (types.size()), juce::dontSendNotification);
        plugins.updateContent();
        plugins.repaint();
    }

    AppState& app;
    juce::Label caption, status, listCaption;
    StringList folderModel, pluginModel;
    juce::ListBox folders, plugins;
    juce::TextButton addFolder { TRANS ("Add folder...") }, removeFolder { TRANS ("Remove") }, scan { TRANS ("Scan for plugins") }, clear { TRANS ("Clear list") };
    juce::Array<juce::PluginDescription> types;
    std::shared_ptr<juce::FileChooser> chooser;
};

// Waits for a key press and reports it; the user then chooses to replace the old keys of the command or add to them
class KeyCapture : public juce::Component
{
public:
    KeyCapture (AppState& a, int cmd, std::function<void()> changed)
        : app (a), command (cmd), onChanged (std::move (changed))
    {
        setWantsKeyboardFocus (true);
        title.setText (TRANS ("New shortcut for: ") + app.shortcuts.nameOf (command), juce::dontSendNotification);
        title.setFont (font (14.0f, true));
        shown.setFont (mono (22.0f, true));
        shown.setJustificationType (juce::Justification::centred);
        shown.setText (TRANS ("press the keys..."), juce::dontSendNotification);
        note.setFont (font (13.0f));
        note.setColour (juce::Label::textColourId, inkDim);
        for (auto* l : { &title, &shown, &note })
            addAndMakeVisible (*l);
        replace.onClick = [this] { apply (true); };
        extra.onClick = [this] { apply (false); };
        cancel.onClick = [this] { close(); };
        replace.setEnabled (false);
        extra.setEnabled (false);
        for (auto* b : { &replace, &extra, &cancel })
            addAndMakeVisible (*b);
        setSize (420, 190);
        juce::Timer::callAfterDelay (200, [safe = juce::Component::SafePointer<KeyCapture> (this)]
        {
            if (safe != nullptr)
                safe->grabKeyboardFocus();
        });
    }

    bool keyPressed (const juce::KeyPress& k) override
    {
        if (k == juce::KeyPress::escapeKey)
        {
            close();
            return true;
        }
        captured = Shortcuts::normalised (k);
        shown.setText (Shortcuts::describe (captured), juce::dontSendNotification);
        if (auto other = app.shortcuts.usedBy (captured, command))
            note.setText (TRANS ("Used by \"") + app.shortcuts.nameOf (*other) + TRANS ("\": it will be moved here"), juce::dontSendNotification);
        else
            note.setText ({}, juce::dontSendNotification);
        replace.setEnabled (true);
        extra.setEnabled (true);
        return true;
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (16);
        title.setBounds (r.removeFromTop (24));
        shown.setBounds (r.removeFromTop (44));
        note.setBounds (r.removeFromTop (24));
        r.removeFromTop (8);
        auto row = r.removeFromTop (34);
        cancel.setBounds (row.removeFromRight (90));
        row.removeFromRight (8);
        extra.setBounds (row.removeFromRight (120));
        row.removeFromRight (8);
        replace.setBounds (row.removeFromRight (160));
    }

private:
    void apply (bool replaceOld)
    {
        app.shortcuts.assign (command, captured, replaceOld);
        if (onChanged)
            onChanged();
        close();
    }

    void close()
    {
        if (auto* w = findParentComponentOfClass<juce::DialogWindow>())
            w->exitModalState (0);
    }

    AppState& app;
    int command;
    std::function<void()> onChanged;
    juce::KeyPress captured;
    juce::Label title, shown, note;
    juce::TextButton replace { TRANS ("Replace the old keys") }, extra { TRANS ("Add as another") }, cancel { TRANS ("Cancel") };
};

class ShortcutsPage : public juce::Component, private juce::ListBoxModel
{
public:
    explicit ShortcutsPage (AppState& a) : app (a)
    {
        hint.setText (TRANS ("Select an action, then press Set. The defaults follow Reaper."), juce::dontSendNotification);
        hint.setFont (font (13.0f));
        addAndMakeVisible (hint);
        list.setModel (this);
        list.setRowHeight (26);
        addAndMakeVisible (list);

        set.onClick = [this] { capture(); };
        clear.onClick = [this]
        {
            if (auto c = selected())
            {
                app.shortcuts.clear (*c);
                list.repaint();
            }
        };
        reset.onClick = [this]
        {
            if (auto c = selected())
            {
                app.shortcuts.resetToDefault (*c);
                list.repaint();
            }
        };
        resetAll.onClick = [this]
        {
            app.shortcuts.resetAll();
            list.repaint();
        };
        for (auto* b : { &set, &clear, &reset, &resetAll })
            addAndMakeVisible (*b);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12);
        hint.setBounds (r.removeFromTop (22));
        auto row = r.removeFromBottom (34);
        r.removeFromBottom (8);
        list.setBounds (r);
        set.setBounds (row.removeFromLeft (110));
        row.removeFromLeft (8);
        clear.setBounds (row.removeFromLeft (110));
        row.removeFromLeft (8);
        reset.setBounds (row.removeFromLeft (150));
        resetAll.setBounds (row.removeFromRight (170));
    }

private:
    std::optional<int> selected() const
    {
        const int row = list.getSelectedRow();
        const auto& infos = app.shortcuts.commands();
        return row >= 0 && row < (int) infos.size() ? std::optional<int> (infos[(size_t) row].command) : std::nullopt;
    }

    void capture()
    {
        auto command = selected();
        if (! command)
            return;
        juce::DialogWindow::LaunchOptions o;
        o.content.setOwned (new KeyCapture (app, *command, [this]
        {
            list.repaint();
        }));
        o.dialogTitle = TRANS ("Set shortcut");
        o.dialogBackgroundColour = bodyTop;
        o.escapeKeyTriggersCloseButton = false;
        o.useNativeTitleBar = true;
        o.resizable = false;
        o.launchAsync();
    }

    int getNumRows() override { return (int) app.shortcuts.commands().size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool isSelected) override
    {
        if (row < 0 || row >= (int) app.shortcuts.commands().size())
            return;
        auto& info = app.shortcuts.commands()[(size_t) row];
        if (isSelected)
        {
            g.setColour (orange.withAlpha (0.2f));
            g.fillRect (0, 0, w, h);
        }
        g.setColour (inkDim);
        g.setFont (font (12.0f));
        g.drawText (info.category, 10, 0, 90, h, juce::Justification::centredLeft, true);
        g.setColour (ink);
        g.setFont (font (13.5f));
        g.drawText (info.name, 104, 0, w / 2 - 80, h, juce::Justification::centredLeft, true);
        const auto keys = app.shortcuts.describe (info.command);
        g.setColour (keys.isEmpty() ? inkDim : ink);
        g.setFont (mono (13.0f, true));
        g.drawText (keys.isEmpty() ? "-" : keys, w / 2 + 40, 0, w / 2 - 50, h, juce::Justification::centredLeft, true);
    }

    void listBoxItemDoubleClicked (int, const juce::MouseEvent&) override { capture(); }

    AppState& app;
    juce::Label hint;
    juce::ListBox list;
    juce::TextButton set { TRANS ("Set...") }, clear { TRANS ("Remove keys") }, reset { TRANS ("Back to default") }, resetAll { TRANS ("Reset all to defaults") };
};

class GeneralPage : public juce::Component
{
public:
    explicit GeneralPage (AppState& a) : app (a)
    {
        for (auto* l : { &rootCaption, &rootPath, &ffmpegText })
        {
            l->setFont (font (13.5f));
            addAndMakeVisible (*l);
        }
        rootCaption.setFont (font (13.5f, true));
        rootCaption.setText (TRANS ("New sessions are created in"), juce::dontSendNotification);
        rootPath.setText (Project::sessionsRoot().getFullPathName(), juce::dontSendNotification);
        change.onClick = [this]
        {
            chooser = std::make_shared<juce::FileChooser> (TRANS ("Folder for new sessions"), Project::sessionsRoot());
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this] (const juce::FileChooser& c)
            {
                if (c.getResult().isDirectory())
                {
                    Project::sessionsRoot() = c.getResult();
                    app.saveSessionsRoot();
                    rootPath.setText (c.getResult().getFullPathName(), juce::dontSendNotification);
                }
            });
        };
        addAndMakeVisible (change);

        const auto ffmpeg = findFfmpeg();
        ffmpegText.setText (ffmpeg == juce::File() ? TRANS ("MP3 export: ffmpeg is not installed (winget install Gyan.FFmpeg), WAV export works")
                                                   : TRANS ("MP3 export: ready (ffmpeg found at ") + ffmpeg.getFullPathName() + ")",
                            juce::dontSendNotification);
        ffmpegText.setJustificationType (juce::Justification::topLeft);

        apiText.setFont (font (13.0f));
        apiText.setColour (juce::Label::textColourId, inkDim);
        apiText.setJustificationType (juce::Justification::topLeft);
        addAndMakeVisible (apiText);
        apiToggle.setToggleState (app.remoteControlPort && app.remoteControlPort() > 0, juce::dontSendNotification);
        apiToggle.onClick = [this]
        {
            if (app.setRemoteControl)
                if (auto error = app.setRemoteControl (apiToggle.getToggleState()); error.isNotEmpty())
                    apiToggle.setToggleState (false, juce::dontSendNotification);
            showApiState();
        };
        addAndMakeVisible (apiToggle);
        showApiState();

        languageCaption.setFont (font (13.5f, true));
        languageCaption.setText (TRANS ("Language"), juce::dontSendNotification);
        addAndMakeVisible (languageCaption);
        languageBox.addItem (TRANS ("As the system"), 1);
        const auto names = language::names();
        for (int i = 0; i < names.size(); ++i)
            languageBox.addItem (names[i], i + 2);
        languageBox.setSelectedId (language::codes().indexOf (language::chosen()) + 2, juce::dontSendNotification);
        if (languageBox.getSelectedId() == 0)
            languageBox.setSelectedId (1, juce::dontSendNotification);
        languageBox.onChange = [this]
        {
            language::choose (language::codes()[languageBox.getSelectedId() - 2]);   // TRANS ("As the system") gives an empty code
            languageNote.setText (TRANS ("The language will change after the program is restarted."), juce::dontSendNotification);
        };
        addAndMakeVisible (languageBox);
        languageNote.setFont (font (13.0f));
        languageNote.setColour (juce::Label::textColourId, inkDim);
        addAndMakeVisible (languageNote);

        themeCaption.setFont (font (13.5f, true));
        themeCaption.setText (TRANS ("Theme"), juce::dontSendNotification);
        addAndMakeVisible (themeCaption);
        themeBox.addItem (TRANS ("Follow the system theme"), 3);
        themeBox.addItem (TRANS ("Light"), 1);
        themeBox.addItem (TRANS ("Dark"), 2);
        themeBox.setSelectedId (theme::mode == theme::Mode::system ? 3 : theme::mode == theme::Mode::dark ? 2 : 1, juce::dontSendNotification);
        themeBox.onChange = [this]
        {
            if (app.setThemeMode)
                app.setThemeMode (themeBox.getSelectedId() == 3 ? 2 : themeBox.getSelectedId() - 1);
        };
        addAndMakeVisible (themeBox);

        sessionsCaption.setFont (font (13.5f, true));
        sessionsCaption.setText (TRANS ("Sessions"), juce::dontSendNotification);
        addAndMakeVisible (sessionsCaption);
        struct Choice { const char* key; juce::String label; std::vector<int> values; };
        const Choice choices[] = {
            { "backupMinutes", TRANS ("Backup at most every (minutes)"), { 1, 5, 15, 60 } },
            { "backupsKept", TRANS ("Backups kept"), { 10, 20, 40, 100 } },
            { "autosaveSeconds", TRANS ("Autosave after a change (seconds)"), { 3, 10, 30, 60, 300 } },
            { "undoDepth", TRANS ("Undo steps kept"), { 20, 50, 100, 200, 500 } },
        };
        for (size_t i = 0; i < std::size (choices); ++i)
        {
            auto& row = sessionRows[i];
            row.key = choices[i].key;
            row.label.setFont (font (13.5f));
            row.label.setText (choices[i].label, juce::dontSendNotification);
            addAndMakeVisible (row.label);
            for (const int v : choices[i].values)
                row.box.addItem (juce::String (v), v);
            const int now = app.sessionOption (row.key);
            if (row.box.indexOfItemId (now) < 0)
                row.box.addItem (juce::String (now), now);   // a value written into the settings by hand
            row.box.setSelectedId (now, juce::dontSendNotification);
            row.box.onChange = [this, &row] { app.setSessionOption (row.key, row.box.getSelectedId()); };
            addAndMakeVisible (row.box);
        }
        openLast.setToggleState (app.sessionOption ("openLastSession") != 0, juce::dontSendNotification);
        openLast.onClick = [this] { app.setSessionOption ("openLastSession", openLast.getToggleState() ? 1 : 0); };
        addAndMakeVisible (openLast);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (16);
        rootCaption.setBounds (r.removeFromTop (24));
        auto row = r.removeFromTop (32);
        change.setBounds (row.removeFromRight (110));
        row.removeFromRight (8);
        rootPath.setBounds (row);
        r.removeFromTop (24);
        ffmpegText.setBounds (r.removeFromTop (48));
        r.removeFromTop (16);
        apiToggle.setBounds (r.removeFromTop (28));
        apiText.setBounds (r.removeFromTop (40));
        r.removeFromTop (16);
        languageCaption.setBounds (r.removeFromTop (24));
        languageBox.setBounds (r.removeFromTop (28).removeFromLeft (220));
        languageNote.setBounds (r.removeFromTop (24));
        r.removeFromTop (16);
        themeCaption.setBounds (r.removeFromTop (24));
        themeBox.setBounds (r.removeFromTop (28).removeFromLeft (220));
        r.removeFromTop (16);
        sessionsCaption.setBounds (r.removeFromTop (24));
        for (auto& row : sessionRows)
        {
            auto line = r.removeFromTop (28);
            row.label.setBounds (line.removeFromLeft (300));
            row.box.setBounds (line.removeFromLeft (100));
            r.removeFromTop (6);
        }
        openLast.setBounds (r.removeFromTop (28));
    }

private:
    void showApiState()
    {
        const int port = app.remoteControlPort ? app.remoteControlPort() : 0;
        apiText.setText (port > 0 ? TRANS ("Listening on 127.0.0.1:") + juce::String (port) + TRANS (" (the port and the secret are in api.json in the settings folder). Off again after Redwing restarts.")
                                  : TRANS ("Lets tools such as Claude drive Redwing (local only). Off by default."),
                         juce::dontSendNotification);
    }

    AppState& app;
    juce::Label rootCaption, rootPath, ffmpegText, apiText, languageCaption, languageNote, themeCaption;
    juce::ComboBox languageBox, themeBox;
    juce::Label sessionsCaption;
    struct SessionRow { juce::String key; juce::Label label; juce::ComboBox box; };
    SessionRow sessionRows[4];
    juce::ToggleButton openLast { TRANS ("Open the last session at start") };
    juce::ToggleButton apiToggle { TRANS ("Remote control (API)") };
    juce::TextButton change { TRANS ("Change...") };
    std::shared_ptr<juce::FileChooser> chooser;
};

class OptionsContent : public juce::TabbedComponent
{
public:
    explicit OptionsContent (AppState& a) : juce::TabbedComponent (juce::TabbedButtonBar::TabsAtTop)
    {
        setTabBarDepth (26);   // JUCE sizes the tab text from this: 26 gives the 13 of the labels
        setOutline (0);
        addTab (TRANS ("Audio and MIDI"), bodyTop, new AudioPage (a), true);
        addTab (TRANS ("Plugins"), bodyTop, new PluginsPage (a), true);
        addTab (TRANS ("Shortcuts"), bodyTop, new ShortcutsPage (a), true);
        addTab (TRANS ("General"), bodyTop, new GeneralPage (a), true);
        setSize (700, 690);
    }
};

juce::Component::SafePointer<juce::DialogWindow> openWindow;
}

void OptionsWindow::show (AppState& app, Page page)
{
    if (openWindow == nullptr)
    {
        juce::DialogWindow::LaunchOptions o;
        o.content.setOwned (new OptionsContent (app));
        o.dialogTitle = TRANS ("Options");
        o.dialogBackgroundColour = bodyTop;
        o.escapeKeyTriggersCloseButton = true;
        o.useNativeTitleBar = true;
        o.resizable = true;
        openWindow = o.launchAsync();
    }
    if (openWindow != nullptr)
    {
        if (auto* tabs = dynamic_cast<juce::TabbedComponent*> (openWindow->getContentComponent()))
            tabs->setCurrentTabIndex ((int) page);
        openWindow->toFront (true);
    }
}
}
