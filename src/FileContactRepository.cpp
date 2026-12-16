#include "FileContactRepository.h"

#include "ContactValidator.h"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <limits>
#include <random>
#include <sstream>
#include <stdexcept>
#include <unordered_set>
#include <utility>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#else
#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace {
constexpr char fileVersion[] = "PHONE_BOOK_V1";

class FileLock {
public:
    explicit FileLock(std::filesystem::path path) {
        path += ".lock";
#ifdef _WIN32
        handle_ = CreateFileW(path.c_str(), GENERIC_READ | GENERIC_WRITE,
            FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (handle_ == INVALID_HANDLE_VALUE) {
            throw std::runtime_error("Не удалось открыть файл блокировки справочника.");
        }
        OVERLAPPED range{};
        if (!LockFileEx(handle_, LOCKFILE_EXCLUSIVE_LOCK, 0, 1, 0, &range)) {
            CloseHandle(handle_);
            throw std::runtime_error("Не удалось заблокировать файл справочника.");
        }
#else
        descriptor_ = open(path.c_str(), O_CREAT | O_RDWR | O_CLOEXEC, 0600);
        if (descriptor_ == -1) {
            throw std::runtime_error("Не удалось открыть файл блокировки справочника.");
        }
        int status;
        do {
            status = flock(descriptor_, LOCK_EX);
        } while (status == -1 && errno == EINTR);
        if (status == -1) {
            close(descriptor_);
            throw std::runtime_error("Не удалось заблокировать файл справочника.");
        }
#endif
    }

    FileLock(const FileLock&) = delete;
    FileLock& operator=(const FileLock&) = delete;

    ~FileLock() {
#ifdef _WIN32
        OVERLAPPED range{};
        UnlockFileEx(handle_, 0, 1, 0, &range);
        CloseHandle(handle_);
#else
        close(descriptor_);
#endif
    }

private:
#ifdef _WIN32
    HANDLE handle_;
#else
    int descriptor_;
#endif
};

struct FileData {
    std::int64_t nextId = 1;
    std::vector<Contact> contacts;
};

[[noreturn]] void invalidFile() {
    throw std::runtime_error("Файл справочника повреждён или имеет неизвестный формат.");
}

Contact readContact(const std::string& line) {
    std::istringstream input(line);
    Contact contact;
    std::string birthDate;
    std::int64_t phoneCount;

    if (!(input >> contact.id >> std::quoted(contact.firstName) >> std::quoted(contact.lastName)
          >> std::quoted(contact.patronymic) >> std::quoted(contact.address) >> std::quoted(birthDate)
          >> std::quoted(contact.email) >> phoneCount)
        || contact.id < 1 || phoneCount < 1) {
        invalidFile();
    }

    try {
        contact.birthDate = ContactValidator::parseBirthDate(birthDate);
    } catch (const std::invalid_argument&) {
        invalidFile();
    }

    for (std::int64_t index = 0; index < phoneCount; ++index) {
        int type;
        std::string number;
        if (!(input >> type >> std::quoted(number))
            || type < static_cast<int>(PhoneType::Work) || type > static_cast<int>(PhoneType::Service)) {
            invalidFile();
        }
        contact.phoneNumbers.push_back({static_cast<PhoneType>(type), std::move(number)});
    }

    if (!(input >> std::ws).eof()) {
        invalidFile();
    }
    return contact;
}

FileData readFile(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        if (!std::filesystem::exists(path)) {
            return {};
        }
        throw std::runtime_error("Не удалось открыть файл справочника для чтения.");
    }

    FileData data;
    std::string line;
    if (!std::getline(input, line)) {
        invalidFile();
    }
    std::istringstream header(line);
    std::string version;
    if (!(header >> version >> data.nextId) || version != fileVersion || data.nextId < 1
        || !(header >> std::ws).eof()) {
        invalidFile();
    }

    std::unordered_set<std::int64_t> ids;
    while (std::getline(input, line)) {
        Contact contact = readContact(line);
        if (contact.id >= data.nextId || !ids.insert(contact.id).second) {
            invalidFile();
        }
        data.contacts.push_back(std::move(contact));
    }
    if (input.bad() || !input.eof()) {
        throw std::runtime_error("Не удалось прочитать файл справочника целиком.");
    }
    return data;
}

void writeFile(const std::filesystem::path& path, const FileData& data) {
    std::random_device random;
    auto directory = path;
    directory += ".tmp-" + std::to_string(random());
    if (!std::filesystem::create_directory(directory)) {
        throw std::runtime_error("Не удалось создать временную папку для сохранения справочника.");
    }

    const auto temporary = directory / "contacts";
    std::error_code ignored;
    try {
        std::ofstream output;
        output.exceptions(std::ios::failbit | std::ios::badbit);
        output.open(temporary, std::ios::binary | std::ios::trunc);
        output << fileVersion << ' ' << data.nextId << '\n';
        for (const auto& contact : data.contacts) {
            output << contact.id << ' ' << std::quoted(contact.firstName) << ' '
                   << std::quoted(contact.lastName) << ' ' << std::quoted(contact.patronymic) << ' '
                   << std::quoted(contact.address) << ' ' << std::quoted(formatBirthDate(contact.birthDate)) << ' '
                   << std::quoted(contact.email) << ' ' << contact.phoneNumbers.size();
            for (const auto& phone : contact.phoneNumbers) {
                output << ' ' << static_cast<int>(phone.type) << ' ' << std::quoted(phone.number);
            }
            output << '\n';
        }
        output.close();
        std::filesystem::rename(temporary, path);
    } catch (...) {
        std::filesystem::remove(temporary, ignored);
        std::filesystem::remove(directory, ignored);
        throw;
    }
    std::filesystem::remove(directory, ignored);
}
}

FileContactRepository::FileContactRepository(const std::filesystem::path& path)
    : path_(std::filesystem::weakly_canonical(std::filesystem::absolute(path))) {}

std::vector<Contact> FileContactRepository::list() const {
    const FileLock lock(path_);
    return readFile(path_).contacts;
}

std::int64_t FileContactRepository::add(Contact contact) {
    const FileLock lock(path_);
    auto data = readFile(path_);
    if (data.nextId == std::numeric_limits<std::int64_t>::max()) {
        throw std::runtime_error("Закончились идентификаторы контактов.");
    }
    const auto id = data.nextId++;
    contact.id = id;
    data.contacts.push_back(std::move(contact));
    writeFile(path_, data);
    return id;
}

bool FileContactRepository::update(Contact contact) {
    const FileLock lock(path_);
    auto data = readFile(path_);
    const auto existing = std::ranges::find(data.contacts, contact.id, &Contact::id);
    if (existing == data.contacts.end()) {
        return false;
    }
    *existing = std::move(contact);
    writeFile(path_, data);
    return true;
}

bool FileContactRepository::remove(std::int64_t id) {
    const FileLock lock(path_);
    auto data = readFile(path_);
    const auto existing = std::ranges::find(data.contacts, id, &Contact::id);
    if (existing == data.contacts.end()) {
        return false;
    }
    data.contacts.erase(existing);
    writeFile(path_, data);
    return true;
}
