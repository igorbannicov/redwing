// FLAC samples for SFZ kits, through dr_flac (public domain / MIT-0, libs/dr_flac.h)

#include "../../Shared/Wav.h"

#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_STDIO
#include "../../libs/dr_flac.h"

bool Wav::readFlac (const void* bytes, size_t numBytes, Audio& out)
{
    unsigned int channels = 0, rate = 0;
    drflac_uint64 frames = 0;
    auto* interleaved = drflac_open_memory_and_read_pcm_frames_f32 (bytes, numBytes, &channels, &rate, &frames, nullptr);
    if (interleaved == nullptr)
        return false;

    out.channels = (int) channels;
    out.sampleRate = (double) rate;
    out.data.resize (channels);
    for (unsigned int c = 0; c < channels; ++c)
    {
        auto& d = out.data[c];
        d.resize ((size_t) frames);
        for (size_t i = 0; i < d.size(); ++i)
            d[i] = interleaved[i * channels + c];
    }
    drflac_free (interleaved, nullptr);
    return true;
}
