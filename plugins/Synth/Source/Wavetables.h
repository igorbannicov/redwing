#pragma once

#include "../../Shared/Common.h"
#include "Embedded.h"
#include "Fft.h"
#include "../../Shared/Wav.h"

// A wavetable: frames that the Position knob morphs through, each stored band-limited at 9 levels (one per
// octave), so high notes read a version without harmonics above Nyquist. Built-in tables are generated at
// startup; user tables come from WAV files (Serum / Vital layout: frames of 2048 samples back to back).
struct Wavetable
{
    static constexpr int size = 1024, levels = 9;   // level 0: up to 511 harmonics, level 8: 2
    static constexpr int stride = size + 1;          // one guard sample for interpolation
    static constexpr int maxFrames = 256;

    std::string name;
    int frames = 0;
    std::vector<float> data;

    // phase 0..1, pos 0..1 (frame morph), dt = frequency / sample rate
    float sample (float pos, float phase, float dt) const
    {
        // Lowest level whose top harmonic stays under Nyquist
        int level = 0;
        while (level < levels - 1 && (float) topHarmonic (level) * dt > 0.5f)
            ++level;

        const auto fp = cx::clamp (0.0f, 1.0f, pos) * (float) (frames - 1);
        const auto f0 = std::min ((int) fp, std::max (0, frames - 2));
        const auto f1 = std::min (f0 + 1, frames - 1);
        const auto ff = fp - (float) f0;

        const auto x = phase * (float) size;
        const auto i = cx::clamp (0, size - 1, (int) x);
        const auto xf = x - (float) i;

        const auto* a = frame (f0, level) + i;
        const auto* b = frame (f1, level) + i;
        const auto va = a[0] + (a[1] - a[0]) * xf;
        const auto vb = b[0] + (b[1] - b[0]) * xf;
        return va + (vb - va) * ff;
    }

    // fill (frame, buffer) writes one cycle of `size` samples. normaliseEachFrame: every frame peaks at 1
    // (built-ins); otherwise the whole table is scaled by its loudest frame (user tables keep their dynamics).
    template <typename Fill>
    static std::unique_ptr<Wavetable> build (const std::string& name, int numFrames, bool normaliseEachFrame, Fill&& fill)
    {
        auto t = std::make_unique<Wavetable>();
        t->name = name;
        t->frames = numFrames;
        t->data.resize ((size_t) numFrames * levels * stride);

        Fft fft (10);   // 2^10 = size
        std::vector<float> spectrum ((size_t) size * 2), work ((size_t) size * 2);
        float tablePeak = 0.0f;

        for (int f = 0; f < numFrames; ++f)
        {
            std::fill (spectrum.begin(), spectrum.end(), 0.0f);
            fill (f, spectrum.data());
            fft.realForward (spectrum.data());
            spectrum[0] = spectrum[1] = 0.0f;   // no DC

            float scale = 1.0f;
            for (int level = 0; level < levels; ++level)
            {
                work = spectrum;
                for (int h = topHarmonic (level) + 1; h <= size / 2; ++h)
                    work[(size_t) h * 2] = work[(size_t) h * 2 + 1] = 0.0f;

                fft.realInverse (work.data());

                if (level == 0)
                {
                    float peak = 0.0f;
                    for (int i = 0; i < size; ++i)
                        peak = std::max (peak, std::abs (work[(size_t) i]));
                    tablePeak = std::max (tablePeak, peak);
                    if (normaliseEachFrame)
                        scale = peak > 0.0f ? 1.0f / peak : 0.0f;
                }

                auto* dst = t->frame (f, level);
                for (int i = 0; i < size; ++i)
                    dst[i] = work[(size_t) i] * scale;
                dst[size] = dst[0];
            }
        }

        if (! normaliseEachFrame && tablePeak > 0.0f)
            for (auto& v : t->data)
                v /= tablePeak;

        return t;
    }

    // Frames of 2048 samples (or the size in a Serum "clm " chunk), mono mix of the channels.
    // A file shorter than one frame is taken as a single cycle. nullptr if the file can't be read.
    static std::unique_ptr<Wavetable> fromFile (const fs::path& file)
    {
        bool ok = false;
        const auto bytes = cx::readFile (file, ok);
        if (! ok)
            return nullptr;
        return fromData (bytes.data(), bytes.size(), cx::fromPath (file.stem()));
    }

    static std::unique_ptr<Wavetable> fromData (const void* bytes, size_t numBytes, const std::string& tableName)
    {
        Wav::Audio audio;
        if (! Wav::read (bytes, numBytes, audio) || audio.length() < 8 || audio.length() > 16 * 1024 * 1024)
            return nullptr;

        const auto length = audio.length();
        auto& mono = audio.data[0];
        for (int ch = 1; ch < audio.channels; ++ch)
            for (int i = 0; i < length; ++i)
                mono[(size_t) i] += audio.data[(size_t) ch][(size_t) i];

        auto frameLen = frameSizeFromChunk (audio.clmText);
        if (length < frameLen)
            frameLen = length;
        const auto numFrames = cx::clamp (1, maxFrames, length / frameLen);

        // Each frame: resample to 2048, FFT, keep the harmonics that fit our table, back to `size` samples
        Fft bigFft (11), smallFft (10);
        std::vector<float> spec (4096), cycle ((size_t) size * 2);

        return build (tableName, numFrames, false, [&] (int f, float* out)
        {
            std::fill (spec.begin(), spec.end(), 0.0f);
            const auto* src = mono.data() + (size_t) f * (size_t) frameLen;
            for (int i = 0; i < 2048; ++i)
            {
                const auto x = (float) i * (float) frameLen / 2048.0f;
                const auto j = (int) x;
                const auto next = j + 1 < frameLen ? src[j + 1] : src[0];
                spec[(size_t) i] = src[j] + (next - src[j]) * (x - (float) j);
            }
            bigFft.realForward (spec.data());

            std::fill (cycle.begin(), cycle.end(), 0.0f);
            for (int h = 1; h < size / 2; ++h)
            {
                cycle[(size_t) h * 2]     = spec[(size_t) h * 2];
                cycle[(size_t) h * 2 + 1] = spec[(size_t) h * 2 + 1];
            }
            smallFft.realInverse (cycle.data());
            std::copy (cycle.begin(), cycle.begin() + size, out);
        });
    }

private:
    static int topHarmonic (int level) { return std::min (size / 2 - 1, (size / 2) >> level); }

    const float* frame (int f, int level) const { return data.data() + ((size_t) f * levels + (size_t) level) * stride; }
    float* frame (int f, int level)             { return data.data() + ((size_t) f * levels + (size_t) level) * stride; }

    // Serum writes a "clm " chunk with text like "<!>2048 ..."; anything else means 2048
    static int frameSizeFromChunk (const std::string& text)
    {
        const auto at = text.find ("<!>");
        if (at == std::string::npos)
            return 2048;
        const auto n = std::atoi (text.c_str() + at + 3);
        return n >= 16 && n <= 8192 ? n : 2048;
    }
};

// Tables behind the osc Table parameter: 0..6 generated in code, 7 = the oscillator's user table (from a file),
// 8.. factory tables compiled in from Wavetables/*.wav ("NN Name.wav", the number fixes the order, so new
// tables only ever get appended and saved projects keep their index).
struct Wavetables
{
    static constexpr int userIndex = 7;

    static const std::vector<std::string>& generatedNames()
    {
        static const std::vector<std::string> n { "Classic", "Pulse", "Sync", "Vocal", "Fold", "Drawbar", "Steps" };
        return n;
    }

    static std::vector<std::string> parameterChoices()
    {
        auto choices = generatedNames();
        choices.push_back ("User");
        for (auto& t : all())
            if (t.second)
                choices.push_back (t.first->name);
        return choices;
    }

    static int count()                { return (int) all().size(); }
    static bool isFactory (int index) { return index > userIndex && index < (int) all().size(); }

    // Any index but userIndex; out of range = Classic
    static const Wavetable& get (int index)
    {
        const auto& tables = all();
        return index >= 0 && index < (int) tables.size() && index != userIndex ? *tables[(size_t) index].first : *tables[0].first;
    }

    // Builds every table; call once off the audio thread
    static void prepare() { all(); }

private:
    // Index-aligned with the parameter; the user slot holds a copy of Classic as a placeholder
    static const std::vector<std::pair<std::unique_ptr<Wavetable>, bool>>& all()   // bool: factory table
    {
        static const auto tables = []
        {
            std::vector<std::pair<std::unique_ptr<Wavetable>, bool>> t;
            for (int i = 0; i < (int) generatedNames().size(); ++i)
                t.push_back ({ Wavetable::build (generatedNames()[(size_t) i], 32, true, [i] (int f, float* out)
                {
                    const auto p = (float) f / 31.0f;
                    for (int s = 0; s < Wavetable::size; ++s)
                        out[s] = shape (i, p, (float) s / (float) Wavetable::size);
                }), false });

            t.push_back ({ std::make_unique<Wavetable> (*t[0].first), false });   // userIndex

            std::vector<std::pair<std::string, int>> files;   // original file name, list index
            for (int i = 0; i < Embedded::wavetables.count; ++i)
                files.push_back ({ Embedded::wavetables.files[i].name, i });
            std::sort (files.begin(), files.end());

            for (auto& [file, i] : files)
            {
                const auto& e = Embedded::wavetables.files[i];
                auto name = file.substr (0, file.rfind ('.'));
                name = name.substr (name.find (' ') + 1);
                if (auto table = Wavetable::fromData (e.data, e.size, name))
                    t.push_back ({ std::move (table), true });
            }
            return t;
        }();
        return tables;
    }

    // One cycle of table t at morph position p (0..1), t = 0..1; band-limiting happens afterwards
    static float shape (int table, float p, float t)
    {
        const auto twoPi = cx::twoPi;

        switch (table)
        {
            case 0:   // sine -> triangle -> saw -> square
            {
                const auto tri = 4.0f * std::abs (std::fmod (t + 0.75f, 1.0f) - 0.5f) - 1.0f;   // in phase with the sine
                const float k[4] { std::sin (twoPi * t), tri, 1.0f - 2.0f * t, t < 0.5f ? 1.0f : -1.0f };
                const auto s = p * 3.0f;
                const auto i = std::min ((int) s, 2);
                return k[i] + (k[i + 1] - k[i]) * (s - (float) i);
            }
            case 1:   // pulse, width 50 % -> 3 %
                return t < 0.5f - p * 0.47f ? 1.0f : -1.0f;
            case 2:   // hard-synced saw, slave 1x -> 8x
                return 1.0f - 2.0f * std::fmod (t * (1.0f + p * 7.0f), 1.0f);
            case 3:   // two formant peaks gliding through the harmonics (vowel-like)
            {
                const auto f1 = 2.5f + p * 6.0f, f2 = 7.0f + p * 15.0f;
                float v = 0.0f;
                for (int h = 1; h <= 64; ++h)
                {
                    const auto d1 = ((float) h - f1) / 1.5f, d2 = ((float) h - f2) / 3.0f;
                    const auto amp = std::exp (-d1 * d1) + 0.6f * std::exp (-d2 * d2) + 0.02f / (float) h;
                    v += amp * std::sin (twoPi * (float) h * t);
                }
                return v;
            }
            case 4:   // wavefolded sine, fold 1x -> 12x
                return std::sin ((1.0f + p * 11.0f) * std::sin (twoPi * t));
            case 5:   // organ drawbars: 16' 8' 5 1/3' 4' 2' 1', higher bars come in along the table
            {
                const float h[6] { 1, 2, 3, 4, 8, 16 };
                const float w[6] { 1.0f, 0.8f, 0.6f * p * 2.0f, 0.5f * p, 0.4f * p * p, 0.3f * p * p * p };
                float v = 0.0f;
                for (int i = 0; i < 6; ++i)
                    v += std::min (w[i], 1.0f) * std::sin (twoPi * h[i] * t);
                return v;
            }
            default:  // quantised sine, 16 levels -> 2
            {
                const auto steps = 16.0f - p * 14.0f;
                return std::round (std::sin (twoPi * t) * steps * 0.5f) / (steps * 0.5f);
            }
        }
    }
};

// User tables loaded per oscillator. The message thread swaps the pointer; the audio thread reads it.
// Replaced tables are kept alive for a few seconds (graveyard) so a voice mid-block never reads freed memory.
struct UserTables
{
    std::atomic<const Wavetable*> table[2] { nullptr, nullptr };
};
