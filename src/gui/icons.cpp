#include "icons.h"

#include <QHash>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

namespace {

const QColor kInk{0xd1, 0xd5, 0xdb};    // trait principal (thème sombre)
const QColor kAccent{0xa7, 0x8b, 0xfa}; // violet de l'application
const QColor kGreen{0x4a, 0xde, 0x80};
const QColor kRed{0xf8, 0x71, 0x71};
const QColor kYellow{0xfb, 0xbf, 0x24};
const QColor kBlue{0x60, 0xa5, 0xfa};

// Dessine 'name' dans une grille de 24 × 24 unités.
void draw(QPainter& p, const QString& name)
{
    auto pen = [&](const QColor& c, qreal w = 1.8) {
        p.setPen(QPen(c, w, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
    };
    auto fill = [&](const QColor& c) {
        p.setPen(Qt::NoPen);
        p.setBrush(c);
    };
    auto arrowHead = [&](QPointF tip, QPointF dir, const QColor& c) {
        // pointe de flèche pleine vers 'dir' (unitaire)
        const QPointF n(-dir.y(), dir.x());
        QPolygonF t;
        t << tip << tip - dir * 4.5 + n * 3.2 << tip - dir * 4.5 - n * 3.2;
        fill(c);
        p.drawPolygon(t);
    };
    auto play = [&](qreal x, qreal y, qreal h, const QColor& c) {
        QPolygonF t;
        t << QPointF(x, y) << QPointF(x + h * 0.87, y + h / 2) << QPointF(x, y + h);
        fill(c);
        p.drawPolygon(t);
    };
    auto bug = [&](const QColor& c) {
        pen(c);
        p.drawEllipse(QRectF(7.5, 7.5, 9, 12));
        p.drawLine(QPointF(12, 10), QPointF(12, 19));
        p.drawArc(QRectF(9, 3.5, 6, 6), 0, 180 * 16);
        for (qreal y : {10.5, 13.5, 17.0}) {
            p.drawLine(QPointF(7.5, y), QPointF(4, y - 1.5));
            p.drawLine(QPointF(16.5, y), QPointF(20, y - 1.5));
        }
    };
    auto codeLines = [&](qreal x0) {
        pen(kInk, 1.6);
        for (int i = 0; i < 4; ++i) p.drawLine(QPointF(x0, 5 + i * 4.6), QPointF(x0 + (i % 2 ? 7 : 10), 5 + i * 4.6));
    };

    if (name == "process") {
        pen(kInk);
        p.drawRoundedRect(QRectF(3, 4, 18, 13), 2, 2);
        p.drawLine(QPointF(9, 20.5), QPointF(15, 20.5));
        p.drawLine(QPointF(12, 17), QPointF(12, 20.5));
        play(10, 7.5, 6, kAccent);
    } else if (name == "launch") {
        pen(kInk);
        p.drawRoundedRect(QRectF(3, 3, 18, 18), 3, 3);
        play(9, 7, 10, kGreen);
    } else if (name == "launchDebug") {
        bug(kInk);
        play(14, 13, 9, kGreen);
    } else if (name == "debug") {
        bug(kAccent);
    } else if (name == "detach") {
        bug(kInk);
        pen(kRed, 2.2);
        p.drawLine(QPointF(4, 20), QPointF(20, 4));
    } else if (name == "memory") {
        pen(kInk);
        p.drawRoundedRect(QRectF(5, 5, 14, 14), 2, 2);
        for (qreal v : {8.5, 12.0, 15.5}) {
            p.drawLine(QPointF(v, 2), QPointF(v, 5));
            p.drawLine(QPointF(v, 19), QPointF(v, 22));
            p.drawLine(QPointF(2, v), QPointF(5, v));
            p.drawLine(QPointF(19, v), QPointF(22, v));
        }
        fill(kAccent);
        p.drawRoundedRect(QRectF(9, 9, 6, 6), 1, 1);
    } else if (name == "pointer") {
        pen(kInk);
        p.drawRoundedRect(QRectF(2.5, 3, 7, 7), 1.5, 1.5);
        p.drawRoundedRect(QRectF(14.5, 14, 7, 7), 1.5, 1.5);
        pen(kAccent);
        QPainterPath path(QPointF(9.5, 6.5));
        path.cubicTo(QPointF(16, 6.5), QPointF(18, 8), QPointF(18, 11.5));
        p.drawPath(path);
        arrowHead(QPointF(18, 14), QPointF(0, 1), kAccent);
    } else if (name == "trainer") {
        pen(kInk);
        QPainterPath pad;
        pad.addRoundedRect(QRectF(2.5, 7, 19, 11), 5.5, 5.5);
        p.drawPath(pad);
        p.drawLine(QPointF(7.5, 10), QPointF(7.5, 15));
        p.drawLine(QPointF(5, 12.5), QPointF(10, 12.5));
        fill(kAccent);
        p.drawEllipse(QPointF(15.5, 11), 1.4, 1.4);
        p.drawEllipse(QPointF(18, 13.8), 1.4, 1.4);
    } else if (name == "pause") {
        fill(kYellow);
        p.drawRoundedRect(QRectF(6, 5, 4, 14), 1, 1);
        p.drawRoundedRect(QRectF(14, 5, 4, 14), 1, 1);
    } else if (name == "resume" || name == "run") {
        play(7, 4.5, 15, kGreen);
    } else if (name == "stepInto" || name == "stepOver" || name == "stepOut") {
        codeLines(name == "stepOver" ? 3 : 13);
        pen(kBlue, 2);
        if (name == "stepInto") {
            QPainterPath a(QPointF(4, 5));
            a.cubicTo(QPointF(4, 13), QPointF(6, 14.2), QPointF(9.5, 14.2));
            p.drawPath(a);
            arrowHead(QPointF(12.5, 14.2), QPointF(1, 0), kBlue);
        } else if (name == "stepOver") {
            QPainterPath a(QPointF(15, 6));
            a.cubicTo(QPointF(22.5, 6), QPointF(22.5, 15), QPointF(18, 17.5));
            p.drawPath(a);
            arrowHead(QPointF(14.5, 19), QPointF(-0.9, 0.45), kBlue);
        } else {
            QPainterPath a(QPointF(10, 18.5));
            a.cubicTo(QPointF(4, 18.5), QPointF(4, 10), QPointF(4, 8.5));
            p.drawPath(a);
            arrowHead(QPointF(4, 4), QPointF(0, -1), kBlue);
        }
    } else if (name == "runToCursor") {
        codeLines(11);
        pen(kInk, 1.6);
        p.drawLine(QPointF(10.5, 17), QPointF(21, 17));
        play(3, 12, 10, kGreen);
    } else if (name == "breakpoint") {
        fill(kRed);
        p.drawEllipse(QPointF(12, 12), 7, 7);
        pen(QColor(255, 255, 255, 90), 1.4);
        p.drawArc(QRectF(7.5, 7.5, 9, 9), 100 * 16, 70 * 16);
    } else if (name == "trace") {
        pen(kInk, 1.6);
        for (int i = 0; i < 4; ++i) p.drawLine(QPointF(10, 5 + i * 4.6), QPointF(21, 5 + i * 4.6));
        fill(kAccent);
        for (int i = 0; i < 4; ++i) p.drawEllipse(QPointF(5, 5 + i * 4.6), 1.9, 1.9);
        pen(kAccent, 1.2);
        p.drawLine(QPointF(5, 5), QPointF(5, 18.8));
    } else if (name == "setIp") {
        codeLines(11);
        QPolygonF t;
        t << QPointF(3, 9) << QPointF(9, 14) << QPointF(3, 19);
        fill(kYellow);
        p.drawPolygon(t);
    } else if (name == "add") {
        pen(kGreen, 2.2);
        p.drawLine(QPointF(12, 5), QPointF(12, 19));
        p.drawLine(QPointF(5, 12), QPointF(19, 12));
    } else if (name == "script") {
        pen(kInk);
        p.drawRoundedRect(QRectF(4, 3, 16, 18), 2, 2);
        pen(kAccent, 1.8);
        p.drawPolyline(QPolygonF({QPointF(10, 9), QPointF(7.5, 12), QPointF(10, 15)}));
        p.drawPolyline(QPolygonF({QPointF(14, 9), QPointF(16.5, 12), QPointF(14, 15)}));
    } else if (name == "group") {
        pen(kInk);
        QPainterPath f(QPointF(3, 7));
        f.lineTo(3, 19);
        f.lineTo(21, 19);
        f.lineTo(21, 8.5);
        f.lineTo(11.5, 8.5);
        f.lineTo(9.5, 5.5);
        f.lineTo(4.5, 5.5);
        f.closeSubpath();
        p.drawPath(f);
    } else if (name == "new") {
        pen(kInk);
        QPainterPath d(QPointF(6, 3));
        d.lineTo(14, 3);
        d.lineTo(19, 8);
        d.lineTo(19, 21);
        d.lineTo(6, 21);
        d.closeSubpath();
        p.drawPath(d);
        p.drawPolyline(QPolygonF({QPointF(14, 3), QPointF(14, 8), QPointF(19, 8)}));
    } else if (name == "open") {
        pen(kInk);
        QPainterPath f(QPointF(3, 19));
        f.lineTo(3, 5.5);
        f.lineTo(9, 5.5);
        f.lineTo(11, 8);
        f.lineTo(18, 8);
        f.lineTo(18, 11);
        p.drawPath(f);
        pen(kAccent);
        QPainterPath g(QPointF(3, 19));
        g.lineTo(6.5, 11);
        g.lineTo(21.5, 11);
        g.lineTo(18, 19);
        g.closeSubpath();
        p.drawPath(g);
    } else if (name == "save") {
        pen(kInk);
        QPainterPath d(QPointF(4, 4));
        d.lineTo(17, 4);
        d.lineTo(20, 7);
        d.lineTo(20, 20);
        d.lineTo(4, 20);
        d.closeSubpath();
        p.drawPath(d);
        p.drawRect(QRectF(8, 4, 7, 5));
        fill(kAccent);
        p.drawRoundedRect(QRectF(7.5, 13, 9, 5), 1, 1);
    } else if (name == "search") {
        pen(kInk, 2);
        p.drawEllipse(QPointF(10.5, 10.5), 6, 6);
        pen(kAccent, 2.4);
        p.drawLine(QPointF(15, 15), QPointF(20, 20));
    } else if (name == "hex") {
        QFont f = p.font();
        f.setPixelSize(9);
        f.setBold(true);
        p.setFont(f);
        p.setPen(kInk);
        p.drawText(QRectF(1, 2, 22, 10), Qt::AlignCenter, "0F");
        p.setPen(kAccent);
        p.drawText(QRectF(1, 12, 22, 10), Qt::AlignCenter, "A3");
    } else if (name == "struct") {
        pen(kInk);
        p.drawRoundedRect(QRectF(3, 3, 8, 6), 1.5, 1.5);
        p.drawLine(QPointF(7, 9), QPointF(7, 18));
        p.drawLine(QPointF(7, 12.5), QPointF(12, 12.5));
        p.drawLine(QPointF(7, 18), QPointF(12, 18));
        fill(kAccent);
        p.drawRoundedRect(QRectF(13, 10.5, 8, 4), 1, 1);
        fill(kBlue);
        p.drawRoundedRect(QRectF(13, 16, 8, 4), 1, 1);
    } else if (name == "regions") {
        pen(kInk);
        p.drawRoundedRect(QRectF(3, 3, 18, 18), 2, 2);
        fill(kGreen);
        p.drawRect(QRectF(5.5, 5.5, 13, 3.2));
        fill(kBlue);
        p.drawRect(QRectF(5.5, 10.4, 7, 3.2));
        fill(kAccent);
        p.drawRect(QRectF(5.5, 15.3, 10, 3.2));
    } else if (name == "disasm") {
        codeLines(9);
        pen(kAccent, 1.8);
        p.drawPolyline(QPolygonF({QPointF(6, 8), QPointF(3, 12), QPointF(6, 16)}));
    }
}

} // namespace

QIcon icon(const QString& name)
{
    static QHash<QString, QIcon> cache;
    if (auto it = cache.constFind(name); it != cache.constEnd()) return *it;
    QIcon ic;
    for (int size : {16, 20, 24, 32, 48, 64}) {
        QPixmap pm(size, size);
        pm.fill(Qt::transparent);
        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::TextAntialiasing, true);
        p.scale(size / 24.0, size / 24.0);
        draw(p, name);
        p.end();
        ic.addPixmap(pm);
    }
    cache.insert(name, ic);
    return ic;
}
