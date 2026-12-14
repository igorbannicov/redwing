// The interface language: English is the key, translations are Resources/lang/<code>.txt. Drum names that come from a kit,
// grooves and the parameter names a DAW shows stay as they are.

#include "Lang.h"
#include "../../Shared/Embedded.h"
#include "../../Shared/Catalogue.h"

namespace
{
    std::string& current()
    {
        static auto code = Catalogue::chosen();
        return code;
    }
}

std::string Lang::code() { return current(); }

void Lang::choose (const std::string& code)
{
    Catalogue::choose (code);
    current() = code;
}

const char* tr (const char* english)
{
    // read once: the strings handed out stay valid, a new language takes a restart
    static const auto table = []
    {
        const auto* file = Embedded::find (Embedded::ui, (current() + ".txt").c_str());
        return file == nullptr ? std::map<std::string, std::string>() : Catalogue::parse (std::string ((const char*) file->data, file->size));
    }();
    const auto it = table.find (english);
    return it == table.end() ? english : it->second.c_str();
}
