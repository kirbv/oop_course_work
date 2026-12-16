#include "ConsoleApp.h"

#include "ContactValidator.h"
#include "Text.h"

#include <array>
#include <charconv>
#include <cstdint>
#include <istream>
#include <ostream>
#include <stdexcept>
#include <utility>

namespace {
struct EndOfInput {};

struct FieldLabel {
    ContactField field;
    const char* label;
};

constexpr std::array fields{
    FieldLabel{ContactField::LastName, "Фамилия"},
    FieldLabel{ContactField::FirstName, "Имя"},
    FieldLabel{ContactField::Patronymic, "Отчество"},
    FieldLabel{ContactField::Address, "Адрес"},
    FieldLabel{ContactField::BirthDate, "Дата рождения"},
    FieldLabel{ContactField::Email, "Email"},
    FieldLabel{ContactField::Phone, "Телефоны"}
};

std::int64_t positiveNumber(const std::string& input) {
    std::int64_t value = 0;
    const auto* end = input.data() + input.size();
    const auto result = std::from_chars(input.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end || value < 1) {
        throw std::invalid_argument("Введи целое положительное число.");
    }
    return value;
}

const char* phoneLabel(PhoneType type) {
    switch (type) {
    case PhoneType::Work:
        return "рабочий";
    case PhoneType::Home:
        return "домашний";
    case PhoneType::Service:
        return "служебный";
    }
    return "неизвестный тип";
}
}

ConsoleApp::ConsoleApp(ContactService& service, std::istream& input, std::ostream& output)
    : service_(service), input_(input), output_(output) {}

std::string ConsoleApp::prompt(std::string_view label) {
    output_ << label << std::flush;
    std::string value;
    if (!std::getline(input_, value)) {
        if (input_.eof()) {
            throw EndOfInput{};
        }
        throw std::runtime_error("Не удалось прочитать ввод.");
    }
    return Text::trim(value);
}

void ConsoleApp::run() {
    while (input_) {
        try {
            const auto command = prompt(
                "\n1. Список контактов\n"
                "2. Добавить контакт\n"
                "3. Редактировать контакт\n"
                "4. Удалить контакт\n"
                "5. Найти контакты\n"
                "0. Выйти\n"
                "Команда: ");

            if (command == "0") {
                return;
            }
            if (command == "1") {
                printContacts(service_.list(readSortField()));
            } else if (command == "2") {
                const auto id = service_.add(readContact({}, false));
                output_ << "Контакт добавлен. ID: " << id << '\n';
            } else if (command == "3") {
                const auto id = positiveNumber(prompt("ID контакта: "));
                auto contact = service_.find(id);
                if (contact && service_.update(readContact(std::move(*contact), true))) {
                    output_ << "Контакт обновлён.\n";
                } else {
                    output_ << "Контакт не найден.\n";
                }
            } else if (command == "4") {
                const auto id = positiveNumber(prompt("ID контакта: "));
                output_ << (service_.remove(id) ? "Контакт удалён.\n" : "Контакт не найден.\n");
            } else if (command == "5") {
                const auto filters = readFilters();
                printContacts(service_.list(readSortField(), filters));
            } else {
                output_ << "Выбери команду от 0 до 5.\n";
            }
        } catch (const EndOfInput&) {
            output_ << '\n';
            return;
        } catch (const std::exception& error) {
            output_ << "Ошибка: " << error.what() << '\n';
        }
    }
}

Contact ConsoleApp::readContact(Contact contact, bool editing) {
    if (editing) {
        output_ << "Enter сохраняет текущее значение. Дефис очищает необязательное поле.\n";
    }
    const auto readField = [&](const char* label, const std::string& current, bool optional = false) {
        std::string question(label);
        if (editing && !current.empty()) {
            question += " [" + current + ']';
        }
        const auto value = prompt(question + ": ");
        if (editing && value.empty()) {
            return current;
        }
        if (editing && optional && value == "-") {
            return std::string{};
        }
        return value;
    };

    contact.firstName = readField("Имя", contact.firstName);
    contact.lastName = readField("Фамилия", contact.lastName);
    contact.patronymic = readField("Отчество", contact.patronymic, true);
    contact.address = readField("Адрес", contact.address, true);
    contact.birthDate = ContactValidator::parseBirthDate(
        readField("Дата рождения (ДД.ММ.ГГГГ)", formatBirthDate(contact.birthDate), true)
    );
    contact.email = readField("Email", contact.email);

    if (!editing) {
        contact.phoneNumbers = readPhones();
    } else {
        const auto choice = prompt("Ввести список телефонов заново? (1 — да, Enter — сохранить): ");
        if (choice == "1") {
            contact.phoneNumbers = readPhones();
        } else if (!choice.empty()) {
            throw std::invalid_argument("Введи 1 или нажми Enter.");
        }
    }
    return contact;
}

std::vector<PhoneNumber> ConsoleApp::readPhones() {
    std::vector<PhoneNumber> phones;
    while (true) {
        const auto value = prompt("Номер телефона (Enter — закончить): ");
        if (value.empty()) {
            return phones;
        }
        auto number = ContactValidator::normalizePhone(value);
        if (!number) {
            output_ << "Неверный номер. Пример: +7(812)123-45-67.\n";
            continue;
        }

        while (true) {
            const auto type = prompt("Тип (1 — рабочий, 2 — домашний, 3 — служебный): ");
            if (type == "1" || type == "2" || type == "3") {
                phones.push_back({static_cast<PhoneType>(type.front() - '0'), std::move(*number)});
                break;
            }
            output_ << "Выбери тип от 1 до 3.\n";
        }
    }
}

ContactField ConsoleApp::readSortField() {
    output_ << "Поля сортировки:\n";
    for (std::size_t index = 0; index < fields.size(); ++index) {
        output_ << index + 1 << ". " << fields[index].label << '\n';
    }
    const auto value = prompt("Поле (Enter — фамилия): ");
    if (value.empty()) {
        return ContactField::LastName;
    }
    const auto index = positiveNumber(value);
    if (index > static_cast<std::int64_t>(fields.size())) {
        throw std::invalid_argument("Выбери поле из списка.");
    }
    return fields[static_cast<std::size_t>(index - 1)].field;
}

std::vector<ContactFilter> ConsoleApp::readFilters() {
    output_ << "Введи часть значения в каждом нужном поле. Enter пропускает поле.\n";
    std::vector<ContactFilter> filters;
    for (const auto& field : fields) {
        auto query = prompt(std::string(field.label) + ": ");
        if (!query.empty()) {
            filters.push_back({field.field, std::move(query)});
        }
    }
    return filters;
}

void ConsoleApp::printContacts(const std::vector<Contact>& contacts) {
    if (contacts.empty()) {
        output_ << "Контакты не найдены.\n";
        return;
    }
    for (const auto& contact : contacts) {
        output_ << '\n' << '#' << contact.id << ' ' << contact.lastName << ' ' << contact.firstName;
        if (!contact.patronymic.empty()) {
            output_ << ' ' << contact.patronymic;
        }
        output_ << "\n  Адрес: " << contact.address
                << "\n  Дата рождения: " << formatBirthDate(contact.birthDate)
                << "\n  Email: " << contact.email << '\n';
        for (const auto& phone : contact.phoneNumbers) {
            output_ << "  " << phoneLabel(phone.type) << ": " << phone.number << '\n';
        }
    }
}
