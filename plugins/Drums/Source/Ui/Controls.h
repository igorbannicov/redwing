#pragma once

#include "Editor.h"

// What a mouse event carries (modifiers of the buttons and keys)
struct MouseMod { bool L = false, R = false, S = false, C = false, A = false; };

// One entry of a popup menu; tag is what comes back (any int, -1 included)
struct MenuItem
{
    std::string text;
    int tag = 0;
    bool checked = false, enabled = true, separator = false;
};

// Base of our controls: JUCE components that draw in their parent's coordinates (the editor's, 1240 x 800). No
// parameter binding: each control reads the parameters itself and polls them (pollTree, from the editor's timer),
// so host automation and restored sessions show. The component's bounds are the drawing area (mRECT), the clickable
// area is mTargetRECT.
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

    virtual void Draw (Canvas&) = 0;
    virtual void OnMouseDown (float, float, const MouseMod&) {}
    virtual void OnMouseUp (float, float, const MouseMod&) {}
    virtual void OnMouseDrag (float, float, float, float, const MouseMod&) {}
    virtual void OnMouseDblClick (float x, float y, const MouseMod& m) { OnMouseDown (x, y, m); }
    virtual void OnClick() {}   // a single click without a drag, before OnMouseUp
    virtual void OnMouseWheel (float, float, const MouseMod&, float) {}
    virtual void OnMouseOver (float, float, const MouseMod&) { mMouseIsOver = true; repaint(); }
    virtual void OnMouseOut() { mMouseIsOver = false; repaint(); }

    void Hide (bool hide) { setVisible (! hide); }
    void SetIgnoreMouse (bool ignore) { setInterceptsMouseClicks (! ignore, ! ignore); }
    void SetDirty (bool = false) { repaint(); }
    void setTip (std::string t) { tip = std::move (t); setTooltip (juce::String::fromUTF8 (tip.c_str())); }

    // Redraw what changed: called from the editor's timer for every control under `root`
    static void pollTree (juce::Component& root)
    {
        if (DarkMode::changed (&root))   // the host switched its theme
            root.repaint();
        for (auto* child : root.getChildren())
        {
            if (auto* c = dynamic_cast<CControl*> (child); c != nullptr && c->isVisible() && c->poll())
                c->repaint();
            pollTree (*child);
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
            OnMouseDblClick (p.x, p.y, mods (e));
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
            OnClick();
        OnMouseUp (p.x, p.y, mods (e));
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
    {
        const auto p = parentPos (e);
        OnMouseWheel (p.x, p.y, mods (e), wheel.deltaY * (256.0f / 120.0f));   // notches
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
        for (const auto& i : items)
            if (i.separator)
                menu.addSeparator();
            else
                menu.addItem (i.tag + 2, juce::String::fromUTF8 (i.text.c_str()), i.enabled, i.checked);   // an id must be above 0
        const auto screen = getParentComponent()->localAreaToGlobal (at.juce().getSmallestIntegerContainer());
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (screen).withMinimumWidth ((int) std::max (0.0f, at.W() * ed.scale())),
                            [safe = juce::Component::SafePointer<juce::Component> (this), picked = std::move (picked)] (int result)
                            {
                                if (safe != nullptr && result > 0 && picked)
                                    picked (result - 2);
                            });
    }

protected:
    virtual bool poll() { return false; }   // true: something it shows changed, draw again

    // Polling helper: true when the new state differs from what is drawn
    template <typename T>
    static bool changed (T& shown, const T& now)
    {
        if (shown == now)
            return false;
        shown = now;
        return true;
    }

    Box box() const { return { mRECT.L, mRECT.T, mRECT.W(), mRECT.H() }; }

    Editor& ed;
    std::string tip;

private:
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
    int clickId = 0;
};

// Plain button with a caption. `lit`: shown selected (tabs, the chosen groove); `caption`: text that changes.
class TextButton : public CControl
{
public:
    TextButton (Editor& e, std::string caption) : CControl (e), text (std::move (caption)) {}

    std::function<void (const MouseMod&)> onClick;
    std::function<bool()> lit;
    std::function<std::string()> caption;
    bool enabled = true;

    void Draw (Canvas& g) override
    {
        Hud::drawPlate (g, mRECT.GetPadded (-0.5f), mMouseIsOver && enabled, pressed, shownLit);
        const auto size = mRECT.H() < 26.0f ? 13.0f : 15.0f;
        Hud::drawText (g, Hud::font (size, false, Hud::mulAlpha (Hud::text, enabled ? 1.0f : 0.55f)), text.c_str(),
                       mRECT.W() < 40.0f ? mRECT : mRECT.GetPadded (-4.0f, 0.0f, -4.0f, 0.0f));
    }

    void OnMouseDown (float, float, const MouseMod&) override { if (enabled) { pressed = true; SetDirty (false); } }

    void OnMouseUp (float x, float y, const MouseMod& m) override
    {
        if (! pressed) return;
        pressed = false;
        SetDirty (false);
        if (enabled && mRECT.Contains (x, y) && onClick)
            onClick (m);
    }

protected:
    bool poll() override
    {
        return (caption && changed (text, caption())) | (lit && changed (shownLit, lit())) | changed (shownEnabled, enabled);
    }

private:
    std::string text;
    bool pressed = false, shownLit = false, shownEnabled = true;
};

// On/off parameter as a button (lit when on), e.g. mute, solo, phase, Play
class ToggleButton : public TextButton
{
public:
    ToggleButton (Editor& e, int paramIndex, std::string offText, std::string onText = {})
        : TextButton (e, offText), param (paramIndex)
    {
        lit = [this] { return ed.value (param) > 0.5f; };
        if (! onText.empty())
            caption = [this, offText, onText] { return ed.value (param) > 0.5f ? onText : offText; };
        onClick = [this] (const MouseMod&) { ed.set (param, ed.value (param) > 0.5f ? 0.0f : 1.0f); };
    }

private:
    int param;
};

// A choice as a box that opens a menu: a parameter (`items` = its choices unless given) or anything (`selected`, `onPick`)
class ChoiceBox : public CControl
{
public:
    ChoiceBox (Editor& e, int paramIndex = -1, std::vector<std::string> names = {})
        : CControl (e), param (paramIndex), items (names.empty() && paramIndex >= 0 ? Params::def (paramIndex).choices : std::move (names))
    {
        if (param >= 0)
        {
            selected = [this] { return ed.choice (param); };
            onPick = [this] (int i) { ed.set (param, (float) i); };
        }
    }

    std::vector<std::string> items;
    std::vector<int> disabled;               // items shown but not choosable ("Custom")
    std::function<int()> selected;
    std::function<void (int)> onPick;

    void Draw (Canvas& g) override
    {
        Hud::drawPlate (g, mRECT.GetPadded (-0.5f), mMouseIsOver, false);
        const auto text = shown >= 0 && shown < (int) items.size() ? items[(size_t) shown] : std::string();
        Hud::drawText (g, Hud::font (mRECT.W() < 90.0f ? 12.5f : 15.0f, false, Hud::text, Align::Near), text.c_str(),
                       mRECT.GetPadded (-6.0f, 0.0f, -20.0f, 0.0f));
        const auto ax = mRECT.R - 12.0f, ay = mRECT.MH();
        g.FillTriangle (Hud::accent, ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    }

    void OnMouseDown (float, float, const MouseMod&) override
    {
        std::vector<MenuItem> menu;
        for (size_t i = 0; i < items.size(); ++i)
            menu.push_back ({ items[i], (int) i, (int) i == shown, std::find (disabled.begin(), disabled.end(), (int) i) == disabled.end() });
        showMenu (menu, mRECT, [this] (int i) { if (onPick) onPick (i); });
    }

protected:
    bool poll() override { return selected && changed (shown, selected()); }

private:
    int param;
    int shown = -1;
};

// Text that may change (the kit status)
class TextLabel : public CControl
{
public:
    TextLabel (Editor& e, std::function<std::string()> source, TextStyle f) : CControl (e), get (std::move (source)), font (f)
    {
        SetIgnoreMouse (true);
    }

    void Draw (Canvas& g) override { Hud::drawText (g, font, shown.c_str(), mRECT); }

protected:
    bool poll() override { return changed (shown, get()); }

private:
    std::function<std::string()> get;
    TextStyle font;
    std::string shown;
};

//==============================================================================
// Labelled rotary knob or vertical fader on a parameter, with the value under it. Click the value to type one,
// double-click resets, Shift: fine adjustment. `compact`: no value box, the value replaces the label while turning.
class Knob : public CControl
{
public:
    enum Style { rotary, vertical };

    Knob (Editor& e, int paramIndex, std::string label, Style s = rotary, bool compactKnob = false)
        : CControl (e), param (paramIndex), title (std::move (label)), style (s), compact (compactKnob) {}

    bool enabled = true;

    void Draw (Canvas& g) override
    {
        const auto& def = Params::def (param);
        const auto value = ed.value (param);
        const auto opacity = enabled ? 1.0f : 0.55f;

        if (compact && dragging)
            Hud::drawText (g, Hud::font (12.0f, true, Hud::accentText), def.text (value).c_str(), labelRect());
        else if (! title.empty())
            Hud::drawText (g, Hud::font (12.0f, true, Hud::mulAlpha (Hud::text, opacity)), title.c_str(), labelRect());
        if (! compact)
            Hud::drawText (g, Hud::font (14.0f, false, Hud::mulAlpha (Hud::accentText, opacity)), def.text (value).c_str(), valueRect());

        if (style == rotary)
            drawRotary (g, ed.norm (param), def);
        else
            drawLinear (g, ed.norm (param), def);
    }

    void OnMouseDown (float x, float y, const MouseMod&) override
    {
        if (! enabled)
            return;
        if (! compact && valueRect().Contains (x, y))
        {
            typeValue();
            return;
        }
        dragging = true;
        dragNorm = ed.norm (param);
        ed.plug.beginGesture (param);
        SetDirty (false);
    }

    void OnMouseDrag (float, float, float dX, float dY, const MouseMod& m) override
    {
        if (! dragging)
            return;
        // Knobs: 250 px for the whole range; faders follow the mouse; Shift: 10 times slower
        const auto fine = m.S ? 10.0f : 1.0f;
        const auto delta = style == rotary ? (dX - dY) / (250.0f * fine) : -dY / (std::max (1.0f, trackLength()) * fine);
        dragNorm = cx::clamp (0.0f, 1.0f, dragNorm + delta);
        ed.plug.changeDuringGesture (param, snapped (dragNorm));
        SetDirty (false);
    }

    void OnClick() override
    {
        if (dragging)
            afterClick ([this] { typeValue(); });
    }

    void OnMouseUp (float, float, const MouseMod&) override
    {
        if (dragging)
            ed.plug.endGesture (param);
        dragging = false;
        SetDirty (false);
    }

    void OnMouseWheel (float, float, const MouseMod& m, float d) override
    {
        if (! enabled)
            return;
        const auto n = cx::clamp (0.0f, 1.0f, ed.norm (param) + d * 0.03f * (m.S ? 0.1f : 1.0f));
        ed.plug.beginGesture (param);
        ed.plug.changeDuringGesture (param, snapped (n));
        ed.plug.endGesture (param);
    }

    void OnMouseDblClick (float, float, const MouseMod&) override
    {
        if (enabled)
            ed.set (param, Params::def (param).def);
    }

    void OnTextEntryCompletion (const char* str) override
    {
        if (str != nullptr && *str != 0)
            ed.set (param, Params::def (param).parse (str));
    }

protected:
    bool poll() override { return changed (shownNorm, ed.norm (param)) | changed (shownEnabled, enabled); }

private:
    void typeValue()
    {
        CreateTextEntry (Hud::font (14.0f, false, Hud::text), compact ? labelRect() : valueRect(), Params::def (param).text (ed.value (param)).c_str());
    }

    float snapped (float n) const
    {
        const auto& def = Params::def (param);
        return def.toNormalised (def.fromNormalised (n));
    }

    Rect labelRect() const { return Rect (mRECT.L, mRECT.T, mRECT.R, mRECT.T + 16.0f); }
    Rect valueRect() const { return Rect (mRECT.L, mRECT.B - 18.0f, mRECT.R, mRECT.B); }
    Rect sliderRect() const
    {
        return Rect (mRECT.L, mRECT.T + (title.empty() && ! compact ? 0.0f : 16.0f), mRECT.R, mRECT.B - (compact ? 0.0f : 18.0f));
    }
    float trackLength() const { return sliderRect().H() - 16.0f; }

    static constexpr float startAngle = 1.2f * cx::pi, endAngle = 2.8f * cx::pi;   // clockwise from 12 o'clock

    static void arc (Canvas& g, float cxp, float cyp, float r, float a1, float a2)
    {
        g.PathClear();
        g.PathArc (cxp, cyp, r, Hud::rad2deg (std::min (a1, a2)), Hud::rad2deg (std::max (a1, a2)));
    }

    // Knob: cyan tick scale, thin inner ring with the value as an accent neon arc (from zero for bipolar ranges),
    // the photo knob inside
    void drawRotary (Canvas& g, float norm, const ParamDef& def)
    {
        const auto s = sliderRect();
        const auto cxp = s.MW(), cyp = s.MH();
        const auto radius = std::min (s.W(), s.H()) / 2.0f - 2.0f;
        const auto angle = startAngle + norm * (endAngle - startAngle);

        const auto skinned = SkinUi::rotary (g, cxp, cyp, radius, startAngle, endAngle, norm, def.min < 0.0f && def.max > 0.0f, Hud::accent);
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

        const auto bipolar = def.min < 0.0f && def.max > 0.0f;
        const auto from = bipolar ? startAngle + def.toNormalised (0.0f) * (endAngle - startAngle) : startAngle;
        if (! skinned && std::abs (angle - from) > 0.001f)
        {
            arc (g, cxp, cyp, arcRadius, from, angle);
            g.PathStroke (Paint (Hud::alpha (Hud::accent, 0.18f)), 7.0f);
            arc (g, cxp, cyp, arcRadius, from, angle);
            g.PathStroke (Paint (Hud::accent), 2.5f);
        }

        if (! skinned)
            Hud::dial (g, cxp, cyp, arcRadius - 5.0f, angle);
    }

    // Fader: thin cyan guide with ticks, neon bar from the bottom, a unity (0 dB) mark on volume faders, chamfered thumb
    void drawLinear (Canvas& g, float norm, const ParamDef& def)
    {
        const auto s = sliderRect();
        const auto centre = s.MW();
        const auto from0 = s.B - 8.0f, to0 = s.T + 8.0f;
        auto at = [&] (float n) { return from0 + (to0 - from0) * n; };
        const auto pos = at (norm);

        if (SkinUi::fader (g, s, pos, true))
            return;
        Hud::inset (g, Rect (centre - 3.0f, s.T, centre + 3.0f, s.B), 3.0f);
        for (int i = 0; i <= 8; ++i)
        {
            const auto major = i % 4 == 0;
            const auto len = major ? 11.0f : 6.0f;
            const auto p = std::floor (at ((float) i / 8.0f));
            const auto c = Hud::alpha (Hud::dim, major ? 0.5f : 0.25f);
            g.FillRect (c, Rect (centre - len - 4.0f, p, centre - 6.0f, p + 1.0f));
            g.FillRect (c, Rect (centre + 6.0f, p, centre + len + 4.0f, p + 1.0f));
        }

        if (def.min < 0.0f && def.max > 0.0f)
        {
            const auto unity = std::floor (at (def.toNormalised (0.0f)));
            g.FillRect (Hud::alpha (Hud::accent, 0.6f), Rect (centre - 14.0f, unity, centre + 14.0f, unity + 1.0f));
        }

        const auto fill = Rect (centre - 2.0f, pos, centre + 2.0f, s.B);
        g.FillRect (Hud::alpha (Hud::accent, 0.25f), fill.GetPadded (2.0f, 0.0f, 2.0f, 0.0f));
        g.FillRect (Hud::accent, fill);

        const auto thumb = Rect (centre - 15.0f, pos - 7.0f, centre + 15.0f, pos + 7.0f);
        Hud::drawPlate (g, thumb, mMouseIsOver, dragging);
        g.FillRect (Hud::accent, Rect (centre - 9.0f, pos - 1.0f, centre + 9.0f, pos + 1.0f));
    }

    int param;
    std::string title;
    Style style;
    bool compact;
    bool dragging = false, shownEnabled = true;
    float dragNorm = 0.0f, shownNorm = -1.0f;
};
