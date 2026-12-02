#pragma once

#include "cheattable.h"

#include <QDialog>

class QLineEdit;
class QPlainTextEdit;
class QTableWidget;
class QComboBox;

class TrainerDialog : public QDialog {
    Q_OBJECT
public:
    TrainerDialog(const std::vector<CheatEntry>& entries, const QString& processName, QWidget* parent = nullptr);

    static QString stubDirectory();

private:
    void generate();
    const std::vector<CheatEntry>& entries_;
    QLineEdit* title_;
    QLineEdit* process_;
    QPlainTextEdit* about_;
    QComboBox* platform_;
    QLineEdit* output_;
    QTableWidget* table_;
};
