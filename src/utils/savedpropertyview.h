#pragma once

#include <QJsonObject>
#include <QMap>
#include <QStringList>

#include "notefrontmatter.h"

namespace Utils {

struct SavedPropertyView {
    using Type = NoteFrontMatter::Type;
    using Properties = QMap<QString, NoteFrontMatter::Property>;
    enum class Operator { Exists, Equals, Contains, Less, Greater };

    struct Filter {
        QString key;
        Operator op;
        Type type;
        QString value;

        bool isValid() const;
    };

    QStringList columns;
    QVector<Filter> filters;
    // An empty key sorts by note name.
    QString sortKey;
    bool descending = false;

    QJsonObject toJson() const;
    static bool fromJson(const QJsonObject &json, SavedPropertyView &view);
    bool matches(const Properties &properties, bool available) const;
    static int compare(const NoteFrontMatter::Property &left,
                       const NoteFrontMatter::Property &right);
};

}    // namespace Utils
