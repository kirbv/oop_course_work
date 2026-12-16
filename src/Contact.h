#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

enum class PhoneType {
    Work = 1,
    Home = 2,
    Service = 3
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

std::string formatBirthDate(const std::optional<std::chrono::year_month_day>& date);
