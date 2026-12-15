#pragma once

#include "AppState.h"
#include "PictureButton.h"
#include "KeyboardPanel.h"
#include "Mixer.h"
#include "PianoRoll.h"
#include "PluginWindows.h"
#include "RoutingView.h"
#include "Theme.h"
#include "Timeline.h"
#include "TransportBar.h"

namespace daw
{
class Api;
class PanelWindow;

class MainComponent : public juce::Component,
                      public juce::DragAndDropContainer,
                      public juce::MenuBarModel,
                      private juce::ChangeListener,
                      private juce::Timer
{
public:
    MainComponent();
    ~MainComponent() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void paintOverChildren (juce::Graphics&) override;   // where a dragged window would go
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDown (const juce::MouseEvent&) override;

    // Returns false when the user cancels
    bool prepareToQuit();
    void openSession (const juce::File& f);   // asks about an unsaved session first
    void showOptions (int page = 0);
    // The remote control (see Api/Api.h): listens on 127.0.0.1 only; the port and the secret go to api.json in the settings folder
    void startApi (int port);

private:
    enum class Dock { mixer, roll, routing, keyboard, chain, plugin, hidden };   // the views a panel can hold
    static constexpr int viewCount = (int) Dock::hidden;

    // The edge a panel is sized by
    class Divider : public juce::Component
    {
    public:
        explicit Divider (std::function<void (juce::Point<int>)> dragged) : onDrag (std::move (dragged))
        {
            setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        }
        void paint (juce::Graphics& g) override
        {
            g.setColour (theme::groove);
            g.fillRoundedRectangle (getLocalBounds().toFloat().withSizeKeepingCentre (60.0f, 4.0f), 2.0f);
        }
        void mouseDrag (const juce::MouseEvent& e) override { onDrag (e.getEventRelativeTo (getParentComponent()).getPosition()); }

    private:
        std::function<void (juce::Point<int>)> onDrag;
    };

    // The small button on the menu line that opens and closes a panel: a window with that part filled
    struct PanelIcon : juce::Button
    {
        enum Where { bottom, window };
        explicit PanelIcon (Where w) : juce::Button ({}), where (w) {}
        void paintButton (juce::Graphics& g, bool over, bool) override
        {
            const auto r = getLocalBounds().toFloat().withSizeKeepingCentre (18.0f, 14.0f);
            g.setColour (over ? theme::ink : theme::inkDim);
            g.drawRoundedRectangle (r, 2.0f, 1.4f);
            g.setColour (getToggleState() ? theme::orange : over ? theme::ink : theme::inkDim);
            auto in = r.reduced (2.0f);
            if (where == window)
                g.drawRoundedRectangle (in.withTrimmedLeft (6.0f).withTrimmedBottom (3.0f), 1.0f, 1.4f);
            else
            {
                const auto part = in.removeFromBottom (4.0f);
                if (getToggleState())
                    g.fillRect (part);
                else
                    g.drawRect (part, 1.0f);
            }
        }
        const Where where;
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override {}
    void setDock (Dock);             // the bottom panel
    static bool single (Dock d) { return d == Dock::chain || d == Dock::plugin; }   // a plugin has one editor only
    void applyPanels();
    int panelUnder (juce::Point<int> screen, bool released);   // 2: the bottom panel, -1: none
    void putIn (Dock);                                         // a window dropped on the bottom panel
    void fitPlugin (Dock, int height);                         // the height a plugin view needs
    // What a plugin view asked for. The panel is shown at least that high until the user drags the edge; the height the
    // user gave the panel stays as it was for the other views
    int wanted[2] {};                                          // of the chain and the pinned plugin
    int roomFor (Dock d) const { return single (d) ? wanted[(int) d - (int) Dock::chain] : 0; }
    void userSized (Dock d) { if (single (d)) wanted[(int) d - (int) Dock::chain] = 0; }
    int shownDockHeight() const;
    void restorePanels();
    juce::String viewName (Dock) const;
    juce::Component& panelOf (Dock);
    Dock firstDocked() const;   // the first view that is not in a window of its own, else hidden
    void detach (Dock);         // the panel goes to a window of its own (or that window comes forward)
    void dockBack (Dock);
    void setDockHeight (int);
    // MenuBarModel: File, Edit, View, Transport, Help
    juce::StringArray getMenuBarNames() override { return { TRANS ("File"), TRANS ("Edit"), TRANS ("View"), TRANS ("Transport"), TRANS ("Help") }; }
    juce::PopupMenu getMenuForIndex (int, const juce::String&) override;
    void menuItemSelected (int id, int menuIndex) override;
    void openSessionDialog();
    void restoreBackupDialog();
    void savePackageDialog();
    void renameSessionDialog();
    void saveAsDialog (std::function<void()> then = {});
    // Runs then at once, or, when the open session was never saved, after the user saved or discarded it (not on Cancel)
    void leaveSession (std::function<void()> then);
    void toggleRecord();
    void togglePlayStop();
    void showAddMenu (const juce::PopupMenu::Options&, double pasteAt = -1.0);   // pasteAt >= 0 adds TRANS ("Paste here")
    void importFiles();
    juce::StringArray recentFiles;           // the recent sessions the menu showed last
    juce::Array<juce::File> templateFiles;   // the track templates the menu showed last
    void renderMix (const juce::Uuid& region = {});   // the render options, then the file
    void addTrack();
    void addDrumKit();

    AppState app;
    SoftLookAndFeel laf;
    void setThemeMode (theme::Mode);   // saved; with Mode::system the look follows the desktop while Redwing runs
    void applyDark (bool on);
    void timerCallback() override;     // follows the desktop's theme
    // "Who is humming?": the piece is what played while the key was held
    void whoHums();
    void whoHumsReleased();
    struct KeyWatch : juce::Timer
    {
        std::function<void()> tick;
        void timerCallback() override { tick(); }
    } humWatch;
    int humKey = 0;
    double humFrom = 0.0;
    juce::MenuBarComponent menuBar { this };
    TransportBar transport;
    TimelineView timeline;
    MixerView mixer;
    PianoRoll roll;
    RoutingView routing;
    PluginWindows plugins;
    KeyboardPanel keyboard;
    Divider divider { [this] (juce::Point<int> p) { setDockHeight (getHeight() - p.y - 30); } };
    std::unique_ptr<PictureButton> tabs[viewCount];   // the views of the bottom panel
    PanelIcon bottomIcon { PanelIcon::bottom }, detachIcon { PanelIcon::window };
    juce::Rectangle<int> bottomDrop, dropArea;
    juce::TooltipWindow tooltips { this, 600 };
    std::shared_ptr<juce::FileChooser> chooser;

    Dock dock = Dock::mixer;
    int dockHeight = 240;
    std::unique_ptr<PanelWindow> floating[viewCount];   // detached views, indexed by Dock
    std::unique_ptr<Api> api;   // last: it goes first, while the rest is still there
};
}
