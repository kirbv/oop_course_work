#include "MainWindow.h"

#include "FileContactRepository.h"
#include "PostgresContactRepository.h"

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QMessageBox>

#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("phone-book-gui"));

    QCommandLineParser parser;
    parser.setApplicationDescription(QStringLiteral("Телефонный справочник на Qt"));
    parser.addHelpOption();
    const QCommandLineOption file(QStringLiteral("file"), QStringLiteral("Хранить контакты в файле."),
                                  QStringLiteral("путь"), QStringLiteral("contacts.txt"));
    const QCommandLineOption postgres(QStringLiteral("postgres"), QStringLiteral("Хранить контакты в PostgreSQL."));
    parser.addOption(file);
    parser.addOption(postgres);
    parser.process(app);
    if ((parser.isSet(file) && parser.isSet(postgres)) || !parser.positionalArguments().isEmpty()) {
        std::cerr << "Использование: phone-book-gui [--file путь | --postgres]\n";
        return 1;
    }

    try {
        std::unique_ptr<ContactRepository> repository;
        QString storageName;
        if (parser.isSet(postgres)) {
            repository = std::make_unique<PostgresContactRepository>();
            storageName = QStringLiteral("PostgreSQL");
        } else {
            const QString path = parser.value(file);
            repository = std::make_unique<FileContactRepository>(std::filesystem::path(path.toStdU16String()));
            storageName = path;
        }
        ContactService service(*repository);
        MainWindow window(service, storageName);
        window.show();
        return app.exec();
    } catch (const std::exception& exception) {
        std::cerr << "Ошибка: " << exception.what() << '\n';
        QMessageBox::critical(nullptr, QStringLiteral("Ошибка запуска"), QString::fromUtf8(exception.what()));
        return 1;
    }
}
