#pragma once

#include "AppState.h"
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
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDown (const juce::MouseEvent&) override;

    // Returns false when the user cancels
    bool prepareToQuit();
    void openSession (const juce::File& f);   // asks about an unsaved session first
    void showOptions (int page = 0);
    // The remote control (see Api/Api.h): listens on 127.0.0.1 only; the port and the secret go to api.json in the settings folder
    void startApi (int port);

private:
    enum class Dock { mixer, roll, routing, hidden };

    class Divider : public juce::Component
    {
    public:
        explicit Divider (MainComponent& o) : owner (o) { setMouseCursor (juce::MouseCursor::UpDownResizeCursor); }
        void paint (juce::Graphics& g) override
        {
            g.setColour (theme::groove);
            g.fillRoundedRectangle (getLocalBounds().toFloat().withSizeKeepingCentre (60.0f, 4.0f), 2.0f);
        }
        void mouseDrag (const juce::MouseEvent& e) override { owner.setDockHeight (owner.getHeight() - e.getEventRelativeTo (&owner).y - 30); }

    private:
        MainComponent& owner;
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override {}
    void setDock (Dock);
    juce::Component& panelOf (Dock);
    Dock firstDocked() const;   // the first of mixer, roll, routing that is not in a window of its own, else hidden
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
    Divider divider { *this };
    juce::TextButton mixerTab { TRANS ("Mixer") }, rollTab { TRANS ("Piano roll") }, routingTab { TRANS ("Routing") }, hideTab { TRANS ("Hide") }, detachTab { TRANS ("Detach") };
    juce::TooltipWindow tooltips { this, 600 };
    std::shared_ptr<juce::FileChooser> chooser;

    Dock dock = Dock::mixer;
    int dockHeight = 240;
    std::unique_ptr<PanelWindow> floating[3];   // detached mixer, piano roll, routing: indexed by Dock
    std::unique_ptr<Api> api;   // last: it goes first, while the rest is still there
};
}
