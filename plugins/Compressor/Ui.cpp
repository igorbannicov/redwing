#include "Compressor.h"
#include "../Shared/FxUi.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<CompressorFx>(); }

void buildUi (FxUi& ui)
{
    auto& fx = static_cast<CompressorFx&> (ui.fx);
    auto* plug = &ui.plug;
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "COMPRESSOR", "CP-01");
    area.removeFromTop (16);

    // SUSTAIN, ATTACK, LEVEL and BLEND in a row; under each its name and value
    auto row = area.removeFromTop (150);
    const auto w = row.w / 4;
    const std::tuple<int, const char*, double> knobs[] { { CompressorFx::sustain, "SUSTAIN", 5.0 }, { CompressorFx::attack, "ATTACK", 1.0 },
                                                          { CompressorFx::level, "LEVEL", 0.0 }, { CompressorFx::blend, "BLEND", 100.0 } };
    for (auto& [param, name, reset] : knobs)
    {
        auto& k = ui.knob (param, name, row.removeFromLeft (w).withSizeKeepingCentre (108, 108).withY (row.y), reset);
        const auto p = param;
        k.valueLine = [plug, p]
        {
            const auto v = plug->value (p);
            switch (p)
            {
                case CompressorFx::sustain: return cx::fixed (v, 1);
                case CompressorFx::attack:  return cx::fixed (v, 1) + " ms";
                case CompressorFx::level:   return (v > 0.05f ? "+" : "") + cx::fixed (v, 1) + " dB";
                default:                    return std::to_string (cx::roundInt (v)) + " %";
            }
        };
    }
    area.removeFromTop (18);

    // Gain reduction: segments left to right, 0-20 dB, falling back slowly
    const auto meterArea = area.removeFromTop (14);
    auto shown = std::make_shared<float> (0.0f);
    auto last = std::make_shared<double> (0.0);
    ui.add (new Painter ([shown] (Canvas& g, const Rect& r)
    {
        const auto db = *shown;
        Hud::spacedText (g, Hud::font (12.0f, true, Soft::ink, Align::Near), "GR", Rect (r.L, r.T, r.L + 36.0f, r.B), 0.25f);
        Hud::drawText (g, Hud::font (12.0f, true, Soft::inkDim, Align::Far), ("-" + cx::fixed (db, 1) + " dB").c_str(), Rect (r.R - 76.0f, r.T, r.R, r.B));
        const Rect bar (r.L + 40.0f, r.T, r.R - 84.0f, r.B);
        Soft::fillGradient (g, bar.GetPadded (3.0f), 6.0f, Soft::screenTop, Soft::screenBottom);
        const int segments = 20;
        const auto step = bar.W() / (float) segments;
        for (int i = 0; i < segments; ++i)
        {
            const auto lit = db >= 20.0f * ((float) i + 0.5f) / (float) segments;
            const auto c = i >= 15 ? Hud::red : i >= 10 ? Hud::rgb (0xffffb020) : Hud::orange;
            g.FillRect (lit ? c : Hud::alpha (c, 0.1f), Rect (bar.L + step * (float) i + 1.0f, bar.T, bar.L + step * (float) (i + 1) - 1.0f, bar.B));
        }
    }, [&fx, shown, last]
    {
        const auto now = cx::millisHiRes();
        if (now - *last >= 1000.0 / 30.0)
        {
            *last = now;
            *shown = std::max (fx.takeReduction(), *shown - 1.0f);
        }
        return cx::fixed (*shown, 2);
    }), meterArea);

    // The graph, the power switch at the bottom
    ui.power (CompressorFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.scope (area);
}
