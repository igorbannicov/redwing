#pragma once

#include "Hud.h"
#include "Soft.h"
#include "../Effect.h"
#include "../Pitch.h"

// Controls for the effect plugins: JUCE components that draw in their parent's coordinates. They
// aren't bound to JUCE parameters: a knob talks to its parameter through ParamHooks (an effect's own parameter or a
// hosted plugin's) and polls it, so automation and restored states show.

// What a knob or fader needs from its parameter (normalised values 0..1)
struct ParamHooks
{
    std::function<double()> norm;
    std::function<void()> begin, end;
    std::function<void (double)> change;              // during a gesture
    std::function<std::string (double)> text;         // the value as shown while turning, with the unit
    std::function<bool (const std::string&, double&)> fromText;   // a typed value to a normalised one; empty: can't be typed
    std::function<double (double)> valueAt;           // units at a normalised position (scale labels); empty: no labels
    double resetNorm = 0.0;                            // double-click
    bool zeroToTen = false;                            // a 0-10 knob: every major tick labelled
    double zeroNorm = -1.0;                            // bipolar: where 0 sits (the arc starts there)

    // A typed value: true when it parsed and was applied
    bool apply (const char* typed) const
    {
        double n = 0.0;
        if (typed == nullptr || ! fromText || ! fromText (typed, n))
            return false;
        if (begin) begin();
        change (n);
        if (end) end();
        return true;
    }
};

// What a mouse event carries (modifiers of the buttons and keys)
struct MouseMod { bool L = false, R = false, S = false, C = false, A = false; };

// Base: hover repaints, poll() redraws on change. The component's bounds are the drawing area (mRECT), the clickable
// area is mTargetRECT; Draw() paints in the parent's coordinates.
class CControl : public juce::Component, public juce::SettableTooltipClient
{
public:
    CControl() = default;

    Rect mRECT, mTargetRECT;
    bool mMouseIsOver = false;

    void SetTargetAndDrawRECTs (const Rect& r)
    {
        mTargetRECT = mRECT = r;
        OnResize();
        setBounds (mRECT.juce().getSmallestIntegerContainer());
    }
    // Where it draws, when that is more than the clickable area
    void setTarget (const Rect& r) { SetTargetAndDrawRECTs (r); }

    virtual void OnResize() {}
    virtual void Draw (Canvas&) = 0;
    virtual void OnMouseDown (float, float, const MouseMod&) {}
    virtual void OnMouseUp (float, float, const MouseMod&) {}
    virtual void OnMouseDrag (float, float, float, float, const MouseMod&) {}
    virtual void OnMouseDblClick (float x, float y, const MouseMod& m) { OnMouseDown (x, y, m); }
    virtual void OnClick() {}   // a single click without a drag, before OnMouseUp
    virtual void OnMouseWheel (float, float, const MouseMod&, float) {}
    virtual void OnMouseOver (float, float, const MouseMod&) { mMouseIsOver = true; repaint(); }
    virtual void OnMouseOut() { mMouseIsOver = false; repaint(); }

    const Rect& GetRECT() const { return mRECT; }
    const Rect& GetTargetRECT() const { return mTargetRECT; }
    void Hide (bool hide) { setVisible (! hide); }
    bool IsDirty() { return poll(); }   // for a rack that draws a control itself
    void SetClean() {}
    void SetIgnoreMouse (bool ignore) { setInterceptsMouseClicks (! ignore, ! ignore); }
    void SetDirty (bool = false) { repaint(); }
    void setTip (std::string t) { tip = tr (t); setTooltip (juce::String::fromUTF8 (tip.c_str())); }

    std::function<void()> onRightClick;   // the MIDI learn menu

    // A text field over `r` (the parent's coordinates) with `text`; Return or leaving it ends it, Escape cancels
    virtual void OnTextEntryCompletion (const char* str, int) { (void) str; }
    void CreateTextEntry (const TextStyle& style, const Rect& r, const char* text)
    {
        if (getParentComponent() == nullptr)
            return;
        entry = std::make_unique<juce::TextEditor>();
        entry->setFont (style.font());
        entry->setColour (juce::TextEditor::textColourId, style.mFGColor.juce());
        entry->setColour (juce::TextEditor::backgroundColourId, Color (255, 255, 255, 255).juce());
        entry->setColour (juce::TextEditor::outlineColourId, juce::Colour (0xffff7a1a));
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

    // A field to type the value of a knob or fader into, over the middle of the control. Waits until no double-click can follow.
    void typeValueAfterClick (const ParamHooks& h)
    {
        if (! h.fromText)
            return;
        const auto id = clickId;
        juce::Timer::callAfterDelay (juce::MouseEvent::getDoubleClickTimeout() + 40, [safe = juce::Component::SafePointer<CControl> (this), id, &h]
        {
            if (safe == nullptr || safe->clickId != id)
                return;
            const auto c = safe->mTargetRECT;
            safe->CreateTextEntry (Hud::font (14.0f, true, Soft::ink), Rect (c.MW() - 44.0f, c.MH() - 12.0f, c.MW() + 44.0f, c.MH() + 12.0f),
                                   h.text (h.norm()).c_str());
        });
    }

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

    bool hitTest (int x, int y) override { return mTargetRECT.Contains ((float) (x + getX()), (float) (y + getY())); }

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
        ++clickId;   // cancels a field that was about to open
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

protected:
    virtual bool poll() { return false; }

    bool rightClick (const MouseMod& m)
    {
        if (! m.R || ! onRightClick)
            return false;
        onRightClick();
        return true;
    }

    template <typename T>
    static bool changed (T& shown, const T& now)
    {
        if (shown == now) return false;
        shown = now;
        return true;
    }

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
        if (accept)
            OnTextEntryCompletion (str.c_str(), 0);
        else
            OnTextEntryCompletion (nullptr, 0);
    }

    juce::Point<float> lastPos;
    std::unique_ptr<juce::TextEditor> entry;
    int clickId = 0;
};

namespace FxDraw
{
    // The value bubble shown next to a knob while it turns
    inline void drawBubble (Canvas& g, const std::string& text, float cxp, float y)
    {
        const auto f = Hud::font (14.0f, true, Soft::ink);
        Rect m;
        const auto w = g.MeasureText (f, text.c_str(), m) + 16.0f;
        const Rect r (cxp - w / 2, y - 24.0f, cxp + w / 2, y);
        Soft::raised (g, r, 8.0f);
        Hud::drawText (g, f, text.c_str(), r);
    }
}

// Rotary knob: tick scale with labels (0-10 knobs every major tick, others ends and middle in units), neon arc of the
// value (from zero for bipolar ranges), cyan inner ring, the photo knob. Small knobs (< 90 px) have no labels. Drag
// (Shift: 10x finer), wheel, a click types the value, double-click resets. The value shows in a bubble while turning.
class Knob : public CControl
{
public:
    explicit Knob (ParamHooks h) : hooks (std::move (h)) {}

    static constexpr float maxDiameter = 88.0f;

    Color colour = Hud::orange;
    Color tick = Hud::cyan, ink = Hud::text, valueInk = Hud::cyan;   // scale, texts, the value line (dark ones for a light panel)
    bool soft = true;                                  // dotted scale, round light knob (false: tick marks)
    std::string label;                                 // drawn under the knob ("" = none)
    std::function<std::string()> caption;              // replaces the label (Harmonizer: name and value)
    std::function<std::string()> valueLine;            // a cyan second line under the label

    // The name, the value line and the bubble go around the dial: the drawing area is larger than the clickable one
    void OnResize() override { mRECT = mTargetRECT.GetPadded (30.0f, 26.0f, 30.0f, 36.0f); }

    void Draw (Canvas& g) override
    {
        // One knob size in every plugin: a bigger cell only gives it room, the dial stays at most maxDiameter
        const auto cell = mTargetRECT;
        const auto side = std::min ({ cell.W(), cell.H(), maxDiameter });
        const Rect b (cell.MW() - side / 2.0f, cell.MH() - side / 2.0f, cell.MW() + side / 2.0f, cell.MH() + side / 2.0f);
        const auto cxp = b.MW(), cyp = b.MH();
        const auto radius = side / 2.0f - 3.0f;
        const auto norm = (float) hooks.norm();
        const auto angle = startAngle + norm * (endAngle - startAngle);

        std::function<juce::String (int)> scaleText;   // the numbers of the soft look
        if (hooks.valueAt)
            scaleText = [this] (int step) -> juce::String
            {
                if (! hooks.zeroToTen && step % 5 != 0)
                    return {};
                const auto v = hooks.zeroToTen ? (double) step : hooks.valueAt (step / 10.0);
                const auto whole = v == std::round (v);
                const auto tenths = std::llround (v / 100.0);   // from 1000 on the scale says 1k, 2.5k, 10k
                return std::abs (v) >= 1000.0 ? cx::fixed (tenths / 10.0, tenths % 10 != 0 ? 1 : 0) + "k"
                                              : cx::fixed (v, std::abs (v) < 10.0 && ! whole ? 1 : 0);
            };
        const auto skinned = soft && SkinUi::rotary (g, cxp, cyp, radius, startAngle, endAngle, norm, hooks.zeroNorm >= 0.0, colour, scaleText);
        if (! skinned)
        {
            for (int i = 0; i <= 40; ++i)
            {
                const auto a = startAngle + (float) i / 40.0f * (endAngle - startAngle);
                const auto dx = std::sin (a), dy = -std::cos (a);
                const auto major = i % 4 == 0;
                const auto r0 = radius - (major ? 3.0f : 1.5f), r1 = radius + 1.0f;
                g.DrawLine (Hud::alpha (tick, major ? 0.5f : 0.18f), cxp + dx * r0, cyp + dy * r0, cxp + dx * r1, cyp + dy * r1, nullptr, major ? 1.3f : 1.0f);
            }
            const auto arcRadius = radius - 6.0f;
            arc (g, cxp, cyp, arcRadius, startAngle, endAngle);
            g.PathStroke (Paint (Hud::alpha (tick, 0.25f)), 1.5f);
            const auto from = hooks.zeroNorm >= 0.0 ? startAngle + (float) hooks.zeroNorm * (endAngle - startAngle) : startAngle;
            if (std::abs (angle - from) > 0.001f)
            {
                arc (g, cxp, cyp, arcRadius, from, angle);
                g.PathStroke (Paint (Hud::alpha (colour, 0.18f)), 9.0f);
                arc (g, cxp, cyp, arcRadius, from, angle);
                g.PathStroke (Paint (colour), 3.0f);
            }
        }

        const auto named = skinned || ! hooks.valueAt ? b : Rect (b.L, b.T + 6.0f, b.R, b.B + 6.0f);   // under the scale numbers
        if (caption)
            Hud::drawKnobLabel (g, named, caption(), ink);
        else if (! label.empty())
            Hud::drawKnobLabel (g, named, label, ink);
        if (valueLine)
            Hud::drawText (g, Hud::font (12.0f, true, valueInk), valueLine().c_str(), Rect (b.L - 12.0f, b.B + 18.0f, b.R + 12.0f, b.B + 34.0f));
        if (dragging)
            FxDraw::drawBubble (g, hooks.text (hooks.norm()), cxp, b.T + 4.0f);
    }

    void OnMouseDown (float, float y, const MouseMod& m) override
    {
        if (rightClick (m))
            return;
        dragging = true;
        dragNorm = hooks.norm();
        lastY = y;
        fine = m.S;
        if (hooks.begin) hooks.begin();
        SetDirty (false);
    }

    void OnMouseDrag (float, float, float dX, float dY, const MouseMod& m) override
    {
        if (! dragging)
            return;
        dragNorm = cx::clamp (0.0, 1.0, dragNorm + (double) (dX - dY) / (250.0 * (m.S ? 10.0 : 1.0)));
        hooks.change (dragNorm);
        SetDirty (false);
    }

    void OnMouseUp (float, float, const MouseMod&) override
    {
        if (dragging && hooks.end) hooks.end();
        dragging = false;
        SetDirty (false);
    }

    void OnMouseWheel (float, float, const MouseMod& m, float d) override
    {
        if (hooks.begin) hooks.begin();
        hooks.change (cx::clamp (0.0, 1.0, hooks.norm() + d * 0.03 * (m.S ? 0.1 : 1.0)));
        if (hooks.end) hooks.end();
    }

    void OnMouseDblClick (float, float, const MouseMod&) override
    {
        if (hooks.begin) hooks.begin();
        hooks.change (hooks.resetNorm);
        if (hooks.end) hooks.end();
    }

    void OnClick() override { typeValueAfterClick (hooks); }
    void OnTextEntryCompletion (const char* str, int) override { hooks.apply (str); }

protected:
    bool poll() override
    {
        return changed (shown, hooks.norm()) | (caption && changed (shownCaption, caption())) | (valueLine && changed (shownLine, valueLine()));
    }

    static constexpr float startAngle = 1.2f * cx::pi, endAngle = 2.8f * cx::pi;   // clockwise from 12 o'clock

    static void arc (Canvas& g, float cxp, float cyp, float r, float a1, float a2)
    {
        g.PathClear();
        g.PathArc (cxp, cyp, r, Hud::rad2deg (std::min (a1, a2)), Hud::rad2deg (std::max (a1, a2)));
    }

    ParamHooks hooks;
    double dragNorm = 0.0, shown = -1.0;
    std::string shownCaption, shownLine;
    float lastY = 0.0f;
    bool dragging = false, fine = false;
};

// Vertical fader: thin guide with ticks, neon bar from zero (bipolar) to a plate thumb. Drags relatively, one to one.
class Fader : public CControl
{
public:
    explicit Fader (ParamHooks h) : hooks (std::move (h)) {}

    Color colour = Hud::orange;

    // The bubble goes over the thumb: the drawing area is larger than the clickable one
    void OnResize() override { mRECT = mTargetRECT.GetPadded (30.0f, 26.0f, 30.0f, 14.0f); }

    void Draw (Canvas& g) override
    {
        const auto b = mTargetRECT;
        const auto cxp = b.MW();
        const auto top = b.T + 8.0f, bottom = b.B - 8.0f;   // the thumb's travel
        auto yFor = [&] (double n) { return bottom - (bottom - top) * (float) n; };

        if (SkinUi::fader (g, b, yFor (hooks.norm()), true))
        {
            if (dragging)
                FxDraw::drawBubble (g, hooks.text (hooks.norm()), cxp, yFor (hooks.norm()) - 10.0f);
            return;
        }
        Soft::inset (g, Rect (cxp - 3.0f, b.T, cxp + 3.0f, b.B), 3.0f);
        for (int i = 0; i <= 6; ++i)
        {
            const auto major = i % 3 == 0;
            const auto y = std::floor (yFor (i / 6.0));
            const auto len = major ? 12.0f : 7.0f;
            g.FillRect (Hud::alpha (Soft::inkDim, major ? 0.5f : 0.25f), Rect (cxp - len - 4.0f, y, cxp - 6.0f, y + 1.0f));
            g.FillRect (Hud::alpha (Soft::inkDim, major ? 0.5f : 0.25f), Rect (cxp + 6.0f, y, cxp + len + 4.0f, y + 1.0f));
        }

        const auto pos = yFor (hooks.norm());
        const auto from = hooks.zeroNorm >= 0.0 ? yFor (hooks.zeroNorm) : b.B;
        const Rect fill (cxp - 2.0f, std::min (from, pos), cxp + 2.0f, std::max (from, pos));
        g.FillRect (Hud::alpha (colour, 0.25f), fill.GetPadded (2.0f, 0.0f, 2.0f, 0.0f));
        g.FillRect (colour, fill);

        const Rect thumb (cxp - 16.0f, pos - 8.0f, cxp + 16.0f, pos + 8.0f);
        Soft::pill (g, thumb, 1, mMouseIsOver, dragging, false);
        g.FillRect (colour, Rect (cxp - 9.0f, pos - 1.0f, cxp + 9.0f, pos + 1.0f));
        if (dragging)
            FxDraw::drawBubble (g, hooks.text (hooks.norm()), cxp, pos - 10.0f);
    }

    void OnMouseDown (float, float, const MouseMod&) override
    {
        dragging = true;
        dragNorm = hooks.norm();
        if (hooks.begin) hooks.begin();
        SetDirty (false);
    }
    void OnMouseDrag (float, float, float, float dY, const MouseMod& m) override
    {
        if (! dragging) return;
        dragNorm = cx::clamp (0.0, 1.0, dragNorm - (double) dY / ((mTargetRECT.H() - 16.0) * (m.S ? 10.0 : 1.0)));
        hooks.change (dragNorm);
        SetDirty (false);
    }
    void OnMouseUp (float, float, const MouseMod&) override
    {
        if (dragging && hooks.end) hooks.end();
        dragging = false;
        SetDirty (false);
    }
    void OnMouseWheel (float, float, const MouseMod& m, float d) override
    {
        if (hooks.begin) hooks.begin();
        hooks.change (cx::clamp (0.0, 1.0, hooks.norm() + d * 0.03 * (m.S ? 0.1 : 1.0)));
        if (hooks.end) hooks.end();
    }
    void OnMouseDblClick (float, float, const MouseMod&) override
    {
        if (hooks.begin) hooks.begin();
        hooks.change (hooks.resetNorm);
        if (hooks.end) hooks.end();
    }

    void OnClick() override { typeValueAfterClick (hooks); }
    void OnTextEntryCompletion (const char* str, int) override { hooks.apply (str); }

protected:
    bool poll() override { return changed (shown, hooks.norm()); }

    ParamHooks hooks;
    double dragNorm = 0.0, shown = -1.0;
    bool dragging = false;
};

// Power switch: a ring with the power symbol and a caption under it; orange = on. Click toggles.
class PowerButton : public CControl
{
public:
    PowerButton (std::function<bool()> isOn, std::function<void (bool)> setOn, std::string caption = "POWER")
        : get (std::move (isOn)), set (std::move (setOn)), text (std::move (caption)) {}

    Color colour = Hud::orange;

    void Draw (Canvas& g) override
    {
        auto b = mRECT;
        const Rect label (b.L, b.B - 16.0f, b.R, b.B);
        b.B -= 16.0f;
        const auto radius = std::min (b.W(), b.H()) / 2.0f - 6.0f;
        const auto on = get();
        Soft::roundButton (g, b.MW(), b.MH() + (pressed ? 1.0f : 0.0f), radius, on, colour);
        Hud::spacedText (g, Hud::font (11.0f, true, on ? Soft::ink : Soft::inkDim), text, label, 0.25f);
    }

    void OnMouseDown (float, float, const MouseMod&) override { pressed = true; SetDirty (false); }
    void OnMouseUp (float x, float y, const MouseMod&) override
    {
        if (pressed && mRECT.Contains (x, y))
            set (! get());
        pressed = false;
        SetDirty (false);
    }

protected:
    bool poll() override { return changed (shown, (int) get()); }

private:
    std::function<bool()> get;
    std::function<void (bool)> set;
    std::string text;
    int shown = -1;
    bool pressed = false;
};

// LED strip toggle (Ping-Pong): lit orange = on
class LedToggle : public CControl
{
public:
    LedToggle (std::function<bool()> isOn, std::function<void (bool)> setOn) : get (std::move (isOn)), set (std::move (setOn)) {}

    bool soft = true;   // a switch (false: the old LED strip)
    Color colour = Hud::orange;

    void Draw (Canvas& g) override
    {
        if (soft)
        {
            Soft::toggle (g, mRECT, get(), colour);
            return;
        }
        const Rect led (mRECT.MW() - 7.0f, mRECT.MH() - 3.5f, mRECT.MW() + 7.0f, mRECT.MH() + 3.5f);
        if (get())
        {
            g.FillRect (Hud::alpha (Hud::orange, 0.25f), led.GetPadded (4.0f));
            g.FillRect (Hud::orange, led);
            g.FillRect (Hud::alpha (Hud::white, 0.5f), Rect (led.L + 2.0f, led.T, led.R - 2.0f, led.T + 2.0f));
        }
        else
        {
            g.FillRect (Color (178, 0, 0, 0), led);
            g.DrawRect (Hud::alpha (Hud::cyan, mMouseIsOver ? 0.7f : 0.35f), led);
        }
    }
    void OnMouseDown (float, float, const MouseMod& m) override { if (! rightClick (m)) set (! get()); }

protected:
    bool poll() override { return changed (shown, (int) get()); }

private:
    std::function<bool()> get;
    std::function<void (bool)> set;
    int shown = -1;
};

// Plain button: plate, caption
class TextButton : public CControl
{
public:
    explicit TextButton (std::string caption) : text (std::move (caption)) {}

    std::function<void()> onClick;
    std::function<std::string()> dynamicText;
    Color textColour = Hud::text;
    int look = 1;   // 0: the Hud plate, 1: soft on the body (orange text = active)
    bool enabled = true;
    float textSize = 15.0f;

    // The soft shadow goes around the plate: the drawing area is larger than the clickable one
    void OnResize() override { mRECT = mTargetRECT.GetPadded (12.0f); }

    void Draw (Canvas& g) override
    {
        auto ink = textColour;
        if (look == 0)
            Hud::drawPlate (g, mTargetRECT.GetPadded (-0.5f), mMouseIsOver && enabled, pressed);
        else
        {
            const auto active = textColour == Hud::orange;
            Soft::pill (g, mTargetRECT, look, mMouseIsOver && enabled, pressed, active);
            ink = active ? Hud::white : Soft::ink;
        }
        // A name too long for the plate is cut short with dots
        const auto f = Hud::font (textSize, look != 0, Hud::mulAlpha (ink, enabled ? 1.0f : 0.55f));
        auto shown = tr (text);
        Rect m;
        while (shown.size() > 3 && g.MeasureText (f, shown.c_str(), m) > mTargetRECT.W() - 16.0f)
        {
            do shown.pop_back(); while (! shown.empty() && ((unsigned char) shown.back() & 0xc0) == 0x80);   // a whole character
            if (g.MeasureText (f, (shown + "..").c_str(), m) <= mTargetRECT.W() - 16.0f)
            {
                shown += "..";
                break;
            }
        }
        Hud::drawText (g, f, shown.c_str(), mTargetRECT);
    }
    void OnMouseDown (float, float, const MouseMod& m) override { if (! rightClick (m) && enabled) { pressed = true; SetDirty (false); } }
    void OnMouseUp (float x, float y, const MouseMod&) override
    {
        const auto click = pressed && enabled && mTargetRECT.Contains (x, y);
        pressed = false;
        SetDirty (false);
        if (click && onClick) onClick();
    }

protected:
    bool poll() override { return (dynamicText && changed (text, dynamicText())) | changed (shownEnabled, enabled) | changed (shownColour, (int) (textColour == Hud::orange)); }

private:
    std::string text;
    bool pressed = false, shownEnabled = true;
    int shownColour = -1;
};

// Anything drawn by a function and redrawn when `state` changes (meters, lamps, readouts)
class Painter : public CControl
{
public:
    Painter (std::function<void (Canvas&, const Rect&)> paintIn, std::function<std::string()> stateIn = {})
        : paint (std::move (paintIn)), state (std::move (stateIn)) { SetIgnoreMouse (true); }

    void Draw (Canvas& g) override { paint (g, mRECT); }

protected:
    bool poll() override { return state && changed (shown, state()); }

private:
    std::function<void (Canvas&, const Rect&)> paint;
    std::function<std::string()> state;
    std::string shown;
};

// Live graph: the input envelope (cyan, filled) and the output (orange) over the last 3 seconds, dB scale. With
// thresholdDb a dashed threshold line (the gate).
class ScopeView : public CControl
{
public:
    explicit ScopeView (ScopeTap& t) : tap (t) { SetIgnoreMouse (true); }

    std::function<float()> thresholdDb;

    void Draw (Canvas& g) override
    {
        const auto b = mRECT;
        Hud::drawFrame (g, b, Hud::cyan, "SIGNAL");
        const Rect plot (b.L + 14.0f, b.T + 20.0f, b.R - 14.0f, b.B - 8.0f);
        auto yForDb = [&] (float db) { return plot.B - (cx::clamp (-60.0f, 0.0f, db) + 60.0f) / 60.0f * plot.H(); };

        for (auto db : { -48.0f, -24.0f, -12.0f, 0.0f })
        {
            const auto y = std::floor (yForDb (db));
            g.FillRect (Hud::alpha (Hud::cyan, 0.12f), Rect (plot.L, y, plot.R, y + 1.0f));
            Hud::drawText (g, Hud::font (9.0f, false, Hud::dim, Align::Far), std::to_string ((int) db).c_str(), Rect (plot.R - 24.0f, y - 10.0f, plot.R, y));
        }

        // The last 3 seconds by columns: the peak of the input and the output in each
        const auto columns = std::max (1, (int) plot.W());
        std::vector<float> in ((size_t) columns, 0.0f), out ((size_t) columns, 0.0f);
        const auto windowSamples = 3.0 * tap.sampleRate.load();
        const auto total = tap.written.load();
        double age = 0.0;
        for (int i = total - 1; i >= std::max (0, total - ScopeTap::capacity) && age < windowSamples; --i)
        {
            const auto e = tap.entries[(size_t) (i % ScopeTap::capacity)];
            const auto column = columns - 1 - (int) (age / windowSamples * columns);
            in[(size_t) column] = std::max (in[(size_t) column], e.in);
            out[(size_t) column] = std::max (out[(size_t) column], e.out);
            age += e.samples;
        }

        auto inPath = [&]
        {
            g.PathMoveTo (plot.L, plot.B);
            for (int c = 0; c < columns; ++c)
                g.PathLineTo (plot.L + (float) c, yForDb (cx::gainToDb (in[(size_t) c], -60.0f)));
            g.PathLineTo (plot.R, plot.B);
            g.PathClose();
        };
        g.PathClear();
        inPath();
        g.PathFill (Paint::CreateLinearGradient (0.0f, plot.T, 0.0f, plot.B, { { Hud::alpha (Hud::cyan, 0.35f), 0.0f }, { Hud::alpha (Hud::cyan, 0.04f), 1.0f } }));
        Hud::neonStroke (g, [&]
        {
            for (int c = 0; c < columns; ++c)
            {
                const auto x = plot.L + (float) c, y = yForDb (cx::gainToDb (out[(size_t) c], -60.0f));
                c == 0 ? g.PathMoveTo (x, y) : g.PathLineTo (x, y);
            }
        }, Hud::orange, 1.4f);

        if (thresholdDb)
        {
            const auto y = yForDb (thresholdDb());
            for (float x = plot.L; x < plot.R; x += 9.0f)
                g.DrawLine (Hud::red, x, y, std::min (x + 5.0f, plot.R), y, nullptr, 1.0f);
        }

        // Legend
        const Rect legend (b.L + 16.0f, b.T + 5.0f, b.R - 44.0f, b.T + 17.0f);   // left of the 0 dB mark
        Hud::spacedText (g, Hud::font (10.0f, true, Hud::orange, Align::Far), "OUT", legend, 0.2f);
        Hud::spacedText (g, Hud::font (10.0f, true, Hud::cyan, Align::Far), "IN", Rect (legend.L, legend.T, legend.R - 44.0f, legend.B), 0.2f);
    }

protected:
    bool poll() override
    {
        const auto now = cx::millisHiRes();
        if (now - lastDraw < 1000.0 / 30.0) return false;
        lastDraw = now;
        return true;
    }

private:
    ScopeTap& tap;
    double lastDraw = 0.0;
};

// Tuner display: the note large, the deviation in cents and the frequency, a 21-segment scale (+-50 cents).
// Fed by update() with the detected frequency (0 = nothing heard) about 20 times a second.
class TunerDisplay : public CControl
{
public:
    // tuningIn: nullptr, or a pointer to the 6 MIDI notes (low to high) of the guitar tuning to snap to instead of
    // the nearest chromatic semitone
    explicit TunerDisplay (std::function<float()> detectIn, std::function<const int*()> tuningIn = {})
        : detect (std::move (detectIn)), tuning (std::move (tuningIn)) { SetIgnoreMouse (true); }

    void Draw (Canvas& g) override
    {
        auto inner = mRECT;
        const auto valid = note >= 0;
        const auto colour = valid ? colourFor (cents) : Hud::alpha (Hud::dim, 0.5f);

        // The scale: 21 segments from -50 to +50 cents; the nearest to the deviation lights
        const Rect meter (inner.L, inner.B - 22.0f, inner.R, inner.B);
        inner.B -= 30.0f;
        const auto lit = valid ? cx::clamp (0, 20, cx::roundInt (cents / 5.0f) + 10) : -1;
        const auto step = meter.W() / 21.0f;
        for (int i = 0; i < 21; ++i)
        {
            const auto ledColour = colourFor ((float) (i - 10) * 5.0f);
            const auto padY = i == 10 ? 0.0f : 4.0f;
            const Rect led (meter.L + step * (float) i + 2.0f, meter.T + padY, meter.L + step * (float) (i + 1) - 2.0f, meter.B - padY);
            if (i == lit)
                g.FillRect (Hud::alpha (ledColour, 0.3f), led.GetPadded (3.0f));
            g.FillRect (i == lit ? ledColour : Hud::alpha (ledColour, 0.12f), led);
        }

        // Cents and frequency
        const Rect info (inner.L, inner.B - 18.0f, inner.R, inner.B);
        inner.B -= 18.0f;
        const auto infoColour = valid ? Hud::text : Hud::dim;
        const auto centsText = valid ? std::string (cents >= 0.0f ? "+" : "-") + cx::fixed (std::abs (cents), 1) + " cent" : std::string ("--");
        Hud::spacedText (g, Hud::font (14.0f, false, infoColour, Align::Near), centsText, info, 0.1f);
        Hud::spacedText (g, Hud::font (14.0f, false, infoColour, Align::Far), valid ? cx::fixed (frequency, 1) + " Hz" : std::string ("A4 = 440 Hz"), info, 0.1f);

        // The note large with a glow, the octave small at its lower right
        if (valid)
        {
            static const char* const names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            const std::string name = names[note % 12];
            const auto octave = std::to_string (note / 12 - 1);
            const auto big = Hud::font (96.0f, true, colour, Align::Far);
            Rect m;
            const auto nameWidth = g.MeasureText (big, name.c_str(), m);
            const auto left = inner.MW() - (nameWidth + 30.0f) / 2.0f;
            const Rect nameArea (left, inner.T, left + nameWidth + 4.0f, inner.B);
            for (auto [dx, dy] : { std::pair<float, float> { -3.0f, 0.0f }, { 3.0f, 0.0f }, { 0.0f, -3.0f }, { 0.0f, 3.0f } })
                Hud::drawText (g, Hud::font (96.0f, true, Hud::alpha (colour, 0.15f), Align::Far), name.c_str(), nameArea.GetTranslated (dx, dy));
            Hud::drawText (g, big, name.c_str(), nameArea);
            Hud::drawText (g, Hud::font (26.0f, true, colour, Align::Near), octave.c_str(), Rect (nameArea.R, inner.MH(), nameArea.R + 40.0f, inner.B));
        }
        else
            Hud::drawText (g, Hud::font (96.0f, true, colour), "-", inner);
    }

protected:
    bool poll() override
    {
        const auto now = cx::millisHiRes();
        if (now - lastTick < 50.0) return false;
        lastTick = now;
        update (detect());
        return true;
    }

private:
    void update (float f)
    {
        if (f > 0.0f)
        {
            const auto midi = 69.0f + 12.0f * std::log2 (f / 440.0f);   // A4 = 440 Hz
            const auto* strings = tuning ? tuning() : nullptr;
            int nearest = cx::roundInt (midi);
            if (strings != nullptr)
            {
                nearest = strings[0];
                for (int i = 1; i < 6; ++i)
                    if (std::abs ((float) strings[i] - midi) < std::abs ((float) nearest - midi))
                        nearest = strings[i];
            }
            const auto newCents = 100.0f * (midi - (float) nearest);
            // On the same note it's smoothed so the needle doesn't shake; a new note shows at once
            cents = nearest == note ? cents + 0.35f * (newCents - cents) : newCents;
            frequency = nearest == note ? frequency + 0.35f * (f - frequency) : f;
            note = nearest;
            holdTicks = 10;   // the reading stays half a second after the string dies away
        }
        else if (holdTicks > 0 && --holdTicks == 0)
            note = -1;
    }

    // In tune within +-3 cents (green), close within +-15 (orange), off (red)
    static Color colourFor (float c)
    {
        const auto a = std::abs (c);
        return a <= 3.0f ? Hud::rgb (0xff5fcf6a) : a <= 15.0f ? Hud::orange : Hud::red;
    }

    std::function<float()> detect;
    std::function<const int*()> tuning;
    int note = -1, holdTicks = 0;
    float cents = 0.0f, frequency = 0.0f;
    double lastTick = 0.0;
};
