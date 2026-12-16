#pragma once

#include "ContactService.h"

#include <QMainWindow>
#include <QString>

#include <array>
#include <cstdint>
#include <optional>

class QLineEdit;
class QPushButton;
class QTableWidget;

class MainWindow final : public QMainWindow {
public:
    MainWindow(ContactService& service, const QString& storageName, QWidget* parent = nullptr);

private:
    void reload(std::optional<std::int64_t> selection = std::nullopt);
    std::optional<std::int64_t> selectedId() const;
    void showEditor(const Contact& contact);
    void editContact();
    void removeContact();

    ContactService& service_;
    std::array<QLineEdit*, 7> searchFields_{};
    QTableWidget* table_;
    QPushButton* editButton_;
    QPushButton* removeButton_;
    int sortColumn_ = 0;
    Qt::SortOrder sortOrder_ = Qt::AscendingOrder;
};
