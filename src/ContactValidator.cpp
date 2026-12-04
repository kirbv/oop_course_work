#include "ContactValidator.h"

#include "regex"

namespace {
std::string trim(const std::string& value) {
    const char* whitespace = " \t\n\r\f\v";
    const auto first = value.find_first_not_of(whitespace);
    if (first == std::string::npos) {
        return {};
    }

    const auto last = value.find_last_not_of(whitespace);
    return value.substr(first, last - first + 1);
}
}

std::optional<std::string> ContactValidator::normalizePhone(const std::string& input) {
    static const std::regex pattern(R"((\+7|8)([0-9]{10}|\([0-9]{3}\)([0-9]{7}|[0-9]{3}-[0-9]{2}-[0-9]{2})))");

    const std::string number = trim(input);
    if (!std::regex_match(number, pattern)) {
        return std::nullopt;
    }

    return number;
}