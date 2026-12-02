#include "style.h"

#include <QApplication>
#include <QFontDatabase>
#include <QPalette>
#include <QStyleFactory>

void applyCheatMagicStyle(QApplication& app)
{
    app.setStyle(QStyleFactory::create("Fusion"));
    QPalette p;
    const QColor base(0x17, 0x18, 0x1f), window(0x1f, 0x21, 0x2b), text(0xe5, 0xe7, 0xeb);
    p.setColor(QPalette::Window, window);
    p.setColor(QPalette::WindowText, text);
    p.setColor(QPalette::Base, base);
    p.setColor(QPalette::AlternateBase, QColor(0x1c, 0x1e, 0x27));
    p.setColor(QPalette::ToolTipBase, QColor(0x2a, 0x2d, 0x3a));
    p.setColor(QPalette::ToolTipText, text);
    p.setColor(QPalette::Text, text);
    p.setColor(QPalette::Button, QColor(0x2a, 0x2d, 0x3a));
    p.setColor(QPalette::ButtonText, text);
    p.setColor(QPalette::BrightText, Qt::red);
    p.setColor(QPalette::Link, Colors::Accent);
    p.setColor(QPalette::Highlight, QColor(0x6d, 0x28, 0xd9));
    p.setColor(QPalette::HighlightedText, Qt::white);
    p.setColor(QPalette::PlaceholderText, QColor(0x6b, 0x72, 0x80));
    p.setColor(QPalette::Disabled, QPalette::Text, QColor(0x6b, 0x72, 0x80));
    p.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(0x6b, 0x72, 0x80));
    p.setColor(QPalette::Disabled, QPalette::WindowText, QColor(0x6b, 0x72, 0x80));
    app.setPalette(p);
    app.setStyleSheet(R"(
        QGroupBox { border: 1px solid #343846; border-radius: 6px; margin-top: 10px; padding-top: 6px; }
        QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; color: #a78bfa; }
        QPushButton { padding: 5px 12px; border-radius: 5px; border: 1px solid #3b3f51; background: #2a2d3a; }
        QPushButton:hover { background: #343848; }
        QPushButton:pressed { background: #3f2b7a; }
        QPushButton:disabled { color: #6b7280; background: #22242e; }
        QPushButton#primary { background: #6d28d9; border-color: #7c3aed; color: white; font-weight: bold; }
        QPushButton#primary:hover { background: #7c3aed; }
        QPushButton#primary:disabled { background: #3b2a63; color: #9ca3af; }
        QLineEdit, QSpinBox, QComboBox, QPlainTextEdit { border: 1px solid #343846; border-radius: 4px; padding: 3px; background: #15161c; }
        QLineEdit:focus, QPlainTextEdit:focus { border-color: #7c3aed; }
        QHeaderView::section { background: #252834; border: none; border-right: 1px solid #343846; padding: 4px; }
        QTableView { gridline-color: #2a2d3a; selection-background-color: #4c1d95; }
        QToolBar { border: none; spacing: 4px; padding: 3px; }
        QProgressBar { border: 1px solid #343846; border-radius: 4px; text-align: center; background: #15161c; }
        QProgressBar::chunk { background: #7c3aed; border-radius: 3px; }
        QStatusBar { color: #9ca3af; }
    )");
}

QFont monospaceFont()
{
    QFont f = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    f.setStyleHint(QFont::Monospace);
    return f;
}
