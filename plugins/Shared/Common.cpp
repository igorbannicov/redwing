#include "Common.h"
#include <fstream>
#include <sstream>

#ifdef _WIN32
 #include <windows.h>
 #include <shlobj.h>
 #include <shobjidl.h>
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

#ifndef _WIN32
    namespace
    {
        fs::path homeFolder()
        {
            const char* home = std::getenv ("HOME");
            return home != nullptr ? home : ".";
        }

        // The folders' names are localised: ~/.config/user-dirs.dirs has lines like XDG_MUSIC_DIR="$HOME/Music"
        fs::path userFolder (const std::string& key, const char* fallback)
        {
            bool ok = false;
            for (const auto& line : split (readFile (homeFolder() / ".config" / "user-dirs.dirs", ok), '\n'))
                if (const auto prefix = "XDG_" + key + "_DIR=\"$HOME/"; startsWith (line, prefix) && line.back() == '"')
                    return homeFolder() / toPath (line.substr (prefix.size(), line.size() - prefix.size() - 1));
            return homeFolder() / fallback;
        }
    }
#endif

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
        return userFolder ("DOCUMENTS", "Documents");
#endif
    }

    static fs::path knownFolder ([[maybe_unused]] int which)
    {
#ifdef _WIN32
        const KNOWNFOLDERID* ids[] { &FOLDERID_RoamingAppData, &FOLDERID_ProgramFilesCommon, &FOLDERID_Music };
        PWSTR raw = nullptr;
        fs::path result;
        if (SUCCEEDED (SHGetKnownFolderPath (*ids[which], 0, nullptr, &raw)))
            result = raw;
        CoTaskMemFree (raw);
        return result;
#else
        return which == 0 ? homeFolder() / ".config" : which == 2 ? userFolder ("MUSIC", "Music") : fs::path();
#endif
    }

    // DAW_FX_APPDATA moves it (the checks run against a scratch folder, not the real settings)
    fs::path appDataFolder()
    {
        if (const char* moved = std::getenv ("DAW_FX_APPDATA"); moved != nullptr && *moved != 0)
            return toPath (moved);
        return knownFolder (0);
    }
    fs::path vst3Folder()
    {
#ifdef _WIN32
        return knownFolder (1) / "VST3";
#else
        return homeFolder() / ".vst3";
#endif
    }
    fs::path musicFolder()       { return knownFolder (2); }

#ifdef _WIN32
    namespace
    {
        // A VST3 bundle is a folder, so a file dialog walks into it: going into a folder named *.vst3 picks it instead
        class BundlePicker final : public IFileDialogEvents
        {
        public:
            fs::path bundle;

            HRESULT STDMETHODCALLTYPE QueryInterface (REFIID riid, void** out) override
            {
                if (riid == IID_IUnknown || riid == __uuidof (IFileDialogEvents))
                {
                    *out = static_cast<IFileDialogEvents*> (this);
                    return S_OK;
                }
                *out = nullptr;
                return E_NOINTERFACE;
            }
            ULONG STDMETHODCALLTYPE AddRef() override { return 1; }    // lives on the stack of chooseVst3()
            ULONG STDMETHODCALLTYPE Release() override { return 1; }

            HRESULT STDMETHODCALLTYPE OnFolderChanging (IFileDialog* dialog, IShellItem* folder) override
            {
                PWSTR name = nullptr;
                if (FAILED (folder->GetDisplayName (SIGDN_FILESYSPATH, &name)))
                    return S_OK;
                const fs::path path (name);
                CoTaskMemFree (name);
                if (_wcsicmp (path.extension().c_str(), L".vst3") != 0)
                    return S_OK;
                bundle = path;
                dialog->Close (S_OK);
                return E_FAIL;   // don't go in
            }

            HRESULT STDMETHODCALLTYPE OnFileOk (IFileDialog*) override { return S_OK; }
            HRESULT STDMETHODCALLTYPE OnFolderChange (IFileDialog*) override { return S_OK; }
            HRESULT STDMETHODCALLTYPE OnSelectionChange (IFileDialog*) override { return S_OK; }
            HRESULT STDMETHODCALLTYPE OnShareViolation (IFileDialog*, IShellItem*, FDE_SHAREVIOLATION_RESPONSE*) override { return S_OK; }
            HRESULT STDMETHODCALLTYPE OnTypeChange (IFileDialog*) override { return S_OK; }
            HRESULT STDMETHODCALLTYPE OnOverwrite (IFileDialog*, IShellItem*, FDE_OVERWRITE_RESPONSE*) override { return S_OK; }
        };
    }

    fs::path chooseVst3 (void* ownerHwnd)
    {
        IFileOpenDialog* dialog = nullptr;
        if (FAILED (CoCreateInstance (CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS (&dialog))))
            return {};

        const COMDLG_FILTERSPEC filter { L"VST3", L"*.vst3" };
        dialog->SetFileTypes (1, &filter);
        BundlePicker picker;
        DWORD cookie = 0;
        dialog->Advise (&picker, &cookie);

        fs::path chosen;
        if (SUCCEEDED (dialog->Show ((HWND) ownerHwnd)))
        {
            chosen = picker.bundle;
            IShellItem* item = nullptr;
            if (chosen.empty() && SUCCEEDED (dialog->GetResult (&item)))   // a single-file .vst3
            {
                PWSTR name = nullptr;
                if (SUCCEEDED (item->GetDisplayName (SIGDN_FILESYSPATH, &name)))
                {
                    chosen = name;
                    CoTaskMemFree (name);
                }
                item->Release();
            }
        }
        dialog->Unadvise (cookie);
        dialog->Release();
        return chosen;
    }
#endif

    std::string userLanguage()
    {
#ifdef _WIN32
        wchar_t name[LOCALE_NAME_MAX_LENGTH] {};
        if (GetUserDefaultLocaleName (name, LOCALE_NAME_MAX_LENGTH) > 0)
        {
            std::string s;
            for (int i = 0; i < 2 && name[i] != 0; ++i)
                s += (char) name[i];
            return lower (s);
        }
#else
        if (const char* lang = std::getenv ("LANG"); lang != nullptr && std::string (lang).size() >= 2)
            return lower (std::string (lang, 2));
#endif
        return "en";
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
