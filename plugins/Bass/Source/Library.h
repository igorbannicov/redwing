#pragma once

#include "../../Shared/Simple/SampleLibrary.h"
#include "../../Shared/Simple/Soft.h"

// Bass sample libraries: the catalog (all CC0) and the folder; reading and downloading are in Shared/Simple/SampleLibrary.h
namespace db
{
inline const std::vector<CatalogEntry>& catalog()
{
    static const std::vector<CatalogEntry> list = {
        { "growlybass", "Growlybass: Squier Jazz bass, clean to angry", 159, "https://github.com/sfzinstruments/karoryfer.growlybass/releases/download/v1.002/Karoryfer.Growlybass.v1.002.zip" },
        { "fashionbass", "Fashionbass: Jazz-style bass, 5 velocity layers", 301, "https://github.com/sfzinstruments/karoryfer.fashionbass/releases/download/v1.001/Karoryfer.Fashionbass.v1.001.zip" },
        { "pastabass", "Pastabass: Squier Bass VI six-string", 300, "https://github.com/sfzinstruments/karoryfer.pastabass/releases/download/v1.101/Karoryfer.Pastabass.v1.101.zip" },
        { "swagbass", "Swagbass: down-tuned electric bass", 137, "https://github.com/sfzinstruments/karoryfer.swagbass/releases/download/v1.001/Karoryfer.Swagbass.v1.001.zip" },
        { "blackandblue", "Black And Blue Basses: two 5-string basses", 961, "https://github.com/sfzinstruments/karoryfer.black-and-blue-basses/releases/download/v1.002/Black_And_Blue_Basses_1002.zip" },
        { "biglittle", "Big Little Bass: big and little basses", 251, "https://github.com/sfzinstruments/karoryfer.big-little-bass/releases/download/v1.000/Big_Little_Bass_1000.zip" },
        { "sneakybass", "Sneakybass: double bass, pizzicato", 324, "https://github.com/sfzinstruments/karoryfer.sneakybass/releases/download/v1.000/Sneakybass_v1.000.zip" },
        { "meatbass", "Meatbass: 1958 double bass, arco and pizzicato", 243, "https://github.com/sfzinstruments/karoryfer.meatbass/releases/download/v1.001/Karoryfer.Meatbass.v1.001.zip" },
        { "smolken", "D. Smolken double bass: arco and pizzicato", 252, "https://github.com/sfzinstruments/dsmolken.double-bass/releases/download/v1.001/DSmolken.double_bass.v1.001.zip" } };
    return list;
}

inline juce::File defaultLibrariesRoot()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Redwing").getChildFile ("Bass").getChildFile ("Libraries");
}

// The rest of what tells this sampler apart (Shared/Simple/Sampler*)
namespace spec
{
inline constexpr const char* name = "Bass";
inline constexpr const char* librariesVariable = "DAW_BASS_LIBRARIES";
inline constexpr bool pedal = false, loops = false;
inline constexpr const char* title = "BASS";
inline constexpr const char* code = "BS-01";
inline const juce::Colour accent = soft::green;
inline constexpr const char* folderTitle = "Folder for the bass libraries";
inline constexpr const char* catalogTitle = "Free bass libraries (CC0), downloaded from GitHub";
inline constexpr const char* noLibraries = "No bass libraries yet. Press \"Get samples\" (free, CC0), or put them in ";
inline constexpr const char* credits = "LIBRARIES: KARORYFER LECOLDS, D. SMOLKEN (CC0, SFZINSTRUMENTS.GITHUB.IO)";
}
}
