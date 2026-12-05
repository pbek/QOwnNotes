#pragma once

#include <QByteArray>
#include <QRegularExpression>
#include <QString>
#include <QVector>

namespace UnlinkedMentions {
struct Hit {
    int position;
    QString text;
    QString snippet;
};

struct Source {
    int noteId;
    int subfolderId;
    QString fileName;
    QString name;
    QByteArray textHash;
    QVector<Hit> hits;
};

QRegularExpression titlePattern(const QString &title);
QVector<Hit> find(const QString &text, const QRegularExpression &pattern);
QString normalizedText(QString text);
QByteArray textHash(const QString &text);
}    // namespace UnlinkedMentions
