#pragma once

#include "Common.h"
#include <cstring>

// Minimal WAV reading (PCM 8/16/24/32-bit, float 32/64, also WAVE_FORMAT_EXTENSIBLE) and writing (24-bit PCM)
namespace Wav
{
    struct Audio
    {
        int channels = 0;
        double sampleRate = 0.0;
        std::vector<std::vector<float>> data;   // [channel][sample]
        std::string clmText;                    // contents of a Serum "clm " chunk, if any

        int length() const { return data.empty() ? 0 : (int) data[0].size(); }
    };

    inline uint32_t le32 (const uint8_t* p) { return (uint32_t) p[0] | ((uint32_t) p[1] << 8) | ((uint32_t) p[2] << 16) | ((uint32_t) p[3] << 24); }
    inline uint16_t le16 (const uint8_t* p) { return (uint16_t) (p[0] | (p[1] << 8)); }

#ifdef REDWING_FLAC
    bool readFlac (const void* bytes, size_t numBytes, Audio& out);   // Drums/Source/Flac.cpp
#endif

    // false if this is no WAV (or FLAC, with REDWING_FLAC) we can read
    inline bool read (const void* bytes, size_t numBytes, Audio& out)
    {
        const auto* p = static_cast<const uint8_t*> (bytes);
#ifdef REDWING_FLAC
        if (numBytes >= 4 && std::memcmp (p, "fLaC", 4) == 0)
            return readFlac (bytes, numBytes, out);
#endif
        if (numBytes < 12 || std::memcmp (p, "RIFF", 4) != 0 || std::memcmp (p + 8, "WAVE", 4) != 0)
            return false;

        int format = 0, channels = 0, bits = 0;
        double rate = 0.0;
        const uint8_t* samples = nullptr;
        size_t sampleBytes = 0;

        for (size_t pos = 12; pos + 8 <= numBytes;)
        {
            const auto* id = p + pos;
            const auto len = (size_t) le32 (p + pos + 4);
            const auto* body = p + pos + 8;
            const auto avail = std::min (len, numBytes - pos - 8);

            if (std::memcmp (id, "fmt ", 4) == 0 && avail >= 16)
            {
                format = le16 (body);
                channels = le16 (body + 2);
                rate = le32 (body + 4);
                bits = le16 (body + 14);
                if (format == 0xFFFE && avail >= 26)   // extensible: the real format is in the sub-format GUID
                    format = le16 (body + 24);
            }
            else if (std::memcmp (id, "data", 4) == 0)
            {
                samples = body;
                sampleBytes = avail;
            }
            else if (std::memcmp (id, "clm ", 4) == 0 && avail < 256)
                out.clmText.assign ((const char*) body, avail);

            pos += 8 + len + (len & 1);
        }

        const auto isPcm = format == 1, isFloat = format == 3;
        if (samples == nullptr || channels < 1 || channels > 64 || (! isPcm && ! isFloat)
            || (isPcm && bits != 8 && bits != 16 && bits != 24 && bits != 32) || (isFloat && bits != 32 && bits != 64))
            return false;

        const auto frameBytes = (size_t) channels * (size_t) (bits / 8);
        const auto frames = sampleBytes / frameBytes;
        out.channels = channels;
        out.sampleRate = rate;
        out.data.resize ((size_t) channels);   // keeps the memory of an Audio read before
        for (auto& c : out.data)
            c.resize (frames);

        if (isFloat && bits == 32)   // the common case for drum kits: a plain copy per channel
        {
            for (int ch = 0; ch < channels; ++ch)
            {
                auto* dst = out.data[(size_t) ch].data();
                const auto* s = samples + (size_t) ch * 4;
                for (size_t f = 0; f < frames; ++f, s += frameBytes)
                    std::memcpy (dst + f, s, 4);
            }
            return true;
        }

        for (size_t f = 0; f < frames; ++f)
            for (int ch = 0; ch < channels; ++ch)
            {
                const auto* s = samples + f * frameBytes + (size_t) ch * (size_t) (bits / 8);
                float v = 0.0f;
                if (isFloat && bits == 32)      { float x; std::memcpy (&x, s, 4); v = x; }
                else if (isFloat)               { double x; std::memcpy (&x, s, 8); v = (float) x; }
                else if (bits == 8)             v = ((float) s[0] - 128.0f) / 128.0f;
                else if (bits == 16)            v = (float) (int16_t) le16 (s) / 32768.0f;
                else if (bits == 24)            v = (float) ((int32_t) (((uint32_t) s[0] << 8) | ((uint32_t) s[1] << 16) | ((uint32_t) s[2] << 24)) >> 8) / 8388608.0f;
                else                            v = (float) ((double) (int32_t) le32 (s) / 2147483648.0);
                out.data[(size_t) ch][f] = v;
            }
        return true;
    }

    // 24-bit PCM; channels = data.size()
    inline bool write (const fs::path& file, const std::vector<std::vector<float>>& data, double sampleRate)
    {
        const auto channels = (uint32_t) data.size();
        const auto frames = data.empty() ? 0u : (uint32_t) data[0].size();
        const auto dataBytes = frames * channels * 3u;

        std::string out;
        auto put32 = [&out] (uint32_t v) { for (int i = 0; i < 4; ++i) out += (char) ((v >> (8 * i)) & 0xff); };
        auto put16 = [&out] (uint32_t v) { out += (char) (v & 0xff); out += (char) ((v >> 8) & 0xff); };

        out += "RIFF"; put32 (36 + dataBytes); out += "WAVE";
        out += "fmt "; put32 (16); put16 (1); put16 (channels); put32 ((uint32_t) sampleRate);
        put32 ((uint32_t) sampleRate * channels * 3); put16 (channels * 3); put16 (24);
        out += "data"; put32 (dataBytes);
        out.reserve (out.size() + dataBytes);

        for (uint32_t f = 0; f < frames; ++f)
            for (uint32_t ch = 0; ch < channels; ++ch)
            {
                const auto v = (int32_t) std::lround (cx::clamp (-1.0f, 1.0f, data[ch][f]) * 8388607.0f);
                out += (char) (v & 0xff);
                out += (char) ((v >> 8) & 0xff);
                out += (char) ((v >> 16) & 0xff);
            }
        return cx::writeFile (file, out);
    }
}
