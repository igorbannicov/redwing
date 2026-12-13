#include "Meter.h"
#include "../Shared/FxUi.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<MeterFx>(); }

namespace
{
    constexpr int fftOrder = 12, fftSize = 1 << fftOrder;
    constexpr float minHz = 20.0f, maxHz = 20000.0f, floorDb = -90.0f;

    // The spectrum: in each column the loudest bin falling into it; it rises at once and falls slowly
    class Spectrum final : public CControl
    {
    public:
        explicit Spectrum (MeterFx& f) : fx (f), db ((size_t) fftSize / 2 + 1, floorDb) { SetIgnoreMouse (true); }

        void Draw (Canvas& g) override
        {
            Hud::drawFrame (g, mRECT, Hud::cyan, "SPECTRUM");
            const Rect p (mRECT.L + 14.0f, mRECT.T + 22.0f, mRECT.R - 14.0f, mRECT.B - 20.0f);
            const auto xFor = [&p] (double hz) { return p.L + (float) (std::log (hz / minHz) / std::log (maxHz / minHz)) * p.W(); };
            const auto hzFor = [&p] (float x) { return minHz * std::pow (maxHz / minHz, (x - p.L) / p.W()); };
            for (auto [hz, name] : { std::pair { 100.0, "100" }, std::pair { 1000.0, "1k" }, std::pair { 10000.0, "10k" } })
            {
                g.FillRect (Hud::alpha (Hud::cyan, 0.15f), Rect (xFor (hz), p.T, xFor (hz) + 1.0f, p.B));
                Hud::drawText (g, Hud::font (9.0f, false, Hud::dim), name, Rect (xFor (hz) - 20.0f, p.B + 4.0f, xFor (hz) + 20.0f, p.B + 16.0f));
            }
            const auto bin = fx.scope.sampleRate.load() / fftSize;
            g.PathClear();
            g.PathMoveTo (p.L, p.B);
            for (float x = p.L; x <= p.R; x += 1.0f)
            {
                const auto from = (size_t) cx::clamp (1.0, (double) db.size() - 1, hzFor (x) / bin);
                const auto to = (size_t) cx::clamp ((double) from, (double) db.size() - 1, hzFor (x + 1.0f) / bin);
                const auto loudest = *std::max_element (db.begin() + (long) from, db.begin() + (long) to + 1);
                g.PathLineTo (x, p.B - cx::clamp (0.0f, 1.0f, 1.0f - loudest / floorDb) * p.H());
            }
            g.PathLineTo (p.R, p.B);
            g.PathClose();
            g.PathFill (Paint::CreateLinearGradient (0.0f, p.T, 0.0f, p.B, { { Hud::alpha (Hud::cyan, 0.45f), 0.0f }, { Hud::alpha (Hud::cyan, 0.05f), 1.0f } }));
        }

    protected:
        bool poll() override
        {
            std::array<float, fftSize> samples;
            std::array<dsp::Fft::Complex, fftSize> in, out;
            fx.copyRecent (samples.data(), fftSize);
            for (int i = 0; i < fftSize; ++i)
                in[(size_t) i] = samples[(size_t) i] * (float) (0.5 - 0.5 * std::cos (2.0 * cx::pi * i / (fftSize - 1)));
            fft.perform (in.data(), out.data(), false);
            for (size_t k = 0; k < db.size(); ++k)
                db[k] = std::max (cx::gainToDb (std::abs (out[k]) * 4.0f / (float) fftSize, floorDb), db[k] - 1.5f);   // a Hann window halves the level: x2
            return true;
        }

    private:
        MeterFx& fx;
        dsp::Fft fft { fftOrder };
        std::vector<float> db;
    };

    std::string number (float x) { return x <= -100.0f ? std::string ("--") : cx::fixed (x, 1); }
}

void buildUi (FxUi& ui)
{
    auto& fx = static_cast<MeterFx&> (ui.fx);
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "METER", "MT-01");
    area.removeFromTop (16);

    struct Readout { const char* title; const char* unit; std::function<float()> value; };
    const Readout readouts[] { { "MOMENTARY", "LUFS", [&fx] { return fx.momentary(); } },
                               { "SHORT TERM", "LUFS", [&fx] { return fx.shortTerm(); } },
                               { "INTEGRATED", "LUFS", [&fx] { return fx.integrated(); } },
                               { "TRUE PEAK", "dBTP", [&fx] { return fx.truePeakDb(); } } };
    auto row = area.removeFromTop (96);
    const auto w = (row.w - 30.0f) / 4.0f;
    for (auto& r : readouts)
    {
        const auto cell = row.removeFromLeft (w);
        row.removeFromLeft (10.0f);
        const auto value = r.value;
        const auto title = r.title, unit = r.unit;
        ui.add (new Painter ([value, title, unit] (Canvas& g, const Rect& b)
        {
            Soft::raised (g, b, 10.0f);
            Hud::drawText (g, Hud::font (10.0f, true, Soft::inkDim), tr (title).c_str(), Rect (b.L, b.T + 10.0f, b.R, b.T + 26.0f));
            Hud::drawText (g, Hud::font (26.0f, true, Soft::ink), number (value()).c_str(), Rect (b.L, b.T + 34.0f, b.R, b.T + 68.0f));
            Hud::drawText (g, Hud::font (10.0f, false, Soft::inkDim), unit, Rect (b.L, b.T + 70.0f, b.R, b.T + 86.0f));
        }, [value] { return number (value()); }), cell);
    }
    area.removeFromTop (12);
    auto& reset = ui.add (new TextButton ("RESET"), area.removeFromTop (30).withSizeKeepingCentre (110, 30));
    reset.onClick = [&fx] { fx.reset(); };
    area.removeFromTop (12);

    ui.power (MeterFx::power, area.removeFromBottom (78).withSizeKeepingCentre (72, 78));
    area.removeFromBottom (10);
    ui.add (new Spectrum (fx), area);
}
