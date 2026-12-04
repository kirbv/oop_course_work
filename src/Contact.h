#pragma once

#include "chrono"
#include "cstdint"
#include "optional"
#include "string"
#include "vector"
#include <atomic>
#include <string>

enum class PhoneType {
    Work,
    Home,
    Service
};

struct PhoneNumber {
    PhoneType type;
    std::string number;
};

struct Contact {
    std::int64_t id = 0;
    std::string firstName;
    std::string lastName;
    std::string patronymic;
    std::string address;
    std::optional<std::chrono::year_month_day> birthDate;
    std::string email;
    std::vector<PhoneNumber> phoneNumbers;
};