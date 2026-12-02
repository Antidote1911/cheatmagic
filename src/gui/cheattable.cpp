#include "cheattable.h"

#include "expression.hpp"
#include "process.hpp"
#include "style.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QXmlStreamReader>

#include <cstring>

using namespace cm;

QString freezeModeLabel(FreezeMode m)
{
    switch (m) {
    case FreezeMode::Normal: return QObject::tr("Gel normal");
    case FreezeMode::AllowIncrease: return QObject::tr("Autoriser les hausses");
    case FreezeMode::AllowDecrease: return QObject::tr("Autoriser les baisses");
    }
    return {};
}

namespace {

double numericValue(ValueType t, const uint8_t* d)
{
    switch (t) {
    case ValueType::Byte: return d[0];
    case ValueType::Int16: { int16_t v; std::memcpy(&v, d, 2); return v; }
    case ValueType::Int32: { int32_t v; std::memcpy(&v, d, 4); return v; }
    case ValueType::Int64: { int64_t v; std::memcpy(&v, d, 8); return static_cast<double>(v); }
    case ValueType::Float: { float v; std::memcpy(&v, d, 4); return v; }
    case ValueType::Double: { double v; std::memcpy(&v, d, 8); return v; }
    default: return 0;
    }
}

bool isPlainHex(const QString& s)
{
    static const QRegularExpression re(QStringLiteral("^(0x)?[0-9A-Fa-f]+$"));
    return re.match(s.trimmed()).hasMatch();
}

} // namespace

CheatTableModel::CheatTableModel(Process& proc, QObject* parent) : QAbstractTableModel(parent), proc_(proc) {}

int CheatTableModel::rowCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : static_cast<int>(entries_.size());
}

int CheatTableModel::columnCount(const QModelIndex& parent) const { return parent.isValid() ? 0 : ColCount; }

QVariant CheatTableModel::headerData(int section, Qt::Orientation o, int role) const
{
    if (o != Qt::Horizontal || role != Qt::DisplayRole) return {};
    switch (section) {
    case ColActive: return tr("Actif");
    case ColDescription: return tr("Description");
    case ColAddress: return tr("Adresse");
    case ColType: return tr("Type");
    case ColValue: return tr("Valeur");
    }
    return {};
}

Qt::ItemFlags CheatTableModel::flags(const QModelIndex& index) const
{
    auto f = Qt::ItemIsEnabled | Qt::ItemIsSelectable;
    if (!index.isValid()) return f;
    const auto& e = entries_[static_cast<size_t>(index.row())];
    if (index.column() == ColActive) f |= Qt::ItemIsUserCheckable;
    if (index.column() == ColDescription) f |= Qt::ItemIsEditable;
    if (index.column() == ColAddress && e.kind == CheatEntry::Value) f |= Qt::ItemIsEditable;
    if (index.column() == ColValue && e.kind == CheatEntry::Value) f |= Qt::ItemIsEditable;
    return f;
}

QVariant CheatTableModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid()) return {};
    const auto& e = entries_[static_cast<size_t>(index.row())];
    const bool script = e.kind == CheatEntry::Script;
    if (role == Qt::CheckStateRole && index.column() == ColActive) return e.active ? Qt::Checked : Qt::Unchecked;
    if (role == Qt::DisplayRole || role == Qt::EditRole) {
        switch (index.column()) {
        case ColDescription: return e.description;
        case ColAddress:
            if (script) return QString();
            if (role == Qt::EditRole || isPlainHex(e.address)) return e.address;
            if (e.resolved)
                return (e.address.contains('[') ? QStringLiteral("P→") : QString()) +
                       QString::fromStdString(hexAddress(*e.resolved)) +
                       (e.address.contains('[') ? QString() : QStringLiteral("  (%1)").arg(e.address));
            return e.address;
        case ColType:
            if (script) return tr("Script");
            if (cm::fixedSize(e.type)) return QString::fromUtf8(valueTypeLabel(e.type));
            return QStringLiteral("%1[%2]").arg(QString::fromUtf8(valueTypeLabel(e.type))).arg(e.length);
        case ColValue:
            if (script) return e.active ? tr("<script actif>") : tr("<script>");
            return e.display;
        }
    }
    if (role == Qt::ToolTipRole) {
        if (!e.error.isEmpty()) return e.error;
        if (index.column() == ColAddress && !script) return e.address;
        if (index.column() == ColActive)
            return script ? tr("Activer / désactiver le script") : tr("Geler la valeur (%1)").arg(freezeModeLabel(e.freeze));
    }
    if (role == Qt::ForegroundRole) {
        if (!e.error.isEmpty() && index.column() == ColValue) return Colors::Changed;
        if (index.column() == ColAddress && e.address.contains('[')) return Colors::Static;
        if (script && index.column() == ColDescription) return Colors::Accent;
    }
    if (role == Qt::FontRole && (index.column() == ColAddress || index.column() == ColValue)) return monospaceFont();
    return {};
}

bool CheatTableModel::setData(const QModelIndex& index, const QVariant& value, int role)
{
    if (!index.isValid()) return false;
    int row = index.row();
    auto& e = entries_[static_cast<size_t>(row)];
    QString err;
    if (role == Qt::CheckStateRole && index.column() == ColActive) {
        bool on = value.toInt() == Qt::Checked;
        if (!setActive(row, on, &err)) {
            emit errorOccurred(err);
            return false;
        }
        return true;
    }
    if (role != Qt::EditRole) return false;
    switch (index.column()) {
    case ColDescription: e.description = value.toString(); break;
    case ColAddress:
        e.address = value.toString().trimmed();
        e.frozen.clear();
        break;
    case ColValue:
        if (!setValue(row, value.toString(), &err)) {
            emit errorOccurred(err);
            return false;
        }
        break;
    default: return false;
    }
    entryChanged(row);
    emit modified();
    return true;
}

void CheatTableModel::entryChanged(int row) { emit dataChanged(index(row, 0), index(row, ColCount - 1)); }

void CheatTableModel::addEntry(const CheatEntry& e)
{
    int row = static_cast<int>(entries_.size());
    beginInsertRows({}, row, row);
    entries_.push_back(e);
    endInsertRows();
    emit modified();
}

void CheatTableModel::removeEntries(QList<int> rows)
{
    std::sort(rows.begin(), rows.end(), std::greater<int>());
    for (int r : rows) {
        if (r < 0 || r >= rowCount()) continue;
        auto& e = entries_[static_cast<size_t>(r)];
        if (e.kind == CheatEntry::Script && e.active) {
            std::string err;
            PatchScript::run(proc_, e.script.toStdString(), false, *e.state, &err);
        }
        beginRemoveRows({}, r, r);
        entries_.erase(entries_.begin() + r);
        endRemoveRows();
    }
    emit modified();
}

void CheatTableModel::moveEntry(int row, int delta)
{
    int to = row + delta;
    if (row < 0 || to < 0 || row >= rowCount() || to >= rowCount()) return;
    beginMoveRows({}, row, row, {}, delta > 0 ? to + 1 : to);
    std::swap(entries_[static_cast<size_t>(row)], entries_[static_cast<size_t>(to)]);
    endMoveRows();
    emit modified();
}

void CheatTableModel::clear()
{
    beginResetModel();
    entries_.clear();
    endResetModel();
}

void CheatTableModel::processChanged()
{
    for (auto& e : entries_) {
        e.active = false;
        e.frozen.clear();
        e.state = std::make_shared<ScriptState>();
        e.resolved.reset();
        e.display.clear();
    }
    if (!entries_.empty()) emit dataChanged(index(0, 0), index(rowCount() - 1, ColCount - 1));
}

void CheatTableModel::refresh()
{
    if (entries_.empty()) return;
    for (auto& e : entries_) {
        if (e.kind != CheatEntry::Value) continue;
        if (!proc_.isOpen()) {
            e.display = QStringLiteral("??");
            e.resolved.reset();
            continue;
        }
        std::string err;
        e.resolved = evaluateAddress(&proc_, e.address.toStdString(), &err);
        if (!e.resolved) {
            e.display = QStringLiteral("??");
            e.error = QString::fromStdString(err);
            continue;
        }
        const size_t n = e.byteSize();
        std::vector<uint8_t> cur(n);
        bool ok = proc_.readExact(*e.resolved, cur.data(), n);
        if (e.active && e.frozen.size() == n) {
            bool write = true;
            if (ok && isNumeric(e.type) && e.freeze != FreezeMode::Normal) {
                double c = numericValue(e.type, cur.data()), f = numericValue(e.type, e.frozen.data());
                if ((e.freeze == FreezeMode::AllowIncrease && c > f) || (e.freeze == FreezeMode::AllowDecrease && c < f)) {
                    e.frozen = cur;
                    write = false;
                }
            }
            if (write && (!ok || cur != e.frozen)) {
                proc_.write(*e.resolved, e.frozen);
                cur = e.frozen;
                ok = true;
            }
        }
        e.error.clear();
        e.display = ok ? QString::fromStdString(formatValue(e.type, cur.data(), n, e.hex)) : QStringLiteral("??");
    }
    emit dataChanged(index(0, ColAddress), index(rowCount() - 1, ColValue), {Qt::DisplayRole});
}

bool CheatTableModel::setValue(int row, const QString& text, QString* error)
{
    auto& e = entries_[static_cast<size_t>(row)];
    if (!proc_.isOpen()) {
        if (error) *error = tr("Aucun processus ouvert.");
        return false;
    }
    std::string err;
    auto addr = evaluateAddress(&proc_, e.address.toStdString(), &err);
    if (!addr) {
        if (error) *error = QString::fromStdString(err);
        return false;
    }
    auto bytes = encodeValue(e.type, text.toStdString(), e.hex);
    if (!bytes) {
        if (error) *error = tr("Valeur invalide pour le type %1 : « %2 »").arg(QString::fromUtf8(valueTypeLabel(e.type)), text);
        return false;
    }
    if (!isNumeric(e.type)) {
        // Textes : on complète / tronque à la longueur de l'entrée, sauf si elle est plus courte.
        if (static_cast<int>(bytes->size()) > e.length) e.length = static_cast<int>(bytes->size());
        else bytes->resize(static_cast<size_t>(e.length), 0);
    }
    if (!proc_.write(*addr, *bytes)) {
        if (error) *error = QString::fromStdString(proc_.lastError());
        return false;
    }
    if (e.active) e.frozen = *bytes;
    refresh();
    return true;
}

bool CheatTableModel::setActive(int row, bool on, QString* error)
{
    auto& e = entries_[static_cast<size_t>(row)];
    if (on == e.active) return true;
    if (!proc_.isOpen()) {
        if (error) *error = tr("Aucun processus ouvert.");
        return false;
    }
    if (e.kind == CheatEntry::Script) {
        std::string err;
        if (!PatchScript::run(proc_, e.script.toStdString(), on, *e.state, &err)) {
            if (error) *error = tr("Script « %1 » : %2").arg(e.description, QString::fromStdString(err));
            return false;
        }
        e.active = on;
    } else {
        if (on) {
            std::string err;
            auto addr = evaluateAddress(&proc_, e.address.toStdString(), &err);
            if (!addr) {
                if (error) *error = QString::fromStdString(err);
                return false;
            }
            e.frozen.resize(e.byteSize());
            if (!proc_.readExact(*addr, e.frozen.data(), e.frozen.size())) {
                if (error) *error = tr("Adresse illisible.");
                return false;
            }
        }
        e.active = on;
    }
    entryChanged(row);
    return true;
}

// ------------------------------------------------------------------ fichiers

bool CheatTableModel::save(const QString& path, QString* error) const
{
    QJsonArray arr;
    for (auto& e : entries_) {
        QJsonObject o;
        o["kind"] = e.kind == CheatEntry::Script ? "script" : "value";
        o["description"] = e.description;
        if (e.kind == CheatEntry::Script) {
            o["script"] = e.script;
        } else {
            o["address"] = e.address;
            o["type"] = QString::fromUtf8(valueTypeId(e.type));
            if (!fixedSize(e.type)) o["length"] = e.length;
            if (e.hex) o["hex"] = true;
            if (e.freeze != FreezeMode::Normal) o["freeze"] = static_cast<int>(e.freeze);
            if (!e.display.isEmpty() && e.display != "??") o["lastValue"] = e.display;
        }
        arr.append(o);
    }
    QJsonObject root;
    root["format"] = "cheatmagic-table";
    root["version"] = 1;
    root["process"] = processName;
    root["entries"] = arr;
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        if (error) *error = f.errorString();
        return false;
    }
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return true;
}

bool CheatTableModel::load(const QString& path, QString* error)
{
    if (path.endsWith(QStringLiteral(".ct"), Qt::CaseInsensitive)) return importCheatEngine(path, error);
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = f.errorString();
        return false;
    }
    QJsonParseError pe;
    auto doc = QJsonDocument::fromJson(f.readAll(), &pe);
    if (doc.isNull() || doc.object().value("format").toString() != "cheatmagic-table") {
        if (error) *error = tr("Fichier de table invalide : %1").arg(pe.errorString());
        return false;
    }
    auto root = doc.object();
    beginResetModel();
    entries_.clear();
    processName = root.value("process").toString();
    for (const auto& v : root.value("entries").toArray()) {
        auto o = v.toObject();
        CheatEntry e;
        e.description = o.value("description").toString();
        if (o.value("kind").toString() == "script") {
            e.kind = CheatEntry::Script;
            e.script = o.value("script").toString();
        } else {
            e.address = o.value("address").toString();
            e.type = valueTypeFromId(o.value("type").toString().toStdString()).value_or(ValueType::Int32);
            e.length = o.value("length").toInt();
            e.hex = o.value("hex").toBool();
            e.freeze = static_cast<FreezeMode>(o.value("freeze").toInt());
        }
        entries_.push_back(std::move(e));
    }
    endResetModel();
    return true;
}

namespace {

QString unquote(QString s)
{
    s = s.trimmed();
    if (s.size() >= 2 && s.startsWith('"') && s.endsWith('"')) s = s.mid(1, s.size() - 2);
    return s;
}

struct CtEntry {
    QString desc, vtype, addr, script;
    QStringList offsets;
    int length = 0;
    bool unicode = false, hex = false;
};

void parseCtEntries(QXmlStreamReader& x, const QString& prefix, std::vector<CheatEntry>& out);

void parseCtEntry(QXmlStreamReader& x, const QString& prefix, std::vector<CheatEntry>& out)
{
    CtEntry c;
    std::vector<CheatEntry> children;
    while (x.readNextStartElement()) {
        const auto n = x.name();
        if (n == u"Description") c.desc = unquote(x.readElementText());
        else if (n == u"VariableType") c.vtype = x.readElementText().trimmed();
        else if (n == u"Address") c.addr = x.readElementText().trimmed();
        else if (n == u"Length" || n == u"ByteLength") c.length = x.readElementText().toInt();
        else if (n == u"Unicode") c.unicode = x.readElementText().trimmed() == "1";
        else if (n == u"ShowAsHex") c.hex = x.readElementText().trimmed() == "1";
        else if (n == u"AssemblerScript") c.script = x.readElementText();
        else if (n == u"Offsets") {
            while (x.readNextStartElement()) {
                if (x.name() == u"Offset") c.offsets << x.readElementText().trimmed();
                else x.skipCurrentElement();
            }
        } else if (n == u"CheatEntries") {
            parseCtEntries(x, prefix + c.desc + QStringLiteral(" / "), children);
        } else {
            x.skipCurrentElement();
        }
    }
    if (!c.vtype.isEmpty()) {
        CheatEntry e;
        e.description = prefix + c.desc;
        if (c.vtype == "Auto Assembler Script") {
            e.kind = CheatEntry::Script;
            e.script = c.script;
        } else {
            static const QMap<QString, ValueType> types = {
                {"Byte", ValueType::Byte},     {"2 Bytes", ValueType::Int16},  {"4 Bytes", ValueType::Int32},
                {"8 Bytes", ValueType::Int64}, {"Float", ValueType::Float},    {"Double", ValueType::Double},
                {"String", ValueType::String}, {"Array of byte", ValueType::ByteArray},
                {"Binary", ValueType::Byte}};
            e.type = types.value(c.vtype, ValueType::Int32);
            if (e.type == ValueType::String && c.unicode) e.type = ValueType::String16;
            e.length = c.length;
            if (e.type == ValueType::String16) e.length *= 2;
            if (!fixedSize(e.type) && e.length <= 0) e.length = 16;
            e.hex = c.hex;
            // CE liste les décalages du dernier appliqué au premier.
            QString expr = c.addr;
            if (!c.offsets.isEmpty()) {
                QStringList applied = c.offsets;
                std::reverse(applied.begin(), applied.end());
                expr = QStringLiteral("[%1]").arg(c.addr);
                for (int i = 0; i < applied.size(); ++i) {
                    if (i + 1 < applied.size())
                        expr = QStringLiteral("[%1+%2]").arg(expr, applied[i]);
                    else
                        expr += QStringLiteral("+") + applied[i];
                }
            }
            e.address = expr;
        }
        out.push_back(std::move(e));
    }
    for (auto& ch : children) out.push_back(std::move(ch));
}

void parseCtEntries(QXmlStreamReader& x, const QString& prefix, std::vector<CheatEntry>& out)
{
    while (x.readNextStartElement()) {
        if (x.name() == u"CheatEntry") parseCtEntry(x, prefix, out);
        else x.skipCurrentElement();
    }
}

} // namespace

bool CheatTableModel::importCheatEngine(const QString& path, QString* error)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        if (error) *error = f.errorString();
        return false;
    }
    QXmlStreamReader x(&f);
    std::vector<CheatEntry> out;
    if (x.readNextStartElement() && x.name() == u"CheatTable") {
        while (x.readNextStartElement()) {
            if (x.name() == u"CheatEntries") parseCtEntries(x, QString(), out);
            else x.skipCurrentElement();
        }
    }
    if (x.hasError()) {
        if (error) *error = tr("Fichier Cheat Engine invalide : %1").arg(x.errorString());
        return false;
    }
    beginResetModel();
    entries_ = std::move(out);
    endResetModel();
    return true;
}
