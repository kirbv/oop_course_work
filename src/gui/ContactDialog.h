#pragma once

#include "Contact.h"

#include <QDialog>
#include <QString>

#include <cstdint>

class ContactService;
class QLabel;
class QLineEdit;
class QTableWidget;

class ContactDialog final : public QDialog {
public:
    ContactDialog(ContactService& service, const Contact& original, QWidget* parent = nullptr);
    std::int64_t savedId() const;

private:
    void addPhone(PhoneType type, const QString& number);
    Contact readContact() const;
    void save();

    ContactService& service_;
    std::int64_t id_;
    QLineEdit* firstName_;
    QLineEdit* lastName_;
    QLineEdit* patronymic_;
    QLineEdit* address_;
    QLineEdit* birthDate_;
    QLineEdit* email_;
    QTableWidget* phones_;
    QLabel* error_;
};
