#pragma once

#include <string>

// The interface language: tr ("English text") in the chosen one (Lang.cpp), the same as Redwing's
namespace Lang
{
    std::string code();                         // "en", "ru", "ro", "de", "es" or "fr"
    void choose (const std::string& code);
}

const char* tr (const char* english);
