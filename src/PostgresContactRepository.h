#pragma once

#include "ContactRepository.h"

#include <libpq-fe.h>

#include <memory>
#include <string>

class PostgresContactRepository final : public ContactRepository {
public:
    explicit PostgresContactRepository(const std::string& connectionInfo = {});

    std::vector<Contact> list() const override;
    std::int64_t add(Contact contact) override;
    bool update(Contact contact) override;
    bool remove(std::int64_t id) override;

private:
    std::unique_ptr<PGconn, decltype(&PQfinish)> connection_;
};
