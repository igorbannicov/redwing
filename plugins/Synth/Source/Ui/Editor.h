#pragma once

#include "Hud.h"
#include "../../../Shared/HostKey.h"
#include "../SynthPlugin.h"
#include "../ModMatrix.h"
#include <map>

// A key press for our own text fields and the editor's shortcuts
enum : int { kVK_RETURN = 13, kVK_ESCAPE = 27, kVK_BACK = 8, kVK_UP = 0x10001, kVK_DOWN = 0x10002, kVK_Z = 'Z', kVK_Y = 'Y' };
struct KeyPress
{
    int VK = 0;
    char utf8[8] {};
    bool C = false, A = false, S = false;
};

class CControl;
class Knob;
class ModChip;
class PresetBrowser;
class SaveDialog;
class ButtonRow;
class TextButton;
class Stepper;
class EnvGraph;
class TextField;
class DragGhost;

// The whole window: background, section frames and captions (drawn by `content`, under the controls), all controls laid
// out at the base size 1240 x 880 on four pages; `content` scales the lot to the window. Also the hub the controls talk
// to: parameters, undo, drag-and-drop of mod sources, keyboard focus.
class Editor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int baseWidth = 1240, baseHeight = 880;
    static constexpr int numPages = 4;

    explicit Editor (SynthPlugin&);
    ~Editor() override;

    SynthPlugin& plug;
    Model& model;
    Engine& engine;

    // Parameters: value in units / normalised; set = one complete change (an undo step once committed)
    float value (int index) const { return plug.get (index); }
    float norm (int index) const  { return plug.getNormalised (index); }
    int choice (int index) const  { return cx::roundInt (value (index)); }
    void set (int index, float v) { plug.set (index, Params::def (index).snap (v)); }

    // Undo steps are recorded when a control finishes a gesture (mouse up, wheel, menu choice, typed value, file)
    void commitUndo();
    void undo();
    void redo();
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }

    void showPage (int);
    int getPage() const { return page; }
    void toggleBrowser();
    void openSaveDialog();
    bool browserOpen() const;

    // Mod source dragged from the strip onto a knob
    void dragSourceMoved (int source, float x, float y);
    void dragSourceDropped (int source, float x, float y);
    int draggedSource() const { return dragSource; }
    float dragX = 0, dragY = 0;
    Knob* dropTarget = nullptr;

    // Text typed into our own fields (search, preset name)
    TextField* focus = nullptr;

    float scale() const { return (float) getWidth() / (float) baseWidth; }   // window size against the base size

    void resized() override;
    void paint (juce::Graphics&) override;
    bool keyPressed (const juce::KeyPress&) override;
    bool keyStateChanged (bool isKeyDown) override;

    // The window's contents at the base size, scaled to the window: paints the background, ends typing on a click
    struct Content final : juce::Component
    {
        explicit Content (Editor& e) : owner (e) {}
        void paint (juce::Graphics& g) override { Canvas canvas (g); owner.drawBackground (canvas); }
        void mouseDown (const juce::MouseEvent&) override { owner.focus = nullptr; owner.commitUndo(); }
        Editor& owner;
    };

private:
    void timerCallback() override;
    void drawBackground (Canvas&);
    bool typeKey (const KeyPress&);
    void releasePianoKeys();
    struct Section
    {
        std::string title;
        Box bounds;
        int page;
    };

    void layout();
    void restoreState (const Model::Snapshot&);

    Content content { *this };
    juce::TooltipWindow tooltips { this, 400 };
    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<Section> sections;
    std::vector<std::pair<CControl*, std::string>> comboLabels;   // captions drawn above the combo boxes
    std::map<std::string, CControl*> byId;
    std::map<CControl*, int> pageOf;   // controls not in here show on every page
    std::vector<Knob*> knobs;
    std::vector<ModChip*> modChips;
    Box modStripCaption;

    PresetBrowser* browser = nullptr;
    SaveDialog* saveDialog = nullptr;
    ButtonRow* pageTabs = nullptr, * abTabs = nullptr, * envTabs = nullptr;
    TextButton* undoButton = nullptr, * redoButton = nullptr, * abCopy = nullptr;
    Knob* envFaders[5] {};   // A, D, S, R, curve of the envelope picked by envTabs
    EnvGraph* envGraph = nullptr;
    Stepper* tempo = nullptr;
    DragGhost* ghost = nullptr;

    int page = 0, layoutPage = -1;
    int dragSource = -1;
    int qwertyBase = 72;            // notes for the computer keyboard: A = C5, as before
    bool qwertyDown[128] {};

    std::vector<Model::Snapshot> undoStack, redoStack;
    Model::Snapshot lastState;
    bool lastBrowserOpen = false;

    template <typename T, typename... Args>
    T& make (Args&&... args)
    {
        auto* c = new T (std::forward<Args> (args)...);
        owned.emplace_back (c);
        content.addAndMakeVisible (c);
        return *c;
    }

    friend class PresetBrowser;
};
