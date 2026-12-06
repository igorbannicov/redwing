#pragma once

#include "Wav.h"

// Reads WAV, AIFF / AIFC (PCM, float) and FLAC (dr_flac) into float channels, for cabinet impulse responses
namespace AudioFile
{
    bool readFlac (const std::string& bytes, Wav::Audio& out);   // AudioFile.cpp (dr_flac)

    inline uint32_t be32 (const uint8_t* p) { return ((uint32_t) p[0] << 24) | ((uint32_t) p[1] << 16) | ((uint32_t) p[2] << 8) | p[3]; }
    inline uint16_t be16 (const uint8_t* p) { return (uint16_t) ((p[0] << 8) | p[1]); }

    // 80-bit IEEE extended (the AIFF sample rate)
    inline double extended (const uint8_t* p)
    {
        const auto exponent = ((p[0] & 0x7f) << 8) | p[1];
        uint64_t mantissa = 0;
        for (int i = 0; i < 8; ++i) mantissa = (mantissa << 8) | p[2 + i];
        if (exponent == 0 && mantissa == 0) return 0.0;
        const auto v = std::ldexp ((double) mantissa, exponent - 16383 - 63);
        return (p[0] & 0x80) ? -v : v;
    }

    inline bool readAiff (const std::string& data, Wav::Audio& out)
    {
        const auto* p = (const uint8_t*) data.data();
        const auto size = data.size();
        if (size < 12 || std::memcmp (p, "FORM", 4) != 0 || (std::memcmp (p + 8, "AIFF", 4) != 0 && std::memcmp (p + 8, "AIFC", 4) != 0))
            return false;
        const auto aifc = std::memcmp (p + 8, "AIFC", 4) == 0;

        int channels = 0, bits = 0;
        uint32_t frames = 0;
        double rate = 0.0;
        bool isFloat = false, littleEndian = false;
        const uint8_t* samples = nullptr;
        size_t sampleBytes = 0;
        for (size_t pos = 12; pos + 8 <= size;)
        {
            const auto len = (size_t) be32 (p + pos + 4);
            const auto* body = p + pos + 8;
            const auto avail = std::min (len, size - pos - 8);
            if (std::memcmp (p + pos, "COMM", 4) == 0 && avail >= 18)
            {
                channels = be16 (body);
                frames = be32 (body + 2);
                bits = be16 (body + 6);
                rate = extended (body + 8);
                if (aifc && avail >= 22)
                {
                    isFloat = std::memcmp (body + 18, "fl32", 4) == 0 || std::memcmp (body + 18, "FL32", 4) == 0;
                    littleEndian = std::memcmp (body + 18, "sowt", 4) == 0;
                }
            }
            else if (std::memcmp (p + pos, "SSND", 4) == 0 && avail >= 8)
            {
                const auto offset = be32 (body);
                samples = body + 8 + offset;
                sampleBytes = avail - 8 - std::min<size_t> (offset, avail - 8);
            }
            pos += 8 + len + (len & 1);
        }
        if (samples == nullptr || channels < 1 || (isFloat && bits != 32) || (! isFloat && (bits < 8 || bits > 32)))
            return false;

        const auto bytesPer = (size_t) ((bits + 7) / 8);
        frames = (uint32_t) std::min<size_t> (frames, sampleBytes / (bytesPer * (size_t) channels));
        out.channels = channels;
        out.sampleRate = rate;
        out.data.assign ((size_t) channels, std::vector<float> (frames));
        for (uint32_t f = 0; f < frames; ++f)
            for (int c = 0; c < channels; ++c)
            {
                const auto* s = samples + ((size_t) f * channels + c) * bytesPer;
                uint32_t raw = 0;
                for (size_t b = 0; b < bytesPer; ++b)
                    raw = littleEndian ? raw | ((uint32_t) s[b] << (8 * b)) : (raw << 8) | s[b];
                float v;
                if (isFloat)
                    std::memcpy (&v, &raw, 4);
                else
                {
                    const auto shift = 32 - 8 * (int) bytesPer;
                    v = (float) ((double) (int32_t) (raw << shift) / 2147483648.0);
                }
                out.data[(size_t) c][f] = v;
            }
        return true;
    }

    inline bool read (const fs::path& file, Wav::Audio& out)
    {
        bool ok = false;
        const auto bytes = cx::readFile (file, ok);
        if (! ok)
            return false;
        return Wav::read (bytes.data(), bytes.size(), out) || readAiff (bytes, out) || readFlac (bytes, out);
    }
}
