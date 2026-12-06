#include "GraphicEQ.h"
#include "../Shared/FxRow.h"

std::unique_ptr<Effect> createEffect() { return std::make_unique<GraphicEQFx>(); }

namespace
{
    constexpr float minHz = 20.0f, maxHz = 20000.0f, curveRangeDb = 18.0f, spectrumFloorDb = -90.0f;
    constexpr int fftOrder = 12, fftSize = 1 << fftOrder;

    // The live spectrum of the output and the EQ's response from the faders (with LEVEL); dots at the bands' centres
    class EqGraph : public CControl
    {
    public:
        EqGraph (GraphicEQFx& f, FxPlugin& p) : fx (f), plug (p), spectrumDb ((size_t) fftSize / 2 + 1, spectrumFloorDb)
        {
            SetIgnoreMouse (true);
            // Hann window normalised to a sum of N, as the old version's spectrum used
            window.resize ((size_t) fftSize);
            double sum = 0.0;
            for (int i = 0; i < fftSize; ++i)
                sum += window[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * cx::pi * i / (fftSize - 1)));
            for (auto& w : window) w *= (float) (fftSize / sum);
        }

        void Draw (Canvas& g) override
        {
            Hud::drawFrame (g, mRECT, Hud::cyan, "SPECTRUM / RESPONSE");
            const Rect plot (mRECT.L + 14.0f, mRECT.T + 20.0f, mRECT.R - 14.0f, mRECT.B - 8.0f);
            g.PathClipRegion (plot);
            drawGraph (g, plot);
            g.PathClipRegion();
        }

    protected:
        bool poll() override
        {
            const auto now = cx::millisHiRes();
            if (now - lastTick < 1000.0 / 30.0) return false;
            lastTick = now;

            // The spectrum of the last 4096 output samples; it falls slowly, rises at once
            std::vector<dsp::Fft::Complex> in ((size_t) fftSize), out ((size_t) fftSize);
            std::vector<float> samples ((size_t) fftSize);
            fx.copyRecentOutput (samples.data(), fftSize);
            for (int i = 0; i < fftSize; ++i)
                in[(size_t) i] = samples[(size_t) i] * window[(size_t) i];
            fft.perform (in.data(), out.data(), false);
            for (size_t k = 0; k < spectrumDb.size(); ++k)
            {
                const auto db = cx::gainToDb (std::abs (out[k]) * 4.0f / (float) fftSize, spectrumFloorDb);
                spectrumDb[k] = std::max (db, spectrumDb[k] - 2.0f);
            }
            return true;
        }

    private:
        void drawGraph (Canvas& g, const Rect& plot)
        {
            const auto sampleRate = fx.sampleRate > 0.0 ? fx.sampleRate : 48000.0;
            auto xFor = [&] (float hz) { return plot.L + plot.W() * std::log (hz / minHz) / std::log (maxHz / minHz); };
            auto hzFor = [&] (float x) { return minHz * std::pow (maxHz / minHz, (x - plot.L) / plot.W()); };
            auto yForCurve = [&] (float db) { return plot.B - (cx::clamp (-curveRangeDb, curveRangeDb, db) + curveRangeDb) / (2.0f * curveRangeDb) * plot.H(); };
            auto yForSpectrum = [&] (float db) { return plot.B - (cx::clamp (spectrumFloorDb, 0.0f, db) - spectrumFloorDb) / -spectrumFloorDb * plot.H(); };

            // Grid: frequencies and the curve's dB
            for (auto hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
            {
                const auto x = std::floor (xFor (hz));
                g.FillRect (Hud::alpha (Hud::cyan, 0.1f), Rect (x, plot.T, x + 1.0f, plot.B));
                const auto label = hz < 1000.0f ? std::to_string ((int) hz) : std::to_string ((int) (hz / 1000.0f)) + "k";
                Hud::drawText (g, Hud::font (9.0f, false, Hud::dim, Align::Near), label.c_str(), Rect (x + 2.0f, plot.B - 11.0f, x + 32.0f, plot.B - 1.0f));
            }
            for (auto db : { -12.0f, -6.0f, 0.0f, 6.0f, 12.0f })
            {
                const auto y = std::floor (yForCurve (db));
                g.FillRect (Hud::alpha (Hud::cyan, db == 0.0f ? 0.3f : 0.1f), Rect (plot.L, y, plot.R, y + 1.0f));
                const auto label = (db > 0.0f ? "+" : "") + std::to_string ((int) db);
                Hud::drawText (g, Hud::font (9.0f, false, Hud::dim, Align::Near), label.c_str(), Rect (plot.L + 2.0f, y - 10.0f, plot.L + 26.0f, y));
            }

            // The live spectrum: in each column the loudest FFT bin falling into it
            g.PathClear();
            g.PathMoveTo (plot.L, plot.B);
            for (float x = plot.L; x <= plot.R; x += 1.0f)
            {
                const auto from = (size_t) cx::clamp (1.0, (double) spectrumDb.size() - 1, hzFor (x) / sampleRate * fftSize);
                const auto to = (size_t) cx::clamp ((double) from, (double) spectrumDb.size() - 1, hzFor (x + 1.0f) / sampleRate * fftSize);
                const auto db = *std::max_element (spectrumDb.begin() + (long) from, spectrumDb.begin() + (long) to + 1);
                g.PathLineTo (x, yForSpectrum (db));
            }
            g.PathLineTo (plot.R, plot.B);
            g.PathClose();
            g.PathFill (Paint::CreateLinearGradient (0.0f, plot.T, 0.0f, plot.B, { { Hud::alpha (Hud::cyan, 0.4f), 0.0f }, { Hud::alpha (Hud::cyan, 0.03f), 1.0f } }));

            // The EQ's response from the faders' positions
            std::array<dsp::Biquad, GraphicEQFx::numBands> bands;
            for (int b = 0; b < GraphicEQFx::numBands; ++b)
                bands[(size_t) b].makePeak (sampleRate, GraphicEQFx::frequencies[(size_t) b], GraphicEQFx::bandQ, cx::dbToGain (plug.value (b)));
            auto responseDb = [&] (float hz)
            {
                double gain = cx::dbToGain (plug.value (GraphicEQFx::level));
                const auto w = 2.0 * cx::pi * hz / sampleRate;
                const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
                for (auto& c : bands)
                    gain *= std::abs (((double) c.b0 + (double) c.b1 * z1 + (double) c.b2 * z2) / (1.0 + (double) c.a1 * z1 + (double) c.a2 * z2));
                return cx::gainToDb ((float) gain, -100.0f);
            };
            Hud::neonStroke (g, [&]
            {
                for (float x = plot.L; x <= plot.R; x += 2.0f)
                {
                    const auto y = yForCurve (responseDb (hzFor (x)));
                    x == plot.L ? g.PathMoveTo (x, y) : g.PathLineTo (x, y);
                }
            }, Hud::orange, 2.0f);
            for (int b = 0; b < GraphicEQFx::numBands; ++b)
            {
                const auto hz = GraphicEQFx::frequencies[(size_t) b];
                const auto x = xFor (hz), y = yForCurve (responseDb (hz));
                g.FillCircle (Hud::panel, x, y, 3.5f);
                g.DrawCircle (Hud::orange, x, y, 3.5f, nullptr, 1.5f);
            }
        }

        GraphicEQFx& fx;
        FxPlugin& plug;
        dsp::Fft fft { fftOrder };
        std::vector<float> window, spectrumDb;
        double lastTick = 0.0;
    };
}

void buildUi (FxUi& ui)
{
    auto& fx = static_cast<GraphicEQFx&> (ui.fx);
    auto* plug = &ui.plug;
    auto area = ui.bounds().reduced (24, 18);
    ui.header (area.removeFromTop (34), "GRAPHIC EQ", "EQ-7");
    area.removeFromTop (14);
    ui.add (new EqGraph (fx, ui.plug), area.removeFromTop (190));
    area.removeFromTop (12);
    auto bottom = area.removeFromBottom (78);
    ui.power (GraphicEQFx::power, bottom.removeFromRight (90).withSizeKeepingCentre (72, 78));
    duckKnobs (ui, bottom);
    area.removeFromBottom (8);

    // The faders in a row, LEVEL apart on the right (cyan); over each its value, under it the band (or LEVEL)
    area.removeFromTop (18);
    area.removeFromBottom (18);
    const auto levelColumn = area.removeFromRight (area.w / (GraphicEQFx::numBands + 1));
    area.removeFromRight (8);
    const auto width = area.w / GraphicEQFx::numBands;
    std::vector<Box> boxes;
    for (int i = 0; i < GraphicEQFx::numBands; ++i)
        boxes.push_back (area.removeFromLeft (width).withSizeKeepingCentre (40, area.h));
    boxes.push_back (levelColumn.withSizeKeepingCentre (40, levelColumn.h));

    for (int i = 0; i <= GraphicEQFx::numBands; ++i)
    {
        auto& f = ui.fader (i, boxes[(size_t) i], 0.0);
        const auto isLevel = i == GraphicEQFx::numBands;
        if (isLevel)
            f.colour = Hud::rgb (0xff3d9bff);
        const auto hz = isLevel ? 0.0f : GraphicEQFx::frequencies[(size_t) i];
        const auto name = isLevel ? std::string ("LEVEL") : hz < 1000.0f ? std::to_string ((int) hz) : cx::fixed (hz / 1000.0f, 1) + "k";
        const auto b = boxes[(size_t) i];
        const auto colour = isLevel ? Hud::rgb (0xff1f6fd0) : Hud::rgb (0xffd0560f);
        // The value over the fader changes, so it is a readout of its own; the name is painted once
        ui.add (new Painter ([plug, i, colour] (Canvas& g, const Rect& r)
        {
            const auto v = plug->value (i);
            Hud::drawText (g, Hud::font (12.0f, true, colour), ((v > 0.05f ? "+" : "") + cx::fixed (v, 1)).c_str(), r);
        }, [plug, i] { return cx::fixed (plug->value (i), 1); }), Box (b.x - 14, b.y - 18, b.w + 28, 16));
        ui.paint ([b, name] (Canvas& g)
        {
            Hud::spacedText (g, Hud::font (12.0f, true, Soft::ink), name, Rect (b.x - 14, b.bottom() + 2, b.right() + 14, b.bottom() + 18), 0.1f);
        });
    }
}
