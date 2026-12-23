#include "memoryviewer.h"

#include "cheattable.h"
#include "debugger.hpp"
#include "debuggerpanels.h"
#include "icons.h"
#include "disasmtools.h"
#include "expression.hpp"
#include "patchdialog.h"
#include "process.hpp"
#include "scripteditor.h"
#include "style.h"
#include "symbols.hpp"

#include <QApplication>
#include <QToolBar>
#include <QDockWidget>
#include <QPolygon>
#include <QClipboard>
#include <QContextMenuEvent>
#include <QDateTime>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QScrollBar>
#include <QSplitter>
#include <QStatusBar>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

using namespace cm;

namespace {
constexpr int kBytesPerRow = 16;
constexpr int kMid = 500;

void setupScrollBar(QAbstractScrollArea* area, const std::function<void(int)>& scroll)
{
    auto* sb = area->verticalScrollBar();
    sb->setRange(0, 2 * kMid);
    sb->setValue(kMid);
    sb->setSingleStep(1);
    sb->setPageStep(20);
    QObject::connect(sb, &QScrollBar::valueChanged, area, [sb, scroll](int v) {
        if (v == kMid) return;
        int delta = v - kMid;
        QSignalBlocker b(sb);
        sb->setValue(kMid);
        scroll(delta);
    });
}

QString addrText(const Process& proc, uint64_t a)
{
    return QString::fromStdString(hexAddress(a)).rightJustified(proc.is64Bit() ? 12 : 8, '0');
}
} // namespace

// ====================================================================== HexView

HexView::HexView(Process& proc, QWidget* parent) : QAbstractScrollArea(parent), proc_(proc)
{
    setFont(monospaceFont());
    viewport()->setCursor(Qt::IBeamCursor);
    setFocusPolicy(Qt::StrongFocus);
    setupScrollBar(this, [this](int d) { scrollRows(d); });
    auto* t = new QTimer(this);
    connect(t, &QTimer::timeout, viewport(), qOverload<>(&QWidget::update));
    t->start(250);
}

int HexView::visibleRows() const { return std::max(1, viewport()->height() / std::max(1, lineH_)); }

void HexView::setAddress(uint64_t address, bool select)
{
    top_ = address & ~uint64_t(kBytesPerRow - 1);
    if (select) {
        sel_ = address;
        lowNibble_ = false;
        emit selectionChanged(sel_);
    }
    viewport()->update();
}

void HexView::scrollRows(int64_t rows)
{
    top_ += static_cast<uint64_t>(rows * kBytesPerRow);
    viewport()->update();
}

void HexView::ensureVisible()
{
    const uint64_t rows = static_cast<uint64_t>(visibleRows());
    if (sel_ < top_) top_ = sel_ & ~uint64_t(kBytesPerRow - 1);
    else if (sel_ >= top_ + rows * kBytesPerRow) top_ = (sel_ & ~uint64_t(kBytesPerRow - 1)) - (rows - 1) * kBytesPerRow;
}

void HexView::paintEvent(QPaintEvent*)
{
    QPainter p(viewport());
    p.setFont(font());
    QFontMetrics fm(font());
    charW_ = fm.horizontalAdvance(QLatin1Char('0'));
    lineH_ = fm.height();
    p.fillRect(viewport()->rect(), palette().base());
    const int rows = visibleRows() + 1;
    const int addrChars = proc_.is64Bit() ? 12 : 8;
    const int hexX = (addrChars + 2) * charW_;
    const int asciiX = hexX + (kBytesPerRow * 3 + 1) * charW_;
    std::vector<uint8_t> buf(static_cast<size_t>(rows * kBytesPerRow));
    std::vector<bool> ok(static_cast<size_t>(rows), false);
    if (proc_.isOpen()) {
        size_t got = proc_.read(top_, buf.data(), buf.size());
        for (int r = 0; r < rows; ++r) {
            size_t off = static_cast<size_t>(r * kBytesPerRow);
            if (off + kBytesPerRow <= got) ok[static_cast<size_t>(r)] = true;
            else ok[static_cast<size_t>(r)] = proc_.readExact(top_ + off, buf.data() + off, kBytesPerRow);
        }
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    std::map<uint64_t, uint8_t> seen;
    for (int r = 0; r < rows; ++r) {
        const int y = r * lineH_ + fm.ascent();
        const uint64_t rowAddr = top_ + static_cast<uint64_t>(r * kBytesPerRow);
        p.setPen(Colors::Dim);
        p.drawText(0, y, addrText(proc_, rowAddr));
        for (int c = 0; c < kBytesPerRow; ++c) {
            const uint64_t a = rowAddr + static_cast<uint64_t>(c);
            const int x = hexX + c * 3 * charW_;
            const int ax = asciiX + c * charW_;
            if (a == sel_) {
                QColor hl = palette().highlight().color();
                p.fillRect(x - 1, r * lineH_, 2 * charW_ + 2, lineH_, hl);
                p.fillRect(ax, r * lineH_, charW_, lineH_, hl.darker(140));
                if (hasFocus()) p.fillRect(x + (lowNibble_ ? charW_ : 0), r * lineH_ + lineH_ - 2, charW_, 2, Qt::white);
            }
            if (!ok[static_cast<size_t>(r)]) {
                p.setPen(Colors::Dim);
                p.drawText(x, y, QStringLiteral("??"));
                continue;
            }
            uint8_t b = buf[static_cast<size_t>(r * kBytesPerRow + c)];
            auto it = last_.find(a);
            if (it != last_.end() && it->second != b) changedAt_[a] = now;
            seen[a] = b;
            auto ch = changedAt_.find(a);
            bool changed = ch != changedAt_.end() && now - ch->second < 1500;
            p.setPen(changed ? Colors::Changed : (b == 0 ? Colors::Dim : palette().text().color()));
            p.drawText(x, y, QString::fromStdString(toHex(&b, 1)));
            p.drawText(ax, y, QString(QChar((b >= 0x20 && b < 0x7f) ? b : '.')));
        }
    }
    last_ = std::move(seen);
    for (auto it = changedAt_.begin(); it != changedAt_.end();)
        it = (now - it->second > 3000) ? changedAt_.erase(it) : std::next(it);
}

void HexView::keyPressEvent(QKeyEvent* e)
{
    const int64_t page = static_cast<int64_t>(visibleRows()) * kBytesPerRow;
    auto move = [&](int64_t d) {
        sel_ += static_cast<uint64_t>(d);
        lowNibble_ = false;
        ensureVisible();
        emit selectionChanged(sel_);
        viewport()->update();
    };
    switch (e->key()) {
    case Qt::Key_Left: move(-1); return;
    case Qt::Key_Right: move(1); return;
    case Qt::Key_Up: move(-kBytesPerRow); return;
    case Qt::Key_Down: move(kBytesPerRow); return;
    case Qt::Key_PageUp: top_ -= static_cast<uint64_t>(page); move(-page); return;
    case Qt::Key_PageDown: top_ += static_cast<uint64_t>(page); move(page); return;
    default: break;
    }
    QString t = e->text();
    if (t.size() == 1 && proc_.isOpen()) {
        bool okDigit = false;
        int d = t.toInt(&okDigit, 16);
        if (okDigit) {
            uint8_t b = 0;
            if (!proc_.readExact(sel_, &b, 1)) return;
            b = lowNibble_ ? static_cast<uint8_t>((b & 0xF0) | d) : static_cast<uint8_t>((b & 0x0F) | (d << 4));
            if (!proc_.write(sel_, &b, 1)) {
                QMessageBox::warning(this, tr("Écriture"), QString::fromStdString(proc_.lastError()));
                return;
            }
            if (lowNibble_) move(1);
            else lowNibble_ = true;
            viewport()->update();
            return;
        }
    }
    QAbstractScrollArea::keyPressEvent(e);
}

void HexView::mousePressEvent(QMouseEvent* e)
{
    const int addrChars = proc_.is64Bit() ? 12 : 8;
    const int hexX = (addrChars + 2) * charW_;
    const int asciiX = hexX + (kBytesPerRow * 3 + 1) * charW_;
    int row = static_cast<int>(e->position().y()) / std::max(1, lineH_);
    int x = static_cast<int>(e->position().x());
    int col = -1;
    if (x >= hexX && x < asciiX - charW_) col = (x - hexX) / (3 * charW_);
    else if (x >= asciiX) col = (x - asciiX) / charW_;
    if (col >= 0 && col < kBytesPerRow) {
        sel_ = top_ + static_cast<uint64_t>(row * kBytesPerRow + col);
        lowNibble_ = false;
        emit selectionChanged(sel_);
        viewport()->update();
    }
}

void HexView::wheelEvent(QWheelEvent* e)
{
    scrollRows(-e->angleDelta().y() / 40);
}

void HexView::contextMenuEvent(QContextMenuEvent* e)
{
    QMenu m(this);
    const uint64_t a = sel_;
    auto* add = m.addMenu(tr("Ajouter l'adresse à la table"));
    for (auto t : {ValueType::Byte, ValueType::Int16, ValueType::Int32, ValueType::Int64, ValueType::Float,
                   ValueType::Double})
        add->addAction(QString::fromUtf8(valueTypeLabel(t)), this, [this, a, t] { emit addToTable(a, t); });
    m.addSeparator();
    m.addAction(tr("Qu'est-ce qui écrit à cette adresse ?"), this, [this, a] { emit watch(a, 4, WatchKind::Write); });
    m.addAction(tr("Qu'est-ce qui accède à cette adresse ?"), this, [this, a] { emit watch(a, 4, WatchKind::Access); });
    m.addSeparator();
    m.addAction(icon("struct"), tr("Disséquer comme une structure"), this, [this, a] { emit dissect(a); });
    m.addSeparator();
    m.addAction(tr("Point d'arrêt à l'écriture (4 octets)"), this, [this, a] { emit dataBreakpoint(a, WatchKind::Write); });
    m.addAction(tr("Point d'arrêt à l'accès (4 octets)"), this, [this, a] { emit dataBreakpoint(a, WatchKind::Access); });
    m.addSeparator();
    m.addAction(tr("Copier l'adresse"), this,
                [a] { QApplication::clipboard()->setText(QString::fromStdString(hexAddress(a))); });
    m.addAction(tr("Copier 16 octets (hexa)"), this, [this, a] {
        uint8_t b[16];
        size_t n = proc_.read(a, b, 16);
        QApplication::clipboard()->setText(QString::fromStdString(toHex(b, n)));
    });
    m.exec(e->globalPos());
}

// ====================================================================== DisasmView

namespace {
constexpr int kMaxLanes = 6;
// Mots (lettres et chiffres) d'un texte d'opérandes, avec leur position.
template <class F> void forEachWord(const std::string& s, F&& f)
{
    size_t i = 0;
    while (i < s.size()) {
        if (!std::isalnum(static_cast<unsigned char>(s[i]))) {
            ++i;
            continue;
        }
        size_t k = i;
        while (k < s.size() && std::isalnum(static_cast<unsigned char>(s[k]))) ++k;
        f(std::string_view(s).substr(i, k - i), i);
        i = k;
    }
}
} // namespace

DisasmView::DisasmView(Process& proc, QWidget* parent)
    : QAbstractScrollArea(parent), proc_(proc), symbols_(std::make_unique<SymbolTable>(proc))
{
    setFont(monospaceFont());
    setFocusPolicy(Qt::StrongFocus);
    setupScrollBar(this, [this](int d) { scrollLines(d); });
    auto* t = new QTimer(this);
    connect(t, &QTimer::timeout, viewport(), qOverload<>(&QWidget::update));
    t->start(1000);
}

DisasmView::~DisasmView() = default;

void DisasmView::setTable(CheatTableModel* table)
{
    table_ = table;
    if (table_) connect(table_, &CheatTableModel::notesChanged, viewport(), qOverload<>(&QWidget::update));
}

void DisasmView::setLastRegisters(uint64_t ip, const CpuRegisters& regs)
{
    lastRegs_[ip] = regs;
    viewport()->update();
}

int DisasmView::visibleRows() const { return std::max(1, viewport()->height() / std::max(1, lineH_)); }

void DisasmView::setAddress(uint64_t address)
{
    top_ = address;
    sel_ = address;
    // Recule de quelques instructions pour donner du contexte.
    for (int i = 0; i < 4; ++i)
        if (auto prev = previousInstruction(proc_, top_)) top_ = prev->address;
    viewport()->update();
    emit selectionChanged(sel_);
}

void DisasmView::select(uint64_t address)
{
    sel_ = address;
    viewport()->update();
    emit selectionChanged(sel_);
}

void DisasmView::reveal(uint64_t address)
{
    const int rows = visibleRows();
    for (int i = 0; i < static_cast<int>(lines_.size()) && i < rows - 1; ++i)
        if (lines_[static_cast<size_t>(i)].address == address) {
            select(address);
            return;
        }
    setAddress(address);
}

void DisasmView::follow(uint64_t target)
{
    history_.push_back(top_);
    setAddress(target);
}

void DisasmView::scrollLines(int n)
{
    auto readable = [this](uint64_t a) {
        uint8_t b;
        return proc_.read(a, &b, 1) == 1;
    };
    for (int i = 0; i < n; ++i) {
        if (auto ins = disassembleOne(proc_, top_)) {
            top_ += ins->bytes.size();
            continue;
        }
        // Mémoire illisible : saute au début de la zone lisible suivante, s'il y en a une.
        std::optional<uint64_t> next;
        for (auto& r : proc_.regions())
            if (r.readable && r.base > top_ && (!next || r.base < *next)) next = r.base;
        if (next) top_ = *next;
        break;
    }
    for (int i = 0; i > n; --i) {
        if (auto prev = previousInstruction(proc_, top_)) top_ = prev->address;
        else if (top_ > 0 && readable(top_ - 1)) top_ -= 1;
        else break; // début d'une zone lisible : on ne remonte pas dans le vide
    }
    viewport()->update();
}

std::optional<uint64_t> DisasmView::branchTarget(const Instruction& i) const
{
    if (i.target) return i.target;
    if (!(i.mnemonic.rfind('j', 0) == 0 || i.mnemonic.rfind("call", 0) == 0 || i.mnemonic.rfind("loop", 0) == 0))
        return std::nullopt;
    auto v = parseInt(i.operands, true);
    if (!v) return std::nullopt;
    return static_cast<uint64_t>(*v);
}

QString DisasmView::functionName(uint64_t address) const
{
    auto s = symbols_->lookup(address);
    return s ? QString::fromStdString(s->name) : QString();
}

QString DisasmView::addressLabel(uint64_t address, bool* functionStart) const
{
    *functionStart = false;
    if (auto s = symbols_->lookup(address)) {
        *functionStart = s->offset == 0;
        QString name = QString::fromStdString(s->shortName);
        return s->offset ? QStringLiteral("%1+%2").arg(name, QString::number(s->offset, 16).toUpper()) : name;
    }
    if (proc_.moduleAt(address)) return QString::fromStdString(proc_.describeAddress(address));
    return addrText(proc_, address);
}

QString DisasmView::targetName(uint64_t target) const
{
    // Souche PLT (« jmp [rip+X] », parfois précédé d'endbr64) vers une entrée GOT nommée : elle passe
    // avant le symbole le plus proche, qui serait _init ou .plt sans taille.
    uint64_t at = target;
    for (int i = 0; i < 2; ++i) {
        auto stub = disassembleOne(proc_, at);
        if (!stub) break;
        if (stub->isJump) {
            if (auto slot = stub->ripTarget())
                if (auto name = symbols_->importAt(*slot)) return QString::fromStdString(*name) + QStringLiteral("@plt");
            break;
        }
        if (stub->mnemonic != "endbr64" && stub->mnemonic != "endbr32" && stub->mnemonic != "bnd") break;
        at = stub->end();
    }
    if (auto s = symbols_->lookup(target)) {
        QString name = QString::fromStdString(s->shortName);
        return s->offset ? QStringLiteral("%1+%2").arg(name, QString::number(s->offset, 16).toUpper()) : name;
    }
    return {};
}

QString DisasmView::autoComment(const Instruction& ins) const
{
    QStringList parts;
    if (ins.target && (ins.isCall || ins.isJump)) {
        // Appel ou saut direct : nom de la destination (les sauts internes à la fonction sont tus).
        QString name = targetName(*ins.target);
        auto here = symbols_->lookup(ins.address), there = symbols_->lookup(*ins.target);
        const bool sameFunction = here && there && here->start == there->start;
        if (!name.isEmpty() && (ins.isCall || !sameFunction)) parts << QStringLiteral("→ ") + name;
    }
    if (auto t = ins.ripTarget()) {
        if (auto imp = symbols_->importAt(*t); imp && (ins.isCall || ins.isJump)) {
            parts << QStringLiteral("→ ") + QString::fromStdString(*imp);
        } else {
            QString v = memoryValueText(proc_, symbols_.get(), *t, ins);
            QString where = QString::fromStdString(proc_.describeAddress(*t));
            parts << (v.isEmpty() ? where : QStringLiteral("[%1] = %2").arg(where, v));
        }
    } else if (ins.mem.present) {
        auto it = lastRegs_.find(ins.address);
        if (it != lastRegs_.end())
            if (auto ea = effectiveAddress(ins, it->second, proc_.is64Bit())) {
                QString v = memoryValueText(proc_, symbols_.get(), *ea, ins);
                QString where = QString::fromStdString(proc_.describeAddress(*ea));
                parts << (v.isEmpty() ? QStringLiteral("[%1]").arg(where) : QStringLiteral("[%1] = %2").arg(where, v));
            }
    }
    return parts.join(QStringLiteral("   "));
}

QString DisasmView::addressExpression(uint64_t address) const
{
    if (auto m = proc_.moduleAt(address))
        return QStringLiteral("\"%1\"+%2").arg(QString::fromStdString(m->name), QString::number(address - m->base, 16).toUpper());
    return QString::number(address, 16).toUpper();
}

std::map<uint64_t, QString> DisasmView::resolveNotes(bool bookmarks) const
{
    std::map<uint64_t, QString> out;
    if (!table_) return out;
    for (auto& n : bookmarks ? table_->bookmarks() : table_->comments())
        if (auto a = evaluateAddress(&proc_, n.address.toStdString())) out[*a] = n.text;
    return out;
}

void DisasmView::drawArrows(QPainter& p, int left, int right)
{
    // Sauts dont la source est visible : vers une ligne visible, ou vers le haut / le bas.
    struct Arrow {
        int from, to; // lignes ; to = -1 (au-dessus) ou rows (au-dessous)
        bool selected;
        int lane = 0;
    };
    std::vector<Arrow> arrows;
    const int rows = static_cast<int>(lines_.size());
    std::map<uint64_t, int> rowOf;
    for (int r = 0; r < rows; ++r) rowOf[lines_[static_cast<size_t>(r)].address] = r;
    for (int r = 0; r < rows; ++r) {
        const auto& ins = lines_[static_cast<size_t>(r)];
        if (!ins.isJump || !ins.target) continue;
        auto it = rowOf.find(*ins.target);
        int to = it != rowOf.end() ? it->second : (*ins.target < ins.address ? -1 : rows);
        if (to == r) continue;
        arrows.push_back({r, to, ins.address == sel_ || *ins.target == sel_});
    }
    // Voies : les sauts courts au plus près du code, les longs à gauche.
    std::sort(arrows.begin(), arrows.end(), [](const Arrow& a, const Arrow& b) {
        return std::abs(a.to - a.from) < std::abs(b.to - b.from);
    });
    std::vector<std::vector<std::pair<int, int>>> lanes(kMaxLanes);
    for (auto& a : arrows) {
        const int lo = std::min(a.from, a.to), hi = std::max(a.from, a.to);
        a.lane = kMaxLanes - 1;
        for (int l = 0; l < kMaxLanes; ++l) {
            bool free = true;
            for (auto& [s, e] : lanes[static_cast<size_t>(l)])
                if (!(hi < s || lo > e)) free = false;
            if (free) {
                a.lane = l;
                break;
            }
        }
        lanes[static_cast<size_t>(a.lane)].emplace_back(lo, hi);
    }
    const int step = std::max(3, (right - left) / (kMaxLanes + 1));
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    for (int pass = 0; pass < 2; ++pass) // les flèches sélectionnées par-dessus
        for (auto& a : arrows) {
            if (a.selected != (pass == 1)) continue;
            QColor c = Colors::Jump;
            if (!a.selected) c.setAlpha(110);
            p.setPen(QPen(c, a.selected ? 2 : 1));
            const int x = right - (a.lane + 1) * step;
            const int y0 = a.from * lineH_ + lineH_ / 2;
            const int y1 = a.to < 0 ? 0 : a.to >= static_cast<int>(lines_.size()) ? viewport()->height() : a.to * lineH_ + lineH_ / 2;
            p.drawLine(right, y0, x, y0);
            p.drawLine(x, y0, x, y1);
            if (a.to >= 0 && a.to < static_cast<int>(lines_.size())) {
                p.drawLine(x, y1, right, y1);
                QPolygon head;
                head << QPoint(right, y1) << QPoint(right - 4, y1 - 3) << QPoint(right - 4, y1 + 3);
                p.setBrush(c);
                p.drawPolygon(head);
                p.setBrush(Qt::NoBrush);
            } else {
                const int dir = a.to < 0 ? 1 : -1; // pointe vers le bord
                QPolygon head;
                head << QPoint(x, y1) << QPoint(x - 3, y1 + dir * 5) << QPoint(x + 3, y1 + dir * 5);
                p.setBrush(c);
                p.drawPolygon(head);
                p.setBrush(Qt::NoBrush);
            }
        }
    p.restore();
}

void DisasmView::paintEvent(QPaintEvent*)
{
    QPainter p(viewport());
    p.setFont(font());
    QFontMetrics fm(font());
    charW_ = fm.horizontalAdvance(QLatin1Char('0'));
    lineH_ = fm.height();
    p.fillRect(viewport()->rect(), palette().base());
    if (!proc_.isOpen()) {
        p.setPen(Colors::Dim);
        p.drawText(viewport()->rect(), Qt::AlignCenter, tr("Aucun processus ouvert"));
        return;
    }
    if (!disassemblerAvailable()) {
        p.setPen(Colors::Dim);
        p.drawText(viewport()->rect(), Qt::AlignCenter, tr("Désassembleur indisponible (CheatMagic compilé sans Capstone)"));
        return;
    }
    const int rows = visibleRows() + 1;
    lines_ = disassemble(proc_, top_, static_cast<size_t>(rows));
    if (lines_.empty()) {
        p.setPen(Colors::Dim);
        p.drawText(viewport()->rect(), Qt::AlignCenter,
                   tr("Mémoire illisible en %1").arg(QString::fromStdString(hexAddress(top_))));
        return;
    }
    arrowsW_ = 7 * charW_;
    addrX_ = arrowsW_ + 2 * charW_ + charW_ / 2; // colonne des pastilles de points d'arrêt entre les deux
    bytesX_ = addrX_ + 30 * charW_;
    mnemX_ = bytesX_ + 22 * charW_;
    opX_ = mnemX_ + 8 * charW_;
    const auto comments = resolveNotes(false), bookmarks = resolveNotes(true);
    // Destination du saut sélectionné : surlignée.
    std::optional<uint64_t> selTarget;
    for (auto& ins : lines_)
        if (ins.address == sel_ && ins.target) selTarget = ins.target;
    QColor regHl = Colors::Accent;
    regHl.setAlpha(70);
    QColor targetHl = Colors::Jump;
    targetHl.setAlpha(45);
    QColor ipHl = Colors::Jump;
    ipHl.setAlpha(80);
    std::map<uint64_t, Breakpoint> bpMarks;
    std::optional<uint64_t> ip;
    if (debugger_ && debugger_->attached()) {
        for (auto& b : debugger_->breakpoints())
            if (b.kind == WatchKind::Execute) bpMarks[b.address] = b;
        if (debugger_->stopped())
            if (auto r = debugger_->registers(debugger_->currentThread())) ip = r->rip;
    }
    for (int r = 0; r < static_cast<int>(lines_.size()); ++r) {
        const auto& ins = lines_[static_cast<size_t>(r)];
        const int y = r * lineH_ + fm.ascent();
        const int top = r * lineH_;
        if (ins.address == sel_) p.fillRect(arrowsW_, top, viewport()->width(), lineH_, palette().highlight());
        else if (selTarget && ins.address == *selTarget) p.fillRect(arrowsW_, top, viewport()->width(), lineH_, targetHl);
        // Code modifié : à la main (rouge) ou par un script actif de la table (orange).
        const bool manual = overlapsManualPatch(ins.address, ins.bytes.size());
        const int scriptRow = manual ? -1 : scriptPatchAt(ins.address, ins.bytes.size());
        const bool patched = manual || scriptRow >= 0;
        const QColor patchColor = manual ? Colors::Changed : Colors::Patch;
        if (patched) {
            if (ins.address != sel_) {
                QColor bg = patchColor;
                bg.setAlpha(40);
                p.fillRect(arrowsW_, top, viewport()->width(), lineH_, bg);
            }
            p.fillRect(0, top, 4, lineH_, patchColor);
        }
        if (bookmarks.count(ins.address)) p.fillRect(addrX_ - 4, top + 2, 3, lineH_ - 4, Colors::Accent);
        // Point d'arrêt (pastille) et instruction courante (triangle) du débogueur.
        if (auto bp = bpMarks.find(ins.address); bp != bpMarks.end()) {
            p.save();
            p.setRenderHint(QPainter::Antialiasing, true);
            QColor c = bp->second.enabled ? Colors::Changed : Colors::Dim;
            p.setBrush(c);
            p.setPen(bp->second.condition.empty() ? Qt::NoPen : QPen(Colors::Accent, 2));
            const int rad = std::max(3, lineH_ / 3);
            p.drawEllipse(QPoint(arrowsW_ + charW_, top + lineH_ / 2), rad, rad);
            p.restore();
        }
        if (ip && ins.address == *ip) {
            if (ins.address != sel_) p.fillRect(addrX_ - 1, top, viewport()->width(), lineH_, ipHl);
            QPolygon tri;
            const int cx = arrowsW_ + charW_, cy = top + lineH_ / 2, h = std::max(3, lineH_ / 3);
            tri << QPoint(cx - h, cy - h) << QPoint(cx + h, cy) << QPoint(cx - h, cy + h);
            p.save();
            p.setRenderHint(QPainter::Antialiasing, true);
            p.setPen(Qt::NoPen);
            p.setBrush(Colors::Jump);
            p.drawPolygon(tri);
            p.restore();
        }
        bool fnStart = false;
        QString at = addressLabel(ins.address, &fnStart);
        if (fnStart && r > 0) {
            p.setPen(Colors::Dim);
            p.drawLine(arrowsW_, top, viewport()->width(), top);
        }
        p.setPen(proc_.moduleAt(ins.address) ? Colors::Static : Colors::Dim);
        p.drawText(addrX_, y, fm.elidedText(at, Qt::ElideMiddle, bytesX_ - addrX_ - charW_));
        p.setPen(patched ? patchColor : Colors::Dim);
        QString bytes = QString::fromStdString(toHex(ins.bytes.data(), std::min<size_t>(ins.bytes.size(), 6)));
        if (ins.bytes.size() > 6) bytes += "…";
        p.drawText(bytesX_, y, bytes);
        QColor c = palette().text().color();
        if (ins.mnemonic.rfind('j', 0) == 0) c = Colors::Jump;
        else if (ins.mnemonic.rfind("call", 0) == 0) c = Colors::Call;
        else if (ins.mnemonic.rfind("ret", 0) == 0) c = Colors::Changed;
        else if (ins.mnemonic == "nop" || ins.mnemonic == "int3" || ins.mnemonic == "db") c = Colors::Dim;
        p.setPen(c);
        p.drawText(mnemX_, y, QString::fromStdString(ins.mnemonic));
        if (highlightReg_ >= 0)
            forEachWord(ins.operands, [&](std::string_view w, size_t pos) {
                if (registerFamily(w) == highlightReg_)
                    p.fillRect(opX_ + static_cast<int>(pos) * charW_ - 1, top + 1, static_cast<int>(w.size()) * charW_ + 2,
                               lineH_ - 2, regHl);
            });
        p.setPen(palette().text().color());
        p.drawText(opX_, y, QString::fromStdString(ins.operands));
        // Commentaire : celui de l'utilisateur, sinon les informations calculées.
        const int commentX = std::max(opX_ + 36 * charW_, opX_ + (static_cast<int>(ins.operands.size()) + 3) * charW_);
        auto user = comments.find(ins.address);
        QString note = user != comments.end() ? user->second : autoComment(ins);
        int noteX = commentX;
        if (patched) {
            // Origine du patch, avant le commentaire.
            const QString tag = QStringLiteral("; [%1] ").arg(scriptRow >= 0 ? table_->entry(scriptRow).description : tr("modifié"));
            p.setPen(patchColor);
            p.drawText(noteX, y, fm.elidedText(tag, Qt::ElideRight, viewport()->width() - noteX - charW_));
            noteX += fm.horizontalAdvance(tag);
        }
        if (!note.isEmpty() && noteX < viewport()->width() - charW_) {
            p.setPen(user != comments.end() ? Colors::Accent : Colors::Dim);
            p.drawText(noteX, y, fm.elidedText((patched ? QString() : QStringLiteral("; ")) + note, Qt::ElideRight,
                                               viewport()->width() - noteX - charW_));
        }
    }
    drawArrows(p, 2, arrowsW_ - 2);
}

void DisasmView::keyPressEvent(QKeyEvent* e)
{
    auto selIndex = [&]() -> int {
        for (size_t i = 0; i < lines_.size(); ++i)
            if (lines_[i].address == sel_) return static_cast<int>(i);
        return -1;
    };
    int idx = selIndex();
    if (e->matches(QKeySequence::Find)) return searchDialog();
    if (e->key() == Qt::Key_B && (e->modifiers() & Qt::ControlModifier)) return addBookmark();
    switch (e->key()) {
    case Qt::Key_Down:
        if (idx >= 0 && idx + 1 < static_cast<int>(lines_.size())) select(lines_[static_cast<size_t>(idx + 1)].address);
        if (idx + 2 >= visibleRows()) scrollLines(1);
        return;
    case Qt::Key_Up:
        if (idx > 0) select(lines_[static_cast<size_t>(idx - 1)].address);
        else if (auto prev = previousInstruction(proc_, sel_)) {
            top_ = prev->address;
            select(prev->address);
        }
        return;
    case Qt::Key_F2: editSelected(); return;
    case Qt::Key_Semicolon: editComment(); return;
    case Qt::Key_X: emit findReferences(sel_); return;
    case Qt::Key_PageDown: scrollLines(visibleRows() - 1); return;
    case Qt::Key_PageUp: scrollLines(-(visibleRows() - 1)); return;
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (idx >= 0)
            if (auto t = branchTarget(lines_[static_cast<size_t>(idx)])) follow(*t);
        return;
    case Qt::Key_Backspace:
        if (!history_.empty()) {
            top_ = history_.back();
            history_.pop_back();
            viewport()->update();
        }
        return;
    case Qt::Key_Escape:
        highlightReg_ = -1;
        viewport()->update();
        return;
    default: QAbstractScrollArea::keyPressEvent(e);
    }
}

void DisasmView::mousePressEvent(QMouseEvent* e)
{
    int row = static_cast<int>(e->position().y()) / std::max(1, lineH_);
    if (row < 0 || row >= static_cast<int>(lines_.size())) return;
    const auto& ins = lines_[static_cast<size_t>(row)];
    // Clic dans la colonne des pastilles : point d'arrêt.
    const int x = static_cast<int>(e->position().x());
    if (e->button() == Qt::LeftButton && x >= arrowsW_ && x < addrX_ - 4) {
        select(ins.address);
        emit toggleBreakpoint(ins.address);
        return;
    }
    // Clic sur un registre des opérandes : toutes ses occurrences sont surlignées.
    const int col = (static_cast<int>(e->position().x()) - opX_) / std::max(1, charW_);
    int family = -1;
    if (e->position().x() >= opX_)
        forEachWord(ins.operands, [&](std::string_view w, size_t pos) {
            if (col >= static_cast<int>(pos) && col < static_cast<int>(pos + w.size())) family = registerFamily(w);
        });
    if (e->button() == Qt::LeftButton) highlightReg_ = family;
    select(ins.address);
}

void DisasmView::mouseDoubleClickEvent(QMouseEvent* e)
{
    mousePressEvent(e);
    for (auto& i : lines_)
        if (i.address == sel_)
            if (auto t = branchTarget(i)) follow(*t);
}

void DisasmView::wheelEvent(QWheelEvent* e) { scrollLines(-e->angleDelta().y() / 40); }

void DisasmView::editComment()
{
    if (!table_) return;
    const QString key = addressExpression(sel_);
    QString current;
    for (auto& n : table_->comments())
        if (n.address == key) current = n.text;
    bool ok = false;
    QString text = QInputDialog::getText(this, tr("Commentaire"),
                                         tr("Commentaire pour %1 (vide pour le supprimer) :")
                                             .arg(QString::fromStdString(proc_.describeAddress(sel_))),
                                         QLineEdit::Normal, current, &ok);
    if (ok) table_->setComment(key, text);
}

void DisasmView::addBookmark()
{
    if (!table_) return;
    bool fn = false;
    bool ok = false;
    QString name = QInputDialog::getText(this, tr("Marque-page"), tr("Nom du marque-page :"), QLineEdit::Normal,
                                         addressLabel(sel_, &fn), &ok);
    if (ok) table_->addBookmark(addressExpression(sel_), name);
}

void DisasmView::searchDialog()
{
    bool ok = false;
    QString text = QInputDialog::getText(this, tr("Rechercher une instruction"),
                                         tr("Texte à chercher dans le code du module (ex. : + 0x190, cmovb, call) :"),
                                         QLineEdit::Normal, QString(), &ok);
    if (ok && !text.trimmed().isEmpty()) emit searchInstructions(sel_, text.trimmed());
}

void DisasmView::makeInjection()
{
    std::string err;
    auto script = injectionScript(proc_, sel_, &err);
    if (!script) {
        QMessageBox::warning(this, tr("Injection de code"), QString::fromStdString(err));
        return;
    }
    ScriptEditor ed(proc_, tr("Injection : %1").arg(QString::fromStdString(proc_.describeAddress(sel_))),
                    QString::fromStdString(*script), this);
    if (ed.exec() == QDialog::Accepted) emit addScript(ed.description(), ed.script());
}

void DisasmView::nopSelected()
{
    auto ins = disassembleOne(proc_, sel_);
    if (!ins) return;
    writePatch(sel_, std::vector<uint8_t>(ins->bytes.size(), 0x90));
}

void DisasmView::restoreSelected()
{
    // Restaure le patch qui couvre la sélection.
    for (auto it = patched_.begin(); it != patched_.end(); ++it) {
        if (sel_ >= it->first && sel_ < it->first + it->second.size()) {
            proc_.write(it->first, it->second);
            patched_.erase(it);
            break;
        }
    }
    viewport()->update();
}

bool DisasmView::isPatched(uint64_t address) const
{
    auto it = patched_.upper_bound(address);
    if (it == patched_.begin()) return false;
    --it;
    return address < it->first + it->second.size();
}

bool DisasmView::overlapsManualPatch(uint64_t address, size_t size) const
{
    const uint64_t end = address + std::max<size_t>(size, 1);
    auto it = patched_.lower_bound(end);
    if (it == patched_.begin()) return false;
    --it;
    return it->first + it->second.size() > address;
}

int DisasmView::scriptPatchAt(uint64_t address, size_t size) const
{
    if (!table_) return -1;
    const uint64_t end = address + std::max<size_t>(size, 1);
    const auto& entries = table_->entries();
    for (size_t r = 0; r < entries.size(); ++r) {
        const auto& e = entries[r];
        if (e.kind != CheatEntry::Script || !e.state || !e.state->enabled) continue;
        for (auto& [a, orig] : e.state->backup)
            if (a < end && a + orig.size() > address) return static_cast<int>(r);
    }
    return -1;
}

bool DisasmView::writePatch(uint64_t at, const std::vector<uint8_t>& bytes)
{
    // La zone mémorisée englobe les patchs déjà posés qu'elle chevauche, pour garder leurs octets d'origine.
    uint64_t start = at, end = at + bytes.size();
    for (bool grew = true; grew;) {
        grew = false;
        for (auto& [a, orig] : patched_) {
            const uint64_t e = a + orig.size();
            if (a < end && e > start && (a < start || e > end)) {
                start = std::min(start, a);
                end = std::max(end, e);
                grew = true;
            }
        }
    }
    std::vector<uint8_t> orig(static_cast<size_t>(end - start));
    if (!proc_.readExact(start, orig.data(), orig.size()) || !proc_.write(at, bytes)) {
        QMessageBox::warning(this, tr("Modifier l'instruction"),
                             tr("Écriture impossible : ") + QString::fromStdString(proc_.lastError()));
        return false;
    }
    for (auto it = patched_.begin(); it != patched_.end();) {
        if (it->first >= start && it->first + it->second.size() <= end) {
            std::copy(it->second.begin(), it->second.end(), orig.begin() + static_cast<ptrdiff_t>(it->first - start));
            it = patched_.erase(it);
        } else ++it;
    }
    patched_[start] = std::move(orig);
    viewport()->update();
    return true;
}

void DisasmView::editSelected()
{
    PatchDialog dlg(proc_, sel_, true, [this](uint64_t a) { return isPatched(a); }, this);
    if (!dlg.valid() || dlg.exec() != QDialog::Accepted) return;
    if (dlg.choice() == PatchDialog::Choice::Apply) writePatch(dlg.address(), dlg.patch());
    else if (dlg.choice() == PatchDialog::Choice::Script) emit addScript(dlg.scriptDescription(), dlg.script());
}

void DisasmView::makeSignature()
{
    std::string mod, err;
    auto sig = cm::makeSignature(proc_, sel_, &mod, &err);
    if (!sig) {
        QMessageBox::warning(this, tr("Signature"), QString::fromStdString(err));
        return;
    }
    QMessageBox box(this);
    box.setWindowTitle(tr("Signature AOB"));
    box.setText(tr("Signature unique dans %1 :\n\n%2").arg(QString::fromStdString(mod), QString::fromStdString(*sig)));
    auto* copy = box.addButton(tr("Copier"), QMessageBox::ActionRole);
    auto* asScript = box.addButton(tr("Créer un script…"), QMessageBox::ActionRole);
    asScript->setToolTip(tr("Ouvre la modification de l'instruction : NOP ou nouveau code, puis script pour la table."));
    box.addButton(QMessageBox::Close);
    box.exec();
    if (box.clickedButton() == copy) QApplication::clipboard()->setText(QString::fromStdString(*sig));
    if (box.clickedButton() == asScript) editSelected();
}


void DisasmView::contextMenuEvent(QContextMenuEvent* e)
{
    {
        int row = viewport()->mapFrom(this, e->pos()).y() / std::max(1, lineH_);
        if (row >= 0 && row < static_cast<int>(lines_.size())) select(lines_[static_cast<size_t>(row)].address);
    }
    QMenu m(this);
    const uint64_t a = sel_;
    std::optional<Instruction> cur;
    for (auto& i : lines_)
        if (i.address == a) cur = i;
    if (cur)
        if (auto t = branchTarget(*cur)) m.addAction(tr("Suivre le saut / l'appel"), this, [this, t] { follow(*t); });
    auto* edit = m.addAction(tr("Modifier l'instruction…"), this, &DisasmView::editSelected);
    edit->setShortcut(Qt::Key_F2); // affiché dans le menu ; la touche est gérée par keyPressEvent
    m.addAction(tr("Remplacer par des NOP"), this, &DisasmView::nopSelected);
    if (!patched_.empty()) m.addAction(tr("Restaurer le code d'origine"), this, &DisasmView::restoreSelected);
    m.addAction(tr("Créer une signature AOB / un script…"), this, &DisasmView::makeSignature);
    m.addAction(tr("Créer un script d'injection de code…"), this, &DisasmView::makeInjection);
    m.addSeparator();
    {
        const bool has = debugger_ && debugger_->attached() && debugger_->breakpointAt(a);
        auto* bp = m.addAction(icon("breakpoint"), has ? tr("Retirer le point d'arrêt") : tr("Point d'arrêt"), this, [this, a] { emit toggleBreakpoint(a); });
        bp->setShortcut(Qt::Key_F5);
        m.addAction(tr("Point d'arrêt conditionnel…"), this, [this, a] { emit conditionalBreakpoint(a); });
        m.addAction(tr("Point d'arrêt matériel (exécution)"), this, [this, a] { emit hardwareBreakpoint(a); });
        m.addAction(tr("Modifier les registres à cet endroit…"), this, [this, a] { emit changeRegisters(a); });
        if (debugger_ && debugger_->stopped()) {
            auto* run = m.addAction(icon("runToCursor"), tr("Exécuter jusqu'ici"), this, [this, a] { emit runToCursor(a); });
            run->setShortcut(Qt::Key_F4);
            m.addAction(icon("setIp"), tr("Placer rip ici"), this, [this, a] { emit setInstructionPointer(a); });
        }
    }
    m.addSeparator();
    m.addAction(tr("Compter les exécutions de cette instruction"), this,
                [this, a] { emit watch(a, 1, WatchKind::Execute); });
    if (cur && cur->mem.present && !cur->ripTarget()) {
        const Instruction ins = *cur;
        m.addAction(tr("Quelles adresses cette instruction accède-t-elle ?"), this, [this, ins] { emit accessList(ins); });
    }
    auto* refs = m.addAction(tr("Références à cette adresse…"), this, [this, a] { emit findReferences(a); });
    refs->setShortcut(Qt::Key_X);
    auto* find = m.addAction(tr("Rechercher une instruction…"), this, &DisasmView::searchDialog);
    find->setShortcut(QKeySequence::Find);
    m.addSeparator();
    if (table_) {
        auto* com = m.addAction(tr("Commentaire…"), this, &DisasmView::editComment);
        com->setShortcut(Qt::Key_Semicolon);
        auto* bm = m.addAction(tr("Ajouter un marque-page…"), this, &DisasmView::addBookmark);
        bm->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_B));
        if (!table_->bookmarks().isEmpty()) {
            auto* sub = m.addMenu(tr("Marque-pages"));
            for (auto& b : table_->bookmarks()) {
                const QString expr = b.address;
                sub->addAction(b.text, this, [this, expr] {
                    if (auto t = evaluateAddress(&proc_, expr.toStdString())) follow(*t);
                });
            }
            const QString here = addressExpression(a);
            if (std::any_of(table_->bookmarks().begin(), table_->bookmarks().end(),
                            [&](const CheatTableModel::Note& n) { return n.address == here; })) {
                sub->addSeparator();
                sub->addAction(tr("Retirer ce marque-page"), this, [this, here] { table_->removeBookmark(here); });
            }
        }
        m.addSeparator();
    }
    m.addAction(tr("Afficher dans l'éditeur hexa"), this, [this, a] { emit followInHex(a); });
    m.addAction(tr("Copier l'adresse"), this,
                [this, a] { QApplication::clipboard()->setText(QString::fromStdString(proc_.describeAddress(a))); });
    if (cur)
        m.addAction(tr("Copier l'instruction"), this, [cur] {
            QApplication::clipboard()->setText(QString::fromStdString(toHex(cur->bytes.data(), cur->bytes.size()) +
                                                                      "  " + cur->text()));
        });
    m.exec(e->globalPos());
}

// ====================================================================== MemoryViewer

MemoryViewer::MemoryViewer(Process& proc, QWidget* parent) : QMainWindow(parent), proc_(proc)
{
    setWindowTitle(tr("Visualiseur mémoire — CheatMagic"));
    resize(1000, 760);
    auto* central = new QWidget;
    auto* lay = new QVBoxLayout(central);
    auto* bar = new QHBoxLayout;
    gotoEdit_ = new QLineEdit;
    gotoEdit_->setPlaceholderText(tr("Adresse ou expression : game.exe+1234, [[base]+10]+8, monSymbole…"));
    auto* hexBtn = new QPushButton(icon("hex"), tr("Hexa"));
    auto* disBtn = new QPushButton(icon("disasm"), tr("Désassembler"));
    bar->addWidget(new QLabel(tr("Aller à :")));
    bar->addWidget(gotoEdit_, 1);
    bar->addWidget(hexBtn);
    bar->addWidget(disBtn);
    lay->addLayout(bar);
    auto* split = new QSplitter(Qt::Vertical);
    disasm_ = new DisasmView(proc_);
    hex_ = new HexView(proc_);
    split->addWidget(disasm_);
    split->addWidget(hex_);
    split->setSizes({420, 300});
    lay->addWidget(split, 1);
    setCentralWidget(central);
    info_ = new QLabel;
    statusBar()->addWidget(info_, 1);

    connect(gotoEdit_, &QLineEdit::returnPressed, this, [this] { gotoExpression(false); });
    connect(hexBtn, &QPushButton::clicked, this, [this] { gotoExpression(false); });
    connect(disBtn, &QPushButton::clicked, this, [this] { gotoExpression(true); });
    connect(hex_, &HexView::selectionChanged, this, &MemoryViewer::updateInfo);
    connect(hex_, &HexView::addToTable, this, &MemoryViewer::addToTable);
    connect(hex_, &HexView::watch, this, &MemoryViewer::watch);
    connect(disasm_, &DisasmView::watch, this, &MemoryViewer::watch);
    connect(disasm_, &DisasmView::addScript, this, &MemoryViewer::addScript);
    connect(disasm_, &DisasmView::followInHex, this, &MemoryViewer::gotoHex);
    connect(disasm_, &DisasmView::selectionChanged, this, &MemoryViewer::updateInfo);
    auto moduleOf = [this](uint64_t address) -> std::optional<std::string> {
        if (auto m = proc_.moduleAt(address)) return m->name;
        QMessageBox::information(this, tr("Désassembleur"), tr("Cette adresse n'appartient à aucun module."));
        return std::nullopt;
    };
    auto openResults = [this](SweepResultsDialog* dlg) {
        connect(dlg, &SweepResultsDialog::gotoAddress, this, &MemoryViewer::gotoDisasm);
        dlg->show();
    };
    connect(disasm_, &DisasmView::findReferences, this, [this, moduleOf, openResults](uint64_t target) {
        auto mod = moduleOf(target);
        if (!mod) return;
        openResults(new SweepResultsDialog(
            proc_, disasm_->symbols(), tr("Références à %1").arg(QString::fromStdString(proc_.describeAddress(target))),
            *mod, [target](const Instruction& i) { return i.target == target || i.ripTarget() == target; }, this));
    });
    connect(disasm_, &DisasmView::searchInstructions, this, [this, moduleOf, openResults](uint64_t near, const QString& text) {
        auto mod = moduleOf(near);
        if (!mod) return;
        // Comparaison sans casse ni espaces : « [r13+0x190] » trouve « [r13 + 0x190] ».
        auto squeeze = [](std::string s) {
            s.erase(std::remove(s.begin(), s.end(), ' '), s.end());
            return toLower(s);
        };
        const std::string needle = squeeze(text.toStdString());
        openResults(new SweepResultsDialog(proc_, disasm_->symbols(), tr("Recherche : %1").arg(text), *mod,
                                           [needle, squeeze](const Instruction& i) {
                                               return squeeze(i.text()).find(needle) != std::string::npos;
                                           },
                                           this));
    });
    connect(disasm_, &DisasmView::accessList, this, [this](const Instruction& ins) {
        auto* dlg = new AccessListDialog(proc_, ins, this);
        connect(dlg, &AccessListDialog::addToTable, this, &MemoryViewer::addToTable);
        connect(dlg, &AccessListDialog::showInHex, this, &MemoryViewer::gotoHex);
        connect(dlg, &AccessListDialog::registersSeen, disasm_, &DisasmView::setLastRegisters);
        dlg->show();
    });

    buildDebugger();

    if (proc_.isOpen()) {
        auto mods = proc_.modules();
        uint64_t start = 0;
        if (auto m = proc_.findModule(proc_.name())) start = m->base;
        else if (!mods.empty()) start = mods.front().base;
        hex_->setAddress(start);
        disasm_->setAddress(start);
    }
}

void MemoryViewer::setTable(CheatTableModel* table) { disasm_->setTable(table); }

// ---------------------------------------------------------------- débogueur

namespace {
// Première apparition des panneaux : largeur et hauteur raisonnables.
void showDocks(QMainWindow* w, QDockWidget* regs, QDockWidget* stack, QDockWidget* bps)
{
    const bool first = regs->isHidden() && stack->isHidden() && bps->isHidden();
    regs->show();
    stack->show();
    bps->show();
    if (first) {
        w->resizeDocks({regs}, {460}, Qt::Horizontal);
        w->resizeDocks({regs, stack}, {420, 260}, Qt::Vertical);
        w->resizeDocks({bps}, {150}, Qt::Vertical);
    }
}
} // namespace


void MemoryViewer::buildDebugger()
{
    auto* tools = addToolBar(tr("Outils"));
    tools->setObjectName("toolsToolbar");
    tools->setIconSize(QSize(20, 20));
    tools->addAction(icon("struct"), tr("Disséquer comme une structure"), this, [this] { emit dissect(hex_->selection()); })
        ->setToolTip(tr("Dissection de structures à l'adresse sélectionnée dans l'éditeur hexa."));
    tools->addAction(icon("regions"), tr("Régions mémoire…"), this, &MemoryViewer::showRegions);
    auto* tb = addToolBar(tr("Débogueur"));
    tb->setObjectName("debuggerToolbar");
    tb->setToolButtonStyle(Qt::ToolButtonIconOnly);
    tb->setIconSize(QSize(20, 20));
    attachAct_ = tb->addAction(icon("debug"), tr("Attacher le débogueur"), this, [this] {
        if (!debugger_) return;
        if (debugger_->attached()) debugger_->detach();
        else ensureAttached();
        updateDebugUi();
        emit debuggerChanged();
    });
    attachAct_->setToolTip(tr("Le débogueur s'attache au jeu sans l'arrêter. Il est aussi attaché automatiquement au "
                              "premier point d'arrêt."));
    // Seul bouton de la barre avec son texte : c'est lui qu'on cherche en premier.
    if (auto* btn = qobject_cast<QToolButton*>(tb->widgetForAction(attachAct_)))
        btn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    tb->addSeparator();
    auto add = [&](const char* ic, const QString& text, const QKeySequence& key, const QString& tip, auto fn) {
        auto* a = tb->addAction(icon(ic), text, this, fn);
        a->setShortcut(key);
        a->setShortcutContext(Qt::WindowShortcut);
        a->setToolTip(QStringLiteral("%1 (%2)\n%3").arg(text, key.toString(QKeySequence::NativeText), tip));
        return a;
    };
    pauseAct_ = add("pause", tr("Pause"), QKeySequence(Qt::Key_F12), tr("Arrête tous les threads du jeu."), [this] {
        if (debugger_) debugger_->pause();
    });
    runAct_ = add("run", tr("Continuer"), QKeySequence(Qt::Key_F9), tr("Reprend l'exécution jusqu'au prochain point d'arrêt."), [this] {
        if (debugger_) debugger_->resume();
        updateDebugUi();
    });
    stepIntoAct_ = add("stepInto", tr("Pas à pas détaillé"), QKeySequence(Qt::Key_F7), tr("Exécute une instruction, en entrant dans les call."), [this] {
        if (debugger_) debugger_->stepInto();
        updateDebugUi();
    });
    stepOverAct_ = add("stepOver", tr("Pas à pas principal"), QKeySequence(Qt::Key_F8), tr("Exécute une instruction ; un call est exécuté en entier."), [this] {
        if (debugger_) debugger_->stepOver();
        updateDebugUi();
    });
    stepOutAct_ = add("stepOut", tr("Pas à pas sortant"), QKeySequence(Qt::SHIFT | Qt::Key_F8), tr("Continue jusqu'au retour de la fonction en cours."), [this] {
        if (debugger_) debugger_->stepOut();
        updateDebugUi();
    });
    runToAct_ = add("runToCursor", tr("Exécuter jusqu'au curseur"), QKeySequence(Qt::Key_F4), tr("Continue jusqu'à l'instruction sélectionnée."), [this] {
        if (debugger_ && debugger_->stopped()) debugger_->runTo(disasm_->selection());
        updateDebugUi();
    });
    tb->addSeparator();
    bpAct_ = add("breakpoint", tr("Point d'arrêt"), QKeySequence(Qt::Key_F5), tr("Pose ou retire un point d'arrêt sur l'instruction sélectionnée."),
                 [this] { toggleBreakpointAt(disasm_->selection()); });
    traceAct_ = tb->addAction(icon("trace"), tr("Tracer…"), this, &MemoryViewer::startTrace);
    traceAct_->setToolTip(tr("Exécute N instructions pas à pas en enregistrant les registres de chacune."));
    setIpAct_ = tb->addAction(icon("setIp"), tr("Placer rip ici"), this, [this] {
        if (!debugger_ || !debugger_->stopped()) return;
        const uint32_t tid = debugger_->currentThread();
        auto r = debugger_->registers(tid);
        if (!r) return;
        r->rip = disasm_->selection();
        std::string err;
        if (!debugger_->setRegisters(tid, *r, &err)) QMessageBox::warning(this, tr("Débogueur"), QString::fromStdString(err));
        refreshDebugPanels(false);
    });
    setIpAct_->setToolTip(tr("L'instruction sélectionnée sera la prochaine exécutée (saute du code)."));
    tb->addSeparator();
    debugState_ = new QLabel;
    debugState_->setContentsMargins(8, 0, 8, 0);
    tb->addWidget(debugState_);

    regs_ = new RegistersPanel(proc_, disasm_->symbols());
    stack_ = new StackPanel(proc_, disasm_->symbols());
    bps_ = new BreakpointsPanel(proc_);
    auto dock = [&](QDockWidget*& d, const QString& title, QWidget* w, Qt::DockWidgetArea area, const char* name) {
        d = new QDockWidget(title, this);
        d->setObjectName(name);
        d->setWidget(w);
        addDockWidget(area, d);
        d->hide();
    };
    dock(regsDock_, tr("Registres"), regs_, Qt::RightDockWidgetArea, "registersDock");
    dock(stackDock_, tr("Pile"), stack_, Qt::RightDockWidgetArea, "stackDock");
    dock(bpDock_, tr("Points d'arrêt"), bps_, Qt::BottomDockWidgetArea, "breakpointsDock");
    resize(width() + 420, height());

    auto showCode = [this](uint64_t a) { gotoDisasm(a); };
    auto showData = [this](uint64_t a) { gotoHex(a); };
    connect(regs_, &RegistersPanel::showDisassembly, this, showCode);
    connect(regs_, &RegistersPanel::showHex, this, showData);
    connect(regs_, &RegistersPanel::threadChanged, this, [this](uint32_t) { refreshDebugPanels(false); });
    connect(regs_, &RegistersPanel::registersChanged, this, [this] { refreshDebugPanels(false); });
    connect(stack_, &StackPanel::showDisassembly, this, showCode);
    connect(stack_, &StackPanel::showHex, this, showData);
    connect(bps_, &BreakpointsPanel::showDisassembly, this, showCode);
    connect(bps_, &BreakpointsPanel::showHex, this, showData);
    connect(bps_, &BreakpointsPanel::changed, disasm_->viewport(), qOverload<>(&QWidget::update));

    connect(disasm_, &DisasmView::toggleBreakpoint, this, &MemoryViewer::toggleBreakpointAt);
    connect(disasm_, &DisasmView::hardwareBreakpoint, this,
            [this](uint64_t a) { addBreakpointAt(a, WatchKind::Execute, 1, true); });
    connect(disasm_, &DisasmView::conditionalBreakpoint, this, [this](uint64_t a) {
        if (!ensureAttached()) return;
        int id = debugger_->breakpointAt(a);
        std::string err;
        if (!id) id = debugger_->addBreakpoint(a, WatchKind::Execute, 1, false, &err);
        if (!id) {
            QMessageBox::warning(this, tr("Point d'arrêt"), QString::fromStdString(err));
            return;
        }
        bps_->refresh();
        bps_->editCondition(id);
        disasm_->viewport()->update();
    });
    connect(disasm_, &DisasmView::changeRegisters, this, [this](uint64_t a) {
        if (!ensureAttached()) return;
        int id = debugger_->breakpointAt(a);
        const bool created = !id;
        std::string err;
        if (!id) id = debugger_->addBreakpoint(a, WatchKind::Execute, 1, false, &err);
        if (!id) {
            QMessageBox::warning(this, tr("Point d'arrêt"), QString::fromStdString(err));
            return;
        }
        if (created) debugger_->setBreakpointEnabled(id, false, &err); // pas d'arrêt pendant la saisie
        bps_->refresh();
        bps_->editAssignments(id);
        if (created) {
            // Annulé sans affectation : on ne laisse pas derrière soi un arrêt que l'utilisateur n'a pas demandé.
            bool keep = false;
            for (auto& b : debugger_->breakpoints())
                if (b.id == id && b.action == BreakpointAction::SetRegisters) keep = true;
            if (keep) debugger_->setBreakpointEnabled(id, true, &err);
            else debugger_->removeBreakpoint(id);
        }
        bps_->refresh();
        disasm_->viewport()->update();
    });
    connect(disasm_, &DisasmView::runToCursor, this, [this](uint64_t a) {
        if (debugger_ && debugger_->stopped()) debugger_->runTo(a);
        updateDebugUi();
    });
    connect(disasm_, &DisasmView::setInstructionPointer, this, [this](uint64_t) { setIpAct_->trigger(); });
    connect(hex_, &HexView::dissect, this, &MemoryViewer::dissect);
    connect(hex_, &HexView::dataBreakpoint, this, [this](uint64_t a, WatchKind k) { addBreakpointAt(a, k, 4, true); });

    // Compteurs de passages et état.
    auto* t = new QTimer(this);
    connect(t, &QTimer::timeout, this, [this] {
        if (debugger_ && debugger_->attached() && bpDock_->isVisible()) bps_->refresh();
    });
    t->start(700);
    updateDebugUi();
}

void MemoryViewer::setDebugger(DebugSession* session)
{
    debugger_ = session;
    disasm_->setDebugger(session);
    regs_->setSession(session);
    bps_->setSession(session);
    if (session && session->attached()) {
        showDocks(this, regsDock_, stackDock_, bpDock_);
        refreshDebugPanels(session->stopped());
    }
    updateDebugUi();
}

bool MemoryViewer::ensureAttached()
{
    if (!debugger_) return false;
    if (debugger_->attached()) return true;
    if (!proc_.isOpen()) {
        QMessageBox::information(this, tr("Débogueur"), tr("Ouvrez d'abord un processus."));
        return false;
    }
    std::string err;
    if (!debugger_->attach(&err)) {
        QMessageBox::warning(this, tr("Débogueur"), QString::fromStdString(err));
        return false;
    }
    showDocks(this, regsDock_, stackDock_, bpDock_);
    updateDebugUi();
    emit debuggerChanged();
    return true;
}

void MemoryViewer::toggleBreakpointAt(uint64_t address)
{
    if (!ensureAttached()) return;
    if (int id = debugger_->breakpointAt(address)) debugger_->removeBreakpoint(id);
    else addBreakpointAt(address, WatchKind::Execute, 1, false);
    bps_->refresh();
    disasm_->viewport()->update();
}

void MemoryViewer::addBreakpointAt(uint64_t address, WatchKind kind, int length, bool hardware)
{
    if (!ensureAttached()) return;
    std::string err;
    if (!debugger_->addBreakpoint(address, kind, length, hardware, &err))
        QMessageBox::warning(this, tr("Point d'arrêt"), QString::fromStdString(err));
    bps_->refresh();
    disasm_->viewport()->update();
}

void MemoryViewer::startTrace()
{
    if (!debugger_ || !debugger_->stopped()) {
        QMessageBox::information(this, tr("Tracer"), tr("Le jeu doit d'abord être arrêté (point d'arrêt ou pause)."));
        return;
    }
    bool ok = false;
    const int count = QInputDialog::getInt(this, tr("Tracer"), tr("Nombre d'instructions à enregistrer :"), 1000, 1, 100000, 100, &ok);
    if (!ok) return;
    const QStringList modes = {tr("Passer par-dessus les appels (call)"), tr("Entrer dans les appels")};
    const QString mode = QInputDialog::getItem(this, tr("Tracer"), tr("Appels :"), modes, 0, false, &ok);
    if (!ok) return;
    debugger_->trace(count, mode == modes.front());
    updateDebugUi();
}

void MemoryViewer::refreshDebugPanels(bool newStop)
{
    regs_->refresh(newStop);
    bps_->refresh();
    if (debugger_ && debugger_->stopped()) {
        if (auto r = debugger_->registers(debugger_->currentThread())) {
            stack_->showStack(r->rsp);
            disasm_->reveal(r->rip);
        }
    } else {
        stack_->clear();
    }
    disasm_->viewport()->update();
    hex_->viewport()->update();
}

void MemoryViewer::updateDebugUi()
{
    const bool attached = debugger_ && debugger_->attached();
    const bool stopped = attached && debugger_->stopped();
    attachAct_->setText(attached ? tr("Détacher le débogueur") : tr("Attacher le débogueur"));
    attachAct_->setIcon(icon(attached ? "detach" : "debug"));
    attachAct_->setEnabled(debugger_ && proc_.isOpen());
    pauseAct_->setEnabled(attached && !stopped);
    for (auto* a : {runAct_, stepIntoAct_, stepOverAct_, stepOutAct_, runToAct_, traceAct_, setIpAct_}) a->setEnabled(stopped);
    bpAct_->setEnabled(debugger_ && proc_.isOpen());
    QString state;
    if (!attached) state = tr("Débogueur non attaché");
    else if (!stopped) state = tr("<span style='color:#4ade80'>● En cours d'exécution</span>");
    else if (auto e = debugger_->lastStop()) {
        QString why = e->reason == StopReason::Breakpoint ? tr("point d'arrêt") : e->reason == StopReason::Step ? tr("pas")
                    : e->reason == StopReason::Trace      ? tr("trace terminée")
                                                          : tr("pause");
        state = tr("<span style='color:#fbbf24'>■ Arrêté</span> : %1 · thread %2").arg(why).arg(debugger_->currentThread());
    }
    debugState_->setText(state);
}

void MemoryViewer::debugEvent(const StopEvent& e)
{
    if (e.reason == StopReason::Exited || e.reason == StopReason::Detached) {
        regs_->clear();
        stack_->clear();
        bps_->refresh();
        if (e.reason == StopReason::Exited) statusBar()->showMessage(tr("Le processus s'est terminé."), 6000);
    } else {
        refreshDebugPanels(true);
        showDocks(this, regsDock_, stackDock_, bpDock_);
        if (!e.message.empty()) statusBar()->showMessage(QString::fromStdString(e.message), 8000);
        if (e.reason == StopReason::Trace && debugger_) {
            auto* dlg = new TraceDialog(proc_, disasm_->symbols(), debugger_->traceLog(), this);
            connect(dlg, &TraceDialog::showDisassembly, this, [this](uint64_t a) { gotoDisasm(a); });
            dlg->show();
        }
        if (e.address) updateInfo(e.address);
    }
    updateDebugUi();
}

void MemoryViewer::setLastRegisters(uint64_t ip, const CpuRegisters& regs) { disasm_->setLastRegisters(ip, regs); }

void MemoryViewer::gotoHex(uint64_t address)
{
    hex_->setAddress(address);
    hex_->setFocus();
    updateInfo(address);
    show();
    raise();
    activateWindow();
}

void MemoryViewer::gotoDisasm(uint64_t address)
{
    disasm_->setAddress(address);
    disasm_->setFocus();
    updateInfo(address);
    show();
    raise();
    activateWindow();
}

void MemoryViewer::gotoExpression(bool disasm)
{
    std::string err;
    auto a = evaluateAddress(&proc_, gotoEdit_->text().toStdString(), &err);
    if (!a) {
        QMessageBox::warning(this, tr("Adresse"), QString::fromStdString(err));
        return;
    }
    disasm ? gotoDisasm(*a) : gotoHex(*a);
}

void MemoryViewer::updateInfo(uint64_t address)
{
    QString s = QStringLiteral("%1").arg(QString::fromStdString(proc_.describeAddress(address)));
    const QString fn = disasm_->functionName(address);
    if (!fn.isEmpty()) s += QStringLiteral("   ·   ") + fn;
    for (auto& r : proc_.regions()) {
        if (address >= r.base && address < r.end()) {
            s += tr("   ·   région %1 – %2 (%3 Kio)  %4%5%6")
                     .arg(QString::fromStdString(hexAddress(r.base)), QString::fromStdString(hexAddress(r.end())))
                     .arg(r.size / 1024)
                     .arg(r.readable ? "R" : "-", r.writable ? "W" : "-", r.executable ? "X" : "-");
            if (!r.file.empty()) s += "   " + QString::fromStdString(r.file);
            break;
        }
    }
    info_->setText(s);
}
