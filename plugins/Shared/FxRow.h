#pragma once

#include "FxUi.h"

// The ducking knobs (amount, threshold, attack, release) spread across `row`: the sidechain input takes the effect away
// while it is loud (Effect::addDuckParams)
inline void duckKnobs (FxUi& ui, Box row, float size = 60.0f)
{
    const char* ids[] { "duck", "duckThr", "duckAtt", "duckRel" };
    const char* names[] { "DUCK", "THRESH", "ATTACK", "RELEASE" };
    const auto w = row.w / 4.0f;
    for (int i = 0; i < 4; ++i)
    {
        const auto param = ui.fx.indexOf (ids[i]);
        auto& k = ui.knob (param, names[i], row.removeFromLeft (w).withSizeKeepingCentre (size, size).withY (row.y), ui.fx.params[(size_t) param].def);
        k.setTip ("Ducking: the sidechain input takes the effect away while it is loud (route another track to the plugin's sidechain)");
    }
}

// A row of knobs spread evenly across `row`, each resetting to its parameter's default; under each its name and value
inline void knobRow (FxUi& ui, Box row, std::initializer_list<std::pair<int, const char*>> knobs, float size = 108.0f)
{
    const auto w = row.w / (float) knobs.size();
    const auto y = row.y + 14.0f + std::max (0.0f, (row.h - size - 40.0f) / 2.0f);   // the dial, its scale numbers above and its name below sit in the middle of the row
    for (auto& [param, name] : knobs)
        ui.knob (param, name, row.removeFromLeft (w).withSizeKeepingCentre (size, size).withY (y), ui.fx.params[(size_t) param].def);
}

// A button that is lit while its parameter has `value`; a click sets it (an on/off parameter: turns it over)
class ParamButton final : public TextButton
{
public:
    ParamButton (std::string caption, FxPlugin& p, int parameter, float valueIn = 1.0f)
        : TextButton (std::move (caption)), plug (p), param (parameter), value (valueIn)
    {
        textSize = 12.0f;
        update();
        onClick = [this] { plug.set (param, plug.param (param).isBoolean() && lit() ? 0.0f : value); };
    }

protected:
    bool poll() override
    {
        update();
        return TextButton::poll();
    }

private:
    bool lit() const { return cx::roundInt (plug.value (param)) == cx::roundInt (value); }
    void update() { textColour = lit() ? Hud::orange : Hud::text; }

    FxPlugin& plug;
    int param;
    float value;
};

// A readout: the name on the left, a bar from zero towards `min` or `max`, the value on the right
inline void scaleBar (FxUi& ui, const Box& r, const char* name, float min, float max, std::function<float()> value, int decimals, const char* unit = "")
{
    const auto text = [value, decimals, unit] { const auto v = value(); return (v > 0.0f ? "+" : "") + cx::fixed (v, decimals) + unit; };
    ui.add (new Painter ([=] (Canvas& g, const Rect& b)
    {
        Soft::raised (g, b, 10.0f);
        Hud::drawText (g, Hud::font (10.0f, true, Soft::inkDim), tr (name).c_str(), Rect (b.L + 8.0f, b.T, b.L + 108.0f, b.B));
        Hud::drawText (g, Hud::font (13.0f, true, Soft::ink), text().c_str(), Rect (b.R - 80.0f, b.T, b.R - 8.0f, b.B));
        const Rect track (b.L + 116.0f, b.T + b.H() / 2.0f - 3.0f, b.R - 88.0f, b.T + b.H() / 2.0f + 3.0f);
        const auto xFor = [&] (float v) { return track.L + (cx::clamp (min, max, v) - min) / (max - min) * track.W(); };
        const auto centre = xFor (0.0f), end = xFor (value());
        g.FillRect (Hud::alpha (Hud::cyan, 0.15f), track);
        g.FillRect (Hud::orange, Rect (std::min (centre, end), track.T, std::max (centre, end), track.B));
        g.FillRect (Soft::inkDim, Rect (centre - 0.5f, track.T - 5.0f, centre + 0.5f, track.B + 5.0f));
    }, text), r);
}
