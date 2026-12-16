#pragma once

#include "Contact.h"

#include <chrono>
#include <optional>
#include <string>

class ContactValidator {
public:
    static std::optional<std::string> normalizePhone(const std::string& input);
    static std::optional<std::chrono::year_month_day> parseBirthDate(const std::string& input);
    static Contact normalize(Contact contact);
};
