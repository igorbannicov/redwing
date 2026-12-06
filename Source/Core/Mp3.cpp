#include "Mp3.h"

namespace daw
{
juce::File findFfmpeg()
{
#if JUCE_WINDOWS
    const auto links = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getParentDirectory()
                           .getChildFile ("Local/Microsoft/WinGet/Links/ffmpeg.exe");
    if (links.existsAsFile())
        return links;

    for (auto dir : juce::StringArray::fromTokens (juce::SystemStats::getEnvironmentVariable ("PATH", {}), ";", "\""))
        if (auto f = juce::File (dir.trim()).getChildFile ("ffmpeg.exe"); f.existsAsFile())
            return f;
#else
    for (auto dir : juce::StringArray::fromTokens (juce::SystemStats::getEnvironmentVariable ("PATH", {}), ":", ""))
        if (auto f = juce::File (dir).getChildFile ("ffmpeg"); juce::File::isAbsolutePath (dir) && f.existsAsFile())
            return f;
#endif
    return {};
}

juce::String encodeMp3 (const juce::File& wav, const juce::File& mp3, int kbps)
{
    const auto ffmpeg = findFfmpeg();
    if (ffmpeg == juce::File())
#if JUCE_WINDOWS
        return TRANS ("MP3 export needs ffmpeg. Install it with:  winget install Gyan.FFmpeg");
#else
        return TRANS ("MP3 export needs ffmpeg. Install it with:  sudo apt install ffmpeg");
#endif

    mp3.deleteFile();
    juce::ChildProcess process;
    juce::StringArray args { ffmpeg.getFullPathName(), "-y", "-loglevel", "error", "-i", wav.getFullPathName(), "-vn",
                             "-codec:a", "libmp3lame", "-b:a", juce::String (kbps) + "k", mp3.getFullPathName() };
    if (! process.start (args))
        return TRANS ("Could not start ffmpeg");

    const auto output = process.readAllProcessOutput();
    process.waitForProcessToFinish (120000);
    if (process.getExitCode() != 0 || ! mp3.existsAsFile())
        return TRANS ("ffmpeg failed: ") + output.trim();
    return {};
}
}
