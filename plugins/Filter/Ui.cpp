#include "Filter.h"
#include "../Shared/ResponseView.h"
#include "../Shared/FxRow.h"

// One source for three plugins: FILTER_TYPE 0 = High Pass, 1 = Low Pass, 2 = Band Pass
std::unique_ptr<Effect> createEffect() { return std::make_unique<FilterFx> (FILTER_TYPE); }

void buildUi (FxUi& ui)
{
    auto* plug = &ui.plug;
    auto area = ui.bounds().reduced (24, 18);
    const char* titles[] { "HIGH PASS", "LOW PASS", "BAND PASS" };
    const char* codes[] { "HP-01", "LP-01", "BP-01" };
    ui.header (area.removeFromTop (34), titles[FILTER_TYPE], codes[FILTER_TYPE]);
    area.removeFromTop (16);

    // FREQ and RESONANCE (and SLOPE of the high and low pass) in a row, under each its name and value
    auto row = area.removeFromTop (150);
    const auto knobs = FILTER_TYPE == 2 ? 2 : 3;
    const auto size = FILTER_TYPE == 2 ? 108.0f : 96.0f;
    const auto w = row.w / (float) knobs;
    const auto& fx = ui.fx;
    auto& freq = ui.knob (FilterFx::freq, "FREQ", row.removeFromLeft (w).withSizeKeepingCentre (size, size).withY (row.y), fx.params[FilterFx::freq].def);
    freq.valueLine = [plug]
    {
        const auto hz = plug->value (FilterFx::freq);
        return hz >= 1000.0f ? cx::fixed (hz / 1000.0f, 2) + " kHz" : std::to_string (cx::roundInt (hz)) + " Hz";
    };
    auto& res = ui.knob (FilterFx::resonance, "RESONANCE", row.removeFromLeft (w).withSizeKeepingCentre (size, size).withY (row.y), fx.params[FilterFx::resonance].def);
    res.valueLine = [plug] { return cx::fixed (plug->value (FilterFx::resonance), 2); };
    if (FILTER_TYPE != 2)
        ui.knob (FilterFx::slope, "SLOPE", row.removeFromLeft (w).withSizeKeepingCentre (size, size).withY (row.y), fx.params[FilterFx::slope].def);
    area.removeFromTop (14);

    auto bottom = area.removeFromBottom (78);
    ui.power (FilterFx::power, bottom.removeFromRight (90).withSizeKeepingCentre (72, 78));
    duckKnobs (ui, bottom);
    area.removeFromBottom (10);
    // The response from FREQ, RESONANCE and SLOPE: the cascade of the filter's stages (bilinear prewarping as in dsp::Svf)
    ui.add (new ResponseView (ui.plug, FilterFx::power, { -36.0f, 24.0f, { -24.0f, -12.0f, 0.0f, 12.0f },
        [plug] (double hz, double sampleRate)
        {
            const auto cutoff = std::min ((double) plug->value (FilterFx::freq), sampleRate * 0.45);
            const auto q = (double) plug->value (FilterFx::resonance);
            const auto s = std::tan (cx::pi * hz / sampleRate) / std::tan (cx::pi * cutoff / sampleRate);   // relative to the cutoff
            const std::complex<double> j (0.0, s);
            const auto order = FilterFx::orderFor (FILTER_TYPE, FILTER_TYPE == 2 ? 0.0f : plug->value (FilterFx::slope));
            std::complex<double> h (1.0);
            if (FILTER_TYPE == 2)
                h = (j / q) / (j * j + j / q + 1.0);
            else
            {
                if (order % 2 == 1)
                    h = FILTER_TYPE == 0 ? j / (j + 1.0) : 1.0 / (j + 1.0);
                for (int k = 0; k < order / 2; ++k)
                {
                    const auto stageQ = (double) FilterFx::stageQ (FILTER_TYPE, order, k, (float) q);
                    h *= (FILTER_TYPE == 0 ? j * j : std::complex<double> (1.0)) / (j * j + j / stageQ + 1.0);
                }
            }
            return cx::gainToDb ((float) std::abs (h), -100.0f);
        },
        [plug] { return std::vector<float> { plug->value (FilterFx::freq) }; },
        [plug] { return std::vector<float> { plug->value (FilterFx::freq), plug->value (FilterFx::resonance), FILTER_TYPE == 2 ? 0.0f : plug->value (FilterFx::slope) }; } }), area);
}
