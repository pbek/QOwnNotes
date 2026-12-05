#include "savedpropertyviewstore.h"

#include <QHash>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QVariant>

namespace SavedPropertyViewStore {
namespace {

bool ensureTable(const QSqlDatabase &db) {
    // This optional table does not change the schema version used by tag clients.
    return QSqlQuery(db).exec(QStringLiteral(
        "CREATE TABLE IF NOT EXISTS savedPropertyView ("
        "id TEXT NOT NULL PRIMARY KEY, name TEXT NOT NULL, definition BLOB NOT NULL, "
        "deleted INTEGER NOT NULL DEFAULT 0)"));
}

bool insertRecord(const QSqlDatabase &db, const Record &record) {
    QSqlQuery query(db);
    query.prepare(QStringLiteral(
        "INSERT INTO savedPropertyView (id, name, definition, deleted) VALUES (?, ?, ?, ?)"));
    query.addBindValue(record.id);
    query.addBindValue(record.name);
    query.addBindValue(record.definition);
    query.addBindValue(record.deleted);
    return query.exec();
}

}    // namespace

bool load(const QSqlDatabase &db, QVector<Record> &records) {
    records.clear();
    if (!db.isOpen()) return false;
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type = 'table' AND name = "
                                   "'savedPropertyView'"))) {
        return false;
    }
    if (!query.next()) return !query.lastError().isValid();
    if (!query.exec(QStringLiteral(
            "SELECT id, name, definition, deleted FROM savedPropertyView ORDER BY name, id"))) {
        return false;
    }
    while (query.next()) {
        records.append({query.value(0).toString(), query.value(1).toString(),
                        query.value(2).toByteArray(), query.value(3).toBool()});
    }
    return !query.lastError().isValid();
}

bool insert(const QSqlDatabase &db, const Record &record) {
    return db.isOpen() && ensureTable(db) && insertRecord(db, record);
}

bool update(const QSqlDatabase &db, const Record &previous, const Record &record) {
    if (!db.isOpen() || previous.id != record.id) return false;
    QSqlQuery query(db);
    query.prepare(
        QStringLiteral("UPDATE savedPropertyView SET name = ?, definition = ?, deleted = ? "
                       "WHERE id = ? AND name = ? AND definition = ? AND deleted = ?"));
    query.addBindValue(record.name);
    query.addBindValue(record.definition);
    query.addBindValue(record.deleted);
    query.addBindValue(record.id);
    query.addBindValue(previous.name);
    query.addBindValue(previous.definition);
    query.addBindValue(previous.deleted);
    return query.exec() && query.numRowsAffected() == 1;
}

MergeResult merge(QSqlDatabase &target, const QSqlDatabase &source) {
    QVector<Record> incoming, current;
    if (!load(source, incoming)) return MergeResult::Failed;
    if (incoming.isEmpty()) return MergeResult::Merged;
    if (!target.isOpen() || !target.transaction()) return MergeResult::Failed;
    if (!load(target, current)) {
        target.rollback();
        return MergeResult::Failed;
    }

    QHash<QString, Record> byId;
    for (const auto &record : current) byId.insert(record.id, record);
    bool diverged = false;
    bool tableEnsured = false;
    for (const auto &record : incoming) {
        const auto existing = byId.constFind(record.id);
        if (existing != byId.cend()) {
            // Without a common ancestor, never guess which edit or deletion wins.
            if (existing->name != record.name || existing->definition != record.definition ||
                existing->deleted != record.deleted)
                diverged = true;
            continue;
        }
        if (!tableEnsured) tableEnsured = ensureTable(target);
        if (!tableEnsured || !insertRecord(target, record)) {
            target.rollback();
            return MergeResult::Failed;
        }
    }
    if (!target.commit()) {
        target.rollback();
        return MergeResult::Failed;
    }
    return diverged ? MergeResult::Diverged : MergeResult::Merged;
}

}    // namespace SavedPropertyViewStore
