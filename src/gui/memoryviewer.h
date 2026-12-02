#pragma once

#include "disasm.hpp"
#include "types.hpp"
#include "watcher.hpp"

#include <QAbstractScrollArea>
#include <QMainWindow>

#include <map>
#include <vector>

namespace cm {
class Process;
}
class QLineEdit;
class QLabel;

class HexView : public QAbstractScrollArea {
    Q_OBJECT
public:
    explicit HexView(cm::Process& proc, QWidget* parent = nullptr);
    void setAddress(uint64_t address, bool select = true);
    uint64_t topAddress() const { return top_; }
    uint64_t selection() const { return sel_; }

signals:
    void addToTable(uint64_t address, cm::ValueType type);
    void watch(uint64_t address, int size, cm::WatchKind kind);
    void selectionChanged(uint64_t address);

protected:
    void paintEvent(QPaintEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void contextMenuEvent(QContextMenuEvent*) override;

private:
    int visibleRows() const;
    void scrollRows(int64_t rows);
    void ensureVisible();
    cm::Process& proc_;
    uint64_t top_ = 0, sel_ = 0;
    bool lowNibble_ = false;
    std::map<uint64_t, uint8_t> last_;
    std::map<uint64_t, qint64> changedAt_;
    int charW_ = 8, lineH_ = 16;
};

class DisasmView : public QAbstractScrollArea {
    Q_OBJECT
public:
    explicit DisasmView(cm::Process& proc, QWidget* parent = nullptr);
    void setAddress(uint64_t address);
    uint64_t selection() const { return sel_; }

signals:
    void addScript(const QString& description, const QString& script);
    void watch(uint64_t address, int size, cm::WatchKind kind);
    void followInHex(uint64_t address);

protected:
    void paintEvent(QPaintEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseDoubleClickEvent(QMouseEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void contextMenuEvent(QContextMenuEvent*) override;

private:
    int visibleRows() const;
    void scrollLines(int n);
    std::optional<uint64_t> branchTarget(const cm::Instruction& i) const;
    void nopSelected();
    void restoreSelected();
    void makeSignature();
    cm::Process& proc_;
    uint64_t top_ = 0, sel_ = 0;
    std::vector<cm::Instruction> lines_;
    std::vector<uint64_t> history_;
    std::map<uint64_t, std::vector<uint8_t>> patched_; // octets d'origine des NOP posés ici
    int charW_ = 8, lineH_ = 16;
};

class MemoryViewer : public QMainWindow {
    Q_OBJECT
public:
    explicit MemoryViewer(cm::Process& proc, QWidget* parent = nullptr);
    void gotoHex(uint64_t address);
    void gotoDisasm(uint64_t address);

signals:
    void addToTable(uint64_t address, cm::ValueType type);
    void addScript(const QString& description, const QString& script);
    void watch(uint64_t address, int size, cm::WatchKind kind);

private:
    void gotoExpression(bool disasm);
    void updateInfo(uint64_t address);
    cm::Process& proc_;
    HexView* hex_;
    DisasmView* disasm_;
    QLineEdit* gotoEdit_;
    QLabel* info_;
};
