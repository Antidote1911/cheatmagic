#include "mainwindow.h"
#include "style.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QApplication::setApplicationName("CheatMagic");
    QApplication::setOrganizationName("CheatMagic");
    QApplication::setApplicationVersion(CHEATMAGIC_VERSION);
    QApplication::setWindowIcon(QIcon(":/icons/cheatmagic.svg"));
    applyCheatMagicStyle(app);

    QCommandLineParser parser;
    parser.setApplicationDescription("CheatMagic — éditeur de mémoire et générateur de trainers");
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption pidOpt({"p", "pid"}, "S'attacher au processus PID.", "pid");
    parser.addOption(pidOpt);
    parser.addPositionalArgument("table", "Table à ouvrir (.cmt ou .ct).", "[table]");
    parser.process(app);

    MainWindow w;
    w.show();
    if (!parser.positionalArguments().isEmpty()) w.openTable(parser.positionalArguments().first());
    if (parser.isSet(pidOpt)) w.attach(parser.value(pidOpt).toUInt());
    return app.exec();
}
