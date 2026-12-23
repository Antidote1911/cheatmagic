#pragma once

#include "disasm.hpp"
#include "types.hpp"
#include "watcher.hpp"

#include <QAbstractScrollArea>
#include <QMainWindow>

#include <map>
#include <memory>
#include <vector>

namespace cm {
class DebugSession;
class Process;
class SymbolTable;
struct StopEvent;
}
class BreakpointsPanel;
class QAction;
class QDockWidget;
class RegistersPanel;
class StackPanel;
class CheatTableModel;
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
    void dataBreakpoint(uint64_t address, cm::WatchKind kind);
    void dissect(uint64_t address);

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
    ~DisasmView() override;
    void setAddress(uint64_t address);
    uint64_t selection() const { return sel_; }
    // Table de triche : commentaires et marque-pages y sont enregistrés.
    void setTable(CheatTableModel* table);
    // Registres vus au dernier passage sur une instruction (adresse visée affichée en commentaire).
    void setLastRegisters(uint64_t ip, const cm::CpuRegisters& regs);
    cm::SymbolTable* symbols() const { return symbols_.get(); }
    void setDebugger(cm::DebugSession* session) { debugger_ = session; }
    // Montre 'address' (instruction courante) : sélection, défilement seulement si elle est hors de vue.
    void reveal(uint64_t address);
    // Nom complet de la fonction qui contient 'address' (vide si inconnue).
    QString functionName(uint64_t address) const;

signals:
    void addScript(const QString& description, const QString& script);
    void watch(uint64_t address, int size, cm::WatchKind kind);
    void followInHex(uint64_t address);
    void selectionChanged(uint64_t address);
    void findReferences(uint64_t address);
    void searchInstructions(uint64_t address, const QString& text);
    void accessList(const cm::Instruction& ins);
    void toggleBreakpoint(uint64_t address);
    void conditionalBreakpoint(uint64_t address);
    void hardwareBreakpoint(uint64_t address);
    void changeRegisters(uint64_t address);
    void runToCursor(uint64_t address);
    void setInstructionPointer(uint64_t address);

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
    void select(uint64_t address);
    void follow(uint64_t target);
    std::optional<uint64_t> branchTarget(const cm::Instruction& i) const;
    void nopSelected();
    void editSelected();
    void restoreSelected();
    void makeSignature();
    void makeInjection();
    void editComment();
    void addBookmark();
    void searchDialog();
    // Écrit 'bytes' à 'at' en mémorisant les octets d'origine (pour « Restaurer le code d'origine »).
    bool writePatch(uint64_t at, const std::vector<uint8_t>& bytes);
    bool isPatched(uint64_t address) const;
    // Instruction [address, address+size) modifiée à la main dans cette vue.
    bool overlapsManualPatch(uint64_t address, size_t size) const;
    // Script actif de la table qui modifie [address, address+size) : sa ligne, -1 sinon.
    int scriptPatchAt(uint64_t address, size_t size) const;
    QString addressLabel(uint64_t address, bool* functionStart) const;
    QString autoComment(const cm::Instruction& ins) const;
    QString targetName(uint64_t target) const;
    QString addressExpression(uint64_t address) const;
    std::map<uint64_t, QString> resolveNotes(bool bookmarks) const;
    void drawArrows(QPainter& p, int left, int right);
    cm::Process& proc_;
    std::unique_ptr<cm::SymbolTable> symbols_;
    cm::DebugSession* debugger_ = nullptr;
    CheatTableModel* table_ = nullptr;
    uint64_t top_ = 0, sel_ = 0;
    std::vector<cm::Instruction> lines_;
    std::vector<uint64_t> history_;
    std::map<uint64_t, std::vector<uint8_t>> patched_; // octets d'origine des zones modifiées ici
    std::map<uint64_t, cm::CpuRegisters> lastRegs_;
    int highlightReg_ = -1; // famille de registre surlignée (clic sur un registre)
    int charW_ = 8, lineH_ = 16;
    int arrowsW_ = 0, addrX_ = 0, bytesX_ = 0, mnemX_ = 0, opX_ = 0;
};

class MemoryViewer : public QMainWindow {
    Q_OBJECT
public:
    explicit MemoryViewer(cm::Process& proc, QWidget* parent = nullptr);
    void gotoHex(uint64_t address);
    void gotoDisasm(uint64_t address);

    void setTable(CheatTableModel* table);
    void setLastRegisters(uint64_t ip, const cm::CpuRegisters& regs);
    void setDebugger(cm::DebugSession* session);
    // Arrêt, fin ou détachement signalé par le débogueur (fil de l'interface).
    void debugEvent(const cm::StopEvent& e);

signals:
    void addToTable(uint64_t address, cm::ValueType type);
    void addScript(const QString& description, const QString& script);
    void watch(uint64_t address, int size, cm::WatchKind kind);
    void dissect(uint64_t address);
    void showRegions();
    // Débogueur attaché ou détaché depuis cette fenêtre.
    void debuggerChanged();

private:
    void gotoExpression(bool disasm);
    void updateInfo(uint64_t address);
    void buildDebugger();
    bool ensureAttached();
    void updateDebugUi();
    void refreshDebugPanels(bool newStop);
    void toggleBreakpointAt(uint64_t address);
    void addBreakpointAt(uint64_t address, cm::WatchKind kind, int length, bool hardware);
    void startTrace();
    cm::Process& proc_;
    cm::DebugSession* debugger_ = nullptr;
    HexView* hex_;
    DisasmView* disasm_;
    QLineEdit* gotoEdit_;
    QLabel* info_;
    QLabel* debugState_ = nullptr;
    QAction *attachAct_ = nullptr, *pauseAct_ = nullptr, *runAct_ = nullptr, *stepIntoAct_ = nullptr,
            *stepOverAct_ = nullptr, *stepOutAct_ = nullptr, *runToAct_ = nullptr, *bpAct_ = nullptr,
            *traceAct_ = nullptr, *setIpAct_ = nullptr;
    QDockWidget *regsDock_ = nullptr, *stackDock_ = nullptr, *bpDock_ = nullptr;
    RegistersPanel* regs_ = nullptr;
    StackPanel* stack_ = nullptr;
    BreakpointsPanel* bps_ = nullptr;
};
