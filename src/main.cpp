#include "ConsoleApp.h"
#include "ContactService.h"
#include "FileContactRepository.h"

#include <exception>
#include <iostream>

int main(int argc, char* argv[]) {
    if (argc > 2) {
        std::cerr << "Использование: phone-book [файл контактов]\n";
        return 1;
    }

    try {
        FileContactRepository repository(argc == 2 ? argv[1] : "contacts.txt");
        ContactService service(repository);
        ConsoleApp app(service, std::cin, std::cout);
        app.run();
    } catch (const std::exception& error) {
        std::cerr << "Ошибка: " << error.what() << '\n';
        return 1;
    }
}
