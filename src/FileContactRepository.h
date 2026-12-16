#pragma once

#include "ContactRepository.h"

#include <filesystem>

class FileContactRepository final : public ContactRepository {
public:
    explicit FileContactRepository(const std::filesystem::path& path);

    std::vector<Contact> list() const override;
    std::int64_t add(Contact contact) override;
    bool update(Contact contact) override;
    bool remove(std::int64_t id) override;

private:
    std::filesystem::path path_;
};
