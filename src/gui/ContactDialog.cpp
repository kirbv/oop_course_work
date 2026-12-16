#include "ContactDialog.h"

#include "ContactService.h"
#include "ContactValidator.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <exception>
#include <utility>

ContactDialog::ContactDialog(ContactService& service, const Contact& original, QWidget* parent)
    : QDialog(parent),
      service_(service),
      id_(original.id),
      firstName_(new QLineEdit(QString::fromStdString(original.firstName), this)),
      lastName_(new QLineEdit(QString::fromStdString(original.lastName), this)),
      patronymic_(new QLineEdit(QString::fromStdString(original.patronymic), this)),
      address_(new QLineEdit(QString::fromStdString(original.address), this)),
      birthDate_(new QLineEdit(QString::fromStdString(formatBirthDate(original.birthDate)), this)),
      email_(new QLineEdit(QString::fromStdString(original.email), this)),
      phones_(new QTableWidget(0, 3, this)),
      error_(new QLabel(this)) {
    setWindowTitle(id_ == 0 ? QStringLiteral("Новый контакт") : QStringLiteral("Редактирование контакта"));
    resize(580, 510);

    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout;
    form->addRow(QStringLiteral("Имя *"), firstName_);
    form->addRow(QStringLiteral("Фамилия *"), lastName_);
    form->addRow(QStringLiteral("Отчество"), patronymic_);
    form->addRow(QStringLiteral("Адрес"), address_);
    form->addRow(QStringLiteral("Дата рождения"), birthDate_);
    form->addRow(QStringLiteral("Email *"), email_);
    birthDate_->setPlaceholderText(QStringLiteral("ДД.ММ.ГГГГ"));
    email_->setPlaceholderText(QStringLiteral("name@example.com"));
    layout->addLayout(form);

    auto* phonesLabel = new QLabel(QStringLiteral("Телефоны *"), this);
    phonesLabel->setBuddy(phones_);
    layout->addWidget(phonesLabel);
    phones_->setHorizontalHeaderLabels({QStringLiteral("Тип"), QStringLiteral("Номер"), QString()});
    phones_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    phones_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    phones_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    phones_->verticalHeader()->hide();
    phones_->verticalHeader()->setDefaultSectionSize(34);
    phones_->setSelectionMode(QAbstractItemView::NoSelection);
    layout->addWidget(phones_, 1);
    for (const auto& phone : original.phoneNumbers) {
        addPhone(phone.type, QString::fromStdString(phone.number));
    }
    if (original.phoneNumbers.empty()) {
        addPhone(PhoneType::Work, {});
    }

    auto* addButton = new QPushButton(QStringLiteral("Добавить номер"), this);
    connect(addButton, &QPushButton::clicked, this, [this] {
        addPhone(PhoneType::Work, {});
        phones_->cellWidget(phones_->rowCount() - 1, 1)->setFocus();
    });
    layout->addWidget(addButton, 0, Qt::AlignLeft);

    error_->setTextFormat(Qt::PlainText);
    error_->setWordWrap(true);
    error_->hide();
    layout->addWidget(error_);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Save)->setText(QStringLiteral("Сохранить"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("Отмена"));
    connect(buttons, &QDialogButtonBox::accepted, this, [this] { save(); });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}

std::int64_t ContactDialog::savedId() const {
    return id_;
}

void ContactDialog::addPhone(PhoneType type, const QString& number) {
    auto* typeBox = new QComboBox(phones_);
    typeBox->addItem(QStringLiteral("Рабочий"), static_cast<int>(PhoneType::Work));
    typeBox->addItem(QStringLiteral("Домашний"), static_cast<int>(PhoneType::Home));
    typeBox->addItem(QStringLiteral("Служебный"), static_cast<int>(PhoneType::Service));
    typeBox->setCurrentIndex(typeBox->findData(static_cast<int>(type)));
    typeBox->setAccessibleName(QStringLiteral("Тип телефона"));

    auto* numberEdit = new QLineEdit(number, phones_);
    numberEdit->setAccessibleName(QStringLiteral("Номер телефона"));
    numberEdit->setPlaceholderText(QStringLiteral("+7(812)123-45-67"));
    auto* remove = new QPushButton(QStringLiteral("Убрать"), phones_);
    connect(remove, &QPushButton::clicked, this, [this, remove] {
        for (int row = 0; row < phones_->rowCount(); ++row) {
            if (phones_->cellWidget(row, 2) == remove) {
                phones_->removeRow(row);
                return;
            }
        }
    });

    const int row = phones_->rowCount();
    phones_->insertRow(row);
    phones_->setCellWidget(row, 0, typeBox);
    phones_->setCellWidget(row, 1, numberEdit);
    phones_->setCellWidget(row, 2, remove);
}

Contact ContactDialog::readContact() const {
    Contact contact;
    contact.id = id_;
    contact.firstName = firstName_->text().toStdString();
    contact.lastName = lastName_->text().toStdString();
    contact.patronymic = patronymic_->text().toStdString();
    contact.address = address_->text().toStdString();
    contact.birthDate = ContactValidator::parseBirthDate(birthDate_->text().toStdString());
    contact.email = email_->text().toStdString();

    for (int row = 0; row < phones_->rowCount(); ++row) {
        const auto* type = static_cast<QComboBox*>(phones_->cellWidget(row, 0));
        const auto* number = static_cast<QLineEdit*>(phones_->cellWidget(row, 1));
        contact.phoneNumbers.push_back({static_cast<PhoneType>(type->currentData().toInt()),
                                       number->text().toStdString()});
    }
    return contact;
}

void ContactDialog::save() {
    try {
        auto contact = readContact();
        if (id_ == 0) {
            id_ = service_.add(std::move(contact));
        } else if (!service_.update(std::move(contact))) {
            error_->setText(QStringLiteral("Этот контакт уже удалён."));
            error_->show();
            return;
        }
        accept();
    } catch (const std::exception& exception) {
        error_->setText(QString::fromUtf8(exception.what()));
        error_->show();
    }
}
