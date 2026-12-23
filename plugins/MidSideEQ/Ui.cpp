#include "MidSideEQ.h"
#include "../Shared/FxRow.h"
#include "../Shared/ResponseView.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<MidSideEqFx>(); }

void buildUi (FxUi& ui)
{
    using Fx = MidSideEqFx;
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (22), "MID-SIDE EQ", "MS-01");
    area.removeFromTop (8);

    auto* plug = &ui.plug;
    for (int path = 0; path < 2; ++path)
    {
        // The response of the path's three bands with its level
        auto values = [plug] { std::vector<float> v; for (int i = 0; i < Fx::power; ++i) v.push_back (plug->value (i)); return v; };
        ui.add (new ResponseView (ui.plug, Fx::power, { -18.0f, 18.0f, { -12.0f, 0.0f, 12.0f },
            [values, path] (double hz, double sampleRate)
            {
                const auto v = values();
                dsp::Biquad f[3];
                Fx::makeFilters (f, sampleRate, v.data(), path);
                const auto w = 2.0 * cx::pi * hz / sampleRate;
                const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
                double gain = cx::dbToGain (v[(size_t) Fx::at (path, Fx::level)]);
                dsp::Biquad cut[2];
                if (path == 1 && Fx::monoBelowOn (v.data()))
                    Fx::makeMonoBelow (cut, sampleRate, v.data());
                for (auto* c : { &f[0], &f[1], &f[2], &cut[0], &cut[1] })
                    gain *= std::abs (((double) c->b0 + (double) c->b1 * z1 + (double) c->b2 * z2) / (1.0 + (double) c->a1 * z1 + (double) c->a2 * z2));
                return cx::gainToDb ((float) gain, -100.0f);
            },
            [values, path] { const auto v = values(); return std::vector<float> { v[(size_t) Fx::at (path, Fx::lowFreq)], v[(size_t) Fx::at (path, Fx::midFreq)], v[(size_t) Fx::at (path, Fx::highFreq)] }; },
            values } ), area.removeFromTop (96));
        area.removeFromTop (6);

        static const char* const labels[2][Fx::perPath] {
            { "MID LO GAIN", "MID LO FREQ", "MID PK GAIN", "MID PK FREQ", "MID PK Q", "MID HI GAIN", "MID HI FREQ", "MID LEVEL" },
            { "SIDE LO GAIN", "SIDE LO FREQ", "SIDE PK GAIN", "SIDE PK FREQ", "SIDE PK Q", "SIDE HI GAIN", "SIDE HI FREQ", "SIDE LEVEL" } };
        auto name = [&] (int setting) { return labels[path][setting]; };
        knobRow (ui, area.removeFromTop (100), { { Fx::at (path, Fx::lowGain), name (Fx::lowGain) }, { Fx::at (path, Fx::midGain), name (Fx::midGain) },
                                                  { Fx::at (path, Fx::highGain), name (Fx::highGain) }, { Fx::at (path, Fx::level), name (Fx::level) } }, 66.0f);
        knobRow (ui, area.removeFromTop (100), { { Fx::at (path, Fx::lowFreq), name (Fx::lowFreq) }, { Fx::at (path, Fx::midFreq), name (Fx::midFreq) },
                                                  { Fx::at (path, Fx::midQ), name (Fx::midQ) }, { Fx::at (path, Fx::highFreq), name (Fx::highFreq) } }, 66.0f);
        area.removeFromTop (10);
    }

    auto bottom = area.removeFromBottom (78);
    ui.power (Fx::power, bottom.withSizeKeepingCentre (72, 78));
    ui.knob (Fx::monoBelow, "MONO BELOW", bottom.removeFromLeft (148).withSizeKeepingCentre (66, 66).withY (bottom.y), ui.fx.params[Fx::monoBelow].def);
}
