#include "Media.h"
#include <array>

namespace daw
{
void Media::load (juce::AudioFormatManager& formats)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));
    if (reader == nullptr || reader->lengthInSamples <= 0 || reader->lengthInSamples > 400000000)   // about 2.3 hours at 48 kHz
    {
        failed = true;
        return;
    }

    rate = reader->sampleRate;
    length = reader->lengthInSamples;
    const int channels = (int) juce::jmin (2u, reader->numChannels);
    const juce::int64 need = length * channels * (juce::int64) sizeof (float);
    if (loadedBytes.load() + need > budgetBytes)
    {
        tooBig = true;
        failed = true;
        return;
    }
    bytes = need;
    loadedBytes += need;
    data.setSize (channels, (int) length);
    if (! reader->read (&data, 0, (int) length, 0, true, channels > 1))
    {
        failed = true;
        return;
    }

    const auto bins = (size_t) ((data.getNumSamples() + binSize - 1) / binSize);
    binMin.assign (bins, 0.0f);
    binMax.assign (bins, 0.0f);
    for (size_t b = 0; b < bins; ++b)
    {
        const int s0 = (int) b * binSize, s1 = (int) juce::jmin<juce::int64> (length, s0 + binSize);
        float lo = 0.0f, hi = 0.0f;
        for (int c = 0; c < channels; ++c)
        {
            auto* p = data.getReadPointer (c);
            for (int i = s0; i < s1; ++i)
            {
                lo = juce::jmin (lo, p[i]);
                hi = juce::jmax (hi, p[i]);
            }
        }
        binMin[b] = lo;
        binMax[b] = hi;
    }
    ready = true;
}

void Media::draw (juce::Graphics& g, juce::Rectangle<int> area, double from, double to, float gain) const
{
    if (! ready || area.isEmpty() || to <= from)
        return;

    const float mid = (float) area.getCentreY();
    const double perPixel = (to - from) / (double) area.getWidth();

    for (int x = 0; x < area.getWidth(); ++x)
    {
        const auto s0 = (juce::int64) (from + perPixel * x);
        const auto s1 = juce::jmax (s0 + 1, (juce::int64) (from + perPixel * (x + 1)));
        if (s1 <= 0 || s0 >= length)
            continue;
        const auto a = juce::jmax<juce::int64> (0, s0), b = juce::jmin<juce::int64> (length, s1);

        float lo = 0.0f, hi = 0.0f;
        if (b - a > binSize * 2)
        {
            for (auto bin = a / binSize; bin <= (b - 1) / binSize; ++bin)
            {
                lo = juce::jmin (lo, binMin[(size_t) bin]);
                hi = juce::jmax (hi, binMax[(size_t) bin]);
            }
        }
        else
        {
            for (int c = 0; c < data.getNumChannels(); ++c)
            {
                auto* p = data.getReadPointer (c);
                for (auto i = a; i < b; ++i)
                {
                    lo = juce::jmin (lo, p[i]);
                    hi = juce::jmax (hi, p[i]);
                }
            }
        }
        const float top = mid - juce::jlimit (-1.0f, 1.0f, hi * gain) * (float) area.getHeight() * 0.5f;
        const float bottom = mid - juce::jlimit (-1.0f, 1.0f, lo * gain) * (float) area.getHeight() * 0.5f;
        g.fillRect ((float) (area.getX() + x), top, 1.0f, juce::jmax (1.0f, bottom - top));
    }
}

double Media::bandHz (int band) const
{
    return specLowHz * std::pow (bandTop() / specLowHz, ((double) band + 0.5) / (double) specBands);
}

double Media::hzHeight (double hz) const
{
    return std::log (hz / specLowHz) / std::log (bandTop() / specLowHz);
}

float Media::bandDb (juce::int64 frame, int band) const
{
    const auto i = frame * specBands + band;
    return i >= 0 && i < (juce::int64) spec.size() ? (float) spec[(size_t) i] / 2.55f - 100.0f : -100.0f;
}

void Media::drawSpectrum (juce::Graphics& g, juce::Rectangle<int> area, double from, double to, float gain) const
{
    if (! ready || specState != 2 || area.isEmpty() || to <= from)
        return;

    static const auto palette = []
    {
        std::array<juce::Colour, 256> p;
        const juce::Colour stops[] { juce::Colour (0xff04030f), juce::Colour (0xff2a0a5e), juce::Colour (0xff8a1f6b), juce::Colour (0xffe0502f),
                                     juce::Colour (0xfff7b32b), juce::Colour (0xfffcfdbf) };
        for (int i = 0; i < 256; ++i)
        {
            const float t = (float) i / 255.0f * 5.0f;
            const int k = juce::jmin (4, (int) t);
            p[(size_t) i] = stops[k].interpolatedWith (stops[k + 1], t - (float) k);
        }
        return p;
    }();

    const int w = area.getWidth(), h = area.getHeight();
    juce::Image image (juce::Image::ARGB, w, h, false);
    {
        juce::Image::BitmapData pixels (image, juce::Image::BitmapData::writeOnly);
        const double perPixel = (to - from) / (double) w;
        const float gainDb = juce::Decibels::gainToDecibels (gain, -100.0f);
        const auto frames = specFrames();
        for (int x = 0; x < w; ++x)
        {
            const double s0 = from + perPixel * x, s1 = from + perPixel * (x + 1);
            const auto f0 = (juce::int64) std::floor (s0 / specHop + 0.5), f1 = juce::jmax (f0, (juce::int64) std::floor (s1 / specHop + 0.5) - 1);
            const bool inside = s1 > 0 && s0 < (double) length && frames > 0;
            const auto step = juce::jmax<juce::int64> (1, (f1 - f0 + 1) / 4);   // a zoomed out pixel looks at a few of its frames only
            for (int y = 0; y < h; ++y)
            {
                if (! inside)
                {
                    pixels.setPixelColour (x, y, palette[0]);
                    continue;
                }
                const int band = juce::jlimit (0, specBands - 1, (int) ((double) (h - 1 - y) / (double) h * specBands));
                float db = -100.0f;
                for (auto f = f0; f <= f1; f += step)
                    db = juce::jmax (db, bandDb (juce::jlimit<juce::int64> (0, frames - 1, f), band));
                pixels.setPixelColour (x, y, palette[(size_t) juce::jlimit (0, 255, (int) std::lround ((db + gainDb + 90.0f) / 90.0f * 255.0f))]);
            }
        }
    }
    g.setOpacity (1.0f);
    g.drawImageAt (image, area.getX(), area.getY());
}

MediaPool::MediaPool()
{
    formats.registerBasicFormats();
}

MediaPool::~MediaPool()
{
    *alive = false;
    pool.removeAllJobs (true, 5000);
}

void MediaPool::trim (const std::set<juce::String>& used)
{
    for (auto it = items.begin(); it != items.end();)
        if (used.count (it->first) == 0 && it->second.use_count() == 1)
            it = items.erase (it);
        else
            ++it;
}

void MediaPool::needSpectrogram (const std::shared_ptr<Media>& media)
{
    int expected = 0;
    if (! media->ready || ! media->specState.compare_exchange_strong (expected, 1))
        return;
    pool.addJob ([this, media, weak = std::weak_ptr<bool> (alive)]
    {
        media->computeSpectrogram();
        juce::MessageManager::callAsync ([this, weak]
        {
            if (auto a = weak.lock(); a != nullptr && *a && onLoaded)
                onLoaded();
        });
    });
}

std::shared_ptr<Media> MediaPool::get (const juce::File& file)
{
    const auto key = file.getFullPathName();
    if (auto it = items.find (key); it != items.end())
        return it->second;

    auto media = std::make_shared<Media> (file);
    items[key] = media;
    pool.addJob ([this, media, weak = std::weak_ptr<bool> (alive)]
    {
        media->load (formats);
        juce::MessageManager::callAsync ([this, weak]
        {
            if (auto a = weak.lock(); a != nullptr && *a && onLoaded)
                onLoaded();
        });
    });
    return media;
}
}
