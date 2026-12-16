#include "Text.h"

#include <codecvt>
#include <cwchar>
#include <stdexcept>

namespace Text {
std::string trim(const std::string& value) {
    constexpr char whitespace[] = " \t\n\r\f\v";
    const auto first = value.find_first_not_of(whitespace);
    if (first == std::string::npos) {
        return {};
    }

    const auto last = value.find_last_not_of(whitespace);
    return value.substr(first, last - first + 1);
}

const std::locale& utf8Locale() {
    static const std::locale locale = [] {
        for (const char* name : {"C.UTF-8", "en_US.UTF-8", ".UTF-8"}) {
            try {
                return std::locale(name);
            } catch (const std::runtime_error&) {
                // The spelling of a UTF-8 locale depends on the platform.
            }
        }
        throw std::runtime_error("Не найдена системная локаль UTF-8.");
    }();
    return locale;
}

std::wstring widen(const std::string& value) {
    if (value.empty()) {
        return {};
    }

    using Codec = std::codecvt<wchar_t, char, std::mbstate_t>;
    const auto& codec = std::use_facet<Codec>(utf8Locale());
    std::wstring result(value.size(), L'\0');
    std::mbstate_t state{};
    const char* inputEnd = value.data() + value.size();
    const char* nextInput = value.data();
    wchar_t* nextOutput = result.data();

    if (codec.in(state, value.data(), inputEnd, nextInput,
                 result.data(), result.data() + result.size(), nextOutput) != Codec::ok
        || nextInput != inputEnd) {
        throw std::invalid_argument("Ввод должен быть в кодировке UTF-8.");
    }

    result.resize(static_cast<std::size_t>(nextOutput - result.data()));
    return result;
}

std::wstring foldCase(const std::string& value) {
    std::wstring result = widen(value);
    const auto& characters = std::use_facet<std::ctype<wchar_t>>(utf8Locale());
    characters.tolower(result.data(), result.data() + result.size());
    return result;
}
}
