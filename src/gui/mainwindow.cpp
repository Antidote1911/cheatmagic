#include "i18n.hpp"
#include "mainwindow.h"

#include "expression.hpp"
#include "memoryviewer.h"
#include "pointerscandialog.h"
#include "processdialog.h"
#include "scanresultsmodel.h"
#include "scripteditor.h"
#include "style.h"
#include "trainerdialog.h"
#include "watchdialog.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QProcess>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollBar>
#include <QSettings>
#include <QUrl>
#include <QActionGroup>
#include <QDesktopServices>
#include <QSpinBox>
#include <QSplitter>
#include <QStatusBar>
#include <QTableView>
#include <QToolBar>
#include <QVBoxLayout>
#include <QtConcurrent>

using namespace cm;

namespace {
constexpr size_t kMaxDisplayedResults = 5000;
}

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent)
{
    table_ = new CheatTableModel(proc_, this);
    results_ = new ScanResultsModel(proc_, this);
    buildUi();
    buildMenus();
    updateProcessUi();
    updateScanUi();
    updateTitle();

    connect(table_, &CheatTableModel::modified, this, [this] { setModified(true); });
    connect(table_, &CheatTableModel::errorOccurred, this, &MainWindow::error);

    freezeTimer_.setInterval(100);
    connect(&freezeTimer_, &QTimer::timeout, this, [this] {
        if (proc_.isOpen() && !proc_.isAlive()) {
            detach(tr("Le processus s'est terminé."));
            return;
        }
        table_->refresh();
    });
    freezeTimer_.start();

    refreshTimer_.setInterval(500);
    connect(&refreshTimer_, &QTimer::timeout, this, [this] {
        if (!proc_.isOpen() || scanning_ || results_->rowCount() == 0) return;
        int first = resultsView_->rowAt(0);
        int last = resultsView_->rowAt(resultsView_->viewport()->height());
        if (first < 0) first = 0;
        if (last < 0) last = results_->rowCount() - 1;
        results_->refreshValues(first, last);
    });
    refreshTimer_.start();

    progressTimer_.setInterval(100);
    connect(&progressTimer_, &QTimer::timeout, this, [this] {
        if (scanner_) progress_->setValue(static_cast<int>(scanner_->progress() * 1000));
    });
    connect(&scanWatcher_, &QFutureWatcher<ScanOutcome>::finished, this, &MainWindow::scanFinished);

    QSettings s;
    restoreGeometry(s.value("main/geometry").toByteArray());
}

MainWindow::~MainWindow()
{
    if (scanner_) scanner_->cancel();
    scanWatcher_.waitForFinished();
}

// ------------------------------------------------------------------ construction de l'interface

void MainWindow::buildUi()
{
    setWindowIcon(QIcon(":/icons/cheatmagic.svg"));
    resize(1180, 820);
    auto* tb = addToolBar(tr("Principal"));
    tb->setMovable(false);
    tb->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    tb->addAction(style()->standardIcon(QStyle::SP_ComputerIcon), tr("Ouvrir un processus"), this,
                  &MainWindow::chooseProcess);
    tb->addSeparator();
    tb->addAction(tr("Mémoire"), this, [this] { memoryViewer()->show(); });
    tb->addAction(tr("Pointeurs"), this, [this] { openPointerScan(0); });
    tb->addAction(tr("Générer un trainer"), this, &MainWindow::generateTrainer);
    processLabel_ = new QLabel;
    processLabel_->setContentsMargins(12, 0, 12, 0);
    auto* spacer = new QWidget;
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    tb->addWidget(spacer);
    tb->addWidget(processLabel_);

    auto* vsplit = new QSplitter(Qt::Vertical);
    // Haut : résultats + panneau de scan
    auto* top = new QSplitter(Qt::Horizontal);
    auto* resBox = new QWidget;
    auto* resLay = new QVBoxLayout(resBox);
    resLay->setContentsMargins(0, 0, 0, 0);
    foundLabel_ = new QLabel(tr("Trouvés : 0"));
    resLay->addWidget(foundLabel_);
    resultsView_ = new QTableView;
    resultsView_->setModel(results_);
    resultsView_->setSelectionBehavior(QAbstractItemView::SelectRows);
    resultsView_->setContextMenuPolicy(Qt::CustomContextMenu);
    resultsView_->verticalHeader()->hide();
    resultsView_->verticalHeader()->setDefaultSectionSize(20);
    resultsView_->horizontalHeader()->setStretchLastSection(true);
    resultsView_->setColumnWidth(0, 230);
    resultsView_->setColumnWidth(1, 140);
    resultsView_->setShowGrid(false);
    resLay->addWidget(resultsView_);
    top->addWidget(resBox);
    top->addWidget(buildScanPanel());
    top->setStretchFactor(0, 3);
    top->setStretchFactor(1, 2);
    vsplit->addWidget(top);

    // Bas : table de triche
    auto* tableBox = new QWidget;
    auto* tLay = new QVBoxLayout(tableBox);
    tLay->setContentsMargins(0, 0, 0, 0);
    auto* tBar = new QHBoxLayout;
    auto* tTitle = new QLabel(tr("<b>Table de triche</b>"));
    auto* addAddr = new QPushButton(tr("Ajouter une adresse…"));
    auto* addScript = new QPushButton(tr("Nouveau script…"));
    tBar->addWidget(tTitle);
    tBar->addStretch();
    tBar->addWidget(addAddr);
    tBar->addWidget(addScript);
    tLay->addLayout(tBar);
    tableView_ = new QTableView;
    tableView_->setModel(table_);
    tableView_->setSelectionBehavior(QAbstractItemView::SelectRows);
    tableView_->setContextMenuPolicy(Qt::CustomContextMenu);
    tableView_->setEditTriggers(QAbstractItemView::EditKeyPressed | QAbstractItemView::SelectedClicked);
    tableView_->verticalHeader()->hide();
    tableView_->verticalHeader()->setDefaultSectionSize(22);
    tableView_->horizontalHeader()->setStretchLastSection(true);
    tableView_->setColumnWidth(CheatTableModel::ColActive, 50);
    tableView_->setColumnWidth(CheatTableModel::ColDescription, 320);
    tableView_->setColumnWidth(CheatTableModel::ColAddress, 300);
    tableView_->setColumnWidth(CheatTableModel::ColType, 130);
    tableView_->setAlternatingRowColors(true);
    tLay->addWidget(tableView_);
    vsplit->addWidget(tableBox);
    vsplit->setSizes({470, 330});
    setCentralWidget(vsplit);

    progress_ = new QProgressBar;
    progress_->setRange(0, 1000);
    progress_->setMaximumWidth(260);
    progress_->setTextVisible(false);
    statusBar()->addPermanentWidget(progress_);

    connect(resultsView_, &QTableView::doubleClicked, this, [this](const QModelIndex& idx) { addResultsToTable({idx.row()}); });
    connect(resultsView_, &QTableView::customContextMenuRequested, this, &MainWindow::resultsContextMenu);
    connect(tableView_, &QTableView::customContextMenuRequested, this, &MainWindow::tableContextMenu);
    connect(tableView_, &QTableView::doubleClicked, this, [this](const QModelIndex& idx) {
        auto& e = table_->entry(idx.row());
        if (e.kind == CheatEntry::Script) {
            if (idx.column() != CheatTableModel::ColActive) editScript(idx.row());
            return;
        }
        if (idx.column() == CheatTableModel::ColValue) changeValue({idx.row()});
        else if (idx.column() == CheatTableModel::ColDescription || idx.column() == CheatTableModel::ColAddress)
            tableView_->edit(idx);
    });
    connect(addAddr, &QPushButton::clicked, this, &MainWindow::addAddressManually);
    connect(addScript, &QPushButton::clicked, this, [this] {
        ScriptEditor ed(proc_, tr("Nouveau script"), QString(), this);
        if (ed.exec() == QDialog::Accepted) addScriptEntry(ed.description(), ed.script());
    });
    // Suppr pour supprimer, Espace pour (dés)activer
    auto* del = new QAction(tableView_);
    del->setShortcut(QKeySequence::Delete);
    del->setShortcutContext(Qt::WidgetShortcut);
    connect(del, &QAction::triggered, this, [this] { table_->removeEntries(selectedTableRows()); });
    tableView_->addAction(del);
    auto* toggle = new QAction(tableView_);
    toggle->setShortcut(Qt::Key_Space);
    toggle->setShortcutContext(Qt::WidgetShortcut);
    connect(toggle, &QAction::triggered, this, [this] {
        for (int r : selectedTableRows()) {
            QString err;
            if (!table_->setActive(r, !table_->entry(r).active, &err)) error(err);
        }
    });
    tableView_->addAction(toggle);
}

QWidget* MainWindow::buildScanPanel()
{
    auto* panel = new QWidget;
    auto* lay = new QVBoxLayout(panel);
    lay->setContentsMargins(8, 0, 0, 0);

    auto* btnRow = new QHBoxLayout;
    firstBtn_ = new QPushButton(tr("Premier scan"));
    firstBtn_->setObjectName("primary");
    nextBtn_ = new QPushButton(tr("Scan suivant"));
    undoBtn_ = new QPushButton(tr("Annuler le scan"));
    cancelBtn_ = new QPushButton(tr("Stop"));
    cancelBtn_->setVisible(false);
    btnRow->addWidget(firstBtn_);
    btnRow->addWidget(nextBtn_);
    btnRow->addWidget(undoBtn_);
    btnRow->addWidget(cancelBtn_);
    lay->addLayout(btnRow);

    auto* valBox = new QGroupBox(tr("Valeur"));
    auto* grid = new QGridLayout(valBox);
    value1_ = new QLineEdit;
    value1_->setPlaceholderText(tr("Valeur recherchée"));
    value2_ = new QLineEdit;
    andLabel_ = new QLabel(tr("et"));
    hex_ = new QCheckBox(tr("Hexa"));
    grid->addWidget(value1_, 0, 0);
    grid->addWidget(andLabel_, 0, 1);
    grid->addWidget(value2_, 0, 2);
    grid->addWidget(hex_, 0, 3);
    grid->addWidget(new QLabel(tr("Type de scan :")), 1, 0);
    scanType_ = new QComboBox;
    grid->addWidget(scanType_, 1, 1, 1, 3);
    grid->addWidget(new QLabel(tr("Type de valeur :")), 2, 0);
    valueType_ = new QComboBox;
    for (auto t : allValueTypes()) valueType_->addItem(QString::fromUtf8(valueTypeLabel(t)), static_cast<int>(t));
    valueType_->setCurrentIndex(2);
    grid->addWidget(valueType_, 2, 1, 1, 3);
    grid->addWidget(new QLabel(tr("Flottants :")), 3, 0);
    rounding_ = new QComboBox;
    rounding_->addItem(tr("Arrondi (par défaut)"), static_cast<int>(FloatRounding::Rounded));
    rounding_->addItem(tr("Tronqué"), static_cast<int>(FloatRounding::Truncated));
    rounding_->addItem(tr("Exact"), static_cast<int>(FloatRounding::Exact));
    grid->addWidget(rounding_, 3, 1, 1, 3);
    caseSensitive_ = new QCheckBox(tr("Sensible à la casse"));
    caseSensitive_->setChecked(false);
    grid->addWidget(caseSensitive_, 4, 0, 1, 4);
    lay->addWidget(valBox);

    auto* opt = new QGroupBox(tr("Options du scan mémoire"));
    auto* form = new QFormLayout(opt);
    module_ = new QComboBox;
    module_->setEditable(false);
    form->addRow(tr("Module :"), module_);
    auto* range = new QHBoxLayout;
    start_ = new QLineEdit("0000000000000000");
    end_ = new QLineEdit("00007FFFFFFFFFFF");
    start_->setFont(monospaceFont());
    end_->setFont(monospaceFont());
    range->addWidget(start_);
    range->addWidget(new QLabel("→"));
    range->addWidget(end_);
    form->addRow(tr("Plage :"), range);
    auto* flags = new QHBoxLayout;
    writable_ = new QCheckBox(tr("Inscriptible"));
    writable_->setTristate(true);
    writable_->setCheckState(Qt::Checked);
    writable_->setToolTip(tr("Coché : oui · décoché : non · grisé : indifférent"));
    executable_ = new QCheckBox(tr("Exécutable"));
    executable_->setTristate(true);
    executable_->setCheckState(Qt::PartiallyChecked);
    executable_->setToolTip(writable_->toolTip());
    flags->addWidget(writable_);
    flags->addWidget(executable_);
    flags->addStretch();
    form->addRow(tr("Mémoire :"), flags);
    auto* fast = new QHBoxLayout;
    fastScan_ = new QCheckBox(tr("Scan rapide, alignement"));
    fastScan_->setChecked(true);
    alignment_ = new QSpinBox;
    alignment_->setRange(0, 64);
    alignment_->setSpecialValueText(tr("auto"));
    alignment_->setValue(0);
    fast->addWidget(fastScan_);
    fast->addWidget(alignment_);
    fast->addStretch();
    form->addRow(QString(), fast);
    pauseScan_ = new QCheckBox(tr("Mettre le jeu en pause pendant le scan"));
    form->addRow(QString(), pauseScan_);
    lay->addWidget(opt);
    lay->addStretch();

    connect(firstBtn_, &QPushButton::clicked, this, [this] {
        if (scanner_ && scanner_->hasResults()) {
            scanner_->reset();
            results_->clear();
            updateScanUi();
        } else {
            startScan(true);
        }
    });
    connect(nextBtn_, &QPushButton::clicked, this, [this] { startScan(false); });
    connect(value1_, &QLineEdit::returnPressed, this, [this] { startScan(!(scanner_ && scanner_->hasResults())); });
    connect(value2_, &QLineEdit::returnPressed, this, [this] { startScan(!(scanner_ && scanner_->hasResults())); });
    connect(undoBtn_, &QPushButton::clicked, this, &MainWindow::undoScan);
    connect(cancelBtn_, &QPushButton::clicked, this, [this] {
        if (scanner_) scanner_->cancel();
    });
    connect(scanType_, &QComboBox::currentIndexChanged, this, &MainWindow::updateScanUi);
    connect(valueType_, &QComboBox::currentIndexChanged, this, [this] {
        updateScanTypes();
        updateScanUi();
    });
    connect(hex_, &QCheckBox::toggled, results_, &ScanResultsModel::setHex);
    return panel;
}

void MainWindow::buildMenus()
{
    auto* file = menuBar()->addMenu(tr("&Fichier"));
    file->addAction(tr("Nouvelle table"), QKeySequence::New, this, &MainWindow::newTable);
    file->addAction(tr("Ouvrir une table…"), QKeySequence::Open, this, &MainWindow::loadTableDialog);
    file->addAction(tr("Enregistrer"), QKeySequence::Save, this, [this] { saveTable(false); });
    file->addAction(tr("Enregistrer sous…"), QKeySequence::SaveAs, this, [this] { saveTable(true); });
    file->addSeparator();
    file->addAction(tr("Générer un trainer autonome…"), QKeySequence(tr("Ctrl+T")), this, &MainWindow::generateTrainer);
    file->addSeparator();
    file->addAction(tr("Quitter"), QKeySequence::Quit, this, &QWidget::close);

    auto* procMenu = menuBar()->addMenu(tr("&Processus"));
    procMenu->addAction(tr("Ouvrir un processus…"), QKeySequence(tr("Ctrl+P")), this, &MainWindow::chooseProcess);
    procMenu->addAction(tr("Lancer un exécutable…"), this, &MainWindow::launchExecutable);
    pauseAct_ = procMenu->addAction(tr("Mettre en pause"), QKeySequence(tr("Ctrl+Shift+P")), this, &MainWindow::togglePause);
    procMenu->addAction(tr("Détacher"), this, [this] { detach(); });

    auto* tools = menuBar()->addMenu(tr("&Outils"));
    tools->addAction(tr("Visualiseur mémoire"), QKeySequence(tr("Ctrl+M")), this, [this] { memoryViewer()->show(); });
    tools->addAction(tr("Scan de pointeurs…"), this, [this] { openPointerScan(0); });
    tools->addAction(tr("Ajouter une adresse…"), this, &MainWindow::addAddressManually);
    tools->addAction(tr("Nouveau script…"), this, [this] {
        ScriptEditor ed(proc_, tr("Nouveau script"), QString(), this);
        if (ed.exec() == QDialog::Accepted) addScriptEntry(ed.description(), ed.script());
    });

    auto* help = menuBar()->addMenu(tr("&Aide"));
    help->addAction(tr("Notice d'utilisation"), QKeySequence::HelpContents, this, [] {
        const char* lang = cm::language() == cm::Lang::English ? "en" : "fr";
        QDesktopServices::openUrl(QUrl(QStringLiteral("https://antidote1911.github.io/cheatmagic/?lang=%1").arg(lang)));
    });
    auto* langMenu = help->addMenu(tr("Langue"));
    auto* langGroup = new QActionGroup(this);
    const QString currentLang = QSettings().value("language", "auto").toString();
    for (const auto& [code, label] : {std::pair<QString, QString>{"auto", tr("Automatique (système)")},
                                      {"fr", QStringLiteral("Français")},
                                      {"en", QStringLiteral("English")}}) {
        auto* a = langMenu->addAction(label);
        a->setCheckable(true);
        a->setChecked(code == currentLang);
        langGroup->addAction(a);
        connect(a, &QAction::triggered, this, [this, code] {
            if (QSettings().value("language", "auto").toString() == code) return;
            QSettings().setValue("language", code);
            QMessageBox::information(this, tr("Langue"),
                                     tr("Le changement de langue sera appliqué au prochain démarrage de CheatMagic."));
        });
    }
    help->addSeparator();
    help->addAction(tr("À propos de CheatMagic"), this, [this] {
        QMessageBox::about(
            this, tr("À propos de CheatMagic"),
            tr("<h2>CheatMagic %1</h2>"
               "<p>Éditeur de mémoire et générateur de trainers pour Linux et Windows, inspiré de Cheat Engine.</p>"
               "<p>Qt %2 · C++20 · désassembleur : %3</p>"
               "<p>À utiliser sur vos jeux solo uniquement : tricher en ligne nuit aux autres joueurs "
               "et peut entraîner un bannissement.</p>")
                .arg(CHEATMAGIC_VERSION, qVersion(), disassemblerAvailable() ? "Capstone" : tr("absent")));
    });
}

// ------------------------------------------------------------------ processus

void MainWindow::chooseProcess()
{
    ProcessDialog dlg(this);
    if (dlg.exec() == QDialog::Accepted && dlg.selectedPid()) attach(dlg.selectedPid());
}

bool MainWindow::attach(uint32_t pid)
{
    if (scanning_) return false;
    detach();
    if (!proc_.open(pid)) {
        QMessageBox::warning(this, tr("Ouvrir un processus"), QString::fromStdString(proc_.lastError()));
        updateProcessUi();
        return false;
    }
    scanner_ = std::make_unique<Scanner>(proc_);
    table_->processChanged();
    if (table_->processName.isEmpty()) table_->processName = QString::fromStdString(proc_.name());
    module_->clear();
    module_->addItem(tr("(tous les modules et la mémoire)"));
    auto mods = proc_.modules(true);
    // Le module principal d'abord.
    for (auto& m : mods)
        if (m.name == proc_.name()) module_->addItem(QString::fromStdString(m.name));
    for (auto& m : mods)
        if (m.name != proc_.name()) module_->addItem(QString::fromStdString(m.name));
    statusBar()->showMessage(tr("Attaché à %1 (PID %2)").arg(QString::fromStdString(proc_.name())).arg(pid), 5000);
    updateProcessUi();
    updateScanTypes();
    updateScanUi();
    return true;
}

void MainWindow::detach(const QString& reason)
{
    if (!proc_.isOpen()) return;
    if (scanner_) scanner_->cancel();
    scanWatcher_.waitForFinished();
    // Désactive proprement les scripts si le processus vit encore.
    if (proc_.isAlive())
        for (int r = 0; r < table_->rowCount(); ++r) {
            auto& e = table_->entry(r);
            if (e.kind == CheatEntry::Script && e.active) {
                QString err;
                table_->setActive(r, false, &err);
            }
        }
    proc_.close();
    scanner_.reset();
    results_->clear();
    table_->processChanged();
    if (!reason.isEmpty()) statusBar()->showMessage(reason, 8000);
    updateProcessUi();
    updateScanUi();
}

void MainWindow::launchExecutable()
{
    QString path = QFileDialog::getOpenFileName(this, tr("Lancer un exécutable"));
    if (path.isEmpty()) return;
    if (launched_) {
        launched_->disconnect();
        launched_->deleteLater();
    }
    launched_ = new QProcess(this);
    launched_->setProcessChannelMode(QProcess::ForwardedChannels);
    launched_->setWorkingDirectory(QFileInfo(path).absolutePath());
    const bool wine = path.endsWith(".exe", Qt::CaseInsensitive)
#ifdef _WIN32
                      && false
#endif
        ;
    if (wine) launched_->start("wine", {path});
    else launched_->start(path, {});
    if (!launched_->waitForStarted(5000)) {
        QMessageBox::warning(this, tr("Lancer"), launched_->errorString());
        return;
    }
    if (!wine) {
        attach(static_cast<uint32_t>(launched_->processId()));
        return;
    }
    // Sous Wine, le processus du jeu apparaît quelques secondes plus tard.
    const QString exeName = QFileInfo(path).fileName();
    auto* t = new QTimer(this);
    auto tries = std::make_shared<int>(0);
    connect(t, &QTimer::timeout, this, [this, t, tries, exeName] {
        if (auto pid = Process::findByName(exeName.toStdString())) {
            t->deleteLater();
            attach(*pid);
        } else if (++*tries > 30) {
            t->deleteLater();
            statusBar()->showMessage(tr("Processus %1 introuvable.").arg(exeName), 5000);
        }
    });
    t->start(500);
    statusBar()->showMessage(tr("Démarrage de %1 sous Wine…").arg(exeName));
}

void MainWindow::togglePause()
{
    if (!proc_.isOpen()) return;
    bool ok = proc_.isSuspended() ? proc_.resume() : proc_.suspend();
    if (!ok) error(tr("Impossible de changer l'état du processus."));
    updateProcessUi();
}

void MainWindow::updateProcessUi()
{
    if (proc_.isOpen()) {
        processLabel_->setText(tr("<b>%1</b> &nbsp;PID %2 · %3 bits%4")
                                   .arg(QString::fromStdString(proc_.name()).toHtmlEscaped())
                                   .arg(proc_.pid())
                                   .arg(proc_.is64Bit() ? 64 : 32)
                                   .arg(proc_.isSuspended() ? tr(" · <span style='color:#fbbf24'>EN PAUSE</span>") : QString()));
    } else {
        processLabel_->setText(tr("<span style='color:#9ca3af'>Aucun processus — Ctrl+P pour en ouvrir un</span>"));
    }
    if (pauseAct_) {
        pauseAct_->setText(proc_.isSuspended() ? tr("Reprendre") : tr("Mettre en pause"));
        pauseAct_->setEnabled(proc_.isOpen());
    }
    updateTitle();
}

// ------------------------------------------------------------------ scan

void MainWindow::updateScanTypes()
{
    const bool next = scanner_ && scanner_->hasResults();
    const auto vt = static_cast<ValueType>(valueType_->currentData().toInt());
    const int prev = scanType_->currentData().isValid() ? scanType_->currentData().toInt() : 0;
    QSignalBlocker b(scanType_);
    scanType_->clear();
    std::vector<ScanType> types;
    if (!isNumeric(vt)) {
        types = {ScanType::Exact};
        if (next) types.insert(types.end(), {ScanType::Changed, ScanType::Unchanged});
    } else if (!next) {
        types = {ScanType::Exact, ScanType::Greater, ScanType::Less, ScanType::Between, ScanType::Unknown};
    } else {
        types = {ScanType::Exact,       ScanType::Greater,   ScanType::Less,    ScanType::Between,
                 ScanType::Increased,   ScanType::IncreasedBy, ScanType::Decreased, ScanType::DecreasedBy,
                 ScanType::Changed,     ScanType::Unchanged};
    }
    for (auto t : types) scanType_->addItem(QString::fromUtf8(scanTypeLabel(t)), static_cast<int>(t));
    int idx = scanType_->findData(prev);
    scanType_->setCurrentIndex(idx >= 0 ? idx : 0);
}

void MainWindow::updateScanUi()
{
    const bool open = proc_.isOpen();
    const bool has = scanner_ && scanner_->hasResults();
    if (scanType_->count() == 0) updateScanTypes();
    const auto st = static_cast<ScanType>(scanType_->currentData().toInt());
    const auto vt = static_cast<ValueType>(valueType_->currentData().toInt());
    value1_->setEnabled(scanTypeNeedsValue(st) && !scanning_);
    const bool two = scanTypeNeedsTwoValues(st);
    value2_->setVisible(two);
    andLabel_->setVisible(two);
    hex_->setEnabled(!isFloating(vt) && isNumeric(vt));
    rounding_->setEnabled(isFloating(vt));
    caseSensitive_->setEnabled(vt == ValueType::String || vt == ValueType::String16);
    alignment_->setEnabled(isNumeric(vt));
    fastScan_->setEnabled(isNumeric(vt));
    firstBtn_->setText(has ? tr("Nouveau scan") : tr("Premier scan"));
    firstBtn_->setEnabled(open && !scanning_);
    nextBtn_->setEnabled(open && has && !scanning_);
    undoBtn_->setEnabled(open && has && scanner_->canUndo() && !scanning_);
    valueType_->setEnabled(!has && !scanning_);
    cancelBtn_->setVisible(scanning_);
    module_->setEnabled(!has && !scanning_);
    if (!has) foundLabel_->setText(tr("Trouvés : 0"));
}

ScanParams MainWindow::collectParams() const
{
    ScanParams p;
    p.type = static_cast<ValueType>(valueType_->currentData().toInt());
    p.scan = static_cast<ScanType>(scanType_->currentData().toInt());
    p.value1 = value1_->text().toStdString();
    p.value2 = value2_->text().toStdString();
    p.hex = hex_->isChecked();
    p.rounding = static_cast<FloatRounding>(rounding_->currentData().toInt());
    p.caseSensitive = caseSensitive_->isChecked();
    p.start = static_cast<uint64_t>(parseInt(start_->text().toStdString(), true).value_or(0));
    p.end = static_cast<uint64_t>(parseInt(end_->text().toStdString(), true).value_or(0x7FFFFFFFFFFF));
    auto tri = [](QCheckBox* c) { return c->checkState() == Qt::Checked ? 1 : c->checkState() == Qt::Unchecked ? 0 : -1; };
    p.writable = tri(writable_);
    p.executable = tri(executable_);
    p.fastScan = fastScan_->isChecked();
    p.alignment = static_cast<uint32_t>(alignment_->value());
    p.pauseWhileScanning = pauseScan_->isChecked();
    if (module_->currentIndex() > 0) p.module = module_->currentText().toStdString();
    return p;
}

void MainWindow::startScan(bool first)
{
    if (!proc_.isOpen() || !scanner_ || scanning_) return;
    if (first && scanner_->hasResults()) return;
    ScanParams p = collectParams();
    if (scanTypeNeedsValue(p.scan) && value1_->text().trimmed().isEmpty()) {
        value1_->setFocus();
        statusBar()->showMessage(tr("Entrez une valeur à rechercher."), 4000);
        return;
    }
    scanning_ = true;
    progress_->setValue(0);
    progressTimer_.start();
    updateScanUi();
    statusBar()->showMessage(first ? tr("Premier scan en cours…") : tr("Scan suivant en cours…"));
    Scanner* sc = scanner_.get();
    scanWatcher_.setFuture(QtConcurrent::run([sc, p, first]() {
        ScanOutcome o;
        std::string err;
        o.ok = first ? sc->firstScan(p, &err) : sc->nextScan(p, &err);
        o.error = QString::fromStdString(err);
        return o;
    }));
}

void MainWindow::scanFinished()
{
    scanning_ = false;
    progressTimer_.stop();
    progress_->setValue(1000);
    auto o = scanWatcher_.result();
    if (!o.ok) {
        statusBar()->showMessage(o.error, 6000);
        if (!o.error.contains(tr("annulé"))) error(o.error);
    } else {
        QString msg = tr("Scan terminé : %L1 résultat(s).").arg(scanner_->count());
        if (const quint64 disk = scanner_->snapshotBytesOnDisk())
            msg += tr(" Instantané de %L1 Mio conservé sur disque.").arg(disk >> 20);
        statusBar()->showMessage(msg, 5000);
    }
    updateScanTypes();
    showResults();
    updateScanUi();
}

void MainWindow::undoScan()
{
    if (scanner_ && scanner_->undo()) {
        showResults();
        updateScanUi();
    }
}

void MainWindow::showResults()
{
    if (!scanner_ || !scanner_->hasResults()) {
        results_->clear();
        foundLabel_->setText(tr("Trouvés : 0"));
        return;
    }
    const size_t n = scanner_->count();
    results_->setResults(scanner_->results(0, kMaxDisplayedResults), scanner_->valueType(), hex_->isChecked());
    foundLabel_->setText(n > kMaxDisplayedResults
                             ? tr("Trouvés : %L1 (affichage des %L2 premiers — affinez avec « Scan suivant »)")
                                   .arg(n)
                                   .arg(kMaxDisplayedResults)
                             : tr("Trouvés : %L1").arg(n));
}

// ------------------------------------------------------------------ table

QList<int> MainWindow::selectedTableRows() const
{
    QList<int> rows;
    for (auto& i : tableView_->selectionModel()->selectedRows()) rows << i.row();
    if (rows.isEmpty() && tableView_->currentIndex().isValid()) rows << tableView_->currentIndex().row();
    return rows;
}

QList<int> MainWindow::selectedResultRows() const
{
    QList<int> rows;
    for (auto& i : resultsView_->selectionModel()->selectedRows()) rows << i.row();
    return rows;
}

void MainWindow::addEntry(const QString& description, const QString& address, ValueType type, int length)
{
    CheatEntry e;
    e.description = description;
    e.address = address;
    e.type = type;
    e.length = length;
    table_->addEntry(e);
    tableView_->scrollToBottom();
}

void MainWindow::addScriptEntry(const QString& description, const QString& script)
{
    CheatEntry e;
    e.kind = CheatEntry::Script;
    e.description = description;
    e.script = script;
    table_->addEntry(e);
    tableView_->scrollToBottom();
}

void MainWindow::addResultsToTable(const QList<int>& rows)
{
    for (int r : rows) {
        if (r < 0 || r >= results_->rowCount()) continue;
        addEntry(tr("Sans description"), QString::fromStdString(hexAddress(results_->address(r))), results_->type(),
                 static_cast<int>(results_->valueSize(r)));
    }
}

void MainWindow::addAddressManually()
{
    QDialog dlg(this);
    dlg.setWindowTitle(tr("Ajouter une adresse"));
    auto* form = new QFormLayout(&dlg);
    auto* desc = new QLineEdit(tr("Sans description"));
    auto* addr = new QLineEdit;
    addr->setPlaceholderText(tr("ex : 7FF6A1B2C3D4, game.exe+1F00, [[game.exe+10]+28]+8"));
    auto* type = new QComboBox;
    for (auto t : allValueTypes()) type->addItem(QString::fromUtf8(valueTypeLabel(t)), static_cast<int>(t));
    type->setCurrentIndex(2);
    auto* len = new QSpinBox;
    len->setRange(1, 4096);
    len->setValue(16);
    auto* preview = new QLabel;
    preview->setFont(monospaceFont());
    form->addRow(tr("Description :"), desc);
    form->addRow(tr("Adresse :"), addr);
    form->addRow(tr("Type :"), type);
    form->addRow(tr("Longueur (textes / AOB) :"), len);
    form->addRow(tr("Valeur actuelle :"), preview);
    auto* box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(box);
    auto update = [&] {
        auto t = static_cast<ValueType>(type->currentData().toInt());
        len->setEnabled(!fixedSize(t));
        std::string err;
        auto a = evaluateAddress(&proc_, addr->text().toStdString(), &err);
        if (!a) {
            preview->setText(addr->text().isEmpty() ? QString() : QString::fromStdString(err));
            return;
        }
        size_t n = fixedSize(t) ? fixedSize(t) : static_cast<size_t>(len->value());
        std::vector<uint8_t> b(n);
        preview->setText(QString::fromStdString(hexAddress(*a)) + " = " +
                         (proc_.readExact(*a, b.data(), n) ? QString::fromStdString(formatValue(t, b.data(), n)) : "??"));
    };
    connect(addr, &QLineEdit::textChanged, &dlg, update);
    connect(type, &QComboBox::currentIndexChanged, &dlg, update);
    connect(box, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted || addr->text().trimmed().isEmpty()) return;
    auto t = static_cast<ValueType>(type->currentData().toInt());
    addEntry(desc->text(), addr->text().trimmed(), t, fixedSize(t) ? 0 : len->value());
}

void MainWindow::editScript(int row)
{
    auto& e = table_->entry(row);
    if (e.active) {
        QMessageBox::information(this, tr("Script"), tr("Désactivez le script avant de le modifier."));
        return;
    }
    ScriptEditor ed(proc_, e.description, e.script, this);
    if (ed.exec() != QDialog::Accepted) return;
    e.description = ed.description();
    e.script = ed.script();
    table_->entryChanged(row);
    setModified(true);
}

void MainWindow::changeValue(const QList<int>& rows)
{
    if (rows.isEmpty()) return;
    auto& first = table_->entry(rows.first());
    bool ok = false;
    QString v = QInputDialog::getText(this, tr("Modifier la valeur"),
                                      tr("Nouvelle valeur pour « %1 »%2 :")
                                          .arg(first.description, rows.size() > 1 ? tr(" (et %1 autres)").arg(rows.size() - 1) : ""),
                                      QLineEdit::Normal, first.display, &ok);
    if (!ok) return;
    for (int r : rows) {
        if (table_->entry(r).kind != CheatEntry::Value) continue;
        QString err;
        if (!table_->setValue(r, v, &err)) {
            error(err);
            return;
        }
    }
}

void MainWindow::tableContextMenu(const QPoint& pos)
{
    auto rows = selectedTableRows();
    QMenu m(this);
    if (rows.isEmpty()) {
        m.addAction(tr("Ajouter une adresse…"), this, &MainWindow::addAddressManually);
        m.exec(tableView_->viewport()->mapToGlobal(pos));
        return;
    }
    const int row = rows.first();
    auto& e = table_->entry(row);
    if (e.kind == CheatEntry::Script) {
        m.addAction(tr("Modifier le script…"), this, [this, row] { editScript(row); });
    } else {
        m.addAction(tr("Modifier la valeur…"), this, [this, rows] { changeValue(rows); });
        m.addAction(tr("Modifier l'adresse"), this,
                    [this, row] { tableView_->edit(table_->index(row, CheatTableModel::ColAddress)); });
        auto* typeMenu = m.addMenu(tr("Type"));
        for (auto t : allValueTypes()) {
            auto* a = typeMenu->addAction(QString::fromUtf8(valueTypeLabel(t)), this, [this, rows, t] {
                for (int r : rows) {
                    auto& en = table_->entry(r);
                    if (en.kind != CheatEntry::Value) continue;
                    en.type = t;
                    if (!fixedSize(t) && en.length <= 0) en.length = 16;
                    en.frozen.clear();
                    en.active = false;
                    table_->entryChanged(r);
                }
                setModified(true);
            });
            a->setCheckable(true);
            a->setChecked(e.type == t);
        }
        auto* hexA = m.addAction(tr("Afficher en hexadécimal"), this, [this, rows](bool on) {
            for (int r : rows) table_->entry(r).hex = on;
            setModified(true);
        });
        hexA->setCheckable(true);
        hexA->setChecked(e.hex);
        auto* fm = m.addMenu(tr("Mode de gel"));
        for (auto mode : {FreezeMode::Normal, FreezeMode::AllowIncrease, FreezeMode::AllowDecrease}) {
            auto* a = fm->addAction(freezeModeLabel(mode), this, [this, rows, mode] {
                for (int r : rows) table_->entry(r).freeze = mode;
                setModified(true);
            });
            a->setCheckable(true);
            a->setChecked(e.freeze == mode);
        }
        m.addSeparator();
        if (e.resolved) {
            const uint64_t a = *e.resolved;
            const int size = static_cast<int>(std::min<size_t>(8, e.byteSize()));
            m.addAction(tr("Qu'est-ce qui écrit à cette adresse ?"), this, [this, a, size] { openWatch(a, size, WatchKind::Write); });
            m.addAction(tr("Qu'est-ce qui accède à cette adresse ?"), this, [this, a, size] { openWatch(a, size, WatchKind::Access); });
            m.addAction(tr("Parcourir cette zone mémoire"), this, [this, a] { memoryViewer()->gotoHex(a); });
            m.addAction(tr("Scan de pointeurs pour cette adresse…"), this, [this, a] { openPointerScan(a); });
            m.addAction(tr("Copier l'adresse"), this,
                        [a] { QApplication::clipboard()->setText(QString::fromStdString(hexAddress(a))); });
        }
    }
    m.addSeparator();
    m.addAction(tr("Monter"), this, [this, row] { table_->moveEntry(row, -1); });
    m.addAction(tr("Descendre"), this, [this, row] { table_->moveEntry(row, 1); });
    m.addAction(tr("Supprimer"), this, [this, rows] { table_->removeEntries(rows); });
    m.exec(tableView_->viewport()->mapToGlobal(pos));
}

void MainWindow::resultsContextMenu(const QPoint& pos)
{
    auto rows = selectedResultRows();
    if (rows.isEmpty()) return;
    const uint64_t a = results_->address(rows.first());
    const int size = static_cast<int>(std::min<size_t>(8, results_->valueSize(rows.first())));
    QMenu m(this);
    m.addAction(tr("Ajouter à la table (%1)").arg(rows.size()), this, [this, rows] { addResultsToTable(rows); });
    m.addSeparator();
    m.addAction(tr("Qu'est-ce qui écrit à cette adresse ?"), this, [this, a, size] { openWatch(a, size, WatchKind::Write); });
    m.addAction(tr("Qu'est-ce qui accède à cette adresse ?"), this, [this, a, size] { openWatch(a, size, WatchKind::Access); });
    m.addAction(tr("Parcourir cette zone mémoire"), this, [this, a] { memoryViewer()->gotoHex(a); });
    m.addAction(tr("Scan de pointeurs pour cette adresse…"), this, [this, a] { openPointerScan(a); });
    m.addAction(tr("Copier l'adresse"), this,
                [a] { QApplication::clipboard()->setText(QString::fromStdString(hexAddress(a))); });
    m.exec(resultsView_->viewport()->mapToGlobal(pos));
}

// ------------------------------------------------------------------ outils

MemoryViewer* MainWindow::memoryViewer()
{
    if (!proc_.isOpen()) statusBar()->showMessage(tr("Ouvrez d'abord un processus."), 4000);
    if (!viewer_) {
        viewer_ = new MemoryViewer(proc_, this);
        viewer_->setAttribute(Qt::WA_DeleteOnClose);
        viewer_->setWindowFlag(Qt::Window);
        connect(viewer_, &MemoryViewer::addToTable, this, [this](uint64_t a, ValueType t) {
            addEntry(tr("Sans description"), QString::fromStdString(hexAddress(a)), t);
        });
        connect(viewer_, &MemoryViewer::addScript, this, &MainWindow::addScriptEntry);
        connect(viewer_, &MemoryViewer::watch, this, &MainWindow::openWatch);
    }
    return viewer_;
}

void MainWindow::openPointerScan(uint64_t target)
{
    if (!proc_.isOpen()) {
        error(tr("Ouvrez d'abord un processus."));
        return;
    }
    if (!pointerDlg_) {
        pointerDlg_ = new PointerScanDialog(proc_, this);
        pointerDlg_->setAttribute(Qt::WA_DeleteOnClose);
        connect(pointerDlg_, &PointerScanDialog::addToTable, this, [this](const QString& d, const QString& expr) {
            ValueType t = scanner_ && scanner_->hasResults() ? scanner_->valueType() : ValueType::Int32;
            addEntry(d, expr, t, scanner_ ? static_cast<int>(scanner_->valueSize()) : 0);
        });
    }
    if (target) pointerDlg_->setTarget(target);
    pointerDlg_->show();
    pointerDlg_->raise();
}

void MainWindow::openWatch(uint64_t address, int size, WatchKind kind)
{
    if (!proc_.isOpen()) return;
    auto* dlg = new WatchDialog(proc_, address, size, kind, this);
    connect(dlg, &WatchDialog::showDisassembly, this, [this](uint64_t a) { memoryViewer()->gotoDisasm(a); });
    connect(dlg, &WatchDialog::addScript, this, &MainWindow::addScriptEntry);
    dlg->show();
}

void MainWindow::generateTrainer()
{
    if (table_->rowCount() == 0) {
        QMessageBox::information(this, tr("Trainer"),
                                 tr("La table est vide : ajoutez d'abord des adresses (idéalement des pointeurs "
                                    "statiques ou des scripts AOB, qui restent valides après un redémarrage du jeu)."));
        return;
    }
    table_->refresh();
    QString name = proc_.isOpen() ? QString::fromStdString(proc_.name()) : table_->processName;
    TrainerDialog dlg(table_->entries(), name, this);
    dlg.exec();
}

// ------------------------------------------------------------------ fichiers

void MainWindow::newTable()
{
    if (!maybeSave()) return;
    table_->removeEntries([this] {
        QList<int> all;
        for (int i = 0; i < table_->rowCount(); ++i) all << i;
        return all;
    }());
    table_->processName.clear();
    tablePath_.clear();
    setModified(false);
}

void MainWindow::loadTableDialog()
{
    if (!maybeSave()) return;
    QSettings s;
    QString path = QFileDialog::getOpenFileName(this, tr("Ouvrir une table"), s.value("lastDir").toString(),
                                                tr("Tables (*.cmt *.ct);;Table CheatMagic (*.cmt);;Table Cheat Engine (*.ct)"));
    if (!path.isEmpty()) openTable(path);
}

bool MainWindow::openTable(const QString& path)
{
    QString err;
    if (!table_->load(path, &err)) {
        error(err);
        return false;
    }
    QSettings().setValue("lastDir", QFileInfo(path).absolutePath());
    tablePath_ = path.endsWith(".ct", Qt::CaseInsensitive) ? QString() : path;
    setModified(path.endsWith(".ct", Qt::CaseInsensitive));
    statusBar()->showMessage(tr("%1 entrée(s) chargée(s).").arg(table_->rowCount()), 5000);
    if (!proc_.isOpen() && !table_->processName.isEmpty())
        if (auto pid = Process::findByName(table_->processName.toStdString()))
            if (QMessageBox::question(this, tr("Table"),
                                      tr("Le processus « %1 » est en cours d'exécution. S'y attacher ?")
                                          .arg(table_->processName)) == QMessageBox::Yes)
                attach(*pid);
    return true;
}

bool MainWindow::saveTable(bool saveAs)
{
    QString path = tablePath_;
    if (saveAs || path.isEmpty()) {
        QSettings s;
        QString suggested = s.value("lastDir").toString() + "/" +
                            (table_->processName.isEmpty() ? QStringLiteral("table") : QFileInfo(table_->processName).baseName()) + ".cmt";
        path = QFileDialog::getSaveFileName(this, tr("Enregistrer la table"), suggested, tr("Table CheatMagic (*.cmt)"));
        if (path.isEmpty()) return false;
        if (!path.endsWith(".cmt")) path += ".cmt";
    }
    QString err;
    if (!table_->save(path, &err)) {
        error(err);
        return false;
    }
    QSettings().setValue("lastDir", QFileInfo(path).absolutePath());
    tablePath_ = path;
    setModified(false);
    statusBar()->showMessage(tr("Table enregistrée : %1").arg(path), 4000);
    return true;
}

bool MainWindow::maybeSave()
{
    if (!modified_ || table_->rowCount() == 0) return true;
    auto r = QMessageBox::question(this, tr("Table modifiée"), tr("Enregistrer les modifications de la table ?"),
                                   QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    if (r == QMessageBox::Cancel) return false;
    if (r == QMessageBox::Save) return saveTable(false);
    return true;
}

void MainWindow::setModified(bool m)
{
    modified_ = m;
    updateTitle();
}

void MainWindow::updateTitle()
{
    QString t = QStringLiteral("CheatMagic");
    if (!tablePath_.isEmpty()) t += " — " + QFileInfo(tablePath_).fileName();
    if (modified_) t += " *";
    if (proc_.isOpen()) t += " — " + QString::fromStdString(proc_.name());
    setWindowTitle(t);
}

void MainWindow::error(const QString& msg)
{
    if (msg.isEmpty()) return;
    QMessageBox::warning(this, tr("CheatMagic"), msg);
}

void MainWindow::closeEvent(QCloseEvent* e)
{
    if (!maybeSave()) {
        e->ignore();
        return;
    }
    QSettings().setValue("main/geometry", saveGeometry());
    detach();
    e->accept();
}
