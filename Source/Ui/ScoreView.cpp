#include "ScoreView.h"

#include <BinaryData.h>

#include "Core/Engine.h"

namespace daw
{
using namespace theme;
using notation::Event;
using notation::Head;

namespace
{
juce::Typeface::Ptr musicFace()
{
    static const juce::Typeface::Ptr face = juce::Typeface::createSystemTypefaceFor (BinaryData::NotoMusicRegular_ttf, (size_t) BinaryData::NotoMusicRegular_ttfSize);
    return face;
}

constexpr int bottomStep[2] { 30, 18 };   // E4 and G2: the bottom lines of the two staves
constexpr int middleStep[2] { 34, 22 };   // B4 and D3

struct Stem
{
    bool up = true;
    float tip = 0.0f;   // where the stem ends
};
}

ScoreView::ScoreView (AppState& a) : app (a)
{
    setWantsKeyboardFocus (false);
    addAndMakeVisible (hBar);
    hBar.addListener (this);
    hBar.setAutoHide (false);
}

void ScoreView::setClip (const juce::Uuid& id)
{
    if (id != clipId)
        scrollX = 0.0;
    clipId = id;
    rebuild();
}

void ScoreView::rebuild()
{
    notes = {};
    Track* owner = nullptr;
    if (auto* c = app.project.findClip (clipId, &owner); c != nullptr && c->type == Clip::Type::midi)
    {
        notes = notation::build (app.project, *c, tab);
        if (tab)
        {
            tuning = owner != nullptr ? tab::tuningOf (*owner) : tab::presets().front().pitches;
            tab::finger (notes, tuning);
        }
    }
    layout();
    repaint();
}

void ScoreView::setTab (bool on)
{
    tab = on;
    rebuild();
}

void ScoreView::forPrint (const juce::Uuid& clip, int width, bool asTab)
{
    printing = true;
    tab = asTab;
    hBar.setVisible (false);
    setSize (width, (int) ((asTab ? 17.0f : 26.0f) * staffSpace()));
    setClip (clip);
}

std::vector<size_t> ScoreView::lineStarts() const
{
    std::vector<size_t> starts;
    const float room = (float) getWidth() - headerWidth;
    for (size_t i = 0; i < bars.size();)
    {
        starts.push_back (i);
        size_t j = i + 1;
        while (j < bars.size() && bars[j].x1 - bars[i].x0 <= room)
            ++j;
        i = j;
    }
    return starts;
}

void ScoreView::showLine (size_t firstBar, size_t endBar)
{
    printFirst = juce::jmin (firstBar, bars.size());
    printEnd = juce::jmin (endBar, bars.size());
    stretch = 1.0f;
    layout();
    if (printFirst >= printEnd)
        return;
    if (printEnd < bars.size())   // every line but the last is spread to the full width
        for (int pass = 0; pass < 4; ++pass)
        {
            const float w = bars[printEnd - 1].x1 - bars[printFirst].x0;
            stretch = juce::jlimit (1.0f, 2.0f, stretch * ((float) getWidth() - headerWidth) / w);
            layout();
        }
    scrollX = bars[printFirst].x0;
}

void ScoreView::resized()
{
    hBar.setBounds (0, getHeight() - 12, getWidth(), 12);   // (hidden when printing)
    layout();
}

float ScoreView::staffBottom (int staff) const
{
    const float s = staffSpace();
    return top + 4.0f * s + (staff == 0 ? 0.0f : 7.0f * s + 4.0f * s);
}

float ScoreView::yOfStep (int staff, int step) const
{
    return staffBottom (staff) - (float) (step - bottomStep[staff]) * staffSpace() * 0.5f;
}

void ScoreView::layout()
{
    const float s = staffSpace();
    top = tab ? std::max (4.0f * s, ((float) getHeight() - barHeight() - ((float) std::max<size_t> (tuning.size(), 2) - 1.0f) * tabSpace() - 5.0f * s) * 0.5f)
              : std::max (4.0f * s, ((float) getHeight() - barHeight() - 15.0f * s) * 0.5f);
    bars.clear();
    headerWidth = tab ? 1.0f * s + 3.4f * s + 3.0f * s : 1.6f * s + 4.8f * s + 1.2f * s * (float) std::abs (notes.fifths) + (notes.fifths != 0 ? 0.8f : 0.0f) * s + 3.0f * s;
    float x = 0.0f;
    auto spacing = [&] (int gap) { return (2.2f + 4.2f * std::sqrt ((float) gap / 48.0f)) * s; };
    for (size_t bi = 0; bi < notes.bars.size(); ++bi)
    {
        auto& bar = notes.bars[bi];
        BarLayout bl;
        bl.ticks = bar.num * notation::wholeTick / bar.den;
        bl.x0 = x;
        bl.contentX = x + (bar.showSignature && bi > 0 ? 3.2f : bi == 0 ? 1.6f : 0.8f) * s;
        std::set<int> onsets;
        for (auto& staff : bar.staff)
            for (auto& e : staff)
                onsets.insert (e.onset);
        float cursor = bl.contentX;
        for (auto it = onsets.begin(); it != onsets.end(); ++it)
        {
            const int next = std::next (it) != onsets.end() ? *std::next (it) : bl.ticks;
            bool accidental = false;
            for (auto& staff : bar.staff)
                for (auto& e : staff)
                    if (e.onset == *it)
                        for (auto& h : e.heads)
                            accidental = accidental || h.accidental != 0;
            const float room = accidental && ! tab ? 1.5f * s : 0.0f;
            bl.slots.push_back ({ *it, cursor + room + 0.9f * s });
            cursor += spacing (next - *it) * stretch + room;
        }
        cursor += 0.4f * s;
        bl.slots.push_back ({ bl.ticks, cursor - 0.4f * s });
        bl.x1 = cursor + 0.4f * s;
        x = bl.x1;
        bars.push_back (std::move (bl));
    }
    totalWidth = x + 2.0f * s;
    updateScrollBar();
}

void ScoreView::updateScrollBar()
{
    if (printing)
        return;
    const double visible = juce::jmax (1.0f, (float) getWidth() - headerWidth);
    hBar.setRangeLimits (0.0, juce::jmax ((double) totalWidth, visible), juce::dontSendNotification);
    scrollX = juce::jlimit (0.0, juce::jmax (0.0, (double) totalWidth - visible), scrollX);
    hBar.setCurrentRange (scrollX, visible, juce::dontSendNotification);
}

float ScoreView::xAt (const BarLayout& b, int tick) const
{
    for (size_t i = 0; i + 1 < b.slots.size(); ++i)
        if (tick < b.slots[i + 1].onset || i + 2 == b.slots.size())
        {
            const auto& a = b.slots[i];
            const auto& c = b.slots[i + 1];
            if (c.onset == a.onset)
                return a.x;
            return a.x + (c.x - a.x) * (float) juce::jlimit (0.0, 1.0, (double) (tick - a.onset) / (double) (c.onset - a.onset));
        }
    return b.slots.empty() ? b.x0 : b.slots.front().x;
}

float ScoreView::xOfEvent (size_t bar, int onset) const
{
    for (auto& s : bars[bar].slots)
        if (s.onset == onset)
            return s.x;
    return bars[bar].x0;
}

float ScoreView::playheadX() const
{
    const double t = app.engine->getPositionSeconds();
    for (size_t i = 0; i < notes.bars.size(); ++i)
        if (t >= notes.bars[i].start && t < notes.bars[i].end)
            return xAt (bars[i], (int) std::llround ((t - notes.bars[i].start) / (notes.bars[i].end - notes.bars[i].start) * bars[i].ticks));
    return -1.0f;
}

void ScoreView::followPlayhead()
{
    if (! app.engine->isPlaying())
        return;
    const float x = playheadX();
    if (x < 0.0f)
        return;
    const float visible = (float) getWidth() - headerWidth;
    if (x < (float) scrollX || x > (float) scrollX + visible - 40.0f)
    {
        scrollX = juce::jmax (0.0f, x - 40.0f);
        updateScrollBar();
    }
    repaint();
}

void ScoreView::mouseDown (const juce::MouseEvent& e)
{
    const float x = (float) e.x - headerWidth + (float) scrollX;
    for (size_t i = 0; i < bars.size(); ++i)
        if (x >= bars[i].x0 && x < bars[i].x1)
        {
            const auto& b = bars[i];
            int tick = 0;
            for (size_t k = 0; k + 1 < b.slots.size(); ++k)
                if (x >= b.slots[k].x - 4.0f)
                    tick = b.slots[k].onset;
            app.engine->setPosition (notes.bars[i].start + (notes.bars[i].end - notes.bars[i].start) * tick / b.ticks);
            repaint();
            return;
        }
}

void ScoreView::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    scrollX -= (double) (std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY) * 400.0;
    updateScrollBar();
    repaint();
}

// ---- drawing ------------------------------------------------------------------------------------------------------------------

void ScoreView::drawAccidental (juce::Graphics& g, int accidental, float cx, float y) const
{
    const float s = staffSpace();
    juce::Path p;
    auto sharp = [&] (float x)
    {
        p.addLineSegment ({ x - 0.35f * s, y - 1.5f * s, x - 0.35f * s, y + 1.6f * s }, 0.7f);
        p.addLineSegment ({ x + 0.35f * s, y - 1.6f * s, x + 0.35f * s, y + 1.5f * s }, 0.7f);
        p.addLineSegment ({ x - 0.8f * s, y - 0.2f * s, x + 0.8f * s, y - 0.7f * s }, 1.7f);
        p.addLineSegment ({ x - 0.8f * s, y + 0.8f * s, x + 0.8f * s, y + 0.3f * s }, 1.7f);
    };
    auto flat = [&] (float x)
    {
        p.addLineSegment ({ x - 0.5f * s, y - 2.2f * s, x - 0.5f * s, y + 0.6f * s }, 0.8f);
        juce::Path bowl;
        bowl.startNewSubPath (x - 0.5f * s, y + 0.6f * s);
        bowl.cubicTo (x + 0.9f * s, y - 0.1f * s, x + 1.0f * s, y - 0.9f * s, x - 0.5f * s, y - 0.9f * s);
        g.strokePath (bowl, juce::PathStrokeType (1.4f));
    };
    if (accidental == 9)
    {
        p.addLineSegment ({ cx - 0.45f * s, y - 1.7f * s, cx - 0.45f * s, y + 0.8f * s }, 0.8f);
        p.addLineSegment ({ cx + 0.45f * s, y - 0.8f * s, cx + 0.45f * s, y + 1.7f * s }, 0.8f);
        p.addLineSegment ({ cx - 0.45f * s, y - 0.3f * s, cx + 0.45f * s, y - 0.6f * s }, 1.6f);
        p.addLineSegment ({ cx - 0.45f * s, y + 0.5f * s, cx + 0.45f * s, y + 0.2f * s }, 1.6f);
    }
    else if (accidental > 0)
        for (int i = 0; i < accidental; ++i)
            sharp (cx - (float) i * 1.4f * s);
    else
        for (int i = 0; i < -accidental; ++i)
            flat (cx - (float) i * 1.1f * s);
    g.fillPath (p);
}

void ScoreView::drawStaves (juce::Graphics& g, float width) const
{
    const float s = staffSpace();
    g.setColour (ink.withAlpha (0.75f));
    for (int staff = 0; staff < 2; ++staff)
        for (int i = 0; i < 5; ++i)
        {
            const float y = std::round (staffBottom (staff) - (float) i * s) + 0.5f;
            g.drawLine (0.0f, y, width, y, 1.0f);
        }
}

void ScoreView::drawHeader (juce::Graphics& g) const
{
    const float s = staffSpace();
    g.setColour (bodyTop);   // the notes slide under the clefs
    g.fillRect (0.0f, 0.0f, headerWidth, (float) getHeight() - barHeight());
    drawStaves (g, headerWidth);
    g.setColour (ink);
    g.drawLine (1.0f, staffBottom (0) - 4.0f * s, 1.0f, staffBottom (1), 1.6f);   // the system line at the left
    juce::Path brace;
    brace.startNewSubPath (-0.2f, staffBottom (0) - 4.0f * s);
    brace.quadraticTo (-2.4f * s, (staffBottom (0) + staffBottom (1) - 4.0f * s) * 0.5f, -0.2f, staffBottom (1));
    g.strokePath (brace, juce::PathStrokeType (2.4f), juce::AffineTransform::translation (1.2f * s, 0.0f));

    // the clefs: the font's own glyphs, hung on the line they name
    juce::Font clef { juce::FontOptions (musicFace()) };
    clef.setHeight (7.2f * s);
    g.setFont (clef);
    g.drawText (juce::String::charToString ((juce::juce_wchar) 0x1D11E), juce::Rectangle<float> (1.6f * s, staffBottom (0) - 6.0f * s, 4.4f * s, 8.0f * s), juce::Justification::centred, false);
    clef.setHeight (5.2f * s);
    g.setFont (clef);
    g.drawText (juce::String::charToString ((juce::juce_wchar) 0x1D122), juce::Rectangle<float> (1.6f * s, staffBottom (1) - 4.0f * s, 4.4f * s, 5.0f * s), juce::Justification::centred, false);

    // the key signature
    static const int trebleSharps[7] { 38, 35, 39, 36, 33, 37, 34 };   // F C G D A E B on the treble staff
    static const int trebleFlats[7] { 34, 37, 33, 36, 32, 35, 31 };    // B E A D G C F
    const int n = std::abs (notes.fifths);
    float x = 6.4f * s;
    for (int i = 0; i < n; ++i)
    {
        const int step = notes.fifths > 0 ? trebleSharps[i] : trebleFlats[i];
        drawAccidental (g, notes.fifths > 0 ? 1 : -1, x + 0.8f * s, yOfStep (0, step));
        drawAccidental (g, notes.fifths > 0 ? 1 : -1, x + 0.8f * s, yOfStep (1, step - 14));
        x += 1.3f * s;
    }
    if (! notes.bars.empty())   // the first time signature
    {
        g.setColour (ink);
        juce::Font f { juce::FontOptions (font (1.0f, true).getTypefacePtr()) };
        f.setHeight (2.9f * s);
        g.setFont (f);
        const auto& b = notes.bars.front();
        for (int staff = 0; staff < 2; ++staff)
        {
            const float mid = staffBottom (staff) - 2.0f * s;
            const float cx = headerWidth - 2.0f * s;
            g.drawText (juce::String (b.num), juce::Rectangle<float> (cx - 1.6f * s, mid - 2.0f * s, 3.2f * s, 2.0f * s), juce::Justification::centred, false);
            g.drawText (juce::String (b.den), juce::Rectangle<float> (cx - 1.6f * s, mid, 3.2f * s, 2.0f * s), juce::Justification::centred, false);
        }
    }
}

void ScoreView::drawRest (juce::Graphics& g, const Event& e, float x, int staff) const
{
    const float s = staffSpace();
    const float mid = staffBottom (staff) - 2.0f * s;
    juce::Path p;
    if (e.type == 0)   // whole: hangs from the fourth line; half: sits on the middle line
        g.fillRect (x - 0.9f * s, mid - s, 1.8f * s, 0.5f * s);
    else if (e.type == 1)
        g.fillRect (x - 0.9f * s, mid - 0.5f * s, 1.8f * s, 0.5f * s);
    else if (e.type == 2)
    {
        p.startNewSubPath (x - 0.5f * s, mid - 1.7f * s);
        p.lineTo (x + 0.6f * s, mid - 0.5f * s);
        p.lineTo (x - 0.5f * s, mid + 0.5f * s);
        p.lineTo (x + 0.5f * s, mid + 1.6f * s);
        g.strokePath (p, juce::PathStrokeType (1.9f, juce::PathStrokeType::curved));
        g.fillEllipse (x - 0.9f * s, mid + 1.2f * s, 1.0f * s, 0.9f * s);
    }
    else
    {
        const int flags = e.type - 2;
        for (int i = 0; i < flags; ++i)
        {
            const float y = mid - 0.9f * s + (float) i * 1.2f * s;
            g.fillEllipse (x - 0.8f * s, y - 0.3f * s, 0.9f * s, 0.9f * s);
            g.drawLine (x - 0.1f * s, y + 0.1f * s, x + 0.9f * s - (float) i * 0.5f * s, y - 1.0f * s - (float) (flags - 1 - i) * 0.0f, 1.3f);
        }
        g.drawLine (x + 0.9f * s - (float) (flags - 1) * 0.5f * s, mid - 1.9f * s, x - 0.4f * s - (float) (flags - 1) * 0.5f * s, mid + 1.4f * s + (float) (flags - 1) * 1.2f * s, 1.4f);
    }
    for (int d = 0; d < e.dots; ++d)
        g.fillEllipse (x + 1.4f * s + (float) d * 0.8f * s, mid - 0.9f * s, 0.5f * s, 0.5f * s);
}

namespace
{
struct BeamGeometry
{
    bool up = true;
    std::vector<size_t> members;
    float x0 = 0.0f, y0 = 0.0f, x1 = 0.0f, y1 = 0.0f;   // the beam line at the first and the last stem
    float at (float x) const { return x1 == x0 ? y0 : y0 + (y1 - y0) * (x - x0) / (x1 - x0); }
};
}

void ScoreView::drawEvent (juce::Graphics& g, size_t barIndex, int staff, size_t index) const
{
    const float s = staffSpace(), hw = 0.65f * s;
    const auto& events = notes.bars[barIndex].staff[staff];
    const auto& e = events[index];
    const float cx = xOfEvent (barIndex, e.onset);
    if (e.rest)
    {
        drawRest (g, e, e.wholeBar ? (bars[barIndex].contentX + bars[barIndex].x1) * 0.5f : cx, staff);
        return;
    }
    // where the heads go, and the stem
    const int low = e.heads.front().step, high = e.heads.back().step;
    const float lowY = yOfStep (staff, low), highY = yOfStep (staff, high);
    auto beamOf = [&] (int id) -> BeamGeometry
    {
        BeamGeometry b;
        float sum = 0.0f;
        for (size_t i = 0; i < events.size(); ++i)
            if (events[i].beam == id)
            {
                b.members.push_back (i);
                sum += (float) (events[i].heads.front().step + events[i].heads.back().step) * 0.5f - (float) middleStep[staff];
            }
        b.up = sum < 0.0f;
        std::vector<float> xs, tips;
        for (auto i : b.members)
        {
            const auto& m = events[i];
            const float x = xOfEvent (barIndex, m.onset) + (b.up ? hw : -hw);
            xs.push_back (x);
            tips.push_back (b.up ? yOfStep (staff, m.heads.back().step) - 3.5f * s : yOfStep (staff, m.heads.front().step) + 3.5f * s);
        }
        b.x0 = xs.front();
        b.x1 = xs.back();
        const float slope = juce::jlimit (-1.0f * s, 1.0f * s, (events[b.members.back()].heads.size() > 0 ? tips.back() - tips.front() : 0.0f));
        b.y0 = tips.front();
        b.y1 = tips.front() + slope;
        float shift = 0.0f;
        for (size_t k = 0; k < xs.size(); ++k)
        {
            const float d = tips[k] - b.at (xs[k]);
            shift = b.up ? std::min (shift, d) : std::max (shift, d);
        }
        b.y0 += shift;
        b.y1 += shift;
        return b;
    };

    bool up;
    BeamGeometry beam;
    if (e.beam != 0)
    {
        beam = beamOf (e.beam);
        up = beam.up;
    }
    else
        up = (float) (low + high) * 0.5f < (float) middleStep[staff];

    // the heads; in a chord, neighbours a step apart go to the two sides of the stem
    std::vector<float> dx (e.heads.size(), 0.0f);
    if (up)
        for (size_t i = 1; i < e.heads.size(); ++i)
            dx[i] = (e.heads[i].step - e.heads[i - 1].step == 1 && dx[i - 1] == 0.0f) ? 2.0f * hw : 0.0f;
    else
        for (size_t i = e.heads.size() - 1; i-- > 0;)
            dx[i] = (e.heads[i + 1].step - e.heads[i].step == 1 && dx[i + 1] == 0.0f) ? -2.0f * hw : 0.0f;

    g.setColour (ink);
    for (size_t i = 0; i < e.heads.size(); ++i)
    {
        const auto& h = e.heads[i];
        const float y = yOfStep (staff, h.step), x = cx + dx[i];
        for (int step = bottomStep[staff] - 2; step >= h.step; step -= 2)   // ledger lines below
            g.drawLine (x - 1.5f * hw, yOfStep (staff, step), x + 1.5f * hw, yOfStep (staff, step), 1.0f);
        for (int step = bottomStep[staff] + 10; step <= h.step; step += 2)   // and above
            g.drawLine (x - 1.5f * hw, yOfStep (staff, step), x + 1.5f * hw, yOfStep (staff, step), 1.0f);
        juce::Path head;
        const float w = e.type == 0 ? 2.0f * hw * 1.18f : 2.0f * hw, hgt = 0.95f * s;
        head.addEllipse (-w * 0.5f, -hgt * 0.5f, w, hgt);
        if (e.type <= 1)
            head.addEllipse (-w * 0.32f, -hgt * 0.3f, w * 0.64f, hgt * 0.6f);
        head.setUsingNonZeroWinding (false);
        head.applyTransform (juce::AffineTransform::rotation (e.type == 0 ? 0.0f : -0.38f).translated (x, y));
        g.fillPath (head);
        if (h.accidental != 0)
            drawAccidental (g, h.accidental, cx - 1.7f * s, y);
        for (int d = 0; d < e.dots; ++d)
        {
            const bool onLine = (h.step - bottomStep[staff]) % 2 == 0;
            g.fillEllipse (x + 1.3f * s + (float) d * 0.7f * s, y - (onLine ? 0.5f * s : 0.0f) - 0.2f * s, 0.45f * s, 0.45f * s);
        }
    }
    if (e.type == 0)
        return;

    // the stem, the flags
    const float stemX = cx + (up ? hw : -hw);
    float from = up ? lowY : highY, tip;
    if (e.beam != 0)
        tip = beam.at (stemX);
    else
        tip = up ? highY - 3.5f * s : lowY + 3.5f * s;
    g.drawLine (stemX, from, stemX, tip, 1.1f);
    if (e.beam == 0 && e.type >= 3)
    {
        const int flags = e.type - 2;
        const float dir = up ? 1.0f : -1.0f;   // the flag hangs on the side of the heads
        for (int i = 0; i < flags; ++i)
        {
            const float y0 = tip + dir * (float) i * 1.15f * s;
            juce::Path flag;
            flag.startNewSubPath (stemX, y0);
            flag.cubicTo (stemX + 0.3f * s, y0 + dir * 1.0f * s, stemX + 1.7f * s, y0 + dir * 1.5f * s, stemX + 1.2f * s, y0 + dir * 3.1f * s);
            g.strokePath (flag, juce::PathStrokeType (1.5f));
        }
    }
}

void ScoreView::drawBeams (juce::Graphics& g, size_t barIndex, int staff) const
{
    const float s = staffSpace(), hw = 0.65f * s;
    const auto& events = notes.bars[barIndex].staff[staff];
    g.setColour (ink);
    std::set<int> done;
    for (auto& first : events)
    {
        if (first.beam == 0 || ! done.insert (first.beam).second)
            continue;
        std::vector<size_t> idx;
        float sum = 0.0f;
        for (size_t i = 0; i < events.size(); ++i)
            if (events[i].beam == first.beam)
            {
                idx.push_back (i);
                sum += (float) (events[i].heads.front().step + events[i].heads.back().step) * 0.5f - (float) middleStep[staff];
            }
        const bool up = sum < 0.0f;
        std::vector<float> xs, tips;
        for (auto i : idx)
        {
            const auto& m = events[i];
            xs.push_back (xOfEvent (barIndex, m.onset) + (up ? hw : -hw));
            tips.push_back (up ? yOfStep (staff, m.heads.back().step) - 3.5f * s : yOfStep (staff, m.heads.front().step) + 3.5f * s);
        }
        BeamGeometry b;
        b.up = up;
        b.x0 = xs.front();
        b.x1 = xs.back();
        b.y0 = tips.front();
        b.y1 = tips.front() + juce::jlimit (-1.0f * s, 1.0f * s, tips.back() - tips.front());
        float shift = 0.0f;
        for (size_t k = 0; k < xs.size(); ++k)
        {
            const float d = tips[k] - b.at (xs[k]);
            shift = up ? std::min (shift, d) : std::max (shift, d);
        }
        b.y0 += shift;
        b.y1 += shift;

        const float thick = 0.55f * s, gap = 0.85f * s * (up ? 1.0f : -1.0f);
        auto bar = [&] (float xa, float xb, int level)
        {
            const float ya = b.at (xa) + gap * (float) level, yb = b.at (xb) + gap * (float) level;
            juce::Path p;
            p.addQuadrilateral (xa, ya, xb, yb, xb, yb + (up ? thick : -thick), xa, ya + (up ? thick : -thick));
            g.fillPath (p);
        };
        bar (b.x0, b.x1, 0);
        for (size_t k = 0; k < idx.size(); ++k)
        {
            const bool me = events[idx[k]].type >= 4;
            if (! me)
                continue;
            const bool nextSame = k + 1 < idx.size() && events[idx[k + 1]].type >= 4;
            const bool prevSame = k > 0 && events[idx[k - 1]].type >= 4;
            if (nextSame)
                bar (xs[k], xs[k + 1], 1);
            else if (! prevSame)
                bar (k + 1 < idx.size() ? xs[k] : xs[k] - 1.4f * s, k + 1 < idx.size() ? xs[k] + 1.4f * s : xs[k], 1);
            if (events[idx[k]].type < 5)
                continue;   // the third beam: thirty-seconds
            const bool nextFine = k + 1 < idx.size() && events[idx[k + 1]].type >= 5;
            const bool prevFine = k > 0 && events[idx[k - 1]].type >= 5;
            if (nextFine)
                bar (xs[k], xs[k + 1], 2);
            else if (! prevFine)
                bar (k + 1 < idx.size() ? xs[k] : xs[k] - 1.4f * s, k + 1 < idx.size() ? xs[k] + 1.4f * s : xs[k], 2);
        }
    }

    // triplets: the figure on the side of the stems, over the whole group
    std::map<int, std::vector<size_t>> triplets;
    for (size_t i = 0; i < events.size(); ++i)
        if (events[i].tuplet != 0 && ! events[i].rest)
            triplets[events[i].tuplet].push_back (i);
    for (auto& [id, idx] : triplets)   // NOLINT
    {
        float sum = 0.0f, extreme = 0.0f, x0 = 1.0e9f, x1 = -1.0e9f;
        bool any = false;
        for (auto i : idx)
            sum += (float) (events[i].heads.front().step + events[i].heads.back().step) * 0.5f - (float) middleStep[staff];
        const bool up = sum < 0.0f;
        for (auto i : idx)
        {
            const float x = xOfEvent (barIndex, events[i].onset);
            x0 = std::min (x0, x);
            x1 = std::max (x1, x);
            const float y = up ? yOfStep (staff, events[i].heads.back().step) - 3.5f * s : yOfStep (staff, events[i].heads.front().step) + 3.5f * s;
            extreme = ! any ? y : (up ? std::min (extreme, y) : std::max (extreme, y));
            any = true;
        }
        juce::Font f { juce::FontOptions (font (1.0f, true).getTypefacePtr()) };
        f.setHeight (1.7f * s);
        f.setItalic (true);
        g.setFont (f);
        g.drawText ("3", juce::Rectangle<float> ((x0 + x1) * 0.5f - s, extreme + (up ? -1.9f * s : 0.2f * s), 2.0f * s, 1.7f * s), juce::Justification::centred, false);
    }
}

void ScoreView::drawTies (juce::Graphics& g, int staff) const
{
    const float s = staffSpace(), hw = 0.65f * s;
    g.setColour (ink);
    struct Ref { size_t bar; size_t index; };
    std::vector<Ref> flat;
    for (size_t b = 0; b < notes.bars.size(); ++b)
        for (size_t i = 0; i < notes.bars[b].staff[staff].size(); ++i)
            flat.push_back ({ b, i });
    for (size_t k = 0; k + 1 < flat.size(); ++k)
    {
        const auto& e = notes.bars[flat[k].bar].staff[staff][flat[k].index];
        const auto& n = notes.bars[flat[k + 1].bar].staff[staff][flat[k + 1].index];
        if (e.rest || n.rest)
            continue;
        if (printing && (flat[k + 1].bar < printFirst || flat[k].bar >= printEnd))
            continue;
        const bool up = (float) (e.heads.front().step + e.heads.back().step) * 0.5f < (float) middleStep[staff];
        for (auto& h : e.heads)
        {
            if (! h.tie)
                continue;
            float x0 = xOfEvent (flat[k].bar, e.onset) + hw * 0.7f, x1 = xOfEvent (flat[k + 1].bar, n.onset) - hw * 0.7f;
            if (printing)   // a tie over the end of a line goes to the end of it, and goes on at the start of the next
            {
                x0 = flat[k].bar < printFirst ? bars[printFirst].x0 + 0.5f * s : x0;
                x1 = flat[k + 1].bar >= printEnd ? bars[printEnd - 1].x1 - 0.5f * s : x1;
            }
            const float y = yOfStep (staff, h.step) + (up ? 0.55f : -0.55f) * s, depth = (up ? 1.0f : -1.0f) * 0.9f * s;
            juce::Path p;
            p.startNewSubPath (x0, y);
            p.quadraticTo ((x0 + x1) * 0.5f, y + depth * 1.6f, x1, y);
            p.quadraticTo ((x0 + x1) * 0.5f, y + depth * 1.1f, x0, y);
            g.fillPath (p);
        }
    }
}

void ScoreView::drawBar (juce::Graphics& g, size_t i) const
{
    const float s = staffSpace();
    const auto& b = bars[i];
    const auto& bar = notes.bars[i];
    g.setColour (ink);
    g.drawLine (b.x1, staffBottom (0) - 4.0f * s, b.x1, staffBottom (1), 1.0f);
    g.setColour (inkDim);
    juce::Font f { juce::FontOptions (font (1.0f).getTypefacePtr()) };
    f.setHeight (1.5f * s);
    g.setFont (f);
    g.drawText (juce::String (bar.number), juce::Rectangle<float> (b.x0 + 0.3f * s, staffBottom (0) - 4.0f * s - 3.2f * s, 4.0f * s, 1.6f * s), juce::Justification::centredLeft, false);
    if (bar.showSignature && i > 0)
    {
        g.setColour (ink);
        juce::Font t { juce::FontOptions (font (1.0f, true).getTypefacePtr()) };
        t.setHeight (2.9f * s);
        g.setFont (t);
        for (int staff = 0; staff < 2; ++staff)
        {
            const float mid = staffBottom (staff) - 2.0f * s, cx = b.x0 + 1.8f * s;
            g.drawText (juce::String (bar.num), juce::Rectangle<float> (cx - 1.6f * s, mid - 2.0f * s, 3.2f * s, 2.0f * s), juce::Justification::centred, false);
            g.drawText (juce::String (bar.den), juce::Rectangle<float> (cx - 1.6f * s, mid, 3.2f * s, 2.0f * s), juce::Justification::centred, false);
        }
    }
    for (int staff = 0; staff < 2; ++staff)
    {
        g.setColour (ink);
        for (size_t k = 0; k < bar.staff[staff].size(); ++k)
            drawEvent (g, i, staff, k);
        drawBeams (g, i, staff);
    }
}

void ScoreView::paint (juce::Graphics& g)
{
    if (printing)
        g.fillAll (juce::Colours::white);
    else
        body (g, getLocalBounds());
    if (notes.bars.empty())
    {
        g.setColour (inkDim);
        g.setFont (font (14.0f));
        g.drawText (TRANS ("No notes to show"), getLocalBounds(), juce::Justification::centred, false);
        return;
    }
    if (tab)
    {
        paintTab (g);
        return;
    }
    drawStaves (g, printing && printEnd == bars.size() && printEnd > printFirst ? headerWidth + bars[printEnd - 1].x1 - bars[printFirst].x0 : (float) getWidth());
    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (juce::Rectangle<int> ((int) headerWidth, 0, getWidth() - (int) headerWidth, getHeight() - (int) barHeight()));
        g.addTransform (juce::AffineTransform::translation (headerWidth - (float) scrollX, 0.0f));
        for (size_t i = 0; i < bars.size(); ++i)
            if (bars[i].x1 >= (float) scrollX - 20.0f && bars[i].x0 <= (float) scrollX + (float) getWidth() && (! printing || (i >= printFirst && i < printEnd)))
                drawBar (g, i);
        for (int staff = 0; staff < 2; ++staff)
            drawTies (g, staff);
        if (const float x = playheadX(); x >= 0.0f && ! printing)
        {
            g.setColour (orange);
            g.drawLine (x, staffBottom (0) - 6.0f * staffSpace(), x, staffBottom (1) + 2.5f * staffSpace(), 1.6f);
        }
    }
    drawHeader (g);
}

// ---- the tab ------------------------------------------------------------------------------------------------------------------------

float ScoreView::tabLineY (int string) const
{
    return top + ((float) tuning.size() - 1.0f - (float) string) * tabSpace();
}

void ScoreView::paintTab (juce::Graphics& g)
{
    const float s = staffSpace();
    const float lineEnd = printing && printEnd == bars.size() && printEnd > printFirst ? headerWidth + bars[printEnd - 1].x1 - bars[printFirst].x0 : (float) getWidth();
    g.setColour (ink.withAlpha (0.75f));
    for (size_t i = 0; i < tuning.size(); ++i)
    {
        const float y = std::round (tabLineY ((int) i)) + 0.5f;
        g.drawLine (0.0f, y, lineEnd, y, 1.0f);
    }
    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (juce::Rectangle<int> ((int) headerWidth, 0, getWidth() - (int) headerWidth, getHeight() - (int) barHeight()));
        g.addTransform (juce::AffineTransform::translation (headerWidth - (float) scrollX, 0.0f));
        for (size_t i = 0; i < bars.size(); ++i)
            if (bars[i].x1 >= (float) scrollX - 20.0f && bars[i].x0 <= (float) scrollX + (float) getWidth() && (! printing || (i >= printFirst && i < printEnd)))
                drawTabBar (g, i);
        drawTabTies (g);
        if (const float x = playheadX(); x >= 0.0f && ! printing)
        {
            g.setColour (orange);
            g.drawLine (x, tabLineY ((int) tuning.size() - 1) - 1.5f * s, x, tabBottom() + 4.8f * s, 1.6f);
        }
    }
    drawTabHeader (g);
}

void ScoreView::drawTabHeader (juce::Graphics& g) const
{
    const float s = staffSpace();
    const float topY = tabLineY ((int) tuning.size() - 1), bottomY = tabBottom(), mid = (topY + bottomY) * 0.5f;
    g.setColour (bodyTop);   // the notes slide under the letters
    g.fillRect (0.0f, 0.0f, headerWidth, (float) getHeight() - barHeight());
    g.setColour (ink.withAlpha (0.75f));
    for (size_t i = 0; i < tuning.size(); ++i)
    {
        const float y = std::round (tabLineY ((int) i)) + 0.5f;
        g.drawLine (0.0f, y, headerWidth, y, 1.0f);
    }
    g.setColour (ink);
    g.drawLine (1.0f, topY, 1.0f, bottomY, 1.6f);

    juce::Font f { juce::FontOptions (font (1.0f, true).getTypefacePtr()) };
    const float letterH = juce::jmin (2.4f * s, (bottomY - topY) / 3.0f * 1.05f);
    f.setHeight (letterH);
    g.setFont (f);
    const char* letters[3] { "T", "A", "B" };
    for (int i = 0; i < 3; ++i)
    {
        const float y = mid + ((float) i - 1.0f) * (bottomY - topY) / 3.0f;
        g.drawText (letters[i], juce::Rectangle<float> (1.4f * s, y - letterH * 0.5f, 2.6f * s, letterH), juce::Justification::centred, false);
    }
    if (! notes.bars.empty())
    {
        f.setHeight (2.9f * s);
        g.setFont (f);
        const auto& b = notes.bars.front();
        const float cx = headerWidth - 2.0f * s;
        g.drawText (juce::String (b.num), juce::Rectangle<float> (cx - 1.6f * s, mid - 2.0f * s, 3.2f * s, 2.0f * s), juce::Justification::centred, false);
        g.drawText (juce::String (b.den), juce::Rectangle<float> (cx - 1.6f * s, mid, 3.2f * s, 2.0f * s), juce::Justification::centred, false);
    }
}

// The signs of how a note is played: a bend's arrow, a slide's slash, a slur for a hammer-on and a pull-off, the words above the staff
void ScoreView::drawTabEffects (juce::Graphics& g, size_t barIndex, size_t k, const notation::Head& h, float cx, float y, float w, float topY, float bottomY, const notation::Event* before) const
{
    const float s = staffSpace();
    const auto& events = notes.bars[barIndex].staff[0];
    const auto& fx = h.fx;
    juce::Font small { juce::FontOptions (font (1.0f, true).getTypefacePtr()) };
    small.setHeight (1.3f * s);
    g.setFont (small);
    g.setColour (ink);
    auto word = [&] (const juce::String& t, float x, float width)
    {
        g.drawText (t, juce::Rectangle<float> (x, topY - 2.9f * s, width, 1.4f * s), juce::Justification::centredLeft, false);
    };
    auto runStarts = [&] (uint32_t flag)   // the word is written where a run of notes with the sign begins
    {
        if (before == nullptr || before->rest)
            return true;
        for (auto& p : before->heads)
            if (p.fx.has (flag))
                return false;
        return true;
    };
    // the next note on the same string, if it is in this bar
    const notation::Head* next = nullptr;
    float nextX = cx + 3.0f * s;
    for (size_t j = k + 1; j < events.size() && next == nullptr; ++j)
        if (! events[j].rest)
            for (auto& p : events[j].heads)
                if (p.string == h.string)
                {
                    next = &p;
                    nextX = xOfEvent (barIndex, events[j].onset);
                    break;
                }
    if (fx.has (NoteFx::palmMute) && runStarts (NoteFx::palmMute))
        word ("P.M.", cx - 0.8f * s, 3.5f * s);
    if (fx.has (NoteFx::letRing) && runStarts (NoteFx::letRing))
        word ("let ring", cx - 0.8f * s, 5.0f * s);
    if (fx.has (NoteFx::trill))
        word ("tr", cx - 0.5f * s, 2.0f * s);
    if (fx.has (NoteFx::tapped))
        word ("T", cx - 0.5f * s, 1.5f * s);
    if (fx.has (NoteFx::slap))
        word ("S", cx - 0.5f * s, 1.5f * s);
    if (fx.has (NoteFx::pop))
        word ("P", cx - 0.5f * s, 1.5f * s);
    if (fx.has (NoteFx::accent))
        word (">", cx - 0.4f * s, 1.5f * s);
    if (fx.has (NoteFx::heavyAccent))
        word ("^", cx - 0.4f * s, 1.5f * s);
    if (fx.has (NoteFx::staccato))
        g.fillEllipse (cx - 0.25f * s, topY - 1.5f * s, 0.5f * s, 0.5f * s);
    if (fx.has (NoteFx::vibrato | NoteFx::wideVibrato))
    {
        juce::Path wave;
        const float amp = fx.has (NoteFx::wideVibrato) ? 0.55f * s : 0.35f * s, len = 3.2f * s;
        wave.startNewSubPath (cx - 0.4f * s, y - 1.0f * s);
        for (float x = 0.0f; x < len; x += 0.25f * s)
            wave.lineTo (cx - 0.4f * s + x, y - 1.0f * s - amp * std::sin (x / s * 4.0f));
        g.strokePath (wave, juce::PathStrokeType (1.0f));
    }
    if (fx.has (NoteFx::tremoloPicking))
        for (int d = 0; d < (fx.speed >= 32 ? 3 : fx.speed >= 16 ? 2 : 1); ++d)
        {
            const float ty = bottomY + 1.2f * s + (float) d * 0.5f * s;
            g.drawLine (cx - 0.7f * s, ty + 0.4f * s, cx + 0.7f * s, ty - 0.4f * s, 1.3f);
        }
    if (fx.has (NoteFx::hopo) && next != nullptr)   // a slur to the next note: H when it goes up, P when down
    {
        juce::Path arc;
        const float x0 = cx + 0.2f * s, x1 = nextX - 0.2f * s, top = y - 1.3f * s;
        arc.startNewSubPath (x0, y - 0.9f * s);
        arc.quadraticTo ((x0 + x1) * 0.5f, top - 0.9f * s, x1, y - 0.9f * s);
        g.strokePath (arc, juce::PathStrokeType (1.0f));
        g.drawText (next->fret >= h.fret ? "H" : "P", juce::Rectangle<float> ((x0 + x1) * 0.5f - s, top - 2.0f * s, 2.0f * s, 1.3f * s), juce::Justification::centred, false);
    }
    // slides: a slash from this note towards the next (or just a short one)
    auto slash = [&] (float x0, float y0, float x1, float y1) { g.drawLine (x0, y0, x1, y1, 1.2f); };
    if (fx.has (NoteFx::slideShift | NoteFx::slideLegato))
    {
        const float rise = (next == nullptr || next->fret >= h.fret) ? 0.8f * s : -0.8f * s;   // up to a higher fret
        slash (cx + w * 0.5f + 0.1f * s, y + rise, std::max (cx + w * 0.5f + 1.2f * s, nextX - w * 0.5f - 0.1f * s), y - rise);
        if (fx.has (NoteFx::slideLegato) && next != nullptr)
        {
            juce::Path arc;
            arc.startNewSubPath (cx + 0.2f * s, y + 1.0f * s);
            arc.quadraticTo ((cx + nextX) * 0.5f, y + 2.2f * s, nextX - 0.2f * s, y + 1.0f * s);
            g.strokePath (arc, juce::PathStrokeType (1.0f));
        }
    }
    if (fx.has (NoteFx::slideOutDown))
        slash (cx + w * 0.5f, y - 0.7f * s, cx + w * 0.5f + 1.6f * s, y + 0.7f * s);
    if (fx.has (NoteFx::slideOutUp))
        slash (cx + w * 0.5f, y + 0.7f * s, cx + w * 0.5f + 1.6f * s, y - 0.7f * s);
    if (fx.has (NoteFx::slideInBelow))
        slash (cx - w * 0.5f - 1.6f * s, y + 0.7f * s, cx - w * 0.5f, y - 0.7f * s);
    if (fx.has (NoteFx::slideInAbove))
        slash (cx - w * 0.5f - 1.6f * s, y - 0.7f * s, cx - w * 0.5f, y + 0.7f * s);
    // a bend: an arrow that goes up to the highest point, with how far
    if (fx.bendCount > 0)
    {
        int peak = 0, last = 0;
        for (int p = 0; p < fx.bendCount; ++p)
            peak = std::max (peak, (int) fx.bendVal[p]);
        last = fx.bendVal[fx.bendCount - 1];
        const float x0 = cx + w * 0.5f + 0.2f * s, x1 = x0 + 2.6f * s;
        const float rise = std::min (4.0f, 1.0f + (float) peak * 0.6f) * 0.7f * s;
        if (peak > 0)
        {
            juce::Path p;
            p.startNewSubPath (x0, y);
            p.quadraticTo (x1 - 0.8f * s, y, x1, y - rise);
            g.strokePath (p, juce::PathStrokeType (1.1f));
            juce::Path head;
            head.addTriangle (x1, y - rise - 0.5f * s, x1 - 0.35f * s, y - rise + 0.3f * s, x1 + 0.35f * s, y - rise + 0.3f * s);
            g.fillPath (head);
            const juce::String label = peak == 4 ? "full" : peak == 2 ? "1/2" : peak == 1 ? "1/4" : peak == 3 ? "3/4" : peak == 6 ? "1 1/2" : peak == 8 ? "2" : juce::String (peak / 4.0f, 2);
            g.drawText (label, juce::Rectangle<float> (x1 - 1.6f * s, y - rise - 2.0f * s, 3.2f * s, 1.4f * s), juce::Justification::centred, false);
        }
        else
        {
            g.drawText ("dive", juce::Rectangle<float> (x0, y - 2.0f * s, 3.0f * s, 1.4f * s), juce::Justification::centredLeft, false);
        }
        juce::ignoreUnused (last);
    }
    // a stroke: an arrow beside the chord
    if (fx.has (NoteFx::strokeUp | NoteFx::strokeDown))
    {
        const auto& heads = events[k].heads;
        if (heads.size() >= 2 && &h == &heads.front())
        {
            float lo = 1.0e9f, hi = -1.0e9f;
            for (auto& p : heads)
                if (p.string > 0)
                {
                    lo = std::min (lo, tabLineY (p.string - 1));
                    hi = std::max (hi, tabLineY (p.string - 1));
                }
            const float x = cx - w * 0.5f - 0.9f * s;
            g.drawLine (x, lo, x, hi, 1.0f);
            const bool up = fx.has (NoteFx::strokeUp);
            const float tipY = up ? lo : hi, dy = up ? 0.8f * s : -0.8f * s;
            g.drawLine (x, tipY, x - 0.4f * s, tipY + dy, 1.0f);
            g.drawLine (x, tipY, x + 0.4f * s, tipY + dy, 1.0f);
        }
    }
}

void ScoreView::drawTabBar (juce::Graphics& g, size_t i) const
{
    const float s = staffSpace();
    const auto& b = bars[i];
    const auto& bar = notes.bars[i];
    const float topY = tabLineY ((int) tuning.size() - 1), bottomY = tabBottom(), mid = (topY + bottomY) * 0.5f;
    g.setColour (ink);
    g.drawLine (b.x1, topY, b.x1, bottomY, 1.0f);
    g.setColour (inkDim);
    juce::Font nf { juce::FontOptions (font (1.0f).getTypefacePtr()) };
    nf.setHeight (1.5f * s);
    g.setFont (nf);
    g.drawText (juce::String (bar.number), juce::Rectangle<float> (b.x0 + 0.3f * s, topY - 3.2f * s, 4.0f * s, 1.6f * s), juce::Justification::centredLeft, false);
    if (bar.showSignature && i > 0)
    {
        g.setColour (ink);
        juce::Font t { juce::FontOptions (font (1.0f, true).getTypefacePtr()) };
        t.setHeight (2.9f * s);
        g.setFont (t);
        const float cx = b.x0 + 1.8f * s;
        g.drawText (juce::String (bar.num), juce::Rectangle<float> (cx - 1.6f * s, mid - 2.0f * s, 3.2f * s, 2.0f * s), juce::Justification::centred, false);
        g.drawText (juce::String (bar.den), juce::Rectangle<float> (cx - 1.6f * s, mid, 3.2f * s, 2.0f * s), juce::Justification::centred, false);
    }

    const auto& events = bar.staff[0];
    const float stemFrom = bottomY + 0.9f * s, tip = bottomY + 3.6f * s;
    juce::Font numbers { juce::FontOptions (font (1.0f, true).getTypefacePtr()) };
    numbers.setHeight (1.55f * s);
    juce::Font glyphs { juce::FontOptions (musicFace()) };
    glyphs.setHeight (3.4f * s);
    auto dots = [&] (float x, float y, int count)
    {
        for (int d = 0; d < count; ++d)
            g.fillEllipse (x + (float) d * 0.7f * s, y, 0.45f * s, 0.45f * s);
    };
    for (size_t k = 0; k < events.size(); ++k)
    {
        const auto& e = events[k];
        const float cx = e.wholeBar ? (b.contentX + b.x1) * 0.5f : xOfEvent (i, e.onset);
        g.setColour (ink);
        if (e.rest)
        {
            g.setFont (glyphs);
            g.drawText (juce::String::charToString ((juce::juce_wchar) (0x1D13B + juce::jlimit (0, 5, e.type))), juce::Rectangle<float> (cx - 1.5f * s, bottomY + 0.3f * s, 3.0f * s, 3.4f * s), juce::Justification::centred, false);
            dots (cx + 1.2f * s, bottomY + 1.9f * s, e.dots);
            continue;
        }
        // is this event tied on from the one before? Then the arc says it, and no number
        const notation::Event* before = nullptr;
        if (k > 0)
            before = &events[k - 1];
        else if (i > 0 && ! notes.bars[i - 1].staff[0].empty())
            before = &notes.bars[i - 1].staff[0].back();
        g.setFont (numbers);
        for (auto& h : e.heads)
        {
            bool tiedIn = false;
            if (before != nullptr && ! before->rest)
                for (auto& p : before->heads)
                    tiedIn = tiedIn || (p.tie && p.midi == h.midi);
            if (tiedIn)
                continue;
            juce::String text = h.string > 0 ? juce::String (h.fret) : juce::String ("?");
            if (h.fx.has (NoteFx::dead))
                text = "x";
            if (h.fx.has (NoteFx::ghost))
                text = "(" + text + ")";
            if (h.fx.has (NoteFx::harmonic))
                text = "<" + text + ">";
            const float y = h.string > 0 ? tabLineY (h.string - 1) : topY;
            const float w = 0.9f * s * (float) text.length() + 0.6f * s;
            g.setColour (printing ? juce::Colours::white : bodyTop);   // breaks the line behind the number
            g.fillRect (cx - w * 0.5f, y - 0.8f * s, w, 1.6f * s);
            g.setColour (h.string > 0 ? ink : inkDim);
            g.drawText (text, juce::Rectangle<float> (cx - w * 0.5f, y - 0.8f * s, w, 1.6f * s), juce::Justification::centred, false);
            if (h.fx.any() || h.fx.has (NoteFx::grace))
                drawTabEffects (g, i, k, h, cx, y, w, topY, bottomY, before);
        }
        g.setColour (ink);
        if (e.type >= 1)
        {
            g.drawLine (cx, stemFrom, cx, tip, 1.1f);
            if (e.beam == 0 && e.type >= 3)
                for (int fl = 0; fl < e.type - 2; ++fl)
                {
                    const float y0 = tip - (float) fl * 0.95f * s;
                    g.drawLine (cx, y0, cx + 1.1f * s, y0 - 1.1f * s, 1.5f);
                }
        }
        dots (cx + 0.7f * s, tip - 1.0f * s, e.dots);
    }
    // the beams
    std::set<int> done;
    for (auto& first : events)
    {
        if (first.beam == 0 || ! done.insert (first.beam).second)
            continue;
        std::vector<size_t> idx;
        for (size_t k = 0; k < events.size(); ++k)
            if (events[k].beam == first.beam)
                idx.push_back (k);
        std::vector<float> xs;
        for (auto k : idx)
            xs.push_back (xOfEvent (i, events[k].onset));
        const float thick = 0.5f * s, gap = 0.85f * s;
        auto beam = [&] (float xa, float xb, int level) { g.fillRect (xa, tip - thick - (float) level * gap, xb - xa, thick); };
        g.setColour (ink);
        beam (xs.front(), xs.back() + 0.55f, 0);
        for (int level = 1; level <= 2; ++level)
            for (size_t k = 0; k < idx.size(); ++k)
            {
                if (events[idx[k]].type < level + 3)
                    continue;
                const bool next = k + 1 < idx.size() && events[idx[k + 1]].type >= level + 3;
                const bool prev = k > 0 && events[idx[k - 1]].type >= level + 3;
                if (next)
                    beam (xs[k], xs[k + 1] + 0.55f, level);
                else if (! prev)
                    beam (k + 1 < idx.size() ? xs[k] : xs[k] - 1.4f * s, k + 1 < idx.size() ? xs[k] + 1.4f * s : xs[k] + 0.55f, level);
            }
    }
    // triplets
    std::map<int, std::vector<size_t>> triplets;
    for (size_t k = 0; k < events.size(); ++k)
        if (events[k].tuplet != 0 && ! events[k].rest)
            triplets[events[k].tuplet].push_back (k);
    for (auto& [id, idx] : triplets)   // NOLINT
    {
        const float x0 = xOfEvent (i, events[idx.front()].onset), x1 = xOfEvent (i, events[idx.back()].onset);
        juce::Font f { juce::FontOptions (font (1.0f, true).getTypefacePtr()) };
        f.setHeight (1.6f * s);
        f.setItalic (true);
        g.setFont (f);
        g.drawText ("3", juce::Rectangle<float> ((x0 + x1) * 0.5f - s, tip + 0.3f * s, 2.0f * s, 1.7f * s), juce::Justification::centred, false);
    }
}

void ScoreView::drawTabTies (juce::Graphics& g) const
{
    const float s = staffSpace();
    g.setColour (ink);
    struct Ref { size_t bar, index; };
    std::vector<Ref> flat;
    for (size_t b = 0; b < notes.bars.size(); ++b)
        for (size_t i = 0; i < notes.bars[b].staff[0].size(); ++i)
            flat.push_back ({ b, i });
    for (size_t k = 0; k + 1 < flat.size(); ++k)
    {
        const auto& e = notes.bars[flat[k].bar].staff[0][flat[k].index];
        const auto& n = notes.bars[flat[k + 1].bar].staff[0][flat[k + 1].index];
        if (e.rest || n.rest)
            continue;
        if (printing && (flat[k + 1].bar < printFirst || flat[k].bar >= printEnd))
            continue;
        for (auto& h : e.heads)
        {
            if (! h.tie || h.string <= 0)
                continue;
            bool continues = false;
            for (auto& t : n.heads)
                continues = continues || t.midi == h.midi;
            if (! continues)
                continue;
            float x0 = xOfEvent (flat[k].bar, e.onset) + 0.6f * s, x1 = xOfEvent (flat[k + 1].bar, n.onset) - 0.2f * s;
            if (printing)
            {
                x0 = flat[k].bar < printFirst ? bars[printFirst].x0 + 0.5f * s : x0;
                x1 = flat[k + 1].bar >= printEnd ? bars[printEnd - 1].x1 - 0.5f * s : x1;
            }
            const float y = tabLineY (h.string - 1) - 0.8f * s;
            juce::Path p;
            p.startNewSubPath (x0, y);
            p.quadraticTo ((x0 + x1) * 0.5f, y - 1.5f * s, x1, y);
            g.strokePath (p, juce::PathStrokeType (1.2f));
        }
    }
}
}
