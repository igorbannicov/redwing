#include "AudioFile.h"

#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_STDIO
#include "../libs/dr_flac.h"

bool AudioFile::readFlac (const std::string& bytes, Wav::Audio& out)
{
    unsigned int channels = 0, rate = 0;
    drflac_uint64 frames = 0;
    auto* samples = drflac_open_memory_and_read_pcm_frames_f32 (bytes.data(), bytes.size(), &channels, &rate, &frames, nullptr);
    if (samples == nullptr)
        return false;
    out.channels = (int) channels;
    out.sampleRate = rate;
    out.data.assign (channels, std::vector<float> ((size_t) frames));
    for (size_t f = 0; f < (size_t) frames; ++f)
        for (unsigned c = 0; c < channels; ++c)
            out.data[c][f] = samples[f * channels + c];
    drflac_free (samples, nullptr);
    return true;
}
