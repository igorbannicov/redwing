#pragma once

#include "../Embedded.h"
#include "../../../Shared/Catalogue.h"
#include <cstring>

// English is the key, translations are Resources/lang/<code>.txt. Preset, wavetable and parameter names a DAW shows stay.
inline const char* tr (const char* english)
{
    static const auto table = []
    {
        const auto name = Catalogue::chosen() + ".txt";
        for (int i = 0; i < Embedded::lang.count; ++i)
            if (name == Embedded::lang.files[i].name)
                return Catalogue::parse (std::string ((const char*) Embedded::lang.files[i].data, Embedded::lang.files[i].size));
        return std::map<std::string, std::string>();
    }();
    const auto it = table.find (english);
    return it == table.end() ? english : it->second.c_str();
}
