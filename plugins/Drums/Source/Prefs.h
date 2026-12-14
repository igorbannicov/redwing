#pragma once

// Drums's own settings, for the app and the plugin alike: %LOCALAPPDATA%\Drums\preferences.ini (key=value). Not per project.

#include "../../Shared/Common.h"
#include <cstdlib>
#include <fstream>
#include <map>
#include <mutex>

namespace Prefs
{
    inline fs::path file()
    {
#ifndef _WIN32
        const char* home = std::getenv ("HOME");
        return fs::path (home != nullptr ? home : ".") / ".config" / "Redwing" / "Drums" / "preferences.ini";
#else
        wchar_t* local = nullptr;
        size_t size = 0;
        _wdupenv_s (&local, &size, L"LOCALAPPDATA");
        const auto folder = fs::path (local != nullptr ? local : L".");
        free (local);
        return folder / L"Redwing" / L"Drums" / L"preferences.ini";
#endif
    }

    struct Store
    {
        std::mutex lock;
        std::map<std::string, std::string> values;

        Store()
        {
            std::ifstream in (file());
            for (std::string line; std::getline (in, line);)
                if (const auto at = line.find ('='); at != std::string::npos)
                    values[line.substr (0, at)] = cx::trim (line.substr (at + 1));
        }
    };

    inline Store& store()
    {
        static Store s;
        return s;
    }

    inline std::string get (const std::string& key, const std::string& fallback = {})
    {
        auto& s = store();
        const std::scoped_lock l (s.lock);
        const auto it = s.values.find (key);
        return it != s.values.end() && ! it->second.empty() ? it->second : fallback;
    }

    inline void set (const std::string& key, const std::string& value)
    {
        auto& s = store();
        const std::scoped_lock l (s.lock);
        s.values[key] = value;
        std::error_code ec;
        fs::create_directories (file().parent_path(), ec);
        std::ofstream out (file(), std::ios::trunc);
        for (const auto& [k, v] : s.values)
            out << k << "=" << v << "\n";
    }

    // 16 or 24: how kits are kept in memory
    inline int sampleBits() { return get ("sampleBits") == "24" ? 24 : 16; }
}
