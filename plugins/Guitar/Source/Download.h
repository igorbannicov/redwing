#pragma once

#include <juce_core/juce_core.h>
#include <atomic>

namespace dg
{
// Downloads the guitar library (a zip from GitHub) into a folder: the zip to a temporary file, then unpacked, then moved into place.
// Progress goes 0..0.8 for the download and 0.8..1 for unpacking.
class Downloader final : public juce::Thread
{
public:
    Downloader() : Thread ("Guitar samples download") {}
    ~Downloader() override { stopThread (60000); }

    bool start (const juce::File& destination, const char* url, int megabytes)
    {
        if (isThreadRunning())
            return false;
        dest = destination;
        job = { url, megabytes };
        error = {};
        progress = 0.0f;
        finished = false;
        startThread();
        return true;
    }

    bool busy() const { return isThreadRunning(); }
    float fraction() const { return progress.load(); }
    juce::String lastError() const { const juce::ScopedLock l (lock); return error; }
    // true once after a download ended (well or not)
    bool takeFinished() { return finished.exchange (false); }

private:
    void fail (const juce::String& e)
    {
        const juce::ScopedLock l (lock);
        error = e;
    }

    void run() override
    {
        const auto parent = dest.getParentDirectory();
        const auto zipFile = parent.getChildFile (".guitar-download.zip");
        const auto part = parent.getChildFile (".guitar-download.part");
        parent.createDirectory();
        part.deleteRecursively();

        {
            juce::URL url (job.url);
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
                fail ("Could not write to " + parent.getFullPathName());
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

    juce::File dest;
    struct { const char* url = ""; int megabytes = 0; } job;
    std::atomic<float> progress { 0.0f };
    std::atomic<bool> finished { false };
    juce::CriticalSection lock;
    juce::String error;
};
}
