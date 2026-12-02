#pragma once
#include <array>
#include <string_view>

namespace ui {

struct Language {
    const char* code;
    const wchar_t* name;
    const wchar_t* label;
};

inline constexpr std::array languages{
    Language{ "en", L"English", L"EN" },
    Language{ "ru", L"Русский", L"RU" },
    Language{ "zh-Hans", L"简体中文", L"中文" },
    Language{ "hi", L"हिन्दी", L"HI" },
    Language{ "es", L"Español", L"ES" },
    Language{ "ar", L"العربية", L"AR" },
    Language{ "fr", L"Français", L"FR" },
    Language{ "bn", L"বাংলা", L"BN" },
    Language{ "pt", L"Português", L"PT" },
    Language{ "id", L"Bahasa Indonesia", L"ID" },
    Language{ "ur", L"اردو", L"UR" },
};

inline constexpr size_t language_index(std::string_view code) {
    for (size_t i = 0; i < languages.size(); ++i)
        if (code == languages[i].code)
            return i;
    return languages.size();
}

}
