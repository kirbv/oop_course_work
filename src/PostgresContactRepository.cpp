#include "PostgresContactRepository.h"

#include "ContactValidator.h"

#include <initializer_list>
#include <stdexcept>
#include <utility>

namespace {
using Result = std::unique_ptr<PGresult, decltype(&PQclear)>;

Result execute(PGconn* connection, const char* sql, ExecStatusType expected,
               std::initializer_list<const char*> parameters = {}) {
    Result result(PQexecParams(connection, sql, static_cast<int>(parameters.size()),
                              nullptr, parameters.begin(), nullptr, nullptr, 0), &PQclear);
    if (!result || PQresultStatus(result.get()) != expected) {
        const char* detail = result ? PQresultErrorMessage(result.get()) : PQerrorMessage(connection);
        throw std::runtime_error(std::string("PostgreSQL: ") + detail);
    }
    return result;
}

class Transaction {
public:
    explicit Transaction(PGconn* connection) : connection_(connection) {
        execute(connection_, "BEGIN", PGRES_COMMAND_OK);
    }

    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

    ~Transaction() {
        if (!committed_) {
            PQclear(PQexec(connection_, "ROLLBACK"));
        }
    }

    void commit() {
        execute(connection_, "COMMIT", PGRES_COMMAND_OK);
        committed_ = true;
    }

private:
    PGconn* connection_;
    bool committed_ = false;
};

void createTables(PGconn* connection) {
    Transaction transaction(connection);
    execute(connection, "SELECT pg_advisory_xact_lock(hashtext('oop_phone_book_schema'))", PGRES_TUPLES_OK);
    execute(connection, R"(
        CREATE TABLE IF NOT EXISTS phone_book_contacts (
            id bigint GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
            first_name text NOT NULL,
            last_name text NOT NULL,
            patronymic text NOT NULL,
            address text NOT NULL,
            birth_date date,
            email text NOT NULL
        )
    )", PGRES_COMMAND_OK);
    execute(connection, R"(
        CREATE TABLE IF NOT EXISTS phone_book_numbers (
            contact_id bigint NOT NULL REFERENCES phone_book_contacts(id) ON DELETE CASCADE,
            position bigint NOT NULL CHECK (position >= 0),
            type smallint NOT NULL CHECK (type BETWEEN 1 AND 3),
            number text NOT NULL,
            PRIMARY KEY (contact_id, position)
        )
    )", PGRES_COMMAND_OK);
    transaction.commit();
}

void insertPhones(PGconn* connection, std::int64_t id, const std::vector<PhoneNumber>& phones) {
    const auto contactId = std::to_string(id);
    for (std::size_t index = 0; index < phones.size(); ++index) {
        const auto position = std::to_string(index);
        const auto type = std::to_string(static_cast<int>(phones[index].type));
        execute(connection, R"(
            INSERT INTO phone_book_numbers (contact_id, position, type, number)
            VALUES ($1, $2, $3, $4)
        )", PGRES_COMMAND_OK, {contactId.c_str(), position.c_str(), type.c_str(), phones[index].number.c_str()});
    }
}
}

PostgresContactRepository::PostgresContactRepository(const std::string& connectionInfo)
    : connection_(PQconnectdb(connectionInfo.c_str()), &PQfinish) {
    if (!connection_) {
        throw std::runtime_error("Не удалось создать подключение к PostgreSQL.");
    }
    if (PQstatus(connection_.get()) != CONNECTION_OK || PQsetClientEncoding(connection_.get(), "UTF8") != 0) {
        throw std::runtime_error(std::string("PostgreSQL: ") + PQerrorMessage(connection_.get()));
    }
    // Schema creation is idempotent and can run alongside another instance.
    // Keep diagnostics for failed commands, suppress notices about existing tables.
    execute(connection_.get(), "SET client_min_messages = warning", PGRES_COMMAND_OK);
    createTables(connection_.get());
}

std::vector<Contact> PostgresContactRepository::list() const {
    const auto result = execute(connection_.get(), R"(
        SELECT c.id, c.first_name, c.last_name, c.patronymic, c.address,
               to_char(c.birth_date, 'DD.MM.YYYY'), c.email, p.type, p.number
        FROM phone_book_contacts AS c
        LEFT JOIN phone_book_numbers AS p ON p.contact_id = c.id
        ORDER BY c.id, p.position
    )", PGRES_TUPLES_OK);

    std::vector<Contact> contacts;
    for (int row = 0; row < PQntuples(result.get()); ++row) {
        const std::int64_t id = std::stoll(PQgetvalue(result.get(), row, 0));
        if (contacts.empty() || contacts.back().id != id) {
            Contact contact;
            contact.id = id;
            contact.firstName = PQgetvalue(result.get(), row, 1);
            contact.lastName = PQgetvalue(result.get(), row, 2);
            contact.patronymic = PQgetvalue(result.get(), row, 3);
            contact.address = PQgetvalue(result.get(), row, 4);
            contact.birthDate = ContactValidator::parseBirthDate(PQgetvalue(result.get(), row, 5));
            contact.email = PQgetvalue(result.get(), row, 6);
            contacts.push_back(std::move(contact));
        }
        if (!PQgetisnull(result.get(), row, 7)) {
            const auto type = static_cast<PhoneType>(std::stoi(PQgetvalue(result.get(), row, 7)));
            contacts.back().phoneNumbers.push_back({type, PQgetvalue(result.get(), row, 8)});
        }
    }
    return contacts;
}

std::int64_t PostgresContactRepository::add(Contact contact) {
    auto* connection = connection_.get();
    Transaction transaction(connection);
    const auto birthDate = formatBirthDate(contact.birthDate);
    const auto result = execute(connection, R"(
        INSERT INTO phone_book_contacts (first_name, last_name, patronymic, address, birth_date, email)
        VALUES ($1, $2, $3, $4, to_date($5, 'DD.MM.YYYY'), $6)
        RETURNING id
    )", PGRES_TUPLES_OK, {contact.firstName.c_str(), contact.lastName.c_str(), contact.patronymic.c_str(),
                         contact.address.c_str(), birthDate.empty() ? nullptr : birthDate.c_str(), contact.email.c_str()});

    const std::int64_t id = std::stoll(PQgetvalue(result.get(), 0, 0));
    insertPhones(connection, id, contact.phoneNumbers);
    transaction.commit();
    return id;
}

bool PostgresContactRepository::update(Contact contact) {
    auto* connection = connection_.get();
    Transaction transaction(connection);
    const auto id = std::to_string(contact.id);
    const auto birthDate = formatBirthDate(contact.birthDate);
    const auto result = execute(connection, R"(
        UPDATE phone_book_contacts
        SET first_name = $1, last_name = $2, patronymic = $3, address = $4,
            birth_date = to_date($5, 'DD.MM.YYYY'), email = $6
        WHERE id = $7
        RETURNING id
    )", PGRES_TUPLES_OK, {contact.firstName.c_str(), contact.lastName.c_str(), contact.patronymic.c_str(),
                         contact.address.c_str(), birthDate.empty() ? nullptr : birthDate.c_str(),
                         contact.email.c_str(), id.c_str()});
    if (PQntuples(result.get()) == 0) {
        return false;
    }
    execute(connection, "DELETE FROM phone_book_numbers WHERE contact_id = $1", PGRES_COMMAND_OK, {id.c_str()});
    insertPhones(connection, contact.id, contact.phoneNumbers);
    transaction.commit();
    return true;
}

bool PostgresContactRepository::remove(std::int64_t id) {
    const auto value = std::to_string(id);
    const auto result = execute(connection_.get(),
        "DELETE FROM phone_book_contacts WHERE id = $1 RETURNING id",
        PGRES_TUPLES_OK, {value.c_str()});
    return PQntuples(result.get()) != 0;
}
