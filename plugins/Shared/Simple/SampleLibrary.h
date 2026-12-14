#pragma once

#include "Fetch.h"
#include "Sfz.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>
#include <memory>

// Sample libraries of the sampled instruments (Bass, Piano): they live in <libraries folder>\<library>\, each with one or more SFZ
// presets. Libraries are downloaded from the instrument's catalog (its Source/Library.h) or put there by hand.
namespace db
{
struct CatalogEntry
{
    const char* id;
    const char* name;
    int megabytes;
    const char* url;   // the whole address of the archive
};

struct PresetInfo
{
    juce::String name;
    juce::File file;
};

struct LibraryInfo
{
    juce::String id;
    std::vector<PresetInfo> presets;
};

// The SFZ files a person would load: those in the library folder, or in its Programs folder (the numbered ones, if there are any)
inline std::vector<PresetInfo> findPresets (const juce::File& libDir)
{
    juce::Array<juce::File> files = libDir.findChildFiles (juce::File::findFiles, false, "*.sfz");
    if (auto programs = libDir.getChildFile ("Programs"); programs.isDirectory())
        files.addArray (programs.findChildFiles (juce::File::findFiles, false, "*.sfz"));
    const bool numbered = std::any_of (files.begin(), files.end(), [] (auto& f) { return juce::CharacterFunctions::isDigit (f.getFileName()[0]); });
    std::vector<PresetInfo> out;
    for (auto& f : files)
    {
        if (numbered && ! juce::CharacterFunctions::isDigit (f.getFileName()[0]))
            continue;
        auto name = f.getFileNameWithoutExtension();
        while (name.isNotEmpty() && (juce::CharacterFunctions::isDigit (name[0]) || name[0] == '-' || name[0] == '_'))
            name = name.substring (1);
        out.push_back ({ name.replace ("_", " "), f });
    }
    std::sort (out.begin(), out.end(), [] (auto& a, auto& b) { return a.file.getFileName().compareNatural (b.file.getFileName()) < 0; });
    return out;
}

inline std::vector<LibraryInfo> scanLibraries (const juce::File& root)
{
    std::vector<LibraryInfo> out;
    for (auto& d : root.findChildFiles (juce::File::findDirectories, false))
        if (! d.getFileName().startsWith ("."))
            if (auto presets = findPresets (d); ! presets.empty())
                out.push_back ({ d.getFileName(), std::move (presets) });
    std::sort (out.begin(), out.end(), [] (auto& a, auto& b) { return a.id.compareIgnoreCase (b.id) < 0; });
    return out;
}

struct Sample
{
    std::vector<int16_t> data;   // interleaved
    int channels = 1;
    double rate = 44100.0;
    int64_t frames = 0;
};

// A preset ready to play: its regions with the samples, and which regions answer which key
struct Bank
{
    struct R
    {
        Region region;
        std::shared_ptr<Sample> sample;
        float gain = 1.0f, panL = 1.0f, panR = 1.0f;
        double ratio = 1.0;   // of the sample's pitch at the key center, before the note
    };
    std::vector<R> regions;
    std::array<std::vector<int>, 128> attackByKey, releaseByKey;
    int swLokey = -1, swHikey = -1, swDefault = -1;
    int missing = 0;
    int64_t bytes = 0;
};

// Reads a preset and its samples (WAV or FLAC, mono or stereo, kept as 16 bit). Background thread; null when cancelled.
inline std::shared_ptr<Bank> loadBank (const juce::File& presetFile, const juce::File& library, const std::atomic<bool>& cancel, std::atomic<float>* progress = nullptr)
{
    auto preset = SfzParser::parse (presetFile, library);
    auto bank = std::make_shared<Bank>();
    bank->swLokey = preset.swLokey;
    bank->swHikey = preset.swHikey;
    bank->swDefault = preset.swDefault;
    bank->missing = preset.missing;

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::map<juce::String, std::shared_ptr<Sample>> loaded;
    std::set<juce::String> unique;
    for (auto& r : preset.regions)
        unique.insert (r.file.getFullPathName());

    int done = 0;
    for (auto& r : preset.regions)
    {
        if (cancel.load())
            return nullptr;
        auto& s = loaded[r.file.getFullPathName()];
        if (s == nullptr)
        {
            std::unique_ptr<juce::AudioFormatReader> reader { formats.createReaderFor (r.file) };
            if (reader == nullptr || reader->lengthInSamples < 2 || reader->lengthInSamples > (1 << 26))   // up to ~25 min at 44.1 kHz
            {
                ++bank->missing;
                continue;
            }
            const int n = (int) reader->lengthInSamples, ch = (int) std::min (2u, reader->numChannels);
            juce::AudioBuffer<float> buf (ch, n);
            reader->read (&buf, 0, n, 0, true, ch > 1);
            s = std::make_shared<Sample>();
            s->channels = ch;
            s->rate = reader->sampleRate;
            s->frames = n;
            s->data.resize ((size_t) n * (size_t) ch);
            for (int c = 0; c < ch; ++c)
                for (int i = 0; i < n; ++i)
                    s->data[(size_t) i * (size_t) ch + (size_t) c] = (int16_t) juce::roundToInt (juce::jlimit (-1.0f, 1.0f, buf.getSample (c, i)) * 32767.0f);
            bank->bytes += (int64_t) s->data.size() * 2;
            if (progress != nullptr)
                progress->store ((float) ++done / (float) unique.size());
        }

        Bank::R x;
        x.region = r;
        x.sample = s;
        x.gain = juce::Decibels::decibelsToGain (r.volumeDb);
        const float angle = (r.pan / 100.0f + 1.0f) * juce::MathConstants<float>::pi / 4.0f;
        x.panL = std::cos (angle) * juce::MathConstants<float>::sqrt2;
        x.panR = std::sin (angle) * juce::MathConstants<float>::sqrt2;
        x.ratio = std::exp2 (r.tuneCents / 1200.0) * s->rate;
        const int index = (int) bank->regions.size();
        bank->regions.push_back (std::move (x));
        for (int k = r.lokey; k <= r.hikey; ++k)
            (r.trigger == Region::release ? bank->releaseByKey : bank->attackByKey)[(size_t) k].push_back (index);
    }
    return bank;
}

// Downloads a catalog library into the libraries folder
class Downloader final : public shared::ArchiveDownload
{
public:
    Downloader() : ArchiveDownload ("Sample library download") {}

    bool start (const juce::File& root, const CatalogEntry& entry)
    {
        if (isThreadRunning())
            return false;
        id = entry.id;
        return begin (libraryDir (root, entry.id), entry.url, entry.megabytes, id);
    }

    juce::String currentId() const { return id; }

    // The place a library goes into
    static juce::File libraryDir (const juce::File& root, const char* libraryId) { return root.getChildFile (libraryId); }

private:
    juce::String id;
};
}
