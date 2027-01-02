#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

namespace Utils {

/**
 * Source-preserving edits for a deliberately limited subset of YAML front matter.
 * The parser must recognize the entire mapping before any edit is offered.
 */
class NoteFrontMatter {
   public:
    enum class Status { Absent, Supported, Unsupported };
    enum class Type { Text, Number, Boolean, Date, List };

    struct Property {
        QString key;
        Type type;
        QString value;
    };

    struct ListItem {
        Type type;
        QString value;
    };

    struct Edit {
        int start = -1;
        int length = 0;
        QString replacement;

        Edit() = default;
        Edit(int start, int length, const QString &replacement)
            : start(start), length(length), replacement(replacement) {}

        bool isValid() const { return start >= 0; }
    };

    explicit NoteFrontMatter(const QString &source);

    Status status() const { return _status; }
    const QVector<Property> &properties() const { return _properties; }

    // Return the text entries of the "aliases" list that can be the display text of a wiki link.
    QStringList aliases() const;

    // An empty old key adds a new property. An invalid edit leaves the source untouched.
    Edit setProperty(const QString &oldKey, const Property &property) const;
    Edit removeProperty(const QString &key) const;

    // Decode the canonical value of a List property into its typed scalars.
    static QVector<ListItem> listItems(const QString &value);
    // Return a canonical list value, or a null string for an invalid item.
    static QString encodeList(const QVector<ListItem> &items);

    // Find the body without interpreting the YAML, including when it is unsupported.
    static int bodyStart(const QString &source);

   private:
    struct SourceEntry {
        int start;
        int keyLength;
        int end;
        QString prefix;
        QString suffix;
        QString comment;
        QString listTrivia;
    };

    int indexOf(const QString &key) const;

    Status _status = Status::Absent;
    QVector<Property> _properties;
    QVector<SourceEntry> _entries;
    int _insertPosition = 0;
    QString _lineBreak = QStringLiteral("\n");
};

}    // namespace Utils
