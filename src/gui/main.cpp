#include "i18n.hpp"
#include "mainwindow.h"
#include "style.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>
#include <QLibraryInfo>
#include <QSettings>
#include <QTranslator>

namespace {

// Les textes sources de l'interface sont en français ; ce traducteur fournit l'anglais depuis la
// table du cœur (src/core/i18n_en.inc), sans fichier .qm ni outil Qt Linguist.
class TableTranslator : public QTranslator {
public:
    using QTranslator::QTranslator;
    QString translate(const char*, const char* sourceText, const char*, int) const override
    {
        const char* en = sourceText ? cm::englishFor(sourceText) : nullptr;
        return en ? QString::fromUtf8(en) : QString();
    }
    bool isEmpty() const override { return false; }
};

// Choix de la langue : --lang, sinon le réglage enregistré, sinon la langue du système.
cm::Lang pickLanguage(int argc, char** argv)
{
    QString want = QSettings().value("language", "auto").toString();
    for (int i = 1; i < argc; ++i) {
        const QString a = QString::fromLocal8Bit(argv[i]);
        if (a == "--lang" && i + 1 < argc) want = QString::fromLocal8Bit(argv[i + 1]);
        else if (a.startsWith("--lang=")) want = a.mid(7);
    }
    if (want == "fr") return cm::Lang::French;
    if (want == "en") return cm::Lang::English;
    return cm::systemLanguage();
}

} // namespace

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("CheatMagic");
    QApplication::setOrganizationName("CheatMagic");
    QApplication::setApplicationVersion(CHEATMAGIC_VERSION);
    QApplication::setWindowIcon(QIcon(":/icons/cheatmagic.svg"));
    applyCheatMagicStyle(app);

    const cm::Lang lang = pickLanguage(argc, argv);
    cm::setLanguage(lang);
    TableTranslator english;
    QTranslator qtFrench;
    if (lang == cm::Lang::English) {
        QLocale::setDefault(QLocale(QLocale::English));
        app.installTranslator(&english);
    } else {
        // Boutons et dialogues standard de Qt (Annuler, sélecteur de fichiers…) en français.
        QLocale::setDefault(QLocale(QLocale::French, QLocale::France));
        if (qtFrench.load("qtbase_fr", QLibraryInfo::path(QLibraryInfo::TranslationsPath))) app.installTranslator(&qtFrench);
    }

    QCommandLineParser parser;
    parser.setApplicationDescription(QString::fromUtf8(cm::T("CheatMagic — éditeur de mémoire et générateur de trainers")));
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption pidOpt({"p", "pid"}, QString::fromUtf8(cm::T("S'attacher au processus PID.")), "pid");
    parser.addOption(pidOpt);
    QCommandLineOption langOpt("lang", QString::fromUtf8(cm::T("Langue de l'interface : fr, en ou auto.")), "fr|en|auto");
    parser.addOption(langOpt);
    parser.addPositionalArgument("table", QString::fromUtf8(cm::T("Table à ouvrir (.cmt ou .ct).")), "[table]");
    parser.process(app);

    MainWindow w;
    w.show();
    if (!parser.positionalArguments().isEmpty()) w.openTable(parser.positionalArguments().first());
    if (parser.isSet(pidOpt)) w.attach(parser.value(pidOpt).toUInt());
    return app.exec();
}
