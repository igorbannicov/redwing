#pragma once

#include "KitView.h"
#include <set>

// Mixer strip of one kit channel (mic), the part under its controls: the plate, the channel's name and the level
// meter. The knobs, fader, buttons and output box are their own controls on top.
class MicStrip : public CControl
{
public:
    MicStrip (Editor& e, int micIndex) : CControl (e), mic (micIndex) { SetIgnoreMouse (true); }

    Rect meterArea;

    void setName (const std::string& n) { name = Names::channelTitle (n); SetDirty (false); }

    void setLevel (float peak)   // linear, decays in the strip
    {
        const auto next = std::max (peak, level * 0.85f);
        if (std::abs (next - level) > 1.0e-4f)
        {
            level = next;
            SetDirty (false);
        }
    }

    void Draw (Canvas& g) override
    {
        Hud::fillChamfered (g, mRECT.GetPadded (-2.0f, 0.0f, -2.0f, 0.0f), 8.0f, Hud::alpha (Hud::brighter (Hud::panel, 0.15f), 0.6f));
        drawName (g, Rect (mRECT.L + 4.0f, mRECT.T + 4.0f, mRECT.R - 4.0f, mRECT.T + 32.0f));

        // Meter: -60..+6 dB, cyan to the accent blue to red
        g.FillRect (Hud::background, meterArea);
        const auto db = cx::gainToDb (level, -60.0f);
        const auto frac = cx::clamp (0.0f, 1.0f, (db + 60.0f) / 66.0f);
        if (frac > 0.0f)
        {
            const Rect bar (meterArea.L, meterArea.B - meterArea.H() * frac, meterArea.R, meterArea.B);
            Hud::fillStops (g, [&] { g.PathRect (bar); }, bar, true, meterArea.B, meterArea.T,
                            { { Hud::cyan, 0.0f }, { Hud::accent, 0.75f }, { Hud::red, 1.0f } });
        }
    }

    const int mic;

private:
    // Up to two lines: "SNARE BOTTOM", "OH LEFT"
    void drawName (Canvas& g, const Rect& r)
    {
        const auto font = Hud::font (11.5f, true, Hud::text);
        Rect m;
        if (g.MeasureText (font, name.c_str(), m) <= r.W() || name.find (' ') == std::string::npos)
        {
            Hud::drawText (g, font, name.c_str(), r);
            return;
        }
        const auto cut = name.find (' ', name.size() / 2) != std::string::npos ? name.find (' ', name.size() / 2) : name.rfind (' ');
        Hud::drawText (g, font, name.substr (0, cut).c_str(), r.GetFromTop (r.H() / 2).GetTranslated (0, 1.0f));
        Hud::drawText (g, font, name.substr (cut + 1).c_str(), r.GetFromBottom (r.H() / 2).GetTranslated (0, -1.0f));
    }

    std::string name;
    float level = 0.0f;
};

// Step grid of the chosen groove: a row per note (named after the kit's instrument), cells by velocity, the
// playing step lit; the pattern (with the cycle's crash) and, with fills on, the fill bar after it
class GrooveGrid : public CControl
{
public:
    explicit GrooveGrid (Editor& e) : CControl (e) { SetIgnoreMouse (true); }

    void Draw (Canvas& g) override
    {
        const auto& list = Grooves::all();
        if (groove < 0 || groove >= (int) list.size())
            return;
        const auto& gr = list[(size_t) groove];
        const auto steps = gr.steps();
        const auto every = Grooves::fillEveryBars[cx::clamp (0, 2, fills)];
        const auto columns = Grooves::displayColumns (gr, every);

        std::map<int, std::vector<float>> cells;   // note -> velocity per column
        Grooves::forDisplay (gr, every, [&] (int col, int note, float v)
        {
            auto& row = cells[note];
            row.resize ((size_t) columns, 0.0f);
            row[(size_t) col] = std::max (row[(size_t) col], v);
        });

        // Rows from the cymbals down to the kick
        static const int order[] = { 49, 57, 59, 56, 75, 52, 54, 55, 58, 51, 53, 46, 80, 42, 78, 44, 73,
                                     38, 40, 37, 39, 48, 47, 43, 41, 36, 35 };
        std::vector<int> rowsNotes;
        for (auto n : order)
            if (cells.count (n) > 0)
                rowsNotes.push_back (n);
        for (auto& [n, row] : cells)
            if (std::find (rowsNotes.begin(), rowsNotes.end(), n) == rowsNotes.end())
                rowsNotes.push_back (n);

        auto r = box();
        const auto header = r.removeFromTop (30.0f);
        Hud::drawText (g, Hud::font (22.0f, true, Hud::text, Align::Near), cx::upper (std::string (gr.category) + " / " + gr.name).c_str(), header.r());
        const auto bars = steps / gr.barSteps;
        const auto meter = (gr.stepsPerQuarter == 2 || gr.stepsPerQuarter == 3 ? std::to_string (gr.barSteps) + "/8"
                            : gr.barSteps % 4 == 0 ? std::to_string (gr.barSteps / 4) + "/4" : std::to_string (gr.barSteps / 2) + "/8")
                         + (bars > 1 ? ", " + std::to_string (bars) + tr (" bars") : std::string());
        Hud::drawText (g, Hud::font (14.0f, false, Hud::dim, Align::Far), meter.c_str(), header.r());
        if (fill)
            Hud::drawText (g, Hud::font (14.0f, true, Hud::accentText, Align::Far), tr ("FILL"), header.withTrimmedRight (110.0f).r());
        r.removeFromTop (22.0f);

        const auto labelW = 140.0f;
        const auto rows = (int) rowsNotes.size();
        const auto rowH = std::min (40.0f, (r.h - 22.0f) / (float) std::max (1, rows));
        const auto cellW = (r.w - labelW) / (float) columns;
        const auto gridX = r.x + labelW;

        // Section captions over the columns
        Hud::drawText (g, Hud::font (11.0f, true, Hud::alpha (Hud::cyan, 0.8f), Align::Near),
                       every > 0 ? tr ("PATTERN  (CRASH ON THE FIRST BAR OF A CYCLE)") : tr ("PATTERN"),
                       Rect (gridX, r.y - 18.0f, gridX + cellW * (float) steps, r.y - 4.0f));
        if (every > 0)
            Hud::drawText (g, Hud::font (11.0f, true, Hud::accentText, Align::Near),
                           (tr ("FILL BAR (EVERY ") + std::to_string (every) + ")").c_str(),
                           Rect (gridX + cellW * (float) steps, r.y - 18.0f, gridX + cellW * (float) (steps + gr.barSteps), r.y - 4.0f));

        if (step >= 0 && step < columns)
            g.FillRect (Hud::alpha (Hud::cyan, 0.15f), Rect (gridX + cellW * (float) step, r.y, gridX + cellW * (float) (step + 1), r.y + rowH * (float) rows));

        for (int row = 0; row < rows; ++row)
        {
            const auto note = rowsNotes[(size_t) row];
            const auto& vels = cells[note];
            const auto y = r.y + rowH * (float) row;

            auto name = tr ("Note ") + std::to_string (note);
            if (ed.kit != nullptr)
                if (const auto inst = ed.kit->noteToInstrument[(size_t) note]; inst >= 0)
                    name = Names::instrumentTitle (ed.kit->instruments[(size_t) inst].name);
            Hud::drawText (g, Hud::font (13.0f, false, Hud::alpha (Hud::text, 0.8f), Align::Far), name.c_str(), Rect (r.x, y, r.x + labelW - 10.0f, y + rowH));

            for (int i = 0; i < columns; ++i)
            {
                const auto cell = Rect (gridX + cellW * (float) i, y, gridX + cellW * (float) (i + 1), y + rowH).GetPadded (-1.5f, -3.0f, -1.5f, -3.0f);
                const auto v = (size_t) i < vels.size() ? vels[(size_t) i] : 0.0f;
                const auto beatIndex = (i < steps ? i : i - steps) / gr.stepsPerQuarter;
                Hud::fillChamfered (g, cell, 2.5f, Hud::darker (Hud::panel, beatIndex % 2 == 0 ? 0.12f : 0.05f));
                if (v > 0.0f)
                {
                    const auto lit = i == step;
                    const auto base = i >= steps ? Hud::rotateHue (Hud::accent, -0.04f) : Hud::accent;
                    const auto c = Hud::alpha (base, 0.2f + 0.8f * v);
                    Hud::fillChamfered (g, cell, 2.5f, lit ? Hud::brighter (c, 0.5f) : c);
                    if (lit)
                        Hud::neonStroke (g, [&] { Hud::chamfered (g, cell, 2.5f); }, Hud::brighter (Hud::accent, 0.5f), 1.0f);
                }
                else
                    Hud::strokeChamfered (g, cell, 2.5f, Hud::alpha (Hud::cyan, 0.12f));
            }
        }

        // Bar lines; a brighter one where the fill bar starts
        for (int b = 1; b * gr.barSteps < columns; ++b)
        {
            const auto x = gridX + cellW * (float) (b * gr.barSteps);
            const auto fillStart = every > 0 && b * gr.barSteps == steps;
            g.FillRect (fillStart ? Hud::accent : Hud::alpha (Hud::accent, 0.5f),
                        Rect (x - 1.0f, r.y - 4.0f, x - 1.0f + (fillStart ? 2.5f : 1.5f), r.y + rowH * (float) rows + 4.0f));
        }
    }

protected:
    bool poll() override
    {
        return changed (groove, ed.choice (Pid::groove)) | changed (fills, ed.choice (Pid::grooveFill))
             | changed (step, ed.core.grooveStepNow.load()) | changed (fill, ed.core.grooveFillNow.load())
             | changed (shownKit, ed.kitGeneration);
    }

private:
    int groove = -1, step = -1, fills = -1, shownKit = -1;
    bool fill = false;
};

// Drag the chosen groove (one cycle, notes through the drum map) onto a DAW track as a MIDI file
class MidiDrag : public CControl
{
public:
    explicit MidiDrag (Editor& e) : CControl (e)
    {
        setTip (tr ("Drag onto a MIDI track in your DAW: one cycle of the groove, notes in the current drum map"));
    }

    void Draw (Canvas& g) override
    {
        const auto r = mRECT.GetPadded (-1.0f);
        Hud::fillChamfered (g, r, 8.0f, Hud::alpha (Hud::panel, 0.9f));
        Hud::dashChamfered (g, r, 8.0f, mMouseIsOver ? Hud::accent : Hud::cyan, 1.2f, 6.0f, 4.0f);
        Hud::drawText (g, Hud::font (15.0f, true, Hud::text, Align::Center, VAlign::Bottom), tr ("DRAG MIDI TO DAW"), r.GetFromTop (r.H() * 0.6f));
        Hud::drawText (g, Hud::font (12.0f, false, Hud::dim, Align::Center, VAlign::Top), tr ("one cycle, current drum map"), r.GetFromBottom (r.H() * 0.4f));
    }

    void OnMouseDown (float x, float y, const MouseMod&) override { downX = x; downY = y; dragging = false; }

    void OnMouseDrag (float x, float y, float, float, const MouseMod&) override
    {
        if (dragging || std::hypot (x - downX, y - downY) < 6.0f)
            return;
        dragging = true;
        const auto file = ed.core.writeGrooveMidi();
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ juce::String (file.wstring().c_str()) }, false);
    }

    void OnMouseUp (float, float, const MouseMod&) override { dragging = false; }

private:
    float downX = 0, downY = 0;
    bool dragging = false;
};

// MAP page: the list "incoming note -> Drums instrument" to edit. Rows light up as notes come in; the last note in
// can be added as a row. Scrolls with the mouse wheel.
class MapList : public CControl
{
public:
    explicit MapList (Editor& e) : CControl (e) {}

    int lastNote = -1;
    std::set<int> extra;                     // rows added by hand that don't play anything yet

    void addLastNote()
    {
        if (lastNote >= 0)
        {
            extra.insert (lastNote);
            rebuild();
        }
    }

    // "Kick R" for a Drums note on this kit, empty if it plays nothing
    std::string drumsName (int drumsNote) const
    {
        if (ed.kit != nullptr && drumsNote >= 0 && drumsNote < 128)
            if (const auto inst = ed.kit->noteToInstrument[(size_t) drumsNote]; inst >= 0)
                return Names::instrumentTitle (ed.kit->instruments[(size_t) inst].name);
        return {};
    }

    void rebuild()
    {
        const auto map = ed.core.getDrumMap();
        shownMap = map;
        rows.clear();
        // A row for every incoming note that plays something on this kit, and the ones added by hand
        for (int in = 0; in < 128; ++in)
        {
            const auto out = map[(size_t) in];
            const auto plays = out >= 0 && ed.kit != nullptr && ed.kit->noteToInstrument[(size_t) out] >= 0;
            if (plays || extra.count (in) > 0)
                rows.push_back (in);
        }
        scroll = cx::clamp (0.0f, maxScroll(), scroll);
        SetDirty (false);
    }

    void Draw (Canvas& g) override
    {
        const auto map = ed.core.getDrumMap();
        g.PathClipRegion (mRECT);
        for (int i = 0; i < (int) rows.size(); ++i)
        {
            const auto r = rowRect (i);
            if (r.B < mRECT.T || r.T > mRECT.B)
                continue;
            const auto in = rows[(size_t) i];
            const auto lit = in == lastNote;
            const auto band = r.GetPadded (0.0f, -2.0f, 0.0f, -2.0f);
            g.FillRect (lit ? Hud::alpha (Hud::accent, 0.25f) : Hud::alpha (Hud::panel, 0.5f), band);
            Hud::drawText (g, Hud::font (15.0f, true, lit ? Hud::accentText : Hud::cyan, Align::Near), Names::noteText (in).c_str(),
                           Rect (band.L + 10.0f, band.T, band.L + 110.0f, band.B));
            Hud::drawText (g, Hud::font (15.0f, true, Hud::dim), "->", Rect (band.L + 112.0f, band.T, band.L + 142.0f, band.B));

            const auto target = targetRect (i), remove = removeRect (i);
            Hud::drawPlate (g, target, hoverPart == std::pair { i, 0 }, false);
            const auto out = map[(size_t) in];
            const auto name = drumsName (out);
            Hud::drawText (g, Hud::font (15.0f, false, Hud::text, Align::Near), name.empty() ? tr ("(nothing)") : (name + "   (" + std::to_string (out) + ")").c_str(),
                           target.GetPadded (-6.0f, 0.0f, -20.0f, 0.0f));
            const auto ax = target.R - 12.0f, ay = target.MH();
            g.FillTriangle (Hud::accent, ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
            Hud::drawPlate (g, remove, hoverPart == std::pair { i, 1 }, false);
            Hud::drawText (g, Hud::font (13.0f, false, Hud::text), "X", remove);
        }
        g.PathClipRegion();

        // Scroll bar
        if (maxScroll() > 0.0f)
        {
            const auto total = contentHeight();
            const auto h = mRECT.H() * mRECT.H() / total;
            const auto y = mRECT.T + (mRECT.H() - h) * scroll / maxScroll();
            g.FillRect (Hud::alpha (Hud::cyan, 0.35f), Rect (mRECT.R - 6.0f, y, mRECT.R - 2.0f, y + h));
        }
    }

    void OnMouseWheel (float, float, const MouseMod&, float d) override
    {
        scroll = cx::clamp (0.0f, maxScroll(), scroll - d * 40.0f);
        SetDirty (false);
    }

    void OnMouseDown (float x, float y, const MouseMod&) override
    {
        const auto [i, part] = partAt (x, y);
        if (i < 0)
            return;
        const auto in = rows[(size_t) i];
        if (part == 1)   // remove: this note plays nothing
        {
            setTarget (in, -1);
            return;
        }
        const auto current = ed.core.getDrumMap()[(size_t) in];
        std::vector<MenuItem> menu;
        menu.push_back ({ tr ("(nothing)"), 1 });
        if (ed.kit != nullptr)
            for (int n = 0; n < 128; ++n)
                if (ed.kit->noteToInstrument[(size_t) n] >= 0)
                    menu.push_back ({ drumsName (n) + "   (" + std::to_string (n) + ")", n + 2, n == current });
        showMenu (menu, targetRect (i), [this, in] (int tag) { setTarget (in, tag >= 2 ? tag - 2 : -1); });
    }

    void OnMouseOver (float x, float y, const MouseMod& m) override
    {
        CControl::OnMouseOver (x, y, m);
        if (const auto p = partAt (x, y); p != hoverPart)
        {
            hoverPart = p;
            setTip (p.second == 1 ? tr ("Remove: this note plays nothing") : "");
            SetDirty (false);
        }
    }

    void OnMouseOut() override { hoverPart = { -1, -1 }; CControl::OnMouseOut(); }

protected:
    bool poll() override
    {
        // The map can change elsewhere (a restored session, another preset) or the kit: show what plays
        bool redraw = false;
        if (ed.core.getDrumMap() != shownMap || shownKit != ed.kitGeneration)
        {
            shownKit = ed.kitGeneration;
            rebuild();
            redraw = true;
        }

        // Light the row of the note that just came in, scrolled into view
        if (const auto count = ed.core.notesIn.load(); count != seenNotes)
        {
            seenNotes = count;
            lastNote = ed.core.lastNoteIn.load();
            for (int i = 0; i < (int) rows.size(); ++i)
                if (rows[(size_t) i] == lastNote)
                {
                    const auto top = 40.0f * (float) i, bottom = top + 40.0f;
                    if (bottom - scroll > mRECT.H()) scroll = bottom - mRECT.H();
                    if (top < scroll) scroll = top;
                    scroll = cx::clamp (0.0f, maxScroll(), scroll);
                }
            redraw = true;
        }
        return redraw;
    }

private:
    void setTarget (int in, int drumsNote)
    {
        auto map = ed.core.getDrumMap();
        map[(size_t) in] = drumsNote;
        ed.core.setDrumMap (map, "Custom");
        if (drumsNote < 0)
            extra.erase (in);
        rebuild();
    }

    float contentHeight() const { return 40.0f * (float) rows.size(); }
    float maxScroll() const { return std::max (0.0f, contentHeight() - mRECT.H()); }
    Rect rowRect (int i) const
    {
        const auto y = mRECT.T + 40.0f * (float) i - scroll;
        return Rect (mRECT.L, y, mRECT.R - 10.0f, y + 40.0f);
    }
    Rect targetRect (int i) const { const auto r = rowRect (i); return Rect (r.L + 146.0f, r.T + 4.0f, r.R - 44.0f, r.B - 4.0f); }
    Rect removeRect (int i) const { const auto r = rowRect (i); return Rect (r.R - 38.0f, r.T + 5.0f, r.R - 8.0f, r.B - 5.0f); }

    std::pair<int, int> partAt (float x, float y) const
    {
        if (! mRECT.Contains (x, y))
            return { -1, -1 };
        for (int i = 0; i < (int) rows.size(); ++i)
        {
            if (targetRect (i).Contains (x, y)) return { i, 0 };
            if (removeRect (i).Contains (x, y)) return { i, 1 };
        }
        return { -1, -1 };
    }

    std::vector<int> rows;                   // incoming notes listed
    DrumMaps::Map shownMap {};
    int shownKit = -1, seenNotes = -1;
    float scroll = 0.0f;
    std::pair<int, int> hoverPart { -1, -1 };
};

// MAP page, right side under the preset box: the last note in and what it plays, and how the maps work
class MapInfo : public CControl
{
public:
    MapInfo (Editor& e, MapList& l) : CControl (e), list (l) { SetIgnoreMouse (true); }

    void Draw (Canvas& g) override
    {
        auto r = box();
        Hud::drawText (g, Hud::font (13.0f, true, Hud::cyan, Align::Near), tr ("LAST NOTE IN"), r.removeFromTop (20).r());
        if (shown >= 0)
        {
            const auto target = list.drumsName (ed.core.getDrumMap()[(size_t) shown]);
            Hud::drawText (g, Hud::font (22.0f, true, Hud::text, Align::Near), Names::noteText (shown).c_str(), r.removeFromTop (32).r());
            Hud::drawText (g, Hud::font (15.0f, false, target.empty() ? Hud::dim : Hud::accentText, Align::Near),
                           target.empty() ? tr ("plays nothing") : (tr ("plays ") + target).c_str(), r.removeFromTop (22).r());
        }
        else
        {
            Hud::drawText (g, Hud::font (15.0f, false, Hud::dim, Align::Near), tr ("Play your controller or DAW track"), r.removeFromTop (32).r());
            r.removeFromTop (22);
        }

        r.removeFromTop (110);
        const auto font = Hud::font (13.0f, false, Hud::dim, Align::Near);
        r.removeFromTop (Hud::drawWrapped (g, font, tr ("Choose the map your MIDI was written for. MIDI dragged out of the GROOVES page is written in the same map, so it also drives that plugin."), r.r(), 17.0f) + 17.0f);
        Hud::drawWrapped (g, font, tr ("Presets follow the makers' published note maps: MT Power Drum Kit 2 (its official map file), Steven Slate Drums 5 (the SSD5 note names from the SSD5.5 Free REAPER template), Superior Drummer 3 (SD3's MIDI mapping exported as note names). Editing any row makes the map Custom; it is saved with the session."), r.r(), 17.0f);
    }

protected:
    bool poll() override { return changed (shown, list.lastNote) | changed (shownMap, ed.core.getDrumMap()); }

private:
    MapList& list;
    int shown = -1;
    DrumMaps::Map shownMap {};
};

// Kit credits (CC BY kits must be credited) and what Drums is; click anywhere to close
class AboutBox : public CControl
{
public:
    explicit AboutBox (Editor& e) : CControl (e) {}

    void show (const DrumKit* kit)
    {
        lines.clear();
        scroll = 0.0f;
        lines.push_back (std::string ("DRUMS ") + DRUMS_VERSION);
        lines.push_back (tr ("Multi-mic drum sampler. Made by DarkRooms."));
        lines.push_back ({});
        if (kit != nullptr)
        {
            lines.push_back (tr ("KIT: ") + cx::upper (kit->name));
            if (! kit->description.empty())
                lines.push_back (kit->description);
            lines.insert (lines.end(), kit->credits.begin(), kit->credits.end());
        }
        else
            lines.push_back (tr ("No kit loaded. Kits go to ") + cx::fromPath (DrumsCore::kitsFolder()));
        lines.push_back ({});
        lines.push_back (tr ("Kits are read in the DrumGizmo kit format (drumgizmo.org); DrumGizmo's code isn't used."));
        lines.push_back (tr ("Click anywhere to close"));
        Hide (false);
        SetDirty (false);
    }

    void Draw (Canvas& g) override
    {
        g.FillRect (Hud::alpha (Hud::background, 0.85f), mRECT);
        const auto b = Box (mRECT.L, mRECT.T, mRECT.W(), mRECT.H()).withSizeKeepingCentre (760.0f, 440.0f);
        Hud::drawFrame (g, b.r(), Hud::accentText, tr ("ABOUT"));
        g.DrawFittedBitmap (Hud::mark(), Rect (b.x + b.w - 40.0f - 128.0f, b.y + 40.0f, b.x + b.w - 40.0f, b.y + 40.0f + 128.0f));

        auto r = b.reduced (40.0f, 44.0f);
        const auto contentRect = r.r().GetPadded (0.0f, 0.0f, 10.0f, 0.0f);
        const auto contentHeight = measureContent (g, contentRect.W());
        maxScroll = std::max (0.0f, contentHeight - contentRect.H());
        scroll = cx::clamp (0.0f, maxScroll, scroll);
        g.PathClipRegion (contentRect);
        r.y -= scroll;
        r.w -= 10.0f;   // Keep wrapped text clear of the scroll indicator
        for (size_t i = 0; i < lines.size(); ++i)
        {
            const auto first = i == 0, last = i == lines.size() - 1;
            const auto& line = lines[i];
            const auto colour = first ? Hud::accentText : last ? Hud::dim : Hud::text;
            const auto font = first ? Hud::font (30.0f, true, colour, Align::Near) : Hud::font (15.0f, cx::startsWith (line, tr ("KIT: ")), colour, Align::Near);
            if (first)
            {
                KitDraw::spacedText (g, font, line, r.removeFromTop (40.0f).withWidth (330.0f).r(), 0.2f);
                continue;
            }
            if (line.empty())
            {
                r.removeFromTop (10.0f);
                continue;
            }
            const auto h = Hud::drawWrapped (g, font, line, r.r(), 20.0f);
            r.removeFromTop (h > 20.0f ? h : 22.0f);
        }
        g.PathClipRegion();
        if (maxScroll > 0.0f)
        {
            const auto thumbH = contentRect.H() * contentRect.H() / contentHeight;
            const auto y = contentRect.T + (contentRect.H() - thumbH) * scroll / maxScroll;
            g.FillRect (Hud::alpha (Hud::cyan, 0.12f), Rect (contentRect.R + 3.0f, contentRect.T, contentRect.R + 6.0f, contentRect.B));
            g.FillRect (Hud::alpha (Hud::cyan, 0.55f), Rect (contentRect.R + 3.0f, y, contentRect.R + 6.0f, y + thumbH));
        }
    }

    void OnMouseWheel (float, float, const MouseMod&, float d) override
    {
        const auto next = cx::clamp (0.0f, maxScroll, scroll - d * 40.0f);
        if (next != scroll)
        {
            scroll = next;
            SetDirty (false);
        }
    }

    void OnMouseDown (float, float, const MouseMod&) override { Hide (true); }

private:
    float measureContent (Canvas& g, float width) const
    {
        float height = 0.0f;
        for (size_t i = 0; i < lines.size(); ++i)
        {
            const auto& line = lines[i];
            if (i == 0)
            {
                height += 40.0f;
                continue;
            }
            if (line.empty())
            {
                height += 10.0f;
                continue;
            }

            const auto colour = i == lines.size() - 1 ? Hud::dim : Hud::text;
            const auto font = Hud::font (15.0f, cx::startsWith (line, tr ("KIT: ")), colour, Align::Near);
            int wrappedLines = 0;
            std::string current;
            for (const auto& word : cx::split (line, ' '))
            {
                Rect measured;
                if (! current.empty() && g.MeasureText (font, (current + " " + word).c_str(), measured) > width)
                {
                    ++wrappedLines;
                    current.clear();
                }
                current = current.empty() ? word : current + " " + word;
            }
            if (! current.empty())
                ++wrappedLines;
            height += std::max (22.0f, 20.0f * (float) wrappedLines);
        }
        return height;
    }

    std::vector<std::string> lines;
    float scroll = 0.0f, maxScroll = 0.0f;
};

// SETTINGS: everything that belongs to Drums rather than to a project. A window of its own over the page, as a plugin
// shouldn't open others of the host's. Saved at once in preferences.ini.
class SettingsBox : public CControl
{
public:
    explicit SettingsBox (Editor& e) : CControl (e) {}

    void show()
    {
        languageChanged = false;
        Hide (false);
        SetDirty (false);
    }

    void Draw (Canvas& g) override
    {
        g.FillRect (Hud::alpha (Hud::background, 0.85f), mRECT);
        Hud::raised (g, frame().r(), 16.0f);
        Hud::drawFrame (g, frame().r(), Hud::accentText, tr ("SETTINGS"));

        auto caption = [&] (float y, const char* text)
        {
            Hud::drawText (g, Hud::font (13.0f, true, Hud::cyan, Align::Near), text, Rect (left(), y, left() + 400.0f, y + 18.0f));
        };
        auto button = [&] (const Rect& r, const char* text, bool lit)
        {
            Hud::drawPlate (g, r.GetPadded (-0.5f), false, false, lit);
            Hud::drawText (g, Hud::font (14.0f, false, lit ? SkinUi::onLit (Hud::text) : Hud::text), text, r);
        };

        caption (rowY (0), tr ("LANGUAGE"));
        const auto language = Lang::code();
        static const char* names[] = { "English", (const char*) u8"\u0420\u0443\u0441\u0441\u043a\u0438\u0439", (const char*) u8"Rom\u00e2n\u0103", "Deutsch", (const char*) u8"Espa\u00f1ol", (const char*) u8"Fran\u00e7ais" };
        static const char* languages[] = { "en", "ru", "ro", "de", "es", "fr" };
        for (int i = 0; i < 6; ++i)
            button (languageRect (i), names[i], language == languages[i]);
        if (languageChanged)
            Hud::drawText (g, Hud::font (12.0f, false, Hud::dim, Align::Near), tr ("The language changes everywhere once you close and reopen Drums."),
                           Rect (left(), rowY (0) + 62.0f, right(), rowY (0) + 80.0f));

        caption (rowY (1), tr ("KITS FOLDER"));
        Hud::drawText (g, Hud::font (13.0f, false, Hud::text, Align::Near), cx::fromPath (DrumsCore::kitsFolder()).c_str(), Rect (left(), rowY (1) + 20.0f, right(), rowY (1) + 38.0f));
        button (changeRect(), tr ("CHANGE..."), false);
        button (openRect(), tr ("OPEN"), false);

        caption (rowY (2), tr ("SAMPLES IN MEMORY"));
        button (bitsRect (0), tr ("16 BITS"), Prefs::sampleBits() == 16);
        button (bitsRect (1), tr ("24 BITS"), Prefs::sampleBits() == 24);
        Hud::drawWrapped (g, Hud::font (12.0f, false, Hud::dim, Align::Near), tr ("24 bits keep the full quality and quiet tails but take about twice the memory. The kit reloads when you change this."),
                          Rect (left(), rowY (2) + 60.0f, right(), rowY (2) + 96.0f), 16.0f);

        button (closeRect(), tr ("CLOSE"), false);
    }

    void OnMouseDown (float x, float y, const MouseMod&) override
    {
        static const char* codes[] = { "en", "ru", "ro", "de", "es", "fr" };
        for (int i = 0; i < 6; ++i)
            if (languageRect (i).Contains (x, y) && Lang::code() != codes[i])
            {
                Lang::choose (codes[i]);
                languageChanged = true;
            }
        for (int i = 0; i < 2; ++i)
            if (bitsRect (i).Contains (x, y) && Prefs::sampleBits() != (i == 0 ? 16 : 24))
            {
                Prefs::set ("sampleBits", i == 0 ? "16" : "24");
                ed.core.reloadKit();
            }
        if (openRect().Contains (x, y))
            Editor::openKitsFolder();
        if (changeRect().Contains (x, y))
        {
            chooser = std::make_unique<juce::FileChooser> ("Drums", juce::File (juce::String (DrumsCore::kitsFolder().wstring().c_str())));
            chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                                  [this, safe = juce::Component::SafePointer<juce::Component> (this)] (const juce::FileChooser& fc)
            {
                if (safe != nullptr && fc.getResult() != juce::File())
                {
                    Prefs::set ("kitsFolder", fc.getResult().getFullPathName().toStdString());
                    SetDirty (false);
                }
            });
        }
        if (closeRect().Contains (x, y) || ! frame().r().Contains (x, y))
        {
            Hide (true);
            return;
        }
        SetDirty (false);
    }

private:
    Box frame() const { return Box (mRECT.L, mRECT.T, mRECT.W(), mRECT.H()).withSizeKeepingCentre (640.0f, 500.0f); }
    float left() const { return frame().x + 36.0f; }
    float right() const { return frame().x + frame().w - 36.0f; }
    float rowY (int row) const { return frame().y + 40.0f + 106.0f * (float) row; }
    Rect cell (int row, float x, float w) const { return Rect (left() + x, rowY (row) + 22.0f, left() + x + w, rowY (row) + 54.0f); }
    Rect languageRect (int i) const { return cell (0, 98.0f * (float) i, 92.0f); }
    Rect changeRect() const { return cell (1, 0.0f, 160.0f).GetVShifted (20.0f); }
    Rect openRect() const { return cell (1, 170.0f, 160.0f).GetVShifted (20.0f); }
    Rect bitsRect (int i) const { return cell (2, 170.0f * (float) i, 160.0f); }
    Rect closeRect() const { return Rect (right() - 130.0f, frame().y + frame().h - 50.0f, right(), frame().y + frame().h - 18.0f); }

    bool languageChanged = false;
    std::unique_ptr<juce::FileChooser> chooser;
};
