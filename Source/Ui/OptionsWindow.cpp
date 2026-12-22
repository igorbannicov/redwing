#include "OptionsWindow.h"
#include "Core/Language.h"
#include "Theme.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <BinaryData.h>

namespace daw
{
using namespace theme;

namespace
{
// Text painted rather than put in labels, so that it follows the theme when that changes
void write (juce::Graphics& g, const juce::String& text, juce::Rectangle<int> r, float size, juce::Colour colour,
            bool bold = false, juce::Justification just = juce::Justification::centredLeft, int lines = 1)
{
    g.setColour (colour);
    g.setFont (font (size, bold));
    g.drawFittedText (text, r, just, lines, 1.0f);
}

// A group of settings: a card with a coloured mark before its name
void card (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title, juce::Colour accent)
{
    if (r.isEmpty())
        return;
    raised (g, r.toFloat(), 8.0f);
    g.setColour (accent);
    g.fillRoundedRectangle ((float) r.getX() + 14.0f, (float) r.getY() + 13.0f, 4.0f, 16.0f, 2.0f);
    write (g, title, { r.getX() + 26, r.getY() + 10, r.getWidth() - 40, 22 }, 15.0f, ink, true);
}

// A list of strings drawn in the soft style
struct StringList : juce::ListBoxModel
{
    std::function<int()> count;
    std::function<juce::String (int)> text;
    std::function<void()> onSelect;
    std::function<void (int, juce::Graphics&, int, int)> paint;   // instead of the text

    int getNumRows() override { return count(); }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        if (row >= count())   // the list box also paints the empty rows below the last one
            return;
        if (selected)
        {
            g.setColour (orange.withAlpha (0.2f));
            g.fillRoundedRectangle (0.0f, 1.0f, (float) w, (float) h - 2.0f, 6.0f);
        }
        if (paint)
            return paint (row, g, w, h);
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

// A row of values to pick one of
class Choices : public juce::Component
{
public:
    std::vector<int> values;
    int value = 0;
    std::function<void (int)> onChange;

    void paint (juce::Graphics& g) override
    {
        const auto all = getLocalBounds().toFloat();
        inset (g, all, 7.0f);
        const float w = all.getWidth() / (float) values.size();
        for (size_t i = 0; i < values.size(); ++i)
        {
            const auto r = juce::Rectangle<float> ((float) i * w, 0.0f, w, all.getHeight()).reduced (2.5f);
            const bool on = values[i] == value;
            if (on)
            {
                g.setGradientFill (juce::ColourGradient::vertical (blue.brighter (0.15f), r.getY(), blue.darker (0.1f), r.getBottom()));
                g.fillRoundedRectangle (r, 5.0f);
            }
            write (g, juce::String (values[i]), r.toNearestInt(), 12.5f, on ? juce::Colours::white : ink, on, juce::Justification::centred);
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        if (! getLocalBounds().contains (e.getPosition()))
            return;
        value = values[(size_t) juce::jlimit (0, (int) values.size() - 1, e.x * (int) values.size() / juce::jmax (1, getWidth()))];
        repaint();
        if (onChange)
            onChange (value);
    }
};

class AudioPage : public juce::Component
{
public:
    explicit AudioPage (AppState& a)
        : selector (a.engine->deviceManager, 0, 64, 0, 2, true, false, false, false)
    {
        addAndMakeVisible (selector);
        fuse.setToggleState (a.sessionOption ("fuseOn") != 0, juce::dontSendNotification);
        fuse.onClick = [this, &a] { a.setSessionOption ("fuseOn", fuse.getToggleState() ? 1 : 0); };
        addAndMakeVisible (fuse);
        level.values = { -12, -6, -3, 0, 3, 6, 12 };
        level.value = a.sessionOption ("fuseDb");
        level.onChange = [&a] (int v) { a.setSessionOption ("fuseDb", v); };
        addAndMakeVisible (level);
#if JUCE_WINDOWS
        asio.setImage (juce::ImageFileFormat::loadFrom (BinaryData::asiocompatiblelogo_png, BinaryData::asiocompatiblelogo_pngSize));
        note.setText ("ASIO is a registered trademark of Steinberg Media Technologies GmbH.", juce::dontSendNotification);
        note.setFont (font (12.0f, false));
        addAndMakeVisible (asio);
        addAndMakeVisible (note);
#endif
    }
    void paint (juce::Graphics& g) override { card (g, getLocalBounds().reduced (12), TRANS ("Devices"), orange); }

    void resized() override
    {
        auto r = getLocalBounds().reduced (24).withTrimmedTop (28);
#if JUCE_WINDOWS
        auto foot = r.removeFromBottom (48);
        asio.setBounds (foot.removeFromLeft (52));
        note.setBounds (foot.reduced (8, 0));
#endif
        auto safety = r.removeFromBottom (28);
        level.setBounds (safety.removeFromRight (290));
        fuse.setBounds (safety);
        r.removeFromBottom (8);
        selector.setBounds (r);
    }

private:
    juce::AudioDeviceSelectorComponent selector;
    juce::ToggleButton fuse { TRANS ("Safety fuse: mute above (dB)") };
    Choices level;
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
        scan.setToggleState (true, juce::dontSendNotification);   // the main thing to press here: filled with the accent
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
        pluginModel.paint = [this] (int i, juce::Graphics& g, int w, int h)
        {
            auto& d = types.getReference (i);
            const auto colour = d.isInstrument ? violet : teal;
            g.setColour (colour);
            g.fillEllipse (8.0f, (float) h * 0.5f - 4.0f, 8.0f, 8.0f);
            write (g, d.name, { 26, 0, w / 2, h }, 13.5f, ink, true);
            write (g, d.manufacturerName.isEmpty() ? juce::String (TRANS ("unknown")) : d.manufacturerName, { w / 2 + 30, 0, w / 2 - 140, h }, 12.5f, inkDim);
            if (d.isInstrument)
            {
                const juce::Rectangle<int> badge (w - 100, h / 2 - 9, 90, 18);
                g.setColour (colour.withAlpha (0.18f));
                g.fillRoundedRectangle (badge.toFloat(), 9.0f);
                write (g, TRANS ("instrument"), badge, 11.5f, dark ? colour.brighter (0.4f) : colour.darker (0.3f), true, juce::Justification::centred);
            }
        };
        plugins.setModel (&pluginModel);
        plugins.setRowHeight (28);
        addAndMakeVisible (plugins);

        status.setFont (font (13.0f));
        status.setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (status);
        folders.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        plugins.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);

        app.knownPlugins.addChangeListener (this);
        refresh();
        if (types.isEmpty())
            status.setText (TRANS ("No plugins yet. Press Scan for plugins (only VST3 is supported)."), juce::dontSendNotification);
    }

    ~PluginsPage() override { app.knownPlugins.removeChangeListener (this); }

    void paint (juce::Graphics& g) override
    {
        card (g, foldersCard, TRANS ("Your plugin folders"), violet);
        write (g, TRANS ("The standard VST3 folders are always scanned too"), foldersCard.reduced (14, 0).withTrimmedTop (32).withHeight (18), 12.0f, inkDim);
        card (g, listCard, TRANS ("Plugins found: ") + juce::String (types.size()), teal);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12);
        foldersCard = r.removeFromTop (190);
        r.removeFromTop (12);
        listCard = r;
        auto top = foldersCard.reduced (14).withTrimmedTop (42);
        auto row = top.removeFromBottom (30);
        folders.setBounds (top.withTrimmedBottom (8));
        addFolder.setBounds (row.removeFromLeft (130));
        row.removeFromLeft (8);
        removeFolder.setBounds (row.removeFromLeft (110));
        scan.setBounds (row.removeFromRight (180));
        auto list = listCard.reduced (14).withTrimmedTop (26);
        auto bottom = list.removeFromBottom (30);
        clear.setBounds (bottom.removeFromRight (120));
        status.setBounds (bottom);
        list.removeFromBottom (6);
        plugins.setBounds (list);
    }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { refresh(); }

    void refresh()
    {
        types = app.knownPlugins.getTypes();
        std::sort (types.begin(), types.end(), [] (auto& a, auto& b) { return a.name.compareIgnoreCase (b.name) < 0; });
        repaint();
        plugins.updateContent();
        plugins.repaint();
    }

    AppState& app;
    juce::Label status;
    juce::Rectangle<int> foldersCard, listCard;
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
        list.setModel (this);
        list.setRowHeight (30);
        list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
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
        midiLearn.setTooltip (TRANS ("Press this, then move a knob or press a key or pad on your MIDI controller: it will run the chosen action"));
        midiLearn.onClick = [this]
        {
            if (auto c = selected())
            {
                const auto target = "cmd:" + juce::String (*c);
                if (app.midiControl.isLearning (target))
                    app.midiControl.cancelLearn();
                else
                    app.midiControl.learn (target);
                midiLearn.setButtonText (app.midiControl.isLearning (target) ? TRANS ("Waiting for MIDI...") : TRANS ("MIDI learn"));
            }
        };
        midiClear.onClick = [this]
        {
            if (auto c = selected())
            {
                app.midiControl.unbind ("cmd:" + juce::String (*c));
                list.repaint();
            }
        };
        app.midiControl.onLearned = [this, safe = juce::Component::SafePointer<ShortcutsPage> (this)] (const juce::String&)
        {
            if (safe != nullptr)
            {
                midiLearn.setButtonText (TRANS ("MIDI learn"));
                list.repaint();
            }
        };
        for (auto* b : { &set, &clear, &reset, &resetAll, &midiLearn, &midiClear })
            addAndMakeVisible (*b);
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().reduced (12);
        card (g, r, TRANS ("Select an action, then press Set, or MIDI learn to run it from a MIDI controller. The defaults follow Reaper."), teal);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (26).withTrimmedTop (26);
        auto row = r.removeFromBottom (32);
        r.removeFromBottom (8);
        list.setBounds (r);
        set.setBounds (row.removeFromLeft (90));
        row.removeFromLeft (8);
        clear.setBounds (row.removeFromLeft (120));
        row.removeFromLeft (8);
        reset.setBounds (row.removeFromLeft (130));
        resetAll.setBounds (row.removeFromRight (180));
        row.removeFromRight (8);
        midiClear.setBounds (row.removeFromRight (100));
        row.removeFromRight (8);
        midiLearn.setBounds (row.removeFromRight (150));
    }

    ~ShortcutsPage() override
    {
        app.midiControl.cancelLearn();
        app.midiControl.onLearned = nullptr;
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
            g.fillRoundedRectangle (0.0f, 1.0f, (float) w, (float) h - 2.0f, 6.0f);
        }
        // one colour for a category, always the same
        const juce::Colour accents[] { orange, violet, teal, blue, pink, green };
        const auto colour = accents[(size_t) juce::String (info.category).hashCode() % std::size (accents)];
        g.setColour (colour);
        g.fillEllipse (8.0f, (float) h * 0.5f - 3.5f, 7.0f, 7.0f);
        write (g, TRANS (juce::String (info.category)), { 22, 0, 90, h }, 12.0f, inkDim);
        write (g, info.name, { 118, 0, w / 2 - 70, h }, 13.5f, ink);

        // each key of the command on its own cap
        float x = (float) w * 0.5f + 56.0f;
        g.setFont (mono (12.5f, true));
        for (auto& k : app.shortcuts.keysFor (info.command))
        {
            const auto text = Shortcuts::describe (k);
            const float width = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), text) + 18.0f;
            const juce::Rectangle<float> cap (x, (float) h * 0.5f - 11.0f, width, 21.0f);
            g.setColour (shade.withAlpha (0.18f));
            g.fillRoundedRectangle (cap.translated (0.0f, 2.0f), 5.0f);
            g.setGradientFill (juce::ColourGradient::vertical (cardTop, cap.getY(), cardBottom, cap.getBottom()));
            g.fillRoundedRectangle (cap, 5.0f);
            g.setColour (groove);
            g.drawRoundedRectangle (cap, 5.0f, 1.0f);
            g.setColour (ink);
            g.drawText (text, cap, juce::Justification::centred, false);
            x += width + 6.0f;
        }
        if (const auto midi = app.midiControl.describe ("cmd:" + juce::String (info.command)); midi.isNotEmpty())   // and the MIDI control, on a cap of its own
        {
            const float width = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), midi) + 18.0f;
            const juce::Rectangle<float> cap (x, (float) h * 0.5f - 11.0f, width, 21.0f);
            g.setColour (teal.withAlpha (0.22f));
            g.fillRoundedRectangle (cap, 5.0f);
            g.setColour (ink);
            g.drawText (midi, cap, juce::Justification::centred, false);
        }
    }

    void listBoxItemDoubleClicked (int, const juce::MouseEvent&) override { capture(); }

    AppState& app;
    juce::ListBox list;
    juce::TextButton set { TRANS ("Set...") }, clear { TRANS ("Remove keys") }, reset { TRANS ("Back to default") }, resetAll { TRANS ("Reset all to defaults") },
                    midiLearn { TRANS ("MIDI learn") }, midiClear { TRANS ("Remove MIDI") };
};

// The three looks as small pictures of the window: light, dark, or whatever the desktop uses
class ThemeTiles : public juce::Component
{
public:
    explicit ThemeTiles (AppState& a) : app (a) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }

    void paint (juce::Graphics& g) override
    {
        const char* names[] { "Light", "Dark", "Follow the system theme", "Classic light", "Classic dark" };
        for (int i = 0; i < 5; ++i)
        {
            auto r = tile (i);
            const auto label = r.removeFromBottom (32.0f);
            const bool on = i < 3 ? ! theme::classic() && (int) theme::mode == i : theme::classic() && (int) theme::mode == i - 3;
            if (on)
            {
                g.setColour (orange.withAlpha (0.28f));
                g.fillRoundedRectangle (r.expanded (4.0f), 11.0f);
            }
            picture (g, r, i == 1 || i == 4);
            if (i == 2)   // half light, half dark
            {
                juce::Graphics::ScopedSaveState state (g);
                juce::Path half;
                half.addTriangle (r.getRight(), r.getY(), r.getRight(), r.getBottom(), r.getX(), r.getBottom());
                g.reduceClipRegion (half);
                picture (g, r, true);
            }
            g.setColour (on ? orange : groove);
            g.drawRoundedRectangle (r, 8.0f, on ? 2.5f : 1.0f);
            write (g, TRANS (juce::String (names[i])), label.toNearestInt(), 12.5f, on ? ink : inkDim, on, juce::Justification::centred, 2);
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < 5; ++i)
            if (tile (i).contains (e.position) && app.setThemeMode)
                app.setThemeMode (i);
    }

private:
    juce::Rectangle<float> tile (int i) const
    {
        const float w = ((float) getWidth() - 8.0f - 14.0f * 4.0f) / 5.0f;
        return { 4.0f + (float) i * (w + 14.0f), 4.0f, w, (float) getHeight() - 6.0f };
    }

    // a window in miniature: a bar, three tracks with a clip each
    static void picture (juce::Graphics& g, juce::Rectangle<float> r, bool night)
    {
        g.setColour (juce::Colour (night ? 0xff2a2a2a : 0xffeef2f8));
        g.fillRoundedRectangle (r, 8.0f);
        auto in = r.reduced (8.0f);
        g.setColour (juce::Colour (night ? 0xff444444 : 0xffd3dae8));
        g.fillRoundedRectangle (in.removeFromTop (9.0f), 3.0f);
        const juce::Colour clips[] { orange, violet, teal };
        const float h = (in.getHeight() - 6.0f) / 3.0f;
        for (int i = 0; i < 3; ++i)
        {
            in.removeFromTop (3.0f);
            const auto lane = in.removeFromTop (h - 1.0f);
            g.setColour (clips[i]);
            g.fillRoundedRectangle (lane.withTrimmedLeft (lane.getWidth() * (0.1f + 0.15f * (float) i)).withTrimmedRight (lane.getWidth() * (0.3f - 0.12f * (float) i)), 3.0f);
        }
    }

    AppState& app;
};

class GeneralPage : public juce::Component
{
public:
    explicit GeneralPage (AppState& a) : app (a), tiles (a)
    {
        addAndMakeVisible (tiles);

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
            languageChanged = true;
            repaint();
        };
        addAndMakeVisible (languageBox);

        change.onClick = [this]
        {
            chooser = std::make_shared<juce::FileChooser> (TRANS ("Folder for new sessions"), Project::sessionsRoot());
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this] (const juce::FileChooser& c)
            {
                if (c.getResult().isDirectory())
                {
                    Project::sessionsRoot() = c.getResult();
                    app.saveSessionsRoot();
                    repaint();
                }
            });
        };
        addAndMakeVisible (change);

        const SessionRow rows[] = {
            { "backupMinutes", TRANS ("Backup at most every (minutes)"), { 1, 5, 15, 60 } },
            { "backupsKept", TRANS ("Backups kept"), { 10, 20, 40, 100 } },
            { "autosaveSeconds", TRANS ("Autosave after a change (seconds)"), { 3, 10, 30, 60, 300 } },
            { "undoDepth", TRANS ("Undo steps kept"), { 20, 50, 100, 200, 500 } },
        };
        for (size_t i = 0; i < std::size (rows); ++i)
        {
            const juce::String key (rows[i].key);
            labels[i] = rows[i].label;
            auto& box = choices[i];
            box.values = rows[i].values;
            box.value = app.sessionOption (key);
            if (std::find (box.values.begin(), box.values.end(), box.value) == box.values.end())   // written into the settings by hand
                box.values.insert (std::upper_bound (box.values.begin(), box.values.end(), box.value), box.value);
            box.onChange = [this, key] (int v) { app.setSessionOption (key, v); };
            addAndMakeVisible (box);
        }
        openLast.setToggleState (app.sessionOption ("openLastSession") != 0, juce::dontSendNotification);
        openLast.onClick = [this] { app.setSessionOption ("openLastSession", openLast.getToggleState() ? 1 : 0); };
        addAndMakeVisible (openLast);

        ffmpeg = findFfmpeg();

        apiToggle.setToggleState (app.remoteControlPort && app.remoteControlPort() > 0, juce::dontSendNotification);
        apiToggle.onClick = [this]
        {
            if (app.setRemoteControl)
                if (auto error = app.setRemoteControl (apiToggle.getToggleState()); error.isNotEmpty())
                    apiToggle.setToggleState (false, juce::dontSendNotification);
            repaint();
        };
        addAndMakeVisible (apiToggle);
    }

    void paint (juce::Graphics& g) override
    {
        card (g, lookCard, TRANS ("Look and language"), orange);
        write (g, TRANS ("Language"), languageBox.getBounds().withX (lookCard.getX() + 16).withWidth (120), 13.5f, ink);
        if (languageChanged)
            write (g, TRANS ("The language will change after the program is restarted."),
                   { languageBox.getRight() + 12, languageBox.getY(), lookCard.getRight() - languageBox.getRight() - 24, languageBox.getHeight() }, 12.0f, inkDim, false,
                   juce::Justification::centredLeft, 2);

        card (g, sessionCard, TRANS ("Sessions"), blue);
        const auto inner = sessionCard.reduced (16, 0);
        write (g, TRANS ("New sessions are created in"), inner.withY (sessionCard.getY() + 36).withHeight (18), 12.0f, inkDim);
        write (g, Project::sessionsRoot().getFullPathName(), { inner.getX(), change.getY(), inner.getWidth() - 120, change.getHeight() }, 13.5f, ink, true);
        for (int i = 0; i < 4; ++i)
            write (g, labels[i], { inner.getX(), choices[i].getY(), choices[i].getX() - inner.getX() - 8, choices[i].getHeight() }, 13.0f, ink, false,
                   juce::Justification::centredLeft, 2);

        card (g, extraCard, TRANS ("Extras"), teal);
        const bool ready = ffmpeg != juce::File();
        const int y = extraCard.getY() + 36;
        g.setColour (ready ? green : amber);
        g.fillEllipse ((float) extraCard.getX() + 17.0f, (float) y + 5.0f, 9.0f, 9.0f);
        write (g, ready ? TRANS ("MP3 export: ready (ffmpeg found at ") + ffmpeg.getFullPathName() + ")"
                        : TRANS ("MP3 export: ffmpeg is not installed (winget install Gyan.FFmpeg), WAV export works"),
               { extraCard.getX() + 34, y, extraCard.getWidth() - 48, 20 }, 13.0f, ink);
        const int port = app.remoteControlPort ? app.remoteControlPort() : 0;
        write (g, port > 0 ? TRANS ("Listening on 127.0.0.1:") + juce::String (port) + TRANS (" (the port and the secret are in api.json in the settings folder). Off again after Redwing restarts.")
                           : TRANS ("Lets tools such as Claude drive Redwing (local only). Off by default."),
               { extraCard.getX() + 16, apiToggle.getBottom() + 2, extraCard.getWidth() - 32, 32 }, 12.0f, inkDim, false, juce::Justification::topLeft, 2);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (12);
        lookCard = r.removeFromTop (196);
        r.removeFromTop (10);
        sessionCard = r.removeFromTop (290);
        r.removeFromTop (10);
        extraCard = r.removeFromTop (132);

        auto look = lookCard.reduced (14).withTrimmedTop (24);
        tiles.setBounds (look.removeFromTop (106));
        look.removeFromTop (6);
        languageBox.setBounds (look.removeFromTop (28).withTrimmedLeft (122).removeFromLeft (200));

        auto s = sessionCard.reduced (16, 0).withTrimmedTop (54);
        change.setBounds (s.removeFromTop (28).removeFromRight (110));
        s.removeFromTop (8);
        for (auto& box : choices)
        {
            box.setBounds (s.removeFromTop (28).removeFromRight (290));
            s.removeFromTop (6);
        }
        openLast.setBounds (s.removeFromTop (28));

        apiToggle.setBounds (extraCard.reduced (14, 0).withTrimmedTop (62).withHeight (28));
    }

private:
    struct SessionRow { const char* key; juce::String label; std::vector<int> values; };
    AppState& app;
    ThemeTiles tiles;
    Choices choices[4];
    juce::String labels[4];
    juce::ComboBox languageBox;
    juce::ToggleButton openLast { TRANS ("Open the last session at start") };
    juce::ToggleButton apiToggle { TRANS ("Remote control (API)") };
    juce::TextButton change { TRANS ("Change...") };
    juce::Rectangle<int> lookCard, sessionCard, extraCard;
    juce::File ffmpeg;
    bool languageChanged = false;
    std::shared_ptr<juce::FileChooser> chooser;
};

// The window: the sections down the left side, each with its icon and colour; the chosen page beside them
class OptionsContent : public juce::Component
{
public:
    explicit OptionsContent (AppState& a)
    {
        pages[0] = std::make_unique<AudioPage> (a);
        pages[1] = std::make_unique<PluginsPage> (a);
        pages[2] = std::make_unique<ShortcutsPage> (a);
        pages[3] = std::make_unique<GeneralPage> (a);
        for (auto& p : pages)
            addChildComponent (*p);
        setSize (sideWidth + 600, 690);
        show (0);
    }

    void show (int page)
    {
        current = juce::jlimit (0, 3, page);
        for (int i = 0; i < 4; ++i)
            pages[i]->setVisible (i == current);
        repaint();
    }

    void resized() override
    {
        for (auto& p : pages)
            p->setBounds (getLocalBounds().withTrimmedLeft (sideWidth));
    }

    void paint (juce::Graphics& g) override
    {
        body (g, getLocalBounds());
        const juce::String names[] { TRANS ("Audio and MIDI"), TRANS ("Plugins"), TRANS ("Shortcuts"), TRANS ("General") };
        for (int i = 0; i < 4; ++i)
        {
            const auto r = item (i).toFloat();
            const auto accent = colourOf (i);
            const bool on = i == current;
            if (on || i == hovered)
            {
                g.setColour (accent.withAlpha (on ? 0.2f : 0.09f));
                g.fillRoundedRectangle (r, 9.0f);
            }
            if (on)
            {
                g.setColour (accent);
                g.fillRoundedRectangle (r.getX(), r.getY() + 9.0f, 4.0f, r.getHeight() - 18.0f, 2.0f);
            }
            const auto badge = juce::Rectangle<float> (32.0f, 32.0f).withCentre ({ r.getX() + 30.0f, r.getCentreY() });
            g.setGradientFill (juce::ColourGradient::vertical (accent.brighter (0.2f), badge.getY(), accent.darker (0.12f), badge.getBottom()));
            g.fillRoundedRectangle (badge, 9.0f);
            icon (g, i, badge.getCentre());
            write (g, names[i], r.toNearestInt().withTrimmedLeft (54), 13.5f, on ? ink : inkDim, on, juce::Justification::centredLeft, 2);
        }
        const auto mark = juce::ImageCache::getFromMemory (dark ? BinaryData::markdark_png : BinaryData::marklight_png,
                                                           dark ? BinaryData::markdark_pngSize : BinaryData::marklight_pngSize);
        g.drawImage (mark, juce::Rectangle<float> (16.0f, (float) getHeight() - 62.0f, (float) sideWidth - 32.0f, 46.0f), juce::RectanglePlacement::centred);
    }

    void mouseMove (const juce::MouseEvent& e) override { hover (at (e.getPosition())); }
    void mouseExit (const juce::MouseEvent&) override { hover (-1); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (const int i = at (e.getPosition()); i >= 0)
            show (i);
    }

private:
    static constexpr int sideWidth = 190;

    static juce::Colour colourOf (int i)
    {
        const juce::Colour colours[] { orange, violet, teal, blue };
        return colours[i];
    }

    juce::Rectangle<int> item (int i) const { return { 10, 12 + i * 56, sideWidth - 16, 50 }; }

    int at (juce::Point<int> p) const
    {
        for (int i = 0; i < 4; ++i)
            if (item (i).contains (p))
                return i;
        return -1;
    }

    void hover (int i)
    {
        setMouseCursor (i >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        if (i != hovered)
        {
            hovered = i;
            repaint();
        }
    }

    // a speaker, a plug, a keyboard, two sliders
    static void icon (juce::Graphics& g, int i, juce::Point<float> c)
    {
        g.setColour (juce::Colours::white);
        juce::Path p;
        if (i == 0)
        {
            p.addRectangle (c.x - 8.0f, c.y - 3.5f, 4.0f, 7.0f);
            p.addTriangle (c.x - 5.0f, c.y, c.x + 2.0f, c.y - 8.0f, c.x + 2.0f, c.y + 8.0f);
            g.fillPath (p);
            juce::Path waves;
            waves.addCentredArc (c.x + 2.0f, c.y, 5.0f, 5.0f, 0.0f, 0.6f, 2.5f, true);
            waves.addCentredArc (c.x + 2.0f, c.y, 9.0f, 9.0f, 0.0f, 0.7f, 2.4f, true);
            g.strokePath (waves, juce::PathStrokeType (1.6f));
        }
        else if (i == 1)
        {
            g.fillRoundedRectangle (c.x - 6.0f, c.y - 3.0f, 12.0f, 8.0f, 3.0f);
            g.fillRect (c.x - 4.0f, c.y - 9.0f, 2.5f, 7.0f);
            g.fillRect (c.x + 1.5f, c.y - 9.0f, 2.5f, 7.0f);
            g.fillRect (c.x - 1.2f, c.y + 4.0f, 2.4f, 6.0f);
        }
        else if (i == 2)
        {
            g.drawRoundedRectangle (c.x - 10.0f, c.y - 6.5f, 20.0f, 13.0f, 3.0f, 1.6f);
            for (int k = 0; k < 4; ++k)
                g.fillRect (c.x - 7.0f + (float) k * 4.0f, c.y - 3.0f, 2.0f, 2.0f);
            g.fillRect (c.x - 5.0f, c.y + 1.5f, 10.0f, 2.0f);
        }
        else
            for (int k = 0; k < 3; ++k)
            {
                const float y = c.y - 6.0f + (float) k * 6.0f, x = c.x + (k == 1 ? 3.5f : -3.0f);
                g.fillRect (c.x - 9.0f, y - 0.8f, 18.0f, 1.6f);
                g.fillEllipse (x - 2.8f, y - 2.8f, 5.6f, 5.6f);
            }
    }

    std::unique_ptr<juce::Component> pages[4];
    int current = 0, hovered = -1;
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
        o.resizable = false;
        openWindow = o.launchAsync();
    }
    if (openWindow != nullptr)
    {
        if (auto* content = dynamic_cast<OptionsContent*> (openWindow->getContentComponent()))
            content->show ((int) page);
        openWindow->toFront (true);
    }
}
}
