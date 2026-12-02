#include "trainerdialog.h"

#include "trainer.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

using namespace cm;

namespace {
enum Col { ColInclude, ColName, ColAction, ColValue, ColKey };
}

QString TrainerDialog::stubDirectory()
{
    const QString app = QCoreApplication::applicationDirPath();
    for (const QString& c : {app + "/stubs", app + "/../share/cheatmagic/stubs", app + "/../stubs"})
        if (QDir(c).exists()) return QDir(c).absolutePath();
    return app + "/stubs";
}

TrainerDialog::TrainerDialog(const std::vector<CheatEntry>& entries, const QString& processName, QWidget* parent)
    : QDialog(parent), entries_(entries)
{
    setWindowTitle(tr("Générer un trainer autonome"));
    resize(900, 640);
    auto* lay = new QVBoxLayout(this);
    auto* intro = new QLabel(tr("Le trainer est un petit exécutable <b>sans aucune dépendance</b> : il attend le jeu, "
                                "puis active les cheats avec des raccourcis clavier globaux."));
    intro->setWordWrap(true);
    lay->addWidget(intro);
    auto* form = new QFormLayout;
    title_ = new QLineEdit(processName.isEmpty() ? tr("Mon trainer") : tr("Trainer %1").arg(processName));
    process_ = new QLineEdit(processName);
    process_->setPlaceholderText(tr("Nom de l'exécutable du jeu, ex : game.exe"));
    about_ = new QPlainTextEdit;
    about_->setPlaceholderText(tr("Texte affiché dans le trainer (auteur, version du jeu…)"));
    about_->setMaximumHeight(60);
    platform_ = new QComboBox;
    const QString dir = stubDirectory();
    struct Plat {
        QString label, file, ext;
    };
    for (const Plat& p : {Plat{tr("Linux (x86-64, statique)"), "trainer-stub-linux", ""},
                          Plat{tr("Windows (x64 .exe)"), "trainer-stub-windows.exe", ".exe"}}) {
        QString path = dir + "/" + p.file;
        bool ok = QFileInfo::exists(path);
        platform_->addItem(ok ? p.label : p.label + tr(" — stub absent"), QStringList{path, p.ext});
    }
#ifdef _WIN32
    platform_->setCurrentIndex(1);
#endif
    output_ = new QLineEdit;
    auto* browse = new QPushButton(tr("Parcourir…"));
    auto* outRow = new QHBoxLayout;
    outRow->addWidget(output_, 1);
    outRow->addWidget(browse);
    form->addRow(tr("Titre :"), title_);
    form->addRow(tr("Processus du jeu :"), process_);
    form->addRow(tr("À propos :"), about_);
    form->addRow(tr("Plateforme cible :"), platform_);
    form->addRow(tr("Fichier de sortie :"), outRow);
    lay->addLayout(form);

    table_ = new QTableWidget(0, 5);
    table_->setHorizontalHeaderLabels({tr("Inclure"), tr("Nom du cheat"), tr("Action"), tr("Valeur"), tr("Raccourci")});
    table_->horizontalHeader()->setSectionResizeMode(ColName, QHeaderView::Stretch);
    table_->verticalHeader()->hide();
    int nextKey = 1;
    for (size_t i = 0; i < entries_.size(); ++i) {
        const auto& e = entries_[i];
        int r = table_->rowCount();
        table_->insertRow(r);
        auto* inc = new QTableWidgetItem;
        inc->setCheckState(Qt::Checked);
        inc->setData(Qt::UserRole, static_cast<int>(i));
        table_->setItem(r, ColInclude, inc);
        table_->setItem(r, ColName, new QTableWidgetItem(e.description));
        auto* action = new QComboBox;
        if (e.kind == CheatEntry::Script) {
            action->addItem(QString::fromUtf8(trainerActionLabel(TrainerAction::ToggleScript)),
                            static_cast<int>(TrainerAction::ToggleScript));
        } else {
            for (auto a : {TrainerAction::ToggleFreeze, TrainerAction::SetValue, TrainerAction::AddValue}) {
                if (a == TrainerAction::AddValue && !isNumeric(e.type)) continue;
                action->addItem(QString::fromUtf8(trainerActionLabel(a)), static_cast<int>(a));
            }
        }
        table_->setCellWidget(r, ColAction, action);
        auto* val = new QTableWidgetItem(e.kind == CheatEntry::Script ? QString() : (e.display == "??" ? "" : e.display));
        if (e.kind == CheatEntry::Script) val->setFlags(Qt::NoItemFlags);
        table_->setItem(r, ColValue, val);
        auto* key = new QComboBox;
        for (auto k : allHotkeys()) key->addItem(QString::fromStdString(hotkeyName(k)), static_cast<int>(k));
        if (nextKey <= 12) key->setCurrentIndex(nextKey++);
        table_->setCellWidget(r, ColKey, key);
    }
    table_->resizeColumnsToContents();
    table_->horizontalHeader()->setSectionResizeMode(ColName, QHeaderView::Stretch);
    lay->addWidget(table_, 1);
    auto* box = new QDialogButtonBox(QDialogButtonBox::Cancel);
    auto* gen = box->addButton(tr("Générer le trainer"), QDialogButtonBox::AcceptRole);
    gen->setObjectName("primary");
    lay->addWidget(box);

    auto updateOutput = [this] {
        QString ext = platform_->currentData().toStringList().value(1);
        QString base = title_->text().trimmed();
        base.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_\\-]+")), QStringLiteral("_"));
        if (base.isEmpty()) base = "trainer";
        QString dirPath = output_->text().isEmpty() ? QDir::homePath() : QFileInfo(output_->text()).absolutePath();
        output_->setText(dirPath + "/" + base + ext);
    };
    updateOutput();
    connect(platform_, &QComboBox::currentIndexChanged, this, updateOutput);
    connect(title_, &QLineEdit::editingFinished, this, updateOutput);
    connect(browse, &QPushButton::clicked, this, [this] {
        QString p = QFileDialog::getSaveFileName(this, tr("Enregistrer le trainer"), output_->text());
        if (!p.isEmpty()) output_->setText(p);
    });
    connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(gen, &QPushButton::clicked, this, &TrainerDialog::generate);
}

void TrainerDialog::generate()
{
    TrainerConfig cfg;
    cfg.title = title_->text().trimmed().toStdString();
    cfg.processName = process_->text().trimmed().toStdString();
    cfg.about = about_->toPlainText().trimmed().toStdString();
    if (cfg.processName.empty()) {
        QMessageBox::warning(this, tr("Trainer"), tr("Indiquez le nom du processus du jeu."));
        return;
    }
    for (int r = 0; r < table_->rowCount(); ++r) {
        if (table_->item(r, ColInclude)->checkState() != Qt::Checked) continue;
        const auto& e = entries_[static_cast<size_t>(table_->item(r, ColInclude)->data(Qt::UserRole).toInt())];
        TrainerCheat c;
        c.name = table_->item(r, ColName)->text().toStdString();
        c.action = static_cast<TrainerAction>(static_cast<QComboBox*>(table_->cellWidget(r, ColAction))->currentData().toInt());
        c.key = static_cast<HotKey>(static_cast<QComboBox*>(table_->cellWidget(r, ColKey))->currentData().toInt());
        c.address = e.address.toStdString();
        c.type = e.type;
        c.hex = e.hex;
        c.value = table_->item(r, ColValue)->text().trimmed().toStdString();
        c.script = e.script.toStdString();
        if (c.action != TrainerAction::ToggleScript && !encodeValue(c.type, c.value, c.hex)) {
            QMessageBox::warning(this, tr("Trainer"),
                                 tr("Valeur invalide pour « %1 » : « %2 »").arg(QString::fromStdString(c.name),
                                                                               QString::fromStdString(c.value)));
            return;
        }
        if (c.key == HotKey::None)
            if (QMessageBox::question(this, tr("Trainer"),
                                      tr("« %1 » n'a pas de raccourci : il ne pourra pas être activé. Continuer ?")
                                          .arg(QString::fromStdString(c.name))) != QMessageBox::Yes)
                return;
        cfg.cheats.push_back(std::move(c));
    }
    if (cfg.cheats.empty()) {
        QMessageBox::warning(this, tr("Trainer"), tr("Aucun cheat sélectionné."));
        return;
    }
    const QString stub = platform_->currentData().toStringList().value(0);
    if (!QFileInfo::exists(stub)) {
        QMessageBox::warning(this, tr("Trainer"),
                             tr("Stub introuvable :\n%1\n\nCompilez la cible « trainer-stub » (et, sous Linux, le stub "
                                "Windows avec MinGW).")
                                 .arg(stub));
        return;
    }
    std::string err;
    const QString out = output_->text();
    if (!buildTrainer(QDir::toNativeSeparators(stub).toStdString(), QDir::toNativeSeparators(out).toStdString(), cfg, &err)) {
        QMessageBox::critical(this, tr("Trainer"), QString::fromStdString(err));
        return;
    }
    QMessageBox::information(
        this, tr("Trainer généré"),
        tr("Trainer créé :\n%1\n\n%2 cheat(s). Lancez-le puis démarrez le jeu.%3")
            .arg(out)
            .arg(cfg.cheats.size())
            .arg(out.endsWith(".exe") ? QString() : tr("\nSous Linux : sudo %1 (accès mémoire + raccourcis globaux).").arg(out)));
    accept();
}
