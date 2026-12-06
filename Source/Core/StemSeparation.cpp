#include "StemSeparation.h"
#include <juce_cryptography/juce_cryptography.h>
#include <juce_dsp/juce_dsp.h>
#include <onnxruntime_cxx_api.h>
#include <algorithm>
#include <cmath>

namespace daw
{
namespace
{
// The geometry of HTDemucs: a chunk of 7.8 s, a 4096 point STFT with a hop of 1024 (HTDemucs._spec and _ispec)
constexpr int nfft = 4096, hop = 1024, segment = 343980, freqBins = 2048, frames = 336;
constexpr int pad = hop / 2 * 3, rightPad = pad + frames * hop - segment;
constexpr int paddedLength = segment + pad + rightPad, totalFrames = 1 + paddedLength / hop;
constexpr int outSamples = nfft + hop * (totalFrames - 1), sliceStart = nfft / 2 + pad;
constexpr double modelRate = 44100.0;
constexpr float overlap = 0.25f;

const std::vector<float>& hann()
{
    static const std::vector<float> w = []
    {
        std::vector<float> v ((size_t) nfft);
        for (int n = 0; n < nfft; ++n)
            v[(size_t) n] = 0.5f * (1.0f - (float) std::cos (2.0 * juce::MathConstants<double>::pi * n / nfft));
        return v;
    }();
    return w;
}

// The sum of the squared window over the overlapping frames, which the inverse transform divides by
const std::vector<float>& envelope()
{
    static const std::vector<float> e = []
    {
        std::vector<float> v ((size_t) outSamples, 0.0f);
        for (int t = 0; t < totalFrames; ++t)
            for (int n = 0; n < nfft; ++n)
                v[(size_t) (t * hop + n)] += hann()[(size_t) n] * hann()[(size_t) n];
        return v;
    }();
    return e;
}

using Complex = juce::dsp::Complex<float>;

// [2][segment] -> the "channels as complex" spectrogram [4][freqBins][frames]
void forwardSpectrogram (const std::vector<float>* mix, std::vector<float>& mag)
{
    juce::dsp::FFT fft (12);
    mag.assign ((size_t) 4 * freqBins * frames, 0.0f);
    const float scale = 1.0f / std::sqrt ((float) nfft);
    std::vector<float> x1 ((size_t) paddedLength), x2 ((size_t) paddedLength + nfft);
    std::vector<Complex> in ((size_t) nfft), out ((size_t) nfft);

    for (int c = 0; c < 2; ++c)
    {
        const auto& m = mix[c];
        for (int i = 0; i < segment; ++i)
            x1[(size_t) (pad + i)] = m[(size_t) i];
        for (int i = 1; i <= pad; ++i)
            x1[(size_t) (pad - i)] = m[(size_t) i];
        for (int i = 1; i <= rightPad; ++i)
            x1[(size_t) (pad + segment - 1 + i)] = m[(size_t) (segment - 1 - i)];

        for (int j = 0; j < paddedLength; ++j)
            x2[(size_t) (nfft / 2 + j)] = x1[(size_t) j];
        for (int i = 1; i <= nfft / 2; ++i)
        {
            x2[(size_t) (nfft / 2 - i)] = x1[(size_t) i];
            x2[(size_t) (nfft / 2 + paddedLength - 1 + i)] = x1[(size_t) (paddedLength - 1 - i)];
        }

        for (int k = 0; k < frames; ++k)
        {
            const size_t start = (size_t) (2 * hop + k * hop);
            for (int n = 0; n < nfft; ++n)
                in[(size_t) n] = Complex (x2[start + (size_t) n] * hann()[(size_t) n], 0.0f);
            fft.perform (in.data(), out.data(), false);
            for (int f = 0; f < freqBins; ++f)
            {
                mag[((size_t) (2 * c) * freqBins + (size_t) f) * frames + (size_t) k] = out[(size_t) f].real() * scale;
                mag[((size_t) (2 * c + 1) * freqBins + (size_t) f) * frames + (size_t) k] = out[(size_t) f].imag() * scale;
            }
        }
    }
}

// One source of the network's spectral output, [4][freqBins][frames], back to [2][segment] samples (added into dst)
void inverseSpectrogram (const float* spec, float* dst0, float* dst1)
{
    juce::dsp::FFT fft (12);
    const float iscale = std::sqrt ((float) nfft);
    std::vector<float> acc ((size_t) outSamples);
    std::vector<Complex> in ((size_t) nfft), out ((size_t) nfft);

    for (int c = 0; c < 2; ++c)
    {
        std::fill (acc.begin(), acc.end(), 0.0f);
        const float* re = spec + (size_t) (2 * c) * freqBins * frames;
        const float* im = spec + (size_t) (2 * c + 1) * freqBins * frames;
        for (int t = 0; t < frames; ++t)   // the frames in front of and behind these are zero
        {
            std::fill (in.begin(), in.end(), Complex());
            in[0] = Complex (re[t], 0.0f);
            for (int f = 1; f < freqBins; ++f)
            {
                const Complex v (re[(size_t) f * frames + (size_t) t], im[(size_t) f * frames + (size_t) t]);
                in[(size_t) f] = v;
                in[(size_t) (nfft - f)] = std::conj (v);
            }
            fft.perform (in.data(), out.data(), true);
            float* a = acc.data() + (size_t) (t + 2) * hop;
            for (int n = 0; n < nfft; ++n)
                a[n] += out[(size_t) n].real() * iscale * hann()[(size_t) n];
        }
        float* dst = c == 0 ? dst0 : dst1;
        for (int i = 0; i < segment; ++i)
            dst[i] += acc[(size_t) (sliceStart + i)] / envelope()[(size_t) (sliceStart + i)];
    }
}

// The triangular cross-fade of overlapping chunks (demucs' apply_model)
std::vector<float> transitionWeight()
{
    std::vector<float> w ((size_t) segment);
    const int half = segment / 2;
    for (int i = 0; i < half; ++i)
        w[(size_t) i] = (float) (i + 1);
    for (int i = half; i < segment; ++i)
        w[(size_t) i] = (float) (segment - i);
    const float top = *std::max_element (w.begin(), w.end());
    for (auto& v : w)
        v /= top;
    return w;
}

// numOut samples of the input at a different rate (ratio = input rate / output rate), without the delay of the interpolator
std::vector<float> resample (const float* in, int numIn, double ratio, int numOut)
{
    std::vector<float> out ((size_t) numOut);
    if (std::abs (ratio - 1.0) < 1.0e-9)
    {
        std::copy_n (in, juce::jmin (numIn, numOut), out.begin());
        return out;
    }
    const int latency = (int) std::lround (2.0 / ratio);
    std::vector<float> src ((size_t) numIn + 16, 0.0f), tmp ((size_t) numOut + (size_t) latency);
    std::copy_n (in, numIn, src.begin());
    juce::LagrangeInterpolator resampler;
    resampler.process (ratio, src.data(), tmp.data(), (int) tmp.size());
    std::copy (tmp.begin() + latency, tmp.end(), out.begin());
    return out;
}
}

juce::File StemModel::downloadFile() const
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Redwing").getChildFile ("Models").getChildFile (id + ".onnx");
}

juce::File StemModel::file() const
{
    const auto downloaded = downloadFile();
    if (downloaded.existsAsFile())
        return downloaded;
    return juce::File::getSpecialLocation (juce::File::currentExecutableFile).getSiblingFile ("models").getChildFile (id + ".onnx");
}

juce::String downloadStemModel (const StemModel& m, const std::function<void (float)>& progress)
{
    const auto dest = m.downloadFile();
    const auto part = dest.getSiblingFile (dest.getFileName() + ".part");
    if (! dest.getParentDirectory().createDirectory())
        return TRANS ("Cannot create ") + dest.getParentDirectory().getFullPathName();

    if (part.getSize() != m.approxBytes)
    {
        juce::ChildProcess curl;
        const juce::String url = "https://huggingface.co/HRSadeghi/demucs-onnx/resolve/9128f6ee0f1b8e333b5b8d12613aefb3bebc249a/" + m.id + ".onnx";
#if JUCE_WINDOWS
        const auto curlTool = juce::File::getSpecialLocation (juce::File::windowsSystemDirectory).getChildFile ("curl.exe").getFullPathName();   // not a search of the PATH and the current folder
#else
        const juce::String curlTool = "curl";
#endif
        if (! curl.start (juce::StringArray { curlTool, "-fsSL", "-C", "-", "--retry", "5", "--retry-all-errors", "-o", part.getFullPathName(), url }))
            return TRANS ("Cannot start curl. Install it, or put the model here: ") + dest.getFullPathName();
        while (curl.isRunning())
        {
            progress ((float) part.getSize() / (float) m.approxBytes);
            juce::Thread::sleep (300);
        }
        if (curl.getExitCode() != 0)
            return TRANS ("The download failed. Check the network and try again: it continues where it stopped.");
    }

    progress (1.0f);
    if (part.getSize() != m.approxBytes || juce::SHA256 (part).toHexString() != m.sha256)
    {
        part.deleteFile();
        return TRANS ("The downloaded model is damaged. Try again.");
    }
    if (! part.moveFileTo (dest))
        return TRANS ("Cannot write ") + dest.getFullPathName();
    return {};
}

bool StemModel::installed() const
{
    const auto f = file();
    return f.existsAsFile() && f.getSize() > approxBytes * 9 / 10;
}

const StemModel& stemModel (bool sixStems)
{
    static const StemModel four { "htdemucs", TRANS ("4 stems: drums, bass, vocals, other"),
                                  { "Drums", "Bass", "Other", "Vocals" }, 168683222, "abaac48bc8fd55fa672268c8f13228b9b00f52f0c4cd10945048982eca4643bc" };
    static const StemModel six { "htdemucs_6s", TRANS ("6 stems: drums, bass, vocals, guitar, piano, other"),
                                 { "Drums", "Bass", "Other", "Vocals", "Guitar", "Piano" }, 110396023, "8bf891f10eb208f6fd945f427c8e348ddddef38069d47b8afb7d4aabc24bc15f" };
    return sixStems ? six : four;
}

juce::String separateStems (const StemModel& model, const juce::AudioBuffer<float>& source, int startSample, int numSamples, double sampleRate,
                            Stems& out, const std::function<bool (float)>& progress)
{
    if (! model.installed())
        return TRANS ("The model file is missing: ") + model.file().getFullPathName();
    if (sampleRate <= 0.0 || numSamples < (int) (sampleRate * 0.5))
        return TRANS ("The clip is too short");

    // stereo at 44100 Hz
    const int total = (int) ((double) numSamples * modelRate / sampleRate);
    std::vector<float> wave[2] { std::vector<float> ((size_t) total), std::vector<float> ((size_t) total) };
    for (int c = 0; c < 2; ++c)
        wave[c] = resample (source.getReadPointer (juce::jmin (c, source.getNumChannels() - 1), startSample), numSamples, sampleRate / modelRate, total);

    // demucs normalises by the mean and standard deviation of the mono mix of the whole piece
    double mean = 0.0, var = 0.0;
    for (int i = 0; i < total; ++i)
        mean += 0.5 * ((double) wave[0][(size_t) i] + wave[1][(size_t) i]);
    mean /= total;
    for (int i = 0; i < total; ++i)
    {
        const double d = 0.5 * ((double) wave[0][(size_t) i] + wave[1][(size_t) i]) - mean;
        var += d * d;
    }
    const float gain = (float) (std::sqrt (var / total) + 1.0e-8), offset = (float) mean;

    const int stems = (int) model.stems.size();
    out.names = model.stems;
    out.audio.assign ((size_t) stems, juce::AudioBuffer<float> (2, total));
    for (auto& b : out.audio)
        b.clear();
    std::vector<float> weightSum ((size_t) total, 0.0f);
    const auto weight = transitionWeight();

    const int stride = juce::jmax (1, (int) ((1.0f - overlap) * (float) segment));
    std::vector<int> offsets;
    for (int o = 0; o < total; o += stride)
        offsets.push_back (o);

    Ort::Env env (ORT_LOGGING_LEVEL_ERROR, "redwing");
    std::unique_ptr<Ort::Session> session;
    auto open = [&] (bool gpu)
    {
        Ort::SessionOptions options;
        if (gpu)
        {
            options.DisableMemPattern();
            options.SetExecutionMode (ORT_SEQUENTIAL);
            options.AppendExecutionProvider ("DML");
        }
        else
            options.SetIntraOpNumThreads (juce::jmax (2, juce::SystemStats::getNumPhysicalCpus()));
#if JUCE_WINDOWS
        session = std::make_unique<Ort::Session> (env, model.file().getFullPathName().toWideCharPointer(), options);
#else
        session = std::make_unique<Ort::Session> (env, model.file().getFullPathName().toRawUTF8(), options);
#endif
    };

    std::vector<float> mixData ((size_t) 2 * segment), magData;
    std::vector<float> chunkMix[2] { std::vector<float> ((size_t) segment), std::vector<float> ((size_t) segment) };
    auto memory = Ort::MemoryInfo::CreateCpu (OrtArenaAllocator, OrtMemTypeDefault);
    const char* inNames[] { "mix", "mag" };
    const char* outNames[] { "spec", "wav" };

    auto runChunk = [&] (int chunkOffset)
    {
        const int length = juce::jmin (total - chunkOffset, segment), delta = segment - length, trim = delta / 2;
        const int start = chunkOffset - delta / 2, lo = juce::jmax (0, start), hi = juce::jmin (total, start + segment), at = lo - start;
        for (int c = 0; c < 2; ++c)
        {
            std::fill (chunkMix[c].begin(), chunkMix[c].end(), 0.0f);
            for (int i = lo; i < hi; ++i)
                chunkMix[c][(size_t) (at + i - lo)] = (wave[c][(size_t) i] - offset) / gain;
            std::copy (chunkMix[c].begin(), chunkMix[c].end(), mixData.begin() + (size_t) c * segment);
        }
        forwardSpectrogram (chunkMix, magData);

        const int64_t mixShape[] { 1, 2, segment }, magShape[] { 1, 4, freqBins, frames };
        Ort::Value inputs[] { Ort::Value::CreateTensor<float> (memory, mixData.data(), mixData.size(), mixShape, 3),
                              Ort::Value::CreateTensor<float> (memory, magData.data(), magData.size(), magShape, 4) };
        auto result = session->Run (Ort::RunOptions { nullptr }, inNames, inputs, 2, outNames, 2);

        const auto specShape = result[0].GetTensorTypeAndShapeInfo().GetShape();
        if (specShape.size() != 5 || specShape[1] != stems)
            throw std::runtime_error ((TRANS ("This is not the model of ") + model.id).toStdString());
        const float* spec = result[0].GetTensorData<float>();
        const float* wav = result[1].GetTensorData<float>();

        std::vector<float> channels[2] { std::vector<float> ((size_t) segment), std::vector<float> ((size_t) segment) };
        for (int s = 0; s < stems; ++s)
        {
            // the stem is the sum of the waveform branch and the inverse of the spectral branch
            std::copy_n (wav + ((size_t) s * 2 + 0) * segment, segment, channels[0].begin());
            std::copy_n (wav + ((size_t) s * 2 + 1) * segment, segment, channels[1].begin());
            inverseSpectrogram (spec + (size_t) s * 4 * freqBins * frames, channels[0].data(), channels[1].data());
            for (int c = 0; c < 2; ++c)
            {
                float* dst = out.audio[(size_t) s].getWritePointer (c) + chunkOffset;
                for (int i = 0; i < length; ++i)
                    dst[i] += channels[c][(size_t) (trim + i)] * weight[(size_t) i];
            }
        }
        for (int i = 0; i < length; ++i)
            weightSum[(size_t) (chunkOffset + i)] += weight[(size_t) i];
    };

    try
    {
        bool gpu = true;
        try { open (true); } catch (const Ort::Exception&) { gpu = false; open (false); }

        for (size_t k = 0; k < offsets.size(); ++k)
        {
            if (progress && ! progress ((float) k / (float) offsets.size()))
                return TRANS ("Stopped");
            try
            {
                runChunk (offsets[k]);
            }
            catch (const Ort::Exception&)
            {
                if (! gpu || k > 0)
                    throw;
                gpu = false;   // the graphics card cannot run it: the processor will
                open (false);
                runChunk (offsets[k]);
            }
        }
    }
    catch (const std::exception& e)
    {
        return juce::String (TRANS ("The separation failed: ")) + e.what();
    }

    for (auto& b : out.audio)
        for (int c = 0; c < 2; ++c)
        {
            float* p = b.getWritePointer (c);
            for (int i = 0; i < total; ++i)
                p[i] = p[i] / juce::jmax (weightSum[(size_t) i], 1.0e-9f) * gain + offset;
        }
    if (progress)
        progress (1.0f);
    return {};
}
}
