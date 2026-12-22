#pragma once

#include "Controls.h"

// Wavetable choice for one oscillator: built-in tables, the WAV files in the wavetable folder, "Load file..." for any
// WAV, "Open folder". Shows the user table's name (marked if a preset asked for a file that isn't there).
// A WAV dropped from Explorer onto the box is loaded as this oscillator's table.
class TableBox : public ChoiceBox, public juce::FileDragAndDropTarget
{
public:
    TableBox (Editor& e, int oscIndex) : ChoiceBox (e, Pid::osc (oscIndex, Pid::table)), osc (oscIndex) {}

    void Draw (Canvas& g) override { drawBox (g, shownText); }

    void OnMouseDown (float, float, const MouseMod&) override
    {
        const auto folder = Model::getWavetableFolder();
        std::error_code ec;
        fs::create_directories (folder, ec);

        files.clear();
        for (fs::recursive_directory_iterator it (folder, ec), end; ! ec && it != end; it.increment (ec))
            if (it->is_regular_file (ec) && cx::lower (cx::fromPath (it->path().extension())) == ".wav")
                files.push_back (it->path());
        std::sort (files.begin(), files.end());

        const auto index = ed.choice (param);
        const auto numChoices = Wavetables::count();

        // Tags: table index + 1 for built-in and factory tables, 1000+ for files in the folder
        std::vector<MenuItem> items;
        items.push_back ({ "Built-in", 0, false, true, false, true });
        for (int i = 0; i < Wavetables::userIndex; ++i)
            items.push_back ({ Wavetables::get (i).name, i + 1, i == index });
        MenuItem factory { Wavetables::isFactory (index) ? "Factory (playing)" : "Factory", 0 };
        for (int i = Wavetables::userIndex + 1; i < numChoices; ++i)
            factory.sub.push_back ({ Wavetables::get (i).name, i + 1, i == index });
        items.push_back (std::move (factory));

        items.push_back ({ "Wavetables folder", 0, false, true, false, true });
        for (size_t i = 0; i < files.size(); ++i)
        {
            auto name = cx::fromPath (files[i].lexically_relative (folder).replace_extension());
            std::replace (name.begin(), name.end(), '\\', '/');
            const auto playing = index == Wavetables::userIndex && cx::fromPath (files[i].stem()) == ed.model.getUserTableName (osc);
            items.push_back ({ name, 1000 + (int) i, playing });
        }
        if (files.empty())
            items.push_back ({ "(empty - put Serum / Vital WAV tables here)", 999, false, false });

        items.push_back ({ "", 0, false, true, true });
        items.push_back ({ "Load file...", 900 });
        items.push_back ({ "Open wavetables folder", 901 });
        showMenu (items, mRECT, [this] (int result)
        {
            if (result >= 1 && result <= Wavetables::count())
                ed.set (param, (float) (result - 1));
            else if (result >= 1000 && result - 1000 < (int) files.size())
                load (files[(size_t) (result - 1000)]);
            else if (result == 901)
                juce::File (juce::String (Model::getWavetableFolder().wstring().c_str())).startAsProcess();
            else if (result == 900)
                chooseFile (Model::getWavetableFolder(), "*.wav", [this] (const fs::path& file) { load (file); ed.commitUndo(); });
            ed.commitUndo();
        });
    }

    bool isInterestedInFileDrag (const juce::StringArray& names) override
    {
        return names.size() == 1 && names[0].endsWithIgnoreCase (".wav");
    }

    void filesDropped (const juce::StringArray& names, int, int) override
    {
        load (cx::toPath (names[0].toStdString()));
        ed.commitUndo();
    }

protected:
    bool poll() override
    {
        const auto index = ed.choice (param);
        const auto user = index == Wavetables::userIndex;
        auto text = user ? ed.model.getUserTableName (osc) : Wavetables::get (index).name;
        if (user && text.empty())
            text = "Classic";   // "User" with nothing loaded plays Classic
        const auto missing = user && ed.model.isUserTableMissing (osc);
        if (missing)
            text = "? " + text;
        if (! changed (shownText, text))
            return false;
        tip = missing ? std::string (tr ("Table file not found, playing Classic: ")) + ed.model.getUserTableName (osc) : text;
        SetTooltip (tip.c_str());
        return true;
    }

private:
    void load (const fs::path& file)
    {
        if (! ed.model.loadUserTable (osc, file))
            messageBox ("Can't load wavetable", cx::fromPath (file.filename()) + tr (" is not a readable WAV file."));
        SetDirty (false);
    }

    int osc;
    std::vector<fs::path> files;
    std::string shownText, tip;
};

//==============================================================================
// Microtuning: 12-TET, the Scala scales (.scl) in the tunings folder, "Load .scl file..." for any, "Open folder".
// A setup of the instance, saved with the project, not with presets.
class TuningBox : public ChoiceBox
{
public:
    explicit TuningBox (Editor& e) : ChoiceBox (e, Pid::mpe) { SetTooltip ("Microtuning (Scala .scl): saved with the project, not with presets"); }

    void Draw (Canvas& g) override { drawBox (g, shownText); }

    void OnMouseDown (float, float, const MouseMod&) override
    {
        const auto folder = Model::getTuningFolder();
        std::error_code ec;
        fs::create_directories (folder, ec);
        files.clear();
        for (fs::recursive_directory_iterator it (folder, ec), end; ! ec && it != end; it.increment (ec))
            if (it->is_regular_file (ec) && cx::lower (cx::fromPath (it->path().extension())) == ".scl")
                files.push_back (it->path());
        std::sort (files.begin(), files.end());

        const auto current = ed.model.getTuningFile();
        std::vector<MenuItem> items;
        items.push_back ({ "12-TET (standard)", 1, current.empty() });
        items.push_back ({ "Tunings folder", 0, false, true, false, true });
        for (size_t i = 0; i < files.size(); ++i)
        {
            auto name = cx::fromPath (files[i].lexically_relative (folder).replace_extension());
            std::replace (name.begin(), name.end(), '\\', '/');
            items.push_back ({ name, 1000 + (int) i, files[i] == current });
        }
        if (files.empty())
            items.push_back ({ "(empty - put Scala .scl files here)", 999, false, false });
        items.push_back ({ "", 0, false, true, true });
        items.push_back ({ "Load .scl file...", 900 });
        items.push_back ({ "Open tunings folder", 901 });
        showMenu (items, mRECT, [this] (int result)
        {
            if (result == 1)
                ed.model.resetTuning();
            else if (result >= 1000 && result - 1000 < (int) files.size())
                load (files[(size_t) (result - 1000)]);
            else if (result == 901)
                juce::File (juce::String (Model::getTuningFolder().wstring().c_str())).startAsProcess();
            else if (result == 900)
                chooseFile (Model::getTuningFolder(), "*.scl", [this] (const fs::path& file) { load (file); });
            SetDirty (false);
        });
    }

protected:
    bool poll() override
    {
        const auto name = ed.model.getTuningName();
        return changed (shownText, name.empty() ? std::string ("12-TET") : name);
    }

private:
    void load (const fs::path& file)
    {
        if (! ed.model.loadTuning (file))
            messageBox ("Can't load tuning", cx::fromPath (file.filename()) + tr (" is not a readable Scala scale."));
    }

    std::vector<fs::path> files;
    std::string shownText;
};

//==============================================================================
// Arp step pattern: top block = step kind (click: rest -> note -> accent -> tie, right click goes back),
// bottom = transpose (drag up/down or mouse wheel, double click = 0). Steps past the Steps count are dimmed.
class StepGrid : public CControl
{
public:
    explicit StepGrid (Editor& e) : CControl (e) {}

    void Draw (Canvas& g) override
    {
        const auto cellW = mRECT.W() / (float) numCells;
        const auto active = ed.choice (Pid::arpSteps);
        const auto now = ed.engine.arpPlayingStep.load();

        // Beat lines every 4 steps
        for (int i = 4; i < numCells; i += 4)
            g.FillRect (Hud::alpha (Hud::cyan, 0.3f), Rect (mRECT.L + (float) i * cellW - 0.5f, mRECT.T, mRECT.L + (float) i * cellW + 0.5f, mRECT.B));

        for (int i = 0; i < numCells; ++i)
        {
            const auto x = mRECT.L + (float) i * cellW;
            const auto k = ed.choice (Pid::arpStep (i));
            const auto t = ed.choice (Pid::arpTrans (i));
            const Rect block (x + 3.0f, mRECT.T, x + cellW - 3.0f, mRECT.T + blockH);
            const Rect tr (x + 3.0f, mRECT.T + blockH + 4.0f, x + cellW - 3.0f, mRECT.B);
            const auto o = i >= active ? 0.3f : 1.0f;

            Hud::drawPlate (g, block, false, false, k == Arpeggiator::accent, o);
            if (k == Arpeggiator::note || k == Arpeggiator::tie)
                Hud::fillChamfered (g, block.GetPadded (-3.0f), 4.0f, Hud::mulAlpha (Hud::alpha (Hud::accent, k == Arpeggiator::note ? 0.75f : 0.35f), o));

            if (k == Arpeggiator::tie)   // bridge to the previous step
                g.FillRect (Hud::mulAlpha (Hud::alpha (Hud::accent, 0.6f), o), Rect (x - 3.0f, block.MH() - 2.0f, x + 9.0f, block.MH() + 2.0f));

            const char* names[] { "", "", "ACC", "TIE" };
            Hud::drawText (g, Hud::font (11.0f, true, Hud::mulAlpha (k == Arpeggiator::rest ? SkinUi::plateDim (Hud::dim) : k == Arpeggiator::accent ? SkinUi::onLit (Hud::text) : Hud::text, o)), names[k], block);
            Hud::drawText (g, Hud::font (13.0f, true, Hud::mulAlpha (k == Arpeggiator::note ? Hud::background : Hud::text, o), Align::Near, VAlign::Top),
                        std::to_string (i + 1).c_str(), block.GetPadded (-7.0f, -3.0f, -7.0f, -3.0f));

            if (i == now)
                Hud::neonStroke (g, [&] { Hud::chamfered (g, block.GetPadded (1.0f), 6.0f); }, Hud::cyan, 1.5f);

            Hud::drawPlate (g, tr, false, false, false, o);
            const auto text = (t > 0 ? "+" : "") + std::to_string (t);
            Hud::drawText (g, Hud::font (14.0f, true, Hud::mulAlpha (t == 0 ? Hud::dim : Hud::accent, o)), text.c_str(), tr);
        }
    }

    void OnMouseDown (float x, float y, const MouseMod& m) override
    {
        const auto i = cellAt (x);
        dragCell = -1;

        if (y - mRECT.T < blockH)
        {
            const auto delta = m.R ? 3 : 1;   // +3 of 4 = one back
            ed.set (Pid::arpStep (i), (float) ((ed.choice (Pid::arpStep (i)) + delta) % 4));
        }
        else
        {
            dragCell = i;
            dragStart = ed.choice (Pid::arpTrans (i));
            downY = y;
        }
    }

    void OnMouseDrag (float, float y, float, float, const MouseMod&) override
    {
        if (dragCell >= 0)
            ed.set (Pid::arpTrans (dragCell), (float) (dragStart - (int) ((y - downY) / 6.0f)));
    }

protected:
    void onDouble (float x, float y, const MouseMod&) override
    {
        if (y - mRECT.T >= blockH)
        {
            ed.set (Pid::arpTrans (cellAt (x)), 0.0f);
            ed.commitUndo();
        }
    }

    void onWheel (float x, float y, const MouseMod&, float d) override
    {
        if (y - mRECT.T >= blockH)
        {
            const auto p = Pid::arpTrans (cellAt (x));
            ed.set (p, (float) (ed.choice (p) + (d > 0 ? 1 : -1)));
        }
    }

    bool poll() override
    {
        std::vector<int> now { ed.engine.arpPlayingStep.load(), ed.choice (Pid::arpSteps) };
        for (int i = 0; i < numCells; ++i)
        {
            now.push_back (ed.choice (Pid::arpStep (i)));
            now.push_back (ed.choice (Pid::arpTrans (i)));
        }
        return changed (shown, now);
    }

private:
    static constexpr int numCells = 16;
    static constexpr float blockH = 38.0f;

    int cellAt (float x) const { return cx::clamp (0, numCells - 1, (int) ((x - mRECT.L) * numCells / std::max (1.0f, mRECT.W()))); }

    std::vector<int> shown;
    int dragCell = -1, dragStart = 0;
    float downY = 0.0f;
};

//==============================================================================
// "< Category / Name * >  Save": step through the category, click the name for the browser
class PresetBar : public CControl
{
public:
    explicit PresetBar (Editor& e) : CControl (e) {}

    void Draw (Canvas& g) override
    {
        auto b = box();
        const auto save = b.removeFromRight (56).r();
        b.removeFromRight (8);
        const auto prev = b.removeFromLeft (30).r(), next = b.removeFromRight (30).r();
        const auto name = b.reduced (4, 0).r();

        const Rect parts[] { prev, name, next, save };
        const char* captions[] { "<", nullptr, ">", "Save" };
        for (int i = 0; i < 4; ++i)
        {
            Hud::drawPlate (g, parts[i].GetPadded (-0.5f), hover == i, down == i);
            Hud::drawText (g, Hud::font (15.0f, false, Hud::text), captions[i] != nullptr ? captions[i] : shown.c_str(), parts[i]);
        }
    }

    void OnMouseDown (float x, float y, const MouseMod&) override { down = partAt (x, y); SetDirty (false); }

    void OnMouseOver (float x, float y, const MouseMod& m) override
    {
        CControl::OnMouseOver (x, y, m);
        if (changed (hover, partAt (x, y))) SetDirty (false);
    }
    void OnMouseOut() override { hover = -1; CControl::OnMouseOut(); }

protected:
    void onUp (float x, float y, const MouseMod&) override
    {
        const auto part = down == partAt (x, y) ? down : -1;
        down = -1;
        SetDirty (false);
        switch (part)
        {
            case 0: ed.model.presets.step (-1); break;
            case 1: ed.toggleBrowser(); break;
            case 2: ed.model.presets.step (1); break;
            case 3: ed.openSaveDialog(); break;
            default: break;
        }
    }

    bool poll() override
    {
        if (! every (10.0))
            return false;
        auto& p = ed.model.presets;
        return changed (shown, p.getCurrentCategory() + " / " + p.getCurrentName() + (ed.model.isModified() ? " *" : ""));
    }

private:
    int partAt (float x, float y) const
    {
        if (! mRECT.Contains (x, y)) return -1;
        if (x >= mRECT.R - 56) return 3;
        if (x >= mRECT.R - 64) return -1;
        if (x < mRECT.L + 30) return 0;
        if (x >= mRECT.R - 94) return 2;
        return 1;
    }

    std::string shown;
    int hover = -1, down = -1;
};

//==============================================================================
// Preset list over the page: search by name or category, favourites (click the star), click = load
// (the browser stays open, so presets can be auditioned one after another), double click or Enter = load and close
class PresetBrowser : public CControl
{
public:
    explicit PresetBrowser (Editor& e) : CControl (e)
    {
        search.placeholder = "Search name or category...";
        search.onChange = [this] { refresh(); SetDirty (false); };
        search.onEscape = [this] { ed.toggleBrowser(); };
        search.onEnter = [this] { loadAndClose (selectedRow >= 0 ? selectedRow : 0); };
    }

    TextField search;

    void refresh()
    {
        auto words = cx::split (cx::lower (search.text), ' ');
        words.erase (std::remove (words.begin(), words.end(), std::string()), words.end());
        const auto& all = ed.model.presets.getPresets();
        rows.clear();

        for (size_t i = 0; i < all.size(); ++i)
        {
            if (favouritesOnly && ! ed.model.presets.isFavourite ((int) i))
                continue;
            const auto text = cx::lower (all[i].category + " " + all[i].name);
            bool match = true;
            for (auto& w : words)
                match = match && cx::contains (text, w);
            if (match)
                rows.push_back ((int) i);
        }

        const auto current = std::find (rows.begin(), rows.end(), ed.model.presets.getCurrentIndex());
        selectedRow = current != rows.end() ? (int) (current - rows.begin()) : -1;
        if (selectedRow >= 0)
            ensureVisible (selectedRow);
        scroll = cx::clamp (0.0f, maxScroll(), scroll);
        SetDirty (false);
    }

    bool key (const KeyPress& k)
    {
        if (k.VK == kVK_UP || k.VK == kVK_DOWN)
        {
            if (! rows.empty())
            {
                selectedRow = cx::clamp (0, (int) rows.size() - 1, selectedRow + (k.VK == kVK_UP ? -1 : 1));
                ensureVisible (selectedRow);
                SetDirty (false);
            }
            return true;
        }
        return search.key (k);
    }

    void Draw (Canvas& g) override
    {
        const auto b = mRECT.GetPadded (-1.0f);
        Hud::drawFrame (g, b, Hud::accent, "PRESETS");

        const auto l = parts();
        search.draw (g, l.search, ed.focus == &search);

        // All / Favourites
        Hud::drawPlate (g, l.filter.GetPadded (-0.5f), false, false);
        const Rect halves[] { l.filter.SubRectHorizontal (2, 0), l.filter.SubRectHorizontal (2, 1) };
        const char* names[] { "All", "Favourites" };
        for (int i = 0; i < 2; ++i)
        {
            if ((i == 1) == favouritesOnly)
                Hud::drawPlate (g, halves[i].GetPadded (-3.0f), false, false, true);
            Hud::drawText (g, Hud::font (13.0f, true, (i == 1) == favouritesOnly ? SkinUi::onLit (Hud::text) : SkinUi::plateDim (Hud::dim)), names[i], halves[i]);
        }

        Hud::drawPlate (g, l.close.GetPadded (-0.5f), hoverClose, false);
        Hud::drawText (g, Hud::font (15.0f, false, Hud::text), "Close", l.close);

        // The list
        const auto& all = ed.model.presets.getPresets();
        g.PathClipRegion (l.list);
        const auto first = (int) (scroll / rowH);
        for (int r = first; r < (int) rows.size() && (float) r * rowH - scroll < l.list.H(); ++r)
        {
            const auto index = rows[(size_t) r];
            const auto& p = all[(size_t) index];
            const auto y = l.list.T + (float) r * rowH - scroll;
            const Rect row (l.list.L, y, l.list.R - scrollbarW, y + rowH);

            if (r == selectedRow)
            {
                g.FillRect (Hud::alpha (Hud::accent, 0.18f), row);
                g.FillRect (Hud::accent, Rect (row.L, row.T + 2, row.L + 3, row.B - 2));
            }

            Hud::drawStar (g, row.L + starW / 2.0f, row.MH(), 7.0f, ed.model.presets.isFavourite (index) ? Hud::accent : Hud::alpha (Hud::cyan, 0.25f));
            Hud::drawText (g, Hud::font (13.0f, false, Hud::alpha (Hud::cyan, 0.75f), Align::Near), cx::upper (p.category).c_str(),
                        Rect (row.L + starW, row.T, row.L + starW + 120, row.B));
            Hud::drawText (g, Hud::font (15.0f, true, Hud::text, Align::Near), p.name.c_str(), Rect (row.L + starW + 120, row.T, row.R - 100, row.B));
            Hud::drawText (g, Hud::font (12.0f, false, Hud::dim, Align::Far), p.factory ? "factory" : "user", Rect (row.R - 90, row.T, row.R - 10, row.B));
        }
        g.PathClipRegion();

        // Scroll bar
        if (maxScroll() > 0.0f)
        {
            const auto track = Rect (l.list.R - scrollbarW, l.list.T, l.list.R, l.list.B).GetPadded (-3.0f, -2.0f, -3.0f, -2.0f);
            g.FillRect (Hud::alpha (Hud::cyan, 0.15f), Rect (track.MW() - 0.5f, track.T, track.MW() + 0.5f, track.B));
            g.FillRect (Hud::alpha (Hud::accent, draggingBar ? 0.95f : 0.7f), thumb (track).GetPadded (-1.0f, -2.0f, -1.0f, -2.0f));
        }
    }

    void OnMouseDown (float x, float y, const MouseMod&) override
    {
        const auto l = parts();
        draggingBar = false;

        if (l.search.Contains (x, y))
        {
            ed.focus = &search;
            SetDirty (false);
            return;
        }
        if (l.filter.Contains (x, y))
        {
            favouritesOnly = x >= l.filter.MW();
            refresh();
            return;
        }
        if (l.close.Contains (x, y))
        {
            ed.toggleBrowser();
            return;
        }
        if (! l.list.Contains (x, y))
            return;

        if (x >= l.list.R - scrollbarW && maxScroll() > 0.0f)
        {
            draggingBar = true;
            barGrab = y;
            barScroll = scroll;
            return;
        }

        const auto r = (int) ((y - l.list.T + scroll) / rowH);
        if (r < 0 || r >= (int) rows.size())
            return;

        if (x < l.list.L + starW)
        {
            ed.model.presets.toggleFavourite (rows[(size_t) r]);
            refresh();
            return;
        }

        selectedRow = r;
        ed.model.presets.load (rows[(size_t) r]);
        SetDirty (false);
    }

    void OnMouseDrag (float, float y, float, float, const MouseMod&) override
    {
        if (! draggingBar)
            return;
        const auto l = parts();
        const auto track = l.list.H();
        const auto ratio = track / ((float) rows.size() * rowH);
        scroll = cx::clamp (0.0f, maxScroll(), barScroll + (y - barGrab) / std::max (0.01f, ratio));
        SetDirty (false);
    }

    void OnMouseOver (float x, float y, const MouseMod& m) override
    {
        CControl::OnMouseOver (x, y, m);
        if (changed (hoverClose, parts().close.Contains (x, y))) SetDirty (false);
    }

protected:
    void onUp (float, float, const MouseMod&) override { draggingBar = false; SetDirty (false); }

    void onWheel (float, float, const MouseMod&, float d) override
    {
        scroll = cx::clamp (0.0f, maxScroll(), scroll - d * rowH * 3.0f);
        SetDirty (false);
    }

    void onDouble (float x, float y, const MouseMod&) override
    {
        const auto l = parts();
        const auto r = (int) ((y - l.list.T + scroll) / rowH);
        if (l.list.Contains (x, y) && x >= l.list.L + starW && x < l.list.R - scrollbarW && r >= 0 && r < (int) rows.size())
            ed.toggleBrowser();
    }

    bool poll() override
    {
        return (ed.focus == &search && every (5.0))   // caret blink
             | changed (shownCurrent, ed.model.presets.getCurrentIndex());
    }

private:
    struct Layout { Rect search, filter, close, list; };

    Layout parts() const
    {
        auto r = box().reduced (12);
        r.removeFromTop (24);
        auto top = r.removeFromTop (30);
        Layout l;
        l.close = top.removeFromRight (80).r();
        top.removeFromRight (10);
        l.filter = top.removeFromRight (200).r();
        top.removeFromRight (10);
        l.search = top.r();
        r.removeFromTop (10);
        l.list = r.r();
        return l;
    }

    float maxScroll() const { return std::max (0.0f, (float) rows.size() * rowH - parts().list.H()); }

    Rect thumb (const Rect& track) const
    {
        const auto total = (float) rows.size() * rowH;
        const auto h = std::max (20.0f, track.H() * parts().list.H() / total);
        const auto y = track.T + (track.H() - h) * (scroll / std::max (1.0f, maxScroll()));
        return Rect (track.L, y, track.R, y + h);
    }

    void ensureVisible (int r)
    {
        const auto h = parts().list.H();
        if ((float) r * rowH < scroll) scroll = (float) r * rowH;
        if ((float) (r + 1) * rowH > scroll + h) scroll = (float) (r + 1) * rowH - h;
        scroll = cx::clamp (0.0f, maxScroll(), scroll);
    }

    void loadAndClose (int r)
    {
        if (r >= 0 && r < (int) rows.size())
        {
            ed.model.presets.load (rows[(size_t) r]);
            ed.toggleBrowser();
        }
    }

    static constexpr float rowH = 26.0f, starW = 36.0f, scrollbarW = 12.0f;

    std::vector<int> rows;   // preset indices shown
    int selectedRow = -1, shownCurrent = -2;
    float scroll = 0.0f, barGrab = 0.0f, barScroll = 0.0f;
    bool favouritesOnly = false, draggingBar = false, hoverClose = false;
};

//==============================================================================
// Modal "Save preset": name and category; asks before overwriting a user preset
class SaveDialog : public CControl
{
public:
    explicit SaveDialog (Editor& e) : CControl (e)
    {
        name.onEnter = [this] { save(); };
        name.onEscape = [this] { close(); };
        for (auto& c : PresetManager::categories)
            if (c != "Init")
                cats.push_back (c);
    }

    TextField name;

    void open()
    {
        name.text = ed.model.presets.getCurrentName();
        const auto it = std::find (cats.begin(), cats.end(), ed.model.presets.getCurrentCategory());
        category = it != cats.end() ? (int) (it - cats.begin()) : 0;
        Hide (false);
        ed.focus = &name;
        SetDirty (false);
    }

    bool hitTest (int, int) override { return isVisible(); }   // modal: takes every click

    void Draw (Canvas& g) override
    {
        g.FillRect (Color (150, 226, 231, 241), mRECT);
        const auto d = dialog();
        Hud::raised (g, d, 16.0f);
        Hud::drawText (g, Hud::font (18.0f, true, Hud::text), "Save preset", Rect (d.L, d.T + 10, d.R, d.T + 40));

        const auto l = parts();
        Hud::drawText (g, Hud::font (13.0f, false, Hud::text, Align::Near), "Name", l.nameCaption);
        name.draw (g, l.name, true);
        Hud::drawText (g, Hud::font (13.0f, false, Hud::text, Align::Near), "Category", l.catCaption);
        Hud::drawPlate (g, l.cats, false, false);
        for (int i = 0; i < (int) cats.size(); ++i)
        {
            const auto cell = catCell (l.cats, i);
            if (i == category)
                Hud::drawPlate (g, cell.GetPadded (-3.0f), false, false, true);
            Hud::drawText (g, Hud::font (13.0f, true, i == category ? SkinUi::onLit (Hud::text) : SkinUi::plateDim (Hud::dim)), cats[(size_t) i].c_str(), cell);
        }

        Hud::drawPlate (g, l.save, false, false);
        Hud::drawText (g, Hud::font (15.0f, false, Hud::text), "Save", l.save);
        Hud::drawPlate (g, l.cancel, false, false);
        Hud::drawText (g, Hud::font (15.0f, false, Hud::text), "Cancel", l.cancel);
    }

    void OnMouseDown (float x, float y, const MouseMod&) override
    {
        const auto l = parts();
        if (l.save.Contains (x, y))        save();
        else if (l.cancel.Contains (x, y)) close();
        else if (l.cats.Contains (x, y))
        {
            for (int i = 0; i < (int) cats.size(); ++i)
                if (catCell (l.cats, i).Contains (x, y))
                    category = i;
            SetDirty (false);
        }
        else if (l.name.Contains (x, y))
            ed.focus = &name;
    }

protected:
    bool poll() override { return ! IsHidden() && every (5.0); }   // caret blink

private:
    struct Layout { Rect nameCaption, name, catCaption, cats, save, cancel; };

    Rect dialog() const { return mRECT.GetCentredInside (460.0f, 250.0f); }

    Layout parts() const
    {
        const auto d = dialog();
        Layout l;
        l.nameCaption = Rect (d.L + 20, d.T + 48, d.R - 20, d.T + 66);
        l.name = Rect (d.L + 20, d.T + 68, d.R - 20, d.T + 96);
        l.catCaption = Rect (d.L + 20, d.T + 106, d.R - 20, d.T + 124);
        l.cats = Rect (d.L + 20, d.T + 126, d.R - 20, d.T + 182);
        l.save = Rect (d.MW() - 110, d.B - 46, d.MW() - 10, d.B - 16);
        l.cancel = Rect (d.MW() + 10, d.B - 46, d.MW() + 110, d.B - 16);
        return l;
    }

    Rect catCell (const Rect& r, int i) const
    {
        const int columns = 5;
        const auto w = r.W() / columns, h = r.H() / 2;
        return Rect (r.L + (float) (i % columns) * w, r.T + (float) (i / columns) * h, r.L + (float) (i % columns + 1) * w, r.T + (float) (i / columns + 1) * h);
    }

    void close()
    {
        Hide (true);
        ed.focus = nullptr;
        ed.repaint();
    }

    void save()
    {
        const auto newName = cx::trim (name.text);
        const auto cat = cats[(size_t) category];
        if (newName.empty())
            return;

        auto write = [this, cat, newName]
        {
            close();
            if (! ed.model.presets.save (cat, newName))
                messageBox ("Can't save preset", "The preset file could not be written.");
        };
        if (ed.model.presets.userPresetExists (cat, newName))
            askOkCancel ("Overwrite preset?", "\"" + newName + tr ("\" already exists in ") + cat + ".", write);
        else
            write();
    }

    std::vector<std::string> cats;
    int category = 0;
};

//==============================================================================
// On-screen keyboard C1..C7: click / drag to play (velocity by how far down the key is hit); shows the keys held
// here, on the computer keyboard and arriving as MIDI
class Keyboard : public CControl
{
public:
    static constexpr int lowest = 24, highest = 96;   // C1..C7, 43 white keys

    explicit Keyboard (Editor& e) : CControl (e) {}

    void Draw (Canvas& g) override
    {
        const auto keyW = mRECT.W() / 43.0f;
        const auto blackW = keyW * 0.7f, blackH = mRECT.H() * 0.7f;

        // White keys
        for (int n = lowest, i = 0; n <= highest; ++n)
        {
            if (isBlack (n)) continue;
            const Rect k (mRECT.L + (float) i * keyW, mRECT.T, mRECT.L + (float) (i + 1) * keyW, mRECT.B);
            g.FillRect (Hud::rgb (0xfffafbfd), k);
            if (shownDown[(size_t) n])          g.FillRect (Hud::alpha (Hud::accent, 0.85f), k);
            else if (n == hoverNote)            g.FillRect (Hud::alpha (Hud::cyan, 0.25f), k);
            g.FillRect (Hud::edge, Rect (k.R - 1.0f, k.T, k.R, k.B));
            if (n % 12 == 0)
                Hud::drawText (g, Hud::font (10.0f, false, Hud::alpha (Hud::cyan, 0.7f), Align::Near, VAlign::Bottom),
                            ("C" + std::to_string (n / 12 - 1)).c_str(), k.GetPadded (-3.0f, 0.0f, 0.0f, -3.0f));
            ++i;
        }
        g.FillRect (Hud::edge, Rect (mRECT.L, mRECT.T, mRECT.L + 1.0f, mRECT.B));

        // Shadow along the top
        g.PathRect (Rect (mRECT.L, mRECT.T, mRECT.R, mRECT.T + 6.0f));
        g.PathFill (Paint::CreateLinearGradient (0, mRECT.T, 0, mRECT.T + 6.0f, { { Hud::alpha (Hud::shade, 0.18f), 0.0f }, { Hud::alpha (Hud::shade, 0.0f), 1.0f } }));

        // Black keys
        for (int n = lowest; n <= highest; ++n)
        {
            if (! isBlack (n)) continue;
            const auto x = mRECT.L + (float) whiteIndex (n) * keyW - blackW / 2.0f;
            const Rect k (x, mRECT.T, x + blackW, mRECT.T + blackH);
            g.FillRect (Hud::rgb (0xff5b667c), k);
            if (shownDown[(size_t) n])   g.FillRect (Hud::alpha (Hud::accent, 0.85f), k);
            else if (n == hoverNote)     g.FillRect (Hud::alpha (Hud::cyan, 0.25f), k);
        }
    }

    void OnMouseDown (float x, float y, const MouseMod&) override { play (noteAt (x, y), y); }

    void OnMouseDrag (float x, float y, float, float, const MouseMod&) override
    {
        const auto n = noteAt (x, y);
        if (n != playing)
            play (n, y);
    }

    void OnMouseOver (float x, float y, const MouseMod& m) override
    {
        CControl::OnMouseOver (x, y, m);
        if (changed (hoverNote, noteAt (x, y))) SetDirty (false);
    }
    void OnMouseOut() override { hoverNote = -1; CControl::OnMouseOut(); }

protected:
    void onUp (float, float, const MouseMod&) override { play (-1, 0.0f); }

    bool poll() override
    {
        std::array<bool, 128> now {};
        for (int n = lowest; n <= highest; ++n)
            now[(size_t) n] = ed.plug.isNoteDown (n) || n == playing;
        return changed (shownDown, now);
    }

private:
    static bool isBlack (int n) { const auto k = n % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; }

    // White keys before note n (n white: its own index; n black: the index of the white key to its right)
    static int whiteIndex (int n)
    {
        int i = 0;
        for (int k = lowest; k < n; ++k)
            if (! isBlack (k)) ++i;
        return i;
    }

    int noteAt (float x, float y) const
    {
        if (! mRECT.Contains (x, y)) return -1;
        const auto keyW = mRECT.W() / 43.0f;
        const auto blackW = keyW * 0.7f, blackH = mRECT.H() * 0.7f;
        if (y - mRECT.T < blackH)
            for (int n = lowest; n <= highest; ++n)
                if (isBlack (n))
                {
                    const auto bx = mRECT.L + (float) whiteIndex (n) * keyW - blackW / 2.0f;
                    if (x >= bx && x < bx + blackW) return n;
                }
        const auto i = (int) ((x - mRECT.L) / keyW);
        for (int n = lowest, w = 0; n <= highest; ++n)
            if (! isBlack (n) && w++ == i) return n;
        return -1;
    }

    void play (int note, float y)
    {
        if (playing >= 0)
        {
            ed.plug.sendNote (playing, 0);
        }
        playing = note;
        if (note >= 0)
        {
            const auto length = isBlack (note) ? mRECT.H() * 0.7f : mRECT.H();
            const auto velocity = cx::clamp (1, 127, cx::roundInt (127.0 * (y - mRECT.T) / length));
            ed.plug.sendNote (note, velocity);
        }
        SetDirty (false);
    }

    std::array<bool, 128> shownDown {};
    int playing = -1, hoverNote = -1;
};
