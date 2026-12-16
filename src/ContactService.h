#pragma once

#include "ContactRepository.h"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

enum class ContactField {
    LastName,
    FirstName,
    Patronymic,
    Address,
    BirthDate,
    Email,
    Phone
};

struct ContactFilter {
    ContactField field;
    std::string text;
};

class ContactService {
public:
    explicit ContactService(ContactRepository& repository);

    std::vector<Contact> list(ContactField sortBy, const std::vector<ContactFilter>& filters = {}) const;
    std::optional<Contact> find(std::int64_t id) const;
    std::int64_t add(Contact contact);
    bool update(Contact contact);
    bool remove(std::int64_t id);

private:
    ContactRepository& repository_;
};
