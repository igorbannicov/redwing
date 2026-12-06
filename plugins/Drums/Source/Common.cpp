#include "Common.h"
#include <fstream>
#include <sstream>

#ifdef _WIN32
 #include <windows.h>
 #include <shlobj.h>
#endif

namespace cx
{
    std::string readFile (const fs::path& path, bool& ok)
    {
        std::string data;
        ok = readFileInto (path, data);
        return data;
    }

    // One read straight into the string: kit WAVs are large
    bool readFileInto (const fs::path& path, std::string& data)
    {
        std::ifstream in (path, std::ios::binary | std::ios::ate);
        if (! in)
            return false;
        data.resize ((size_t) in.tellg());
        in.seekg (0);
        in.read (data.data(), (std::streamsize) data.size());
        return (bool) in;
    }

    bool writeFile (const fs::path& path, const std::string& data)
    {
        std::error_code ec;
        fs::create_directories (path.parent_path(), ec);
        std::ofstream out (path, std::ios::binary | std::ios::trunc);
        out.write (data.data(), (std::streamsize) data.size());
        return (bool) out;
    }

    fs::path documentsFolder()
    {
#ifdef _WIN32
        PWSTR raw = nullptr;
        fs::path result;
        if (SUCCEEDED (SHGetKnownFolderPath (FOLDERID_Documents, 0, nullptr, &raw)))
            result = raw;
        CoTaskMemFree (raw);
        return result;
#else
        const char* home = std::getenv ("HOME");
        return fs::path (home != nullptr ? home : ".") / "Documents";
#endif
    }

    std::string legalFileName (const std::string& name)
    {
        std::string out;
        for (auto c : name)
            out += std::string ("\"#@,;:<>*^|?\\/").find (c) != std::string::npos || (unsigned char) c < 32 ? ' ' : c;
        out = trim (out);
        while (! out.empty() && out.back() == '.')
            out.pop_back();
        return out.empty() ? "Untitled" : out.substr (0, 128);
    }

    int compareNatural (const std::string& a, const std::string& b)
    {
        size_t i = 0, j = 0;
        while (i < a.size() && j < b.size())
        {
            const auto ca = (unsigned char) a[i], cb = (unsigned char) b[j];
            if (std::isdigit (ca) && std::isdigit (cb))
            {
                size_t ei = i, ej = j;
                while (ei < a.size() && std::isdigit ((unsigned char) a[ei])) ++ei;
                while (ej < b.size() && std::isdigit ((unsigned char) b[ej])) ++ej;
                const auto na = std::stoull (a.substr (i, std::min<size_t> (ei - i, 18)));
                const auto nb = std::stoull (b.substr (j, std::min<size_t> (ej - j, 18)));
                if (na != nb) return na < nb ? -1 : 1;
                i = ei;
                j = ej;
                continue;
            }
            const auto la = std::tolower (ca), lb = std::tolower (cb);
            if (la != lb) return la < lb ? -1 : 1;
            ++i;
            ++j;
        }
        if (i < a.size()) return 1;
        if (j < b.size()) return -1;
        return 0;
    }
}
