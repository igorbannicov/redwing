#include "PluginWindows.h"
#include "DockableWindow.h"
#include "PictureButton.h"
#include "PluginMenu.h"
#include "Theme.h"
#include <juce_gui_extra/juce_gui_extra.h>

namespace daw
{
using namespace theme;

namespace
{
constexpr int listW = 230, buttonsH = 34, minEditorH = 300;

juce::AudioProcessorEditor* makeEditor (juce::AudioPluginInstance& instance)
{
    auto* e = instance.hasEditor() ? instance.createEditorIfNeeded() : nullptr;
    return e != nullptr ? e : new juce::GenericAudioProcessorEditor (instance);
}
}

namespace
{
// A plugin draws in a system window of its own, and JUCE moves that window only when the editor changes size, not when
// something around it moves. In a panel everything around it moves: this keeps the plugin where its editor is
class NativeFollow : public juce::ComponentMovementWatcher
{
public:
    explicit NativeFollow (juce::Component& editor) : juce::ComponentMovementWatcher (&editor) { nudge (editor); }

    void componentMovedOrResized (bool, bool) override { follow(); }
    void componentVisibilityChanged() override { follow(); }
    void componentPeerChanged() override { follow(); }
    using juce::ComponentMovementWatcher::componentMovedOrResized;
    using juce::ComponentMovementWatcher::componentVisibilityChanged;

private:
    void follow()
    {
        if (auto* editor = getComponent())
            nudge (*editor);
    }

    static void nudge (juce::Component& c)
    {
#if JUCE_LINUX
        if (dynamic_cast<juce::XEmbedComponent*> (&c) != nullptr)
        {
            const auto b = c.getBounds();
            c.setBounds (b.translated (1, 0));   // there and back: it looks at where it is again
            c.setBounds (b);
        }
#endif
        for (auto* child : c.getChildren())
            nudge (*child);
    }
};
}

// One plugin's editor in a window of its own
class PluginWindows::Float : public DockableWindow
{
public:
    Float (PluginWindows& o, const juce::Uuid& track, const juce::Uuid& slot, juce::AudioPluginInstance& instance)
        : DockableWindow (instance.getName(), bodyTop, juce::DocumentWindow::closeButton | juce::DocumentWindow::minimiseButton),
          trackId (track), slotId (slot), owner (o), editor (makeEditor (instance))
    {
        onHeaderDrag = [this] (juce::Point<int> screen, bool released) { owner.headerDragged (screen, released, trackId, slotId); };
        setContentNonOwned (editor.get(), true);
        setResizable (editor->isResizable(), false);
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }

    ~Float() override { clearContentComponent(); }

    void closeButtonPressed() override
    {
        juce::MessageManager::callAsync ([&o = owner, slot = slotId]
        {
            std::erase_if (o.floats, [&] (auto& f) { return f->slotId == slot; });
        });
    }

    bool keyPressed (const juce::KeyPress& k) override { return owner.app.transportKey && owner.app.transportKey (k); }

    const juce::Uuid trackId, slotId;

private:
    PluginWindows& owner;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
};

class PluginWindows::Panel : public juce::Component,
                             public juce::DragAndDropContainer,   // rows are dragged to other tracks
                             public juce::DragAndDropTarget,
                             private juce::ListBoxModel,
                             private Project::Listener,
                             private juce::Timer
{
public:
    Panel (PluginWindows& o, const juce::Uuid& track) : owner (o), app (o.app), trackId (track)
    {
        list.setModel (this);
        list.setRowHeight (28);
        list.setColour (juce::ListBox::backgroundColourId, cardTop);
        list.setColour (juce::ListBox::outlineColourId, groove);
        list.setOutlineThickness (1);
        addAndMakeVisible (list);

        for (auto* b : { &addBtn, &removeBtn, &upBtn, &downBtn })
            addAndMakeVisible (*b);
        addBtn.onClick = [this] { pluginmenu::showAddMenu (app, trackId, &addBtn); };
        removeBtn.onClick = [this] { removePicked(); };
        upBtn.onClick = [this] { move (-1); };
        downBtn.onClick = [this] { move (1); };

        count = slotCount();
        list.updateContent();
        pick (slotAt (0));
        app.project.listeners.add (this);
        startTimer (300);
    }

    ~Panel() override
    {
        app.project.listeners.remove (this);
        editor.reset();   // before the plugin can go
    }

    std::function<void (int w, int h)> onWantsSize;

    std::function<void (int w, int h)> onWantsRoom;   // docked: the size at which the editor fits

    void yield (const juce::Uuid& slot)   // its editor goes elsewhere
    {
        if (slot != picked)
            return;
        editor.reset();
        repaint();
    }

    void release (const juce::Uuid& slot)
    {
        if (slot != picked)
            return;
        editor.reset();
        picked = {};
    }

    // A plugin dropped on the chain goes where it is dropped, elsewhere in the window to the end
    bool isInterestedInDragSource (const SourceDetails& d) override { return pluginmenu::isDrag (d.description); }
    void itemDropped (const SourceDetails& d) override
    {
        const auto p = list.getLocalPoint (this, d.localPosition);
        pluginmenu::drop (app, d.description, trackId, list.getLocalBounds().contains (p) ? list.getInsertionIndexForPosition (p.x, p.y) : -1);
    }

    juce::String title() const
    {
        auto* t = app.project.findTrack (trackId);
        return TRANS ("FX: ") + (t != nullptr ? t->name : juce::String());
    }

    void pick (const juce::Uuid& slot)
    {
        if (slot == picked && (editor != nullptr || slot.isNull()))
            return;
        picked = slot;
        editor.reset();
        const int row = rowOf (slot);
        picking = true;   // the list tells us about the selection we are making
        if (row >= 0)
            list.selectRow (row, false, true);
        else
            list.deselectAllRows();
        picking = false;
        ensureEditor();
        updateButtons();
        repaint();
    }

    void reportSize()
    {
        if (editor != nullptr && onWantsSize)
            onWantsSize (listW + editor->getWidth(), juce::jmax (minEditorH, editor->getHeight()));
        if (editor != nullptr && onWantsRoom)
            onWantsRoom (listW + editor->getWidth(), juce::jmax (minEditorH, editor->getHeight()));
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto left = r.removeFromLeft (listW);
        auto buttons = left.removeFromBottom (buttonsH).reduced (2, 4);
        list.setBounds (left.reduced (4, 4));
        for (auto* b : { &addBtn, &removeBtn, &upBtn, &downBtn })
        {
            b->setBounds (buttons.removeFromLeft (34).reduced (2, 0));
            buttons.removeFromLeft (2);
        }
        layoutEditor();
    }

    void lookAndFeelChanged() override
    {
        list.setColour (juce::ListBox::backgroundColourId, cardTop);
        list.setColour (juce::ListBox::outlineColourId, groove);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (bodyTop);
        if (editor == nullptr)
        {
            g.setColour (inkDim);
            g.setFont (font (14.0f));
            auto* t = app.project.findTrack (trackId);
            const auto text = t == nullptr || t->plugins.empty() ? TRANS ("No plugins yet: click Add")
                              : picked.isNull()                  ? TRANS ("Pick a plugin")
                              : app.engine->pluginFailed (picked) ? TRANS ("This plugin is missing")
                              : owner.heldElsewhere (picked) ? TRANS ("Open in another window or panel")
                                                                  : TRANS ("Loading...");
            g.drawText (text, editorArea(), juce::Justification::centred);
        }
        else if (! editor->isVisible())
        {
            g.setColour (inkDim);
            g.setFont (font (14.0f));
            g.drawFittedText (TRANS ("Make the panel bigger to see the plugin"), editorArea().reduced (8), juce::Justification::centred, 3);
        }
    }

private:
    // ListBoxModel
    int getNumRows() override
    {
        auto* t = app.project.findTrack (trackId);
        return t != nullptr ? (int) t->plugins.size() : 0;
    }

    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        auto* t = app.project.findTrack (trackId);
        if (t == nullptr || row >= (int) t->plugins.size())
            return;
        auto& s = t->plugins[(size_t) row];
        const bool missing = app.engine->pluginFailed (s.id);
        if (selected)
        {
            g.setColour (blue.withAlpha (0.2f));
            g.fillRect (0, 0, w, h);
        }
        const bool on = app.engine->isSlotOn (s) && ! missing;
        const float d = 12.0f, cy = (float) h * 0.5f;
        g.setColour (on ? green : red);
        g.fillEllipse (10.0f, cy - d * 0.5f, d, d);
        g.setColour (ink.withAlpha (0.35f));
        g.drawEllipse (10.0f, cy - d * 0.5f, d, d, 1.2f);
        g.setColour (on ? ink : inkDim);
        g.setFont (font (13.0f));
        g.drawFittedText (s.desc.name + (missing ? TRANS ("  (missing)") : ""), 30, 0, w - 36, h, juce::Justification::centredLeft, 1);
    }

    void listBoxItemClicked (int row, const juce::MouseEvent& e) override
    {
        auto* t = app.project.findTrack (trackId);
        if (t == nullptr || row < 0 || row >= (int) t->plugins.size())
            return;
        if (e.x < 28)   // the dot: bypass
        {
            app.engine->setBypassed (t->plugins[(size_t) row].id, app.engine->isSlotOn (t->plugins[(size_t) row]));
            list.repaint();
        }
    }

    void selectedRowsChanged (int row) override
    {
        if (auto id = slotAt (row); ! id.isNull() && ! picking)
            pick (id);
    }

    void listBoxItemDoubleClicked (int row, const juce::MouseEvent& e) override
    {
        const auto slot = slotAt (row);
        if (slot.isNull() || e.x < 28)
            return;
        pick (slot);
        if (! owner.heldElsewhere (slot))
            editor.reset();   // a plugin has one editor at a time
        owner.openFloat (trackId, slot);
        repaint();
    }

    juce::var getDragSourceDescription (const juce::SparseSet<int>& rows) override
    {
        const auto slot = slotAt (rows[0]);
        return slot.isNull() ? juce::var() : juce::var (pluginmenu::dragText (trackId, slot));
    }

    void deleteKeyPressed (int) override { removePicked(); }

    // Project::Listener
    void structureChanged() override { sync(); }

    void timerCallback() override
    {
        list.repaint();   // the switch may have been clicked in the plugin's own window
        if (editor == nullptr && ! picked.isNull())
        {
            ensureEditor();
            repaint();
        }
    }

    int slotCount() const
    {
        auto* t = app.project.findTrack (trackId);
        return t != nullptr ? (int) t->plugins.size() : 0;
    }

    juce::Uuid slotAt (int row) const
    {
        auto* t = app.project.findTrack (trackId);
        return t != nullptr && row >= 0 && row < (int) t->plugins.size() ? t->plugins[(size_t) row].id : juce::Uuid::null();
    }

    int rowOf (const juce::Uuid& slot) const
    {
        if (auto* t = app.project.findTrack (trackId))
            for (size_t i = 0; i < t->plugins.size(); ++i)
                if (t->plugins[i].id == slot)
                    return (int) i;
        return -1;
    }

    // The list changed (add, remove, move): follow the pick, or the newest plugin when one was added
    void sync()
    {
        const int now = slotCount();
        list.updateContent();
        const auto want = now > count ? slotAt (now - 1) : picked;
        count = now;
        if (rowOf (want) < 0)
        {
            editor.reset();
            picked = {};
            pick (slotAt (0));
        }
        else
        {
            const bool same = want == picked;
            pick (want);
            if (same)
                list.selectRow (rowOf (picked), false, false);
        }
        updateButtons();
        list.repaint();
        repaint();
    }

    void ensureEditor()
    {
        if (editor != nullptr || picked.isNull() || owner.heldElsewhere (picked))
            return;
        auto* instance = app.engine->getPluginInstance (picked);
        if (instance == nullptr)
            return;
        editor.reset (makeEditor (*instance));
        addAndMakeVisible (*editor);
        follower = std::make_unique<NativeFollow> (*editor);
        if (onWantsSize)
            onWantsSize (listW + editor->getWidth(), juce::jmax (minEditorH, editor->getHeight()));
        if (onWantsRoom)
            onWantsRoom (listW + editor->getWidth(), juce::jmax (minEditorH, editor->getHeight()));
        layoutEditor();
        repaint();
    }

    // Too narrow for the list and the editor side by side: the list goes on top
    juce::Rectangle<int> editorArea() const
    {
        return getLocalBounds().withTrimmedLeft (listW);
    }

    void layoutEditor()
    {
        if (editor == nullptr)
            return;
        const auto area = editorArea();
        if (editor->isResizable() && ! area.isEmpty())   // before the panel has a size it would squash the editor to nothing
            editor->setBounds (area);
        else
            editor->setTopLeftPosition (area.getX(), area.getY());
        // a plugin draws over whatever is around it: in a docked panel it is shown only when it fits
        editor->setVisible (! onWantsRoom || (editor->getWidth() <= area.getWidth() && editor->getHeight() <= area.getHeight()));
        repaint();
    }

    void updateButtons()
    {
        const bool any = rowOf (picked) >= 0;
        removeBtn.setEnabled (any);
        upBtn.setEnabled (any && rowOf (picked) > 0);
        downBtn.setEnabled (any && rowOf (picked) + 1 < slotCount());
    }

    void removePicked()
    {
        const auto slot = picked;
        if (rowOf (slot) < 0)
            return;
        editor.reset();   // the editor goes before its plugin
        std::erase_if (owner.floats, [&] (auto& f) { return f->slotId == slot; });
        picked = {};
        app.engine->removePlugin (trackId, slot);
        sync();
    }

    void move (int by)
    {
        auto* t = app.project.findTrack (trackId);
        const int i = rowOf (picked);
        if (t == nullptr || i < 0 || i + by < 0 || i + by >= (int) t->plugins.size())
            return;
        std::swap (t->plugins[(size_t) i], t->plugins[(size_t) (i + by)]);
        app.project.sendStructure();
    }

    PluginWindows& owner;
    AppState& app;
    juce::Uuid trackId, picked;
    int count = 0;
    bool picking = false;
    juce::ListBox list;
    PictureButton addBtn { PictureButton::add, TRANS ("Add") }, removeBtn { PictureButton::trash, TRANS ("Remove") },
               upBtn { PictureButton::up, TRANS ("Up") }, downBtn { PictureButton::down, TRANS ("Down") };
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    std::unique_ptr<NativeFollow> follower;   // after the editor: it goes first
};

class PluginWindows::Window : public DockableWindow
{
public:
    Window (PluginWindows& o, const juce::Uuid& track)
        : DockableWindow ({}, bodyTop, juce::DocumentWindow::closeButton | juce::DocumentWindow::minimiseButton),
          trackId (track), owner (o)
    {
        onHeaderDrag = [this] (juce::Point<int> screen, bool released) { owner.headerDragged (screen, released, trackId, {}); };
        auto* p = new Panel (o, track);
        panel = p;
        // Sized from the editor before any layout: a resizable editor would otherwise be squashed to a default size
        p->onWantsSize = [p] (int w, int h) { p->setSize (w, h); };
        p->reportSize();   // the editor was made before anyone listened
        tips = std::make_unique<juce::TooltipWindow> (p, 600);
        if (p->getWidth() == 0)
            p->setSize (listW + 480, minEditorH);
        setContentOwned (p, true);
        setResizable (true, false);
        p->onWantsSize = [this] (int w, int h) { setContentComponentSize (w, h); };
        setName (p->title());
        centreWithSize (getWidth(), getHeight());
        setVisible (true);
    }

    void closeButtonPressed() override
    {
        juce::MessageManager::callAsync ([this]
        {
            std::erase_if (owner.windows, [&] (auto& w) { return w.get() == this; });
        });
    }

    bool keyPressed (const juce::KeyPress& k) override { return owner.app.transportKey && owner.app.transportKey (k); }

    juce::Uuid trackId;
    Panel* panel = nullptr;

private:
    PluginWindows& owner;
    std::unique_ptr<juce::TooltipWindow> tips;   // the main window's does not reach here
};

// The chain of the selected track, in a panel. It exists only while the panel shows it
class PluginWindows::ChainView : public juce::Component,
                                 private juce::Timer
{
public:
    explicit ChainView (PluginWindows& o) : owner (o) {}

    std::unique_ptr<Panel> panel;
    juce::Uuid trackId;

    void show (const juce::Uuid& track)
    {
        trackId = track;
        seen = owner.app.selectedTrack;
        rebuild();
    }

    void drop() { panel.reset(); trackId = {}; }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (bodyTop);
        if (panel == nullptr)
        {
            g.setColour (inkDim);
            g.setFont (font (14.0f));
            g.drawFittedText (TRANS ("Select a track to see its plugins"), getLocalBounds().reduced (8), juce::Justification::centred, 3);
        }
    }

    void resized() override
    {
        if (panel != nullptr)
            panel->setBounds (getLocalBounds());
    }

    void visibilityChanged() override
    {
        if (isVisible())
        {
            if (owner.app.selectedTrack != seen)
            {
                seen = owner.app.selectedTrack;
                trackId = seen;
            }
            rebuild();
            startTimerHz (5);
        }
        else
        {
            panel.reset();
            stopTimer();
        }
    }

private:
    void timerCallback() override
    {
        if (owner.app.selectedTrack != seen)   // the view follows the selection
            show (owner.app.selectedTrack);
    }

    void rebuild()
    {
        panel.reset();
        if (owner.app.project.findTrack (trackId) == nullptr)
            trackId = owner.app.selectedTrack;
        if (! isVisible() || owner.app.project.findTrack (trackId) == nullptr)
            return repaint();
        std::erase_if (owner.windows, [this] (auto& w) { return w->trackId == trackId; });   // one place for one chain
        if (owner.wantsSize)
            owner.wantsSize (false, 0, 0);   // the chain shown before may have needed more
        panel = std::make_unique<Panel> (owner, trackId);
        panel->onWantsRoom = [this] (int w, int h) { if (owner.wantsSize) owner.wantsSize (false, w, h); };   // list and editor side by side
        addAndMakeVisible (*panel);
        resized();
        panel->reportSize();
    }

    PluginWindows& owner;
    juce::Uuid seen;
};

// One plugin kept in a panel
class PluginWindows::PluginView : public juce::Component,
                                  private juce::Timer
{
public:
    explicit PluginView (PluginWindows& o) : owner (o) { startTimer (300); }

    juce::Uuid trackId, slotId;

    void show (const juce::Uuid& track, const juce::Uuid& slot)
    {
        drop();
        trackId = track;
        slotId = slot;
        make();
    }

    void drop()
    {
        editor.reset();
        trackId = slotId = juce::Uuid::null();
        repaint();
    }

    void release() { editor.reset(); }
    bool shows (const juce::Uuid& slot) const { return editor != nullptr && slot == slotId; }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (bodyTop);
        if (editor == nullptr || ! editor->isVisible())
        {
            g.setColour (inkDim);
            g.setFont (font (14.0f));
            g.drawFittedText (slotId.isNull() ? TRANS ("Drag a plugin window here by its header")
                                              : TRANS ("Make the panel bigger to see the plugin"),
                              getLocalBounds().reduced (8), juce::Justification::centred, 3);
        }
    }

    void resized() override
    {
        if (editor == nullptr)
            return;
        if (editor->isResizable() && ! getLocalBounds().isEmpty())
            editor->setBounds (getLocalBounds());
        else
            editor->setTopLeftPosition (0, 0);
        editor->setVisible (editor->getWidth() <= getWidth() && editor->getHeight() <= getHeight());
        repaint();
    }

    void visibilityChanged() override
    {
        if (isVisible())
            make();
        else
            editor.reset();
    }

private:
    void timerCallback() override { make(); }   // the plugin may still be loading

    void make()
    {
        if (editor != nullptr || slotId.isNull() || ! isVisible())
            return;
        auto* instance = owner.app.engine->getPluginInstance (slotId);
        if (instance == nullptr)
            return;
        editor.reset (makeEditor (*instance));
        addAndMakeVisible (*editor);
        follower = std::make_unique<NativeFollow> (*editor);
        if (owner.wantsSize)
            owner.wantsSize (true, editor->getWidth(), editor->getHeight());
        resized();
    }

    PluginWindows& owner;
    std::unique_ptr<juce::AudioProcessorEditor> editor;
    std::unique_ptr<NativeFollow> follower;   // after the editor: it goes first
};

namespace
{
AppState* keyApp = nullptr;
}

// Plugins call this for keys their embedded window got (see plugins/Shared/HostKey.h)
#ifdef _WIN32
 #define REDWING_EXPORT __declspec (dllexport)
#else
 #define REDWING_EXPORT __attribute__ ((visibility ("default")))
#endif
extern "C" REDWING_EXPORT bool redwing_transport_key (int keyCode, int modifiers, unsigned int textChar)
{
    return keyApp != nullptr && keyApp->transportKey
        && keyApp->transportKey (juce::KeyPress (keyCode, juce::ModifierKeys (modifiers), (juce::juce_wchar) textChar));
}

PluginWindows::PluginWindows (AppState& a) : app (a)
{
    keyApp = &a;
    chain = std::make_unique<ChainView> (*this);
    pinned = std::make_unique<PluginView> (*this);
}

PluginWindows::~PluginWindows() { closeAll(); keyApp = nullptr; }

void PluginWindows::closeAll()
{
    floats.clear();
    windows.clear();
    chain->drop();
    pinned->drop();
}

juce::Component& PluginWindows::chainView() { return *chain; }
juce::Component& PluginWindows::pluginView() { return *pinned; }
bool PluginWindows::hasDockedPlugin() const { return ! pinned->slotId.isNull(); }
void PluginWindows::dockChain (const juce::Uuid& trackId) { chain->show (trackId); }

void PluginWindows::dockPlugin (const juce::Uuid& trackId, const juce::Uuid& slotId)
{
    std::erase_if (floats, [&] (auto& f) { return f->slotId == slotId; });
    for (auto& w : windows)
        w->panel->yield (slotId);
    if (chain->panel != nullptr)
        chain->panel->yield (slotId);
    pinned->show (trackId, slotId);
}

bool PluginWindows::heldElsewhere (const juce::Uuid& slotId) const
{
    return findFloat (slotId) != nullptr || pinned->shows (slotId);
}

void PluginWindows::headerDragged (juce::Point<int> screen, bool released, const juce::Uuid& trackId, const juce::Uuid& slotId)
{
    const int panel = dragOver ? dragOver (screen, released) : -1;
    if (! released || panel < 0)
        return;
    // later: the dragged window goes, and it is still handling the mouse
    juce::MessageManager::callAsync ([this, weak = std::weak_ptr<bool> (alive), panel, trackId, slotId]
    {
        if (weak.expired())
            return;
        const bool single = ! slotId.isNull();
        if (single)
            dockPlugin (trackId, slotId);
        else
            dockChain (trackId);
        if (docked)
            docked (panel, single);
    });
}

void PluginWindows::themeChanged()
{
    for (auto& w : windows)
    {
        w->setBackgroundColour (bodyTop);
        w->sendLookAndFeelChange();
    }
    for (auto& f : floats)
    {
        f->setBackgroundColour (bodyTop);
        f->sendLookAndFeelChange();
    }
}

PluginWindows::Float* PluginWindows::findFloat (const juce::Uuid& slotId) const
{
    for (auto& f : floats)
        if (f->slotId == slotId)
            return f.get();
    return nullptr;
}

void PluginWindows::openFloat (const juce::Uuid& trackId, const juce::Uuid& slotId)
{
    if (pinned->shows (slotId))
        return;   // already in sight, in its panel
    if (auto* f = findFloat (slotId))
        f->toFront (true);
    else if (auto* instance = app.engine->getPluginInstance (slotId))
        floats.push_back (std::make_unique<Float> (*this, trackId, slotId, *instance));
}

void PluginWindows::show (const juce::Uuid& trackId, const juce::Uuid& slotId)
{
    if (app.project.findTrack (trackId) == nullptr)
        return;
    if (chain->panel != nullptr && chain->trackId == trackId && chain->isShowing())
    {
        if (! slotId.isNull())
            chain->panel->pick (slotId);
        return;
    }
    for (auto& w : windows)
        if (w->trackId == trackId)
        {
            if (! slotId.isNull())
                w->panel->pick (slotId);
            w->toFront (true);
            return;
        }

    windows.push_back (std::make_unique<Window> (*this, trackId));
    if (! slotId.isNull())
        windows.back()->panel->pick (slotId);
}

void PluginWindows::release (const juce::Uuid& slotId)
{
    std::erase_if (floats, [&] (auto& f) { return f->slotId == slotId; });
    for (auto& w : windows)
        w->panel->release (slotId);
    if (chain->panel != nullptr)
        chain->panel->release (slotId);
    if (pinned->slotId == slotId)
        pinned->drop();
}

void PluginWindows::closeFor (const juce::Uuid& trackId)
{
    if (trackId.isNull())
    {
        closeAll();
        return;
    }
    std::erase_if (floats, [&] (auto& f) { return f->trackId == trackId; });
    std::erase_if (windows, [&] (auto& w) { return w->trackId == trackId; });
    if (chain->trackId == trackId)
        chain->drop();
    if (pinned->trackId == trackId)
        pinned->drop();
}
}
