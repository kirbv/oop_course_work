#include "MainWindow.h"

#include "ContactDialog.h"

#include <QGridLayout>
#include <QGroupBox>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStatusBar>
#include <QStringList>
#include <QTableWidget>
#include <QVariant>
#include <QVBoxLayout>

#include <algorithm>
#include <exception>
#include <vector>

namespace {
struct FieldLabel {
    ContactField field;
    const char* label;
    int width;
};

constexpr std::array fields{
    FieldLabel{ContactField::LastName, "Фамилия", 125},
    FieldLabel{ContactField::FirstName, "Имя", 110},
    FieldLabel{ContactField::Patronymic, "Отчество", 125},
    FieldLabel{ContactField::Address, "Адрес", 180},
    FieldLabel{ContactField::BirthDate, "Дата рождения", 120},
    FieldLabel{ContactField::Email, "Email", 160},
    FieldLabel{ContactField::Phone, "Телефоны", 190}
};

QString phoneNumbers(const Contact& contact) {
    QStringList numbers;
    for (const auto& phone : contact.phoneNumbers) {
        numbers.append(QString::fromStdString(phone.number));
    }
    return numbers.join(QStringLiteral(", "));
}
}

MainWindow::MainWindow(ContactService& service, const QString& storageName, QWidget* parent)
    : QMainWindow(parent),
      service_(service),
      table_(new QTableWidget(this)),
      editButton_(new QPushButton(QStringLiteral("Редактировать"), this)),
      removeButton_(new QPushButton(QStringLiteral("Удалить"), this)) {
    setWindowTitle(QStringLiteral("Телефонный справочник"));
    resize(1100, 620);
    setMinimumSize(800, 480);

    auto* central = new QWidget(this);
    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(18, 18, 18, 12);
    layout->setSpacing(12);

    auto* search = new QGroupBox(QStringLiteral("Поиск по контактам"), central);
    auto* searchLayout = new QGridLayout(search);
    QStringList headers;
    for (std::size_t index = 0; index < fields.size(); ++index) {
        const auto title = QString::fromUtf8(fields[index].label);
        headers.append(title);
        auto* label = new QLabel(title, search);
        auto* field = new QLineEdit(search);
        label->setBuddy(field);
        field->setClearButtonEnabled(true);
        if (fields[index].field == ContactField::BirthDate) {
            field->setPlaceholderText(QStringLiteral("ДД.ММ.ГГГГ"));
        }
        searchFields_[index] = field;
        const int row = static_cast<int>(index / 4) * 2;
        const int column = static_cast<int>(index % 4);
        searchLayout->addWidget(label, row, column);
        searchLayout->addWidget(field, row + 1, column);
        connect(field, &QLineEdit::returnPressed, this, [this] { reload(); });
    }
    auto* searchActions = new QHBoxLayout;
    auto* findButton = new QPushButton(QStringLiteral("Найти"), search);
    auto* resetButton = new QPushButton(QStringLiteral("Сбросить"), search);
    searchActions->addWidget(findButton);
    searchActions->addWidget(resetButton);
    searchLayout->addLayout(searchActions, 3, 3);
    connect(findButton, &QPushButton::clicked, this, [this] { reload(); });
    connect(resetButton, &QPushButton::clicked, this, [this] {
        for (auto* field : searchFields_) {
            field->clear();
        }
        reload();
    });
    layout->addWidget(search);

    auto* actions = new QHBoxLayout;
    auto* addButton = new QPushButton(QStringLiteral("Добавить контакт"), central);
    actions->addWidget(addButton);
    actions->addWidget(editButton_);
    actions->addWidget(removeButton_);
    actions->addStretch();
    layout->addLayout(actions);
    connect(addButton, &QPushButton::clicked, this, [this] { showEditor({}); });
    connect(editButton_, &QPushButton::clicked, this, [this] { editContact(); });
    connect(removeButton_, &QPushButton::clicked, this, [this] { removeContact(); });

    table_->setColumnCount(static_cast<int>(fields.size()));
    table_->setHorizontalHeaderLabels(headers);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setAlternatingRowColors(true);
    table_->setWordWrap(false);
    table_->verticalHeader()->hide();
    auto* header = table_->horizontalHeader();
    header->setSectionsClickable(true);
    header->setStretchLastSection(true);
    header->setSortIndicator(sortColumn_, sortOrder_);
    header->setSortIndicatorShown(true);
    for (std::size_t index = 0; index < fields.size(); ++index) {
        table_->setColumnWidth(static_cast<int>(index), fields[index].width);
    }
    connect(header, &QHeaderView::sectionClicked, this, [this, header](int column) {
        sortOrder_ = column == sortColumn_ && sortOrder_ == Qt::AscendingOrder
            ? Qt::DescendingOrder : Qt::AscendingOrder;
        sortColumn_ = column;
        header->setSortIndicator(sortColumn_, sortOrder_);
        reload();
    });
    connect(table_, &QTableWidget::itemSelectionChanged, this, [this] {
        const bool hasSelection = selectedId().has_value();
        editButton_->setEnabled(hasSelection);
        removeButton_->setEnabled(hasSelection);
    });
    connect(table_, &QTableWidget::cellDoubleClicked, this, [this] { editContact(); });
    editButton_->setEnabled(false);
    removeButton_->setEnabled(false);

    layout->addWidget(table_, 1);
    setCentralWidget(central);
    statusBar()->addPermanentWidget(new QLabel(QStringLiteral("Хранилище: %1").arg(storageName), this));
    reload();
}

void MainWindow::reload(std::optional<std::int64_t> selection) {
    if (!selection) {
        selection = selectedId();
    }
    try {
        std::vector<ContactFilter> filters;
        for (std::size_t index = 0; index < fields.size(); ++index) {
            const auto text = searchFields_[index]->text();
            if (!text.trimmed().isEmpty()) {
                filters.push_back({fields[index].field, text.toStdString()});
            }
        }

        auto contacts = service_.list(fields[static_cast<std::size_t>(sortColumn_)].field, filters);
        if (sortOrder_ == Qt::DescendingOrder) {
            std::ranges::reverse(contacts);
        }

        table_->setRowCount(0);
        table_->setRowCount(static_cast<int>(contacts.size()));
        for (std::size_t row = 0; row < contacts.size(); ++row) {
            const auto& contact = contacts[row];
            const std::array values{
                QString::fromStdString(contact.lastName),
                QString::fromStdString(contact.firstName),
                QString::fromStdString(contact.patronymic),
                QString::fromStdString(contact.address),
                QString::fromStdString(formatBirthDate(contact.birthDate)),
                QString::fromStdString(contact.email),
                phoneNumbers(contact)
            };
            const auto rowIndex = static_cast<int>(row);
            for (std::size_t column = 0; column < values.size(); ++column) {
                auto* item = new QTableWidgetItem(values[column]);
                item->setData(Qt::ToolTipRole, values[column]);
                if (column == 0) {
                    item->setData(Qt::UserRole, QVariant::fromValue(static_cast<qlonglong>(contact.id)));
                }
                table_->setItem(rowIndex, static_cast<int>(column), item);
            }
            if (selection == contact.id) {
                table_->selectRow(rowIndex);
            }
        }
        statusBar()->showMessage(QStringLiteral("Контактов: %1").arg(static_cast<qlonglong>(contacts.size())));
    } catch (const std::exception& exception) {
        statusBar()->showMessage(QStringLiteral("Ошибка: %1").arg(QString::fromUtf8(exception.what())));
    }
}

std::optional<std::int64_t> MainWindow::selectedId() const {
    const auto selected = table_->selectionModel()->selectedRows();
    if (selected.isEmpty()) {
        return std::nullopt;
    }
    const auto* item = table_->item(selected.front().row(), 0);
    if (!item) {
        return std::nullopt;
    }
    return item->data(Qt::UserRole).toLongLong();
}

void MainWindow::showEditor(const Contact& contact) {
    ContactDialog dialog(service_, contact, this);
    if (dialog.exec() == QDialog::Accepted) {
        reload(dialog.savedId());
    }
}

void MainWindow::editContact() {
    const auto id = selectedId();
    if (!id) {
        return;
    }
    try {
        if (const auto contact = service_.find(*id)) {
            showEditor(*contact);
        } else {
            reload();
            statusBar()->showMessage(QStringLiteral("Этот контакт уже удалён."));
        }
    } catch (const std::exception& exception) {
        statusBar()->showMessage(QStringLiteral("Ошибка: %1").arg(QString::fromUtf8(exception.what())));
    }
}

void MainWindow::removeContact() {
    const auto id = selectedId();
    if (!id) {
        return;
    }
    QMessageBox confirm(QMessageBox::Question, QStringLiteral("Удаление контакта"),
                        QStringLiteral("Удалить выбранный контакт?"), QMessageBox::Yes | QMessageBox::No, this);
    confirm.button(QMessageBox::Yes)->setText(QStringLiteral("Удалить"));
    confirm.button(QMessageBox::No)->setText(QStringLiteral("Отмена"));
    confirm.setDefaultButton(QMessageBox::No);
    if (confirm.exec() != QMessageBox::Yes) {
        return;
    }
    try {
        const auto removed = service_.remove(*id);
        reload();
        if (!removed) {
            statusBar()->showMessage(QStringLiteral("Этот контакт уже удалён."));
        }
    } catch (const std::exception& exception) {
        statusBar()->showMessage(QStringLiteral("Ошибка: %1").arg(QString::fromUtf8(exception.what())));
    }
}
