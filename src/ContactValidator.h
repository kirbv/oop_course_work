#pragma once

#include "optional"
#include "string"

class ContactValidator {
public:
    static std::optional<std::string> normalizePhone(const std::string& input);
};