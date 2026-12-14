#pragma once

#include "../../Shared/Simple/SampleLibrary.h"
#include "../../Shared/Simple/Soft.h"

// Piano sample libraries: the catalog (all CC0) and the folder; reading and downloading are in Shared/Simple/SampleLibrary.h
namespace db
{
// All CC0. A zip is unpacked by JUCE, anything else (7z, tar.gz) by tar.exe, which Windows has had since 10.
inline const std::vector<CatalogEntry>& catalog()
{
    static const std::vector<CatalogEntry> list = {
        { "upright-kw", "Upright Piano KW: Kawai upright, warm and dry", 32, "https://freepats.zenvoid.org/Piano/UprightPianoKW/UprightPianoKW-SFZ+FLAC-20220221.7z" },
        { "upright-kw-small", "Upright Piano KW, small: the same, a few MB", 3, "https://freepats.zenvoid.org/Piano/UprightPianoKW/UprightPianoKW-small-SFZ+FLAC-20190703.7z" },
        { "old-piano-fb", "Old Piano FB: honky-tonk, tired and out of tune", 34, "https://github.com/freepats/old-piano-FB/releases/download/2020-04-01/PianoFB-SFZ+FLAC-20200401.7z" },
        { "fm-piano-1", "FM Piano 1: DX7-style electric piano", 24, "https://github.com/freepats/fm-piano1/releases/download/2019-09-16/FM-Piano1-SFZ+FLAC-20190916.7z" },
        { "fm-piano-2", "FM Piano 2: DX7-style electric piano, bright", 9, "https://github.com/freepats/fm-piano2/releases/download/2016-11-12/FM-Piano2-SFZ+FLAC-20161112.7z" },
        { "scarypiano", "Scarypiano: dark, processed, eerie", 342, "https://github.com/sfzinstruments/karoryfer.scarypiano/releases/download/v1.002/Karoryfer.Scarypiano.v1.002.zip" } };
    return list;
}

inline juce::File defaultLibrariesRoot()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Redwing").getChildFile ("Piano").getChildFile ("Libraries");
}

// The rest of what tells this sampler apart (Shared/Simple/Sampler*)
namespace spec
{
inline constexpr const char* name = "Piano";
inline constexpr const char* librariesVariable = "DAW_PIANO_LIBRARIES";
inline constexpr bool pedal = true, loops = true;
inline constexpr const char* title = "PIANO";
inline constexpr const char* code = "PN-01";
inline const juce::Colour accent = soft::amber;
inline constexpr const char* folderTitle = "Folder for the piano libraries";
inline constexpr const char* catalogTitle = "Free piano libraries (CC0)";
inline constexpr const char* noLibraries = "No piano libraries yet. Press \"Get samples\" (free, CC0), or put them in ";
inline constexpr const char* credits = "LIBRARIES: KARORYFER LECOLDS, D. SMOLKEN (CC0, SFZINSTRUMENTS.GITHUB.IO)";
}
}
