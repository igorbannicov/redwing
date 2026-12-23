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
    correct.setTooltip (TRANS ("Move every note to the nearest note of the keyboard"));
    correct.onClick = [this]
    {
        auto* c = clip();
        if (c == nullptr)
            return;
        app.project.checkpoint();
        for (size_t i = 0; i < notes.size(); ++i)
            setShift (i, std::round ((double) notes[i].midi) - (double) notes[i].midi);
        app.project.sendClips();
    };
    reset.onClick = [this]
    {
        if (auto* c = clip(); c != nullptr && ! c->shifts.empty())
        {
            app.project.checkpoint();
            c->shifts.clear();
            app.project.sendClips();
        }
    };
    addAndMakeVisible (correct);
    addAndMakeVisible (reset);
    info.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (info);
    setWantsKeyboardFocus (true);
    setClip (id);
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
    notes.clear();
    frames.clear();
    analysed = false;
    analyse();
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
            notes = std::move (split);
            analysed = true;
            info.setText (notes.empty() ? TRANS ("No single-voice notes found: this works on one voice or instrument at a time")
                                        : juce::String (notes.size()) + TRANS (" notes. Drag a note up or down; double-click snaps it to the nearest note or puts it back. Wheel: pitch, Shift: time, Ctrl: zoom time, Alt: zoom pitch, middle button: drag the view"),
                          juce::dontSendNotification);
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
}

float PitchEditor::cursorX() const
{
    auto* c = clip();
    return c != nullptr ? xAtTime (from + app.engine->getPositionSeconds() - c->start) : -1.0f;
}

void PitchEditor::fit()
{
    float lo = 127.0f, hi = 0.0f;
    for (auto& n : notes)
    {
        lo = juce::jmin (lo, n.midi);
        hi = juce::jmax (hi, n.midi);
    }
    if (notes.empty())
    {
        lo = 55.0f;
        hi = 75.0f;
    }
    const int rows = juce::jmax (8, (int) ((float) (getHeight() - toolbarHeight) / rowHeight));
    topMidi = std::ceil (juce::jmin (127.0f, (hi + lo) * 0.5f + (float) rows * 0.5f));
    scrollSec = from;
    pps = juce::jmax (10.0, (double) (getWidth() - keyWidth - 10) / (to - from));
}

void PitchEditor::resized()
{
    auto r = getLocalBounds().removeFromTop (toolbarHeight).reduced (4);
    correct.setBounds (r.removeFromLeft (200));
    r.removeFromLeft (6);
    reset.setBounds (r.removeFromLeft (100));
    r.removeFromLeft (10);
    info.setBounds (r);
    if (analysed)
        fit();
}

double PitchEditor::shiftOf (size_t i) const
{
    if ((int) i == dragNote)
        return dragShift;
    if (auto* c = clip())
        for (auto& s : c->shifts)
            if (std::abs (s.start - notes[i].start) < 0.02)
                return s.semitones;
    return 0.0;
}

void PitchEditor::setShift (size_t i, double semitones)
{
    auto* c = clip();
    if (c == nullptr)
        return;
    const auto start = notes[i].start;
    std::erase_if (c->shifts, [start] (auto& s) { return std::abs (s.start - start) < 0.02; });
    semitones = juce::jlimit (-24.0, 24.0, semitones);
    if (std::abs (semitones) > 1.0e-6)
    {
        c->shifts.push_back ({ start, notes[i].end, semitones });
        std::sort (c->shifts.begin(), c->shifts.end(), [] (auto& x, auto& y) { return x.start < y.start; });
    }
}

juce::Rectangle<float> PitchEditor::blob (size_t i) const
{
    const auto& n = notes[i];
    const double m = (double) n.midi + shiftOf (i);
    const float x0 = xAtTime (n.start), x1 = xAtTime (n.end), y = yAtMidi (m + 0.5);   // row of a note is centred on its number
    return { x0, y + 2.0f, juce::jmax (4.0f, x1 - x0), (float) rowHeight - 4.0f };
}

int PitchEditor::hitNote (juce::Point<int> p) const
{
    for (size_t i = notes.size(); i-- > 0;)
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
    if (clip() == nullptr)
        return;

    const auto area = getLocalBounds().withTrimmedTop (toolbarHeight);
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
            g.fillRect ((float) keyWidth, y, (float) getWidth(), (float) rowHeight);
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

        for (size_t i = 0; i < notes.size(); ++i)
        {
            const auto b = blob (i);
            const double shift = shiftOf (i);
            if (std::abs (shift) > 1.0e-6)   // where it was
            {
                auto was = b.withY (yAtMidi ((double) notes[i].midi + 0.5) + 2.0f);
                g.setColour (inkDim.withAlpha (0.5f));
                g.drawRoundedRectangle (was, 4.0f, 1.0f);
            }
            const bool moved = std::abs (shift) > 1.0e-6;
            g.setColour (grey (moved ? orange : blue).withAlpha ((int) i == dragNote ? 1.0f : 0.8f));
            g.fillRoundedRectangle (b, 4.0f);
            g.setColour (ink.withAlpha (0.35f));
            g.drawRoundedRectangle (b, 4.0f, 1.0f);
            if (b.getWidth() > 34.0f)
            {
                g.setColour (juce::Colours::white.withAlpha (0.95f));
                g.setFont (font (10.0f, true));
                g.drawText (noteName ((int) std::lround ((double) notes[i].midi + shift)), b.toNearestInt(), juce::Justification::centred);
            }
        }
    }

    if (const float px = cursorX(); px >= (float) keyWidth && px <= (float) getWidth())
    {
        g.setColour (orange);
        g.fillRect (px - 0.5f, (float) toolbarHeight, 2.0f, (float) area.getHeight());
    }

    // the keys
    g.setColour (cardBottom);
    g.fillRect (area.withWidth (keyWidth));
    for (int i = 0; i < (int) ((float) area.getHeight() / rowHeight) + 2; ++i)
    {
        const int note = (int) topMidi - i;
        const float y = yAtMidi (note + 0.5);
        g.setColour (isBlack (note) ? ink.withAlpha (0.55f) : juce::Colours::white.withAlpha (0.8f));
        g.fillRect (1.0f, y + 0.5f, (float) keyWidth - 2.0f, (float) rowHeight - 1.0f);
        if (note % 12 == 0)
        {
            g.setColour (ink);
            g.setFont (font (10.0f));
            g.drawText (noteName (note), 4, (int) y, keyWidth - 6, (int) rowHeight, juce::Justification::centredRight);
        }
    }
}

void PitchEditor::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    dragNote = -1;
    panning = e.mods.isMiddleButtonDown();
    if (panning)   // the middle button drags the whole picture
    {
        panFrom = e.position;
        panScroll = scrollSec;
        panTop = topMidi;
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        return;
    }
    checkpointed = false;
    const int hit = hitNote (e.getPosition());
    if (hit < 0)   // on empty ground: the cursor goes there
    {
        if (auto* c = clip(); c != nullptr && e.x >= keyWidth)
            app.engine->setPosition (c->start + juce::jmax (0.0, timeAtX ((float) e.x) - from));
        return;
    }
    dragNote = hit;
    dragStartShift = dragShift = shiftOf ((size_t) hit);
    dragY0 = (float) e.y;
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
    if (dragNote < 0)
        return;
    double s = dragStartShift - (double) (e.y - dragY0) / rowHeight;
    if (! e.mods.isAltDown())   // the note lands on a note of the keyboard
        s = std::round ((double) notes[(size_t) dragNote].midi + s) - (double) notes[(size_t) dragNote].midi;
    dragShift = juce::jlimit (-24.0, 24.0, s);
    repaint();
}

void PitchEditor::mouseUp (const juce::MouseEvent&)
{
    if (panning)
    {
        panning = false;
        setMouseCursor (juce::MouseCursor::NormalCursor);
        return;
    }
    if (dragNote < 0)
        return;
    const auto i = (size_t) dragNote;
    dragNote = -1;
    if (std::abs (dragShift - dragStartShift) > 1.0e-6)
    {
        app.project.checkpoint();
        setShift (i, dragShift);
        app.project.sendClips();
    }
    repaint();
}

void PitchEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int hit = hitNote (e.getPosition());
    if (hit < 0)
        return;
    const auto i = (size_t) hit;
    const double now = shiftOf (i);
    // a moved note goes back; a note that is as it was is moved to the nearest note of the keyboard
    const double target = std::abs (now) > 1.0e-6 ? 0.0 : std::round ((double) notes[i].midi) - (double) notes[i].midi;
    if (std::abs (target - now) < 1.0e-6)
        return;
    app.project.checkpoint();
    setShift (i, target);
    app.project.sendClips();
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
    return app.transportKey && app.transportKey (k);
}
}
