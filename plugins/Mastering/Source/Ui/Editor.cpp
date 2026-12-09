#include "Editor.h"
#include "Look.h"
#include "../Dsp/Assistant.h"
#include "../Dsp/Eq.h"
#include "../Dsp/Saturator.h"

using namespace mst::ui;
using APVTS = juce::AudioProcessorValueTreeState;

namespace
{
// what the timer reads from the audio side once, so every component shows the same numbers
struct UiState
{
    float gr[mst::numBands] {};
    float limGr = 0.f;
    float corr = 1.f;
    float tp[2] { -100.f, -100.f }, tpHold[2] { -100.f, -100.f };
};

juce::String lufsText(float v) { return v <= -150.f ? juce::String("-inf") : juce::String(v, 1); }
juce::String dbText(float lin) { return lin <= 1e-5f ? juce::String("-inf") : juce::String(juce::Decibels::gainToDecibels(lin), 1); }

// the slider's text box takes its colours when it is made, before the slider has a parent with our look, so set them here
void quietTextBox(juce::Slider& s)
{
    s.setColour(juce::Slider::textBoxTextColourId, text);
    s.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    s.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
}

// a rotary knob with its name above and its value below
struct Knob : juce::Component
{
    Knob(APVTS& apvts, const juce::String& paramId, const juce::String& name, juce::Colour colour,
         std::function<juce::String(double)> fmt)
    {
        label.setText(name, juce::dontSendNotification);
        label.setJustificationType(juce::Justification::centred);
        label.setFont(font(11.5f));
        label.setColour(juce::Label::textColourId, dim);
        addAndMakeVisible(label);

        slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 66, 16);
        slider.setColour(juce::Slider::rotarySliderFillColourId, colour);
        quietTextBox(slider);
        addAndMakeVisible(slider);
        attach = std::make_unique<APVTS::SliderAttachment>(apvts, paramId, slider);
        slider.textFromValueFunction = std::move(fmt);
        slider.updateText();
    }

    void resized() override
    {
        auto r = getLocalBounds();
        label.setBounds(r.removeFromTop(14));
        slider.setBounds(r);
    }

    juce::Label label;
    juce::Slider slider;
    std::unique_ptr<APVTS::SliderAttachment> attach;
};

auto fmtDb = [](double v) { return (v > 0 ? "+" : "") + juce::String(v, 1) + " dB"; };
auto fmtThr = [](double v) { return juce::String(v, 1) + " dB"; };
auto fmtRatio = [](double v) { return juce::String(v, 1) + " : 1"; };
auto fmtHz = [](double v) { return v >= 1000 ? juce::String(v / 1000.0, 2) + " kHz" : juce::String(juce::roundToInt(v)) + " Hz"; };
auto fmtPct = [](double v) { return juce::String(juce::roundToInt(v)) + " %"; };
auto fmtDb0 = [](double v) { return juce::String(v, 1) + " dB"; };
auto fmtQ = [](double v) { return "Q " + juce::String(v, 2); };
auto fmtMs = [](double v) { return (v < 10 ? juce::String(v, 1) : juce::String(juce::roundToInt(v))) + " ms"; };

struct Toggle : juce::TextButton
{
    Toggle(APVTS& apvts, const juce::String& paramId, const juce::String& name, juce::Colour on)
    {
        setButtonText(name);
        setClickingTogglesState(true);
        setColour(juce::TextButton::buttonOnColourId, on);
        attach = std::make_unique<APVTS::ButtonAttachment>(apvts, paramId, *this);
    }
    std::unique_ptr<APVTS::ButtonAttachment> attach;
};

void drawBar(juce::Graphics& g, juce::Rectangle<float> r, float fraction, juce::Colour c, bool vertical)
{
    g.setColour(edge);
    g.fillRoundedRectangle(r, 2.f);
    fraction = juce::jlimit(0.f, 1.f, fraction);
    g.setColour(c);
    if (vertical)
        g.fillRoundedRectangle(r.withTrimmedBottom(r.getHeight() * (1.f - fraction)), 2.f);
    else
        g.fillRoundedRectangle(r.withWidth(r.getWidth() * fraction), 2.f);
}

// ---------------------------------------------------------------------------------------------------------------
struct BandStrip : juce::Component
{
    BandStrip(MasteringProcessor& p, int band, const UiState& s)
        : ui(s), index(band), colour(bandColour[band]),
          solo(p.apvts, mst::bandId(band, "Solo"), "S", colour),
          bypass(p.apvts, mst::bandId(band, "Byp"), "B", dim.brighter(0.3f)),
          thr(p.apvts, mst::bandId(band, "Thr"), "Threshold", colour, fmtThr),
          ratio(p.apvts, mst::bandId(band, "Rat"), "Ratio", colour, fmtRatio),
          att(p.apvts, mst::bandId(band, "Att"), "Attack", colour, fmtMs),
          rel(p.apvts, mst::bandId(band, "Rel"), "Release", colour, fmtMs),
          gain(p.apvts, mst::bandId(band, "Gain"), "Gain", colour, fmtDb)
    {
        for (auto* c : std::initializer_list<juce::Component*> { &solo, &bypass, &thr, &ratio, &att, &rel, &gain })
            addAndMakeVisible(c);
        solo.setTooltip("Solo this band");
        bypass.setTooltip("Bypass the compressor of this band (its gain still applies)");
    }

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(panel);
        g.fillRoundedRectangle(r, 6.f);
        g.setColour(colour);
        g.fillRoundedRectangle(r.removeFromTop(3.f).reduced(6.f, 0.f), 1.5f);

        g.setFont(font(13.f, true));
        g.drawText("BAND " + juce::String(index + 1), 10, 8, 80, 20, juce::Justification::centredLeft);

        drawBar(g, { (float) getWidth() - 16.f, 38.f, 6.f, (float) getHeight() - 50.f }, ui.gr[index] / 12.f, colour, true);
        g.setColour(ui.gr[index] > 0.05f ? text : dim);
        g.setFont(mono(11.5f));
        g.drawText(ui.gr[index] > 0.05f ? "-" + juce::String(ui.gr[index], 1) + " dB" : "0.0 dB",
                   gain.getBounds().translated(gain.getWidth() + 6, 0).withHeight(16).withY(gain.getY() + 46),
                   juce::Justification::centred);
        g.setFont(font(11.5f));
        g.setColour(dim);
        g.drawText("reduction", gain.getBounds().translated(gain.getWidth() + 6, 0).withHeight(14), juce::Justification::centred);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced(8, 6);
        auto head = r.removeFromTop(26);
        bypass.setBounds(head.removeFromRight(24).reduced(0, 2));
        head.removeFromRight(4);
        solo.setBounds(head.removeFromRight(24).reduced(0, 2));
        r.removeFromTop(4);
        r.removeFromRight(14);
        const int cw = r.getWidth() / 2, rh = r.getHeight() / 3;
        auto place = [&](Knob& k, int col, int row) { k.setBounds(r.getX() + col * cw, r.getY() + row * rh, cw, rh); };
        place(thr, 0, 0); place(ratio, 1, 0);
        place(att, 0, 1); place(rel, 1, 1);
        place(gain, 0, 2);
    }

    const UiState& ui;
    int index;
    juce::Colour colour;
    Toggle solo, bypass;
    Knob thr, ratio, att, rel, gain;
};

// ---------------------------------------------------------------------------------------------------------------
struct EqStrip : juce::Component
{
    EqStrip(MasteringProcessor& p, int band)
        : index(band), colour(eqColour[band]),
          on(p.apvts, mst::eqId(band, "On"), "ON", colour),
          freq(p.apvts, mst::eqId(band, "Freq"), "Frequency", colour, fmtHz),
          gain(p.apvts, mst::eqId(band, "Gain"), "Gain", colour, fmtDb),
          q(p.apvts, mst::eqId(band, "Q"), "Width", colour, fmtQ)
    {
        static const char* const names[] = { "LOW", "BELL", "HIGH" };
        typeName = names[(int) mst::eqBandType(band)];
        if (band == 0 || band == mst::eqBands - 1)
        {
            type = std::make_unique<juce::ComboBox>();
            type->addItemList({ "Shelf", "Cut 12 dB", "Cut 24 dB" }, 1);
            type->setColour(juce::ComboBox::backgroundColourId, panel.brighter(0.12f));
            type->setColour(juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
            type->setColour(juce::ComboBox::textColourId, text);
            type->setColour(juce::ComboBox::arrowColourId, dim);
            typeAttach = std::make_unique<APVTS::ComboBoxAttachment>(p.apvts, mst::eqId(band, "Type"), *type);
            type->onChange = [this] { updateType(); };
            addAndMakeVisible(*type);
        }
        place.addItemList({ "Stereo", "Mid", "Side" }, 1);
        place.setColour(juce::ComboBox::backgroundColourId, panel.brighter(0.12f));
        place.setColour(juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
        place.setColour(juce::ComboBox::textColourId, text);
        place.setColour(juce::ComboBox::arrowColourId, dim);
        placeAttach = std::make_unique<APVTS::ComboBoxAttachment>(p.apvts, mst::eqId(band, "Place"), place);
        for (auto* c : std::initializer_list<juce::Component*> { &on, &place, &freq, &gain, &q })
            addAndMakeVisible(c);
        place.setTooltip("Which signal this band works on: both channels, the mid or the side");
        updateType();
    }

    // a cut has no gain; the band's name follows its type
    void updateType()
    {
        const int cut = type ? type->getSelectedItemIndex() : 0;
        gain.slider.setEnabled(cut == 0);
        gain.setAlpha(cut == 0 ? 1.f : 0.35f);
        if (type)
            typeName = cut == 0 ? (index == 0 ? "LOW" : "HIGH") : (index == 0 ? "HPF" : "LPF");
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour(panel);
        g.fillRoundedRectangle(r, 6.f);
        g.setColour(colour);
        g.fillRoundedRectangle(r.removeFromTop(3.f).reduced(6.f, 0.f), 1.5f);
        g.setFont(font(12.5f, true));
        g.drawText(juce::String(index + 1) + "  " + typeName, 10, 8, getWidth() - 56, 20, juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced(8, 6);
        auto head = r.removeFromTop(26);
        on.setBounds(head.removeFromRight(34).reduced(0, 2));
        place.setBounds(r.removeFromTop(24));
        r.removeFromTop(2);
        auto typeRow = r.removeFromTop(24);
        if (type) type->setBounds(typeRow);
        r.removeFromTop(2);
        const int rh = r.getHeight() / 3;
        freq.setBounds(r.removeFromTop(rh));
        gain.setBounds(r.removeFromTop(rh));
        q.setBounds(r);
    }

    int index;
    juce::Colour colour;
    juce::String typeName;
    Toggle on;
    juce::ComboBox place;
    std::unique_ptr<APVTS::ComboBoxAttachment> placeAttach;
    std::unique_ptr<juce::ComboBox> type;   // first and last band only
    std::unique_ptr<APVTS::ComboBoxAttachment> typeAttach;
    Knob freq, gain, q;
};

// ---------------------------------------------------------------------------------------------------------------
struct SpectrumView : juce::Component
{
    static constexpr int fftOrder = 12, N = 1 << fftOrder, pts = 520;
    static constexpr float fLo = 20.f, fHi = 20000.f, dbTop = 0.f, dbBot = -90.f, eqRange = 15.f;

    SpectrumView(MasteringProcessor& p, const UiState& s)
        : proc(p), ui(s), fft(fftOrder), window((size_t) N, juce::dsp::WindowingFunction<float>::hann)
    {
        shown.fill(dbBot);
        setMouseCursor(juce::MouseCursor::NormalCursor);
    }

    void update()
    {
        proc.copySpectrumInput(buf.data(), N);
        window.multiplyWithWindowingTable(buf.data(), (size_t) N);
        std::fill(buf.begin() + N, buf.end(), 0.f);
        fft.performFrequencyOnlyForwardTransform(buf.data(), true);

        const float sr = (float) proc.currentSampleRate();
        auto dbAt = [&](float bin)
        {
            const int i = juce::jlimit(0, N / 2 - 1, (int) bin);
            const float fr = bin - (float) i, m = buf[(size_t) i] * (1.f - fr) + buf[(size_t) i + 1] * fr;
            return juce::Decibels::gainToDecibels(m * 4.f / (float) N, -120.f);
        };
        for (int i = 0; i < pts; ++i)
        {
            const float f0 = freqAt((float) i / pts), f1 = freqAt((float) (i + 1) / pts);
            const float b0 = f0 * N / sr, b1 = f1 * N / sr;
            float db;
            if (b1 - b0 < 1.f)
                db = dbAt(0.5f * (b0 + b1));
            else
            {
                db = -120.f;
                for (int b = (int) std::ceil(b0); b <= (int) b1; ++b)
                    db = std::max(db, dbAt((float) b));
            }
            db += 3.f * std::log2(std::sqrt(f0 * f1) / 1000.f);   // 3 dB/oct tilt: pink noise looks flat
            shown[(size_t) i] += (db - shown[(size_t) i]) * (db > shown[(size_t) i] ? 0.5f : 0.12f);
        }
        repaint();
    }

    float freqAt(float t) const { return fLo * std::pow(fHi / fLo, t); }
    float xOf(float f) const { return (float) getWidth() * std::log(f / fLo) / std::log(fHi / fLo); }
    float fOf(float x) const { return freqAt(x / (float) getWidth()); }
    float yOf(float db) const { return (float) getHeight() * (dbTop - db) / (dbTop - dbBot); }
    // views 0 (multiband) and 2 (imager) have draggable crossover lines
    int crossCount() const { return view == 0 ? 3 : view == 2 ? 2 : 0; }
    const char* crossId(int k) const
    {
        static const char* const mb[] = { mst::id::xo1, mst::id::xo2, mst::id::xo3 };
        static const char* const im[] = { mst::id::imgX1, mst::id::imgX2 };
        return view == 0 ? mb[k] : im[k];
    }
    float xo(int k) const { return proc.apvts.getRawParameterValue(crossId(k))->load(); }
    float eqVal(int b, const char* name) const { return proc.apvts.getRawParameterValue(mst::eqId(b, name))->load(); }
    int eqCut(int b) const { return (b == 0 || b == mst::eqBands - 1) ? juce::roundToInt(eqVal(b, "Type")) : 0; }
    float nodeGain(int b) const { return eqCut(b) != 0 ? 0.f : eqVal(b, "Gain"); }
    float yOfEq(float gainDb) const { return (float) getHeight() * (0.5f - gainDb / (2.f * eqRange)); }
    float eqGainAt(float y) const { return (0.5f - y / (float) getHeight()) * 2.f * eqRange; }

    // total response of the EQ at f, in dB (what the curve shows)
    double eqResponseDb(double f) const
    {
        double total = 0;
        for (int b = 0; b < mst::eqBands; ++b)
            if (eqVal(b, "On") > 0.5f && (eqCut(b) != 0 || std::abs(eqVal(b, "Gain")) > 0.005f))
            {
                const auto c = mst::makeEqBiquad(mst::eqActiveType(b, eqCut(b)), proc.currentSampleRate(), eqVal(b, "Freq"), eqVal(b, "Gain"), eqVal(b, "Q"));
                total += c.magnitudeDb(f, proc.currentSampleRate()) * (eqCut(b) == 2 ? 2.0 : 1.0);
            }
        return total;
    }

    void paint(juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour(panel);
        g.fillRoundedRectangle(r, 6.f);
        juce::Graphics::ScopedSaveState ss(g);
        g.reduceClipRegion(getLocalBounds());

        float edgesX[5] = { 0.f, 0.f, 0.f, 0.f, (float) getWidth() };
        for (int k = 0; k < crossCount(); ++k) edgesX[k + 1] = xOf(xo(k));
        edgesX[crossCount() + 1] = (float) getWidth();
        for (int b = 0; b <= crossCount(); ++b)
        {
            g.setColour(bandColour[b].withAlpha(0.07f));
            g.fillRect(edgesX[b], 0.f, edgesX[b + 1] - edgesX[b], r.getHeight());
            if (view != 0) continue;
            const float h = juce::jlimit(0.f, 1.f, ui.gr[b] / 12.f) * 46.f;
            g.setColour(bandColour[b].withAlpha(0.55f));
            g.fillRect(edgesX[b], 0.f, edgesX[b + 1] - edgesX[b], h);
        }

        g.setFont(font(10.5f));
        for (float db = -20.f; db >= -80.f; db -= 20.f)
        {
            g.setColour(edge.withAlpha(0.7f));
            g.drawHorizontalLine((int) yOf(db), 0.f, r.getWidth());
            g.setColour(dim.withAlpha(0.7f));
            g.drawText(juce::String((int) db), 4, (int) yOf(db) - 12, 30, 12, juce::Justification::left);
        }
        for (float f : { 50.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 5000.f, 10000.f })
        {
            g.setColour(edge.withAlpha(0.7f));
            g.drawVerticalLine((int) xOf(f), 0.f, r.getHeight());
            g.setColour(dim.withAlpha(0.7f));
            g.drawText(f >= 1000.f ? juce::String(f / 1000.f, 0) + "k" : juce::String((int) f), (int) xOf(f) + 3,
                       getHeight() - 14, 30, 12, juce::Justification::left);
        }

        juce::Path line, fill;
        for (int i = 0; i < pts; ++i)
        {
            const float x = r.getWidth() * (float) i / (pts - 1), y = juce::jlimit(0.f, r.getHeight(), yOf(shown[(size_t) i]));
            if (i == 0) { line.startNewSubPath(x, y); fill.startNewSubPath(x, r.getHeight()); fill.lineTo(x, y); }
            else { line.lineTo(x, y); fill.lineTo(x, y); }
        }
        fill.lineTo(r.getWidth(), r.getHeight());
        fill.closeSubPath();
        g.setGradientFill(juce::ColourGradient(accent.withAlpha(0.35f), 0.f, 0.f, accent.withAlpha(0.02f), 0.f, r.getHeight(), false));
        g.fillPath(fill);
        g.setColour(accent);
        g.strokePath(line, juce::PathStrokeType(1.4f));

        if (view == 1 || view == 4)
            paintEq(g);

        if (view == 3)
            paintSat(g);

        for (int k = 0; k < crossCount(); ++k)
        {
            const float x = xOf(xo(k));
            const bool active = k == dragging || k == hover;
            g.setColour(active ? text : dim);
            g.drawVerticalLine((int) x, 0.f, r.getHeight());
            g.fillRoundedRectangle(x - 3.f, r.getHeight() * 0.5f - 12.f, 6.f, 24.f, 3.f);
            const float f = xo(k);
            g.setFont(mono(11.f));
            g.drawText(f >= 1000.f ? juce::String(f / 1000.f, 2) + " kHz" : juce::String(juce::roundToInt(f)) + " Hz",
                       (int) x - 40, (int) (r.getHeight() * 0.5f) + 16, 80, 14, juce::Justification::centred);
        }
    }

    void paintSat(juce::Graphics& g)
    {
        const float size = 150.f, x0 = (float) getWidth() - size - 14.f, y0 = 12.f;
        const float drive = proc.apvts.getRawParameterValue(mst::id::satDrive)->load();
        const float mix = proc.apvts.getRawParameterValue(mst::id::satMix)->load() * 0.01f;
        const bool on = proc.apvts.getRawParameterValue(mst::id::satOn)->load() > 0.5f;
        const float gain = std::pow(10.f, drive / 20.f);
        g.setColour(bg.withAlpha(0.8f));
        g.fillRoundedRectangle(x0, y0, size, size, 6.f);
        g.setColour(edge);
        g.drawLine(x0, y0 + size * 0.5f, x0 + size, y0 + size * 0.5f);
        g.drawLine(x0 + size * 0.5f, y0, x0 + size * 0.5f, y0 + size);
        g.drawLine(x0, y0 + size, x0 + size, y0);
        juce::Path curve;
        for (int i = 0; i <= 100; ++i)
        {
            const float x = -1.f + 2.f * (float) i / 100.f;
            const float y = on ? x + (mst::Saturator::shape(x, gain) - x) * mix : x;
            const float px = x0 + (x + 1.f) * 0.5f * size, py = y0 + (1.f - (y + 1.f) * 0.5f) * size;
            if (i == 0) curve.startNewSubPath(px, py); else curve.lineTo(px, py);
        }
        g.setColour(on ? accent : dim);
        g.strokePath(curve, juce::PathStrokeType(2.f));
        g.setColour(dim);
        g.setFont(font(10.5f));
        g.drawText("in / out", (int) x0, (int) (y0 + size) - 14, (int) size - 6, 12, juce::Justification::right);
    }

    void paintEq(juce::Graphics& g)
    {
        const float w = (float) getWidth();
        g.setColour(dim.withAlpha(0.5f));
        g.drawHorizontalLine((int) yOfEq(0.f), 0.f, w);
        g.setFont(font(10.5f));
        for (float db : { -12.f, -6.f, 6.f, 12.f })
        {
            g.setColour(edge.withAlpha(0.8f));
            g.drawHorizontalLine((int) yOfEq(db), 0.f, w);
            g.setColour(dim);
            g.drawText((db > 0 ? "+" : "") + juce::String((int) db), (int) w - 30, (int) yOfEq(db) - 12, 26, 12, juce::Justification::right);
        }

        juce::Path curve, fill;
        const float y0 = yOfEq(0.f);
        for (int x = 0; x <= getWidth(); x += 2)
        {
            const float y = juce::jlimit(0.f, (float) getHeight(), yOfEq((float) eqResponseDb(fOf((float) x))));
            if (x == 0) { curve.startNewSubPath(0.f, y); fill.startNewSubPath(0.f, y0); fill.lineTo(0.f, y); }
            else { curve.lineTo((float) x, y); fill.lineTo((float) x, y); }
        }
        fill.lineTo(w, y0);
        fill.closeSubPath();
        g.setColour(text.withAlpha(0.12f));
        g.fillPath(fill);
        g.setColour(text);
        g.strokePath(curve, juce::PathStrokeType(2.f));

        for (int b = 0; b < mst::eqBands && view == 1; ++b)
        {
            const bool on = eqVal(b, "On") > 0.5f;
            const float x = xOf(eqVal(b, "Freq")), y = yOfEq(nodeGain(b));
            const bool active = b == dragging || b == hover;
            g.setColour(eqColour[b].withAlpha(on ? 1.f : 0.3f));
            g.fillEllipse(x - 8.f, y - 8.f, 16.f, 16.f);
            if (active)
            {
                g.setColour(text);
                g.drawEllipse(x - 10.f, y - 10.f, 20.f, 20.f, 1.5f);
            }
            g.setColour(bg);
            g.setFont(font(11.f, true));
            g.drawText(juce::String(b + 1), (int) x - 8, (int) y - 8, 16, 16, juce::Justification::centred);
        }
    }

    int hitEq(float x, float y) const
    {
        int best = -1;
        float bestD = 12.f * 12.f;
        for (int b = 0; b < mst::eqBands; ++b)
        {
            const float dx = x - xOf(eqVal(b, "Freq")), dy = y - yOfEq(nodeGain(b)), d = dx * dx + dy * dy;
            if (d <= bestD) { bestD = d; best = b; }
        }
        return best;
    }

    void setEq(int b, const char* name, float value)
    {
        auto* p = proc.apvts.getParameter(mst::eqId(b, name));
        p->setValueNotifyingHost(p->convertTo0to1(value));
    }

    int hit(float x) const
    {
        for (int k = 0; k < crossCount(); ++k)
            if (std::abs(x - xOf(xo(k))) < 8.f) return k;
        return -1;
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        if (view == 1)
        {
            hover = hitEq((float) e.x, (float) e.y);
            setMouseCursor(hover >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
            return;
        }
        const int h = hit((float) e.x);
        setMouseCursor(h >= 0 ? juce::MouseCursor::LeftRightResizeCursor : juce::MouseCursor::NormalCursor);
        hover = h;
    }
    void mouseExit(const juce::MouseEvent&) override { hover = -1; }
    void mouseDown(const juce::MouseEvent& e) override
    {
        if (view == 1)
        {
            dragging = hitEq((float) e.x, (float) e.y);
            if (dragging >= 0)
                for (auto* n : { "Freq", "Gain" })
                    proc.apvts.getParameter(mst::eqId(dragging, n))->beginChangeGesture();
            return;
        }
        dragging = hit((float) e.x);
        if (dragging >= 0)
            proc.apvts.getParameter(crossId(dragging))->beginChangeGesture();
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        if (dragging < 0) return;
        if (view == 1)
        {
            setEq(dragging, "Freq", juce::jlimit(20.f, 20000.f, fOf((float) e.x)));
            if (eqCut(dragging) == 0)
                setEq(dragging, "Gain", juce::jlimit(-12.f, 12.f, eqGainAt((float) e.y)));
            return;
        }
        auto* p = proc.apvts.getParameter(crossId(dragging));
        float f = fOf((float) e.x);
        if (dragging > 0) f = std::max(f, xo(dragging - 1) * 1.25f);
        if (dragging < crossCount() - 1) f = std::min(f, xo(dragging + 1) / 1.25f);
        p->setValueNotifyingHost(p->convertTo0to1(f));
    }
    void mouseUp(const juce::MouseEvent&) override
    {
        if (view == 1)
        {
            if (dragging >= 0)
                for (auto* n : { "Freq", "Gain" })
                    proc.apvts.getParameter(mst::eqId(dragging, n))->endChangeGesture();
            dragging = -1;
            return;
        }
        if (dragging >= 0)
            proc.apvts.getParameter(crossId(dragging))->endChangeGesture();
        dragging = -1;
    }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (view != 1) return;
        const int b = hitEq((float) e.x, (float) e.y);
        if (b < 0) return;
        auto* p = proc.apvts.getParameter(mst::eqId(b, "Q"));
        p->beginChangeGesture();
        setEq(b, "Q", juce::jlimit(0.2f, 10.f, eqVal(b, "Q") * std::pow(1.25f, w.deltaY * 4.f)));
        p->endChangeGesture();
    }
    void mouseDoubleClick(const juce::MouseEvent& e) override
    {
        if (view == 1)
        {
            const int b = hitEq((float) e.x, (float) e.y);
            if (b >= 0)
            {
                auto* p = proc.apvts.getParameter(mst::eqId(b, "Gain"));
                p->beginChangeGesture();
                p->setValueNotifyingHost(p->getDefaultValue());
                p->endChangeGesture();
            }
            return;
        }
        const int k = hit((float) e.x);
        if (k < 0) return;
        auto* p = proc.apvts.getParameter(crossId(k));
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->getDefaultValue());
        p->endChangeGesture();
    }

    MasteringProcessor& proc;
    const UiState& ui;
    juce::dsp::FFT fft;
    juce::dsp::WindowingFunction<float> window;
    std::array<float, 2 * N> buf {};
    std::array<float, pts> shown {};
    int dragging = -1, hover = -1;
    int view = 0;   // 0 = multiband (crossover lines), 1 = EQ (nodes and curve), 2 = imager (crossover lines), 3 = saturator (curve), 4 = assistant (EQ curve only)
};

// ---------------------------------------------------------------------------------------------------------------
struct ImagerPanel : juce::Component
{
    ImagerPanel(MasteringProcessor& p, const UiState& s)
        : ui(s),
          low(p.apvts, mst::id::imgW1, "Low width", bandColour[0], fmtPct),
          mid(p.apvts, mst::id::imgW2, "Mid width", bandColour[1], fmtPct),
          high(p.apvts, mst::id::imgW3, "High width", bandColour[2], fmtPct),
          x1(p.apvts, mst::id::imgX1, "Low / mid", dim.brighter(0.3f), fmtHz),
          x2(p.apvts, mst::id::imgX2, "Mid / high", dim.brighter(0.3f), fmtHz)
    {
        for (auto* c : std::initializer_list<juce::Component*> { &low, &mid, &high, &x1, &x2 })
            addAndMakeVisible(c);
    }

    void paint(juce::Graphics& g) override
    {
        g.setColour(panel);
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 6.f);
        g.setColour(accent);
        g.fillRoundedRectangle(juce::Rectangle<float>(6.f, 0.f, (float) getWidth() - 12.f, 3.f), 1.5f);
        g.setFont(font(13.f, true));
        g.drawText("STEREO IMAGER", 12, 8, 200, 20, juce::Justification::centredLeft);
        g.setFont(font(11.5f));
        g.setColour(dim);
        g.drawText("0 % = mono, 100 % = unchanged, 200 % = twice as wide. Drag the lines on the spectrum to move the crossovers.",
                   12, 28, getWidth() - 24, 16, juce::Justification::centredLeft);

        const auto bar = juce::Rectangle<float>(40.f, (float) getHeight() - 56.f, (float) getWidth() - 80.f, 10.f);
        g.setColour(edge);
        g.fillRoundedRectangle(bar, 3.f);
        const float cx = bar.getCentreX(), v = juce::jlimit(-1.f, 1.f, ui.corr);
        g.setColour(v < 0.f ? hot : juce::Colour(0xff5fbf8a));
        g.fillRect(juce::Rectangle<float>(std::min(cx, cx + v * bar.getWidth() * 0.5f), bar.getY(), std::abs(v) * bar.getWidth() * 0.5f, bar.getHeight()));
        g.setColour(text);
        g.fillRect(cx - 1.f, bar.getY() - 3.f, 2.f, bar.getHeight() + 6.f);
        g.setFont(font(11.f));
        g.setColour(dim);
        g.drawText("-1", 14, (int) bar.getY() - 2, 22, 14, juce::Justification::right);
        g.drawText("+1", (int) bar.getRight() + 4, (int) bar.getY() - 2, 30, 14, juce::Justification::left);
        g.drawText("Phase correlation (out of phase  <  0  <  mono)", 40, (int) bar.getBottom() + 4, getWidth() - 80, 14, juce::Justification::centred);
        g.setFont(mono(13.f));
        g.setColour(text);
        g.drawText(juce::String(ui.corr, 2), (int) cx - 30, (int) bar.getY() - 20, 60, 16, juce::Justification::centred);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced(20, 0);
        r.removeFromTop(56);
        r.removeFromBottom(76);
        const int w = r.getWidth() / 5;
        for (auto* k : { &low, &mid, &high, &x1, &x2 })
            k->setBounds(r.removeFromLeft(w).reduced(6, 0));
    }

    const UiState& ui;
    Knob low, mid, high, x1, x2;
};

struct SatPanel : juce::Component
{
    explicit SatPanel(MasteringProcessor& p)
        : drive(p.apvts, mst::id::satDrive, "Drive", accent, fmtDb0), mix(p.apvts, mst::id::satMix, "Mix", accent, fmtPct)
    {
        addAndMakeVisible(drive);
        addAndMakeVisible(mix);
    }

    void paint(juce::Graphics& g) override
    {
        g.setColour(panel);
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 6.f);
        g.setColour(accent);
        g.fillRoundedRectangle(juce::Rectangle<float>(6.f, 0.f, (float) getWidth() - 12.f, 3.f), 1.5f);
        g.setFont(font(13.f, true));
        g.drawText("SATURATOR", 12, 8, 200, 20, juce::Justification::centredLeft);
        g.setFont(font(11.5f));
        g.setColour(dim);
        g.drawText("Soft tanh saturation, 4x oversampled, after the limiter's Gain: the harder you push, the more it shapes.",
                   12, 28, getWidth() - 24, 16, juce::Justification::centredLeft);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced(0, 0);
        r.removeFromTop(60);
        r.removeFromBottom(40);
        const int w = 180, gap = 40, total = 2 * w + gap;
        r = r.withSizeKeepingCentre(total, r.getHeight());
        drive.setBounds(r.removeFromLeft(w));
        r.removeFromLeft(gap);
        mix.setBounds(r);
    }

    Knob drive, mix;
};

// ---------------------------------------------------------------------------------------------------------------
struct AssistantPanel : juce::Component
{
    enum class State { idle, listening, analysing, done };

    explicit AssistantPanel(MasteringProcessor& p) : proc(p)
    {
        style.addItemList({ "Balanced", "Warm", "Bright" }, 1);
        target.addItemList({ "Streaming (-14 LUFS)", "Loud (-11 LUFS)", "Club (-8 LUFS)" }, 1);
        for (auto* c : { &style, &target })
        {
            c->setColour(juce::ComboBox::backgroundColourId, panel.brighter(0.12f));
            c->setColour(juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
            c->setColour(juce::ComboBox::textColourId, text);
            c->setColour(juce::ComboBox::arrowColourId, dim);
            addAndMakeVisible(*c);
        }
        styleAttach = std::make_unique<APVTS::ComboBoxAttachment>(p.apvts, mst::id::astStyle, style);
        targetAttach = std::make_unique<APVTS::ComboBoxAttachment>(p.apvts, mst::id::astTarget, target);

        // one button per job: pick what you want, press play, the rest happens by itself
        like.setColour(juce::TextButton::buttonColourId, accent);
        like.setColour(juce::TextButton::textColourOffId, bg);
        like.onClick = [this] { state == State::listening ? analyse() : chooseReference(); };
        listen.onClick = [this] { startListening(false); };
        addAndMakeVisible(like);
        amount.setSliderStyle(juce::Slider::LinearHorizontal);
        amount.setTextBoxStyle(juce::Slider::TextBoxRight, true, 44, 18);
        amount.setRange(0.0, 100.0, 1.0);
        amount.setTextValueSuffix(" %");
        amount.setColour(juce::Slider::trackColourId, accent);
        amount.setColour(juce::Slider::thumbColourId, text);
        quietTextBox(amount);
        amount.setTooltip("How much of the assistant's tone, compression, width and saturation to use (loudness stays). Overwrites hand edits of those");
        amount.setValue(p.assistantAmount * 100.0, juce::dontSendNotification);
        amount.onValueChange = [this] { proc.setAssistantAmount((float) amount.getValue() / 100.f); };
        addChildComponent(amount);
        revert.setButtonText("REVERT");
        revert.setTooltip("Put every setting back as it was before the assistant changed it");
        revert.onClick = [this] { undo(); };
        addAndMakeVisible(listen);
        addChildComponent(revert);
        refresh();
    }

    ~AssistantPanel() override
    {
        cancel = true;
        if (job) job->stopThread(10000);
    }

    void chooseReference()
    {
        chooser = std::make_unique<juce::FileChooser>("The track you want yours to sound like", proc.reference.getFile(), "*.wav;*.flac;*.mp3;*.ogg;*.aif;*.aiff");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                             [this](const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f == juce::File())
                return;
            if (proc.loadReference(f))
                startListening(true);
            else
            {
                message = "Cannot read that file.";
                refresh();
            }
        });
    }

    void startListening(bool likeReference)
    {
        matching = likeReference;
        proc.stopCapture();
        proc.startCapture();
        state = State::listening;
        refresh();
    }

    void analyse()
    {
        proc.stopCapture();
        std::vector<float> l, r;
        proc.copyCapture(l, r);
        mst::AssistantSettings st;
        st.style = style.getSelectedItemIndex();
        static const float lufs[] = { -14.f, -11.f, -8.f };
        st.targetLufs = lufs[juce::jlimit(0, 2, target.getSelectedItemIndex())];
        if (matching)
            proc.reference.loudestPart(MasteringProcessor::captureSeconds, st.refL, st.refR);
        progress = 0.f;
        cancel = false;
        state = State::analysing;
        message = {};
        refresh();
        job = std::make_unique<Job>(*this, std::move(l), std::move(r), proc.currentSampleRate(), st);
        job->startThread();
    }

    struct Job : juce::Thread
    {
        Job(AssistantPanel& o, std::vector<float> l_, std::vector<float> r_, double fs_, mst::AssistantSettings s)
            : juce::Thread("Mastering assistant"), owner(o), l(std::move(l_)), r(std::move(r_)), fs(fs_), settings(s), safe(&o) {}

        void run() override
        {
            auto plan = mst::runAssistant(l, r, fs, settings, [this](float p) { owner.progress = p; }, owner.cancel);
            if (threadShouldExit() || owner.cancel.load()) return;
            juce::MessageManager::callAsync([safe = safe, plan = std::move(plan)] { if (safe != nullptr) safe->finished(plan); });
        }

        AssistantPanel& owner;
        std::vector<float> l, r;
        double fs;
        mst::AssistantSettings settings;
        juce::Component::SafePointer<AssistantPanel> safe;
    };

    void finished(const mst::AssistantPlan& plan)
    {
        message = plan.report;
        if (plan.ok && matching)
            message = "Done. Press REF at the top to compare with that track.\n\n" + message;
        if (plan.ok)
        {
            previous.clear();
            std::vector<std::pair<juce::String, float>> next;
            for (auto& v : plan.values)
                if (auto* prm = proc.apvts.getParameter(v.first))
                {
                    previous.emplace_back(v.first, prm->getValue());
                    next.emplace_back(v.first, prm->convertTo0to1(v.second));
                }
            proc.setValues(next);
            proc.assistantValues = plan.values;
            proc.assistantAmount = 1.f;
            amount.setValue(100.0, juce::dontSendNotification);
            state = State::done;
        }
        else
            state = State::idle;
        refresh();
    }

    void undo()
    {
        proc.setValues(previous);
        previous.clear();
        proc.assistantValues.clear();
        message = "Reverted: the settings are back as they were.";
        state = State::idle;
        refresh();
    }

    bool enough() const { return proc.capturedSamples() >= (int) (mst::assistantMinSeconds * proc.currentSampleRate()); }

    void refresh()
    {
        const bool busy = state == State::analysing;
        like.setButtonText(busy ? "WORKING..." : state != State::listening ? "SOUND LIKE A TRACK..." : enough() ? "DONE, APPLY NOW" : "LISTENING...");
        like.setEnabled(!busy && (state != State::listening || enough()));
        listen.setEnabled(!busy && state != State::listening);
        revert.setVisible(!previous.empty() && state != State::analysing);
        amount.setVisible(!proc.assistantValues.empty() && state != State::analysing);
        style.setEnabled(!busy);
        target.setEnabled(!busy);
        repaint();
    }

    void tick()
    {
        if (state == State::listening)
        {
            if (!proc.isCapturing()) analyse();   // the 20 s are full
            else
            {
                if (like.isEnabled() != enough()) refresh();
                repaint();
            }
        }
        else if (state == State::analysing)
            repaint();
    }

    void paint(juce::Graphics& g) override
    {
        g.setColour(panel);
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 6.f);
        g.setColour(accent);
        g.fillRoundedRectangle(juce::Rectangle<float>(6.f, 0.f, (float) getWidth() - 12.f, 3.f), 1.5f);
        g.setFont(font(13.f, true));
        g.drawText("MASTER ASSISTANT", 12, 8, 220, 20, juce::Justification::centredLeft);
        if (amount.isVisible())
        {
            g.setColour(dim);
            g.setFont(font(11.5f));
            g.drawText("How much", amount.getX() - 70, 7, 64, 20, juce::Justification::centredRight);
        }
        g.setFont(font(12.5f));
        g.setColour(text);
        g.drawText("SOUND LIKE A TRACK: choose a song you like, then press play in your DAW. That is all.", 24, 34, getWidth() - 48, 18, juce::Justification::centredLeft);
        g.setColour(dim);
        g.drawText("No song to copy? Choose a style and loudness, press AUTO MASTER, then press play.", 24, 54, getWidth() - 48, 18, juce::Justification::centredLeft);
        g.setFont(font(11.f));
        g.drawText("Style", 290, 80, 100, 16, juce::Justification::centredLeft);
        g.drawText("Loudness", 408, 80, 100, 16, juce::Justification::centredLeft);

        const auto area = juce::Rectangle<float>(24.f, 160.f, (float) getWidth() - 48.f, (float) getHeight() - 184.f);
        g.setColour(bg.withAlpha(0.6f));
        g.fillRoundedRectangle(area, 6.f);
        g.setColour(text);
        if (state == State::listening)
        {
            const int sr = (int) proc.currentSampleRate();
            const float secs = (float) proc.capturedSamples() / (float) std::max(sr, 1);
            g.setFont(mono(22.f));
            g.drawText((secs > 0.f ? "Listening  " : "Now press PLAY  ") + juce::String(secs, 1) + " s / " + juce::String(MasteringProcessor::captureSeconds) + " s", area.toNearestInt(), juce::Justification::centred);
            auto bar = area.withSizeKeepingCentre(area.getWidth() - 80.f, 8.f).translated(0.f, 34.f);
            drawBar(g, bar, secs / (float) MasteringProcessor::captureSeconds, secs >= (float) mst::assistantMinSeconds ? juce::Colour(0xff5fbf8a) : accent, false);
            g.setFont(font(11.5f));
            g.setColour(dim);
            g.drawText(secs >= (float) mst::assistantMinSeconds ? "Keep playing the loudest part. It applies by itself when the bar is full." : "Play the loudest part of your track.",
                       area.toNearestInt().withTrimmedTop((int) area.getHeight() - 40), juce::Justification::centred);
        }
        else if (state == State::analysing)
        {
            g.setFont(mono(18.f));
            g.drawText("Analysing...", area.toNearestInt(), juce::Justification::centred);
            drawBar(g, area.withSizeKeepingCentre(area.getWidth() - 80.f, 8.f).translated(0.f, 30.f), progress.load(), accent, false);
        }
        else
        {
            g.setFont(font(13.f));
            g.setColour(message.isEmpty() ? dim : text);
            g.drawFittedText(message.isEmpty() ? juce::String("Nothing analysed yet.") : message, area.toNearestInt().reduced(16, 12), juce::Justification::topLeft, 12);
        }
    }

    void resized() override
    {
        like.setBounds(24, 88, 220, 52);
        style.setBounds(290, 100, 110, 28);
        target.setBounds(408, 100, 150, 28);
        listen.setBounds(566, 100, getWidth() - 566 - 24, 28);
        revert.setBounds(getWidth() - 12 - 90, 6, 90, 22);
        amount.setBounds(getWidth() - 12 - 90 - 8 - 230, 6, 230, 22);
    }

    MasteringProcessor& proc;
    State state = State::idle;
    juce::String message;
    std::atomic<float> progress { 0.f };
    std::atomic<bool> cancel { false };
    juce::TextButton like, listen { "AUTO MASTER" }, revert;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Slider amount;
    bool matching = false;
    juce::ComboBox style, target;
    std::unique_ptr<APVTS::ComboBoxAttachment> styleAttach, targetAttach;
    std::vector<std::pair<juce::String, float>> previous;   // normalised values before the assistant, for REVERT
    std::unique_ptr<Job> job;
};

// ---------------------------------------------------------------------------------------------------------------
struct LimiterPanel : juce::Component
{
    LimiterPanel(MasteringProcessor& p, const UiState& s)
        : ui(s),
          on(p.apvts, mst::id::limOn, "ON", accent),
          gain(p.apvts, mst::id::limGain, "Gain", accent, fmtDb),
          ceiling(p.apvts, mst::id::limCeil, "Ceiling", accent, [](double v) { return juce::String(v, 1) + " dBTP"; }),
          release(p.apvts, mst::id::limRel, "Release", accent, fmtMs)
    {
        for (auto* c : std::initializer_list<juce::Component*> { &on, &gain, &ceiling, &release })
            addAndMakeVisible(c);
    }

    void paint(juce::Graphics& g) override
    {
        g.setColour(panel);
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 6.f);
        g.setColour(accent);
        g.fillRoundedRectangle(juce::Rectangle<float>(6.f, 0.f, (float) getWidth() - 12.f, 3.f), 1.5f);
        g.setFont(font(13.f, true));
        g.drawText("LIMITER", 12, 8, 100, 20, juce::Justification::centredLeft);

        const auto bar = juce::Rectangle<float>(14.f, (float) getHeight() - 34.f, (float) getWidth() - 28.f, 8.f);
        drawBar(g, bar, ui.limGr / 12.f, accent, false);
        g.setFont(mono(11.5f));
        g.setColour(ui.limGr > 0.05f ? text : dim);
        g.drawText("reduction", 14, getHeight() - 22, 90, 16, juce::Justification::left);
        g.drawText((ui.limGr > 0.05f ? "-" : "") + juce::String(ui.limGr, 1) + " dB", getWidth() - 104, getHeight() - 22, 90, 16,
                   juce::Justification::right);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced(8, 6);
        on.setBounds(r.removeFromTop(26).removeFromRight(44).reduced(0, 2));
        r.removeFromTop(6);
        r.removeFromBottom(36);
        const int w = r.getWidth() / 3;
        gain.setBounds(r.removeFromLeft(w));
        ceiling.setBounds(r.removeFromLeft(w));
        release.setBounds(r);
    }

    const UiState& ui;
    Toggle on;
    Knob gain, ceiling, release;
};

// ---------------------------------------------------------------------------------------------------------------
struct LoudnessPanel : juce::Component
{
    LoudnessPanel(MasteringProcessor& p, UiState& s) : proc(p), ui(s)
    {
        reset.setButtonText("RESET");
        reset.onClick = [this]
        {
            proc.resetMeters();
            ui.tpHold[0] = ui.tpHold[1] = -100.f;
            maxTp = -100.f;
        };
        addAndMakeVisible(reset);
    }

    void tick()
    {
        maxTp = std::max(maxTp, std::max(ui.tpHold[0], ui.tpHold[1]));
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        g.setColour(panel);
        g.fillRoundedRectangle(getLocalBounds().toFloat(), 6.f);
        g.setColour(text);
        g.fillRoundedRectangle(juce::Rectangle<float>(6.f, 0.f, (float) getWidth() - 12.f, 3.f), 1.5f);
        g.setFont(font(13.f, true));
        g.drawText("LOUDNESS  (output)", 12, 8, 160, 20, juce::Justification::centredLeft);

        const float mom = proc.outLoud.momentary(), st = proc.outLoud.shortTermLufs(), integ = proc.outLoud.integrated();
        const float inI = proc.inLoud.integrated();
        const bool hasIn = inI > -150.f && integ > -150.f;
        const float plr = (maxTp > -99.f && integ > -150.f) ? maxTp - integ : -1000.f;

        int y = 40;
        auto row = [&](const juce::String& name, const juce::String& value, const juce::String& unit, juce::Colour c, bool big)
        {
            g.setFont(font(12.5f));
            g.setColour(dim);
            g.drawText(name, 14, y, 120, big ? 30 : 22, juce::Justification::centredLeft);
            g.setColour(c);
            g.setFont(mono(big ? 26.f : 16.f));
            g.drawText(value, getWidth() - 140, y, 90, big ? 30 : 22, juce::Justification::centredRight);
            g.setFont(font(11.f));
            g.setColour(dim);
            g.drawText(unit, getWidth() - 46, y, 36, big ? 30 : 22, juce::Justification::centredLeft);
            y += big ? 36 : 26;
        };
        row("Integrated", lufsText(integ), "LUFS", accent, true);
        row("Short-term", lufsText(st), "LUFS", text, false);
        row("Momentary", lufsText(mom), "LUFS", text, false);
        row("True peak (max)", maxTp > -99.f ? juce::String(maxTp, 1) : "-inf", "dBTP", maxTp > -0.05f ? hot : text, false);
        row("PLR", plr > -999.f ? juce::String(plr, 1) : "-", "dB", text, false);
        row("Loudness change", hasIn ? juce::String(integ - inI, 1) : "-", "LU", text, false);

        y += 6;
        for (int c = 0; c < 2; ++c)
        {
            const float t = ui.tp[c];
            const auto r = juce::Rectangle<float>(14.f, (float) y, (float) getWidth() - 28.f, 9.f);
            drawBar(g, r, (t + 48.f) / 48.f, t > -1.f ? hot : (t > -6.f ? accent : juce::Colour(0xff5fbf8a)), false);
            const float hx = r.getX() + r.getWidth() * juce::jlimit(0.f, 1.f, (ui.tpHold[c] + 48.f) / 48.f);
            g.setColour(text);
            g.fillRect(hx - 1.f, r.getY() - 1.f, 2.f, r.getHeight() + 2.f);
            y += 14;
        }
        g.setFont(font(10.5f));
        g.setColour(dim);
        g.drawText("-48", 14, y, 30, 12, juce::Justification::left);
        g.drawText("-24", getWidth() / 2 - 15, y, 30, 12, juce::Justification::centred);
        g.drawText("0 dBTP", getWidth() - 74, y, 60, 12, juce::Justification::right);
    }

    void resized() override { reset.setBounds(getWidth() - 70, 8, 58, 20); }

    MasteringProcessor& proc;
    UiState& ui;
    juce::TextButton reset;
    float maxTp = -100.f;
};

// ---------------------------------------------------------------------------------------------------------------
// A/B and undo, the listening aids, the reference track and dither
struct ToolBar : juce::Component
{
    explicit ToolBar(MasteringProcessor& p) : proc(p)
    {
        a.setTooltip("Settings A");
        b.setTooltip("Settings B");
        copy.setTooltip("Copy the current settings to the other slot");
        bypass.setTooltip("Hear the input, untouched. With MATCH on, both sides are equally loud");
        match.setTooltip("Turn the master down to the loudness of the input, to compare fairly");
        delta.setTooltip("Hear only what the chain changes (without the limiter's Gain)");
        ref.setTooltip("Hear the reference track, at the same loudness");
        position.setTooltip("Position in the reference track");

        a.onClick = [this] { proc.switchSlot(0); tick(); };
        b.onClick = [this] { proc.switchSlot(1); tick(); };
        copy.onClick = [this] { proc.copyToOtherSlot(); };
        undo.onClick = [this] { proc.undo(); };
        redo.onClick = [this] { proc.redo(); };
        load.onClick = [this] { choose(); };

        auto monitorButton = [this](juce::TextButton& btn, std::atomic<bool>& flag)
        {
            btn.setClickingTogglesState(true);
            btn.setColour(juce::TextButton::buttonOnColourId, accent);
            btn.setToggleState(flag.load(), juce::dontSendNotification);
            btn.onClick = [&btn, &flag] { flag = btn.getToggleState(); };
        };
        monitorButton(bypass, proc.monBypass);
        monitorButton(match, proc.monMatch);
        monitorButton(delta, proc.monDelta);
        monitorButton(ref, proc.monRef);
        for (auto* btn : { &a, &b })
            btn->setColour(juce::TextButton::buttonOnColourId, accent);

        position.setSliderStyle(juce::Slider::LinearHorizontal);
        position.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
        position.setRange(0.0, 1.0);
        position.setColour(juce::Slider::trackColourId, dim);
        position.setColour(juce::Slider::thumbColourId, text);
        position.onValueChange = [this] { proc.reference.seek(position.getValue()); };

        dither.addItemList({ "Dither off", "Dither 16 bit", "Dither 24 bit" }, 1);
        dither.setColour(juce::ComboBox::backgroundColourId, panel.brighter(0.12f));
        dither.setColour(juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
        dither.setColour(juce::ComboBox::textColourId, text);
        dither.setColour(juce::ComboBox::arrowColourId, dim);
        dither.setTooltip("Turn on only when exporting to 16 or 24 bit, as the last plugin in the chain");
        ditherAttach = std::make_unique<APVTS::ComboBoxAttachment>(p.apvts, mst::id::dither, dither);

        for (auto* c : std::initializer_list<juce::Component*> { &a, &b, &copy, &undo, &redo, &bypass, &match, &delta, &ref, &load, &position, &dither })
            addAndMakeVisible(c);
        tick();
    }

    void choose()
    {
        chooser = std::make_unique<juce::FileChooser>("Reference track", proc.reference.getFile(), "*.wav;*.flac;*.mp3;*.ogg;*.aif;*.aiff");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                             [this](const juce::FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f == juce::File())
                return;
            failed = !proc.loadReference(f);
            tick();
        });
    }

    void tick()
    {
        a.setToggleState(proc.abSlot() == 0, juce::dontSendNotification);
        b.setToggleState(proc.abSlot() == 1, juce::dontSendNotification);
        copy.setButtonText(proc.abSlot() == 0 ? "A > B" : "B > A");
        undo.setEnabled(proc.undoManager.canUndo());
        redo.setEnabled(proc.undoManager.canRedo());
        const bool has = proc.reference.loaded();
        ref.setEnabled(has);
        position.setEnabled(has);
        if (has && !position.isMouseButtonDown())
            position.setValue(proc.reference.position(), juce::dontSendNotification);
        repaint(info);
    }

    void paint(juce::Graphics& g) override
    {
        g.setFont(font(11.f));
        g.setColour(failed ? hot : dim);
        const auto name = failed ? juce::String("cannot read that file")
                        : proc.reference.loaded() ? proc.reference.getFile().getFileNameWithoutExtension()
                                                  : juce::String("no reference");
        g.drawText(name, info.withHeight(14), juce::Justification::centredLeft);
        if (proc.monMatch.load())
        {
            g.setColour(text);
            g.drawText("match " + juce::String(proc.monitor.matchDecibels(), 1) + " dB", info.withTrimmedTop(14), juce::Justification::centredLeft);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto put = [&r](juce::Component& c, int w, int gap = 4)
        {
            c.setBounds(r.removeFromLeft(w));
            r.removeFromLeft(gap);
        };
        put(a, 28);
        put(b, 28);
        put(copy, 50, 14);
        put(undo, 52);
        put(redo, 52, 14);
        put(bypass, 66);
        put(match, 60);
        put(delta, 56, 14);
        put(ref, 44);
        put(load, 56);
        put(position, 120, 6);
        dither.setBounds(r.removeFromRight(118));
        r.removeFromRight(8);
        info = r;
    }

    MasteringProcessor& proc;
    juce::TextButton a { "A" }, b { "B" }, copy, undo { "UNDO" }, redo { "REDO" }, bypass { "BYPASS" }, match { "MATCH" },
                     delta { "DELTA" }, ref { "REF" }, load { "LOAD..." };
    juce::Slider position;
    juce::ComboBox dither;
    std::unique_ptr<APVTS::ComboBoxAttachment> ditherAttach;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> info;
    bool failed = false;
};
}

// ---------------------------------------------------------------------------------------------------------------
struct MasteringEditor::Impl : private juce::Timer, private juce::MouseListener
{
    Impl(MasteringEditor& e, MasteringProcessor& p)
        : owner(e), proc(p), lookScope(e, look), spectrum(p, ui), limiter(p, ui), loudness(p, ui),
          multiband(p.apvts, mst::id::mbOn, "ON", accent),
          eqPower(p.apvts, mst::id::eqOn, "ON", accent),
          imgPower(p.apvts, mst::id::imgOn, "ON", accent),
          satPower(p.apvts, mst::id::satOn, "ON", accent),
          imagerPanel(p, ui), satPanel(p), assistantPanel(p), toolBar(p)
    {
        e.addAndMakeVisible(toolBar);
        e.addMouseListener(this, true);   // every click starts a new undo step
        e.addChildComponent(assistantPanel);
        astView.setButtonText("ASSISTANT");
        e.addChildComponent(imagerPanel);
        e.addChildComponent(satPanel);
        imgView.setButtonText("IMAGER");
        satView.setButtonText("SATURATOR");
        imgPower.setTooltip("Stereo imager on / off");
        satPower.setTooltip("Saturator on / off");
        e.addAndMakeVisible(imgPower);
        e.addAndMakeVisible(satPower);
        for (int b = 0; b < mst::eqBands; ++b)
        {
            eqStrips[(size_t) b] = std::make_unique<EqStrip>(p, b);
            e.addChildComponent(*eqStrips[(size_t) b]);
        }
        eqView.setButtonText("EQ");
        mbView.setButtonText("MULTIBAND");
        for (auto* v : { &eqView, &mbView, &imgView, &satView, &astView })
        {
            v->setRadioGroupId(1);
            v->setClickingTogglesState(true);
            v->setColour(juce::TextButton::buttonOnColourId, panel.brighter(0.35f));
            v->setColour(juce::TextButton::textColourOnId, text);
            e.addAndMakeVisible(*v);
        }
        eqView.onClick = [this] { setView(1); };
        mbView.onClick = [this] { setView(0); };
        imgView.onClick = [this] { setView(2); };
        satView.onClick = [this] { setView(3); };
        astView.onClick = [this] { setView(4); };
        mbView.setToggleState(true, juce::dontSendNotification);
        e.addAndMakeVisible(eqPower);
        eqPower.setTooltip("EQ on / off");
        multiband.setTooltip("Multiband compressor on / off");
        trimLabel.setText("TRIM", juce::dontSendNotification);
        trimLabel.setFont(font(12.f, true));
        trimLabel.setColour(juce::Label::textColourId, dim);
        trimSlider.setSliderStyle(juce::Slider::LinearHorizontal);
        trimSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 70, 18);
        trimSlider.setColour(juce::Slider::trackColourId, accent);
        trimSlider.setColour(juce::Slider::thumbColourId, text);
        quietTextBox(trimSlider);
        trimAttach = std::make_unique<APVTS::SliderAttachment>(p.apvts, mst::id::trim, trimSlider);
        trimSlider.textFromValueFunction = fmtDb;
        trimSlider.updateText();
        e.addAndMakeVisible(trimLabel);
        e.addAndMakeVisible(trimSlider);
        e.addAndMakeVisible(spectrum);
        e.addAndMakeVisible(limiter);
        e.addAndMakeVisible(loudness);
        e.addAndMakeVisible(multiband);
        for (int b = 0; b < mst::numBands; ++b)
        {
            strips[(size_t) b] = std::make_unique<BandStrip>(p, b, ui);
            e.addAndMakeVisible(*strips[(size_t) b]);
        }
        startTimerHz(30);
    }

    ~Impl() override
    {
        stopTimer();
        owner.removeMouseListener(this);
    }

    void mouseDown(const juce::MouseEvent&) override { proc.newUndoStep(); }

    void setView(int v)
    {
        spectrum.view = v;
        for (auto& st : strips) st->setVisible(v == 0);
        for (auto& st : eqStrips) st->setVisible(v == 1);
        imagerPanel.setVisible(v == 2);
        satPanel.setVisible(v == 3);
        assistantPanel.setVisible(v == 4);
        astView.setToggleState(v == 4, juce::dontSendNotification);
        eqView.setToggleState(v == 1, juce::dontSendNotification);
        mbView.setToggleState(v == 0, juce::dontSendNotification);
        imgView.setToggleState(v == 2, juce::dontSendNotification);
        satView.setToggleState(v == 3, juce::dontSendNotification);
        spectrum.repaint();
    }

    void timerCallback() override
    {
        for (int b = 0; b < mst::numBands; ++b)
        {
            const float v = proc.multiband.takeReduction(b);
            ui.gr[b] = std::max(v, ui.gr[b] * 0.85f);
        }
        ui.limGr = std::max(proc.limiter.takeReduction(), ui.limGr * 0.85f);
        ui.corr += (proc.correlation.load() - ui.corr) * 0.3f;
        for (int c = 0; c < 2; ++c)
        {
            const float tp = juce::Decibels::gainToDecibels(proc.tpCur[c].exchange(0.f), -100.f);
            ui.tp[c] = std::max(tp, ui.tp[c] - 1.5f);
            ui.tpHold[c] = std::max(ui.tpHold[c], tp);
        }
        spectrum.update();
        loudness.tick();
        assistantPanel.tick();
        toolBar.tick();
        for (auto& s : strips) s->repaint();
        limiter.repaint();
    }

    struct LookScope
    {
        LookScope(juce::Component& c, Look& l) : comp(c) { comp.setLookAndFeel(&l); }
        ~LookScope() { comp.setLookAndFeel(nullptr); }
        juce::Component& comp;
    };

    MasteringEditor& owner;
    MasteringProcessor& proc;
    Look look;
    LookScope lookScope;
    UiState ui;
    SpectrumView spectrum;
    std::array<std::unique_ptr<BandStrip>, mst::numBands> strips;
    LimiterPanel limiter;
    LoudnessPanel loudness;
    juce::Label trimLabel;
    juce::Slider trimSlider;
    std::unique_ptr<APVTS::SliderAttachment> trimAttach;
    Toggle multiband, eqPower, imgPower, satPower;
    ImagerPanel imagerPanel;
    SatPanel satPanel;
    AssistantPanel assistantPanel;
    ToolBar toolBar;
    juce::TooltipWindow tooltips { &owner };
    std::array<std::unique_ptr<EqStrip>, mst::eqBands> eqStrips;
    juce::TextButton eqView, mbView, imgView, satView, astView;
};

MasteringEditor::MasteringEditor(MasteringProcessor& p) : AudioProcessorEditor(p), impl(std::make_unique<Impl>(*this, p))
{
    setSize(width, height);
}

MasteringEditor::~MasteringEditor() = default;

void MasteringEditor::paint(juce::Graphics& g)
{
    g.fillAll(bg);
    g.setColour(accent);
    g.setFont(font(20.f, true));
    g.drawText("MASTERING", 14, 8, 160, 30, juce::Justification::centredLeft);
}

void MasteringEditor::resized()
{
    auto r = getLocalBounds().reduced(12, 0);
    auto head = r.removeFromTop(48);
    head.removeFromLeft(176);
    auto tab = [&](juce::TextButton& view, juce::Button& power, int w)
    {
        view.setBounds(head.removeFromLeft(w).reduced(0, 12));
        power.setBounds(head.removeFromLeft(38).reduced(3, 12));
        head.removeFromLeft(6);
    };
    tab(impl->eqView, impl->eqPower, 40);
    tab(impl->mbView, impl->multiband, 84);
    tab(impl->imgView, impl->imgPower, 62);
    tab(impl->satView, impl->satPower, 80);
    impl->astView.setBounds(head.removeFromLeft(96).reduced(0, 12));
    impl->trimSlider.setBounds(head.removeFromRight(200).reduced(0, 14));
    impl->trimLabel.setBounds(head.removeFromRight(40).reduced(0, 14));
    impl->toolBar.setBounds(r.removeFromTop(28));
    r.removeFromTop(8);

    auto right = r.removeFromRight(260);
    r.removeFromRight(12);
    impl->limiter.setBounds(right.removeFromTop(250));
    right.removeFromTop(10);
    impl->loudness.setBounds(right.withTrimmedBottom(12));

    impl->spectrum.setBounds(r.removeFromTop(212));
    r.removeFromTop(8);
    r.removeFromBottom(12);
    const auto area = r;
    const int w = (r.getWidth() - 3 * 8) / 4;
    for (int b = 0; b < mst::numBands; ++b)
    {
        impl->strips[(size_t) b]->setBounds(r.removeFromLeft(w));
        r.removeFromLeft(8);
    }
    impl->imagerPanel.setBounds(area);
    impl->satPanel.setBounds(area);
    impl->assistantPanel.setBounds(area);
    r = area;
    const int ew = (r.getWidth() - 5 * 8) / mst::eqBands;
    for (int b = 0; b < mst::eqBands; ++b)
    {
        impl->eqStrips[(size_t) b]->setBounds(r.removeFromLeft(ew));
        r.removeFromLeft(8);
    }
}

void MasteringEditor::setView(int v) { impl->setView(v); }
