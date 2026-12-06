#include "SpectraEQ.h"
#include "../Shared/FxUi.h"
#include "../Shared/FxRow.h"
#include "../Shared/Ui/FileMenu.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<SpectraEqFx>(); }

namespace
{
    using Fx = SpectraEqFx;

    constexpr float minHz = 20.0f, maxHz = 20000.0f, rangeDb = 18.0f, spectrumFloorDb = -90.0f, spectrumCeilDb = -10.0f;
    constexpr int fftOrder = 12, fftSize = 1 << fftOrder;

    // What the graph and the knobs under it share: the selected band and the open menu
    struct State
    {
        int selected = 0;
        std::shared_ptr<ActionMenu> menu;
    };

    Color bandColour (int band) { return Color::FromHSLA (std::fmod ((float) band * 0.381966f, 1.0f), 0.72f, 0.5f); }

    // The curve, the live spectrum and the bands as nodes: drag a node for frequency and gain, wheel for Q,
    // double-click on empty space adds a band, on a node removes it, right-click opens its menu
    class SpectraGraph : public CControl
    {
    public:
        SpectraGraph (FxPlugin& p, Fx& f, std::shared_ptr<State> s) : plug (p), fx (f), state (std::move (s)), spectrumDb ((size_t) fftSize / 2 + 1, spectrumFloorDb)
        {
            window.resize ((size_t) fftSize);
            double sum = 0.0;
            for (int i = 0; i < fftSize; ++i)
                sum += window[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * cx::pi * i / (fftSize - 1)));
            for (auto& w : window) w *= (float) (fftSize / sum);
        }

        void Draw (Canvas& g) override
        {
            Hud::drawFrame (g, mRECT, Hud::cyan, "SPECTRUM / RESPONSE");
            g.PathClipRegion (plot());
            drawGraph (g, plot());
            g.PathClipRegion();
        }

        void OnMouseDown (float x, float y, const MouseMod& m) override
        {
            dragging = -1;
            const auto hit = nodeAt (x, y);
            if (hit < 0)
                return;
            state->selected = hit;
            SetDirty (false);
            if (m.R)
            {
                openMenu (hit, x, y);
                return;
            }
            dragging = hit;
            plug.beginGesture (Fx::at (hit, Fx::freq));
            if (Fx::hasGain (typeOf (hit)))
                plug.beginGesture (Fx::at (hit, Fx::gain));
        }

        void OnMouseDrag (float x, float y, float, float, const MouseMod&) override
        {
            if (dragging < 0)
                return;
            change (Fx::at (dragging, Fx::freq), hzFor (x));
            if (Fx::hasGain (typeOf (dragging)))
                change (Fx::at (dragging, Fx::gain), dbFor (y));
            SetDirty (false);
        }

        void OnMouseUp (float, float, const MouseMod&) override
        {
            if (dragging < 0)
                return;
            plug.endGesture (Fx::at (dragging, Fx::freq));
            if (Fx::hasGain (typeOf (dragging)))
                plug.endGesture (Fx::at (dragging, Fx::gain));
            dragging = -1;
        }

        void OnMouseDblClick (float x, float y, const MouseMod&) override
        {
            if (const auto hit = nodeAt (x, y); hit >= 0)
                plug.set (Fx::at (hit, Fx::on), 0.0f);
            else if (plot().Contains (x, y))
                addBand (hzFor (x), dbFor (y));
            SetDirty (false);
        }

        void OnMouseWheel (float x, float y, const MouseMod&, float d) override
        {
            auto band = nodeAt (x, y);
            if (band < 0 && isOn (state->selected))
                band = state->selected;
            if (band < 0)
                return;
            const auto at = Fx::at (band, Fx::q);
            plug.set (at, plug.value (at) * std::pow (1.12f, d));
            state->selected = band;
            SetDirty (false);
        }

    protected:
        bool poll() override
        {
            std::vector<float> key { (float) state->selected, plug.value (Fx::power), plug.value (Fx::output) };
            for (int b = 0; b < Fx::bands; ++b)
                if (isOn (b))
                    for (int s = 0; s < Fx::perBand; ++s)
                        key.push_back (plug.value (Fx::at (b, s)));
            auto dirty = changed (shownKey, key);

            const auto now = cx::millisHiRes();
            if (now - lastTick >= 1000.0 / 30.0)
            {
                lastTick = now;
                updateSpectrum();
                dirty = true;
            }
            return dirty;
        }

    private:
        Rect plot() const { return Rect (mRECT.L + 14.0f, mRECT.T + 20.0f, mRECT.R - 14.0f, mRECT.B - 8.0f); }
        double sampleRate() const { return fx.sampleRate > 0.0 ? fx.sampleRate : 48000.0; }
        bool isOn (int band) const { return plug.value (Fx::at (band, Fx::on)) >= 0.5f; }
        int typeOf (int band) const { return cx::roundInt (plug.value (Fx::at (band, Fx::type))); }

        float xFor (float hz) const { const auto p = plot(); return p.L + p.W() * std::log (hz / minHz) / std::log (maxHz / minHz); }
        float hzFor (float x) const { const auto p = plot(); return cx::clamp (minHz, maxHz, minHz * std::pow (maxHz / minHz, (x - p.L) / p.W())); }
        float yFor (float db) const { const auto p = plot(); return p.B - (cx::clamp (-rangeDb, rangeDb, db) + rangeDb) / (2.0f * rangeDb) * p.H(); }
        float dbFor (float y) const { const auto p = plot(); return cx::clamp (-rangeDb, rangeDb, (p.B - y) / p.H() * 2.0f * rangeDb - rangeDb); }

        Fx::Settings settingsOf (int band) const
        {
            Fx::Settings s;
            s.type = typeOf (band);
            s.slope = cx::roundInt (plug.value (Fx::at (band, Fx::slope)));
            s.freq = plug.value (Fx::at (band, Fx::freq));
            s.gain = plug.value (Fx::at (band, Fx::gain));
            s.q = plug.value (Fx::at (band, Fx::q));
            return s;
        }

        std::pair<float, float> nodePos (int band) const
        {
            const auto s = settingsOf (band);
            return { xFor (s.freq), yFor (Fx::hasGain (s.type) ? s.gain : 0.0f) };
        }

        // The topmost node under the mouse, -1 for none
        int nodeAt (float x, float y) const
        {
            for (int b = Fx::bands - 1; b >= 0; --b)
                if (isOn (b))
                {
                    const auto [nx, ny] = nodePos (b);
                    if (std::hypot (x - nx, y - ny) <= 10.0f)
                        return b;
                }
            return -1;
        }

        void change (int param, float value)
        {
            const auto& def = fx.params[(size_t) param];
            plug.changeDuringGesture (param, def.toNormalised (def.snap (value)));
        }

        void addBand (float hz, float db)
        {
            for (int b = 0; b < Fx::bands; ++b)
                if (! isOn (b))
                {
                    plug.set (Fx::at (b, Fx::type), (float) Fx::bell);
                    plug.set (Fx::at (b, Fx::freq), hz);
                    plug.set (Fx::at (b, Fx::gain), db);
                    plug.set (Fx::at (b, Fx::q), Fx::defaultQ (Fx::bell));
                    plug.set (Fx::at (b, Fx::dyn), 0.0f);
                    plug.set (Fx::at (b, Fx::on), 1.0f);
                    state->selected = b;
                    return;
                }
        }

        void openMenu (int band, float x, float y)
        {
            auto* plugin = &plug;
            auto menu = std::make_shared<ActionMenu>();
            auto& types = menu->submenu (menu->root, "Type", false);
            for (int t = 0; t < Fx::numTypes; ++t)
                menu->item (types, Fx::typeName (t), [plugin, band, t]
                {
                    plugin->set (Fx::at (band, Fx::type), (float) t);
                    plugin->set (Fx::at (band, Fx::q), Fx::defaultQ (t));
                }, typeOf (band) == t);
            menu->item (menu->root, "Dynamic", [plugin, band] { plugin->set (Fx::at (band, Fx::dyn), plugin->value (Fx::at (band, Fx::dyn)) >= 0.5f ? 0.0f : 1.0f); },
                        plug.value (Fx::at (band, Fx::dyn)) >= 0.5f, Fx::hasGain (typeOf (band)));
            menu->separator (menu->root);
            menu->item (menu->root, "Delete", [plugin, band] { plugin->set (Fx::at (band, Fx::on), 0.0f); });
            state->menu = menu;
            menu->show (*this, Rect (x, y, x + 1.0f, y + 1.0f));
        }

        void updateSpectrum()
        {
            std::vector<dsp::Fft::Complex> in ((size_t) fftSize), out ((size_t) fftSize);
            std::vector<float> samples ((size_t) fftSize);
            fx.copyRecentOutput (samples.data(), fftSize);
            for (int i = 0; i < fftSize; ++i)
                in[(size_t) i] = samples[(size_t) i] * window[(size_t) i];
            fft.perform (in.data(), out.data(), false);
            for (size_t k = 0; k < spectrumDb.size(); ++k)
            {
                const auto db = cx::gainToDb (std::abs (out[k]) * 4.0f / (float) fftSize, spectrumFloorDb);
                spectrumDb[k] = std::max (db, spectrumDb[k] - 1.5f);   // it rises at once and falls slowly
            }
        }

        void drawGraph (Canvas& g, const Rect& p)
        {
            const auto sr = sampleRate();
            const auto on = plug.value (Fx::power) >= 0.5f;
            const auto line = on ? Hud::orange : Hud::dim;
            auto yForSpectrum = [&] (float db) { return p.B - (cx::clamp (spectrumFloorDb, spectrumCeilDb, db) - spectrumFloorDb) / (spectrumCeilDb - spectrumFloorDb) * p.H(); };

            for (auto hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
            {
                const auto x = std::floor (xFor (hz));
                g.FillRect (Hud::alpha (Hud::cyan, 0.1f), Rect (x, p.T, x + 1.0f, p.B));
                const auto label = hz < 1000.0f ? std::to_string ((int) hz) : std::to_string ((int) (hz / 1000.0f)) + "k";
                Hud::drawText (g, Hud::font (9.0f, false, Hud::dim, Align::Near), label.c_str(), Rect (x + 2.0f, p.B - 11.0f, x + 32.0f, p.B - 1.0f));
            }
            for (auto db : { -12.0f, -6.0f, 0.0f, 6.0f, 12.0f })
            {
                const auto y = std::floor (yFor (db));
                g.FillRect (Hud::alpha (Hud::cyan, db == 0.0f ? 0.3f : 0.1f), Rect (p.L, y, p.R, y + 1.0f));
                const auto label = (db > 0.0f ? "+" : "") + std::to_string ((int) db);
                Hud::drawText (g, Hud::font (9.0f, false, Hud::dim, Align::Near), label.c_str(), Rect (p.L + 2.0f, y - 10.0f, p.L + 26.0f, y));
            }

            // The live spectrum of the output: in each column the loudest FFT bin falling into it
            g.PathClear();
            g.PathMoveTo (p.L, p.B);
            for (float x = p.L; x <= p.R; x += 1.0f)
            {
                const auto from = (size_t) cx::clamp (1.0, (double) spectrumDb.size() - 1, hzFor (x) / sr * fftSize);
                const auto to = (size_t) cx::clamp ((double) from, (double) spectrumDb.size() - 1, hzFor (x + 1.0f) / sr * fftSize);
                g.PathLineTo (x, yForSpectrum (*std::max_element (spectrumDb.begin() + (long) from, spectrumDb.begin() + (long) to + 1)));
            }
            g.PathLineTo (p.R, p.B);
            g.PathClose();
            g.PathFill (Paint::CreateLinearGradient (0.0f, p.T, 0.0f, p.B, { { Hud::alpha (Hud::cyan, 0.3f), 0.0f }, { Hud::alpha (Hud::cyan, 0.03f), 1.0f } }));

            std::vector<int> active;
            for (int b = 0; b < Fx::bands; ++b)
                if (isOn (b))
                    active.push_back (b);
            if (active.empty())
                Hud::drawText (g, Hud::font (13.0f, false, Hud::dim), tr ("Double-click to add a band").c_str(), Rect (p.L, p.T + p.H() * 0.62, p.R, p.T + p.H() * 0.78));

            // The selected band's own curve, filled
            const auto sel = state->selected;
            if (isOn (sel))
            {
                const auto s = settingsOf (sel);
                const auto zero = yFor (0.0f);
                g.PathClear();
                g.PathMoveTo (p.L, zero);
                for (float x = p.L; x <= p.R; x += 3.0f)
                    g.PathLineTo (x, yFor ((float) Fx::responseDb (s, sr, hzFor (x))));
                g.PathLineTo (p.R, zero);
                g.PathClose();
                g.PathFill (Paint (Hud::alpha (bandColour (sel), 0.25f)));
            }

            // The whole EQ: the bands' responses and OUTPUT added
            std::vector<Fx::Settings> all;
            for (auto b : active)
                all.push_back (settingsOf (b));
            const auto output = plug.value (Fx::output);
            auto total = [&] (float x)
            {
                auto db = (double) output;
                for (const auto& s : all)
                    db += Fx::responseDb (s, sr, hzFor (x));
                return yFor ((float) db);
            };
            auto curve = [&]
            {
                for (float x = p.L; x <= p.R; x += 3.0f)
                    x == p.L ? g.PathMoveTo (x, total (x)) : g.PathLineTo (x, total (x));
            };
            if (on)
                Hud::neonStroke (g, curve, line, 1.4f);
            else
            {
                g.PathClear();
                curve();
                g.PathStroke (Paint (line), 1.4f);
            }

            for (auto b : active)
            {
                const auto [x, y] = nodePos (b);
                const auto colour = on ? bandColour (b) : Hud::dim;
                if (b == sel)
                {
                    g.FillCircle (Hud::alpha (colour, 0.25f), x, y, 13.0f);
                    g.DrawCircle (Hud::white, x, y, 9.0f, nullptr, 1.5f);
                }
                g.FillCircle (colour, x, y, 7.0f);
                Hud::drawText (g, Hud::font (9.0f, true, Hud::white), std::to_string (b + 1).c_str(), Rect (x - 8.0f, y - 8.0f, x + 8.0f, y + 8.0f));
            }
        }

        FxPlugin& plug;
        Fx& fx;
        std::shared_ptr<State> state;
        dsp::Fft fft { fftOrder };
        std::vector<float> window, spectrumDb, shownKey;
        double lastTick = 0.0;
        int dragging = -1;
    };

    // A knob on one setting of the selected band
    ParamHooks bandHooks (FxUi& ui, const std::shared_ptr<State>& state, int setting)
    {
        const auto def = ui.fx.params[(size_t) Fx::at (0, setting)];
        ParamHooks h;
        auto* p = &ui.plug;
        auto param = [state, setting] { return Fx::at (state->selected, setting); };
        h.norm = [p, param] { return (double) p->param (param()).getValue(); };
        h.begin = [p, param] { p->beginGesture (param()); };
        h.end = [p, param] { p->endGesture (param()); };
        h.change = [p, param, def] (double n) { p->changeDuringGesture (param(), def.toNormalised (def.fromNormalised ((float) n))); };
        h.text = [def] (double n) { return def.text (def.fromNormalised ((float) n)) + (def.unit.empty() ? std::string() : " " + def.unit); };
        if (def.kind != ParamDef::boolean && def.labels.empty())
            h.fromText = [def] (const std::string& s, double& n)
            {
                float v = 0.0f;
                if (! def.parse (s, v))
                    return false;
                n = def.toNormalised (v);
                return true;
            };
        h.resetNorm = def.toNormalised (def.def);
        if (def.min < 0.0f && def.max > 0.0f)
            h.zeroNorm = def.toNormalised (0.0f);
        return h;
    }

    void bandKnob (FxUi& ui, const std::shared_ptr<State>& state, int setting, const char* label, const Box& r)
    {
        auto* plug = &ui.plug;
        const auto size = 76.0f;
        auto& k = ui.add (new Knob (bandHooks (ui, state, setting)), r.withSizeKeepingCentre (size, size).withY (r.y));
        k.label = label;
        k.colour = ui.accent;
        k.tick = k.ink = Hud::rgb (0xff4a566c);
        k.valueInk = Soft::inkDim;
        const auto& def = ui.fx.params[(size_t) Fx::at (0, setting)];
        k.valueLine = [plug, state, setting, def]
        {
            const auto v = plug->value (Fx::at (state->selected, setting));
            return def.text (v) + (def.unit.empty() ? std::string() : " " + def.unit);
        };
    }
}

void buildUi (FxUi& ui)
{
    auto state = std::make_shared<State>();
    auto* plug = &ui.plug;
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "SPECTRA EQ", "SQ-24");
    area.removeFromTop (14);
    ui.add (new SpectraGraph (ui.plug, static_cast<Fx&> (ui.fx), state), area.removeFromTop (372));
    area.removeFromTop (6);

    // OUTPUT and POWER on the right
    auto side = area.removeFromRight (104);
    const auto outputBox = side.removeFromTop (side.h / 3);
    const auto powerBox = side.removeFromTop (outputBox.h);
    ui.knob (Fx::output, "OUTPUT", outputBox.withSizeKeepingCentre (76, 76).withY (outputBox.y), ui.fx.params[Fx::output].def);
    ui.power (Fx::power, Box (powerBox.cx() - 36, powerBox.y + 7, 72, 78));

    // Rows for the selected band: its filter and its dynamics; then the sidechain: the dynamic bands listen to it, and the ducking
    auto filterRow = area.removeFromTop (area.h / 3);
    auto dynamicRow = area.removeFromTop (filterRow.h);
    auto duckRow = area;
    const auto cellW = (area.w - 150.0f) / 4.0f;

    auto first = filterRow.removeFromLeft (150);
    ui.add (new Painter ([plug, state] (Canvas& g, const Rect& r)
    {
        const auto band = state->selected;
        const auto isOn = plug->value (Fx::at (band, Fx::on)) >= 0.5f;
        Hud::spacedText (g, Hud::font (12.0f, true, isOn ? Soft::ink : Soft::inkDim), tr ("BAND") + " " + std::to_string (band + 1) + (isOn ? std::string() : " (" + tr ("OFF") + ")"), r, 0.1f);
    }, [plug, state] { return std::to_string (state->selected) + (plug->value (Fx::at (state->selected, Fx::on)) >= 0.5f ? "1" : "0"); }),
        Box (first.x, first.y + 2, first.w, 18));

    auto* typeButton = new TextButton ({});
    typeButton->dynamicText = [plug, state] { return std::string (Fx::typeName (cx::roundInt (plug->value (Fx::at (state->selected, Fx::type))))); };
    typeButton->onClick = [typeButton, plug, state]
    {
        auto menu = std::make_shared<ActionMenu>();
        for (int t = 0; t < Fx::numTypes; ++t)
            menu->item (menu->root, Fx::typeName (t), [plug, state, t]
            {
                plug->set (Fx::at (state->selected, Fx::type), (float) t);
                plug->set (Fx::at (state->selected, Fx::q), Fx::defaultQ (t));
            }, cx::roundInt (plug->value (Fx::at (state->selected, Fx::type))) == t);
        state->menu = menu;
        menu->show (*typeButton, typeButton->mRECT);
    };
    ui.add (typeButton, Box (first.x + 15, first.y + 26, first.w - 30, 32));

    bandKnob (ui, state, Fx::freq, "FREQ", filterRow.removeFromLeft (cellW));
    bandKnob (ui, state, Fx::gain, "GAIN", filterRow.removeFromLeft (cellW));
    bandKnob (ui, state, Fx::q, "Q", filterRow.removeFromLeft (cellW));
    bandKnob (ui, state, Fx::slope, "SLOPE", filterRow.removeFromLeft (cellW));

    auto dynFirst = dynamicRow.removeFromLeft (150);
    ui.add (new PowerButton ([plug, state] { return plug->value (Fx::at (state->selected, Fx::dyn)) >= 0.5f; },
                             [plug, state] (bool on) { plug->set (Fx::at (state->selected, Fx::dyn), on ? 1.0f : 0.0f); }, "DYNAMIC"),
            Box (dynFirst.cx() - 36, dynFirst.y + 7, 72, 78));
    bandKnob (ui, state, Fx::threshold, "THRESHOLD", dynamicRow.removeFromLeft (cellW));
    bandKnob (ui, state, Fx::range, "RANGE", dynamicRow.removeFromLeft (cellW));
    bandKnob (ui, state, Fx::attack, "ATTACK", dynamicRow.removeFromLeft (cellW));
    bandKnob (ui, state, Fx::release, "RELEASE", dynamicRow.removeFromLeft (cellW));

    auto scFirst = duckRow.removeFromLeft (150);
    auto& scButton = ui.add (new PowerButton ([plug] { return plug->value (Fx::sidechainSwitch) >= 0.5f; },
                                              [plug] (bool on) { plug->set (Fx::sidechainSwitch, on ? 1.0f : 0.0f); }, "BANDS: SC"),
                             Box (scFirst.cx() - 36, scFirst.y + 7, 72, 78));
    scButton.setTip ("The dynamic bands listen to the sidechain input instead of the guitar");
    duckKnobs (ui, duckRow, 76.0f);
}
