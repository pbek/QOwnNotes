#pragma once

#include <QByteArray>
#include <QString>
#include <QVector>

class QSqlDatabase;

namespace SavedPropertyViewStore {

struct Record {
    QString id;
    QString name;
    QByteArray definition;
    bool deleted = false;

    Record() = default;
    Record(const QString &id, const QString &name, const QByteArray &definition,
           bool deleted = false)
        : id(id), name(name), definition(definition), deleted(deleted) {}
};

// All functions use an open note-folder connection, not the in-memory note index.
bool load(const QSqlDatabase &db, QVector<Record> &records);
bool insert(const QSqlDatabase &db, const Record &record);
bool update(const QSqlDatabase &db, const Record &previous, const Record &record);

enum class MergeResult { Merged, Diverged, Failed };
MergeResult merge(QSqlDatabase &target, const QSqlDatabase &source);

}    // namespace SavedPropertyViewStore
