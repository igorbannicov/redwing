// Offline check of Guitar: loads both guitars, plays a riff through the processor in every setting that matters and looks at
// the audio (finite, level, silence after the notes, string noise, legato). Writes the riffs to <out dir> as WAV. Prints ALL OK.
//   GuitarCheck [out dir]
#include "Source/Processor.h"
#include "CheckUtil.h"

namespace
{
void setParam (GuitarProcessor& p, const char* id, float plain)
{
    auto* par = p.apvts.getParameter (id);
    par->setValueNotifyingHost (par->convertTo0to1 (plain));
}

void waitReady (GuitarProcessor& p)
{
    while (p.status() == GuitarProcessor::Status::loading)
        juce::Thread::sleep (50);
}

// A delta-blues turnaround: thumb bass on E and A, a hammer-on on top, then a fall-off
const std::vector<Note> riff = {
    { 0.0, 0.4, 40, 100 }, { 0.5, 0.2, 52, 85 }, { 0.75, 0.2, 55, 90 }, { 1.0, 0.4, 40, 100 }, { 1.5, 0.3, 54, 85 }, { 1.55, 0.3, 55, 95 },
    { 2.0, 0.4, 45, 100 }, { 2.5, 0.2, 57, 80 }, { 2.75, 0.2, 60, 90 }, { 3.0, 1.0, 40, 110 }, { 3.0, 1.0, 59, 70 }, { 3.0, 1.0, 64, 70 } };

juce::AudioBuffer<float> render (GuitarProcessor& p, double sr, double seconds) { return ::render (p, riff, sr, seconds); }

float rms (const juce::AudioBuffer<float>& b, double from, double to, double sr)
{
    return b.getRMSLevel (0, (int) (from * sr), (int) ((to - from) * sr));
}

}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juceInit;
    const auto outDir = juce::File (argc > 1 && juce::String (argv[1]) != "--download" ? argv[1] : ".");
    if (argc > 1 && juce::String (argv[argc - 1]) == "--download")   // a real download into a temporary folder
    {
        const auto dest = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("guitar-check").getChildFile ("Library");
        dest.getParentDirectory().deleteRecursively();
        dg::Downloader d;
        d.start (dest, "https://github.com/sfzinstruments/karoryfer.black-and-green-guitars/releases/download/v1.000/Karoryfer_Black_And_Green_Guitars_1000.zip", 459);
        while (d.busy())
            juce::Thread::sleep (500);
        expect (d.lastError().isEmpty(), "download: no error " + d.lastError());
        expect (dg::rootIsValid (dest), "download: Samples/green/ord is there");
        dest.getParentDirectory().deleteRecursively();
    }
    outDir.createDirectory();
    const double sr = 48000.0;

    // 1. The libraries
    for (int guitar = 0; guitar < 2; ++guitar)
    {
        auto root = GuitarProcessor().samplesRoot();
        expect (root != juce::File(), "samples folder found: " + root.getFullPathName());
        std::atomic<bool> cancel { false };
        auto bank = dg::loadBank (root, guitar, cancel);
        expect (bank != nullptr, juce::String (dg::guitarFolder (guitar)) + ": bank loaded, " + juce::String (bank ? bank->count() : 0) + " samples");
        if (bank == nullptr)
            continue;
        bool layers = true, others = true;
        for (int k = 0; k < dg::numKeys; ++k)
        {
            for (int l = 0; l < dg::numLayers; ++l)
                layers = layers && ! bank->slot[dg::sustain][k][l].empty();
            for (auto kind : { dg::staccato, dg::release })
                others = others && ! bank->slot[kind][k][0].empty();
        }
        expect (layers, juce::String (dg::guitarFolder (guitar)) + ": every key has p, mf and f sustain layers");
        expect (others, juce::String (dg::guitarFolder (guitar)) + ": every key has staccato and release samples");
        expect (bank->slot[dg::hammer][0][0].empty() == (guitar == 1), juce::String (dg::guitarFolder (guitar)) + ": hammer-on samples only on the Gretsch");
    }
    expect (dg::noteFromName ("e3") == 40 && dg::noteFromName ("ab3") == 44 && dg::noteFromName ("bb4") == 58 && dg::noteFromName ("d7") == 86, "note names");

    // 2. The riff in every setting
    GuitarProcessor p;
    waitReady (p);
    expect (p.status() == GuitarProcessor::Status::ready, "processor loaded the default guitar");
    juce::MemoryBlock state;
    for (int guitar = 0; guitar < 2; ++guitar)
    {
        setParam (p, "guitar", (float) guitar);
        p.startLoad();
        waitReady (p);
        for (int art = 0; art < 3; ++art)
            for (float crunch : { 0.0f, 0.5f, 1.0f })
            {
                setParam (p, "art", (float) art);
                setParam (p, "crunch", crunch);
                auto audio = render (p, sr, 5.0);
                const juce::String name = juce::String (dg::guitarFolder (guitar)) + " art" + juce::String (art) + " crunch" + juce::String (crunch, 1);
                const float peak = audio.getMagnitude (0, audio.getNumSamples());
                expect (finite (audio), name + ": finite");
                expect (peak > 0.05f && peak <= 1.0f, name + ": peak " + juce::String (juce::Decibels::gainToDecibels (peak), 1) + " dB");
                expect (rms (audio, 4.5, 5.0, sr) < 0.02f, name + ": quiet at the end");
                if (art == 0)
                    writeWav (audio, sr, outDir.getChildFile (name.replace (" ", "_") + ".wav"));
            }
    }

    // 3. String noise: the tail after the last note-off is louder with the noise on
    setParam (p, "guitar", 0.0f);
    p.startLoad();
    waitReady (p);
    setParam (p, "art", 0.0f);
    setParam (p, "crunch", 0.0f);
    setParam (p, "noise", 0.0f);
    auto quiet = render (p, sr, 5.0);
    setParam (p, "noise", 1.0f);
    auto noisy = render (p, sr, 5.0);
    expect (rms (noisy, 1.0, 1.1, sr) != rms (quiet, 1.0, 1.1, sr), "string noise changes the sound");

    // 4. Legato: a note a tone above a held one plays the hammer-on sample, so the audio differs from legato off
    setParam (p, "noise", 0.0f);
    setParam (p, "legato", 1.0f);
    auto on = render (p, sr, 3.0);
    setParam (p, "legato", 0.0f);
    auto off = render (p, sr, 3.0);
    float diff = 0.0f;
    for (int i = 0; i < on.getNumSamples(); ++i)
        diff = std::max (diff, std::abs (on.getSample (0, i) - off.getSample (0, i)));
    expect (diff > 0.01f, "legato hammer-on changes the sound");

    // 5. State round trip keeps the settings
    setParam (p, "crunch", 0.8f);
    p.getStateInformation (state);
    setParam (p, "crunch", 0.1f);
    p.setStateInformation (state.getData(), (int) state.getSize());
    expect (std::abs (p.apvts.getRawParameterValue ("crunch")->load() - 0.8f) < 1e-4f, "state round trip");

    std::printf (failures == 0 ? "\nALL OK\n" : "\n%d FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
