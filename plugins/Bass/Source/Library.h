#pragma once

#include "Sfz.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>
#include <memory>

// Bass sample libraries: they live in <libraries folder>\<library>\, each with one or more SFZ presets. Libraries are downloaded from the
// catalog below (all CC0) or put there by hand.
namespace db
{
struct CatalogEntry
{
    const char* id;
    const char* name;
    int megabytes;
    const char* url;
};

// The same list is in tools/fetch-libraries.ps1
inline const std::vector<CatalogEntry>& catalog()
{
    static const std::vector<CatalogEntry> list = {
        { "growlybass", "Growlybass: Squier Jazz bass, clean to angry", 159, "karoryfer.growlybass/releases/download/v1.002/Karoryfer.Growlybass.v1.002.zip" },
        { "fashionbass", "Fashionbass: Jazz-style bass, 5 velocity layers", 301, "karoryfer.fashionbass/releases/download/v1.001/Karoryfer.Fashionbass.v1.001.zip" },
        { "pastabass", "Pastabass: Squier Bass VI six-string", 300, "karoryfer.pastabass/releases/download/v1.101/Karoryfer.Pastabass.v1.101.zip" },
        { "swagbass", "Swagbass: down-tuned electric bass", 137, "karoryfer.swagbass/releases/download/v1.001/Karoryfer.Swagbass.v1.001.zip" },
        { "blackandblue", "Black And Blue Basses: two 5-string basses", 961, "karoryfer.black-and-blue-basses/releases/download/v1.002/Black_And_Blue_Basses_1002.zip" },
        { "biglittle", "Big Little Bass: big and little basses", 251, "karoryfer.big-little-bass/releases/download/v1.000/Big_Little_Bass_1000.zip" },
        { "sneakybass", "Sneakybass: double bass, pizzicato", 324, "karoryfer.sneakybass/releases/download/v1.000/Sneakybass_v1.000.zip" },
        { "meatbass", "Meatbass: 1958 double bass, arco and pizzicato", 243, "karoryfer.meatbass/releases/download/v1.001/Karoryfer.Meatbass.v1.001.zip" },
        { "smolken", "D. Smolken double bass: arco and pizzicato", 252, "dsmolken.double-bass/releases/download/v1.001/DSmolken.double_bass.v1.001.zip" } };
    return list;
}

inline juce::File defaultLibrariesRoot()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Redwing").getChildFile ("Bass").getChildFile ("Libraries");
}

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
            if (reader == nullptr || reader->lengthInSamples < 2)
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

// Downloads a catalog library into the libraries folder: the zip to a temporary file, then unpacked, then moved into place.
// Progress goes 0..0.8 for the download and 0.8..1 for unpacking.
class Downloader final : public juce::Thread
{
public:
    Downloader() : Thread ("Bass library download") {}
    ~Downloader() override { stopThread (60000); }

    bool start (const juce::File& root, const CatalogEntry& entry)
    {
        if (isThreadRunning())
            return false;
        libraries = root;
        job = entry;
        error = {};
        progress = 0.0f;
        finished = false;
        startThread();
        return true;
    }

    bool busy() const { return isThreadRunning(); }
    float fraction() const { return progress.load(); }
    juce::String currentId() const { return job.id; }
    juce::String lastError() const { const juce::ScopedLock l (lock); return error; }
    // true once after a download ended (well or not)
    bool takeFinished() { return finished.exchange (false); }

    // The place a library goes into
    static juce::File libraryDir (const juce::File& root, const char* id) { return root.getChildFile (id); }

private:
    void fail (const juce::String& e)
    {
        const juce::ScopedLock l (lock);
        error = e;
    }

    void run() override
    {
        const auto dest = libraryDir (libraries, job.id);
        const auto zipFile = libraries.getChildFile ("." + juce::String (job.id) + ".zip");
        const auto part = libraries.getChildFile ("." + juce::String (job.id) + ".part");
        libraries.createDirectory();
        part.deleteRecursively();

        {
            juce::URL url ("https://github.com/sfzinstruments/" + juce::String (job.url));
            auto in = url.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                                 .withConnectionTimeoutMs (20000)
                                                 .withNumRedirectsToFollow (8));
            if (in == nullptr)
            {
                fail ("Could not connect to GitHub");
                finished = true;
                return;
            }
            zipFile.deleteFile();
            juce::FileOutputStream out (zipFile);
            if (out.failedToOpen())
            {
                fail ("Could not write to " + libraries.getFullPathName());
                finished = true;
                return;
            }
            const double expected = (double) job.megabytes * 1048576.0;
            char buffer[1 << 16];
            int64_t total = 0;
            while (! threadShouldExit())
            {
                const int n = in->read (buffer, (int) sizeof (buffer));
                if (n < 0)
                {
                    fail ("The download was interrupted");
                    break;
                }
                if (n == 0)
                    break;
                out.write (buffer, (size_t) n);
                total += n;
                progress = (float) std::min (0.8, 0.8 * (double) total / expected);
            }
            out.flush();
        }

        if (error.isEmpty() && ! threadShouldExit())
        {
            juce::ZipFile zip (zipFile);
            if (zip.getNumEntries() == 0)
                fail ("The downloaded file is not a zip");
            else
            {
                for (int i = 0; i < zip.getNumEntries() && ! threadShouldExit(); ++i)
                {
                    if (auto r = zip.uncompressEntry (i, part); r.failed())
                    {
                        fail ("Unpacking failed: " + r.getErrorMessage());
                        break;
                    }
                    progress = 0.8f + 0.2f * (float) (i + 1) / (float) zip.getNumEntries();
                }
            }
        }
        zipFile.deleteFile();

        if (error.isEmpty() && ! threadShouldExit())
        {
            // a zip with one top folder: its content is the library
            auto top = part.findChildFiles (juce::File::findFilesAndDirectories, false);
            const auto from = top.size() == 1 && top[0].isDirectory() ? top[0] : part;
            dest.deleteRecursively();
            if (! from.moveFileTo (dest))
                fail ("Could not move the library into place");
        }
        part.deleteRecursively();
        finished = true;
    }

    juce::File libraries;
    CatalogEntry job {};
    std::atomic<float> progress { 0.0f };
    std::atomic<bool> finished { false };
    juce::CriticalSection lock;
    juce::String error;
};
}
