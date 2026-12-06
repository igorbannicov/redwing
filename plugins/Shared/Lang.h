#pragma once

#include "Common.h"
#include "Embedded.h"
#include <map>

// Interface language: chosen in the installer or in a settings file (settings.ini, language=en|ru|ro),
// without that file — the system's language. Translations: Resources/lang/<language>.txt, lines "English" = "Translation";
// strings in the code are English and go through tr().
namespace Lang
{
    inline fs::path settingsFile()
    {
        return cx::appDataFolder() / "Redwing" / "plugins.ini";
    }

    inline std::string current()
    {
        auto language = cx::userLanguage();
        bool ok = false;
        for (auto line : cx::split (cx::readFile (settingsFile(), ok), '\n'))
        {
            line = cx::trim (line);
            if (cx::startsWith (cx::lower (line), "language="))
                language = cx::trim (line.substr (9));
        }
        return language;
    }

    // Takes effect after a restart
    inline void save (const std::string& language)
    {
        cx::writeFile (settingsFile(), "[General]\nlanguage=" + language + "\n");
    }

    inline const std::map<std::string, std::string>& table()
    {
        static const auto map = []
        {
            std::map<std::string, std::string> m;
            const auto name = current() + ".txt";
            for (int i = 0; i < Embedded::ui.count; ++i)
                if (name == Embedded::ui.files[i].name)
                {
                    const std::string text ((const char*) Embedded::ui.files[i].data, Embedded::ui.files[i].size);
                    for (auto line : cx::split (text, '\n'))
                    {
                        // "English" = "Translation"
                        const auto a = line.find ('"'), b = a == std::string::npos ? a : line.find ("\" = \"", a + 1);
                        const auto c = line.rfind ('"');
                        if (a == std::string::npos || b == std::string::npos || c <= b + 4)
                            continue;
                        m[line.substr (a + 1, b - a - 1)] = line.substr (b + 5, c - b - 5);
                    }
                }
            return m;
        }();
        return map;
    }
}

inline std::string tr (const std::string& english)
{
    const auto& t = Lang::table();
    const auto it = t.find (english);
    return it != t.end() ? it->second : english;
}
