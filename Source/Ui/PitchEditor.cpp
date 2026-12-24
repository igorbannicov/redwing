#include "PitchEditor.h"

namespace daw
{
using namespace theme;

namespace
{
juce::DocumentWindow* openWindow = nullptr;

bool isBlack (int note)
{
    const int n = ((note % 12) + 12) % 12;
    return n == 1 || n == 3 || n == 6 || n == 8 || n == 10;
}

juce::String noteName (int note)
{
    static const char* names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return juce::String (names[((note % 12) + 12) % 12]) + juce::String (note / 12 - 1);
}

class Window : public juce::DocumentWindow
{
public:
    Window (AppState& a, const juce::Uuid& id)
        : juce::DocumentWindow (TRANS ("Pitch editor"), bodyTop, juce::DocumentWindow::allButtons), app (a)
    {
        setUsingNativeTitleBar (true);
        setContentOwned (new PitchEditor (app, id), false);
        setResizable (true, false);
        setResizeLimits (520, 260, 4000, 2000);
        centreWithSize (1000, 460);
        setVisible (true);
    }
    ~Window() override { openWindow = nullptr; }
    void closeButtonPressed() override { delete this; }
    bool keyPressed (const juce::KeyPress& k) override { return app.transportKey && app.transportKey (k); }

private:
    AppState& app;
};
}

void PitchEditor::show (AppState& app, const juce::Uuid& id)
{
    if (openWindow == nullptr)
        openWindow = new Window (app, id);
    else if (auto* e = dynamic_cast<PitchEditor*> (openWindow->getContentComponent()))
        e->setClip (id);
    openWindow->toFront (true);
}

juce::Image PitchEditor::snapshot()
{
    auto* c = openWindow != nullptr ? openWindow->getContentComponent() : nullptr;
    return c != nullptr ? c->createComponentSnapshot (c->getLocalBounds(), true, 1.0f) : juce::Image();
}

bool PitchEditor::ready()
{
    auto* e = openWindow != nullptr ? dynamic_cast<PitchEditor*> (openWindow->getContentComponent()) : nullptr;
    return e != nullptr && e->analysed;
}

PitchEditor::PitchEditor (AppState& a, const juce::Uuid& id) : app (a)
{
    app.project.listeners.add (this);

    selectTool.setClickingTogglesState (true);
    splitTool.setClickingTogglesState (true);
    selectTool.setRadioGroupId (41);
    splitTool.setRadioGroupId (41);
    selectTool.setToggleState (true, juce::dontSendNotification);
    selectTool.setTooltip (TRANS ("Click or drag a rectangle to select notes (V)"));
    splitTool.setTooltip (TRANS ("Click a note to cut it in two there (S)"));
    selectTool.onClick = [this] { setTool (Tool::select); };
    splitTool.onClick = [this] { setTool (Tool::split); };
    snap.setTooltip (TRANS ("Move the selected notes (all, with none selected) to the nearest note of the keyboard"));
    snap.onClick = [this] { snapNotes(); };
    join.setTooltip (TRANS ("Make the selected notes one note (J)"));
    join.onClick = [this] { joinNotes(); };
    remove.setTooltip (TRANS ("Silence the selected notes; again to bring them back (Delete)"));
    remove.onClick = [this] { deleteNotes(); };
    reset.setTooltip (TRANS ("Throw away every edit of this clip's notes, cuts included"));
    reset.onClick = [this]
    {
        if (auto* c = clip(); c != nullptr && ! c->edits.empty())
        {
            app.project.checkpoint();
            c->edits.clear();
            selected.clear();
            app.project.sendClips();
        }
    };

    vibrato.setSliderStyle (juce::Slider::LinearHorizontal);
    vibrato.setRange (0.0, 200.0, 1.0);
    vibrato.setTextValueSuffix (" %");
    vibrato.setDoubleClickReturnValue (true, 100.0);
    vibrato.setTooltip (TRANS ("Vibrato of the selected notes: 100 % as sung, 0 % flat, 200 % twice as deep"));
    gain.setSliderStyle (juce::Slider::LinearHorizontal);
    gain.setRange (-12.0, 12.0, 0.1);
    gain.setTextValueSuffix (" dB");
    gain.setDoubleClickReturnValue (true, 0.0);
    gain.setTooltip (TRANS ("Level of the selected notes"));
    for (auto* sl : { &vibrato, &gain })
    {
        sl->setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 20);
        sl->onDragStart = [this]
        {
            sliderDragging = true;
            app.project.checkpoint();
            if (auto* c = clip(); c != nullptr && c->edits.empty())
                c->edits = detected;
        };
        sl->onDragEnd = [this]
        {
            sliderDragging = false;
            app.project.sendClips();
        };
        sl->onValueChange = [this, sl]
        {
            if (selected.empty())
                return;
            const auto apply = [this, sl] (std::vector<NoteEdit>& edits)
            {
                for (int i : selected)
                    if ((size_t) i < edits.size())
                    {
                        if (sl == &vibrato)
                            edits[(size_t) i].vibrato = vibrato.getValue() / 100.0;
                        else
                            edits[(size_t) i].gainDb = gain.getValue();
                    }
            };
            if (sliderDragging)
            {
                if (auto* c = clip())
                    apply (c->edits);
                repaint();
            }
            else
                edit (apply);   // typed into the box
        };
    }
    for (auto* l : { &vibratoLabel, &gainLabel })
        addAndMakeVisible (l);
    for (auto* b : { &selectTool, &splitTool, &snap, &join, &remove, &reset })
        addAndMakeVisible (b);
    addAndMakeVisible (vibrato);
    addAndMakeVisible (gain);
    info.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (info);
    setWantsKeyboardFocus (true);
    setClip (id);
    selectionChanged();
    startTimerHz (30);
}

PitchEditor::~PitchEditor()
{
    *alive = false;
    app.project.listeners.remove (this);
}

void PitchEditor::setClip (const juce::Uuid& id)
{
    clipId = id;
    analysedFor.clear();
    detected.clear();
    frames.clear();
    selected.clear();
    analysed = false;
    analyse();
}

const std::vector<NoteEdit>& PitchEditor::list() const
{
    auto* c = clip();
    return c != nullptr && ! c->edits.empty() ? c->edits : detected;
}

void PitchEditor::clipsChanged()
{
    const auto n = (int) list().size();
    for (auto it = selected.begin(); it != selected.end();)
        it = *it >= n ? selected.erase (it) : std::next (it);
    repaint();
}

void PitchEditor::analyse()
{
    auto* c = clip();
    if (c == nullptr || c->type != Clip::Type::audio)
    {
        info.setText (TRANS ("Pick an audio clip"), juce::dontSendNotification);
        return;
    }
    const auto key = c->file.getFullPathName() + "|" + juce::String (c->offset, 6) + "|" + juce::String (c->length, 6);
    if (key == analysedFor || analysing)
        return;
    auto m = app.media.get (c->file);
    if (! m->ready)
    {
        info.setText (m->failed ? TRANS ("The audio could not be loaded") : TRANS ("Loading..."), juce::dontSendNotification);
        return;
    }
    analysing = true;
    analysedFor = key;
    from = c->offset;
    to = juce::jmax (from + 0.1, c->sourceAt (c->length));
    info.setText (TRANS ("Finding the notes..."), juce::dontSendNotification);
    juce::Thread::launch ([this, m, key, f = from, t = to, flag = alive]
    {
        auto found = trackPitch (m->data, m->rate, f, t);
        auto split = splitNotes (found);
        juce::MessageManager::callAsync ([this, flag, key, found = std::move (found), split = std::move (split)]() mutable
        {
            if (! *flag)
                return;
            analysing = false;
            if (key != analysedFor)
            {
                analyse();   // the clip changed meanwhile
                return;
            }
            frames = std::move (found);
            detected = editsOf (split);
            analysed = true;
            fit();
            repaint();
        });
    });
}

void PitchEditor::timerCallback()
{
    if (const auto at = cursorX(); at != lastCursorX)
    {
        lastCursorX = at;
        repaint();
    }
    if (++slowTick % 5 != 0)
        return;
    if (! analysed || analysedFor.isEmpty())
        analyse();
    else if (auto* c = clip())   // another take or a trim moves what is shown
        if (c->file.getFullPathName() + "|" + juce::String (c->offset, 6) + "|" + juce::String (c->length, 6) != analysedFor)
            analyse();
    if (analysed)
    {
        const auto n = list().size();
        info.setText (n == 0 ? TRANS ("No single-voice notes found: this works on one voice or instrument at a time")
                             : juce::String (n) + TRANS (" notes, ") + juce::String (selected.size()) + TRANS (" selected.  Wheel: pitch, Shift: time, Ctrl: zoom time, Alt: zoom pitch, middle button: drag the view"),
                      juce::dontSendNotification);
    }
}

float PitchEditor::cursorX() const
{
    auto* c = clip();
    return c != nullptr ? xAtTime (from + app.engine->getPositionSeconds() - c->start) : -1.0f;
}

void PitchEditor::fit()
{
    float lo = 127.0f, hi = 0.0f;
    for (auto& n : list())
    {
        lo = juce::jmin (lo, n.midi);
        hi = juce::jmax (hi, n.midi);
    }
    if (list().empty())
    {
        lo = 55.0f;
        hi = 75.0f;
    }
    const int rows = juce::jmax (8, (int) ((float) graph().getHeight() / rowHeight));
    topMidi = std::ceil (juce::jmin (127.0f, (hi + lo) * 0.5f + (float) rows * 0.5f));
    scrollSec = from;
    pps = juce::jmax (10.0, (double) (getWidth() - keyWidth - 10) / (to - from));
}

void PitchEditor::resized()
{
    auto r = getLocalBounds().removeFromTop (toolbarHeight).reduced (4);
    for (auto* b : { &selectTool, &splitTool })
    {
        b->setBounds (r.removeFromLeft (62));
        r.removeFromLeft (2);
    }
    r.removeFromLeft (10);
    for (auto* b : { &snap, &join, &remove, &reset })
    {
        b->setBounds (r.removeFromLeft (b == &reset ? 84 : 62));
        r.removeFromLeft (2);
    }
    r.removeFromLeft (12);
    vibratoLabel.setBounds (r.removeFromLeft (52));
    vibrato.setBounds (r.removeFromLeft (190));
    r.removeFromLeft (10);
    gainLabel.setBounds (r.removeFromLeft (36));
    gain.setBounds (r.removeFromLeft (170));
    info.setBounds (getLocalBounds().removeFromBottom (statusHeight).reduced (6, 0));
    if (analysed)
        fit();
}

void PitchEditor::setTool (Tool t)
{
    tool = t;
    selectTool.setToggleState (t == Tool::select, juce::dontSendNotification);
    splitTool.setToggleState (t == Tool::split, juce::dontSendNotification);
    splitAt = -1.0;
    setMouseCursor (t == Tool::split ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::NormalCursor);
    repaint();
}

void PitchEditor::selectionChanged()
{
    const auto& l = list();
    const int first = selected.empty() ? -1 : *selected.begin();
    const bool one = first >= 0 && (size_t) first < l.size();
    vibrato.setEnabled (! selected.empty());
    gain.setEnabled (! selected.empty());
    vibrato.setValue (one ? l[(size_t) first].vibrato * 100.0 : 100.0, juce::dontSendNotification);
    gain.setValue (one ? l[(size_t) first].gainDb : 0.0, juce::dontSendNotification);
    join.setEnabled (selected.size() > 1);
    remove.setEnabled (! selected.empty());
    repaint();
}

void PitchEditor::edit (const std::function<void (std::vector<NoteEdit>&)>& change)
{
    auto* c = clip();
    if (c == nullptr)
        return;
    app.project.checkpoint();
    if (c->edits.empty())
        c->edits = detected;
    change (c->edits);
    app.project.sendClips();
    repaint();
}

void PitchEditor::forSelected (const std::function<void (NoteEdit&)>& f)
{
    edit ([this, &f] (std::vector<NoteEdit>& edits)
    {
        for (int i : selected)
            if ((size_t) i < edits.size())
                f (edits[(size_t) i]);
    });
}

void PitchEditor::snapNotes()
{
    edit ([this] (std::vector<NoteEdit>& edits)
    {
        for (size_t i = 0; i < edits.size(); ++i)
            if (selected.empty() || selected.count ((int) i) > 0)
                edits[i].semitones = std::round ((double) edits[i].midi) - (double) edits[i].midi;
    });
}

void PitchEditor::deleteNotes()
{
    if (selected.empty())
        return;
    const auto& l = list();
    bool allDeleted = true;
    for (int i : selected)
        allDeleted = allDeleted && l[(size_t) i].deleted;
    forSelected ([allDeleted] (NoteEdit& n) { n.deleted = ! allDeleted; });
}

void PitchEditor::joinNotes()
{
    if (selected.size() < 2)
        return;
    const auto first = (size_t) *selected.begin(), last = (size_t) *selected.rbegin();
    edit ([this, first, last] (std::vector<NoteEdit>& edits) { joinEdits (edits, first, last, frames); });
    selected = { (int) first };
    selectionChanged();
}

void PitchEditor::nudge (double semitones)
{
    if (! selected.empty())
        forSelected ([semitones] (NoteEdit& n) { n.semitones = juce::jlimit (-24.0, 24.0, n.semitones + semitones); });
}

double PitchEditor::shiftOf (size_t i) const
{
    double s = list()[i].semitones;
    if (dragNote >= 0)
        for (auto& d : dragStart)
            if (d.first == (int) i)
                s = juce::jlimit (-24.0, 24.0, d.second + dragDelta);
    return s;
}

juce::Rectangle<float> PitchEditor::blob (size_t i) const
{
    const auto& n = list()[i];
    const double m = (double) n.midi + shiftOf (i);
    const float x0 = xAtTime (n.start), x1 = xAtTime (n.end), y = yAtMidi (m + 0.5);   // row of a note is centred on its number
    return { x0, y + 2.0f, juce::jmax (4.0f, x1 - x0), rowHeight - 4.0f };
}

int PitchEditor::hitNote (juce::Point<int> p) const
{
    for (size_t i = list().size(); i-- > 0;)
        if (blob (i).expanded (0.0f, 3.0f).contains (p.toFloat()))
            return (int) i;
    return -1;
}

void PitchEditor::paint (juce::Graphics& g)
{
    body (g, getLocalBounds());
    g.setColour (cardTop.withAlpha (0.6f));
    g.fillRect (0, 0, getWidth(), toolbarHeight);
    g.setColour (groove);
    g.fillRect (0, toolbarHeight - 1, getWidth(), 1);
    g.fillRect (0, getHeight() - statusHeight, getWidth(), 1);
    if (clip() == nullptr)
        return;

    const auto area = graph();
    const auto& l = list();
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (area);
        const int rows = (int) ((float) area.getHeight() / rowHeight) + 2;
        for (int i = 0; i < rows; ++i)
        {
            const int note = (int) topMidi - i;
            const float y = yAtMidi (note + 0.5);
            g.setColour (isBlack (note) ? (dark ? juce::Colours::black.withAlpha (0.22f) : ink.withAlpha (0.07f))
                                        : juce::Colours::white.withAlpha (dark ? 0.045f : 0.35f));
            g.fillRect ((float) keyWidth, y, (float) getWidth(), rowHeight);
            g.setColour (ink.withAlpha (note % 12 == 0 ? 0.22f : 0.06f));
            g.fillRect ((float) keyWidth, y + rowHeight - 1, (float) getWidth(), 1.0f);
        }

        // the pitch as it was sung: a thin line
        juce::Path curve;
        bool open = false;
        for (auto& f : frames)
        {
            if (! f.voiced)
            {
                open = false;
                continue;
            }
            const float x = xAtTime (f.time), y = yAtMidi ((double) f.midi + 0.5) + rowHeight * 0.5f;
            if (! open)
                curve.startNewSubPath (x, y);
            else
                curve.lineTo (x, y);
            open = true;
        }
        g.setColour (inkDim.withAlpha (0.55f));
        g.strokePath (curve, juce::PathStrokeType (1.0f));

        for (size_t i = 0; i < l.size(); ++i)
        {
            const auto& n = l[i];
            const auto b = blob (i);
            const double shift = shiftOf (i);
            const bool moved = std::abs (shift) > 1.0e-6, chosen = selected.count ((int) i) > 0;
            if (n.deleted)
            {
                g.setColour (inkDim.withAlpha (0.14f));
                g.fillRoundedRectangle (b, 4.0f);
                const float dash[] { 4.0f, 3.0f };
                juce::Path outline;
                outline.addRoundedRectangle (b, 4.0f);
                juce::Path dashed;
                juce::PathStrokeType (1.0f).createDashedStroke (dashed, outline, dash, 2);
                g.setColour (chosen ? orange : inkDim.withAlpha (0.7f));
                g.fillPath (dashed);
                continue;
            }
            if (moved)   // where it was
            {
                g.setColour (inkDim.withAlpha (0.5f));
                g.drawRoundedRectangle (b.withY (yAtMidi ((double) n.midi + 0.5) + 2.0f), 4.0f, 1.0f);
            }
            g.setColour (grey (moved ? orange : blue).withAlpha ((int) i == dragNote ? 1.0f : 0.8f));
            g.fillRoundedRectangle (b, 4.0f);
            g.setColour (chosen ? orange : ink.withAlpha (0.35f));
            g.drawRoundedRectangle (b, 4.0f, chosen ? 2.0f : 1.0f);
            if (b.getWidth() > 34.0f)
            {
                auto label = noteName ((int) std::lround ((double) n.midi + shift));
                if (std::abs (n.vibrato - 1.0) > 1.0e-6)
                    label << " v" << juce::String (juce::roundToInt (n.vibrato * 100.0));
                if (std::abs (n.gainDb) > 1.0e-6)
                    label << " " << juce::String (n.gainDb, 1) << "dB";
                g.setColour (juce::Colours::white.withAlpha (0.95f));
                g.setFont (font (10.0f, true));
                g.drawText (label, b.toNearestInt(), juce::Justification::centred);
            }
        }

        if (banding && bandMoved)
        {
            g.setColour (orange.withAlpha (0.15f));
            g.fillRect (band);
            g.setColour (orange);
            g.drawRect (band);
        }
        if (tool == Tool::split && splitAt >= 0.0)
        {
            g.setColour (orange);
            g.fillRect (xAtTime (splitAt) - 0.5f, (float) area.getY(), 1.0f, (float) area.getHeight());
        }
    }

    if (const float px = cursorX(); px >= (float) keyWidth && px <= (float) getWidth())
    {
        g.setColour (orange);
        g.fillRect (px - 0.5f, (float) area.getY(), 2.0f, (float) area.getHeight());
    }

    // the keys
    g.setColour (cardBottom);
    g.fillRect (area.withWidth (keyWidth));
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (area);
        for (int i = 0; i < (int) ((float) area.getHeight() / rowHeight) + 2; ++i)
        {
            const int note = (int) topMidi - i;
            const float y = yAtMidi (note + 0.5);
            g.setColour (isBlack (note) ? ink.withAlpha (0.55f) : juce::Colours::white.withAlpha (0.8f));
            g.fillRect (1.0f, y + 0.5f, (float) keyWidth - 2.0f, rowHeight - 1.0f);
            if (note % 12 == 0)
            {
                g.setColour (ink);
                g.setFont (font (10.0f));
                g.drawText (noteName (note), 4, (int) y, keyWidth - 6, (int) rowHeight, juce::Justification::centredRight);
            }
        }
    }
}

void PitchEditor::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    dragNote = -1;
    banding = false;
    panning = e.mods.isMiddleButtonDown();
    if (panning)   // the middle button drags the whole picture
    {
        panFrom = e.position;
        panScroll = scrollSec;
        panTop = topMidi;
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        return;
    }
    if (clip() == nullptr || ! graph().contains (e.getPosition()) || e.x < keyWidth)
        return;

    const int hit = hitNote (e.getPosition());
    if (tool == Tool::split)
    {
        if (hit < 0)
            return;
        const double at = timeAtX ((float) e.x);
        edit ([this, hit, at] (std::vector<NoteEdit>& edits) { splitEdit (edits, (size_t) hit, at, frames); });
        selected.clear();
        selectionChanged();
        return;
    }

    if (hit < 0)   // empty ground: a rectangle; a plain click puts the cursor there
    {
        banding = true;
        bandMoved = false;
        bandBase = e.mods.isShiftDown() || e.mods.isCtrlDown() ? selected : std::set<int>();
        band = { e.x, e.y, 0, 0 };
        if (! (e.mods.isShiftDown() || e.mods.isCtrlDown()))
        {
            selected.clear();
            selectionChanged();
        }
        return;
    }

    if (e.mods.isShiftDown() || e.mods.isCtrlDown())
    {
        if (! selected.erase (hit))
            selected.insert (hit);
        selectionChanged();
        return;   // adding to the selection does not start a drag
    }
    if (selected.count (hit) == 0)
    {
        selected = { hit };
        selectionChanged();
    }
    dragNote = hit;
    dragStart.clear();
    for (int i : selected)
        dragStart.push_back ({ i, list()[(size_t) i].semitones });
    dragDelta = 0.0;
    dragY0 = (float) e.y;
}

void PitchEditor::mouseMove (const juce::MouseEvent& e)
{
    if (tool != Tool::split)
        return;
    const int hit = e.x >= keyWidth && graph().contains (e.getPosition()) ? hitNote (e.getPosition()) : -1;
    const double at = hit >= 0 ? timeAtX ((float) e.x) : -1.0;
    if (at != splitAt)
    {
        splitAt = at;
        repaint();
    }
}

void PitchEditor::mouseExit (const juce::MouseEvent&)
{
    if (splitAt >= 0.0)
    {
        splitAt = -1.0;
        repaint();
    }
}

void PitchEditor::mouseDrag (const juce::MouseEvent& e)
{
    if (panning)
    {
        scrollSec = juce::jlimit (from - 1.0, juce::jmax (from, to - 1.0), panScroll - (double) (e.position.x - panFrom.x) / pps);
        topMidi = juce::jlimit (12.0, 127.0, panTop + (double) (e.position.y - panFrom.y) / rowHeight);
        repaint();
        return;
    }
    if (banding)
    {
        bandMoved = bandMoved || e.getDistanceFromDragStart() > 3;
        band = juce::Rectangle<int>::leftTopRightBottom (juce::jmin (e.x, e.getMouseDownX()), juce::jmin (e.y, e.getMouseDownY()),
                                                         juce::jmax (e.x, e.getMouseDownX()), juce::jmax (e.y, e.getMouseDownY()));
        if (bandMoved)
        {
            selected = bandBase;
            for (size_t i = 0; i < list().size(); ++i)
                if (blob (i).toNearestInt().intersects (band))
                    selected.insert ((int) i);
            selectionChanged();
        }
        return;
    }
    if (dragNote < 0)
        return;
    const double moved = -(double) (e.y - dragY0) / rowHeight;
    double start = 0.0;
    for (auto& d : dragStart)
        if (d.first == dragNote)
            start = d.second;
    const auto& n = list()[(size_t) dragNote];
    double target = start + moved;
    if (! e.mods.isAltDown())   // the note under the pointer lands on a note of the keyboard
        target = std::round ((double) n.midi + target) - (double) n.midi;
    dragDelta = target - start;
    repaint();
}

void PitchEditor::mouseUp (const juce::MouseEvent& e)
{
    if (panning)
    {
        panning = false;
        setMouseCursor (tool == Tool::split ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::NormalCursor);
        return;
    }
    if (banding)
    {
        banding = false;
        if (! bandMoved)   // a click on empty ground
            if (auto* c = clip(); c != nullptr && e.x >= keyWidth)
                app.engine->setPosition (c->start + juce::jmax (0.0, timeAtX ((float) e.x) - from));
        repaint();
        return;
    }
    if (dragNote < 0)
        return;
    const auto moves = dragStart;
    const double delta = dragDelta;
    dragNote = -1;
    dragStart.clear();
    if (std::abs (delta) > 1.0e-6)
        edit ([&] (std::vector<NoteEdit>& edits)
        {
            for (auto& d : moves)
                if ((size_t) d.first < edits.size())
                    edits[(size_t) d.first].semitones = juce::jlimit (-24.0, 24.0, d.second + delta);
        });
    repaint();
}

void PitchEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (tool != Tool::select || e.mods.isMiddleButtonDown())
        return;
    const int hit = hitNote (e.getPosition());
    if (hit < 0)
        return;
    const auto i = (size_t) hit;
    const auto n = list()[i];
    // a deleted note comes back, a moved note goes back, a note that is as it was is moved to the nearest note of the keyboard
    if (n.deleted)
        edit ([i] (std::vector<NoteEdit>& edits) { edits[i].deleted = false; });
    else if (std::abs (n.semitones) > 1.0e-6)
        edit ([i] (std::vector<NoteEdit>& edits) { edits[i].semitones = 0.0; });
    else if (const double target = std::round ((double) n.midi) - (double) n.midi; std::abs (target) > 1.0e-6)
        edit ([i, target] (std::vector<NoteEdit>& edits) { edits[i].semitones = target; });
}

void PitchEditor::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (e.mods.isCtrlDown() || e.mods.isCommandDown())
    {
        const double at = timeAtX ((float) e.x);
        pps = juce::jlimit (10.0, 4000.0, pps * (w.deltaY > 0 ? 1.15 : 1.0 / 1.15));
        scrollSec = at - (e.x - keyWidth) / pps;
    }
    else if (e.mods.isAltDown())   // the height of the rows, around the pointer
    {
        const double at = topMidi - (double) (e.y - toolbarHeight) / rowHeight;
        rowHeight = juce::jlimit (6.0f, 60.0f, rowHeight * (w.deltaY > 0 ? 1.15f : 1.0f / 1.15f));
        topMidi = juce::jlimit (12.0, 127.0, at + (double) (e.y - toolbarHeight) / rowHeight);
    }
    else if (e.mods.isShiftDown())
        scrollSec -= (double) (w.deltaY + w.deltaX) * 300.0 / pps;
    else
        topMidi = juce::jlimit (12.0, 127.0, topMidi + (w.deltaY > 0 ? 2.0 : -2.0));
    scrollSec = juce::jlimit (from - 1.0, juce::jmax (from, to - 1.0), scrollSec);
    repaint();
}

bool PitchEditor::keyPressed (const juce::KeyPress& k)
{
    const auto code = k.getKeyCode();
    const bool plain = ! k.getModifiers().isCtrlDown() && ! k.getModifiers().isCommandDown() && ! k.getModifiers().isAltDown();
    if (k.isKeyCode (juce::KeyPress::deleteKey) || k.isKeyCode (juce::KeyPress::backspaceKey))
        deleteNotes();
    else if (k.isKeyCode (juce::KeyPress::upKey) || k.isKeyCode (juce::KeyPress::downKey))
        nudge ((k.isKeyCode (juce::KeyPress::upKey) ? 1.0 : -1.0) * (k.getModifiers().isShiftDown() ? 12.0 : 1.0));
    else if (k.isKeyCode (juce::KeyPress::escapeKey))
    {
        selected.clear();
        selectionChanged();
    }
    else if ((k.getModifiers().isCtrlDown() || k.getModifiers().isCommandDown()) && code == 'A')
    {
        selected.clear();
        for (size_t i = 0; i < list().size(); ++i)
            selected.insert ((int) i);
        selectionChanged();
    }
    else if (plain && (code == 'V' || code == 'v'))
        setTool (Tool::select);
    else if (plain && (code == 'S' || code == 's'))
        setTool (Tool::split);
    else if (plain && (code == 'J' || code == 'j'))
        joinNotes();
    else
        return app.transportKey && app.transportKey (k);
    return true;
}
}
