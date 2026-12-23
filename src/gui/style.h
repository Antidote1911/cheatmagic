#pragma once

#include <QColor>
#include <QFont>

class QApplication;

void applyCheatMagicStyle(QApplication& app);
QFont monospaceFont();

namespace Colors {
inline const QColor Static{0x4a, 0xde, 0x80};  // adresse dans un module (statique)
inline const QColor Changed{0xf8, 0x71, 0x71}; // valeur modifiée
inline const QColor Accent{0xa7, 0x8b, 0xfa};
inline const QColor Dim{0x9c, 0xa3, 0xaf};
inline const QColor Jump{0xfb, 0xbf, 0x24};
inline const QColor Call{0x60, 0xa5, 0xfa};
inline const QColor Patch{0xfb, 0x92, 0x3c};  // code modifié (patch manuel ou script actif)
} // namespace Colors
