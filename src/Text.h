#pragma once

#include <locale>
#include <string>

namespace Text {
std::string trim(const std::string& value);
const std::locale& utf8Locale();
std::wstring widen(const std::string& value);
std::wstring foldCase(const std::string& value);
}
