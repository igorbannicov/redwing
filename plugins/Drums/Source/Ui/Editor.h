#pragma once

#include "Hud.h"
#include "../../../Shared/HostKey.h"
#include "../DrumsPlugin.h"
#include <map>
#include <memory>

class CControl;
class KitView;
class PiecePanel;
class MicStrip;
class GrooveGrid;
class MapList;
class AboutBox;
class SettingsBox;
class Knob;

// The whole window: background, section frames and captions (drawn by `content`, under the controls), all controls laid
// out at the base size 1240 x 800 on four pages (KIT, MIXER, GROOVES, MAP); `content` scales the lot to the window.
// Also the hub the controls talk to: parameters, the core, what kit is on screen.
class Editor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int baseWidth = 1240, baseHeight = 800;

    explicit Editor (DrumsPlugin&);
    ~Editor() override;

    DrumsPlugin& plug;
    DrumsCore& core;

    // Parameters: value in units / normalised; set = one complete change
    float value (int index) const { return plug.get (index); }
    float norm (int index) const  { return plug.param (index).getValue(); }
    int choice (int index) const  { return cx::roundInt (value (index)); }
    void set (int index, float v) { plug.set (index, v); }

    float scale() const { return (float) getWidth() / (float) baseWidth; }   // window size against the base size

    void showPage (int);
    int getPage() const { return page; }
    void showCategory (const std::string&);
    const std::string& getCategory() const { return category; }
    void showAbout();
    void showSettings();
    void showWindowSizeMenu (float x, float y);   // in base coordinates
    static void openKitsFolder();

    std::shared_ptr<const DrumKit> kit;   // the kit on screen (kept alive while shown)
    int kitGeneration = 0;                // counts kit changes, for controls that rebuild on a new kit

    void resized() override;
    void paint (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress& k) override { return forwardKeyToHost (k); }

    // The window's contents at the base size, scaled to the window: paints the background, takes right-clicks (window size menu)
    struct Content final : juce::Component
    {
        explicit Content (Editor& e) : owner (e) {}
        void paint (juce::Graphics& g) override { Canvas canvas (g); owner.drawBackground (canvas); }
        void mouseDown (const juce::MouseEvent& e) override { if (e.mods.isPopupMenu()) owner.showWindowSizeMenu (e.position.x, e.position.y); }
        Editor& owner;
    };

private:
    void layout();
    void refresh();                       // ~30 times a second: kit, glow, meters, status
    void timerCallback() override;
    void drawBackground (Canvas&);

    Content content { *this };
    juce::TooltipWindow tooltips { this, 400 };
    std::unique_ptr<juce::FileChooser> midiChooser;
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::map<CControl*, int> pageOf;      // controls not in here show on every page
    std::vector<std::pair<CControl*, std::string>> grooveButtons;   // with their style
    KitView* kitView = nullptr;
    PiecePanel* piecePanel = nullptr;
    std::vector<MicStrip*> strips;
    std::vector<std::vector<CControl*>> stripControls;   // per strip: the strip and its knobs, buttons, output
    GrooveGrid* grooveGrid = nullptr;
    MapList* mapList = nullptr;
    AboutBox* about = nullptr;
    SettingsBox* settings = nullptr;
    Knob* tempoKnob = nullptr;

    int page = 0, shownGroove = -1;
    std::string category;

    template <typename T, typename... Args>
    T& make (int onPage, Args&&... args)
    {
        auto* c = new T (std::forward<Args> (args)...);
        owned.emplace_back (c);
        content.addAndMakeVisible (c);
        if (onPage >= 0)
            pageOf[c] = onPage;
        return *c;
    }
};
