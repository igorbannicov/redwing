#pragma once

#include "../../Shared/Simple/Fetch.h"

namespace dg
{
// Downloads the guitar library (a zip from GitHub) into a folder
class Downloader final : public shared::ArchiveDownload
{
public:
    Downloader() : ArchiveDownload ("Guitar samples download") {}

    bool start (const juce::File& destination, const char* url, int megabytes)
    {
        return begin (destination, url, megabytes, "guitar-download");
    }
};
}
