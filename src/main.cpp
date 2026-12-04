#include "Contact.h"
#include "ContactValidator.h"

#include "chrono"
#include "iomanip"
#include "iostream"

int main() {
    Contact contact;
    contact.firstName = "Анна";
    contact.lastName = "Иванова";
    contact.email = "anna@example.com";
    contact.birthDate = std::chrono::year{2005} / 4 / 15;
    contact.phoneNumbers.push_back({PhoneType::Work, "  +78121234567  "});
    contact.phoneNumbers.push_back({PhoneType::Home, "8(812)123-45-67"});
    contact.phoneNumbers.push_back({PhoneType::Service, "12345"});

    std::cout << contact.firstName << ' ' << contact.lastName << '\n';

    if (contact.birthDate) {
        const auto date = *contact.birthDate;
        std::cout << "Дата рождения: " << std::setfill('0') << std::setw(2) << static_cast<unsigned>(date.day()) << '.' << std::setw(2) << static_cast<unsigned>(date.month()) << '.' << static_cast<int>(date.year()) << '\n';
    }

    for (const PhoneNumber& phone : contact.phoneNumbers) {
        const auto number = ContactValidator::normalizePhone(phone.number);

        if (number) {
            std::cout << *number << '\n';
        } else {
            std::cout << "Неверный номер: " << phone.number << '\n';
        }
    }

    return 0;
}