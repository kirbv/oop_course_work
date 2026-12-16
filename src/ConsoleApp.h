#pragma once

#include "ContactService.h"

#include <iosfwd>
#include <string>
#include <string_view>
#include <vector>

class ConsoleApp {
public:
    ConsoleApp(ContactService& service, std::istream& input, std::ostream& output);
    void run();

private:
    std::string prompt(std::string_view label);
    Contact readContact(Contact contact, bool editing);
    std::vector<PhoneNumber> readPhones();
    ContactField readSortField();
    std::vector<ContactFilter> readFilters();
    void printContacts(const std::vector<Contact>& contacts);

    ContactService& service_;
    std::istream& input_;
    std::ostream& output_;
};
