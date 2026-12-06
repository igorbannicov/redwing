#pragma once

#include "Controls.h"

// Live displays in the HUD style. All of them only read (parameters, the output tap) and redraw on a timer.
namespace Visual
{
    // Light inset plate the displays draw into; returns the area inside it
    inline Rect drawInset (Canvas& g, const Rect& r)
    {
        const auto plate = r.GetPadded (-0.5f);
        Hud::inset (g, plate, 8.0f);
        return r.GetPadded (-6.0f, -5.0f, -6.0f, -5.0f);
    }

    // A polyline through points (x, y) as the current path
    inline void polyline (Canvas& g, const std::vector<std::pair<float, float>>& pts)
    {
        g.PathClear();
        for (size_t i = 0; i < pts.size(); ++i)
            i == 0 ? g.PathMoveTo (pts[i].first, pts[i].second) : g.PathLineTo (pts[i].first, pts[i].second);
    }

    // Fill under a line down to `bottom` with a vertical cyan fade, then the line in neon
    inline void filledLine (Canvas& g, const std::vector<std::pair<float, float>>& pts, const Rect& plot, float width)
    {
        if (pts.size() < 2)
            return;
        g.PathClear();
        g.PathMoveTo (pts.front().first, plot.B);
        for (auto& p : pts) g.PathLineTo (p.first, p.second);
        g.PathLineTo (pts.back().first, plot.B);
        g.PathClose();
        g.PathFill (Paint::CreateLinearGradient (0, plot.T, 0, plot.B, { { Hud::alpha (Hud::cyan, 0.3f), 0.0f }, { Hud::alpha (Hud::cyan, 0.03f), 1.0f } }));
        Hud::neonStroke (g, [&] { polyline (g, pts); }, Hud::accent, width);
    }
}

// What an oscillator plays. Wavetable: the table's frames as a stack going back in depth, the frame at Position
// bright in its place, a position scale under it; drag up/down on the display to move Position (Shift: finer).
// Basic waves: one cycle across the display.
class WaveView : public CControl
{
public:
    WaveView (Editor& e, int oscIndex) : CControl (e), osc (oscIndex) {}

    void Draw (Canvas& g) override
    {
        auto plot = Visual::drawInset (g, mRECT).GetPadded (-6.0f, -4.0f, -6.0f, -4.0f);
        const auto wave = (int) shown[0];
        const auto lit = shown[2] > 0.0f ? Hud::accent : Hud::dim;
        const auto& table = ed.model.getTable (osc);

        // One cycle of the frame at pos, fitted into box
        auto cycle = [&] (float pos, const Rect& b)
        {
            std::vector<std::pair<float, float>> pts;
            for (int i = 0; i <= 160; ++i)
            {
                const auto t = (float) i / 160.0f;
                const auto phase = std::fmod (t, 1.0f);
                const auto v = wave == wavetable ? table.sample (pos, phase, 0.0f) : naiveSample (wave, phase);
                pts.push_back ({ b.L + t * b.W(), b.MH() - v * b.H() * 0.5f });
            }
            return pts;
        };

        if (wave != wavetable)
        {
            const auto b = plot.GetPadded (-plot.W() * 0.06f, -plot.H() * 0.18f, -plot.W() * 0.06f, -plot.H() * 0.18f);
            g.FillRect (Hud::alpha (Hud::cyan, 0.15f), Rect (plot.L, std::floor (b.MH()), plot.R, std::floor (b.MH()) + 1.0f));
            const auto pts = cycle (0.0f, b);
            Hud::neonStroke (g, [&] { Visual::polyline (g, pts); }, lit, 1.6f);
            return;
        }

        // Depth: the last frame sits up and to the right of the first
        const auto pos = shown[5];   // with modulation, while a note plays
        const auto knobPos = shown[1];
        const auto text = "FRAME " + std::to_string (1 + cx::roundInt (pos * (float) (table.frames - 1))) + " / " + std::to_string (table.frames);
        Hud::drawText (g, Hud::font (11.0f, true, Hud::dim, Align::Near, VAlign::Top), text.c_str(),
                    Rect (plot.L, plot.T, plot.R, plot.T + 14.0f));
        plot.T += 14.0f;
        const Rect scale (plot.L, plot.B - 14.0f, plot.R, plot.B);
        plot.B -= 14.0f;
        const auto depthX = plot.W() * 0.25f, depthY = -plot.H() * 0.36f;
        const Rect front (plot.L, plot.B - plot.H() * 0.64f + 4.0f, plot.R - depthX, plot.B - 4.0f);
        const auto frames = cx::clamp (2, 16, table.frames);
        for (int k = frames - 1; k >= 0; --k)
        {
            const auto t = (float) k / (float) (frames - 1);
            Visual::polyline (g, cycle (t, front.GetTranslated (depthX * t, depthY * t)));
            g.PathStroke (Paint (Hud::alpha (Hud::cyan, 0.10f + 0.22f * (1.0f - t))), 1.0f);
        }
        const auto pts = cycle (pos, front.GetTranslated (depthX * pos, depthY * pos));
        Hud::neonStroke (g, [&] { Visual::polyline (g, pts); }, lit, 1.6f);

        // Position scale: the knob's place (outline) and the played frame (filled)
        g.FillRect (Hud::alpha (Hud::cyan, 0.3f), Rect (scale.L, scale.MH() - 1.0f, scale.R, scale.MH() + 1.0f));
        if (std::abs (pos - knobPos) > 0.002f)
        {
            const auto x = scale.L + knobPos * scale.W();
            g.DrawRect (Hud::alpha (Hud::text, 0.6f), Rect (x - 3.0f, scale.MH() - 6.0f, x + 3.0f, scale.MH() + 6.0f));
        }
        const auto x = scale.L + pos * scale.W();
        g.FillRect (lit, Rect (x - 2.0f, scale.MH() - 5.0f, x + 2.0f, scale.MH() + 5.0f));
    }

    void OnMouseDown (float, float y, const MouseMod&) override
    {
        downY = y;
        dragStart = ed.norm (posParam());
        ed.plug.beginGesture (posParam());
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    }

    void OnMouseDrag (float, float y, float, float, const MouseMod& m) override
    {
        const auto range = m.S ? 2000.0f : 200.0f;
        ed.plug.changeDuringGesture (posParam(), cx::clamp (0.0f, 1.0f, dragStart - (y - downY) / range));
    }

    void OnMouseOver (float x, float y, const MouseMod& m) override
    {
        CControl::OnMouseOver (x, y, m);
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    }

    void OnMouseOut() override
    {
        CControl::OnMouseOut();
        setMouseCursor (juce::MouseCursor::NormalCursor);
    }

protected:
    void onUp (float, float, const MouseMod&) override { ed.plug.endGesture (posParam()); }

    bool poll() override
    {
        if (! every (30.0))
            return false;
        // Position as played: the knob plus the matrix slots on it, with the sources of the newest voice
        auto played = ed.value (posParam());
        const auto dest = osc == 0 ? dstOsc1Pos : dstOsc2Pos;
        for (int i = 0; i < numModSlots; ++i)
            if (ed.choice (Pid::modDst (i)) == dest)
                if (const auto v = ed.engine.getControllers().live (ed.choice (Pid::modSrc (i))))
                    played += ed.value (Pid::modAmt (i)) * *v;
        const std::array<float, 6> now { ed.value (Pid::osc (osc, Pid::wave)), ed.value (posParam()), ed.value (Pid::osc (osc, Pid::level)),
                                         ed.value (Pid::osc (osc, Pid::table)), (float) std::hash<std::string>() (ed.model.getUserTableName (osc)),
                                         cx::clamp (0.0f, 1.0f, played) };
        return changed (shown, now);
    }

private:
    int posParam() const { return Pid::osc (osc, Pid::pos); }

    int osc;
    float dragStart = 0.0f, downY = 0.0f;
    std::array<float, 6> shown { -1.0f };
};

// ADSR shape of the envelope shown on the faders (amp, filter or mod), with its curve; the sustain part is a fixed width
class EnvGraph : public CControl
{
public:
    explicit EnvGraph (Editor& e) : CControl (e) { SetIgnoreMouse (true); }

    void setEnvelope (int which) { envelope = which; SetDirty (false); }   // 0 amp, 1 filter, 2 mod

    void Draw (Canvas& g) override
    {
        const auto plot = Visual::drawInset (g, mRECT).GetPadded (-4.0f, -8.0f, -4.0f, -8.0f);
        const auto a = shown[0], d = shown[1], sus = shown[2], r = shown[3];
        const auto power = 1.0f + 4.0f * shown[4];
        const auto hold = (a + d + r) * 0.35f + 0.05f;
        const auto total = a + d + hold + r;
        auto x = [&] (float t) { return plot.L + t / total * plot.W(); };
        auto y = [&] (float v) { return plot.B - v * plot.H(); };

        // Each segment as the envelope plays it (Envelope's curve)
        std::vector<std::pair<float, float>> pts { { x (0), y (0) } };
        constexpr int steps = 24;
        for (int i = 1; i <= steps; ++i)
        {
            const auto p = (float) i / steps;
            pts.push_back ({ x (a * p), y (1.0f - std::pow (1.0f - p, power)) });
        }
        for (int i = 1; i <= steps; ++i)
        {
            const auto p = (float) i / steps;
            pts.push_back ({ x (a + d * p), y (sus + (1.0f - sus) * std::pow (1.0f - p, power)) });
        }
        pts.push_back ({ x (a + d + hold), y (sus) });
        for (int i = 1; i <= steps; ++i)
        {
            const auto p = (float) i / steps;
            pts.push_back ({ x (a + d + hold + r * p), y (sus * std::pow (1.0f - p, power)) });
        }
        g.PathClear();
        g.PathMoveTo (pts[0].first, pts[0].second);
        for (auto& p : pts) g.PathLineTo (p.first, p.second);
        g.PathClose();
        g.PathFill (Paint::CreateLinearGradient (0, plot.T, 0, plot.B, { { Hud::alpha (Hud::accent, 0.25f), 0.0f }, { Hud::alpha (Hud::accent, 0.02f), 1.0f } }));
        Hud::neonStroke (g, [&] { Visual::polyline (g, pts); }, Hud::accent, 1.5f);

        const float marks[] { a * 0.5f, a + d * 0.5f, a + d + hold * 0.5f, a + d + hold + r * 0.5f };
        const char* names[] { "A", "D", "S", "R" };
        for (int i = 0; i < 4; ++i)
            Hud::drawText (g, Hud::font (11.0f, true, Hud::alpha (Hud::cyan, 0.8f)), names[i], Rect (x (marks[i]) - 10, plot.B - 4, x (marks[i]) + 10, plot.B + 8));
        const char* names3[] { "AMP", "FILTER", "MOD" };
        Hud::drawText (g, Hud::font (11.0f, true, Hud::alpha (Hud::cyan, 0.8f), Align::Far, VAlign::Top), names3[envelope],
                    Rect (plot.L, plot.T, plot.R, plot.T + 12));
    }

    // The first parameter (attack) and the curve of each envelope
    static int firstOf (int which) { return which == 0 ? Pid::aAttack : which == 1 ? Pid::fAttack : Pid::mAttack; }
    static int curveOf (int which) { return which == 0 ? Pid::aCurve : which == 1 ? Pid::fCurve : Pid::mCurve; }

protected:
    bool poll() override
    {
        const auto first = firstOf (envelope);
        return changed (shown, std::array<float, 6> { ed.value (first), ed.value (first + 1), ed.value (first + 2), ed.value (first + 3),
                                                      ed.value (curveOf (envelope)), (float) envelope });
    }

private:
    int envelope = 0;
    std::array<float, 6> shown {};
};

// Both LFOs over the last two seconds at their rates (synced ones at the tempo), scrolling
class LfoView : public CControl
{
public:
    explicit LfoView (Editor& e) : CControl (e) { SetIgnoreMouse (true); }

    void Draw (Canvas& g) override
    {
        const auto plot = Visual::drawInset (g, mRECT).GetPadded (-2.0f, -6.0f, -2.0f, -6.0f);
        g.FillRect (Hud::alpha (Hud::cyan, 0.15f), Rect (plot.L, std::floor (plot.MH()), plot.R, std::floor (plot.MH()) + 1.0f));

        const auto now = cx::millisHiRes() / 1000.0;
        const auto bpm = ed.engine.getControllers().bpm.load();
        const int shapes[] { Pid::lfoShape, Pid::lfo2Shape }, rates[] { Pid::lfoRate, Pid::lfo2Rate };
        const int syncs[] { Pid::lfoSync, Pid::lfo2Sync }, divs[] { Pid::lfoDiv, Pid::lfo2Div };
        const Color colours[] { Hud::cyan, Hud::accent };

        for (int n = 0; n < 2; ++n)
        {
            const auto hz = ed.value (syncs[n]) >= 0.5f ? bpm / 60.0f / lfoDivisions[(size_t) ed.choice (divs[n])].second : ed.value (rates[n]);
            const auto shape = ed.choice (shapes[n]);

            std::vector<std::pair<float, float>> pts;
            for (int i = 0; i <= 200; ++i)
            {
                const auto t = now - 2.0 + 2.0 * i / 200.0;   // seconds
                const auto cycles = t * hz;
                const auto phase = (float) (cycles - std::floor (cycles));
                float v;
                switch (shape)
                {
                    case 0:  v = std::sin (cx::twoPi * phase); break;
                    case 1:  v = 4.0f * std::abs (phase - 0.5f) - 1.0f; break;
                    case 2:  v = 2.0f * phase - 1.0f; break;
                    case 3:  v = phase < 0.5f ? 1.0f : -1.0f; break;
                    default: v = cx::Random ((uint64_t) (std::floor (cycles) * 7919.0 + n + 1e6)).nextFloat() * 2.0f - 1.0f;   // S&H
                }
                pts.push_back ({ plot.L + plot.W() * (float) i / 200.0f, plot.MH() - v * plot.H() * 0.45f });
            }
            Hud::neonStroke (g, [&] { Visual::polyline (g, pts); }, colours[n], 1.2f);
        }

        Hud::drawText (g, Hud::font (11.0f, true, Hud::cyan, Align::Near, VAlign::Top), "LFO 1", Rect (plot.L, plot.T, plot.R, plot.T + 12));
        Hud::drawText (g, Hud::font (11.0f, true, Hud::accent, Align::Near, VAlign::Top), "LFO 2", Rect (plot.L + 56, plot.T, plot.R, plot.T + 12));
    }

protected:
    bool poll() override { return every (30.0); }
};

// Output level over the last 3 seconds (peaks, dB scale) — shows the arp, gate and envelopes at work
class LevelHistory : public CControl
{
public:
    explicit LevelHistory (Editor& e) : CControl (e) { SetIgnoreMouse (true); }

    void Draw (Canvas& g) override
    {
        auto plot = Visual::drawInset (g, mRECT).GetPadded (-8.0f);
        plot.R -= 28.0f;
        auto yForDb = [&] (float db) { return plot.B + (cx::clamp (-60.0f, 0.0f, db) + 60.0f) / 60.0f * (plot.T - plot.B); };

        for (auto db : { -48.0f, -24.0f, -12.0f, -6.0f, 0.0f })
        {
            const auto y = std::floor (yForDb (db));
            g.FillRect (Hud::alpha (Hud::cyan, 0.12f), Rect (plot.L, y, plot.R, y + 1.0f));
            Hud::drawText (g, Hud::font (10.0f, false, Hud::dim, Align::Near), std::to_string ((int) db).c_str(), Rect (plot.R + 4.0f, y - 6.0f, plot.R + 30.0f, y + 6.0f));
        }

        const auto& tap = ed.engine.tap;
        const auto count = cx::clamp (2, OutputTap::numLevels, (int) (3.0 * tap.sampleRate.load() / OutputTap::chunk));
        const auto written = tap.levelsWritten.load();
        std::vector<std::pair<float, float>> pts;
        for (int i = 0; i < count; ++i)
        {
            const auto index = written - count + i;
            const auto level = index >= 0 ? tap.levels[index % OutputTap::numLevels] : 0.0f;
            pts.push_back ({ plot.L + plot.W() * (float) i / (float) (count - 1), yForDb (cx::gainToDb (level, -60.0f)) });
        }
        Visual::filledLine (g, pts, plot, 1.3f);
    }

protected:
    bool poll() override { return every (30.0); }
};

// Oscilloscope: the newest output, aligned on a rising zero crossing so a held note stands still
class Scope : public CControl
{
public:
    explicit Scope (Editor& e) : CControl (e) { SetIgnoreMouse (true); }

    void Draw (Canvas& g) override
    {
        const auto plot = Visual::drawInset (g, mRECT).GetPadded (-8.0f);
        const auto grid = Hud::alpha (Hud::cyan, 0.12f);
        for (int i = 1; i < 8; ++i)
        {
            const auto x = std::floor (plot.L + plot.W() * (float) i / 8.0f);
            g.FillRect (grid, Rect (x, plot.T, x + 1.0f, plot.B));
        }
        for (auto v : { -0.5f, 0.0f, 0.5f })
        {
            const auto y = std::floor (plot.MH() - v * plot.H());
            g.FillRect (grid, Rect (plot.L, y, plot.R, y + 1.0f));
        }

        constexpr int shownSamples = 1024, total = 4096;
        const auto& tap = ed.engine.tap;
        tap.read (buffer.data(), total);
        auto start = total - shownSamples;
        for (int i = total - shownSamples - 1; i > total - shownSamples - 2048 && i > 0; --i)
            if (buffer[(size_t) i - 1] < 0.0f && buffer[(size_t) i] >= 0.0f)
            {
                start = i;
                break;
            }

        std::vector<std::pair<float, float>> pts;
        for (int i = 0; i < shownSamples; ++i)
        {
            const auto v = cx::clamp (-1.0f, 1.0f, buffer[(size_t) (start + i)]);
            pts.push_back ({ plot.L + plot.W() * (float) i / (float) shownSamples, plot.MH() - v * plot.H() });   // full height = +-0.5
        }
        g.PathClipRegion (plot);
        Hud::neonStroke (g, [&] { Visual::polyline (g, pts); }, Hud::accent, 1.3f);
        g.PathClipRegion();

        Hud::drawText (g, Hud::font (10.0f, false, Hud::dim, Align::Far, VAlign::Bottom),
                    (cx::fixed (shownSamples * 1000.0 / tap.sampleRate.load(), 1) + " ms").c_str(), plot.GetPadded (-2.0f));
    }

protected:
    bool poll() override { return every (30.0); }

private:
    std::array<float, 4096> buffer {};
};

// Spectrum of the output: 4096-point FFT, log frequency 20 Hz .. 20 kHz, peaks fall back slowly
class Spectrum : public CControl
{
public:
    explicit Spectrum (Editor& e) : CControl (e)
    {
        SetIgnoreMouse (true);
        shown.fill (-120.0f);
        for (int i = 0; i < fftSize; ++i)   // Hann
            window[(size_t) i] = 0.5f - 0.5f * std::cos (cx::twoPi * (float) i / (float) (fftSize - 1));
    }

    void Draw (Canvas& g) override
    {
        if (dirty)
            analyse();

        auto plot = Visual::drawInset (g, mRECT).GetPadded (-8.0f);
        plot.B -= 12.0f;
        const auto sr = (float) ed.engine.tap.sampleRate.load();
        auto xForHz = [&] (float hz) { return plot.L + plot.W() * std::log (hz / 20.0f) / std::log (1000.0f); };
        auto yForDb = [&] (float db) { return plot.B + (cx::clamp (-96.0f, 0.0f, db) + 96.0f) / 96.0f * (plot.T - plot.B); };

        const auto grid = Hud::alpha (Hud::cyan, 0.12f);
        for (auto hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
        {
            const auto x = std::floor (xForHz (hz));
            g.FillRect (grid, Rect (x, plot.T, x + 1.0f, plot.B));
            const auto text = hz >= 1000.0f ? std::to_string ((int) (hz / 1000.0f)) + "k" : std::to_string ((int) hz);
            Hud::drawText (g, Hud::font (10.0f, false, Hud::dim), text.c_str(), Rect (x - 20, plot.B + 2, x + 20, plot.B + 14));
        }
        for (auto db : { -72.0f, -48.0f, -24.0f })
        {
            const auto y = std::floor (yForDb (db));
            g.FillRect (grid, Rect (plot.L, y, plot.R, y + 1.0f));
            Hud::drawText (g, Hud::font (10.0f, false, Hud::dim, Align::Near), std::to_string ((int) db).c_str(), Rect (plot.L + 2, y - 12, plot.L + 32, y));
        }

        std::vector<std::pair<float, float>> pts;
        for (int px = 0; px <= (int) plot.W(); px += 2)
        {
            const auto hz = 20.0f * std::pow (1000.0f, (float) px / plot.W());
            const auto bin = cx::clamp (1, fftSize / 2 - 1, (int) (hz / sr * (float) fftSize));
            pts.push_back ({ plot.L + (float) px, yForDb (shown[(size_t) bin]) });
        }
        Visual::filledLine (g, pts, plot, 1.2f);
    }

protected:
    bool poll() override
    {
        if (! every (30.0))
            return false;
        dirty = true;
        return true;
    }

private:
    static constexpr int fftOrder = 12, fftSize = 1 << fftOrder;

    void analyse()
    {
        dirty = false;
        ed.engine.tap.read (data.data(), fftSize);
        for (int i = 0; i < fftSize; ++i)
            data[(size_t) i] *= window[(size_t) i];
        std::fill (data.begin() + fftSize, data.end(), 0.0f);
        fft.magnitudes (data.data());

        for (int i = 0; i < fftSize / 2; ++i)
        {
            const auto db = cx::gainToDb (data[(size_t) i] * 4.0f / (float) fftSize, -120.0f);   // Hann gain 0.5
            shown[(size_t) i] = std::max (db, shown[(size_t) i] - 1.5f);
        }
    }

    bool dirty = true;
    Fft fft { fftOrder };
    std::array<float, fftSize> window {};
    std::array<float, fftSize * 2> data {};
    std::array<float, fftSize / 2> shown {};
};
