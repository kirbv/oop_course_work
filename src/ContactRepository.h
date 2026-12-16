#pragma once

#include "Contact.h"

#include <cstdint>
#include <vector>

class ContactRepository {
public:
    virtual ~ContactRepository() = default;

    virtual std::vector<Contact> list() const = 0;
    virtual std::int64_t add(Contact contact) = 0;
    virtual bool update(Contact contact) = 0;
    virtual bool remove(std::int64_t id) = 0;
};
