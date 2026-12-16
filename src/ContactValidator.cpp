#include "ContactValidator.h"

#include "Text.h"

#include <ctime>
#include <regex>
#include <stdexcept>

namespace {
std::string characterClasses(const std::string& value) {
    // Classify Unicode letters before matching an ASCII regular expression.
    const auto& characters = std::use_facet<std::ctype<wchar_t>>(Text::utf8Locale());
    std::string classes;
    for (wchar_t character : Text::widen(value)) {
        if (characters.is(std::ctype_base::alpha, character)) {
            classes += 'L';
        } else if (characters.is(std::ctype_base::alnum, character)) {
            classes += 'D';
        } else if (character == L' ' || character == L'-') {
            classes += static_cast<char>(character);
        } else {
            classes += characters.is(std::ctype_base::print, character) ? 'P' : '?';
        }
    }
    return classes;
}

void normalizeName(std::string& value, const char* label, bool required) {
    static const std::regex pattern(R"(L([LD -]*[LD])?)");
    value = Text::trim(value);
    if (value.empty()) {
        if (required) {
            throw std::invalid_argument(std::string(label) + " — обязательное поле.");
        }
        return;
    }

    if (!std::regex_match(characterClasses(value), pattern)) {
        throw std::invalid_argument(std::string(label)
            + ": начни с буквы, используй буквы, цифры, пробелы и дефисы внутри.");
    }
}

std::string normalizeEmail(const std::string& input) {
    static const std::regex pattern(R"([A-Za-z0-9]+@[A-Za-z0-9]+(\.[A-Za-z0-9]+)*)");

    const auto at = input.find('@');
    if (at == std::string::npos) {
        throw std::invalid_argument("Укажи email в формате name@example.com.");
    }

    std::string email = Text::trim(input.substr(0, at)) + '@'
        + Text::trim(input.substr(at + 1));
    if (!std::regex_match(email, pattern)) {
        throw std::invalid_argument("Email должен содержать латинские буквы и цифры, @ и допустимые точки в домене.");
    }
    return email;
}

std::chrono::year_month_day today() {
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#ifdef _WIN32
    const bool success = localtime_s(&local, &now) == 0;
#else
    const bool success = localtime_r(&now, &local) != nullptr;
#endif
    if (!success) {
        throw std::runtime_error("Не удалось определить текущую дату.");
    }
    return std::chrono::year{local.tm_year + 1900}
        / static_cast<unsigned>(local.tm_mon + 1)
        / static_cast<unsigned>(local.tm_mday);
}
}

std::optional<std::string> ContactValidator::normalizePhone(const std::string& input) {
    static const std::regex pattern(R"((\+7|8)([0-9]{10}|\([0-9]{3}\)([0-9]{7}|[0-9]{3}-[0-9]{2}-[0-9]{2})))");

    const std::string number = Text::trim(input);
    if (!std::regex_match(number, pattern)) {
        return std::nullopt;
    }

    return number;
}

std::optional<std::chrono::year_month_day> ContactValidator::parseBirthDate(const std::string& input) {
    static const std::regex pattern(R"(([0-9]{2})\.([0-9]{2})\.([0-9]{4}))");
    const std::string value = Text::trim(input);
    if (value.empty()) {
        return std::nullopt;
    }

    std::smatch parts;
    if (!std::regex_match(value, parts, pattern)) {
        throw std::invalid_argument("Введи дату рождения в формате ДД.ММ.ГГГГ.");
    }

    const auto date = std::chrono::year{std::stoi(parts[3].str())}
        / static_cast<unsigned>(std::stoi(parts[2].str()))
        / static_cast<unsigned>(std::stoi(parts[1].str()));
    if (!date.ok() || date.year() < std::chrono::year{1}) {
        throw std::invalid_argument("Такой даты в календаре нет.");
    }
    return date;
}

Contact ContactValidator::normalize(Contact contact) {
    static const std::regex addressPattern(R"([LDP -]*)");
    normalizeName(contact.firstName, "Имя", true);
    normalizeName(contact.lastName, "Фамилия", true);
    normalizeName(contact.patronymic, "Отчество", false);

    contact.address = Text::trim(contact.address);
    if (!std::regex_match(characterClasses(contact.address), addressPattern)) {
        throw std::invalid_argument("Адрес должен содержать только печатные символы.");
    }
    contact.email = normalizeEmail(contact.email);

    if (contact.birthDate && (!contact.birthDate->ok()
        || contact.birthDate->year() < std::chrono::year{1}
        || *contact.birthDate >= today())) {
        throw std::invalid_argument("Дата рождения должна существовать в календаре и быть раньше сегодняшнего дня.");
    }

    if (contact.phoneNumbers.empty()) {
        throw std::invalid_argument("Добавь хотя бы один телефон.");
    }
    for (auto& phone : contact.phoneNumbers) {
        if (phone.type != PhoneType::Work && phone.type != PhoneType::Home
            && phone.type != PhoneType::Service) {
            throw std::invalid_argument("Неверный тип телефона.");
        }

        const auto number = normalizePhone(phone.number);
        if (!number) {
            throw std::invalid_argument("Неверный номер: " + phone.number);
        }
        phone.number = *number;
    }
    return contact;
}
