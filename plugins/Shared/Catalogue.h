#pragma once

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>

// For Synth and Drums, which have their own Common and Embedded: the language chosen in Redwing (as Shared/Lang.h reads it)
// and the parsing of their catalogues, lines "English" = "Translation"
namespace Catalogue
{
    inline std::filesystem::path settingsFile()
    {
        const auto env = [] (const char* name) { const char* v = std::getenv (name); return std::string (v != nullptr ? v : ""); };
        std::filesystem::path root = env ("DAW_FX_APPDATA");
        if (root.empty())
#ifdef _WIN32
            root = env ("APPDATA");
#else
            root = std::filesystem::path (env ("HOME")) / ".config";
#endif
        return root / "Redwing" / "plugins.ini";
    }

    inline std::string chosen()
    {
        std::ifstream in (settingsFile());
        for (std::string line; std::getline (in, line);)
            if (line.rfind ("language=", 0) == 0)
                return line.substr (9, 2);
        const char* lang = std::getenv ("LANG");
        return lang != nullptr && std::string (lang).size() >= 2 ? std::string (lang, 2) : std::string ("en");
    }

    inline void choose (const std::string& code)
    {
        std::error_code ignored;
        std::filesystem::create_directories (settingsFile().parent_path(), ignored);
        std::ofstream (settingsFile()) << "[General]\nlanguage=" << code << "\n";
    }

    inline std::map<std::string, std::string> parse (const std::string& text)
    {
        const auto unescaped = [] (const std::string& s)
        {
            std::string out;
            for (size_t i = 0; i < s.size(); ++i)
                if (s[i] == '\\' && i + 1 < s.size())
                {
                    ++i;
                    out += s[i] == 'n' ? '\n' : s[i];
                }
                else
                    out += s[i];
            return out;
        };
        std::map<std::string, std::string> m;
        size_t start = 0;
        while (start < text.size())
        {
            auto end = text.find ('\n', start);
            end = end == std::string::npos ? text.size() : end;
            const auto line = text.substr (start, end - start);
            start = end + 1;
            const auto a = line.find ('"'), b = a == std::string::npos ? a : line.find ("\" = \"", a + 1);
            const auto c = line.rfind ('"');
            if (b != std::string::npos && c > b + 4)
                m[unescaped (line.substr (a + 1, b - a - 1))] = unescaped (line.substr (b + 5, c - b - 5));
        }
        return m;
    }
}
