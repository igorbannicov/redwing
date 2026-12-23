#include "PianoRoll.h"

namespace daw
{
using namespace theme;

namespace
{
bool isBlack (int note)
{
    const int n = note % 12;
    return n == 1 || n == 3 || n == 6 || n == 8 || n == 10;
}

juce::String noteName (int note)
{
    static const char* names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return juce::String (names[note % 12]) + juce::String (note / 12 - 1);
}

// The outline of a note: a rounded rectangle, a triangle pointing right, or a diamond
juce::Path notePath (juce::Rectangle<float> r, int shape)
{
    juce::Path p;
    if (shape == 1)
        p.addTriangle (r.getX(), r.getY(), r.getX(), r.getBottom(), r.getRight(), r.getCentreY());
    else if (shape == 2)
        p.addQuadrilateral (r.getX(), r.getCentreY(), r.getCentreX(), r.getY(), r.getRight(), r.getCentreY(), r.getCentreX(), r.getBottom());
    else
        p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(), 3.0f);
    return p;
}

// Velocity from cool to hot, as in Reaper: blue, green, amber, red
juce::Colour velocityColour (int velocity)
{
    const auto t = (float) velocity / 127.0f;
    if (t < 0.4f)  return blue.interpolatedWith (green, t / 0.4f);
    if (t < 0.75f) return green.interpolatedWith (amber, (t - 0.4f) / 0.35f);
    return amber.interpolatedWith (red, (t - 0.75f) / 0.25f);
}

class ShapeButton : public juce::Button
{
public:
    ShapeButton (int s) : juce::Button ({}), shape (s) { setClickingTogglesState (false); }

    void paintButton (juce::Graphics& g, bool highlighted, bool) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        if (getToggleState() || highlighted)
        {
            g.setColour (orange.withAlpha (getToggleState() ? 0.3f : 0.15f));
            g.fillRoundedRectangle (r, 4.0f);
        }
        g.setColour (ink);
        g.fillPath (notePath (r.withSizeKeepingCentre (14.0f, 12.0f), shape));
    }

private:
    int shape;
};

// The Quantize settings in a call-out: how far the notes move toward the grid, the swing, and Apply
class QuantizeBox : public juce::Component
{
public:
    QuantizeBox (int strength, int swing, std::function<void (int, int)> apply) : onApply (std::move (apply))
    {
        auto setup = [this] (juce::Slider& s, juce::Label& l, const juce::String& text, double min, double max, double value)
        {
            s.setSliderStyle (juce::Slider::LinearHorizontal);
            s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 20);
            s.setRange (min, max, 1.0);
            s.setValue (value, juce::dontSendNotification);
            s.setTextValueSuffix (" %");
            l.setText (text, juce::dontSendNotification);
            l.setColour (juce::Label::textColourId, ink);
            addAndMakeVisible (s);
            addAndMakeVisible (l);
        };
        setup (strength_, strengthLabel, TRANS ("Strength"), 0.0, 100.0, strength);
        setup (swing_, swingLabel, TRANS ("Swing"), 50.0, 75.0, swing);
        swing_.setTooltip (TRANS ("Where the second note of each pair of grid steps sits: 50 % straight, 67 % a triplet feel"));
        apply_.setButtonText (TRANS ("Apply"));
        apply_.onClick = [this]
        {
            onApply ((int) strength_.getValue(), (int) swing_.getValue());
            if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
                box->dismiss();
        };
        addAndMakeVisible (apply_);
        setSize (280, 112);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (8);
        auto row = r.removeFromTop (28);
        strengthLabel.setBounds (row.removeFromLeft (62));
        strength_.setBounds (row);
        r.removeFromTop (4);
        row = r.removeFromTop (28);
        swingLabel.setBounds (row.removeFromLeft (62));
        swing_.setBounds (row);
        r.removeFromTop (6);
        apply_.setBounds (r.removeFromRight (90));
    }

private:
    juce::Slider strength_, swing_;
    juce::Label strengthLabel, swingLabel;
    juce::TextButton apply_;
    std::function<void (int, int)> onApply;
};

// The Humanize settings in a call-out: how far the starts and the velocities may move, and Apply
class HumanizeBox : public juce::Component
{
public:
    HumanizeBox (double ms, int velocity, std::function<void (double, int)> apply) : onApply (std::move (apply))
    {
        auto setup = [this] (juce::Slider& s, juce::Label& l, const juce::String& text, double max, double value, const juce::String& suffix)
        {
            s.setSliderStyle (juce::Slider::LinearHorizontal);
            s.setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 20);
            s.setRange (0.0, max, 1.0);
            s.setValue (value, juce::dontSendNotification);
            s.setTextValueSuffix (suffix);
            l.setText (text, juce::dontSendNotification);
            l.setColour (juce::Label::textColourId, ink);
            addAndMakeVisible (s);
            addAndMakeVisible (l);
        };
        setup (timing, timingLabel, TRANS ("Timing"), 60.0, ms, " ms");
        setup (velocity_, velocityLabel, TRANS ("Velocity"), 60.0, (double) velocity, "");
        apply_.setButtonText (TRANS ("Apply"));
        apply_.onClick = [this]
        {
            onApply (timing.getValue(), (int) velocity_.getValue());
            if (auto* box = findParentComponentOfClass<juce::CallOutBox>())
                box->dismiss();
        };
        addAndMakeVisible (apply_);
        setSize (280, 112);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (8);
        auto row = r.removeFromTop (28);
        timingLabel.setBounds (row.removeFromLeft (62));
        timing.setBounds (row);
        r.removeFromTop (4);
        row = r.removeFromTop (28);
        velocityLabel.setBounds (row.removeFromLeft (62));
        velocity_.setBounds (row);
        r.removeFromTop (6);
        apply_.setBounds (r.removeFromRight (90));
    }

private:
    juce::Slider timing, velocity_;
    juce::Label timingLabel, velocityLabel;
    juce::TextButton apply_;
    std::function<void (double, int)> onApply;
};
}

PianoRoll::PianoRoll (AppState& a) : app (a)
{
    app.project.listeners.add (this);
    app.selectionChanged.addChangeListener (this);

    scoreButton.setClickingTogglesState (true);
    scoreButton.setTooltip (TRANS ("Show the notes as a score: the rhythm is written out for you, in the time signature of the project"));
    scoreButton.onClick = [this] { setNotationShown (scoreButton.getToggleState() ? 1 : 0); };
    addAndMakeVisible (scoreButton);
    addChildComponent (score);

    tabView.setTab (true);
    tabButton.setClickingTogglesState (true);
    tabButton.setTooltip (TRANS ("Show the notes as a guitar tab: the strings and frets are found for you; the tuning is the track's"));
    tabButton.onClick = [this] { setNotationShown (tabButton.getToggleState() ? 2 : 0); };
    addAndMakeVisible (tabButton);
    addChildComponent (tabView);

    tuningBox.setTooltip (TRANS ("The strings of this track, for the tab"));
    for (size_t i = 0; i < tab::presets().size(); ++i)
        tuningBox.addItem (TRANS (tab::presets()[i].name), (int) i + 1);
    tuningBox.onChange = [this]
    {
        if (auto* t = owner(); t != nullptr && tuningBox.getSelectedId() > 0)
        {
            app.project.checkpoint();
            t->tuning = tab::presets()[(size_t) tuningBox.getSelectedId() - 1].pitches;
            app.project.sendClips();
        }
    };
    addChildComponent (tuningBox);

    title.setFont (font (14.0f, true));
    addAndMakeVisible (title);

    for (int d = 2; d <= 64; d *= 2)   // item id: the divisor; a triplet note is 2/3 of the straight one, so its divisor is 3/2 of it
    {
        grid.addItem ("1/" + juce::String (d), d);
        if (d <= 32)
            grid.addItem ("1/" + juce::String (d) + "T", d * 3 / 2);
    }
    grid.setSelectedId (16, juce::dontSendNotification);
    grid.setTooltip (TRANS ("Grid"));
    grid.onChange = [this]
    {
        gridNote = 1.0 / (double) juce::jmax (2, grid.getSelectedId());
        lastLength = gridStep();
        repaint();
    };
    addAndMakeVisible (grid);

    poly.addItem (TRANS ("2nd time signature: off"), 1);   // item id: beats * 100 + note value
    for (auto [n, d] : commonSignatures())
        poly.addItem (TRANS ("2nd time signature: ") + juce::String (n) + "/" + juce::String (d), n * 100 + d);
    poly.setSelectedId (app.project.polyNum > 0 ? app.project.polyNum * 100 + app.project.polyDen : 1, juce::dontSendNotification);
    poly.setTooltip (TRANS ("A second time signature laid over the first, at the same tempo (4/4 over 7/8). Its bar lines are drawn in teal; notes snap to the nearest line of either grid"));
    poly.onChange = [this]
    {
        const int id = poly.getSelectedId();
        app.project.polyNum = id > 1 ? id / 100 : 0;
        app.project.polyDen = id > 1 ? id % 100 : 4;
        app.project.sendSettings();
    };
    addAndMakeVisible (poly);

    quantize.setTooltip (TRANS ("Quantize") + ": " + TRANS ("Move the start of the selected notes (or all) toward the grid; the strength and a swing are set in the box"));
    quantize.onClick = [this]
    {
        juce::CallOutBox::launchAsynchronously (std::make_unique<QuantizeBox> (quantizeStrength, quantizeSwing, [this, safe = juce::Component::SafePointer<PianoRoll> (this)] (int strength, int swing)   // NOSONAR: clip() is only called while the roll is alive
        {
            auto* c = safe != nullptr ? clip() : nullptr;
            if (c == nullptr)
                return;
            quantizeStrength = strength;
            quantizeSwing = swing;
            app.project.checkpoint();
            if (app.project.polyNum > 0)   // the second signature has lines of its own: the notes go to the nearest of either grid, without swing
            {
                for (size_t i = 0; i < c->notes.size(); ++i)
                    if (selection.empty() || selection.count ((int) i))
                        c->notes[i].start = juce::jmax (0.0, c->notes[i].start + (snapped (c->notes[i].start, false) - c->notes[i].start) * strength / 100.0);
            }
            else
            {
                app.project.quantizeNotes (*c, gridStep() / segment().secondsPerBeat(), strength / 100.0, swing / 100.0, false, selection.empty() ? nullptr : &selection);
            }
            app.project.sendClips();
        }), quantize.getScreenBounds(), nullptr);
    };
    addAndMakeVisible (quantize);

    humanize.setTooltip (TRANS ("Humanize") + ": " + TRANS ("Loosen the selected notes (or all): a random shift of the start and of the velocity"));
    humanize.onClick = [this]
    {
        juce::CallOutBox::launchAsynchronously (std::make_unique<HumanizeBox> (humanizeMs, humanizeVelocity, [this, safe = juce::Component::SafePointer<PianoRoll> (this)] (double ms, int velocity)   // NOSONAR: clip() is only called while the roll is alive
        {
            auto* c = safe != nullptr ? clip() : nullptr;
            if (c == nullptr)
                return;
            humanizeMs = ms;
            humanizeVelocity = velocity;
            app.project.checkpoint();
            juce::Random random;
            for (size_t i = 0; i < c->notes.size(); ++i)
                if (selection.empty() || selection.count ((int) i))
                {
                    auto& n = c->notes[i];
                    n.start = juce::jmax (0.0, n.start + (random.nextDouble() * 2.0 - 1.0) * ms * 0.001);
                    n.velocity = juce::jlimit (1, 127, n.velocity + (int) std::lround ((random.nextDouble() * 2.0 - 1.0) * velocity));
                }
            finishEdit();
            app.project.sendClips();
        }), humanize.getScreenBounds(), nullptr);
    };
    addAndMakeVisible (humanize);

    static const char* shapeTips[] { "Rectangle", "Triangle", "Diamond" };
    for (int i = 0; i < 3; ++i)
    {
        shapeButtons[i] = std::make_unique<ShapeButton> (i);
        shapeButtons[i]->setTooltip (TRANS ("Note shape: ") + TRANS (shapeTips[i]) + TRANS (" (selected notes, or the next new ones)"));
        shapeButtons[i]->setToggleState (i == 0, juce::dontSendNotification);
        shapeButtons[i]->onClick = [this, i]
        {
            newShape = i;
            for (int k = 0; k < 3; ++k)
                shapeButtons[k]->setToggleState (k == i, juce::dontSendNotification);
            auto* c = clip();
            if (c == nullptr || selection.empty())
                return;
            app.project.checkpoint();
            for (int n : selection)
                c->notes[(size_t) n].shape = i;
            app.project.sendClips();
        };
        addAndMakeVisible (*shapeButtons[i]);
    }

    hBar.setAutoHide (false);
    hBar.addListener (this);
    addAndMakeVisible (hBar);

    setWantsKeyboardFocus (true);
    startTimerHz (30);
}

PianoRoll::~PianoRoll()
{
    app.project.listeners.remove (this);
    app.selectionChanged.removeChangeListener (this);
}

Track* PianoRoll::owner() const
{
    Track* t = nullptr;
    app.project.findClip (clipId, &t);
    return t;
}

juce::Rectangle<int> PianoRoll::notesArea() const
{
    return { keyWidth, toolbarHeight + rulerHeight, juce::jmax (0, getWidth() - keyWidth),
             juce::jmax (0, getHeight() - toolbarHeight - rulerHeight - velocityHeight - barHeight) };
}

juce::Rectangle<int> PianoRoll::velocityArea() const
{
    return { keyWidth, getHeight() - velocityHeight - barHeight, juce::jmax (0, getWidth() - keyWidth), velocityHeight };
}

double PianoRoll::snapped (double t, bool bypass) const
{
    if (bypass)
        return t;
    const double step = gridStep();
    auto best = std::round (t / step) * step;
    if (app.project.polyNum > 0)   // the second signature: its beats run from the start of the tempo segment
    {
        const double beat = app.project.polyBeat (segment()), origin = segment().start - clip()->start;
        const auto other = origin + std::round ((t - origin) / beat) * beat;
        if (std::abs (other - t) < std::abs (best - t))
            best = other;
    }
    return best;
}

void PianoRoll::setClip (const juce::Uuid& id)
{
    clipId = id;
    selection.clear();
    scrollSec = 0.0;
    if (auto* c = clip(); c != nullptr && ! c->notes.empty())
    {
        int lo = 127, hi = 0;
        for (auto& n : c->notes)
        {
            lo = juce::jmin (lo, n.note);
            hi = juce::jmax (hi, n.note);
        }
        const int rows = juce::jmax (8, notesArea().getHeight() / noteHeight);
        topNote = juce::jlimit (rows, 127, (lo + hi) / 2 + rows / 2);
    }
    else
        topNote = 76;
    update();
}

void PianoRoll::update()
{
    auto* c = clip();
    if (c == nullptr)
    {
        clipId = juce::Uuid::null();
        title.setText (TRANS ("Double-click a MIDI clip in the timeline to edit its notes"), juce::dontSendNotification);
    }
    else
    {
        if (auto* t = owner())
            title.setText (c->name + "   -   " + t->name, juce::dontSendNotification);
        std::erase_if (selection, [&] (int i) { return i >= (int) c->notes.size(); });
    }
    updateNoteNames();
    updateScrollBar();
    if (score.isVisible())
        score.setClip (clipId);
    if (tabView.isVisible())
    {
        tabView.setClip (clipId);
        syncTuningBox();
    }
    repaint();
}

void PianoRoll::updateScrollBar()
{
    auto* c = clip();
    const double visible = juce::jmax (0, getWidth() - keyWidth) / pps;
    const double end = c != nullptr ? c->length + segment().secondsPerBar() : visible;
    hBar.setRangeLimits (0.0, juce::jmax (end, scrollSec + visible), juce::dontSendNotification);
    hBar.setCurrentRange (scrollSec, visible, juce::dontSendNotification);
}

void PianoRoll::updateNoteNames()
{
    juce::StringArray names;
    if (auto* t = owner())
        for (auto& s : t->plugins)
            if (auto* p = app.engine->getPluginInstance (s.id); p != nullptr && p->acceptsMidi())
            {
                bool any = false;
                for (int note = 0; note < 128; ++note)
                {
                    names.add (p->getNameForMidiNoteNumber (note, 1).value_or (juce::String()));
                    any = any || names[note].isNotEmpty();
                }
                if (! any)
                    names.clear();
                break;
            }
    if (names == noteNames)
        return;
    noteNames = names;
    keyWidth = noteNames.isEmpty() ? 62 : 140;
    resized();
    repaint();
}

void PianoRoll::setScroll (double sec, int top)
{
    scrollSec = juce::jmax (0.0, sec);
    const int rows = notesArea().getHeight() / noteHeight;
    topNote = juce::jlimit (juce::jmin (127, rows), 127, top);
    updateScrollBar();
    repaint();
}

void PianoRoll::syncTuningBox()
{
    int id = 0;   // a tuning that is not one of ours shows as nothing chosen
    if (auto* t = owner())
    {
        const auto tuning = tab::tuningOf (*t);
        for (size_t i = 0; i < tab::presets().size(); ++i)
            if (tab::presets()[i].pitches == tuning)
                id = (int) i + 1;
    }
    tuningBox.setSelectedId (id, juce::dontSendNotification);
    if (id == 0)   // a tuning of a file that is not on the list: its notes
        if (auto* t = owner())
        {
            juce::String names;
            for (int p : tab::tuningOf (*t))
                names << (names.isEmpty() ? "" : " ") << juce::MidiMessage::getMidiNoteName (p, true, true, 4);
            tuningBox.setText (names, juce::dontSendNotification);
        }
}

void PianoRoll::showNotation (int mode)
{
    const bool on = mode != 0;
    score.setVisible (mode == 1);
    tabView.setVisible (mode == 2);
    tuningBox.setVisible (mode == 2);
    for (juce::Component* c : { (juce::Component*) &grid, (juce::Component*) &poly, (juce::Component*) &quantize, (juce::Component*) &humanize,
                                (juce::Component*) shapeButtons[0].get(), (juce::Component*) shapeButtons[1].get(), (juce::Component*) shapeButtons[2].get() })
        c->setVisible (! on);
    if (mode == 1)
        score.setClip (clipId);
    if (mode == 2)
    {
        tabView.setClip (clipId);
        syncTuningBox();
    }
    resized();
    repaint();
}

void PianoRoll::resized()
{
    score.setBounds (getLocalBounds().withTrimmedTop (toolbarHeight));
    tabView.setBounds (getLocalBounds().withTrimmedTop (toolbarHeight));
    auto r = getLocalBounds().removeFromTop (toolbarHeight).reduced (8, 4);
    scoreButton.setBounds (r.removeFromRight (64));
    r.removeFromRight (6);
    tabButton.setBounds (r.removeFromRight (56));
    r.removeFromRight (8);
    if (tuningBox.isVisible())
    {
        tuningBox.setBounds (r.removeFromRight (230));
        r.removeFromRight (8);
    }
    for (int i = 2; i >= 0; --i)
        shapeButtons[i]->setBounds (r.removeFromRight (28));
    r.removeFromRight (6);
    humanize.setBounds (r.removeFromRight (32));
    r.removeFromRight (6);
    quantize.setBounds (r.removeFromRight (32));
    r.removeFromRight (6);
    grid.setBounds (r.removeFromRight (80));
    r.removeFromRight (6);
    poly.setBounds (r.removeFromRight (200));
    r.removeFromRight (8);
    title.setBounds (r);
    hBar.setBounds (keyWidth, getHeight() - barHeight, juce::jmax (0, getWidth() - keyWidth), barHeight);
    updateScrollBar();
}

void PianoRoll::timerCallback()
{
    if (! isShowing() || clip() == nullptr)
        return;
    if (score.isVisible())
        score.followPlayhead();
    if (tabView.isVisible())
        tabView.followPlayhead();
    if (++namesTick >= 30)   // a kit loads in the background and can be changed at any time
    {
        namesTick = 0;
        updateNoteNames();
    }
    auto* c = clip();
    const int x = (int) xAtTime (app.engine->getPositionSeconds() - c->start);
    if (x != lastPlayheadX)
    {
        repaint (lastPlayheadX - 3, toolbarHeight, 6, getHeight());
        repaint (x - 3, toolbarHeight, 6, getHeight());
        lastPlayheadX = x;
    }
}

juce::Rectangle<float> PianoRoll::noteRect (const Note& n) const
{
    const float y = (float) yAtNote (n.note), height = (float) noteHeight - 1.0f;
    if (n.shape == 0)
        return { xAtTime (n.start), y, juce::jmax (4.0f, (float) (n.length * pps)), height };
    return { xAtTime (n.start) - (n.shape == 2 ? height * 0.5f : 0.0f), y, height, height };   // a diamond is centred on the start, a triangle begins there
}

int PianoRoll::hitNote (juce::Point<int> p) const
{
    auto* c = clip();
    if (c == nullptr)
        return -1;
    for (int i = (int) c->notes.size() - 1; i >= 0; --i)
    {
        auto& n = c->notes[(size_t) i];
        if (noteRect (n).contains (p.toFloat()))
            return i;
    }
    return -1;
}

void PianoRoll::preview (int note, bool on)
{
    if (auto* t = owner())
        app.engine->sendLiveMidi (t->id, on ? juce::MidiMessage::noteOn (1, note, (juce::uint8) 100) : juce::MidiMessage::noteOff (1, note));
}

void PianoRoll::paint (juce::Graphics& g)
{
    body (g, getLocalBounds());
    g.setColour (cardTop.withAlpha (0.6f));
    g.fillRect (0, 0, getWidth(), toolbarHeight);
    g.setColour (groove);
    g.fillRect (0, toolbarHeight - 1, getWidth(), 1);

    auto* c = clip();
    auto* t = owner();
    if (c == nullptr || t == nullptr)
        return;

    const auto area = notesArea();
    const auto seg = segment();
    const double spb = seg.secondsPerBeat();
    const double num = (double) seg.num;
    const double gridBeats = gridStep() / spb;   // the grid as a fraction of a beat
    const int rows = area.getHeight() / noteHeight + 1;

    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (area);
        for (int i = 0; i < rows; ++i)
        {
            const int note = topNote - i;
            if (note < 0)
                break;
            const int y = yAtNote (note);
            g.setColour (isBlack (note) ? (dark ? juce::Colours::black.withAlpha (0.22f) : ink.withAlpha (0.07f))
                                        : juce::Colours::white.withAlpha (dark ? 0.045f : 0.35f));
            g.fillRect (area.getX(), y, area.getWidth(), noteHeight);
            g.setColour (ink.withAlpha (note % 12 == 0 ? 0.22f : 0.06f));
            g.fillRect (area.getX(), y + noteHeight - 1, area.getWidth(), 1);
        }

        const double t0 = c->start + scrollSec, t1 = c->start + timeAtX ((float) area.getRight());
        const double pxBeat = pps * spb;
        const double stepBeats = pxBeat >= 10.0 ? 1.0 : num;
        for (auto i = (juce::int64) std::floor ((t0 - seg.start) / spb / stepBeats); seg.start + (double) i * stepBeats * spb <= t1; ++i)
        {
            const double beat = (double) i * stepBeats;
            const float x = xAtTime (seg.start + beat * spb - c->start);
            g.setColour (ink.withAlpha (std::fmod (beat, num) == 0.0 ? 0.2f : 0.08f));
            g.fillRect (x, (float) area.getY(), 1.0f, (float) area.getHeight());
            if (stepBeats == 1.0 && gridBeats < 1.0 && pxBeat * gridBeats >= 8.0)
            {
                g.setColour (ink.withAlpha (0.04f));
                for (double sub = gridBeats; sub < 1.0; sub += gridBeats)
                    g.fillRect (x + (float) (pxBeat * sub), (float) area.getY(), 1.0f, (float) area.getHeight());
            }
        }

        if (app.project.polyNum > 0)
        {
            const double beat = app.project.polyBeat (seg), origin = seg.start - c->start;
            const bool beats = beat * pps >= 6.0;
            for (auto k = (juce::int64) std::floor ((scrollSec - origin) / beat); origin + (double) k * beat <= timeAtX ((float) area.getRight()); ++k)
            {
                const bool bar = k % app.project.polyNum == 0;
                if (! bar && ! beats)
                    continue;
                g.setColour (teal.withAlpha (bar ? 0.75f : 0.35f));
                g.fillRect (xAtTime (origin + (double) k * beat), (float) area.getY(), 1.0f, (float) area.getHeight());
            }
        }

        const float endX = xAtTime (c->length);
        g.setColour (dark ? juce::Colours::black.withAlpha (0.25f) : ink.withAlpha (0.1f));
        g.fillRect (endX, (float) area.getY(), (float) area.getRight() - endX, (float) area.getHeight());

        if (c->loopLength > 0.0)   // a clip pulled out past its pattern: the repeats are shown dimmed, edit the first one
        {
            g.setColour (ink.withAlpha (0.25f));
            for (int k = 1; c->loopOrigin + k * c->loopLength < c->length && k < 2000; ++k)
                g.fillRect (xAtTime (c->loopOrigin + k * c->loopLength), (float) area.getY(), 1.0f, (float) area.getHeight());
            g.setColour (grey (t->colour).withAlpha (0.25f));
            for (auto& n : c->repeatedNotes())
                g.fillPath (notePath (noteRect (n).translated (0.0f, 0.5f), n.shape));
        }

        // A note written twice at the same place (in this clip, or in a MIDI clip lying on it) plays louder: mark it
        std::map<std::pair<int, juce::int64>, int> copies;
        for (auto& o : t->clips)
            if (o.type == Clip::Type::midi && o.end() > c->start && o.start < c->end())
                for (auto& n : o.notes)
                    ++copies[{ n.note, std::llround ((o.start + n.start) * 1000.0) }];

        for (size_t i = 0; i < c->notes.size(); ++i)
        {
            auto& n = c->notes[i];
            const auto r = noteRect (n).translated (0.0f, 0.5f);
            const bool sel = selection.count ((int) i) > 0;
            const int count = copies[{ n.note, std::llround ((c->start + n.start) * 1000.0) }];
            const auto path = notePath (r, n.shape);
            g.setColour (grey (t->colour).withAlpha (0.45f + 0.55f * (float) n.velocity / 127.0f));
            g.fillPath (path);
            g.setColour (sel ? juce::Colours::white : count > 1 ? red : grey (t->colour).darker (0.5f));
            g.strokePath (path, juce::PathStrokeType (sel || count > 1 ? 2.0f : 1.0f));
            if (count > 1 && r.getWidth() >= 24.0f && noteHeight >= 12)
            {
                g.setColour (red);
                g.setFont (font (10.0f, true));
                g.drawText (juce::String (juce::CharPointer_UTF8 ("\xc3\x97")) + juce::String (count), r.reduced (3.0f, 0.0f), juce::Justification::centredRight);
            }
        }
    }

    if (drag == Drag::marquee)
    {
        g.setColour (orange.withAlpha (0.15f));
        g.fillRect (marquee);
        g.setColour (orange);
        g.drawRect (marquee);
    }

    // keyboard
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (0, area.getY(), keyWidth, area.getHeight());
        for (int i = 0; i < rows; ++i)
        {
            const int note = topNote - i;
            if (note < 0)
                break;
            const int y = yAtNote (note);
            const bool black = isBlack (note) && noteNames.isEmpty();
            g.setColour (black ? juce::Colour (dark ? 0xff17191e : theme::ink.getARGB()) : juce::Colour (dark ? 0xffc4c8d0 : 0xffffffff));
            g.fillRect (0, y, black ? (int) (keyWidth * 0.62f) : keyWidth, noteHeight);
            g.setColour (groove);
            g.fillRect (0, y + noteHeight - 1, keyWidth, 1);
            if (noteNames[note].isNotEmpty())
            {
                g.setColour (dark ? juce::Colour (0xff17191e) : theme::ink);   // the keys are light in both looks
                g.setFont (font (11.0f));
                g.drawText (noteNames[note], 6, y, keyWidth - 12, noteHeight, juce::Justification::centredLeft, true);
            }
            else if (note % 12 == 0)
            {
                g.setColour (theme::inkDim);
                g.setFont (font (11.0f, true));
                g.drawText (noteName (note), 0, y, keyWidth - 6, noteHeight, juce::Justification::centredRight, false);
            }
        }
    }

    // ruler
    g.setColour (frameTop);
    g.fillRect (0, toolbarHeight, getWidth(), rulerHeight);
    g.setColour (groove);
    g.fillRect (0, toolbarHeight + rulerHeight - 1, getWidth(), 1);
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (keyWidth, toolbarHeight, getWidth() - keyWidth, rulerHeight);
        const auto seg = segment();
        const double barSec = seg.secondsPerBar();
        const double t0 = c->start + scrollSec;
        for (auto b = (juce::int64) std::floor ((t0 - seg.start) / barSec); seg.start + (double) b * barSec <= c->start + timeAtX ((float) getWidth()); ++b)
        {
            const float x = xAtTime (seg.start + (double) b * barSec - c->start);
            g.setColour (ink.withAlpha (0.5f));
            g.fillRect (x, (float) toolbarHeight + 6.0f, 1.0f, (float) rulerHeight - 7.0f);
            g.setColour (ink);
            g.setFont (font (11.5f, true));
            g.drawText (juce::String (seg.firstBar + b + 1), (int) x + 4, toolbarHeight + 2, 40, 14, juce::Justification::centredLeft, false);
        }
    }

    // velocity lane
    const auto va = velocityArea();
    g.setColour (dark ? juce::Colours::black.withAlpha (0.15f) : juce::Colours::white.withAlpha (0.5f));
    g.fillRect (va);
    g.setColour (groove);
    g.fillRect (va.getX(), va.getY(), va.getWidth(), 1);
    g.setColour (inkDim);
    g.setFont (font (10.5f));
    g.drawText (laneName (laneMode) + " v", 0, va.getY(), keyWidth - 6, 16, juce::Justification::centredRight, false);
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (va);
        if (laneMode != 0)
        {
            const float zero = laneMode == CcEvent::pitchBend ? laneY (8192, laneMode) : (float) va.getBottom() - 4.0f;
            g.setColour (groove.withAlpha (0.6f));
            g.fillRect ((float) keyWidth, zero, (float) va.getWidth(), 1.0f);
            const CcEvent* prev = nullptr;
            for (auto& e : c->cc)
                if (e.controller == laneMode)
                {
                    const float x = xAtTime (e.time), y = laneY (e.value, laneMode);
                    if (prev != nullptr)   // the value holds until the next event
                    {
                        g.setColour (grey (t->colour).withAlpha (0.35f));
                        g.fillRect (xAtTime (prev->time), laneY (prev->value, laneMode), x - xAtTime (prev->time), 1.5f);
                    }
                    g.setColour (grey (t->colour));
                    g.fillRect (x - 1.0f, juce::jmin (y, zero), 2.0f, std::abs (zero - y) + 1.0f);
                    g.fillEllipse (x - 3.0f, y - 3.0f, 6.0f, 6.0f);
                    prev = &e;
                }
        }
        else
        for (size_t i = 0; i < c->notes.size(); ++i)
        {
            auto& n = c->notes[i];
            const float h = (float) (velocityHeight - 10) * (float) n.velocity / 127.0f;
            const float x = xAtTime (n.start);
            const auto colour = velocityColour (n.velocity);
            g.setColour (selection.count ((int) i) ? colour : colour.withAlpha (0.7f));
            g.fillRoundedRectangle (x - 1.0f, (float) va.getBottom() - 4.0f - h, 2.0f, h, 1.0f);
            g.fillEllipse (x - 2.5f, (float) va.getBottom() - 6.5f - h, 5.0f, 5.0f);
        }
    }

    const float px = xAtTime (app.engine->getPositionSeconds() - c->start);
    if (px >= (float) keyWidth && px <= (float) getWidth())
    {
        g.setColour (orange);
        g.fillRect (px - 0.5f, (float) toolbarHeight, 2.0f, (float) (getHeight() - toolbarHeight));
    }
}

void PianoRoll::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    auto* c = clip();
    if (c == nullptr)
        return;
    const auto p = e.getPosition();
    drag = Drag::none;
    originals.clear();
    checkpointed = false;
    primaryIndex = -1;

    if (p.y < toolbarHeight)
        return;

    if (p.y < toolbarHeight + rulerHeight)
    {
        drag = Drag::scrub;
        app.engine->setPosition (c->start + juce::jmax (0.0, timeAtX ((float) p.x)));
        return;
    }

    if (p.x < keyWidth && p.y >= velocityArea().getY())   // the label of the lane
    {
        showLaneMenu();
        return;
    }

    if (p.x < keyWidth)
    {
        previewing = juce::jlimit (0, 127, noteAtY (p.y));
        preview (previewing, true);
        return;
    }

    if (velocityArea().contains (p) && laneMode != 0)
    {
        drag = e.mods.isPopupMenu() ? Drag::ccErase : Drag::ccDraw;   // paint values with the mouse; the right button erases
        mouseDrag (e);
        return;
    }
    if (velocityArea().contains (p))
    {
        for (size_t i = 0; i < c->notes.size(); ++i)
            if (std::abs (xAtTime (c->notes[i].start) - (float) p.x) <= 6.0f)
                primaryIndex = (int) i;
        if (primaryIndex >= 0)
        {
            drag = Drag::velocity;
            mouseDrag (e);
        }
        return;
    }

    const int idx = hitNote (p);
    if (e.mods.isPopupMenu())
    {
        if (idx >= 0)
        {
            app.project.checkpoint();
            c->notes.erase (c->notes.begin() + idx);
            selection.clear();
            app.project.sendClips();
        }
        return;
    }

    if (idx < 0)
    {
        selectionBefore = e.mods.isShiftDown() ? selection : std::set<int>();
        selection = selectionBefore;
        drag = Drag::marquee;
        marquee = { p, p };
        repaint();
        return;
    }

    if (e.mods.isShiftDown())
    {
        if (! selection.erase (idx))
            selection.insert (idx);
    }
    else if (selection.count (idx) == 0)
        selection = { idx };

    const auto r = juce::Rectangle<float> (xAtTime (c->notes[(size_t) idx].start), (float) yAtNote (c->notes[(size_t) idx].note),
                                           juce::jmax (4.0f, (float) (c->notes[(size_t) idx].length * pps)), (float) noteHeight);
    drag = ((float) p.x > r.getRight() - 6.0f && r.getWidth() > 12.0f && c->notes[(size_t) idx].shape == 0) ? Drag::resize : Drag::move;
    primaryIndex = idx;
    grabTime = timeAtX ((float) p.x);
    grabNote = noteAtY (p.y);
    for (int i : selection)
        originals.push_back ({ i, c->notes[(size_t) i] });
    if (drag == Drag::move)
    {
        previewing = c->notes[(size_t) idx].note;
        preview (previewing, true);
    }
    repaint();
}

void PianoRoll::mouseDrag (const juce::MouseEvent& e)
{
    auto* c = clip();
    if (c == nullptr)
        return;
    const double t = timeAtX ((float) e.x);

    auto beginEdit = [this]
    {
        if (! checkpointed)
        {
            app.project.checkpoint();
            checkpointed = true;
        }
    };

    switch (drag)
    {
        case Drag::none: break;
        case Drag::scrub:
            app.engine->setPosition (c->start + juce::jmax (0.0, t));
            break;
        case Drag::marquee:
        {
            const auto area = notesArea();
            const juce::Point<int> pos (juce::jlimit (area.getX(), area.getRight(), e.x), juce::jlimit (area.getY(), area.getBottom(), e.y));
            marquee = juce::Rectangle<int>::leftTopRightBottom (juce::jmin (e.getMouseDownX(), pos.x), juce::jmin (e.getMouseDownY(), pos.y),
                                                                juce::jmax (e.getMouseDownX(), pos.x), juce::jmax (e.getMouseDownY(), pos.y));
            selection = selectionBefore;
            for (size_t i = 0; i < c->notes.size(); ++i)
            {
                auto& n = c->notes[i];
                const auto r = noteRect (n).toNearestInt();
                if (r.intersects (marquee))
                    selection.insert ((int) i);
            }
            repaint();
            break;
        }
        case Drag::move:
        {
            if (primaryIndex < 0 || ! e.mouseWasDraggedSinceMouseDown())
                break;
            beginEdit();
            const auto& po = *std::find_if (originals.begin(), originals.end(), [this] (auto& o) { return o.index == primaryIndex; });
            double dt = snapped (po.note.start + (t - grabTime), e.mods.isAltDown()) - po.note.start;
            double minStart = 1.0e12;
            int lo = 127, hi = 0;
            for (auto& o : originals)
            {
                minStart = juce::jmin (minStart, o.note.start);
                lo = juce::jmin (lo, o.note.note);
                hi = juce::jmax (hi, o.note.note);
            }
            dt = juce::jmax (dt, -minStart);
            const int dn = juce::jlimit (-lo, 127 - hi, noteAtY (e.y) - grabNote);
            for (auto& o : originals)
            {
                c->notes[(size_t) o.index].start = o.note.start + dt;
                c->notes[(size_t) o.index].note = o.note.note + dn;
            }
            const int now = c->notes[(size_t) primaryIndex].note;
            if (now != previewing)
            {
                preview (previewing, false);
                previewing = now;
                preview (previewing, true);
            }
            app.project.sendClips();
            break;
        }
        case Drag::resize:
        {
            if (primaryIndex < 0)
                break;
            beginEdit();
            const auto& po = *std::find_if (originals.begin(), originals.end(), [this] (auto& o) { return o.index == primaryIndex; });
            const double delta = snapped (t, e.mods.isAltDown()) - (po.note.start + po.note.length);
            for (auto& o : originals)
                c->notes[(size_t) o.index].length = juce::jmax (0.02, o.note.length + delta);
            app.project.sendClips();
            break;
        }
        case Drag::ccDraw:
        case Drag::ccErase:
        {
            beginEdit();
            const double at = juce::jmax (0.0, snapped (timeAtX ((float) e.x), e.mods.isAltDown()));
            const double half = gridStep() * 0.5;
            if (drag == Drag::ccErase)
                std::erase_if (c->cc, [&] (auto& ev) { return ev.controller == laneMode && std::abs (ev.time - at) <= half; });
            else
            {
                const int value = laneValue (e.y, laneMode);
                auto same = std::find_if (c->cc.begin(), c->cc.end(), [&] (auto& ev) { return ev.controller == laneMode && std::abs (ev.time - at) < 1.0e-4; });
                if (same != c->cc.end())
                    same->value = value;
                else
                {
                    const CcEvent added { at, laneMode, value };
                    c->cc.insert (std::upper_bound (c->cc.begin(), c->cc.end(), added, [] (auto& a, auto& b) { return a.time < b.time; }), added);
                }
            }
            app.project.sendClips();
            break;
        }
        case Drag::velocity:
        {
            if (primaryIndex < 0 || primaryIndex >= (int) c->notes.size())
                break;
            beginEdit();
            const auto va = velocityArea();
            const int v = juce::jlimit (1, 127, (int) juce::jmap ((float) e.y, (float) va.getBottom() - 4.0f, (float) va.getBottom() - 4.0f - (float) (velocityHeight - 10), 1.0f, 127.0f));
            if (selection.count (primaryIndex))
                for (int i : selection)
                    c->notes[(size_t) i].velocity = v;
            else
                c->notes[(size_t) primaryIndex].velocity = v;
            app.project.sendClips();
            break;
        }
    }
}

juce::String PianoRoll::laneName (int mode)
{
    switch (mode)
    {
        case 0: return "velocity";
        case 1: return "modulation";
        case 7: return "volume";
        case 10: return "pan";
        case 11: return "expression";
        case 64: return "sustain";
        case CcEvent::pitchBend: return TRANS ("pitch bend");
        default: return TRANS ("CC ") + juce::String (mode);
    }
}

float PianoRoll::laneY (int value, int mode) const
{
    const auto va = velocityArea();
    const float bottom = (float) va.getBottom() - 4.0f, height = (float) (velocityHeight - 10);
    return bottom - height * (float) value / (mode == CcEvent::pitchBend ? 16383.0f : 127.0f);
}

int PianoRoll::laneValue (int y, int mode) const
{
    const auto va = velocityArea();
    const float bottom = (float) va.getBottom() - 4.0f, height = (float) (velocityHeight - 10);
    const float f = juce::jlimit (0.0f, 1.0f, (bottom - (float) y) / height);
    return mode == CcEvent::pitchBend ? (int) std::lround (f * 16383.0f) : (int) std::lround (f * 127.0f);
}

void PianoRoll::showLaneMenu()
{
    juce::PopupMenu menu;
    menu.addItem (1000, TRANS ("Velocity"), true, laneMode == 0);
    menu.addSeparator();
    for (int mode : { 1, 7, 10, 11, 64, 128 })
        menu.addItem (1000 + mode, laneName (mode), true, laneMode == mode);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (juce::Rectangle<int> (0, velocityArea().getY(), keyWidth, 16))),
                        [safe = juce::Component::SafePointer<PianoRoll> (this)] (int r)
    {
        if (safe == nullptr || r == 0)
            return;
        safe->laneMode = r - 1000;
        safe->repaint();
    });
}

void PianoRoll::mouseUp (const juce::MouseEvent&)
{
    if (previewing >= 0)
    {
        preview (previewing, false);
        previewing = -1;
    }
    if (drag == Drag::move || drag == Drag::resize)
        finishEdit();
    if ((drag == Drag::ccDraw || drag == Drag::ccErase) && checkpointed)
        checkpointed = false;
    if (drag == Drag::marquee)
        repaint();
    drag = Drag::none;
    originals.clear();
}

void PianoRoll::finishEdit()
{
    auto* c = clip();
    if (c == nullptr)
        return;
    double end = 0.0;
    for (auto& n : c->notes)
        end = juce::jmax (end, n.start + n.length);
    if (end > c->length)
    {
        const double bar = segment().secondsPerBar();
        c->length = std::ceil (end / bar) * bar;
        app.project.sendClips();
    }
    if (primaryIndex >= 0 && primaryIndex < (int) c->notes.size())
        lastLength = c->notes[(size_t) primaryIndex].length;
}

void PianoRoll::mouseDoubleClick (const juce::MouseEvent& e)
{
    auto* c = clip();
    if (c == nullptr || ! notesArea().contains (e.getPosition()))
        return;

    if (const int hit = hitNote (e.getPosition()); hit >= 0)   // a double click on a note deletes it
    {
        app.project.checkpoint();
        c->notes.erase (c->notes.begin() + hit);
        selection.clear();
        app.project.sendClips();
        return;
    }

    const double step = gridStep();
    Note n;
    n.start = juce::jmax (0.0, std::floor (timeAtX ((float) e.x) / step) * step);
    n.length = juce::jmax (step, lastLength);
    n.note = juce::jlimit (0, 127, noteAtY (e.y));
    n.velocity = 100;
    n.shape = newShape;

    app.project.checkpoint();
    if (c->loopLength > 0.0 && n.start >= c->loopOrigin + c->loopLength - 1.0e-9)
        c->bakeLoop();   // a note after the pattern: the repeats become ordinary notes, the clip stops looping
    c->notes.push_back (n);
    selection = { (int) c->notes.size() - 1 };
    previewing = -1;
    preview (n.note, true);
    juce::Timer::callAfterDelay (250, [this, safe = juce::Component::SafePointer<PianoRoll> (this), note = n.note]
    {
        if (safe != nullptr)
            preview (note, false);
    });
    primaryIndex = (int) c->notes.size() - 1;
    finishEdit();
    app.project.sendClips();
}

void PianoRoll::copyNotes (bool cut)
{
    auto* c = clip();
    if (c == nullptr || selection.empty())
        return;
    noteClipboard.clear();
    double first = 1.0e12;
    for (int i : selection)
        first = juce::jmin (first, c->notes[(size_t) i].start);
    for (int i : selection)
    {
        noteClipboard.push_back (c->notes[(size_t) i]);
        noteClipboard.back().start -= first;
    }
    if (app.notify)
        app.notify (juce::String ((int) noteClipboard.size()) + TRANS (" note(s) copied"));
    if (! cut)
        return;
    app.project.checkpoint();
    for (auto it = selection.rbegin(); it != selection.rend(); ++it)
        c->notes.erase (c->notes.begin() + *it);
    selection.clear();
    app.project.sendClips();
}

void PianoRoll::pasteNotes()
{
    auto* c = clip();
    if (c == nullptr || noteClipboard.empty())
        return;
    double at = app.engine->getPositionSeconds() - c->start;   // at the cursor; with the cursor outside the clip, at the left edge of the view
    if (at < 0.0 || at > c->length)
        at = scrollSec;
    at = juce::jmax (0.0, snapped (at, false));
    app.project.checkpoint();
    selection.clear();
    for (auto n : noteClipboard)
    {
        n.start += at;
        c->notes.push_back (n);
        selection.insert ((int) c->notes.size() - 1);
    }
    primaryIndex = -1;
    finishEdit();
    app.project.sendClips();
}

void PianoRoll::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (e.mods.isCtrlDown())
    {
        const double anchor = timeAtX ((float) e.x);
        pps = juce::jlimit (20.0, 2000.0, pps * (w.deltaY > 0 ? 1.15 : 1.0 / 1.15));
        setScroll (anchor - (e.x - keyWidth) / pps, topNote);
    }
    else if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))
        setScroll (scrollSec - (w.deltaX + w.deltaY) * 300.0 / pps, topNote);
    else
        setScroll (scrollSec, topNote + (w.deltaY > 0 ? 3 : -3));
}

bool PianoRoll::keyPressed (const juce::KeyPress& k)
{
    auto* c = clip();
    if (c == nullptr)
        return false;

    if (k == juce::KeyPress::deleteKey || k == juce::KeyPress::backspaceKey)
    {
        if (selection.empty())
            return false;
        app.project.checkpoint();
        for (auto it = selection.rbegin(); it != selection.rend(); ++it)
            c->notes.erase (c->notes.begin() + *it);
        selection.clear();
        app.project.sendClips();
        return true;
    }
    if (k == juce::KeyPress ('a', juce::ModifierKeys::ctrlModifier, 0))
    {
        selection.clear();
        for (int i = 0; i < (int) c->notes.size(); ++i)
            selection.insert (i);
        repaint();
        return true;
    }

    if (k == juce::KeyPress ('c', juce::ModifierKeys::ctrlModifier, 0))
    {
        copyNotes (false);
        return true;
    }
    if (k == juce::KeyPress ('x', juce::ModifierKeys::ctrlModifier, 0))
    {
        copyNotes (true);
        return true;
    }
    if (k == juce::KeyPress ('v', juce::ModifierKeys::ctrlModifier, 0))
    {
        pasteNotes();
        return true;
    }

    const bool up = k.isKeyCode (juce::KeyPress::upKey), down = k.isKeyCode (juce::KeyPress::downKey);
    const bool left = k.isKeyCode (juce::KeyPress::leftKey), right = k.isKeyCode (juce::KeyPress::rightKey);
    if (! selection.empty() && (up || down || left || right))
    {
        app.project.checkpoint();
        const int semis = k.getModifiers().isShiftDown() ? 12 : 1;
        for (int i : selection)
        {
            auto& n = c->notes[(size_t) i];
            if (up || down)
                n.note = juce::jlimit (0, 127, n.note + (up ? semis : -semis));
            else
                n.start = juce::jmax (0.0, n.start + (right ? gridStep() : -gridStep()));
        }
        app.project.sendClips();
        return true;
    }
    return false;
}
}
