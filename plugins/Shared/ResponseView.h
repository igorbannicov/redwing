#pragma once

#include "FxUi.h"

// The filter's / EQ's response curve over the frequency (20 Hz - 20 kHz, log), dB on the vertical axis. The plugin gives
// the response in dB at a frequency, the frequencies for the dots and a key that changes when the curve does.
// Greyed out while the effect is off.
class ResponseView : public CControl
{
public:
    struct Setup
    {
        float minDb, maxDb;
        std::vector<float> gridDb;
        std::function<float (double hz, double sampleRate)> responseDb;
        std::function<std::vector<float>()> dotsHz;
        std::function<std::vector<float>()> key;
    };

    ResponseView (FxPlugin& p, int powerParam, Setup s) : plug (p), power (powerParam), setup (std::move (s)) { SetIgnoreMouse (true); }

    void Draw (Canvas& g) override
    {
        Hud::drawFrame (g, mRECT, Hud::cyan, "RESPONSE");
        const Rect plot (mRECT.L + 14.0f, mRECT.T + 20.0f, mRECT.R - 14.0f, mRECT.B - 8.0f);
        g.PathClipRegion (plot);
        drawGraph (g, plot);
        g.PathClipRegion();
    }

protected:
    bool poll() override
    {
        auto now = setup.key();
        now.push_back (plug.value (power));
        return changed (shown, now);
    }

private:
    static constexpr float minHz = 20.0f, maxHz = 20000.0f;

    void drawGraph (Canvas& g, const Rect& plot) const
    {
        const auto sampleRate = plug.fx->sampleRate > 0.0 ? plug.fx->sampleRate : 48000.0;
        const auto on = plug.value (power) >= 0.5f;
        const auto line = on ? Hud::orange : Hud::dim;
        auto xFor = [&] (float hz) { return plot.L + plot.W() * std::log (hz / minHz) / std::log (maxHz / minHz); };
        auto hzFor = [&] (float x) { return minHz * std::pow (maxHz / minHz, (x - plot.L) / plot.W()); };
        auto yFor = [&] (float db) { return plot.B - (cx::clamp (setup.minDb, setup.maxDb, db) - setup.minDb) / (setup.maxDb - setup.minDb) * plot.H(); };

        for (auto hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        {
            const auto x = std::floor (xFor (hz));
            g.FillRect (Hud::alpha (Hud::cyan, 0.1f), Rect (x, plot.T, x + 1.0f, plot.B));
            const auto label = hz < 1000.0f ? std::to_string ((int) hz) : std::to_string ((int) (hz / 1000.0f)) + "k";
            Hud::drawText (g, Hud::font (9.0f, false, Hud::dim, Align::Near), label.c_str(), Rect (x + 2.0f, plot.B - 11.0f, x + 32.0f, plot.B - 1.0f));
        }
        for (auto db : setup.gridDb)
        {
            const auto y = std::floor (yFor (db));
            g.FillRect (Hud::alpha (Hud::cyan, db == 0.0f ? 0.3f : 0.1f), Rect (plot.L, y, plot.R, y + 1.0f));
            const auto label = (db > 0.0f ? "+" : "") + std::to_string ((int) db);
            Hud::drawText (g, Hud::font (9.0f, false, Hud::dim, Align::Near), label.c_str(), Rect (plot.L + 2.0f, y - 10.0f, plot.L + 26.0f, y));
        }

        g.PathClear();
        g.PathMoveTo (plot.L, plot.B);
        for (float x = plot.L; x <= plot.R; x += 2.0f)
            g.PathLineTo (x, yFor (setup.responseDb (hzFor (x), sampleRate)));
        g.PathLineTo (plot.R, plot.B);
        g.PathClose();
        g.PathFill (Paint::CreateLinearGradient (0.0f, plot.T, 0.0f, plot.B, { { Hud::alpha (on ? Hud::cyan : Hud::dim, on ? 0.35f : 0.18f), 0.0f }, { Hud::alpha (on ? Hud::cyan : Hud::dim, 0.03f), 1.0f } }));
        auto curve = [&]
        {
            for (float x = plot.L; x <= plot.R; x += 2.0f)
            {
                const auto y = yFor (setup.responseDb (hzFor (x), sampleRate));
                x == plot.L ? g.PathMoveTo (x, y) : g.PathLineTo (x, y);
            }
        };
        if (on)
            Hud::neonStroke (g, curve, line, 2.0f);
        else
        {
            g.PathClear();
            curve();
            g.PathStroke (Paint (line), 2.0f);
        }

        for (auto hz : setup.dotsHz())
        {
            const auto x = xFor (hz), y = yFor (setup.responseDb (hz, sampleRate));
            g.FillCircle (Hud::panel, x, y, 3.5f);
            g.DrawCircle (line, x, y, 3.5f, nullptr, 1.5f);
        }
    }

    FxPlugin& plug;
    int power;
    Setup setup;
    std::vector<float> shown;
};
