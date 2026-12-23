#pragma once

#include "cheattable.h"
#include "process.hpp"
#include "scanner.hpp"
#include "watcher.hpp"

#include <QFutureWatcher>
#include <QMainWindow>
#include <QPointer>
#include <QTimer>

#include <memory>

namespace cm {
class DebugSession;
}

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QProcess;
class QProgressBar;
class QPushButton;
class QSpinBox;
class QTableView;
class QAction;
class ScanResultsModel;
class MemoryViewer;
class PointerScanDialog;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;
    bool openTable(const QString& path);
    bool attach(uint32_t pid);

protected:
    void closeEvent(QCloseEvent* e) override;

private:
    struct ScanOutcome {
        bool ok = false;
        QString error;
    };

    void buildUi();
    void buildMenus();
    QWidget* buildScanPanel();
    void chooseProcess();
    void launchExecutable(bool underDebugger);
    cm::DebugSession* debugSession();
    bool attachDebugger();
    void toggleDebugger();
    void reapLaunched();
    void openStructure(const QString& expression);
    void openRegions();
    void applySpeed();
    void detach(const QString& reason = {});
    void togglePause();
    // Lance un débogueur externe (edb, x64dbg…) attaché au processus ouvert.
    void openExternalDebugger(bool choose);
    void updateProcessUi();
    void updateScanUi();
    void updateScanTypes();
    void startScan(bool first);
    void scanFinished();
    void undoScan();
    void showResults();
    cm::ScanParams collectParams() const;

    void addResultsToTable(const QList<int>& rows);
    void addAddressManually();
    void addEntry(const QString& description, const QString& address, cm::ValueType type, int length = 0,
                  cm::Sign sign = cm::Sign::Default);
    // Signe choisi dans le panneau de scan pour le type courant.
    cm::Sign scanSign() const;
    void removeTableRows(const QList<int>& rows);
    void newGroup(const QList<int>& rows);
    // Masque les lignes des groupes repliés.
    void applyCollapsedRows();
    void addScriptEntry(const QString& description, const QString& script);
    void editScript(int row);
    void changeValue(const QList<int>& rows);
    void tableContextMenu(const QPoint& pos);
    void resultsContextMenu(const QPoint& pos);
    QList<int> selectedTableRows() const;
    QList<int> selectedResultRows() const;

    MemoryViewer* memoryViewer();
    void openPointerScan(uint64_t target);
    void openWatch(uint64_t address, int size, cm::WatchKind kind);
    void generateTrainer();

    void newTable();
    void loadTableDialog();
    bool saveTable(bool saveAs);
    bool maybeSave();
    void setModified(bool m);
    void updateTitle();
    void error(const QString& msg);

    cm::Process proc_;
    std::unique_ptr<cm::DebugSession> debugger_; // détruit avant proc_
    std::unique_ptr<cm::Scanner> scanner_;
    CheatTableModel* table_ = nullptr;
    ScanResultsModel* results_ = nullptr;
    QTableView* tableView_ = nullptr;
    QTableView* resultsView_ = nullptr;

    QLabel* processLabel_ = nullptr;
    QLabel* foundLabel_ = nullptr;
    QLineEdit* value1_ = nullptr;
    QLineEdit* value2_ = nullptr;
    QLabel* andLabel_ = nullptr;
    QCheckBox* hex_ = nullptr;
    QCheckBox* invert_ = nullptr;
    QCheckBox* speedOn_ = nullptr;
    class QDoubleSpinBox* speed_ = nullptr;
    QCheckBox* signed_ = nullptr;
    QComboBox* scanType_ = nullptr;
    QComboBox* valueType_ = nullptr;
    QComboBox* rounding_ = nullptr;
    QComboBox* module_ = nullptr;
    QPushButton* firstBtn_ = nullptr;
    QPushButton* nextBtn_ = nullptr;
    QPushButton* undoBtn_ = nullptr;
    QPushButton* cancelBtn_ = nullptr;
    QLineEdit* start_ = nullptr;
    QLineEdit* end_ = nullptr;
    QCheckBox* writable_ = nullptr;
    QCheckBox* executable_ = nullptr;
    QCheckBox* fastScan_ = nullptr;
    QCheckBox* pauseScan_ = nullptr;
    QCheckBox* caseSensitive_ = nullptr;
    QSpinBox* alignment_ = nullptr;
    QProgressBar* progress_ = nullptr;
    QAction* pauseAct_ = nullptr;
    QAction* debugAct_ = nullptr;
    uint32_t launchedPid_ = 0; // enfant lancé sous le débogueur (à récupérer à sa fin)

    QTimer refreshTimer_, freezeTimer_, progressTimer_;
    QFutureWatcher<ScanOutcome> scanWatcher_;
    bool scanning_ = false;
    QString tablePath_;
    bool modified_ = false;
    QPointer<MemoryViewer> viewer_;
    QPointer<PointerScanDialog> pointerDlg_;
    QProcess* launched_ = nullptr;
};
