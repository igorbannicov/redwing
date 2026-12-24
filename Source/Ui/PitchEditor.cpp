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

namespace
{
struct ScaleDef { const char* name; std::vector<int> steps; };
const std::vector<ScaleDef>& scales()
{
    static const std::vector<ScaleDef> list { { "Chromatic", { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } }, { "Major", { 0, 2, 4, 5, 7, 9, 11 } },
                                              { "Minor", { 0, 2, 3, 5, 7, 8, 10 } }, { "Major pentatonic", { 0, 2, 4, 7, 9 } },
                                              { "Minor pentatonic", { 0, 3, 5, 7, 10 } } };
    return list;
}
}

static bool inScale (int note, int root, int scale)
{
    const int pc = ((note - root) % 12 + 12) % 12;
    const auto& steps = scales()[(size_t) scale].steps;
    return std::find (steps.begin(), steps.end(), pc) != steps.end();
}

double PitchEditor::nearestInScale (double midi) const
{
    const int centre = (int) std::lround (midi);
    double best = (double) centre, gap = 1.0e9;
    for (int n = centre - 6; n <= centre + 6; ++n)
        if (inScale (n, tuning.root, tuning.scale) && std::abs ((double) n - midi) < gap)
        {
            gap = std::abs ((double) n - midi);
            best = (double) n;
        }
    return best;
}

double PitchEditor::snapOffset (double midi) const
{
    return tuning.strength * (nearestInScale (midi) - midi);
}

PitchEditor::PitchEditor (AppState& a, const juce::Uuid& id) : app (a)
{
    app.project.listeners.add (this);

    selectTool.setClickingTogglesState (true);
    splitTool.setClickingTogglesState (true);
    timeTool.setClickingTogglesState (true);
    selectTool.setRadioGroupId (41);
    splitTool.setRadioGroupId (41);
    timeTool.setRadioGroupId (41);
    timeTool.setTooltip (TRANS ("Drag a note to move it in time, or its edge to stretch it (T)"));
    timeTool.onClick = [this] { setTool (Tool::time); };
    selectTool.setToggleState (true, juce::dontSendNotification);
    selectTool.setTooltip (TRANS ("Click or drag a rectangle to select notes (V)"));
    splitTool.setTooltip (TRANS ("Click a note to cut it in two there (S)"));
    selectTool.onClick = [this] { setTool (Tool::select); };
    splitTool.onClick = [this] { setTool (Tool::split); };
    snap.setTooltip (TRANS ("Move the selected notes (all, with none selected) toward the nearest note of the key, by the strength"));
    auditionBox.setToggleState (true, juce::dontSendNotification);
    auditionBox.setTooltip (TRANS ("Play a note when you click it"));
    for (int pc = 0; pc < 12; ++pc)
        rootBox.addItem (noteName (60 + pc).dropLastCharacters (1), pc + 1);
    for (size_t k = 0; k < scales().size(); ++k)
        scaleBox.addItem (TRANS (scales()[k].name), (int) k + 1);
    rootBox.setSelectedId (tuning.root + 1, juce::dontSendNotification);
    scaleBox.setSelectedId (tuning.scale + 1, juce::dontSendNotification);
    rootBox.onChange = [this] { tuning.root = rootBox.getSelectedId() - 1; repaint(); };
    scaleBox.onChange = [this] { tuning.scale = scaleBox.getSelectedId() - 1; repaint(); };
    rootBox.setTooltip (TRANS ("The tonic of the key"));
    scaleBox.setTooltip (TRANS ("The notes snapping pulls toward; rows outside the key are shaded"));
    strength.setSliderStyle (juce::Slider::LinearHorizontal);
    strength.setRange (0.0, 100.0, 1.0);
    strength.setValue (tuning.strength * 100.0, juce::dontSendNotification);
    strength.setTextValueSuffix (" %");
    strength.setTextBoxStyle (juce::Slider::TextBoxRight, false, 56, 20);
    strength.setDoubleClickReturnValue (true, 100.0);
    strength.setTooltip (TRANS ("How far Snap and double-click pull a note toward the key: 100 % all the way, less keeps some of the original slide"));
    strength.onValueChange = [this] { tuning.strength = strength.getValue() / 100.0; };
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

    struct Spec { const char* name; double NoteEdit::*field; double lo, hi, step, scale, neutral; const char* suffix; const char* tip; };
    const Spec specs[] {
        { "Vibrato", &NoteEdit::vibrato, 0, 200, 1, 100, 100, " %", "Vibrato of the selected notes: 100 % as sung, 0 % flat, 200 % twice as deep" },
        { "Tremolo", &NoteEdit::tremolo, 0, 200, 1, 100, 100, " %", "Loudness wobble of the selected notes: 100 % as played, 0 % even, 200 % twice as deep" },
        { "Drift", &NoteEdit::drift, 0, 100, 1, 100, 0, " %", "How much of the slow pitch drift within the selected notes is taken out" },
        { "Glide", &NoteEdit::glide, 0, 300, 1, 1000, 0, " ms", "How long the selected notes take to slide into their pitch from the note before" },
        { "Gain", &NoteEdit::gainDb, -12, 12, 0.1, 1, 0, " dB", "Level of the selected notes" } };
    for (size_t k = 0; k < 5; ++k)
    {
        auto& pr = params[k];
        pr.field = specs[k].field;
        pr.scale = specs[k].scale;
        pr.neutral = specs[k].neutral;
        pr.label.setText (TRANS (specs[k].name), juce::dontSendNotification);
        pr.slider.setSliderStyle (juce::Slider::LinearHorizontal);
        pr.slider.setRange (specs[k].lo, specs[k].hi, specs[k].step);
        pr.slider.setTextValueSuffix (specs[k].suffix);
        pr.slider.setDoubleClickReturnValue (true, specs[k].neutral);
        pr.slider.setTooltip (TRANS (specs[k].tip));
        pr.slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 20);
        pr.slider.onDragStart = [this]
        {
            sliderDragging = true;
            app.project.checkpoint();
            if (auto* c = clip(); c != nullptr && c->edits.empty())
                c->edits = detected;
        };
        pr.slider.onDragEnd = [this]
        {
            sliderDragging = false;
            app.project.sendClips();
        };
        pr.slider.onValueChange = [this, k]
        {
            if (selected.empty())
                return;
            const auto apply = [this, k] (std::vector<NoteEdit>& edits)
            {
                for (int i : selected)
                    if ((size_t) i < edits.size())
                        edits[(size_t) i].*params[k].field = params[k].slider.getValue() / params[k].scale;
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
        addAndMakeVisible (pr.label);
        addAndMakeVisible (pr.slider);
    }
    for (auto* b : { &selectTool, &splitTool, &timeTool, &snap, &join, &remove, &reset })
        addAndMakeVisible (b);
    addAndMakeVisible (auditionBox);
    addAndMakeVisible (rootBox);
    addAndMakeVisible (scaleBox);
    addAndMakeVisible (strength);
    addAndMakeVisible (keyLabel);
    addAndMakeVisible (strengthLabel);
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
    if (previewing && edgeDrag == Edge::boundary)
        return previewEdits;
    auto* c = clip();
    return c != nullptr && ! c->edits.empty() ? c->edits : detected;
}

const Clip* PitchEditor::viewClip() const
{
    return previewing && edgeDrag == Edge::time && previewClip != nullptr ? previewClip.get() : clip();
}

std::pair<double, double> PitchEditor::noteTimes (size_t i) const
{
    const auto& n = list()[i];
    if (auto* c = viewClip())
        return { c->posAt (n.start), c->posAt (n.end) };
    return { n.start, n.end };
}

PitchEditor::Zone PitchEditor::zoneAt (size_t note, juce::Point<int> p) const
{
    const auto b = blob (note);
    if (! b.expanded (0.0f, 3.0f).contains (p.toFloat()))
        return Zone::none;
    const float edge = juce::jmin (6.0f, b.getWidth() / 3.0f);
    if (p.x < b.getX() + edge)
        return Zone::start;
    if (p.x > b.getRight() - edge)
        return Zone::end;
    return Zone::body;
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
            if (auto* c = clip(); c != nullptr && ! c->edits.empty())   // the clip was trimmed or opened up: new notes join the edited ones
            {
                bool added = false;
                for (auto& d : detected)
                    if (std::none_of (c->edits.begin(), c->edits.end(), [&d] (auto& e) { return d.start < e.end && d.end > e.start; }))
                    {
                        c->edits.push_back (d);
                        added = true;
                    }
                if (added)
                    std::sort (c->edits.begin(), c->edits.end(), [] (auto& x, auto& y) { return x.start < y.start; });
            }
            analysed = true;
            fit();
            repaint();
        });
    });
}

void PitchEditor::timerCallback()
{
    if (auditionEnd >= 0.0)
    {
        auto* c = clip();
        if (c == nullptr || ! app.engine->isPlaying() || app.engine->getPositionSeconds() - c->start >= auditionEnd)
        {
            if (app.engine->isPlaying())
                app.engine->stop();
            auditionEnd = -1.0;
        }
    }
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
    return c != nullptr ? xAtTime (app.engine->getPositionSeconds() - c->start) : -1.0f;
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
    scrollSec = 0.0;
    pps = juce::jmax (10.0, (double) (getWidth() - keyWidth - 10) / juce::jmax (0.1, clip() != nullptr ? clip()->length : to - from));
}

void PitchEditor::resized()
{
    auto all = getLocalBounds().removeFromTop (toolbarHeight);
    auto r = all.removeFromTop (toolbarHeight / 3).reduced (4, 2);
    for (auto* b : { &selectTool, &splitTool, &timeTool })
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
    auto keys = all.removeFromBottom (toolbarHeight / 3).reduced (4, 2);
    keyLabel.setBounds (keys.removeFromLeft (30));
    rootBox.setBounds (keys.removeFromLeft (60));
    keys.removeFromLeft (4);
    scaleBox.setBounds (keys.removeFromLeft (150));
    keys.removeFromLeft (14);
    strengthLabel.setBounds (keys.removeFromLeft (60));
    strength.setBounds (keys.removeFromLeft (200));
    keys.removeFromLeft (14);
    auditionBox.setBounds (keys.removeFromLeft (100));
    r = all.reduced (4, 2);
    const int each = juce::jmax (120, r.getWidth() / 5);
    for (size_t k = 0; k < 5; ++k)
    {
        auto cell = r.removeFromLeft (each);
        params[k].label.setBounds (cell.removeFromLeft (52));
        params[k].slider.setBounds (cell.reduced (2, 0));
    }
    info.setBounds (getLocalBounds().removeFromBottom (statusHeight).reduced (6, 0));
    if (analysed)
        fit();
}

void PitchEditor::setTool (Tool t)
{
    tool = t;
    selectTool.setToggleState (t == Tool::select, juce::dontSendNotification);
    splitTool.setToggleState (t == Tool::split, juce::dontSendNotification);
    timeTool.setToggleState (t == Tool::time, juce::dontSendNotification);
    splitAt = -1.0;
    setMouseCursor (t == Tool::split ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::NormalCursor);
    repaint();
}

void PitchEditor::selectionChanged()
{
    const auto& l = list();
    const int first = selected.empty() ? -1 : *selected.begin();
    const bool one = first >= 0 && (size_t) first < l.size();
    for (size_t k = 0; k < 5; ++k)
    {
        params[k].slider.setEnabled (! selected.empty());
        params[k].slider.setValue (one ? l[(size_t) first].*params[k].field * params[k].scale : params[k].neutral, juce::dontSendNotification);
    }
    join.setEnabled (selected.size() > 1);
    remove.setEnabled (! selected.empty());
    repaint();
}

void PitchEditor::editClip (const std::function<void (Clip&)>& change)
{
    auto* c = clip();
    if (c == nullptr)
        return;
    app.project.checkpoint();
    if (c->edits.empty())
        c->edits = detected;
    change (*c);
    app.project.sendClips();
    repaint();
}

void PitchEditor::edit (const std::function<void (std::vector<NoteEdit>&)>& change)
{
    editClip ([&change] (Clip& c) { change (c.edits); });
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
                edits[i].semitones = snapOffset ((double) edits[i].midi);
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
    const auto times = noteTimes (i);
    const float x0 = xAtTime (times.first), x1 = xAtTime (times.second), y = yAtMidi (m + 0.5);   // row of a note is centred on its number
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
            if (tuning.scale != 0 && ! inScale (note, tuning.root, tuning.scale))   // outside the key
            {
                g.setColour (ink.withAlpha (0.10f));
                g.fillRect ((float) keyWidth, y, (float) getWidth(), rowHeight);
            }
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
            const float x = xAtTime (viewClip()->posAt (f.time)), y = yAtMidi ((double) f.midi + 0.5) + rowHeight * 0.5f;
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
                if (std::abs (n.tremolo - 1.0) > 1.0e-6)
                    label << " t" << juce::String (juce::roundToInt (n.tremolo * 100.0));
                if (n.drift > 1.0e-6)
                    label << " d" << juce::String (juce::roundToInt (n.drift * 100.0));
                if (n.glide > 1.0e-3)
                    label << " g" << juce::String (juce::roundToInt (n.glide * 1000.0));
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
        const double at = viewClip()->sourceAt (timeAtX ((float) e.x));
        edit ([this, hit, at] (std::vector<NoteEdit>& edits) { splitEdit (edits, (size_t) hit, at, frames); });
        selected.clear();
        selectionChanged();
        return;
    }

    if (tool == Tool::time && hit >= 0)   // move the note in time, or stretch it by an edge
    {
        const auto z = zoneAt ((size_t) hit, e.getPosition());
        if (auto* c = clip())
        {
            previewClip = std::make_unique<Clip> (*c);
            if (previewClip->edits.empty())
                previewClip->edits = detected;
            edgeDrag = Edge::time;
            edgeZone = z;
            editNoteIndex = hit;
            const auto t = noteTimes ((size_t) hit);
            edgeStartPos = t.first;
            edgeEndPos = t.second;
            groupTimes.clear();
            if (z == Zone::body && selected.count (hit) > 0 && selected.size() > 1)
                for (int i : selected)
                    groupTimes.push_back ({ i, noteTimes ((size_t) i) });
            previewing = false;
            if (groupTimes.empty())
            {
                selected = { hit };
                selectionChanged();
            }
        }
        return;
    }

    if (tool == Tool::select && hit >= 0 && ! (e.mods.isShiftDown() || e.mods.isCtrlDown()))
        if (const auto z = zoneAt ((size_t) hit, e.getPosition()); z == Zone::start || z == Zone::end)   // an edge: the note's boundary
        {
            previewEdits = list();
            edgeDrag = Edge::boundary;
            edgeZone = z;
            editNoteIndex = hit;
            previewing = false;
            selected = { hit };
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
    audition ((size_t) hit);
    dragNote = hit;
    dragStart.clear();
    for (int i : selected)
        dragStart.push_back ({ i, list()[(size_t) i].semitones });
    dragDelta = 0.0;
    dragY0 = (float) e.y;
}

void PitchEditor::audition (size_t note)
{
    auto* c = clip();
    if (c == nullptr || ! auditionBox.getToggleState() || app.engine->isPlaying())
        return;
    const auto t = noteTimes (note);
    app.engine->setPosition (c->start + t.first);
    app.engine->togglePlay();
    auditionEnd = t.second;
}

void PitchEditor::updateCursor (juce::Point<int> p)
{
    auto cursor = tool == Tool::split ? juce::MouseCursor::CrosshairCursor : juce::MouseCursor::NormalCursor;
    if (tool != Tool::split && p.x >= keyWidth && graph().contains (p))
        if (const int hit = hitNote (p); hit >= 0)
        {
            const auto z = zoneAt ((size_t) hit, p);
            if (z == Zone::start || z == Zone::end)
                cursor = juce::MouseCursor::LeftRightResizeCursor;
            else if (tool == Tool::time)
                cursor = juce::MouseCursor::DraggingHandCursor;
        }
    setMouseCursor (cursor);
}

void PitchEditor::mouseMove (const juce::MouseEvent& e)
{
    updateCursor (e.getPosition());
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
        scrollSec = juce::jlimit (-1.0, juce::jmax (0.0, length() - 1.0), panScroll - (double) (e.position.x - panFrom.x) / pps);
        topMidi = juce::jlimit (12.0, 127.0, panTop + (double) (e.position.y - panFrom.y) / rowHeight);
        repaint();
        return;
    }
    if (edgeDrag != Edge::none)
    {
        auto* c = clip();
        if (c == nullptr)
            return;
        previewing = true;
        const double t = timeAtX ((float) e.x), grab = timeAtX ((float) e.getMouseDownX());
        const auto i = (size_t) editNoteIndex;
        if (edgeDrag == Edge::boundary)
        {
            previewEdits = std::vector<NoteEdit> (c->edits.empty() ? detected : c->edits);
            const double file = c->sourceAt (t);
            const auto& n = previewEdits[i];
            setNoteBounds (previewEdits, i, edgeZone == Zone::start ? file : n.start, edgeZone == Zone::end ? file : n.end, frames);
        }
        else
        {
            *previewClip = *c;
            if (previewClip->edits.empty())
                previewClip->edits = detected;
            const double move = t - grab;
            if (! groupTimes.empty())   // the whole selection moves; the ones in front go first so they make room
            {
                auto order = groupTimes;
                std::sort (order.begin(), order.end(), [move] (auto& x, auto& y) { return move > 0 ? x.second.first > y.second.first : x.second.first < y.second.first; });
                for (auto& g : order)
                    timeNote (*previewClip, (size_t) g.first, g.second.first + move, g.second.second + move);
            }
            else
                timeNote (*previewClip, i, edgeZone == Zone::end ? edgeStartPos : edgeStartPos + move,
                          edgeZone == Zone::start ? edgeEndPos : edgeEndPos + move);
        }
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
        target = nearestInScale ((double) n.midi + target) - (double) n.midi;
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
    if (edgeDrag != Edge::none)
    {
        const auto kind = edgeDrag;
        const bool changed = previewing;
        edgeDrag = Edge::none;
        previewing = false;
        if (changed)
        {
            if (kind == Edge::boundary)
            {
                auto done = std::move (previewEdits);
                editClip ([&done] (Clip& c) { c.edits = std::move (done); });
            }
            else if (previewClip != nullptr)
            {
                auto markers = previewClip->stretch;
                editClip ([&markers] (Clip& c) { c.stretch = std::move (markers); });
            }
        }
        previewClip.reset();
        previewEdits.clear();
        repaint();
        return;
    }
    if (banding)
    {
        banding = false;
        if (! bandMoved)   // a click on empty ground
            if (auto* c = clip(); c != nullptr && e.x >= keyWidth)
                app.engine->setPosition (c->start + juce::jmax (0.0, timeAtX ((float) e.x)));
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
    else if (const double target = snapOffset ((double) n.midi); std::abs (target) > 1.0e-6)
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
    scrollSec = juce::jlimit (-1.0, juce::jmax (0.0, length() - 1.0), scrollSec);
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
    else if (plain && (code == 'T' || code == 't'))
        setTool (Tool::time);
    else if (plain && (code == 'J' || code == 'j'))
        joinNotes();
    else
        return app.transportKey && app.transportKey (k);
    return true;
}
}
