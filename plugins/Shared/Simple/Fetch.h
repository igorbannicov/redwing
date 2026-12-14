#pragma once

#include <juce_core/juce_core.h>
#include <atomic>

namespace shared
{
// Downloads an archive and unpacks it into a folder: the archive to a temporary file, then unpacked, then moved into place.
// A zip is unpacked by JUCE, anything else (7z, tar.gz) by tar.exe, which Windows has had since 10.
// Progress goes 0..0.8 for the download and 0.8..1 for unpacking.
class ArchiveDownload : public juce::Thread
{
public:
    using Thread::Thread;
    ~ArchiveDownload() override { stopThread (60000); }

    bool busy() const { return isThreadRunning(); }
    float fraction() const { return progress.load(); }
    juce::String lastError() const { const juce::ScopedLock l (lock); return error; }
    // true once after a download ended (well or not)
    bool takeFinished() { return finished.exchange (false); }

protected:
    // The temporary files are .<name>.zip and .<name>.part next to the destination
    bool begin (const juce::File& destination, const juce::String& url, int sizeMegabytes, const juce::String& name)
    {
        if (isThreadRunning())
            return false;
        dest = destination;
        address = url;
        megabytes = sizeMegabytes;
        stem = name;
        error = {};
        progress = 0.0f;
        finished = false;
        startThread();
        return true;
    }

private:
    void fail (const juce::String& e)
    {
        const juce::ScopedLock l (lock);
        error = e;
    }

    void run() override
    {
        const auto parent = dest.getParentDirectory();
        const bool isZip = address.endsWithIgnoreCase (".zip");
        const auto zipFile = parent.getChildFile ("." + stem + (isZip ? ".zip" : address.fromLastOccurrenceOf (".", true, false)));
        const auto part = parent.getChildFile ("." + stem + ".part");
        parent.createDirectory();
        part.deleteRecursively();

#if JUCE_WINDOWS
        {
            juce::URL url (address);
            auto in = url.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                                                 .withConnectionTimeoutMs (20000)
                                                 .withNumRedirectsToFollow (8));
            if (in == nullptr)
            {
                fail ("Could not connect to the download server");
                finished = true;
                return;
            }
            zipFile.deleteFile();
            juce::FileOutputStream out (zipFile);
            if (out.failedToOpen())
            {
                fail ("Could not write to " + parent.getFullPathName());
                finished = true;
                return;
            }
            const double expected = (double) megabytes * 1048576.0;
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
#else
        {
            // built with JUCE_USE_CURL=0, so JUCE's own stream can't do https here: the system's curl fetches it
            zipFile.deleteFile();
            juce::ChildProcess curl;
            if (! curl.start (juce::StringArray { "curl", "-fsSL", "--connect-timeout", "20", "-o", zipFile.getFullPathName(), address }))
                fail ("Could not start curl to download the library");
            else
            {
                const double expected = (double) megabytes * 1048576.0;
                while (curl.isRunning() && ! threadShouldExit())
                {
                    wait (100);
                    progress = (float) std::min (0.8, 0.8 * (double) zipFile.getSize() / expected);
                }
                if (threadShouldExit())
                    curl.kill();
                else if (curl.getExitCode() != 0)
                    fail ("Download failed: " + curl.readAllProcessOutput().trim());
            }
        }
#endif

        if (error.isEmpty() && ! threadShouldExit())
        {
            if (isZip)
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
            else
            {
                part.createDirectory();
#if JUCE_WINDOWS
                const auto tar = juce::File (juce::SystemStats::getEnvironmentVariable ("SystemRoot", "C:\\Windows")).getChildFile ("System32\\tar.exe");
                const juce::StringArray unpack { tar.getFullPathName(), "-xf", zipFile.getFullPathName(), "-C", part.getFullPathName() };
#else
                const juce::StringArray unpack { "7z", "x", "-y", "-o" + part.getFullPathName(), zipFile.getFullPathName() };
#endif
                juce::ChildProcess process;
                if (! process.start (unpack))
                    fail ("Could not start tar.exe to unpack the library");
                else
                {
                    while (process.isRunning() && ! threadShouldExit())
                        wait (100);
                    if (threadShouldExit())
                        process.kill();
                    else if (process.getExitCode() != 0)
                        fail ("Unpacking failed: " + process.readAllProcessOutput().trim());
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

    juce::File dest;
    juce::String address, stem;
    int megabytes = 0;
    std::atomic<float> progress { 0.0f };
    std::atomic<bool> finished { false };
    juce::CriticalSection lock;
    juce::String error;
};
}
