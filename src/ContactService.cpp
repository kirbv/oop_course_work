#include "ContactService.h"

#include "ContactValidator.h"
#include "Text.h"

#include <algorithm>
#include <utility>

namespace {
std::string fieldValue(const Contact& contact, ContactField field) {
    switch (field) {
    case ContactField::LastName:
        return contact.lastName;
    case ContactField::FirstName:
        return contact.firstName;
    case ContactField::Patronymic:
        return contact.patronymic;
    case ContactField::Address:
        return contact.address;
    case ContactField::BirthDate:
        return formatBirthDate(contact.birthDate);
    case ContactField::Email:
        return contact.email;
    case ContactField::Phone:
        return contact.phoneNumbers.empty() ? std::string{} : contact.phoneNumbers.front().number;
    }
    return {};
}

bool matches(const Contact& contact, ContactField field, const std::wstring& query) {
    if (field == ContactField::Phone) {
        return std::ranges::any_of(contact.phoneNumbers, [&query](const PhoneNumber& phone) {
            return Text::foldCase(phone.number).find(query) != std::wstring::npos;
        });
    }
    return Text::foldCase(fieldValue(contact, field)).find(query) != std::wstring::npos;
}
}

ContactService::ContactService(ContactRepository& repository) : repository_(repository) {}

std::vector<Contact> ContactService::list(ContactField sortBy, const std::vector<ContactFilter>& filters) const {
    auto contacts = repository_.list();
    for (const auto& filter : filters) {
        const auto query = Text::foldCase(Text::trim(filter.text));
        if (!query.empty()) {
            std::erase_if(contacts, [&](const Contact& contact) {
                return !matches(contact, filter.field, query);
            });
        }
    }

    if (sortBy == ContactField::BirthDate) {
        std::ranges::stable_sort(contacts, {}, &Contact::birthDate);
    } else {
        std::ranges::stable_sort(contacts, {}, [sortBy](const Contact& contact) {
            return Text::foldCase(fieldValue(contact, sortBy));
        });
    }
    return contacts;
}

std::optional<Contact> ContactService::find(std::int64_t id) const {
    auto contacts = repository_.list();
    const auto found = std::ranges::find(contacts, id, &Contact::id);
    if (found == contacts.end()) {
        return std::nullopt;
    }
    return std::move(*found);
}

std::int64_t ContactService::add(Contact contact) {
    return repository_.add(ContactValidator::normalize(std::move(contact)));
}

bool ContactService::update(Contact contact) {
    return repository_.update(ContactValidator::normalize(std::move(contact)));
}

bool ContactService::remove(std::int64_t id) {
    return repository_.remove(id);
}
