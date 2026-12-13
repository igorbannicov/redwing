#include "FxUi.h"

//==============================================================================
juce::AudioProcessor::BusesProperties FxPlugin::buses()
{
    auto b = BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true);
#ifdef DAW_FX_SIDECHAIN
    b = b.withInput ("Sidechain", juce::AudioChannelSet::mono(), true);
#endif
    return b;
}

FxPlugin::FxPlugin() : AudioProcessor (buses())
{
    fx = createEffect();
    for (const auto& def : fx->params)
    {
        params.push_back (new FxParam (def));
        addParameter (params.back());
    }
    values.resize (fx->params.size());
#ifdef DAW_FX_SIDECHAIN
    hasSidechain = true;
#endif
}

bool FxPlugin::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    const auto in = layouts.getMainInputChannelSet();
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo())
        return false;
    if (hasSidechain)
    {
        const auto sc = layouts.getChannelSet (true, 1);
        return sc.isDisabled() || sc == juce::AudioChannelSet::mono();
    }
    return true;
}

void FxPlugin::set (int index, float v)
{
    auto& p = param (index);
    p.beginChangeGesture();
    p.setValueNotifyingHost (p.def.toNormalised (p.def.snap (v)));
    p.endChangeGesture();
}

void FxPlugin::prepareToPlay (double sampleRate, int maxBlock)
{
    const auto block = std::max (maxBlock, 32);
    fx->prepare (sampleRate, block);
    if (fx->dualMono())
        dual.prepare (createEffect(), sampleRate, block);
    sidechainCopy.assign ((size_t) block, 0.0f);
    for (size_t i = 0; i < values.size(); ++i)
        values[i] = params[i]->units();
    fx->settle (values.data());
    setLatencySamples (fx->latency());
}

void FxPlugin::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const auto n = buffer.getNumSamples();
    auto inBus = getBusBuffer (buffer, true, 0);
    auto outBus = getBusBuffer (buffer, false, 0);
    if (outBus.getNumChannels() < 2)
        return;
    auto* left = outBus.getWritePointer (0);
    auto* right = outBus.getWritePointer (1);

    // The sidechain shares the buffer's channels with the output: copy it before the output is written
    fx->sidechain = nullptr;
    if (hasSidechain && getBusCount (true) > 1 && getBus (true, 1)->isEnabled() && n <= (int) sidechainCopy.size())
    {
        auto sc = getBusBuffer (buffer, true, 1);
        if (sc.getNumChannels() > 0)
        {
            std::copy (sc.getReadPointer (0), sc.getReadPointer (0) + n, sidechainCopy.begin());
            fx->sidechain = sidechainCopy.data();
        }
    }

    // The guitar: mono in, stereo out. A stereo input: an effect that supportsStereo() takes both channels, one that
    // dualMono() runs an instance per channel, any other takes the sum of the two (or one of them, by inputPick)
    for (size_t i = 0; i < values.size(); ++i)
        values[i] = params[i]->units();
    const auto inputs = inBus.getNumChannels();
    const auto twoInputs = inputs >= 2;
    fx->stereoInput = twoInputs && fx->supportsStereo();
    const auto dualMono = twoInputs && fx->dualMono() && dual.ready();
    if (twoInputs && ! fx->stereoInput && ! dualMono)
    {
        const auto pick = fx->inputPick (values.data());
        for (int i = 0; i < n; ++i)
        {
            const auto l = left[i], r = right[i];
            left[i] = pick == 0 ? l : pick == 1 ? r : 0.5f * (l + r);
        }
    }
    else if (inputs == 0)
        std::fill (left, left + n, 0.0f);

    double bpm = 0.0;
    if (auto* head = getPlayHead())
        if (auto position = head->getPosition())
            if (auto tempo = position->getBpm())
                bpm = *tempo;
    fx->tempo = bpm > 0.0 ? bpm : 120.0;
    if (dualMono)
        dual.process (*fx, left, right, n, values.data());
    else
        fx->process (left, right, n, values.data());
    if (fx->latency() != getLatencySamples())
        triggerAsyncUpdate();   // the host is told on the message thread
}

// The state is the effect's XML behind its length, as the iPlug2 versions saved it (presets and projects made with
// them load); plain XML is read too
void FxPlugin::getStateInformation (juce::MemoryBlock& dest)
{
    std::vector<float> v (params.size());
    for (size_t i = 0; i < v.size(); ++i)
        v[i] = params[i]->units();
    const auto xml = fx->saveState (v.data());
    const auto length = (int32_t) xml.size();
    dest.append (&length, 4);
    dest.append (xml.data(), xml.size());
}

void FxPlugin::setStateInformation (const void* data, int size)
{
    std::string state ((const char*) data, (size_t) std::max (0, size));
    int32_t length = 0;
    if (state.size() >= 4)
        std::memcpy (&length, state.data(), 4);
    const auto prefixed = length > 0 && 4 + (size_t) length <= state.size() && cx::contains (state.substr (4, 64), "<FxState");
    const auto xml = prefixed ? state.substr (4, (size_t) length) : state;
    fx->loadState (xml, [this] (int i, float v) { params[(size_t) i]->setValueNotifyingHost (params[(size_t) i]->def.toNormalised (v)); });
}

juce::AudioProcessorEditor* FxPlugin::createEditor() { return new FxEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FxPlugin(); }

//==============================================================================
// The first control: the background, the header, and whatever the plugin paints under its controls
class FxBackground : public CControl
{
public:
    FxBackground() { SetIgnoreMouse (true); }

    void Draw (Canvas& g) override
    {
        Soft::fillGradient (g, mRECT, 0.0f, Soft::bodyTop, Soft::bodyBottom);
        if (! title.empty())
        {
            // A bar on top with the name; a line of the effect's colour under it
            const Rect bar (mRECT.L, mRECT.T, mRECT.R, header.bottom() + 10.0f);
            Soft::fillGradient (g, bar, 0.0f, Soft::frameTop, Soft::frameBottom);
            g.FillRect (Hud::alpha (accent, 0.9f), Rect (bar.L, bar.B, bar.R, bar.B + 2.0f));
            static const auto load = [] (const char* name)
            {
                const auto* f = Embedded::find (Embedded::ui, name);
                return f != nullptr ? juce::ImageFileFormat::loadFrom (f->data, f->size) : juce::Image();
            };
            static const juce::Image light = load ("mark-light.png"), plate = load ("mark-dark.png");
            const float markSize = bar.H() - 8.0f;
            g.graphics().drawImage (DarkMode::active() ? plate : light, juce::Rectangle<float> (header.x, bar.T + 4.0f, markSize, markSize), juce::RectanglePlacement::stretchToFit);
            auto nameArea = header.r();
            nameArea.L += markSize + 12.0f;
            Hud::spacedRaw (g, Hud::font (header.h * 0.62f, true, Soft::ink, Align::Near), title, nameArea, 0.14f);
            Hud::spacedText (g, Hud::font (11.0f, false, Soft::inkDim, Align::Far, VAlign::Bottom), code, header.r(), 0.2f);
        }
        for (auto& f : painters)
            f (g);
    }

    std::string title, code;
    Color accent = Hud::orange;
    Box header;
    std::vector<std::function<void (Canvas&)>> painters;
};

FxEditor::FxEditor (FxPlugin& p) : AudioProcessorEditor (p), plug (p)
{
    setWantsKeyboardFocus (true);   // keys reach a plugin window only through the component that has the focus
    setSize (FX_WIDTH, FX_HEIGHT);
    FxUi ui (*this);
    buildUi (ui);
    startTimerHz (30);
}

FxUi::FxUi (FxEditor& e) : plug (e.plug), editor (e), fx (*e.plug.fx)
{
    background = &add (new FxBackground(), bounds());
}

void FxUi::paint (std::function<void (Canvas&)> f)
{
    background->painters.push_back (std::move (f));
}

void FxUi::header (const Box& area, std::string t, std::string c)
{
    background->title = std::move (t);
    background->code = std::move (c);
    background->header = area;
    accent = Soft::accentFor (background->title);
    background->accent = accent;
}

ParamHooks FxUi::hooks (int param, double resetValue)
{
    const auto& def = fx.params[(size_t) param];
    ParamHooks h;
    auto* p = &plug;
    h.norm = [p, param] { return (double) p->param (param).getValue(); };
    h.begin = [p, param] { p->beginGesture (param); };
    h.end = [p, param] { p->endGesture (param); };
    h.change = [p, param, def] (double n) { p->changeDuringGesture (param, def.toNormalised (def.fromNormalised ((float) n))); };
    h.text = [def] (double n)
    {
        const auto v = def.fromNormalised ((float) n);
        return def.text (v) + (def.unit.empty() ? std::string() : " " + def.unit);
    };
    if (def.kind != ParamDef::boolean)
        h.valueAt = [def] (double n)
        {
            const auto prop = def.skew == 1.0f || n <= 0.0 ? n : std::exp (std::log (n) / def.skew);
            return def.min + (def.max - def.min) * prop;
        };
    if (def.kind != ParamDef::boolean && def.labels.empty())
        h.fromText = [def] (const std::string& s, double& n)
        {
            float v = 0.0f;
            if (! def.parse (s, v))
                return false;
            n = def.toNormalised (v);
            return true;
        };
    h.resetNorm = def.toNormalised ((float) resetValue);
    h.zeroToTen = def.min == 0.0f && def.max == 10.0f;
    if (def.min < 0.0f && def.max > 0.0f)
        h.zeroNorm = def.toNormalised (0.0f);
    return h;
}

Knob& FxUi::knob (int param, std::string label, const Box& r, double resetValue)
{
    auto& k = add (new Knob (hooks (param, resetValue)), r);
    k.label = std::move (label);
    k.colour = accent;
    k.tick = k.ink = Hud::rgb (0xff4a566c);
    k.valueInk = Soft::inkDim;
    return k;
}

Fader& FxUi::fader (int param, const Box& r, double resetValue)
{
    auto& f = add (new Fader (hooks (param, resetValue)), r);
    f.colour = accent;
    return f;
}

PowerButton& FxUi::power (int param, const Box& r, std::string caption)
{
    auto* p = &plug;
    auto& b = add (new PowerButton ([p, param] { return p->value (param) >= 0.5f; },
                                    [p, param] (bool on) { p->set (param, on ? 1.0f : 0.0f); }, std::move (caption)), r);
    b.colour = accent;
    return b;
}

ScopeView& FxUi::scope (const Box& r)
{
    return add (new ScopeView (fx.scope), r);
}

std::string FxUi::valueText (int param) const
{
    const auto& def = fx.params[(size_t) param];
    return def.text (plug.value (param)) + (def.unit.empty() ? std::string() : " " + def.unit);
}
