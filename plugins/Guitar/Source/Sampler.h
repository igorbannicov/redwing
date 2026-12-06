#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

// The sampler: loads one guitar of the Karoryfer "Black And Green Guitars" library and plays it.
// Library layout (CC0): <root>/Samples/<green|black>/<ord|stac|hammer|rel>/<name>_<note>[_<p|mf|f>]_rr<n>.wav, mono, one sample
// per semitone from MIDI 40 (e3) to 86 (d7), notes spelled e3, ab3, bb4, ...
namespace dg
{
enum Kind { sustain, staccato, hammer, release, numKinds };

constexpr int lowKey = 40, highKey = 86, numKeys = highKey - lowKey + 1;
constexpr int numLayers = 3;   // p (velocity 1-42), mf (43-84), f (85-127); the other kinds have one layer

struct Sample
{
    std::vector<int16_t> data;
    double rate = 44100.0;
};

struct Bank
{
    std::vector<Sample> slot[numKinds][numKeys][numLayers];   // the round-robins of one key and layer

    int count() const
    {
        int n = 0;
        for (auto& k : slot)
            for (auto& key : k)
                for (auto& layer : key)
                    n += (int) layer.size();
        return n;
    }
};

inline const char* guitarFolder (int guitar) { return guitar == 0 ? "green" : "black"; }

inline juce::File sampleRoot (const juce::File& root, int guitar) { return root.getChildFile ("Samples").getChildFile (guitarFolder (guitar)); }

inline bool rootIsValid (const juce::File& root) { return sampleRoot (root, 0).getChildFile ("ord").isDirectory(); }

// "ab3" -> 44, "e3" -> 40. Returns -1 if it is not a note name.
inline int noteFromName (const juce::String& s)
{
    if (s.length() < 2)
        return -1;
    const int letter = juce::String ("cdefgab").indexOfChar (s[0]);
    if (letter < 0)
        return -1;
    static constexpr int pitchClass[] = { 0, 2, 4, 5, 7, 9, 11 };
    int i = 1, accidental = 0;
    if (s.length() > 2 && (s[1] == 'b' || s[1] == '#'))
        accidental = s[i++] == 'b' ? -1 : 1;
    if (! s.substring (i).containsOnly ("0123456789"))
        return -1;
    return s.substring (i).getIntValue() * 12 + pitchClass[letter] + accidental;
}

// Reads one guitar. Runs on a background thread; stops early (returns null) when cancelled.
inline std::shared_ptr<Bank> loadBank (const juce::File& root, int guitar, const std::atomic<bool>& cancel, std::atomic<float>* progress = nullptr)
{
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();

    struct Dir { const char* name; Kind kind; };
    static constexpr Dir dirs[] = { { "ord", sustain }, { "stac", staccato }, { "hammer", hammer }, { "rel", release } };

    juce::Array<juce::File> files;
    for (auto& d : dirs)
        files.addArray (sampleRoot (root, guitar).getChildFile (d.name).findChildFiles (juce::File::findFiles, false, "*.wav"));

    auto bank = std::make_shared<Bank>();
    int done = 0;
    for (auto& d : dirs)
        for (auto& f : sampleRoot (root, guitar).getChildFile (d.name).findChildFiles (juce::File::findFiles, false, "*.wav"))
        {
            if (cancel.load())
                return nullptr;

            // twang_e3_mf_rr1 / staccato_e3_rr1
            auto parts = juce::StringArray::fromTokens (f.getFileNameWithoutExtension(), "_", "");
            const int key = parts.size() >= 3 ? noteFromName (parts[1]) : -1;
            int layer = 0;
            if (d.kind == sustain && parts.size() >= 4)
                layer = parts[2] == "p" ? 0 : parts[2] == "mf" ? 1 : 2;
            if (key >= lowKey && key <= highKey)
                if (std::unique_ptr<juce::AudioFormatReader> reader { formats.createReaderFor (f) })
                {
                    const int n = (int) reader->lengthInSamples;
                    juce::AudioBuffer<float> buf (1, n);
                    reader->read (&buf, 0, n, 0, true, false);
                    Sample s;
                    s.rate = reader->sampleRate;
                    s.data.resize ((size_t) n);
                    for (int i = 0; i < n; ++i)
                        s.data[(size_t) i] = (int16_t) juce::roundToInt (juce::jlimit (-1.0f, 1.0f, buf.getSample (0, i)) * 32767.0f);
                    bank->slot[d.kind][key - lowKey][layer].push_back (std::move (s));
                }
            if (progress != nullptr)
                progress->store ((float) ++done / (float) files.size());
        }
    return bank;
}

class Engine
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        allOff();
    }

    // The bank must outlive its use here: the owner swaps it only through this call
    void setBank (const Bank* b)
    {
        allOff();
        bank = b;
        for (auto& c : counter)
            for (auto& n : c)
                n = 0;
    }

    void allOff()
    {
        for (auto& v : voices)
            v.active = false;
        held.fill (false);
    }

    void setOptions (int art, bool legatoHammer, float noise)
    {
        articulation = art;
        legato = legatoHammer;
        noiseGain = noise;
    }

    void pitchBend (float semitones) { bendTarget = semitones; }

    void noteOn (int note, int vel)
    {
        if (bank == nullptr || note < 0 || note > 127)
            return;

        Kind kind = (Kind) articulation;
        if (kind == sustain && legato)
            for (int h = note - 1; h >= std::max (0, note - 5); --h)
                if (held[(size_t) h])
                {
                    kind = hammer;
                    fade (h, 0.03);   // the same string: the lower note stops
                    break;
                }

        if (kind != sustain && bank->slot[kind][(size_t) (std::clamp (note, lowKey, highKey) - lowKey)][0].empty())
            kind = sustain;   // the Hofner has no hammer-on samples

        fade (note, 0.015);   // retriggering the same note cuts the old one

        const float v = (float) vel / 127.0f;
        int layer = 0;
        float gain;
        if (kind == sustain)
        {
            layer = vel <= 42 ? 0 : vel <= 84 ? 1 : 2;
            const int lo = layer == 0 ? 1 : layer == 1 ? 43 : 85, hi = layer == 0 ? 42 : layer == 1 ? 84 : 127;
            gain = 0.7f + 0.3f * (float) (vel - lo) / (float) (hi - lo);
        }
        else
            gain = 0.35f + 0.65f * std::pow (v, 0.7f);

        if (start (kind, note, layer, gain, note))
            held[(size_t) note] = true;
    }

    void noteOff (int note)
    {
        if (note < 0 || note > 127)
            return;
        held[(size_t) note] = false;
        for (auto& v : voices)
            if (v.active && v.note == note && ! v.releasing)
            {
                v.releasing = true;
                v.relStep = (float) (1.0 / (0.25 * sr));
                // the string noise of a lifted finger, quieter the longer the note was held (the library's rt_decay of 5 dB/s)
                const double heldSec = (double) v.age / sr;
                if ((v.kind == sustain || v.kind == hammer) && heldSec > 0.05 && noiseGain > 0.0f)
                    start (release, note, 0, 0.5f * noiseGain * (float) std::pow (10.0, -5.0 * heldSec / 20.0), -1);
            }
    }

    // Adds n mono samples to out
    void render (float* out, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            bend += (bendTarget - bend) * 0.01f;
            const double ratio = std::exp2 ((double) bend / 12.0);
            float sum = 0.0f;
            for (auto& v : voices)
                if (v.active)
                    sum += v.next (ratio);
            out[i] += sum;
        }
    }

private:
    struct Voice
    {
        const Sample* s = nullptr;
        double pos = 0.0, inc = 1.0;
        float gain = 0.0f, attack = 0.0f, rel = 1.0f, relStep = 0.0f;
        bool active = false, releasing = false;
        int note = -1;
        Kind kind = sustain;
        int64_t age = 0;
        float attackStep = 0.0f;

        float next (double bendRatio)
        {
            const auto n = (int64_t) s->data.size();
            const auto i = (int64_t) pos;
            if (i >= n - 1)
            {
                active = false;
                return 0.0f;
            }
            const float f = (float) (pos - (double) i);
            const float x = ((float) s->data[(size_t) i] * (1.0f - f) + (float) s->data[(size_t) i + 1] * f) * (1.0f / 32768.0f);
            pos += inc * bendRatio;
            ++age;
            attack = std::min (1.0f, attack + attackStep);
            if (releasing)
            {
                rel -= relStep;
                if (rel <= 0.0f)
                {
                    active = false;
                    return 0.0f;
                }
            }
            return x * gain * attack * rel;
        }
    };

    bool start (Kind kind, int note, int layer, float gain, int voiceNote)
    {
        const int key = std::clamp (note, lowKey, highKey) - lowKey;
        if (kind == release)
            layer = 0;
        auto& rrs = bank->slot[kind][key][layer];
        if (rrs.empty())
            return false;

        auto& c = counter[kind][(size_t) key];
        const Sample& s = rrs[(size_t) (c++ % (int) rrs.size())];

        Voice* slot = nullptr;
        for (auto& v : voices)
            if (! v.active)
            {
                slot = &v;
                break;
            }
        if (slot == nullptr)   // steal the oldest
            slot = &*std::max_element (voices.begin(), voices.end(), [] (auto& a, auto& b) { return a.age < b.age; });

        const int sampleKey = std::clamp (note, lowKey, highKey);
        *slot = Voice();
        slot->s = &s;
        slot->inc = std::exp2 ((double) (note - sampleKey) / 12.0) * s.rate / sr;
        slot->gain = gain;
        slot->kind = kind;
        slot->note = voiceNote;
        slot->attackStep = (float) (1.0 / (0.004 * sr));
        slot->active = true;
        return true;
    }

    // Fast fade of every sounding voice of a note
    void fade (int note, double seconds)
    {
        for (auto& v : voices)
            if (v.active && v.note == note && ! v.releasing)
            {
                v.releasing = true;
                v.relStep = (float) (1.0 / (seconds * sr));
            }
    }

    double sr = 44100.0;
    const Bank* bank = nullptr;
    std::array<Voice, 32> voices;
    std::array<bool, 128> held {};
    std::array<std::array<int, numKeys>, numKinds> counter {};
    int articulation = 0;
    bool legato = true;
    float noiseGain = 0.6f;
    float bend = 0.0f, bendTarget = 0.0f;
};
}
