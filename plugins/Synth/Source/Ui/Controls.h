#pragma once

#include "Editor.h"

// What a mouse event carries (modifiers of the buttons and keys)
struct MouseMod { bool L = false, R = false, S = false, C = false, A = false; };

// One entry of a popup menu; tag is what comes back (any int, -1 included)
struct MenuItem
{
    std::string text;
    int tag = 0;
    bool checked = false, enabled = true, separator = false, title = false;
    std::vector<MenuItem> sub;   // a submenu when not empty
};

// Base of our controls: JUCE components that draw in their parent's coordinates (the editor's, 1240 x 880). No
// parameter binding: each control reads the parameters itself and polls them (pollTree, from the editor's timer), so
// host automation, presets and undo all show; mouse-up and wheel end an undo step, hover repaints. The component's
// bounds are the drawing area (mRECT), the clickable area is mTargetRECT.
class CControl : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit CControl (Editor& e) : ed (e) {}

    Rect mRECT, mTargetRECT;
    bool mMouseIsOver = false;

    void SetTargetAndDrawRECTs (const Rect& r)
    {
        mTargetRECT = mRECT = r;
        setBounds (mRECT.juce().getSmallestIntegerContainer());
    }
    const Rect& GetRECT() const { return mRECT; }

    virtual void Draw (Canvas&) = 0;
    virtual void OnMouseDown (float, float, const MouseMod&) {}
    virtual void OnMouseDrag (float, float, float, float, const MouseMod&) {}
    virtual void OnMouseOver (float, float, const MouseMod&)
    {
        const auto was = mMouseIsOver;
        mMouseIsOver = true;
        if (! was) SetDirty();
    }
    virtual void OnMouseOut() { mMouseIsOver = false; SetDirty(); }

    void Hide (bool hide) { setVisible (! hide); }
    bool IsHidden() const { return ! isVisible(); }
    void SetIgnoreMouse (bool ignore) { setInterceptsMouseClicks (! ignore, ! ignore); }
    void SetDirty (bool = false) { repaint(); }
    void SetTooltip (const char* t) { setTooltip (juce::String::fromUTF8 (tr (t))); }

    // Redraw what changed: called from the editor's timer for every control under `root`
    static void pollTree (juce::Component& root)
    {
        if (DarkMode::changed (&root))   // the host switched its theme
            root.repaint();
        for (auto* child : root.getChildren())
        {
            if (auto* c = dynamic_cast<CControl*> (child); c != nullptr && c->isVisible() && c->poll())
                c->repaint();
            pollTree (*child);   // NOSONAR: getChildren() holds no null pointers
        }
    }

    // JUCE asks hitTest even of a component that ignores the mouse, so SetIgnoreMouse is honoured here
    bool hitTest (int x, int y) override
    {
        bool self = true, children = true;
        getInterceptsMouseClicks (self, children);
        return self && mTargetRECT.Contains ((float) (x + getX()), (float) (y + getY()));
    }

    void paint (juce::Graphics& g) override
    {
        g.addTransform (juce::AffineTransform::translation (-(float) getX(), -(float) getY()));
        Canvas canvas (g);
        Draw (canvas);
    }

    void mouseEnter (const juce::MouseEvent& e) override { const auto p = parentPos (e); OnMouseOver (p.x, p.y, mods (e)); }
    void mouseMove (const juce::MouseEvent& e) override { const auto p = parentPos (e); OnMouseOver (p.x, p.y, mods (e)); }
    void mouseExit (const juce::MouseEvent&) override { OnMouseOut(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto p = parentPos (e);
        lastPos = p;
        ++clickId;   // cancels a click action that was waiting
        if (e.getNumberOfClicks() > 1)
            onDouble (p.x, p.y, mods (e));
        else
            OnMouseDown (p.x, p.y, mods (e));
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const auto p = parentPos (e);
        OnMouseDrag (p.x, p.y, p.x - lastPos.x, p.y - lastPos.y, mods (e));
        lastPos = p;
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        const auto p = parentPos (e);
        if (! e.mouseWasDraggedSinceMouseDown() && ! e.mods.isPopupMenu() && e.getNumberOfClicks() == 1)
            onClick();
        onUp (p.x, p.y, mods (e));
        ed.commitUndo();
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        const auto p = parentPos (e);
        onWheel (p.x, p.y, mods (e), wheel.deltaY * (256.0f / 120.0f));   // notches
        ed.commitUndo();
    }

    // Runs `act` for a click that didn't drag, once no double-click can follow
    void afterClick (std::function<void()> act)
    {
        const auto id = clickId;
        juce::Timer::callAfterDelay (juce::MouseEvent::getDoubleClickTimeout() + 40,
                                     [safe = juce::Component::SafePointer<CControl> (this), id, act = std::move (act)]
                                     {
                                         if (safe != nullptr && safe->clickId == id)
                                             act();
                                     });
    }

    // A text field over `r` (the parent's coordinates) with `text`; Return or leaving it ends it, Escape cancels
    virtual void OnTextEntryCompletion (const char* str) { (void) str; }
    void CreateTextEntry (const TextStyle& style, const Rect& r, const char* text)
    {
        if (getParentComponent() == nullptr)
            return;
        entry = std::make_unique<juce::TextEditor>();
        entry->setFont (style.font());
        entry->setColour (juce::TextEditor::textColourId, style.mFGColor.juce());
        entry->setColour (juce::TextEditor::backgroundColourId, Color (255, 255, 255, 255).juce());
        entry->setColour (juce::TextEditor::outlineColourId, Hud::accent.juce());
        entry->setIndents (6, 0);
        entry->setBorder ({});
        entry->setMultiLine (false);
        entry->setText (juce::String::fromUTF8 (text), false);
        entry->setBounds (r.juce().getSmallestIntegerContainer());
        entry->onReturnKey = [this] { endEntry (true); };
        entry->onEscapeKey = [this] { endEntry (false); };
        entry->onFocusLost = [this] { endEntry (true); };
        getParentComponent()->addAndMakeVisible (*entry);
        entry->grabKeyboardFocus();
        entry->selectAll();
    }

    // A menu at `at` (the parent's coordinates); picked gets the chosen item's tag
    void showMenu (const std::vector<MenuItem>& items, const Rect& at, std::function<void (int)> picked)
    {
        juce::PopupMenu menu;
        buildMenu (menu, items);
        const auto screen = getParentComponent()->localAreaToGlobal (at.juce().getSmallestIntegerContainer());
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (screen).withMinimumWidth ((int) std::max (0.0f, at.W() * ed.scale())),
                            [safe = juce::Component::SafePointer<juce::Component> (this), picked = std::move (picked)] (int result)
                            {
                                if (safe != nullptr && result > 0 && picked)
                                    picked (result - 2);
                            });
    }

    static void messageBox (const std::string& title, const std::string& text)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, juce::String::fromUTF8 (tr (title.c_str())), juce::String::fromUTF8 (tr (text.c_str())));
    }

    // Asks OK / Cancel; onOk runs on OK
    void askOkCancel (const std::string& title, const std::string& text, std::function<void()> onOk)
    {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, juce::String::fromUTF8 (tr (title.c_str())), juce::String::fromUTF8 (tr (text.c_str())),
                                            {}, {}, nullptr,
                                            juce::ModalCallbackFunction::create ([safe = juce::Component::SafePointer<juce::Component> (this), onOk = std::move (onOk)] (int result)
                                            {
                                                if (safe != nullptr && result != 0)
                                                    onOk();
                                            }));
    }

    // An Open dialog in `folder`; picked gets the chosen file
    void chooseFile (const fs::path& folder, const char* pattern, std::function<void (const fs::path&)> picked)
    {
        chooser = std::make_unique<juce::FileChooser> ("Synth", juce::File (juce::String (folder.wstring().c_str())), pattern);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                              [safe = juce::Component::SafePointer<juce::Component> (this), picked = std::move (picked)] (const juce::FileChooser& fc)
                              {
                                  if (safe != nullptr && fc.getResult() != juce::File())
                                      picked (cx::toPath (fc.getResult().getFullPathName().toStdString()));
                              });
    }

protected:
    virtual bool poll() { return false; }   // true: something it shows changed, draw again
    virtual void onClick() {}   // a single click without a drag, before onUp
    virtual void onUp (float, float, const MouseMod&) {}
    virtual void onWheel (float, float, const MouseMod&, float) {}
    virtual void onDouble (float, float, const MouseMod&) {}

    // Polling helper: true when the new state differs from what is drawn
    template <typename T>
    static bool changed (T& shown, const T& now)
    {
        if (shown == now)
            return false;
        shown = now;
        return true;
    }

    // At most `hz` times per second
    bool every (double hz)
    {
        const auto now = cx::millisHiRes();
        if (now - lastTick < 1000.0 / hz)
            return false;
        lastTick = now;
        return true;
    }

    Box box() const { return { mRECT.L, mRECT.T, mRECT.W(), mRECT.H() }; }

    Editor& ed;
    double lastTick = 0.0;

private:
    int clickId = 0;

    static void buildMenu (juce::PopupMenu& menu, const std::vector<MenuItem>& items)
    {
        for (const auto& i : items)
        {
            const auto text = juce::String::fromUTF8 (tr (i.text.c_str()));
            if (i.separator)
                menu.addSeparator();
            else if (i.title)
                menu.addSectionHeader (text);
            else if (! i.sub.empty())
            {
                juce::PopupMenu sub;
                buildMenu (sub, i.sub);
                menu.addSubMenu (text, sub, i.enabled);
            }
            else
                menu.addItem (i.tag + 2, text, i.enabled, i.checked);   // an id must be above 0
        }
    }

    juce::Point<float> parentPos (const juce::MouseEvent& e) const { return e.position + getPosition().toFloat(); }
    static MouseMod mods (const juce::MouseEvent& e)
    {
        return { e.mods.isLeftButtonDown(), e.mods.isRightButtonDown(), e.mods.isShiftDown(), e.mods.isCtrlDown(), e.mods.isAltDown() };
    }

    void endEntry (bool accept)
    {
        if (entry == nullptr)
            return;
        auto finished = std::move (entry);
        const auto str = finished->getText().toStdString();   // UTF-8
        juce::MessageManager::callAsync ([finished = std::make_shared<std::unique_ptr<juce::TextEditor>> (std::move (finished))] {});   // not deleted inside its own callback
        OnTextEntryCompletion (accept ? str.c_str() : nullptr);
    }

    juce::Point<float> lastPos;
    std::unique_ptr<juce::TextEditor> entry;
    std::unique_ptr<juce::FileChooser> chooser;
};

// One line of text typed into our own field (preset search, preset name); the editor routes keys to the focused one
class TextField
{
public:
    std::string text, placeholder;
    std::function<void()> onChange, onEnter, onEscape;

    bool key (const KeyPress& k)
    {
        if (k.VK == kVK_RETURN) { if (onEnter) onEnter(); return true; }
        if (k.VK == kVK_ESCAPE) { if (onEscape) onEscape(); return true; }
        if (k.VK == kVK_BACK)
        {
            while (! text.empty() && ((unsigned char) text.back() & 0xc0) == 0x80)   // whole UTF-8 character
                text.pop_back();
            if (! text.empty()) text.pop_back();
            if (onChange) onChange();
            return true;
        }
        if (k.C || k.A || (unsigned char) k.utf8[0] < 32 || k.utf8[0] == 127)
            return false;
        if (text.size() < 64)
        {
            text += k.utf8;
            if (onChange) onChange();
        }
        return true;
    }

    void draw (Canvas& g, const Rect& r, bool focused, float size = 15.0f) const
    {
        Hud::inset (g, r, 8.0f, focused);
        const auto inner = r.GetPadded (-8.0f, 0.0f, -8.0f, 0.0f);
        if (text.empty())
            Hud::drawText (g, Hud::font (size, false, Hud::dim, Align::Near), placeholder.c_str(), inner);
        else
            Hud::drawText (g, Hud::font (size, false, Hud::text, Align::Near), text.c_str(), inner);

        if (focused && std::fmod (cx::millisHiRes(), 1000.0) < 600.0)   // caret
        {
            Rect measured;
            const auto w = text.empty() ? 0.0f : g.MeasureText (Hud::font (size, false, Hud::text, Align::Near), text.c_str(), measured);
            const auto x = inner.L + w + 1.0f;
            g.FillRect (Hud::accent, Rect (x, r.MH() - size * 0.55f, x + 1.5f, r.MH() + size * 0.55f));
        }
    }
};

//==============================================================================
// Grid of mutually exclusive buttons (one row unless columns is given). Labels "saw", "square", "tri", "sine" are
// drawn as wave icons. With a parameter it shows and sets that choice; without one, onPick does the work.
class ButtonRow : public CControl
{
public:
    ButtonRow (Editor& e, std::vector<std::string> labelsToUse, int columns = 0, int paramIndex = -1)
        : CControl (e), labels (std::move (labelsToUse)), cols (columns > 0 ? columns : (int) labels.size()), param (paramIndex) {}

    std::function<void (int)> onPick;
    void setSelected (int i) { if (selected != i) { selected = i; SetDirty (false); } }
    int getSelected() const  { return selected; }

    void Draw (Canvas& g) override
    {
        const auto n = (int) labels.size();
        const auto cellW = mRECT.W() / (float) cols, cellH = mRECT.H() / (float) rows();

        Hud::drawPlate (g, mRECT.GetPadded (-0.5f), false, false);

        for (int i = 0; i < n; ++i)
        {
            const Rect cell (mRECT.L + (float) (i % cols) * cellW, mRECT.T + (float) (i / cols) * cellH,
                              mRECT.L + (float) (i % cols + 1) * cellW, mRECT.T + (float) (i / cols + 1) * cellH);
            if (i == selected)
                Hud::drawPlate (g, cell.GetPadded (-3.0f), false, false, true);

            const auto colour = i == selected ? Hud::text : SkinUi::plateDim (Hud::dim);
            if (Hud::isWave (labels[(size_t) i]))
                Hud::drawWave (g, cell.GetPadded (-cellW * 0.25f, -cellH * 0.28f, -cellW * 0.25f, -cellH * 0.28f), labels[(size_t) i], colour);
            else
                Hud::drawText (g, Hud::font (13.0f, true, colour), labels[(size_t) i].c_str(), cell);
        }
    }

    void OnMouseDown (float x, float y, const MouseMod&) override
    {
        const auto col = cx::clamp (0, cols - 1, (int) ((x - mRECT.L) * (float) cols / std::max (1.0f, mRECT.W())));
        const auto row = cx::clamp (0, rows() - 1, (int) ((y - mRECT.T) * (float) rows() / std::max (1.0f, mRECT.H())));
        const auto i = row * cols + col;
        if (i >= (int) labels.size())
            return;

        setSelected (i);
        if (param >= 0)
            ed.set (param, (float) i);
        if (onPick)
            onPick (i);
    }

protected:
    bool poll() override { return param >= 0 && changed (selected, ed.choice (param)); }

private:
    int rows() const { return ((int) labels.size() + cols - 1) / cols; }

    std::vector<std::string> labels;
    int cols;
    int param;
    int selected = 0;
};

// "Name / < value >" for integer parameters: click the left or right half, drag up / down, or use the mouse wheel
class Stepper : public CControl
{
public:
    Stepper (Editor& e, int paramIndex) : CControl (e), param (paramIndex) {}

    bool enabled = true;

    void Draw (Canvas& g) override
    {
        const auto opacity = enabled ? 1.0f : 0.55f;
        auto b = box();
        Hud::drawText (g, Hud::font (12.0f, true, Hud::mulAlpha (Hud::text, opacity)), Params::def (param).name.c_str(), b.removeFromTop (16).r());

        const auto plate = b.withSizeKeepingCentre (b.w - 6, 26).r();
        Hud::drawPlate (g, plate, mMouseIsOver && enabled, false, false, opacity);

        const auto arrows = Hud::font (14.0f, true, Hud::mulAlpha (Hud::accentText, opacity));
        Hud::drawText (g, arrows, "<", Rect (plate.L, plate.T, plate.L + 16, plate.B));
        Hud::drawText (g, arrows, ">", Rect (plate.R - 16, plate.T, plate.R, plate.B));
        const auto v = shown;
        const auto text = (v > 0 && Params::def (param).min < 0 ? "+" : "") + std::to_string (v);
        Hud::drawText (g, Hud::font (16.0f, true, Hud::mulAlpha (Hud::accentText, opacity)), text.c_str(), plate);
    }

    void OnMouseDown (float x, float y, const MouseMod&) override
    {
        if (! enabled) return;
        dragStart = shown;
        downY = y;
        dragging = false;
        nudge (x < mRECT.MW() ? -1 : 1);
    }

    // Dragging up / down changes the value by one per 4 pixels (handy for long ranges such as Tempo)
    void OnMouseDrag (float, float y, float, float, const MouseMod&) override
    {
        if (! enabled || (! dragging && std::abs (y - downY) < 4.0f))
            return;
        dragging = true;
        ed.set (param, (float) (dragStart - (int) ((y - downY) / 4.0f)));
    }

protected:
    void onWheel (float, float, const MouseMod&, float d) override { if (enabled) nudge (d > 0 ? 1 : -1); }
    bool poll() override { return changed (shown, ed.choice (param)) | changed (shownEnabled, enabled); }

private:
    void nudge (int delta) { ed.set (param, (float) (ed.choice (param) + delta)); }

    int param;
    int shown = 0, dragStart = 0;
    bool shownEnabled = true, dragging = false;
    float downY = 0.0f;
};

// Plain button with a caption
class TextButton : public CControl
{
public:
    TextButton (Editor& e, std::string caption) : CControl (e), text (std::move (caption)) {}

    std::function<void()> onClick;
    std::function<std::string()> caption;   // optional: text that changes
    bool enabled = true;
    float textSize = 15.0f;

    void Draw (Canvas& g) override
    {
        Hud::drawPlate (g, mRECT.GetPadded (-0.5f), mMouseIsOver && enabled, pressed);
        const auto colour = Hud::mulAlpha (Hud::text, enabled ? 1.0f : 0.55f);
        const auto font = Hud::font (textSize, false, colour);

        // "A -> B": the font has no arrow, so it is drawn between the two parts
        const std::string arrow = "\xe2\x86\x92";
        if (const auto at = text.find (arrow); at != std::string::npos)
        {
            Hud::drawText (g, font, cx::trim (text.substr (0, at)).c_str(), mRECT.GetFromLeft (mRECT.W() * 0.3f).GetTranslated (mRECT.W() * 0.05f, 0));
            Hud::drawArrow (g, mRECT.MW() - 7.0f, mRECT.MH(), mRECT.MW() + 7.0f, colour);
            Hud::drawText (g, font, cx::trim (text.substr (at + arrow.size())).c_str(), mRECT.GetFromRight (mRECT.W() * 0.3f).GetTranslated (-mRECT.W() * 0.05f, 0));
            return;
        }
        Hud::drawText (g, font, text.c_str(), mRECT);
    }

    void OnMouseDown (float, float, const MouseMod&) override { if (enabled) { pressed = true; SetDirty (false); } }

protected:
    void onUp (float x, float y, const MouseMod&) override
    {
        if (! pressed) return;
        pressed = false;
        SetDirty (false);
        if (enabled && mRECT.Contains (x, y) && onClick)
            onClick();
    }

    bool poll() override { return (caption && changed (text, caption())) | changed (shownEnabled, enabled); }

private:
    std::string text;
    bool pressed = false, shownEnabled = true;
};

// Fixed text
class Label : public CControl
{
public:
    Label (Editor& e, std::string s, float size, bool bold, Color c) : CControl (e), text (std::move (s)), font (Hud::font (size, bold, c))
    {
        SetIgnoreMouse (true);
    }
    void Draw (Canvas& g) override { Hud::drawText (g, font, text.c_str(), mRECT); }

private:
    std::string text;
    TextStyle font;
};

//==============================================================================
// A choice parameter as a box that opens a menu
class ChoiceBox : public CControl
{
public:
    ChoiceBox (Editor& e, int paramIndex) : CControl (e), param (paramIndex) {}

    void Draw (Canvas& g) override
    {
        drawBox (g, Params::def (param).text ((float) shown));
    }

    void OnMouseDown (float, float, const MouseMod&) override
    {
        std::vector<MenuItem> items;
        const auto& choices = Params::def (param).choices;
        for (size_t i = 0; i < choices.size(); ++i)
            items.push_back ({ choices[i], (int) i, (int) i == shown });
        showMenu (items, mRECT, [this] (int tag)
        {
            ed.set (param, (float) tag);
            ed.commitUndo();
        });
    }

protected:
    bool poll() override { return changed (shown, ed.choice (param)); }

    void drawBox (Canvas& g, const std::string& text)
    {
        Hud::drawPlate (g, mRECT.GetPadded (-0.5f), mMouseIsOver, false);
        Hud::drawText (g, Hud::font (15.0f, false, Hud::text, Align::Near), text.c_str(), mRECT.GetPadded (-8.0f, 0.0f, -24.0f, 0.0f));
        const auto ax = mRECT.R - 14.0f, ay = mRECT.MH();
        g.FillTriangle (Hud::accent, ax - 5.0f, ay - 2.5f, ax + 5.0f, ay - 2.5f, ax, ay + 3.5f);
    }

    int param;
    int shown = -1;
};

//==============================================================================
namespace ModUi
{
    inline Color colourFor (int source)
    {
        // LFO 1 cyan and LFO 2 accent, as on the LFO view
        static const Color colours[] { Hud::dim, Hud::cyan, Hud::accent, Hud::rgb (0xff2fbf6f), Hud::rgb (0xff8fc21f),
                                        Hud::rgb (0xffe0a800), Hud::rgb (0xfff07a1a), Hud::rgb (0xffe0406e),
                                        Hud::rgb (0xff4f6ee0), Hud::rgb (0xff8a96a8), Hud::rgb (0xff1fb8a0),
                                        Hud::rgb (0xff2fa0e0), Hud::rgb (0xff8a62e0), Hud::rgb (0xffe060b8),
                                        Hud::rgb (0xff4fbf80), Hud::rgb (0xffd0a830) };   // Mod Env, Timbre
        static_assert (std::size (colours) == numSources);
        return colours[cx::clamp (0, numSources - 1, source)];
    }
}

// Mod source on the strip above the keyboard: drag it onto a knob to modulate it
class ModChip : public CControl
{
public:
    ModChip (Editor& e, int s) : CControl (e), source (s)
    {
        tip = std::string ("Drag ") + modSourceNames[source] + " onto a knob to modulate it";
        SetTooltip (tip.c_str());
    }

    static void drawChip (Canvas& g, const Rect& bounds, int source, bool hover, float opacity = 1.0f, bool plate = true)
    {
        const auto r = bounds.GetPadded (-1.0f);
        if (plate)
            Hud::drawPlate (g, r, hover, false, false, opacity);
        // Short names: sixteen chips share the strip
        static const char* shortNames[] { "", "LFO 1", "LFO 2", "Filt Env", "Amp Env", "Velocity", "Wheel", "Pressure", "Key", "Random",
                                          "Macro 1", "Macro 2", "Macro 3", "Macro 4", "Mod Env", "Timbre" };
        static_assert (std::size (shortNames) == numSources);
        // The dot and the name are centred together, so short and long names have the same gaps
        const auto text = Hud::font (12.5f, true, Hud::mulAlpha (Hud::text, opacity), Align::Near);
        Rect measured;
        const auto textW = g.MeasureText (text, shortNames[source], measured);
        const auto dotGap = 10.0f;   // dot centre to the start of the name
        const auto x = r.MW() - (3.5f + dotGap + textW) * 0.5f;   // left edge of the dot
        g.FillCircle (Hud::mulAlpha (ModUi::colourFor (source), opacity), x + 3.5f, r.MH(), 3.5f);
        Hud::drawText (g, text, shortNames[source], Rect (x + 3.5f + dotGap, r.T, r.R, r.B));
    }

    // The chips share one panel, which the editor draws behind them
    void Draw (Canvas& g) override
    {
        // Hover: the key looks pressed into the panel (dark edge, shadow at the top, text one pixel lower)
        if (mMouseIsOver)
        {
            const auto r = mRECT.GetPadded (0.0f, -1.0f, 0.0f, -1.0f);   // from divider to divider
            g.FillRect (Hud::groove, r);
            Hud::fillGradient (g, r.GetPadded (-1.0f), 0.0f, Hud::rgb (0xffc2cad9), Hud::rgb (0xffe1e6ef));
        }
        drawChip (g, mRECT.GetTranslated (0.0f, mMouseIsOver ? 1.0f : 0.0f), source, false, 1.0f, false);
    }

    void OnMouseDown (float x, float y, const MouseMod&) override { downX = x; downY = y; dragging = false; }

    void OnMouseDrag (float x, float y, float, float, const MouseMod&) override
    {
        if (! dragging && std::hypot (x - downX, y - downY) < 4.0f)
            return;
        dragging = true;
        ed.dragSourceMoved (source, x, y);
    }

protected:
    void onUp (float x, float y, const MouseMod&) override
    {
        if (dragging)
            ed.dragSourceDropped (source, x, y);
        dragging = false;
    }

private:
    const int source;
    std::string tip;
    float downX = 0, downY = 0;
    bool dragging = false;
};

// The chip being dragged, under the mouse, above everything
class DragGhost : public CControl
{
public:
    explicit DragGhost (Editor& e) : CControl (e) { SetIgnoreMouse (true); }

    void Draw (Canvas& g) override
    {
        if (ed.draggedSource() > 0)
            ModChip::drawChip (g, Rect (ed.dragX - 50, ed.dragY - 13, ed.dragX + 50, ed.dragY + 13), ed.draggedSource(), true, 0.75f);
    }

protected:
    bool poll() override
    {
        return changed (shown, std::array<float, 3> { (float) ed.draggedSource(), ed.dragX, ed.dragY });
    }

private:
    std::array<float, 3> shown {};
};

//==============================================================================
// Labelled rotary knob, vertical fader or (unlabelled) horizontal slider with a value box.
// Click the value to type one. Right click: MIDI learn; a learned CC shows in the label, which turns accent-coloured
// while learning. Knobs that are matrix targets take mod sources dropped on them: each slot on a knob shows as a ring in
// the source's colour (from the knob's value by the slot's amount) and a dot beside it: drag the dot up/down for the
// amount (Shift: finer), double-click it to remove the slot.
class Knob : public CControl
{
public:
    enum Style { rotary, vertical, horizontal };

    Knob (Editor& e, int paramIndex, Style s = rotary) : CControl (e), style (s) { attachTo (paramIndex); }

    void attachTo (int paramIndex)   // re-point at another parameter (envelope tabs)
    {
        param = paramIndex;
        dest = style == rotary ? ModMatrix::destFor (param) : (int) dstOff;
        refreshMods();
        SetDirty (false);
    }

    int getDest() const { return dest; }
    int getParam() const { return param; }

    void Draw (Canvas& g) override
    {
        const auto& def = Params::def (param);
        const auto value = ed.value (param);
        const auto norm = ed.norm (param);

        if (style != horizontal)
        {
            const auto cc = ed.model.ccFor (param);
            const auto text = cc >= 0 ? def.name + " [" + std::to_string (cc) + "]" : def.name;
            Hud::drawText (g, Hud::font (12.0f, true, ed.model.learning == param ? Hud::accentText : Hud::text), text.c_str(), labelRect());
        }

        Hud::drawText (g, Hud::font (14.0f, false, Hud::accentText), def.text (value).c_str(), valueRect());

        const auto bipolar = def.min < 0.0f && def.max > 0.0f;
        const auto zero = bipolar ? def.toNormalised (0.0f) : 0.0f;

        if (style == rotary)
            drawRotary (g, norm, zero, bipolar);
        else
            drawLinear (g, sliderRect(), norm, zero, bipolar);
    }

    void OnMouseDown (float x, float y, const MouseMod& m) override
    {
        mode = none;
        if (m.R)
        {
            showLearnMenu();
            return;
        }

        if (const auto h = handleAt (x, y); h >= 0)
        {
            mode = handleDrag;
            dragSlot = links[(size_t) h].slot;
            dragValue = ed.value (Pid::modAmt (dragSlot));
            ed.plug.beginGesture (Pid::modAmt (dragSlot));
            return;
        }

        if (valueRect().Contains (x, y))
        {
            typeValue();
            return;
        }

        mode = drag;
        dragNorm = ed.norm (param);
        ed.plug.beginGesture (param);
    }

    void OnMouseDrag (float, float, float dX, float dY, const MouseMod& m) override
    {
        if (mode == handleDrag)
        {
            // 150 px for the full -1..+1 range, Shift 10 times finer
            dragValue = cx::clamp (-1.0f, 1.0f, dragValue - 2.0f * dY / (m.S ? 1500.0f : 150.0f));
            const auto index = Pid::modAmt (dragSlot);
            ed.plug.changeDuringGesture (index, Params::def (index).toNormalised (dragValue));
            refreshMods();
            return;
        }
        if (mode != drag)
            return;

        // Knobs: 250 px for the whole range; faders follow the mouse one to one; Shift: 10 times slower
        const auto fine = m.S ? 10.0f : 1.0f;
        float delta;
        if (style == rotary)          delta = (dX - dY) / (250.0f * fine);
        else if (style == vertical)   delta = -dY / (std::max (1.0f, trackLength()) * fine);
        else                          delta = dX / (std::max (1.0f, trackLength()) * fine);

        dragNorm = cx::clamp (0.0f, 1.0f, dragNorm + delta);
        ed.plug.changeDuringGesture (param, snapNorm (dragNorm));
        SetDirty (false);
    }

    void OnTextEntryCompletion (const char* str) override
    {
        if (str != nullptr && *str != 0)
            ed.set (param, Params::def (param).parse (str));
        ed.commitUndo();
    }

    void typeValue()
    {
        CreateTextEntry (Hud::font (14.0f, false, Hud::text), valueRect(), Params::def (param).text (ed.value (param)).c_str());
    }

    void OnMouseOver (float x, float y, const MouseMod& m) override
    {
        CControl::OnMouseOver (x, y, m);
        const auto h = handleAt (x, y);
        if (h != hoverHandle)
        {
            hoverHandle = h;
            if (h >= 0)
            {
                const auto& l = links[(size_t) h];
                tip = std::string (modSourceNames[l.source]) + ": " + (l.amount >= 0.0f ? "+" : "") + cx::fixed (l.amount, 2)
                    + "  (drag up/down for the amount, double-click to remove)";
                SetTooltip (tip.c_str());
            }
            else
                SetTooltip ("");
            SetDirty (false);
        }
    }

    void refreshMods()
    {
        std::vector<Link> now;
        if (dest != dstOff)
            for (int i = 0; i < numModSlots; ++i)
                if (ed.choice (Pid::modDst (i)) == dest && ed.choice (Pid::modSrc (i)) != srcOff)
                    now.push_back ({ i, ed.choice (Pid::modSrc (i)), ed.value (Pid::modAmt (i)) });
        if (now != links)
        {
            links = std::move (now);
            SetDirty (false);
        }
    }

protected:
    void onClick() override
    {
        if (mode == drag)
            afterClick ([this] { typeValue(); });
    }

    void onUp (float, float, const MouseMod&) override
    {
        if (mode == handleDrag)
            ed.plug.endGesture (Pid::modAmt (dragSlot));
        else if (mode == drag)
            ed.plug.endGesture (param);
        mode = none;
    }

    void onWheel (float x, float y, const MouseMod& m, float d) override
    {
        if (handleAt (x, y) >= 0)
            return;
        const auto n = cx::clamp (0.0f, 1.0f, ed.norm (param) + d * 0.03f * (m.S ? 0.1f : 1.0f));
        ed.plug.beginGesture (param);
        ed.plug.changeDuringGesture (param, snapNorm (n));
        ed.plug.endGesture (param);
    }

    void onDouble (float x, float y, const MouseMod&) override
    {
        if (const auto h = handleAt (x, y); h >= 0)
        {
            ModMatrix::clear (ed.plug, links[(size_t) h].slot);
            refreshMods();
            hoverHandle = -1;
            ed.commitUndo();
        }
    }

    bool poll() override
    {
        refreshMods();
        const auto live = ed.engine.getControllers().live (srcOff).has_value();
        const auto animate = (! links.empty() && live && every (30.0)) || (wasLive && ! live);
        wasLive = live;
        return animate | changed (shownNorm, ed.norm (param)) | changed (shownLearn, ed.model.learning == param)
             | changed (shownCc, ed.model.ccFor (param)) | changed (shownDrop, ed.dropTarget == this);
    }

private:
    struct Link
    {
        int slot, source;
        float amount;
        bool operator== (const Link& o) const { return slot == o.slot && source == o.source && amount == o.amount; }
        bool operator!= (const Link& o) const { return ! operator== (o); }
    };

    enum Mode { none, drag, handleDrag };

    // Integer and choice parameters move in whole steps
    float snapNorm (float n) const
    {
        const auto& def = Params::def (param);
        return def.kind == ParamDef::real ? n : def.toNormalised (def.fromNormalised (n));
    }

    Rect labelRect() const { return Rect (mRECT.L, mRECT.T, mRECT.R, mRECT.T + 16.0f); }

    Rect valueRect() const
    {
        if (style == horizontal)
            return Rect (mRECT.R - 64.0f, mRECT.T, mRECT.R, mRECT.B);
        return Rect (mRECT.L, mRECT.B - 18.0f, mRECT.R, mRECT.B);
    }

    Rect sliderRect() const
    {
        if (style == horizontal)
            return Rect (mRECT.L, mRECT.T, mRECT.R - 64.0f, mRECT.B);
        return Rect (mRECT.L, mRECT.T + 16.0f, mRECT.R, mRECT.B - 18.0f);
    }

    float trackLength() const
    {
        const auto s = sliderRect();
        return (style == vertical ? s.H() : s.W()) - 16.0f;
    }

    // Dial geometry: where the knob draws itself
    void dial (float& cxp, float& cyp, float& radius) const
    {
        const auto s = sliderRect();
        cxp = s.MW();
        cyp = s.MH();
        radius = std::min (s.W(), s.H()) / 2.0f - 2.0f;
    }

    static constexpr float startAngle = 1.2f * cx::pi, endAngle = 2.8f * cx::pi;   // clockwise from 12 o'clock, as before

    static void arc (Canvas& g, float cxp, float cyp, float r, float a1, float a2)
    {
        g.PathClear();
        g.PathArc (cxp, cyp, r, Hud::rad2deg (std::min (a1, a2)), Hud::rad2deg (std::max (a1, a2)));
    }

    // Knob: cyan tick scale, thin cyan inner ring with the value as an accent neon arc (from zero for bipolar ranges),
    // the photo knob inside. Mod slots as rings outside the scale.
    void drawRotary (Canvas& g, float norm, float zero, bool bipolar)
    {
        float cxp, cyp, radius;
        dial (cxp, cyp, radius);
        const auto angle = startAngle + norm * (endAngle - startAngle);

        if (ed.dropTarget == this)
            g.FillCircle (Hud::alpha (Hud::accent, 0.25f), cxp, cyp, radius + 3.0f);

        const auto skinned = SkinUi::rotary (g, cxp, cyp, radius, startAngle, endAngle, norm, bipolar, Hud::accent);
        for (int i = 0; i <= 20 && ! skinned; ++i)
        {
            const auto a = startAngle + (float) i / 20.0f * (endAngle - startAngle);
            const auto major = i % 5 == 0;
            const auto dx = std::sin (a), dy = -std::cos (a);
            g.FillCircle (Hud::alpha (Hud::dim, major ? 0.55f : 0.28f), cxp + dx * (radius - 0.5f), cyp + dy * (radius - 0.5f), major ? 1.5f : 1.0f);
        }

        const auto arcRadius = radius - 5.0f;
        if (! skinned)
        {
        arc (g, cxp, cyp, arcRadius, startAngle, endAngle);
        g.PathStroke (Paint (Hud::alpha (Hud::dim, 0.14f)), 2.5f);
        }

        const auto from = bipolar ? startAngle + zero * (endAngle - startAngle) : startAngle;
        if (! skinned && std::abs (angle - from) > 0.001f)
        {
            arc (g, cxp, cyp, arcRadius, from, angle);
            g.PathStroke (Paint (Hud::alpha (Hud::accent, 0.18f)), 7.0f);
            arc (g, cxp, cyp, arcRadius, from, angle);
            g.PathStroke (Paint (Hud::accent), 2.5f);
        }

        if (! skinned)
            Hud::dial (g, cxp, cyp, arcRadius - 5.0f, angle);

        // Mod rings and their dots
        auto ringRadius = radius + 3.5f;
        for (auto& link : links)
        {
            const auto to = cx::clamp (startAngle, endAngle, angle + link.amount * (endAngle - startAngle));
            const auto colour = ModUi::colourFor (link.source);
            if (std::abs (to - angle) > 0.001f)
            {
                StrokeOptions o;
                o.mCapOption = Cap::Round;
                arc (g, cxp, cyp, ringRadius, angle, to);
                g.PathStroke (Paint (Hud::alpha (colour, 0.25f)), 5.0f);
                arc (g, cxp, cyp, ringRadius, angle, to);
                g.PathStroke (Paint (colour), 2.0f, o);
            }

            // Where the source has it right now (newest voice): a bright dot on the ring
            if (const auto now = ed.engine.getControllers().live (link.source))
            {
                const auto at = cx::clamp (startAngle, endAngle, angle + link.amount * *now * (endAngle - startAngle));
                const auto px = cxp + std::sin (at) * ringRadius, py = cyp - std::cos (at) * ringRadius;
                g.FillCircle (Hud::alpha (colour, 0.35f), px, py, 4.5f);
                g.FillCircle (Hud::white, px, py, 2.0f);
            }
            ringRadius += 3.5f;
        }

        for (size_t i = 0; i < links.size(); ++i)
        {
            const auto r = handleRect ((int) i).GetPadded (-1.5f);
            g.FillEllipse (Hud::background, r);
            const auto inset = (int) i == hoverHandle || (mode == handleDrag && dragSlot == links[i].slot) ? 0.5f : 2.0f;
            g.FillEllipse (ModUi::colourFor (links[i].source), r.GetPadded (-inset));
        }
    }

    // Fader (vertical) or matrix amount (horizontal): thin cyan guide with ticks, neon bar from zero (bipolar)
    // or from the start, chamfered thumb plate
    void drawLinear (Canvas& g, const Rect& s, float norm, float zero, bool bipolar)
    {
        const auto vertical = style == Knob::vertical;
        const auto centre = vertical ? s.MW() : s.MH();
        const auto from0 = vertical ? s.B - 8.0f : s.L + 8.0f, to0 = vertical ? s.T + 8.0f : s.R - 8.0f;
        auto at = [&] (float n) { return from0 + (to0 - from0) * n; };
        const auto pos = at (norm);

        if (SkinUi::fader (g, s, pos, vertical))
            return;
        Hud::inset (g, vertical ? Rect (s.MW() - 3.0f, s.T, s.MW() + 3.0f, s.B) : Rect (s.L, s.MH() - 3.0f, s.R, s.MH() + 3.0f), 3.0f);
        for (int i = 0; i <= 8; ++i)
        {
            const auto major = i % 4 == 0;
            const auto len = major ? 11.0f : 6.0f;
            const auto p = std::floor (at ((float) i / 8.0f));
            const auto c = Hud::alpha (Hud::dim, major ? 0.5f : 0.25f);
            if (vertical) { g.FillRect (c, Rect (centre - len - 4.0f, p, centre - 6.0f, p + 1.0f)); g.FillRect (c, Rect (centre + 6.0f, p, centre + len + 4.0f, p + 1.0f)); }
            else          { g.FillRect (c, Rect (p, centre - len - 4.0f, p + 1.0f, centre - 6.0f)); g.FillRect (c, Rect (p, centre + 6.0f, p + 1.0f, centre + len + 4.0f)); }
        }

        const auto from = bipolar ? at (zero) : (vertical ? s.B : s.L);
        const auto lo = std::min (from, pos), hi = std::max (from, pos);
        const auto fill = vertical ? Rect (centre - 2.0f, lo, centre + 2.0f, hi) : Rect (lo, centre - 2.0f, hi, centre + 2.0f);
        g.FillRect (Hud::alpha (Hud::accent, 0.25f), vertical ? fill.GetPadded (2.0f, 0.0f, 2.0f, 0.0f) : fill.GetPadded (0.0f, 2.0f, 0.0f, 2.0f));
        g.FillRect (Hud::accent, fill);

        const auto thumb = vertical ? Rect (centre - 15.0f, pos - 7.0f, centre + 15.0f, pos + 7.0f)
                                    : Rect (pos - 7.0f, centre - 12.0f, pos + 7.0f, centre + 12.0f);
        Hud::drawPlate (g, thumb, mMouseIsOver, mode == drag);
        g.FillRect (Hud::accent, vertical ? Rect (centre - 9.0f, pos - 1.0f, centre + 9.0f, pos + 1.0f)
                                               : Rect (pos - 1.0f, centre - 7.0f, pos + 1.0f, centre + 7.0f));
    }

    Rect handleRect (int i) const
    {
        float cxp, cyp, radius;
        dial (cxp, cyp, radius);
        const auto top = std::round (cyp - radius - 2.0f);
        return Rect (mRECT.R - 12.0f, top + (float) i * 13.0f, mRECT.R, top + (float) i * 13.0f + 12.0f);
    }

    int handleAt (float x, float y) const
    {
        if (style != rotary)
            return -1;
        for (size_t i = 0; i < links.size(); ++i)
            if (handleRect ((int) i).Contains (x, y))
                return (int) i;
        return -1;
    }

    void showLearnMenu()
    {
        const auto learning = ed.model.learning == param;
        const auto cc = ed.model.ccFor (param);
        std::vector<MenuItem> items;
        items.push_back ({ Params::def (param).name, 0, false, true, false, true });
        items.push_back ({ learning ? "Cancel MIDI Learn" : "MIDI Learn (move a controller)", 1 });
        if (cc >= 0)
            items.push_back ({ "Forget CC " + std::to_string (cc), 2 });
        showMenu (items, sliderRect(), [this] (int tag)
        {
            if (tag == 1)
                ed.model.learning = ed.model.learning == param ? -1 : param;
            if (tag == 2)
                ed.model.forgetCc (param);
            SetDirty (false);
        });
    }

    Style style;
    int param = 0, dest = 0;
    std::vector<Link> links;
    std::string tip;
    Mode mode = none;
    float dragNorm = 0.0f, dragValue = 0.0f;
    int dragSlot = 0, hoverHandle = -1;
    float shownNorm = -1.0f;
    int shownCc = -1;
    bool shownLearn = false, shownDrop = false, wasLive = false;
};
