#include "AudioToMidi.h"
#include <onnxruntime_cxx_api.h>
#include <algorithm>
#include <cmath>

namespace daw
{
namespace
{
constexpr int modelRate = 22050, fftHop = 256, windowSamples = 2 * modelRate - fftHop;   // 43844
constexpr int overlapFrames = 30, overlapSamples = overlapFrames * fftHop, hopSamples = windowSamples - overlapSamples;
constexpr int windowFrames = 172, bins = 88, midiOffset = 21;
constexpr int keepFrames = windowFrames - overlapFrames;   // frames kept of every window
constexpr float onsetThreshold = 0.5f, frameThreshold = 0.3f;
constexpr int minNoteFrames = 11, energyTolerance = 11;

struct Posteriorgram
{
    int frames = 0;
    std::vector<float> note, onset;   // frames x bins
    float& n (int t, int b) { return note[(size_t) t * bins + b]; }
    float& o (int t, int b) { return onset[(size_t) t * bins + b]; }
};

struct RawNote
{
    int start, end, bin;
    float amplitude;
};

// Basic Pitch's own way of turning the model output into notes (note_creation.output_to_notes_polyphonic)
std::vector<RawNote> findNotes (Posteriorgram& p)
{
    const int n = p.frames;
    std::vector<RawNote> notes;
    if (n < 3)
        return notes;

    // onsets inferred from rises of the frame energy, so that notes the onset head missed still start somewhere
    {
        std::vector<float> diff ((size_t) n * bins, 0.0f);
        float maxDiff = 0.0f, maxOnset = 0.0f;
        for (int t = 0; t < n; ++t)
            for (int b = 0; b < bins; ++b)
            {
                float d = 1.0e9f;
                for (int k = 1; k <= 2; ++k)
                    d = std::min (d, p.n (t, b) - (t - k >= 0 ? p.n (t - k, b) : 0.0f));
                d = t < 2 ? 0.0f : std::max (0.0f, d);
                diff[(size_t) t * bins + b] = d;
                maxDiff = std::max (maxDiff, d);
                maxOnset = std::max (maxOnset, p.o (t, b));
            }
        if (maxDiff > 0.0f)
            for (size_t i = 0; i < diff.size(); ++i)
                p.onset[i] = std::max (p.onset[i], maxOnset * diff[i] / maxDiff);
    }

    std::vector<float> remaining = p.note;
    auto rem = [&] (int t, int b) -> float& { return remaining[(size_t) t * bins + b]; };
    auto zeroAround = [&] (int t, int b)
    {
        rem (t, b) = 0.0f;
        if (b < bins - 1) rem (t, b + 1) = 0.0f;
        if (b > 0) rem (t, b - 1) = 0.0f;
    };
    auto meanNote = [&] (int a, int z, int b)
    {
        double s = 0.0;
        for (int t = a; t < z; ++t)
            s += p.n (t, b);
        return (float) (s / std::max (1, z - a));
    };

    // peaks of the onsets (strict local maxima in time), latest first
    std::vector<std::pair<int, int>> peaks;
    for (int t = 1; t < n - 1; ++t)
        for (int b = 0; b < bins; ++b)
        {
            const float v = p.o (t, b);
            if (v > p.o (t - 1, b) && v > p.o (t + 1, b) && v >= onsetThreshold)
                peaks.push_back ({ t, b });
        }
    std::sort (peaks.begin(), peaks.end(), [] (auto& a, auto& b) { return a.first > b.first; });

    for (auto [start, bin] : peaks)
    {
        if (start >= n - 1)
            continue;
        int i = start + 1, k = 0;
        while (i < n - 1 && k < energyTolerance)
        {
            k = rem (i, bin) < frameThreshold ? k + 1 : 0;
            ++i;
        }
        i -= k;
        if (i - start <= minNoteFrames)
            continue;
        for (int t = start; t < i; ++t)
            zeroAround (t, bin);
        notes.push_back ({ start, i, bin, meanNote (start, i, bin) });
    }

    // the "melodia trick": long notes without a clear onset, from the energy that is left
    for (;;)
    {
        float best = frameThreshold;
        int bt = -1, bb = -1;
        for (int t = 0; t < n; ++t)
            for (int b = 0; b < bins; ++b)
                if (rem (t, b) > best)
                {
                    best = rem (t, b);
                    bt = t;
                    bb = b;
                }
        if (bt < 0)
            break;
        rem (bt, bb) = 0.0f;

        int i = bt + 1, k = 0;
        while (i < n - 1 && k < energyTolerance)
        {
            k = rem (i, bb) < frameThreshold ? k + 1 : 0;
            zeroAround (i, bb);
            ++i;
        }
        const int end = i - 1 - k;

        i = bt - 1;
        k = 0;
        while (i > 0 && k < energyTolerance)
        {
            k = rem (i, bb) < frameThreshold ? k + 1 : 0;
            zeroAround (i, bb);
            --i;
        }
        const int start = i + 1 + k;
        if (end - start <= minNoteFrames)
            continue;
        notes.push_back ({ start, end, bb, meanNote (start, end, bb) });
    }
    return notes;
}

// Seconds of a kept frame: window w holds frames [w * keepFrames, ...), and a window starts hopSamples after the one before
double frameTime (int frame)
{
    const int w = frame / keepFrames, j = frame % keepFrames;
    return ((double) w * hopSamples + (double) j * fftHop) / modelRate;
}
}

std::vector<DetectedNote> audioToMidi (const juce::AudioBuffer<float>& source, int startSample, int numSamples, double sampleRate,
                                       juce::String& error, const std::function<bool (float)>& progress)
{
    std::vector<DetectedNote> result;
    const auto modelFile = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getSiblingFile ("models").getChildFile ("basic-pitch.onnx");
    if (! modelFile.existsAsFile())
    {
        error = TRANS ("The model file is missing: ") + modelFile.getFullPathName();
        return result;
    }
    if (sampleRate <= 0.0 || numSamples < (int) (sampleRate * 0.2))
    {
        error = TRANS ("The clip is too short");
        return result;
    }

    // mono, at the rate the model wants, with half an overlap of silence in front
    const int ch = source.getNumChannels();
    std::vector<float> mono ((size_t) numSamples, 0.0f);
    for (int c = 0; c < ch; ++c)
    {
        auto* in = source.getReadPointer (c, startSample);
        for (int i = 0; i < numSamples; ++i)
            mono[(size_t) i] += in[i] / (float) ch;
    }
    const int length = (int) ((double) numSamples * modelRate / sampleRate);
    std::vector<float> audio ((size_t) overlapSamples / 2 + (size_t) length, 0.0f);
    {
        juce::LagrangeInterpolator resampler;
        resampler.process (sampleRate / modelRate, mono.data(), audio.data() + overlapSamples / 2, length);
    }

    try
    {
        Ort::Env env (ORT_LOGGING_LEVEL_ERROR, "redwing");
        Ort::SessionOptions options;
        options.SetIntraOpNumThreads (4);
#if JUCE_WINDOWS
        Ort::Session session (env, modelFile.getFullPathName().toWideCharPointer(), options);
#else
        Ort::Session session (env, modelFile.getFullPathName().toRawUTF8(), options);
#endif

        auto inName = session.GetInputNameAllocated (0, Ort::AllocatorWithDefaultOptions());
        // the model lists its outputs as :2 (onset), :1 (note) and :0 (contour)
        std::vector<Ort::AllocatedStringPtr> outNames;
        for (size_t i = 0; i < session.GetOutputCount(); ++i)
            outNames.push_back (session.GetOutputNameAllocated (i, Ort::AllocatorWithDefaultOptions()));
        int noteOut = -1, onsetOut = -1;
        for (size_t i = 0; i < outNames.size(); ++i)
        {
            const juce::String name (outNames[i].get());
            if (name.endsWith (":1")) noteOut = (int) i;
            if (name.endsWith (":2")) onsetOut = (int) i;
        }
        if (noteOut < 0 || onsetOut < 0)
        {
            error = TRANS ("This is not the Basic Pitch model");
            return result;
        }
        const char* inNames[] { inName.get() };
        std::vector<const char*> outList;
        for (auto& n : outNames)
            outList.push_back (n.get());

        Posteriorgram post;
        const int windows = (int) ((audio.size() + hopSamples - 1) / hopSamples);
        auto memory = Ort::MemoryInfo::CreateCpu (OrtArenaAllocator, OrtMemTypeDefault);
        std::vector<float> window ((size_t) windowSamples);
        for (int w = 0; w < windows; ++w)
        {
            if (progress && ! progress ((float) w / (float) windows))
            {
                error = TRANS ("Stopped");
                return {};
            }
            std::fill (window.begin(), window.end(), 0.0f);
            const size_t from = (size_t) w * hopSamples;
            const size_t count = std::min ((size_t) windowSamples, audio.size() - from);
            std::copy_n (audio.begin() + (long long) from, count, window.begin());

            const int64_t shape[] { 1, windowSamples, 1 };
            auto input = Ort::Value::CreateTensor<float> (memory, window.data(), window.size(), shape, 3);
            auto out = session.Run (Ort::RunOptions { nullptr }, inNames, &input, 1, outList.data(), outList.size());

            const float* note = out[(size_t) noteOut].GetTensorData<float>();
            const float* onset = out[(size_t) onsetOut].GetTensorData<float>();
            for (int t = overlapFrames / 2; t < windowFrames - overlapFrames / 2; ++t)
            {
                post.note.insert (post.note.end(), note + (size_t) t * bins, note + (size_t) (t + 1) * bins);
                post.onset.insert (post.onset.end(), onset + (size_t) t * bins, onset + (size_t) (t + 1) * bins);
            }
        }
        post.frames = (int) (post.note.size() / bins);
        post.frames = std::min (post.frames, (int) std::floor ((double) length / fftHop));

        for (auto& n : findNotes (post))
        {
            DetectedNote d;
            d.start = frameTime (n.start);
            d.length = frameTime (n.end) - d.start;
            d.note = n.bin + midiOffset;
            d.velocity = juce::jlimit (1, 127, (int) std::lround (127.0f * n.amplitude));
            result.push_back (d);
        }
    }
    catch (const Ort::Exception& e)
    {
        error = juce::String (TRANS ("The model failed: ")) + e.what();
        return {};
    }

    std::sort (result.begin(), result.end(), [] (auto& a, auto& b) { return a.start < b.start; });
    if (progress)
        progress (1.0f);
    return result;
}
}
