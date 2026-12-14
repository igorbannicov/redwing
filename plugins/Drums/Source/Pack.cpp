// .drumpack packs: a whole kit in one encrypted file (samples at 24 bits, losslessly compressed, with its mics, notes,
// swaps, mixer and credits). Layout:
//   header: "DRUMPAK1", version, the pack's random key sealed with the program's key, where the index is
//   one sealed chunk per hit, then the sealed index (XML: the kit and where each hit is)
// A sealed chunk is AES-256-GCM: nonce, tag, ciphertext. This stops a pack from being opened with ordinary tools and
// shows damage; the key is in the program, so it isn't protection against someone taking the program apart.

#include "DrumKit.h"
#include "PackKey.h"

#ifdef _WIN32
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #include <windows.h>
 #include <bcrypt.h>
#else
 #include <openssl/evp.h>
 #include <openssl/rand.h>
#endif
#include <cstring>
#include <fstream>
#include <sstream>

namespace
{
    constexpr char magic[8] { 'D', 'R', 'U', 'M', 'P', 'A', 'K', '1' };
    constexpr uint32_t formatVersion = 2;   // 2: hits have velTop
    constexpr size_t nonceSize = 12, tagSize = 16, keySize = 32, sealedKeySize = nonceSize + tagSize + keySize;
    constexpr size_t headerSize = sizeof (magic) + 4 + sealedKeySize + 8 + 8;
    using Bytes = std::vector<uint8_t>;

#ifdef _WIN32
    // One per thread: a CNG key handle isn't shared between threads here
    class Cipher
    {
    public:
        explicit Cipher (const uint8_t* key)
        {
            BCryptOpenAlgorithmProvider (&algorithm, BCRYPT_AES_ALGORITHM, nullptr, 0);
            BCryptSetProperty (algorithm, BCRYPT_CHAINING_MODE, (PUCHAR) BCRYPT_CHAIN_MODE_GCM, sizeof (BCRYPT_CHAIN_MODE_GCM), 0);
            BCryptGenerateSymmetricKey (algorithm, &handle, nullptr, 0, (PUCHAR) key, (ULONG) keySize, 0);
        }

        ~Cipher()
        {
            BCryptDestroyKey (handle);
            BCryptCloseAlgorithmProvider (algorithm, 0);
        }

        Cipher (const Cipher&) = delete;
        Cipher& operator= (const Cipher&) = delete;

        Bytes seal (const uint8_t* plain, size_t size) const
        {
            Bytes out (nonceSize + tagSize + size);
            BCryptGenRandom (nullptr, out.data(), (ULONG) nonceSize, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
            auto info = mode (out.data(), out.data() + nonceSize);
            ULONG written = 0;
            BCryptEncrypt (handle, (PUCHAR) plain, (ULONG) size, &info, nullptr, 0, out.data() + nonceSize + tagSize, (ULONG) size, &written, 0);
            return out;
        }

        // False if it's damaged, or sealed with another key
        bool open (const uint8_t* sealed, size_t size, Bytes& plain) const
        {
            if (size < nonceSize + tagSize)
                return false;
            plain.resize (size - nonceSize - tagSize);
            auto info = mode ((PUCHAR) sealed, (PUCHAR) sealed + nonceSize);
            ULONG written = 0;
            return BCRYPT_SUCCESS (BCryptDecrypt (handle, (PUCHAR) sealed + nonceSize + tagSize, (ULONG) plain.size(), &info, nullptr, 0,
                                                  plain.data(), (ULONG) plain.size(), &written, 0));
        }

    private:
        static BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO mode (PUCHAR nonce, PUCHAR tag)
        {
            BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
            BCRYPT_INIT_AUTH_MODE_INFO (info);
            info.pbNonce = nonce;
            info.cbNonce = (ULONG) nonceSize;
            info.pbTag = tag;
            info.cbTag = (ULONG) tagSize;
            return info;
        }

        BCRYPT_ALG_HANDLE algorithm = nullptr;
        BCRYPT_KEY_HANDLE handle = nullptr;
    };
#else
    // The same sealed chunks (nonce, tag, ciphertext) through OpenSSL
    class Cipher
    {
    public:
        explicit Cipher (const uint8_t* k) { std::memcpy (key, k, keySize); }

        Cipher (const Cipher&) = delete;
        Cipher& operator= (const Cipher&) = delete;

        Bytes seal (const uint8_t* plain, size_t size) const
        {
            Bytes out (nonceSize + tagSize + size);
            RAND_bytes (out.data(), (int) nonceSize);
            auto* c = EVP_CIPHER_CTX_new();
            int written = 0;
            EVP_EncryptInit_ex (c, EVP_aes_256_gcm(), nullptr, key, out.data());   // 12-byte nonce is GCM's default
            EVP_EncryptUpdate (c, out.data() + nonceSize + tagSize, &written, plain, (int) size);
            EVP_EncryptFinal_ex (c, out.data() + nonceSize + tagSize + written, &written);
            EVP_CIPHER_CTX_ctrl (c, EVP_CTRL_GCM_GET_TAG, (int) tagSize, out.data() + nonceSize);
            EVP_CIPHER_CTX_free (c);
            return out;
        }

        // False if it's damaged, or sealed with another key
        bool open (const uint8_t* sealed, size_t size, Bytes& plain) const
        {
            if (size < nonceSize + tagSize)
                return false;
            plain.resize (size - nonceSize - tagSize);
            auto* c = EVP_CIPHER_CTX_new();
            int written = 0;
            EVP_DecryptInit_ex (c, EVP_aes_256_gcm(), nullptr, key, sealed);
            EVP_DecryptUpdate (c, plain.data(), &written, sealed + nonceSize + tagSize, (int) plain.size());
            EVP_CIPHER_CTX_ctrl (c, EVP_CTRL_GCM_SET_TAG, (int) tagSize, const_cast<uint8_t*> (sealed + nonceSize));
            const bool ok = EVP_DecryptFinal_ex (c, plain.data() + written, &written) > 0;
            EVP_CIPHER_CTX_free (c);
            return ok;
        }

    private:
        uint8_t key[keySize];
    };
#endif

    // Lossless coding of one channel: blocks of samples, each with the fixed predictor (order 0-4) that leaves the least
    // and its residuals in Rice codes (the method of Shorten and FLAC's fixed subframes)
    constexpr int blockSize = 4096, escape = 32;

    class BitWriter
    {
    public:
        explicit BitWriter (Bytes& o) : out (o) {}

        void bits (uint32_t value, int count)
        {
            while (count > 0)
            {
                const auto n = std::min (count, 24);
                accumulator = (accumulator << n) | ((value >> (count - n)) & ((1u << n) - 1u));
                filled += n;
                count -= n;
                while (filled >= 8)
                {
                    filled -= 8;
                    out.push_back ((uint8_t) (accumulator >> filled));
                }
            }
        }

        void flush()
        {
            if (filled > 0)
                bits (0, 8 - filled);
        }

    private:
        Bytes& out;
        uint64_t accumulator = 0;
        int filled = 0;
    };

    class BitReader
    {
    public:
        BitReader (const uint8_t* d, size_t n) : data (d), size (n) {}

        uint32_t bits (int count)
        {
            uint32_t value = 0;
            while (count > 0)
            {
                if (filled == 0)
                {
                    accumulator = at < size ? data[at] : 0;
                    ++at;
                    filled = 8;
                }
                const auto n = std::min (count, filled);
                filled -= n;
                value = (value << n) | ((accumulator >> filled) & ((1u << n) - 1u));
                count -= n;
            }
            return value;
        }

        bool exhausted() const { return at > size; }

    private:
        const uint8_t* data;
        size_t size, at = 0;
        uint32_t accumulator = 0;
        int filled = 0;
    };

    inline int64_t predict (int order, const int32_t* x, int i)
    {
        switch (order)
        {
            case 1:  return x[i - 1];
            case 2:  return 2 * (int64_t) x[i - 1] - x[i - 2];
            case 3:  return 3 * ((int64_t) x[i - 1] - x[i - 2]) + x[i - 3];
            case 4:  return 4 * ((int64_t) x[i - 1] + x[i - 3]) - 6 * (int64_t) x[i - 2] - x[i - 4];
            default: return 0;
        }
    }

    void encodeChannel (const std::vector<int32_t>& samples, Bytes& out)
    {
        BitWriter w (out);
        for (size_t start = 0; start < samples.size(); start += blockSize)
        {
            const auto n = (int) std::min<size_t> (blockSize, samples.size() - start);
            const auto* x = samples.data() + start;

            int best = 0;
            uint64_t bestSum = ~0ull;
            for (int order = 0; order <= std::min (4, n); ++order)
            {
                uint64_t sum = 0;
                for (int i = order; i < n; ++i)
                    sum += (uint64_t) std::llabs (x[i] - predict (order, x, i));
                if (sum < bestSum)
                {
                    bestSum = sum;
                    best = order;
                }
            }
            int k = 0;
            const auto mean = bestSum / (uint64_t) std::max (1, n - best);
            while (k < 24 && (1ull << k) < mean)
                ++k;

            w.bits ((uint32_t) best, 3);
            w.bits ((uint32_t) k, 5);
            for (int i = 0; i < best; ++i)
                w.bits ((uint32_t) x[i] & 0xffffffu, 24);
            for (int i = best; i < n; ++i)
            {
                const auto residual = (int64_t) x[i] - predict (best, x, i);
                const auto folded = (uint32_t) (residual >= 0 ? residual * 2 : -residual * 2 - 1);
                const auto q = folded >> k;
                if (q < (uint32_t) escape)
                {
                    for (uint32_t b = 0; b < q; ++b)
                        w.bits (1, 1);
                    w.bits (0, 1);
                    w.bits (folded & ((1u << k) - 1u), k);
                }
                else
                {
                    for (int b = 0; b < escape; ++b)
                        w.bits (1, 1);
                    w.bits (folded, 32);
                }
            }
        }
        w.flush();
    }

    bool decodeChannel (const uint8_t* data, size_t size, std::vector<int32_t>& samples)
    {
        BitReader r (data, size);
        for (size_t start = 0; start < samples.size(); start += blockSize)
        {
            const auto n = (int) std::min<size_t> (blockSize, samples.size() - start);
            auto* x = samples.data() + start;
            const auto order = (int) r.bits (3);
            const auto k = (int) r.bits (5);
            if (order > 4 || order > n || k > 24)
                return false;
            for (int i = 0; i < order; ++i)
            {
                const auto v = r.bits (24);
                x[i] = (int32_t) (v << 8) >> 8;
            }
            for (int i = order; i < n; ++i)
            {
                uint32_t q = 0;
                while (q < (uint32_t) escape && r.bits (1) == 1)
                    ++q;
                const auto folded = q == (uint32_t) escape ? r.bits (32) : (q << k) | r.bits (k);
                const auto residual = (folded & 1u) != 0 ? -(int64_t) (folded / 2) - 1 : (int64_t) (folded / 2);
                x[i] = (int32_t) (predict (order, x, i) + residual);
            }
            if (r.exhausted())
                return false;
        }
        return true;
    }

    template <typename T> void put (Bytes& b, T v)
    {
        const auto at = b.size();
        b.resize (at + sizeof (T));
        std::memcpy (b.data() + at, &v, sizeof (T));
    }

    template <typename T> bool take (const Bytes& b, size_t& at, T& v)
    {
        if (at + sizeof (T) > b.size())
            return false;
        std::memcpy (&v, b.data() + at, sizeof (T));
        at += sizeof (T);
        return true;
    }

    // A hit: its numbers, then each channel as 24-bit samples, losslessly
    Bytes encodeHit (const DrumKit::Hit& h)
    {
        Bytes out;
        put (out, h.logPower);
        put (out, (uint8_t) h.loVel);
        put (out, (uint8_t) h.hiVel);
        put (out, (uint8_t) h.velTop);
        for (size_t c = 0; c < h.channelLength.size(); ++c)
        {
            put (out, (int32_t) h.channelLength[c]);
            put (out, h.scale[c]);
            if (h.channelLength[c] == 0)
                continue;
            std::vector<int32_t> samples ((size_t) h.channelLength[c]);
            for (size_t i = 0; i < samples.size(); ++i)
            {
                const auto at = h.offset[c] + i;
                samples[i] = (int32_t) h.data[at] * 256 + (h.low.empty() ? 0 : (int32_t) h.low[at]);
            }
            Bytes coded;
            encodeChannel (samples, coded);
            put (out, (uint32_t) coded.size());
            out.insert (out.end(), coded.begin(), coded.end());
        }
        return out;
    }

    // At the kit's bits: 24 as they are; 16 rounded and cut at -90 dBFS, like any kit loaded at 16
    bool decodeHit (const Bytes& in, uint32_t version, int numChannels, int bits, DrumKit::Hit& hit)
    {
        size_t at = 0;
        uint8_t lo = 0, hi = 0, top = 0;
        if (! take (in, at, hit.logPower) || ! take (in, at, lo) || ! take (in, at, hi) || (version >= 2 && ! take (in, at, top)))
            return false;
        hit.velTop = top;
        hit.loVel = lo;
        hit.hiVel = hi;
        hit.offset.assign ((size_t) numChannels, 0);
        hit.channelLength.assign ((size_t) numChannels, 0);
        hit.scale.assign ((size_t) numChannels, 0.0f);

        std::vector<std::vector<int32_t>> channels ((size_t) numChannels);
        size_t total = 0;
        for (size_t c = 0; c < (size_t) numChannels; ++c)
        {
            int32_t length = 0;
            if (! take (in, at, length) || ! take (in, at, hit.scale[c]) || length < 0)
                return false;
            if (length == 0)
                continue;
            uint32_t codedSize = 0;
            if (! take (in, at, codedSize) || at + codedSize > in.size())
                return false;
            if ((uint64_t) length > (uint64_t) codedSize * 8)
                return false;
            auto& samples = channels[c];
            samples.resize ((size_t) length);
            if (! decodeChannel (in.data() + at, codedSize, samples))
                return false;
            at += codedSize;

            auto keep = length;
            if (bits != 24)
                while (keep > 0 && std::abs ((float) samples[(size_t) keep - 1] / 256.0f * hit.scale[c]) < 3.0e-5f)
                    --keep;
            hit.channelLength[c] = keep;
            hit.offset[c] = total;
            total += (size_t) keep;
            hit.length = std::max (hit.length, keep);
        }

        hit.data.resize (total);
        if (bits == 24)
            hit.low.resize (total);
        for (size_t c = 0; c < (size_t) numChannels; ++c)
            for (int i = 0; i < hit.channelLength[c]; ++i)
            {
                const auto v = channels[c][(size_t) i];
                const auto to = hit.offset[c] + (size_t) i;
                if (bits == 24)
                {
                    hit.data[to] = (int16_t) (v >> 8);
                    hit.low[to] = (uint8_t) (v & 0xff);
                }
                else
                    hit.data[to] = (int16_t) std::min (32767, (v + 128) >> 8);
            }
        return true;
    }

    void programKey (uint8_t* key)
    {
        for (size_t i = 0; i < keySize; ++i)
            key[i] = PackKey::a[i] ^ PackKey::b[i];
    }

    // Opens the file up to its index; `packKey` is what the hits are sealed with
    bool openPack (const fs::path& file, std::ifstream& in, uint8_t* packKey, pugi::xml_document& index, uint32_t& version, std::string& error)
    {
        in.open (file, std::ios::binary);
        char header[headerSize];
        if (! in.read (header, (std::streamsize) headerSize) || std::memcmp (header, magic, sizeof (magic)) != 0)
        {
            error = cx::fromPath (file) + " is not a drum kit pack";
            return false;
        }
        uint64_t indexOffset = 0, indexSize = 0;
        std::memcpy (&version, header + sizeof (magic), 4);
        std::memcpy (&indexOffset, header + sizeof (magic) + 4 + sealedKeySize, 8);
        std::memcpy (&indexSize, header + sizeof (magic) + 4 + sealedKeySize + 8, 8);
        if (version < 1 || version > formatVersion)
        {
            error = cx::fromPath (file) + " needs a newer Drums";
            return false;
        }

        uint8_t master[keySize];
        programKey (master);
        Bytes plainKey;
        if (! Cipher (master).open ((const uint8_t*) header + sizeof (magic) + 4, sealedKeySize, plainKey))
        {
            error = cx::fromPath (file) + " can't be opened: it's damaged or not for this program";
            return false;
        }
        std::memcpy (packKey, plainKey.data(), keySize);

        std::error_code ec;
        const auto fileSize = (uint64_t) fs::file_size (file, ec);
        if (ec || indexOffset > fileSize || indexSize > fileSize - indexOffset)
        {
            error = cx::fromPath (file) + " is damaged";
            return false;
        }
        Bytes sealed ((size_t) indexSize), xml;
        in.seekg ((std::streamoff) indexOffset);
        if (! in.read ((char*) sealed.data(), (std::streamsize) sealed.size()) || ! Cipher (packKey).open (sealed.data(), sealed.size(), xml)
            || ! index.load_buffer (xml.data(), xml.size()) || ! index.child ("pack"))
        {
            error = cx::fromPath (file) + " is damaged";
            return false;
        }
        return true;
    }
}

std::string DrumKit::savePack (const DrumKit& kit, const std::string& name, const std::map<std::string, float>& settings, const fs::path& file,
                               const std::function<void (float)>& progress, const std::atomic<bool>* cancel)
{
    auto temp = file;
    temp += ".part";
    std::ofstream out (temp, std::ios::binary);
    if (! out)
        return "can't write " + cx::fromPath (file);

    uint8_t master[keySize], packKey[keySize];
    programKey (master);
#ifdef _WIN32
    BCryptGenRandom (nullptr, packKey, (ULONG) keySize, BCRYPT_USE_SYSTEM_PREFERRED_RNG);
#else
    RAND_bytes (packKey, (int) keySize);
#endif
    const auto sealedKey = Cipher (master).seal (packKey, keySize);
    out.write (magic, sizeof (magic));
    out.write ((const char*) &formatVersion, 4);
    out.write ((const char*) sealedKey.data(), (std::streamsize) sealedKey.size());
    const char placeholder[16] {};
    out.write (placeholder, 16);

    // The index, filled in as the hits go out
    pugi::xml_document doc;
    auto root = doc.append_child ("pack");
    root.append_attribute ("name") = name.c_str();
    root.append_attribute ("description") = kit.description.c_str();
    root.append_attribute ("rate") = kit.sampleRate;
    for (size_t c = 0; c < kit.channels.size(); ++c)
    {
        auto n = root.append_child ("channel");
        n.append_attribute ("name") = kit.channels[c].c_str();
        n.append_attribute ("pan") = c < kit.pan.size() ? kit.pan[c] : 0.0f;
    }
    for (const auto& line : kit.credits)
        root.append_child ("credit").append_attribute ("text") = line.c_str();
    for (const auto& [id, value] : settings)
    {
        auto p = root.append_child ("PARAM");
        p.append_attribute ("id") = id.c_str();
        p.append_attribute ("value") = value;
    }
    for (int n = 0; n < 128; ++n)
        if (kit.noteToInstrument[(size_t) n] >= 0)
        {
            auto node = root.append_child ("note");
            node.append_attribute ("n") = n;
            node.append_attribute ("i") = kit.noteToInstrument[(size_t) n];
        }

    size_t totalHits = 0, doneHits = 0;
    for (const auto& inst : kit.instruments)
        totalHits += inst.hits.size();

    const auto numThreads = cx::clamp (1, 8, (int) std::thread::hardware_concurrency());
    for (const auto& inst : kit.instruments)
    {
        // Hits in parallel, an instrument at a time, so it's never all in memory twice
        std::vector<Bytes> chunks (inst.hits.size());
        std::atomic<size_t> next { 0 };
        auto worker = [&]
        {
            const Cipher cipher (packKey);
            for (size_t i; (i = next++) < inst.hits.size();)
                if (cancel == nullptr || ! cancel->load())
                {
                    const auto plain = encodeHit (inst.hits[i]);
                    chunks[i] = cipher.seal (plain.data(), plain.size());
                }
        };
        std::vector<std::thread> threads;
        for (int t = 0; t < numThreads; ++t)
            threads.emplace_back (worker);
        for (auto& t : threads)
            t.join();
        if (cancel != nullptr && cancel->load())
        {
            out.close();
            std::error_code ec;
            fs::remove (temp, ec);   // NOSONAR: the user chooses where to save
            return "cancelled";
        }

        auto node = root.append_child ("instrument");
        node.append_attribute ("name") = inst.name.c_str();
        node.append_attribute ("piece") = DrumKit::pieceOf (inst).c_str();
        node.append_attribute ("group") = inst.group.c_str();
        node.append_attribute ("layers") = inst.velocityLayers;
        node.append_attribute ("veltrack") = inst.ampVeltrack;
        std::string main;
        for (auto m : inst.main)
            main += m ? '1' : '0';
        node.append_attribute ("main") = main.c_str();
        std::string where;
        for (const auto& chunk : chunks)
        {
            where += std::to_string ((uint64_t) out.tellp()) + ":" + std::to_string (chunk.size()) + " ";
            out.write ((const char*) chunk.data(), (std::streamsize) chunk.size());
        }
        node.append_attribute ("hits") = where.c_str();

        doneHits += chunks.size();
        if (progress)
            progress ((float) doneHits / (float) std::max<size_t> (1, totalHits));
    }

    std::ostringstream xml;
    doc.save (xml, "", pugi::format_raw);
    const auto text = xml.str();
    const auto sealedIndex = Cipher (packKey).seal ((const uint8_t*) text.data(), text.size());
    const auto indexOffset = (uint64_t) out.tellp();
    const auto indexSize = (uint64_t) sealedIndex.size();
    out.write ((const char*) sealedIndex.data(), (std::streamsize) sealedIndex.size());
    out.seekp ((std::streamoff) (sizeof (magic) + 4 + sealedKeySize));
    out.write ((const char*) &indexOffset, 8);
    out.write ((const char*) &indexSize, 8);
    out.close();
    if (! out)
        return "can't write " + cx::fromPath (file);

    std::error_code ec;
    fs::remove (file, ec);   // NOSONAR: the user chooses where to save
    fs::rename (temp, file, ec);   // NOSONAR: the user chooses where to save
    return ec ? "can't write " + cx::fromPath (file) : std::string();
}

std::unique_ptr<DrumKit> DrumKit::loadPack (const fs::path& file, std::string& error, const std::atomic<bool>* cancel)
{
    std::ifstream in;
    uint8_t packKey[keySize];
    pugi::xml_document doc;
    uint32_t version = 0;
    if (! openPack (file, in, packKey, doc, version, error))
        return nullptr;
    const auto root = doc.child ("pack");

    auto kit = std::make_unique<DrumKit>();
    kit->name = root.attribute ("name").as_string();
    kit->description = root.attribute ("description").as_string();
    kit->sampleRate = root.attribute ("rate").as_double (44100.0);
    kit->noteToInstrument.fill (-1);
    for (auto c : root.children ("channel"))
    {
        kit->channels.push_back (c.attribute ("name").as_string());
        kit->pan.push_back (c.attribute ("pan").as_float());
    }
    for (auto c : root.children ("credit"))
        kit->credits.push_back (c.attribute ("text").as_string());
    for (auto p : root.children ("PARAM"))
        kit->settings[p.attribute ("id").as_string()] = p.attribute ("value").as_float();
    for (auto n : root.children ("note"))
    {
        const auto note = n.attribute ("n").as_int (-1);
        if (note >= 0 && note < 128)
            kit->noteToInstrument[(size_t) note] = n.attribute ("i").as_int (-1);
    }

    auto reject = [&error, &file]() -> std::unique_ptr<DrumKit>
    {
        error = cx::fromPath (file) + " is damaged";
        return nullptr;
    };
    std::error_code sizeError;
    const auto fileSize = (uint64_t) fs::file_size (file, sizeError);
    if (sizeError)
        return reject();

    struct Where { uint64_t offset; size_t size; };
    std::vector<std::vector<Where>> places;
    for (auto node : root.children ("instrument"))
    {
        Instrument inst;
        inst.name = node.attribute ("name").as_string();
        inst.piece = node.attribute ("piece").as_string();
        inst.group = node.attribute ("group").as_string();
        inst.velocityLayers = node.attribute ("layers").as_bool();
        inst.ampVeltrack = node.attribute ("veltrack").as_float (1.0f);
        for (const auto* m = node.attribute ("main").as_string(); *m != 0; ++m)
            inst.main.push_back (*m == '1' ? 1 : 0);
        std::vector<Where> where;
        for (const auto& item : cx::split (node.attribute ("hits").as_string(), ' '))
            if (const auto colon = item.find (':'); colon != std::string::npos)
            {
                const auto offset = std::strtoull (item.c_str(), nullptr, 10), size = std::strtoull (item.c_str() + colon + 1, nullptr, 10);
                if (offset > fileSize || size > fileSize - offset)
                    return reject();
                where.push_back ({ offset, (size_t) size });
            }
        inst.hits.resize (where.size());
        kit->instruments.push_back (std::move (inst));
        places.push_back (std::move (where));
    }

    const auto numChannels = kit->numChannels();
    if (numChannels == 0 || numChannels > 32 || kit->sampleRate <= 0.0 || kit->instruments.empty())
        return reject();
    for (const auto& inst : kit->instruments)
        if (inst.hits.empty() || (int) inst.main.size() != numChannels)
            return reject();
    for (const auto i : kit->noteToInstrument)
        if (i < -1 || i >= (int) kit->instruments.size())
            return reject();

    const auto bits = storageBits.load();
    std::atomic<int> next { 0 };
    std::atomic<bool> damaged { false };
    auto worker = [&]
    {
        std::ifstream reader (file, std::ios::binary);
        const Cipher cipher (packKey);
        Bytes sealed, plain;
        for (int i; (i = next++) < (int) kit->instruments.size();)
            for (size_t h = 0; h < places[(size_t) i].size(); ++h)
            {
                if (damaged || (cancel != nullptr && cancel->load()))
                    return;
                const auto& where = places[(size_t) i][h];
                sealed.resize (where.size);
                reader.seekg ((std::streamoff) where.offset);
                if (! reader.read ((char*) sealed.data(), (std::streamsize) sealed.size()) || ! cipher.open (sealed.data(), sealed.size(), plain)
                    || ! decodeHit (plain, version, numChannels, bits, kit->instruments[(size_t) i].hits[h]))
                {
                    damaged = true;
                    return;
                }
            }
    };
    std::vector<std::thread> threads;
    for (int t = 0; t < cx::clamp (1, 8, (int) std::thread::hardware_concurrency()); ++t)
        threads.emplace_back (worker);
    for (auto& t : threads)
        t.join();

    if (cancel != nullptr && cancel->load())
    {
        error = "cancelled";
        return nullptr;
    }
    if (damaged)
    {
        error = cx::fromPath (file) + " is damaged";
        return nullptr;
    }
    return kit;
}

std::vector<DrumKit::PieceInfo> DrumKit::listPackPieces (const fs::path& file)
{
    std::vector<PieceInfo> out;
    std::ifstream in;
    uint8_t packKey[keySize];
    pugi::xml_document doc;
    std::string error;
    uint32_t version = 0;
    if (openPack (file, in, packKey, doc, version, error))
        for (auto node : doc.child ("pack").children ("instrument"))
        {
            const std::string key = node.attribute ("piece").as_string();
            if (std::none_of (out.begin(), out.end(), [&key] (const PieceInfo& p) { return p.key == key; }))
                out.push_back ({ key, cx::lower (cx::fromPath (file)) + "|" + key });
        }
    return out;
}
