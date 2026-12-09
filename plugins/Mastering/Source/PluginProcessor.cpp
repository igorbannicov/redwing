#include "PluginProcessor.h"
#include "Ui/Editor.h"

MasteringProcessor::MasteringProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, &undoManager, "MasteringState", mst::createLayout())
{
}

void MasteringProcessor::prepareToPlay(double sampleRate, int maxBlock)
{
    sr = sampleRate;
    capturing.store(false);
    capL.assign((size_t) (captureSeconds * sampleRate), 0.f);
    capR.assign(capL.size(), 0.f);
    capLen.store(0);
    inLoud.prepare(sr);
    outLoud.prepare(sr);
    eq.prepare(sr);
    multiband.prepare(sr, maxBlock);
    imager.prepare(sr, maxBlock);
    saturator.prepare(sr, maxBlock);
    limiter.prepare(sr);
    corrLR = corrLL = corrRR = 0;
    outTp[0].reset();
    outTp[1].reset();
    trimSm.reset(sr, 0.02);
    limGainSm.reset(sr, 0.02);
    trimSm.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(param(mst::id::trim)));
    limGainSm.setCurrentAndTargetValue(juce::Decibels::decibelsToGain(param(mst::id::limGain)));
    setLatencySamples(limiter.latency() + saturator.latency());
    chunkSize = std::max(maxBlock, 1);
    monitor.prepare(sr, chunkSize, getLatencySamples());
    if (reference.loaded() && reference.sampleRate() != sr)
        reference.load(reference.getFile(), sr);
}

bool MasteringProcessor::isBusesLayoutSupported(const BusesLayout& l) const
{
    return l.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void MasteringProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    if (buffer.getNumChannels() < 2)
        return;

    float* l = buffer.getWritePointer(0);
    float* r = buffer.getWritePointer(1);
    for (int start = 0; start < buffer.getNumSamples(); start += chunkSize)
        processChunk(l + start, r + start, std::min(chunkSize, buffer.getNumSamples() - start));
}

void MasteringProcessor::processChunk(float* l, float* r, int n)
{
    if (resetFlag.exchange(false))
    {
        inLoud.reset();
        outLoud.reset();
    }

    trimSm.setTargetValue(juce::Decibels::decibelsToGain(param(mst::id::trim)));
    for (int i = 0; i < n; ++i)
    {
        const float g = trimSm.getNextValue();
        l[i] *= g;
        r[i] *= g;
    }
    inLoud.process(l, r, n);

    // recording starts with the first sound, so the assistant can be armed before play is pressed
    if (capturing.load(std::memory_order_relaxed)
        && (capLen.load(std::memory_order_relaxed) > 0
            || std::any_of(l, l + n, [](float v) { return std::abs(v) > 0.003f; })
            || std::any_of(r, r + n, [](float v) { return std::abs(v) > 0.003f; })))
    {
        const int len = capLen.load(std::memory_order_relaxed), m = std::min(n, (int) capL.size() - len);
        std::copy(l, l + m, capL.begin() + len);
        std::copy(r, r + m, capR.begin() + len);
        capLen.store(len + m, std::memory_order_release);
        if (len + m >= (int) capL.size()) capturing.store(false);
    }

    monitor.feed(l, r, n, param(mst::id::mbOn) > 0.5f, param(mst::id::xo1), param(mst::id::xo2), param(mst::id::xo3),
                 param(mst::id::imgOn) > 0.5f, param(mst::id::imgX1), param(mst::id::imgX2));

    if (param(mst::id::eqOn) > 0.5f)
    {
        std::array<mst::EqBandParams, mst::eqBands> ep;
        for (int b = 0; b < mst::eqBands; ++b)
            ep[(size_t) b] = { b == 0 || b == mst::eqBands - 1 ? juce::roundToInt(eqParam(b, "Type")) : 0, eqParam(b, "On") > 0.5f,
                               eqParam(b, "Freq"), eqParam(b, "Gain"), eqParam(b, "Q"), juce::roundToInt(eqParam(b, "Place")) };
        eq.process(l, r, n, ep);
    }

    if (param(mst::id::mbOn) > 0.5f)
    {
        multiband.setCrossovers(param(mst::id::xo1), param(mst::id::xo2), param(mst::id::xo3));
        std::array<mst::BandParams, mst::numBands> bp;
        std::array<bool, mst::numBands> solo {};
        for (int b = 0; b < mst::numBands; ++b)
        {
            bp[(size_t) b] = { bandParam(b, "Thr"), bandParam(b, "Rat"), bandParam(b, "Att"), bandParam(b, "Rel"),
                               bandParam(b, "Gain"), bandParam(b, "Byp") > 0.5f };
            solo[(size_t) b] = bandParam(b, "Solo") > 0.5f;
        }
        multiband.process(l, r, n, bp, solo);
    }

    if (param(mst::id::imgOn) > 0.5f)
        imager.process(l, r, n, param(mst::id::imgX1), param(mst::id::imgX2),
                       { param(mst::id::imgW1), param(mst::id::imgW2), param(mst::id::imgW3) });

    // the limiter's Gain sits in front of the saturator, so the saturator sees the pushed level and takes the sharpest
    // peaks off before the limiter has to
    const bool limOn = param(mst::id::limOn) > 0.5f;
    limiter.setEnabled(limOn);
    limiter.setParams(param(mst::id::limCeil), param(mst::id::limRel));
    limGainSm.setTargetValue(limOn ? juce::Decibels::decibelsToGain(param(mst::id::limGain)) : 1.f);
    for (int i = 0; i < n; ++i)
    {
        const float g = limGainSm.getNextValue();
        l[i] *= g;
        r[i] *= g;
    }

    saturator.process(l, r, n, param(mst::id::satOn) > 0.5f, param(mst::id::satDrive), param(mst::id::satMix));

    {
        double lr = 0, ll = 0, rr = 0;
        for (int i = 0; i < n; ++i) { lr += (double) l[i] * r[i]; ll += (double) l[i] * l[i]; rr += (double) r[i] * r[i]; }
        const double k = std::pow(0.5, n / (0.3 * sr));   // about 300 ms memory
        corrLR = corrLR * k + lr;
        corrLL = corrLL * k + ll;
        corrRR = corrRR * k + rr;
        const double d = std::sqrt(corrLL * corrRR);
        correlation.store(d > 1e-12 ? (float) (corrLR / d) : 1.f, std::memory_order_relaxed);
    }

    limiter.process(l, r, n);

    monitor.measure(l, r, n);
    if (const int d = juce::roundToInt(param(mst::id::dither)); d > 0)
        dither.process(l, r, n, d == 1 ? 16 : 24);

    outLoud.process(l, r, n);

    float pk[2] = { 0.f, 0.f };
    int w = specPos.load(std::memory_order_relaxed);
    for (int i = 0; i < n; ++i)
    {
        pk[0] = std::max(pk[0], outTp[0].push(l[i]));
        pk[1] = std::max(pk[1], outTp[1].push(r[i]));
        specRing[(size_t) (w++ & (specSize - 1))] = 0.5f * (l[i] + r[i]);
    }
    specPos.store(w & (specSize - 1), std::memory_order_release);
    for (int c = 0; c < 2; ++c)
        tpCur[c].store(std::max(tpCur[c].load(std::memory_order_relaxed), pk[c]), std::memory_order_relaxed);

    // the meters and the spectrum above always show the master; what follows only changes what is heard
    if (isNonRealtime())
        return;
    const bool matched = monMatch.load();
    if (monRef.load())
        reference.play(l, r, n, matched || monBypass.load() ? monitor.inputLufs() : monitor.masterLufs());
    else if (monBypass.load())
        monitor.bypass(l, r, n);
    else if (monDelta.load())
        monitor.delta(l, r, n, limGainSm.getCurrentValue());
    else if (matched)
        monitor.match(l, r, n);
}

bool MasteringProcessor::loadReference(const juce::File& f) { return reference.load(f, sr); }

void MasteringProcessor::newUndoStep()
{
    apvts.copyState();   // writes pending parameter changes into the tree, so they stay in the step they belong to
    undoManager.beginNewTransaction();
}

void MasteringProcessor::undo()
{
    newUndoStep();
    undoManager.undo();
}

void MasteringProcessor::redo()
{
    apvts.copyState();
    undoManager.redo();
}

void MasteringProcessor::setValues(const std::vector<std::pair<juce::String, float>>& normalised)
{
    newUndoStep();
    for (auto& v : normalised)
        if (auto* prm = apvts.getParameter(v.first))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost(v.second);
            prm->endChangeGesture();
        }
    newUndoStep();
}

void MasteringProcessor::setAssistantAmount(float amount)
{
    assistantAmount = amount;
    for (auto& [id, full] : assistantValues)
    {
        float v;
        if (id.endsWith("Gain") && id != mst::id::limGain) v = full * amount;
        else if (id.endsWith("Rat")) v = 1.f + (full - 1.f) * amount;
        else if (id.startsWith("imgW")) v = 100.f + (full - 100.f) * amount;
        else if (id == mst::id::satMix) v = full * amount;
        else if (id.endsWith("Type")) v = amount > 0.f ? full : 0.f;   // a cut filter cannot be applied partly
        else continue;
        if (auto* prm = apvts.getParameter(id))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost(prm->convertTo0to1(v));
            prm->endChangeGesture();
        }
    }
}

std::vector<float> MasteringProcessor::snapshot() const
{
    std::vector<float> v;
    for (auto* p : getParameters())
        v.push_back(p->getValue());
    return v;
}

void MasteringProcessor::switchSlot(int to)
{
    if (to == slot)
        return;
    const auto current = snapshot();
    const auto& params = getParameters();
    if ((int) otherSlot.size() == params.size())
        for (int i = 0; i < params.size(); ++i)
        {
            params[i]->beginChangeGesture();
            params[i]->setValueNotifyingHost(otherSlot[(size_t) i]);
            params[i]->endChangeGesture();
        }
    otherSlot = current;
    slot = to;
    apvts.copyState();
    undoManager.clearUndoHistory();
}

void MasteringProcessor::copyCapture(std::vector<float>& l, std::vector<float>& r) const
{
    const auto len = (size_t) capLen.load(std::memory_order_acquire);
    l.assign(capL.begin(), capL.begin() + (long) len);
    r.assign(capR.begin(), capR.begin() + (long) len);
}

void MasteringProcessor::copySpectrumInput(float* dest, int count) const
{
    const int end = specPos.load(std::memory_order_acquire);
    for (int i = 0; i < count; ++i)
        dest[i] = specRing[(size_t) ((end - count + i) & (specSize - 1))];
}

juce::AudioProcessorEditor* MasteringProcessor::createEditor() { return new MasteringEditor(*this); }

void MasteringProcessor::getStateInformation(juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
    {
        auto* extra = xml->createNewChildElement("Extra");
        juce::StringArray values;
        for (float v : otherSlot)
            values.add(juce::String(v, 7));
        extra->setAttribute("slot", slot);
        extra->setAttribute("other", values.joinIntoString(" "));
        extra->setAttribute("reference", reference.getFile().getFullPathName());
        copyXmlToBinary(*xml, dest);
    }
}

void MasteringProcessor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size))
        if (xml->hasTagName(apvts.state.getType()))
        {
            otherSlot.clear();
            slot = 0;
            if (auto* extra = xml->getChildByName("Extra"))
            {
                slot = extra->getIntAttribute("slot");
                for (auto& v : juce::StringArray::fromTokens(extra->getStringAttribute("other"), " ", ""))
                    otherSlot.push_back(v.getFloatValue());
                const auto path = extra->getStringAttribute("reference");
                if (juce::File::isAbsolutePath(path) && ! juce::File(path).getFullPathName().replaceCharacter('/', '\\').startsWith("\\\\") && juce::File(path).existsAsFile())   // a saved state never reaches for a network share (checked after the path is normalised)
                    loadReference(juce::File(path));
                xml->removeChildElement(extra, true);
            }
            apvts.replaceState(juce::ValueTree::fromXml(*xml));
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MasteringProcessor(); }
