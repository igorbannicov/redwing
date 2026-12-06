#include "ParametricEQ.h"
#include "../Shared/FxRow.h"
#include "../Shared/ResponseView.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<ParametricEqFx>(); }

void buildUi (FxUi& ui)
{
    using Fx = ParametricEqFx;
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "PARAMETRIC EQ", "PQ-04");
    area.removeFromTop (12);

    // The response of the four bands with LEVEL
    auto* plug = &ui.plug;
    auto bandFilters = [plug] (double sampleRate)
    {
        std::array<dsp::Biquad, Fx::bands> f;
        for (int b = 0; b < Fx::bands; ++b)
        {
            const auto hz = std::min ((double) plug->value (Fx::freqOf (b)), sampleRate * 0.45);
            const auto g = cx::dbToGain (plug->value (Fx::gainOf (b)));
            const auto q = plug->value (Fx::qOf (b));
            if (b == 0)      f[0].makeLowShelf (sampleRate, hz, q, g);
            else if (b == 3) f[3].makeHighShelf (sampleRate, hz, q, g);
            else             f[(size_t) b].makePeak (sampleRate, hz, q, g);
        }
        return f;
    };
    ui.add (new ResponseView (ui.plug, Fx::power, { -18.0f, 18.0f, { -12.0f, -6.0f, 0.0f, 6.0f, 12.0f },
        [plug, bandFilters] (double hz, double sampleRate)
        {
            const auto w = 2.0 * cx::pi * hz / sampleRate;
            const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
            double gain = cx::dbToGain (plug->value (Fx::level));
            for (auto& c : bandFilters (sampleRate))
                gain *= std::abs (((double) c.b0 + (double) c.b1 * z1 + (double) c.b2 * z2) / (1.0 + (double) c.a1 * z1 + (double) c.a2 * z2));
            return cx::gainToDb ((float) gain, -100.0f);
        },
        [plug] { std::vector<float> hz; for (int b = 0; b < Fx::bands; ++b) hz.push_back (plug->value (Fx::freqOf (b))); return hz; },
        [plug] { std::vector<float> k; for (int i = 0; i < Fx::level + 1; ++i) k.push_back (plug->value (i)); return k; } }), area.removeFromTop (180));
    area.removeFromTop (12);

    // A row per setting, a column per band
    knobRow (ui, area.removeFromTop (118), { { Fx::gainOf (0), "LOW GAIN" }, { Fx::gainOf (1), "LO MID GAIN" }, { Fx::gainOf (2), "HI MID GAIN" }, { Fx::gainOf (3), "HIGH GAIN" } }, 78.0f);
    knobRow (ui, area.removeFromTop (118), { { Fx::freqOf (0), "LOW FREQ" }, { Fx::freqOf (1), "LO MID FREQ" }, { Fx::freqOf (2), "HI MID FREQ" }, { Fx::freqOf (3), "HIGH FREQ" } }, 78.0f);
    knobRow (ui, area.removeFromTop (118), { { Fx::qOf (0), "LOW Q" }, { Fx::qOf (1), "LO MID Q" }, { Fx::qOf (2), "HI MID Q" }, { Fx::qOf (3), "HIGH Q" } }, 78.0f);
    area.removeFromTop (8);

    auto bottom = area.removeFromBottom (78);
    ui.power (Fx::power, bottom.removeFromRight (90).withSizeKeepingCentre (72, 78));
    ui.knob (Fx::level, "LEVEL", bottom.removeFromLeft (110).withSizeKeepingCentre (78, 78).withY (bottom.y), ui.fx.params[Fx::level].def);
    duckKnobs (ui, bottom.reduced (10, 0));
}
