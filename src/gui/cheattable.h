#pragma once

#include "script.hpp"
#include "types.hpp"

#include <QAbstractTableModel>
#include <QString>

#include <memory>
#include <optional>
#include <vector>

namespace cm {
class Process;
}

enum class FreezeMode { Normal, AllowIncrease, AllowDecrease };

struct CheatEntry {
    enum Kind { Value, Script };
    Kind kind = Value;
    QString description = QStringLiteral("Sans description");
    QString address;
    cm::ValueType type = cm::ValueType::Int32;
    int length = 0; // octets pour textes / AOB
    bool hex = false;
    bool active = false;
    FreezeMode freeze = FreezeMode::Normal;
    QString script;
    std::vector<uint8_t> frozen;
    std::shared_ptr<cm::ScriptState> state = std::make_shared<cm::ScriptState>();
    // État courant (rafraîchi périodiquement)
    std::optional<uint64_t> resolved;
    QString display;
    QString error;

    size_t byteSize() const
    {
        auto f = cm::fixedSize(type);
        return f ? f : static_cast<size_t>(std::max(1, length));
    }
};

class CheatTableModel : public QAbstractTableModel {
    Q_OBJECT
public:
    enum Column { ColActive, ColDescription, ColAddress, ColType, ColValue, ColCount };

    explicit CheatTableModel(cm::Process& proc, QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = {}) const override;
    int columnCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    bool setData(const QModelIndex& index, const QVariant& value, int role) override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;
    QVariant headerData(int section, Qt::Orientation o, int role) const override;

    void addEntry(const CheatEntry& e);
    void removeEntries(QList<int> rows);
    void moveEntry(int row, int delta);
    void clear();
    CheatEntry& entry(int row) { return entries_[static_cast<size_t>(row)]; }
    const std::vector<CheatEntry>& entries() const { return entries_; }
    void entryChanged(int row);

    // Lit les valeurs, applique les gels. Appelé par un minuteur.
    void refresh();
    bool setValue(int row, const QString& text, QString* error);
    bool setActive(int row, bool on, QString* error);
    // Après changement / fermeture du processus.
    void processChanged();

    bool save(const QString& path, QString* error) const;
    bool load(const QString& path, QString* error);
    bool importCheatEngine(const QString& path, QString* error);
    QString processName;

signals:
    void modified();
    void errorOccurred(const QString& message);

private:
    cm::Process& proc_;
    std::vector<CheatEntry> entries_;
};

QString freezeModeLabel(FreezeMode m);
