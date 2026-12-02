#pragma once

#include <QDialog>

class QLineEdit;
class QTreeWidget;

class ProcessDialog : public QDialog {
    Q_OBJECT
public:
    explicit ProcessDialog(QWidget* parent = nullptr);
    uint32_t selectedPid() const { return pid_; }

private:
    void refresh();
    void applyFilter();
    QLineEdit* filter_;
    QTreeWidget* tree_;
    uint32_t pid_ = 0;
};
