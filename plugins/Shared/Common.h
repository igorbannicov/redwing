#pragma once

// Small helpers shared by the DSP, the presets and the editor. No framework types here, so the engine also
// builds into the offline render tool.

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace fs = std::filesystem;

namespace cx
{
    constexpr float pi = 3.14159265358979323846f;
    constexpr float twoPi = 2.0f * pi;
    constexpr float sqrt2 = 1.41421356237309504880f;

    template <typename T> T clamp (T lo, T hi, T v) { return v < lo ? lo : (hi < v ? hi : v); }

    inline float dbToGain (float db)                  { return db > -100.0f ? std::pow (10.0f, db * 0.05f) : 0.0f; }
    inline float gainToDb (float g, float floor = -100.0f) { return g > 0.0f ? std::max (floor, 20.0f * std::log10 (g)) : floor; }

    inline uint32_t millis()
    {
        using namespace std::chrono;
        return (uint32_t) duration_cast<milliseconds> (steady_clock::now().time_since_epoch()).count();
    }

    inline double millisHiRes()
    {
        using namespace std::chrono;
        return duration<double, std::milli> (steady_clock::now().time_since_epoch()).count();
    }

    // Small fast generator (xorshift), one per user, so the audio thread never shares state
    struct Random
    {
        explicit Random (uint64_t seed = 0) : state (seed != 0 ? seed : (uint64_t) std::chrono::high_resolution_clock::now().time_since_epoch().count() | 1u) {}

        uint32_t next()
        {
            state ^= state << 13;
            state ^= state >> 7;
            state ^= state << 17;
            return (uint32_t) (state >> 32);
        }

        float nextFloat()         { return (float) (next() >> 8) * (1.0f / 16777216.0f); }   // 0..1
        int nextInt (int maxExcl) { return maxExcl > 0 ? (int) (next() % (uint32_t) maxExcl) : 0; }

    private:
        uint64_t state;
    };

    // Strings are UTF-8 std::string everywhere
    inline std::string lower (std::string s)
    {
        for (auto& c : s)
            if (c >= 'A' && c <= 'Z') c = (char) (c - 'A' + 'a');
        return s;
    }

    inline std::string upper (std::string s)
    {
        for (size_t i = 0; i < s.size(); ++i)
        {
            const auto c = (unsigned char) s[i], d = i + 1 < s.size() ? (unsigned char) s[i + 1] : (unsigned char) 0;
            auto two = [&] (unsigned char first, unsigned char second) { s[i] = (char) first; s[i + 1] = (char) second; ++i; };
            if (c >= 'a' && c <= 'z')                  s[i] = (char) (c - 'a' + 'A');
            else if (c == 0xd0 && d >= 0xb0 && d <= 0xbf)   two (0xd0, (unsigned char) (d - 0x20));   // Cyrillic
            else if (c == 0xd1 && d >= 0x80 && d <= 0x8f)   two (0xd0, (unsigned char) (d + 0x20));
            else if (c == 0xd1 && d == 0x91)                two (0xd0, 0x81);
            else if (c == 0xc4 && d == 0x83)                two (0xc4, 0x82);                         // Romanian
            else if (c == 0xc3 && (d == 0xa2 || d == 0xae)) two (0xc3, (unsigned char) (d - 0x20));
            else if (c == 0xc8 && (d == 0x99 || d == 0x9b)) two (0xc8, (unsigned char) (d - 1));
        }
        return s;
    }

    inline std::string trim (const std::string& s)
    {
        const auto a = s.find_first_not_of (" \t\r\n");
        if (a == std::string::npos) return {};
        return s.substr (a, s.find_last_not_of (" \t\r\n") - a + 1);
    }

    inline bool contains (const std::string& s, const std::string& part) { return s.find (part) != std::string::npos; }
    inline bool startsWith (const std::string& s, const std::string& p)   { return s.rfind (p, 0) == 0; }

    inline std::vector<std::string> split (const std::string& s, char sep)
    {
        std::vector<std::string> out;
        std::string cur;
        for (auto c : s)
        {
            if (c == sep) { out.push_back (cur); cur.clear(); }
            else cur += c;
        }
        out.push_back (cur);
        return out;
    }

    // Like printf("%.*f"), for value labels
    inline std::string fixed (double v, int decimals)
    {
        char buf[64];
        std::snprintf (buf, sizeof (buf), "%.*f", decimals, v);
        return buf;
    }

    inline int roundInt (double v) { return (int) std::lround (v); }

    // Paths: UTF-8 in our code, wide on Windows
#ifdef __cpp_char8_t
    inline fs::path toPath (const std::string& utf8) { return fs::path (std::u8string (utf8.begin(), utf8.end())); }
#else
    inline fs::path toPath (const std::string& utf8) { return fs::u8path (utf8); }
#endif
    inline std::string fromPath (const fs::path& p)  { auto s = p.u8string(); return std::string (s.begin(), s.end()); }

    std::string readFile (const fs::path&, bool& ok);
    bool readFileInto (const fs::path&, std::string& data);   // reuses the string's memory
    bool writeFile (const fs::path&, const std::string& data);
    fs::path documentsFolder();
    fs::path appDataFolder();          // %APPDATA% (roaming)
    fs::path vst3Folder();             // C:\Program Files\Common Files\VST3, on Linux ~/.vst3
    fs::path musicFolder();            // the user's Music
    fs::path chooseVst3 (void* ownerHwnd);   // file dialog picking a .vst3 bundle (a folder) or file; empty if cancelled
    std::string userLanguage();        // "en", "ru", "ro"... from Windows
    std::string legalFileName (const std::string&);

    // "Natural" order: numbers inside names compare by value ("Pad 2" < "Pad 10"), letters ignore case
    int compareNatural (const std::string& a, const std::string& b);
}
