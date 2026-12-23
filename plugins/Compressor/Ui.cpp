#include "Compressor.h"
#include "../Shared/FxUi.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<CompressorFx>(); }

namespace
{
using Fx = CompressorFx;

// The window of each mode; the graph, the power switch and the mode buttons move with it
constexpr int simpleWidth = 520, simpleHeight = 536, fullWidth = FX_WIDTH, fullHeight = FX_HEIGHT - 16;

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

float yForDb (const Rect& plot, float db) { return plot.T - cx::clamp (-60.0f, 0.0f, db) / 60.0f * plot.H(); }

std::string dbText (float v) { return (v > 0.05f ? "+" : "") + cx::fixed (std::abs (v) < 0.05f ? 0.0f : v, 1) + " dB"; }
std::string msText (float v) { return v >= 1000.0f ? cx::fixed (v / 1000.0f, 2) + " s" : cx::fixed (v, v < 10.0f ? 1 : 0) + " ms"; }

// What stands under a knob
std::string valueText (FxPlugin& plug, int param)
{
    const auto v = plug.value (param);
    switch (param)
    {
        case Fx::sustain:    return cx::fixed (v, 1);
        case Fx::attack:     return cx::fixed (v, 1) + " ms";
        case Fx::fullAttack:
        case Fx::hold:       return msText (v);
        case Fx::release:    return plug.value (Fx::autoRelease) >= 0.5f ? tr ("Auto") : msText (v);
        case Fx::level:
        case Fx::threshold:  return dbText (v);
        case Fx::knee:       return cx::fixed (v, 1) + " dB";
        case Fx::ratio:      return (v >= Fx::infiniteRatio ? std::string ("\u221e") : cx::fixed (v, 1)) + " : 1";
        case Fx::range:      return v >= Fx::noRange ? tr ("No limit") : dbText (-v);
        case Fx::highPass:   return v <= Fx::highPassOff ? tr ("No filter") : std::to_string (cx::roundInt (v)) + " Hz";
        case Fx::lookahead:  return v < 0.05f ? tr ("Off") : cx::fixed (v, 1) + " ms";
        case Fx::lowPass:    return v >= Fx::lowPassOff ? tr ("No filter") : std::to_string (cx::roundInt (v)) + " Hz";
        case Fx::makeup:
        {
            if (plug.value (Fx::autoMakeup) < 0.5f)
                return dbText (v);
            std::vector<float> values;
            for (size_t i = 0; i < plug.fx->params.size(); ++i)
                values.push_back (plug.value ((int) i));
            return tr ("Auto") + " " + dbText (Fx::makeupDb (values.data()));
        }
        default:             return std::to_string (cx::roundInt (v)) + " %";
    }
}

// The last 3 seconds: the input, the output, and the reduction hanging from the top
class HistoryView final : public CControl
{
public:
    HistoryView (Fx& f, FxPlugin& p) : fx (f), plug (p) { SetIgnoreMouse (true); }

    void Draw (Canvas& g) override
    {
        const auto b = mRECT;
        Hud::drawFrame (g, b, Hud::cyan, "REDUCTION");
        const Rect plot (b.L + 14.0f, b.T + 22.0f, b.R - 14.0f, b.B - 10.0f);
        for (auto db : { -48.0f, -36.0f, -24.0f, -12.0f, 0.0f })
        {
            const auto y = std::floor (yForDb (plot, db));
            g.FillRect (Hud::alpha (Hud::cyan, 0.12f), Rect (plot.L, y, plot.R, y + 1.0f));
            if (db < 0.0f)
                Hud::drawText (g, Hud::font (9.0f, false, Hud::dim, Align::Far), std::to_string ((int) db).c_str(), Rect (plot.R - 24.0f, y - 10.0f, plot.R, y));
        }

        const auto columns = std::max (1, (int) plot.W());
        std::vector<Fx::History::Entry> shown ((size_t) columns);
        const auto& h = fx.history;
        const auto written = h.written.load();
        const auto window = 3.0 * fx.sampleRate / Fx::History::step;   // entries
        float most = 0.0f;
        for (int age = 0; age < std::min ({ written, Fx::History::capacity, (int) window }); ++age)
        {
            const auto e = h.entries[(size_t) ((written - 1 - age) % Fx::History::capacity)];
            // At 48 kHz an entry is about a pixel wide: it fills every column up to the next one
            const auto last = columns - 1 - (int) (age / window * columns), from = columns - (int) ((age + 1) / window * columns);
            for (int c = std::max (0, std::min (from, last)); c <= last; ++c)
            {
                auto& s = shown[(size_t) c];
                s = { std::max (s.in, e.in), std::max (s.out, e.out), std::max (s.reduction, e.reduction) };
            }
            most = std::max (most, e.reduction);
        }

        g.PathClear();
        g.PathMoveTo (plot.L, plot.T);
        for (int c = 0; c < columns; ++c)
            g.PathLineTo (plot.L + (float) c, yForDb (plot, -shown[(size_t) c].reduction));
        g.PathLineTo (plot.L + (float) (columns - 1), plot.T);
        g.PathClose();
        g.PathFill (Paint (Hud::alpha (Hud::cyan, 0.3f)));

        const auto line = [&] (float Fx::History::Entry::* level)
        {
            for (int c = 0; c < columns; ++c)
            {
                const auto x = plot.L + (float) c, y = yForDb (plot, cx::gainToDb (shown[(size_t) c].*level, -60.0f));
                c == 0 ? g.PathMoveTo (x, y) : g.PathLineTo (x, y);
            }
        };
        g.PathClear();
        line (&Fx::History::Entry::in);
        g.PathStroke (Paint (Hud::alpha (Hud::cyan, 0.7f)), 1.0f);
        Hud::neonStroke (g, [&] { line (&Fx::History::Entry::out); }, Hud::orange, 1.4f);

        const Rect legend (b.L + 16.0f, b.T + 5.0f, b.R - 16.0f, b.T + 17.0f);
        Hud::drawText (g, Hud::font (12.0f, true, Soft::ink), ((most >= 0.05f ? "-" : "") + cx::fixed (most, 1) + " dB").c_str(), legend);
        const auto key = plug.value (Fx::mode) >= 0.5f && plug.value (Fx::listen) >= 0.5f;
        Hud::spacedText (g, Hud::font (10.0f, true, Hud::orange, Align::Far), key ? "KEY" : "OUT", legend, 0.2f);
        Hud::spacedText (g, Hud::font (10.0f, true, Hud::cyan, Align::Far), "IN", Rect (legend.L, legend.T, legend.R - 50.0f, legend.B), 0.2f);
    }

protected:
    bool poll() override { return changed (seen, fx.history.written.load()) | changed (seenListen, plug.value (Fx::listen)); }

private:
    Fx& fx;
    FxPlugin& plug;
    int seen = -1;
    float seenListen = -1.0f;
};

// Output level against input level, with the threshold
void drawCurve (Canvas& g, const Rect& b, FxPlugin& plug)
{
    Hud::drawFrame (g, b, Hud::cyan, "CURVE");
    const Rect plot (b.L + 14.0f, b.T + 22.0f, b.R - 14.0f, b.B - 10.0f);
    const auto xForDb = [&plot] (float db) { return plot.L + (db + 60.0f) / 60.0f * plot.W(); };
    for (auto db : { -48.0f, -36.0f, -24.0f, -12.0f })
    {
        const auto x = std::floor (xForDb (db)), y = std::floor (yForDb (plot, db));
        g.FillRect (Hud::alpha (Hud::cyan, 0.12f), Rect (plot.L, y, plot.R, y + 1.0f));
        g.FillRect (Hud::alpha (Hud::cyan, 0.12f), Rect (x, plot.T, x + 1.0f, plot.B));
        Hud::drawText (g, Hud::font (9.0f, false, Hud::dim), std::to_string ((int) db).c_str(), Rect (x - 14.0f, plot.B - 11.0f, x + 14.0f, plot.B - 1.0f));
    }
    for (float db = -60.0f; db < 0.0f; db += 2.0f)   // no compression
        g.DrawLine (Hud::alpha (Hud::cyan, 0.5f), xForDb (db), yForDb (plot, db), xForDb (db + 1.0f), yForDb (plot, db + 1.0f), nullptr, 1.0f);

    std::vector<float> v;
    for (size_t i = 0; i < plug.fx->params.size(); ++i)
        v.push_back (plug.value ((int) i));
    const auto x = xForDb (v[Fx::threshold]);
    g.DrawLine (Hud::alpha (Hud::cyan, 0.6f), x, plot.T, x, plot.B, nullptr, 1.0f);
    Hud::neonStroke (g, [&]
    {
        for (float db = -60.0f; db <= 0.0f; db += 0.5f)
        {
            const auto y = yForDb (plot, db - Fx::fullReduction (db, v.data()));
            db == -60.0f ? g.PathMoveTo (xForDb (db), y) : g.PathLineTo (xForDb (db), y);
        }
    }, Hud::orange, 1.8f);
}
}

void buildUi (FxUi& ui)
{
    auto& fx = static_cast<Fx&> (ui.fx);
    auto& plug = ui.plug;
    ui.header (ui.bounds(), "COMPRESSOR", "CP-01");

    // Both modes' controls are there all the time, one set hidden
    auto simple = std::make_shared<std::vector<CControl*>>(), full = std::make_shared<std::vector<CControl*>>();
    constexpr float margin = 24.0f, graphTop = 52.0f, graphHeight = 230.0f, firstRow = 292.0f, rowHeight = 134.0f, knobSize = 100.0f;
    const auto knob = [&ui, &plug] (std::vector<CControl*>& set, int param, const char* name, const Box& cell)
    {
        auto& k = ui.knob (param, name, cell.withSizeKeepingCentre (knobSize, knobSize).withY (cell.y), ui.fx.params[(size_t) param].def);
        k.valueLine = [&plug, param] { return valueText (plug, param); };
        set.push_back (&k);
        return &k;
    };
    const auto caption = [&ui, full] (const char* text, const Box& r)
    {
        full->push_back (&ui.add (new Painter ([text] (Canvas& g, const Rect& area) { Hud::spacedText (g, Hud::font (11.0f, true, Soft::inkDim), text, area, 0.2f); }), r));
    };
    const auto button = [&ui, &plug, full] (const char* text, int param, float value, const Box& r)
    {
        auto& b = ui.add (new ParamButton (text, plug, param, value), r);
        full->push_back (&b);
        return &b;
    };

    // Simple: four knobs in a row
    {
        const auto w = ((float) simpleWidth - 2.0f * margin) / 4.0f;
        const std::pair<int, const char*> knobs[] { { Fx::sustain, "SUSTAIN" }, { Fx::attack, "ATTACK" }, { Fx::level, "LEVEL" }, { Fx::blend, "BLEND" } };
        auto x = margin;
        for (auto& [param, name] : knobs)
        {
            knob (*simple, param, name, Box (x, firstRow, w, knobSize));
            x += w;
        }
    }

    // Full: the curve, two rows of six, the sidechain
    const auto w = ((float) fullWidth - 2.0f * margin) / 6.0f;
    const auto cell = [w] (int column, float y) { return Box (margin + w * (float) column, y, w, knobSize); };
    const auto secondRow = firstRow + rowHeight, sidechainRow = secondRow + rowHeight + 12.0f;
    full->push_back (&ui.add (new Painter ([&plug] (Canvas& g, const Rect& r) { drawCurve (g, r, plug); }, [&plug]
    {
        std::string s;
        for (int p : { Fx::threshold, Fx::ratio, Fx::knee, Fx::range })
            s += cx::fixed (plug.value (p), 1) + " ";
        return s;
    }), Box (margin, graphTop, graphHeight, graphHeight)));

    int column = 0;
    for (auto& [param, name] : std::initializer_list<std::pair<int, const char*>> { { Fx::threshold, "THRESHOLD" }, { Fx::ratio, "RATIO" }, { Fx::fullAttack, "ATTACK" },
                                                                                { Fx::hold, "HOLD" }, { Fx::release, "RELEASE" }, { Fx::knee, "KNEE" } })
        knob (*full, param, name, cell (column++, firstRow));
    knob (*full, Fx::range, "RANGE", cell (0, secondRow));
    knob (*full, Fx::makeup, "MAKEUP", cell (1, secondRow));
    knob (*full, Fx::mix, "MIX", cell (3, secondRow));
    knob (*full, Fx::link, "STEREO LINK", cell (4, secondRow));

    const auto buttonsAt = [] (const Box& c) { return c.y + 36.0f; };
    const auto pair = [&] (const Box& c, int param, const char* first, const char* second, const char* name)
    {
        const auto half = c.w / 2.0f;
        button (first, param, 0.0f, Box (c.x, buttonsAt (c), half - 3.0f, 28.0f));
        auto* b = button (second, param, 1.0f, Box (c.x + half + 3.0f, buttonsAt (c), half - 3.0f, 28.0f));
        caption (name, Box (c.x - 10.0f, buttonsAt (c) + 38.0f, c.w + 20.0f, 14.0f));
        return b;
    };
    const auto autoCell = cell (2, secondRow);
    const auto half = autoCell.w / 2.0f;
    // wider than the cell: the knobs next to it leave a gap of 18 px, and the names are long
    button ("Makeup", Fx::autoMakeup, 1.0f, Box (autoCell.x - 6.0f, buttonsAt (autoCell), half + 4.0f, 28.0f))->textSize = 10.5f;
    auto* autoRelease = button ("Release", Fx::autoRelease, 1.0f, Box (autoCell.x + half + 2.0f, buttonsAt (autoCell), half + 4.0f, 28.0f));
    autoRelease->textSize = 10.5f;
    autoRelease->setTip ("Auto release: short peaks come back fast, a reduction that has lasted a while comes back slowly; RELEASE is not used");
    caption ("AUTO", Box (autoCell.x, buttonsAt (autoCell) + 38.0f, autoCell.w, 14.0f));
    pair (cell (5, secondRow), Fx::detector, "Peak", "RMS", "DETECTOR");

    full->push_back (&ui.add (new Painter ([] (Canvas& g, const Rect& r) { g.FillRect (Hud::alpha (Hud::cyan, 0.25f), r); }),
                              Box (margin, sidechainRow - 10.0f, (float) fullWidth - 2.0f * margin, 1.0f)));
    pair (Box (margin, sidechainRow, 150.0f, knobSize), Fx::sidechainOn, "Internal", "External", "SIDECHAIN")
        ->setTip ("External: the compressor reacts to the sidechain input (route another track to this track's sidechain)");
    knob (*full, Fx::highPass, "HIGH-PASS", cell (2, sidechainRow));
    knob (*full, Fx::lowPass, "LOW-PASS", cell (3, sidechainRow));
    const auto listenBox = Box (margin + 162.0f, buttonsAt (cell (0, sidechainRow)), 72.0f, 28.0f);
    button ("Listen", Fx::listen, 1.0f, listenBox)->setTip ("Hear what the detector hears, after the filters");
    caption ("KEY", Box (listenBox.x, listenBox.y + 38.0f, listenBox.w, 14.0f));
    knob (*full, Fx::lookahead, "LOOKAHEAD", cell (4, sidechainRow))
        ->setTip ("The sound is delayed by this much (the host is told) so that the compressor can start before a peak. Off: no delay");

    // In both modes, each in its place
    auto* history = &ui.add (new HistoryView (fx, plug), Box (0, 0, 1, 1));
    auto* power = &ui.power (Fx::power, Box (0, 0, 1, 1));
    auto* simpleButton = &ui.add (new ParamButton ("Simple", plug, Fx::mode, 0.0f), Box (0, 0, 1, 1));
    auto* fullButton = &ui.add (new ParamButton ("Full", plug, Fx::mode, 1.0f), Box (0, 0, 1, 1));

    const auto arrange = [editor = &ui.editor, simple, full, history, power, simpleButton, fullButton] (bool isFull)
    {
        for (auto* c : *simple) c->Hide (isFull);
        for (auto* c : *full) c->Hide (! isFull);
        const auto width = isFull ? fullWidth : simpleWidth, height = isFull ? fullHeight : simpleHeight;
        const auto right = (float) width;
        const auto graphLeft = isFull ? margin + graphHeight + 12.0f : margin;
        history->SetTargetAndDrawRECTs (Box (graphLeft, graphTop, right - margin - graphLeft, graphHeight).r());
        power->SetTargetAndDrawRECTs (Box (isFull ? right - margin - 72.0f : right / 2.0f - 36.0f, (float) height - (isFull ? 122.0f : 96.0f), 72.0f, 78.0f).r());
        simpleButton->SetTargetAndDrawRECTs (Box (right - 260.0f, 5.0f, 84.0f, 26.0f).r());
        fullButton->SetTargetAndDrawRECTs (Box (right - 170.0f, 5.0f, 84.0f, 26.0f).r());
        editor->setWindow (width, height);
    };
    auto shownMode = std::make_shared<int> (-1);
    const auto follow = [&plug, shownMode, arrange]   // the buttons, automation and loaded states all come through here
    {
        const auto now = cx::roundInt (plug.value (Fx::mode));
        if (now != *shownMode)
        {
            *shownMode = now;
            arrange (now == 1);
        }
        return std::string();
    };
    follow();
    ui.add (new Painter ([] (Canvas&, const Rect&) {}, follow), Box (0, 0, 1, 1));
}
