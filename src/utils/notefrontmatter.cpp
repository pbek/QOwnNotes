#include "notefrontmatter.h"

#include <QDate>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSet>
#include <QStringList>

namespace Utils {
namespace {
using Type = NoteFrontMatter::Type;
using ListItem = NoteFrontMatter::ListItem;

// YAML limits implicit keys to 1024 characters.
constexpr int maxKeyLength = 1024;

struct Line {
    int end;
    int next;
};

Line lineAt(const QString &source, int start) {
    int end = start;
    while (end < source.size() && source.at(end) != u'\r' && source.at(end) != u'\n') {
        ++end;
    }

    int next = end;
    if (next < source.size()) {
        ++next;
        if (next < source.size() && source.at(next) != source.at(end) &&
            (source.at(next) == u'\n' || source.at(next) == u'\r')) {
            ++next;
        }
    }
    return {end, next};
}

bool isDelimiter(const QString &source, int start, int end) {
    return end - start == 3 && source.at(start) == u'-' && source.at(start + 1) == u'-' &&
           source.at(start + 2) == u'-';
}

int closingDelimiter(const QString &source, int start) {
    for (int pos = start; pos < source.size();) {
        const Line line = lineAt(source, pos);
        if (isDelimiter(source, pos, line.end)) {
            return pos;
        }
        pos = line.next;
    }
    return -1;
}

int startAfterBom(const QString &source) { return source.startsWith(QChar(0xfeff)) ? 1 : 0; }

bool isSpace(QChar c) { return c == u' ' || c == u'\t'; }

int skipSpace(const QString &text, int pos) {
    while (pos < text.size() && isSpace(text.at(pos))) {
        ++pos;
    }
    return pos;
}

bool isSingleLineText(const QString &text) {
    static const QRegularExpression invalid(
        QStringLiteral("[\\x00-\\x08\\x0A-\\x1F\\x7F-\\x9F\\x{2028}\\x{2029}\\x{FEFF}\\x{FFFE}"
                       "\\x{FFFF}]"));
    const auto match = invalid.match(text);
    return match.isValid() && !match.hasMatch();
}

const QRegularExpression &numberPattern() {
    static const QRegularExpression pattern(QStringLiteral(
        R"(\A[+-]?(?:(?:0|[1-9][0-9]*)(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][+-]?[0-9]+)?\z)"));
    return pattern;
}

bool isIsoDate(const QString &text) {
    static const QRegularExpression pattern(QStringLiteral(R"(\A[0-9]{4}-[0-9]{2}-[0-9]{2}\z)"));
    return pattern.match(text).hasMatch() && QDate::fromString(text, Qt::ISODate).isValid();
}

QString quote(const QString &text) {
    const QByteArray json = QJsonDocument(QJsonArray{text}).toJson(QJsonDocument::Compact);
    return QString::fromUtf8(json.mid(1, json.size() - 2));
}

bool decodeQuoted(const QString &token, QString &value) {
    if (token.at(0) == u'\'') {
        value = token.mid(1, token.size() - 2);
        value.replace(QStringLiteral("''"), QStringLiteral("'"));
    } else {
        // Only accept the JSON-compatible subset of YAML double-quoted escapes.
        const auto json =
            QJsonDocument::fromJson((QStringLiteral("[") + token + QStringLiteral("]")).toUtf8());
        if (!json.isArray() || json.array().size() != 1 || !json.array().at(0).isString()) {
            return false;
        }
        value = json.array().at(0).toString();
    }
    return isSingleLineText(value);
}

const QLatin1String plainKeyPattern("[A-Za-z_][A-Za-z0-9_ .-]*?");
const QLatin1String quotedPattern(R"yaml("(?:[^"\\]|\\.)*"|'(?:[^']|'')*')yaml");

bool isPlainKey(const QString &key) {
    static const QRegularExpression pattern(QStringLiteral("\\A") + plainKeyPattern +
                                            QStringLiteral("\\z"));
    // Do not mistake an implicitly typed YAML key for a string, even under YAML 1.1.
    static const QSet<QString> reserved{
        QStringLiteral("true"), QStringLiteral("false"), QStringLiteral("null"),
        QStringLiteral("yes"),  QStringLiteral("no"),    QStringLiteral("on"),
        QStringLiteral("off"),  QStringLiteral("y"),     QStringLiteral("n")};
    return pattern.match(key).hasMatch() && key == key.trimmed() &&
           !reserved.contains(key.toLower());
}

QString encodeKey(const QString &key) { return isPlainKey(key) ? key : quote(key); }

bool readScalar(const QString &line, int &pos, bool flow, Type &type, QString &value) {
    if (pos >= line.size()) {
        return false;
    }

    const QChar first = line.at(pos);
    if (first == u'\'' || first == u'"') {
        static const QRegularExpression pattern(QStringLiteral("\\G(?:") + quotedPattern +
                                                QStringLiteral(")"));
        const auto match = pattern.match(line, pos);
        if (!match.hasMatch() || !decodeQuoted(match.captured(), value)) {
            return false;
        }
        pos = int(match.capturedEnd());
        type = Type::Text;
        return true;
    }

    // Reject YAML syntax outside this subset instead of interpreting it as text.
    if (QStringLiteral("!&*{}[],#|>%@`").contains(first)) {
        return false;
    }
    const int start = pos;
    for (; pos < line.size(); ++pos) {
        const QChar c = line.at(pos);
        if ((c == u'#' && pos > start && isSpace(line.at(pos - 1))) ||
            (flow && (c == u',' || c == u']'))) {
            break;
        }
        const bool atEnd = pos + 1 == line.size();
        const QChar next = atEnd ? QChar() : line.at(pos + 1);
        const bool separator =
            atEnd || isSpace(next) || (flow && QStringLiteral(",[]{}").contains(next));
        if ((c == u':' && separator) || (pos == start && (c == u'-' || c == u'?') && separator) ||
            (flow && QStringLiteral("[{}").contains(c))) {
            return false;
        }
    }
    while (pos > start && isSpace(line.at(pos - 1))) {
        --pos;
    }
    value = line.mid(start, pos - start);
    const QString lower = value.toLower();
    if (value.isEmpty() || lower == QLatin1String("null") || value == QLatin1String("~")) {
        return false;
    }
    if (lower == QLatin1String("true") || lower == QLatin1String("false")) {
        type = Type::Boolean;
        value = lower;
    } else if (numberPattern().match(value).hasMatch()) {
        type = Type::Number;
    } else if (isIsoDate(value)) {
        type = Type::Date;
    } else {
        // These can be typed YAML scalars, but are outside the panel's value types.
        static const QRegularExpression unsupported(QStringLiteral(
            R"(\A(?:[+-]?(?:\.inf|\.nan|0[xob][0-9a-f]+|[0-9][0-9_]*|[0-9]+:[0-9:]+)|[0-9]{4}-[0-9]{1,2}-[0-9]{1,2}(?:[t \t][0-9].*)?)\z)"));
        if (unsupported.match(lower).hasMatch()) {
            return false;
        }
        type = Type::Text;
    }
    return true;
}

QString listSource(const QStringList &items) {
    return QStringLiteral("[") + items.join(QStringLiteral(", ")) + QStringLiteral("]");
}

bool readList(const QString &line, int &pos, QVector<ListItem> &items) {
    pos = skipSpace(line, pos + 1);
    while (pos < line.size() && line.at(pos) != u']') {
        Type type;
        QString item;
        if (!readScalar(line, pos, true, type, item)) {
            return false;
        }
        items.append({type, item});
        pos = skipSpace(line, pos);
        if (pos >= line.size() || line.at(pos) != u',') {
            break;
        }
        pos = skipSpace(line, pos + 1);
    }
    if (pos >= line.size() || line.at(pos) != u']') {
        return false;
    }
    ++pos;
    return true;
}

bool readComment(const QString &line, int pos, int &commentStart) {
    commentStart = skipSpace(line, pos);
    return commentStart == line.size() || (commentStart > pos && line.at(commentStart) == u'#');
}

QString encodeValue(Type type, const QString &value) {
    if (!isSingleLineText(value)) {
        return {};
    }
    const QString trimmed = value.trimmed();
    switch (type) {
        case Type::Text:
            return quote(value);
        case Type::Number:
            return numberPattern().match(trimmed).hasMatch() ? trimmed : QString();
        case Type::Boolean:
            if (trimmed.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0 ||
                trimmed.compare(QLatin1String("false"), Qt::CaseInsensitive) == 0) {
                return trimmed.toLower();
            }
            return {};
        case Type::Date:
            return isIsoDate(trimmed) ? trimmed : QString();
        case Type::List: {
            QVector<ListItem> items;
            int pos = 0;
            return trimmed.startsWith(u'[') && readList(trimmed, pos, items) &&
                           pos == trimmed.size()
                       ? NoteFrontMatter::encodeList(items)
                       : QString();
        }
    }
    return {};
}

}    // namespace

QVector<NoteFrontMatter::ListItem> NoteFrontMatter::listItems(const QString &value) {
    QVector<ListItem> items;
    int pos = 0;
    if (!value.startsWith(u'[') || !readList(value, pos, items) || pos != value.size()) {
        return {};
    }
    return items;
}

QString NoteFrontMatter::encodeList(const QVector<ListItem> &items) {
    QStringList encoded;
    encoded.reserve(items.size());
    for (const auto &item : items) {
        if (item.type == Type::List) {
            return {};
        }
        const QString value = encodeValue(item.type, item.value);
        if (value.isEmpty()) {
            return {};
        }
        encoded.append(value);
    }
    return listSource(encoded);
}

int NoteFrontMatter::bodyStart(const QString &source) {
    const int start = startAfterBom(source);
    if (source.size() - start < 3 || !isDelimiter(source, start, start + 3) ||
        (source.size() > start + 3 && source.at(start + 3) != u'\n' &&
         source.at(start + 3) != u'\r')) {
        return 0;
    }
    const Line opening = lineAt(source, start);
    const int closing = closingDelimiter(source, opening.next);
    return closing < 0 ? 0 : lineAt(source, closing).next;
}

NoteFrontMatter::NoteFrontMatter(const QString &source) {
    const int start = startAfterBom(source);
    const Line opening = lineAt(source, start);
    if (opening.end < opening.next) {
        _lineBreak = source.mid(opening.end, opening.next - opening.end);
    }
    _insertPosition = start;
    if (!isDelimiter(source, start, opening.end)) {
        // Don't prepend a new block over something that looks like a delimiter
        // but isn't recognized by the Markdown editor.
        if (opening.end > start + 3 && isDelimiter(source, start, start + 3) &&
            skipSpace(source, start + 3) == opening.end) {
            _status = Status::Unsupported;
        }
        return;
    }

    _status = Status::Unsupported;
    const int closing = closingDelimiter(source, opening.next);
    if (closing < 0) {
        return;
    }
    _insertPosition = closing;

    static const QRegularExpression keyPattern(QStringLiteral("\\A(") + plainKeyPattern +
                                               QStringLiteral("|") + quotedPattern +
                                               QStringLiteral(")[ \\t]*:(?=[ \\t]|$)"));
    static const QRegularExpression listItemPattern(QStringLiteral(R"(\A( *)-[ \t]+)"));
    QSet<QString> seenKeys;
    QVector<Property> properties;
    QVector<SourceEntry> entries;
    for (int pos = opening.next; pos < closing;) {
        const Line line = lineAt(source, pos);
        const QString text = source.mid(pos, line.end - pos);
        const int first = skipSpace(text, 0);
        if (!isSingleLineText(text)) {
            return;
        }
        if (first == text.size() || text.at(first) == u'#') {
            pos = line.next;
            continue;
        }

        const auto match = keyPattern.match(text);
        if (!match.hasMatch()) {
            return;
        }
        if (match.capturedEnd() > maxKeyLength + 1) {
            return;
        }
        const QString rawKey = match.captured(1);
        QString key = rawKey;
        if (rawKey.startsWith(u'"') || rawKey.startsWith(u'\'')) {
            if (!decodeQuoted(rawKey, key) || key.trimmed().isEmpty()) {
                return;
            }
        } else if (!isPlainKey(key)) {
            return;
        }
        if (seenKeys.contains(key)) {
            return;
        }
        seenKeys.insert(key);

        Type type;
        QString value;
        const int colonEnd = int(match.capturedEnd());
        const int valueStart = skipSpace(text, colonEnd);
        const bool isBlockList = valueStart == text.size() || text.at(valueStart) == u'#';
        int valueEnd = valueStart;
        int commentStart = valueStart;
        int end = line.next;
        QString listTrivia;
        if (isBlockList) {
            QVector<ListItem> items;
            QString pendingTrivia;
            int indentation = -1;
            for (int itemPos = line.next; itemPos < closing;) {
                const Line itemLine = lineAt(source, itemPos);
                const QString item = source.mid(itemPos, itemLine.end - itemPos);
                const int itemFirst = skipSpace(item, 0);
                if (!isSingleLineText(item)) {
                    return;
                }
                if (itemFirst == item.size() || item.at(itemFirst) == u'#') {
                    pendingTrivia += source.mid(itemPos, itemLine.next - itemPos);
                } else {
                    const auto itemMatch = listItemPattern.match(item);
                    if (!itemMatch.hasMatch()) {
                        break;
                    }
                    int itemEnd = int(itemMatch.capturedEnd());
                    int itemComment;
                    Type itemType;
                    QString itemValue;
                    if (!readScalar(item, itemEnd, false, itemType, itemValue) ||
                        !readComment(item, itemEnd, itemComment) ||
                        (indentation != -1 && indentation != itemFirst)) {
                        return;
                    }
                    indentation = itemFirst;
                    items.append({itemType, itemValue});
                    listTrivia += pendingTrivia;
                    pendingTrivia.clear();
                    if (itemComment < item.size()) {
                        // Keep inline comments as separate lines if the edited
                        // block list is replaced by a single flow-style value.
                        listTrivia += item.left(itemFirst) +
                                      source.mid(itemPos + itemComment,
                                                 itemLine.next - itemPos - itemComment);
                    }
                    end = itemLine.next;
                }
                itemPos = itemLine.next;
            }
            if (items.isEmpty()) {
                return;
            }
            value = encodeList(items);
            type = Type::List;
        } else {
            if (text.at(valueStart) == u'[') {
                QVector<ListItem> items;
                if (!readList(text, valueEnd, items)) {
                    return;
                }
                value = encodeList(items);
                type = Type::List;
            } else if (!readScalar(text, valueEnd, false, type, value)) {
                return;
            }
            if (!readComment(text, valueEnd, commentStart)) {
                return;
            }
        }

        if (type == Type::List && value.isEmpty()) {
            return;
        }
        const int suffixStart = isBlockList ? colonEnd : valueEnd;
        entries.append({pos, int(rawKey.size()), end,
                        isBlockList ? text.left(colonEnd) + u' ' : text.left(valueStart),
                        source.mid(pos + suffixStart, line.next - pos - suffixStart),
                        commentStart < text.size()
                            ? source.mid(pos + commentStart, line.next - pos - commentStart)
                            : QString(),
                        listTrivia});
        properties.append({key, type, value});
        pos = end;
    }
    _properties = std::move(properties);
    _entries = std::move(entries);
    _status = Status::Supported;
}

int NoteFrontMatter::indexOf(const QString &key) const {
    for (int i = 0; i < _properties.size(); ++i) {
        if (_properties.at(i).key == key) {
            return i;
        }
    }
    return -1;
}

QStringList NoteFrontMatter::aliases() const {
    const int i = indexOf(QStringLiteral("aliases"));
    if (i < 0 || _properties.at(i).type != Type::List) {
        return {};
    }
    // Brackets, pipes, backticks and HTML tags can break up a wiki link or hide its
    // text, a URL becomes a link of its own, and a trailing backslash escapes the
    // closing bracket.
    static const QRegularExpression unsafe(QStringLiteral(R"([\[\]|`<]|://|\\\z)"));
    QStringList aliases;
    const auto items = listItems(_properties.at(i).value);
    for (const auto &item : items) {
        const QString alias = item.value.trimmed();
        if (item.type == Type::Text && !alias.isEmpty() && !alias.contains(unsafe) &&
            !aliases.contains(alias, Qt::CaseInsensitive)) {
            aliases.append(alias);
        }
    }
    return aliases;
}

NoteFrontMatter::Edit NoteFrontMatter::setProperty(const QString &oldKey,
                                                   const Property &property) const {
    if (_status == Status::Unsupported || property.key.trimmed().isEmpty() ||
        !isSingleLineText(property.key) || (oldKey != property.key && indexOf(property.key) >= 0)) {
        return {};
    }
    const QString key = encodeKey(property.key);
    const QString value = encodeValue(property.type, property.value);
    if (key.size() > maxKeyLength || value.isEmpty()) {
        return {};
    }
    if (oldKey.isEmpty()) {
        QString line = key + QStringLiteral(": ") + value + _lineBreak;
        if (_status == Status::Absent) {
            line = QStringLiteral("---") + _lineBreak + line + QStringLiteral("---") + _lineBreak;
        }
        return {_insertPosition, 0, line};
    }

    const int i = indexOf(oldKey);
    if (i < 0) {
        return {};
    }
    const SourceEntry &entry = _entries.at(i);
    const Property &old = _properties.at(i);
    if (old.type == property.type && value == encodeValue(old.type, old.value)) {
        // A no-op or key-only rename must not rewrite the value's source representation.
        return oldKey == property.key ? Edit{entry.start, 0, QString()}
                                      : Edit{entry.start, entry.keyLength, key};
    }
    const QString prefix =
        oldKey == property.key ? entry.prefix : key + entry.prefix.mid(entry.keyLength);
    return {entry.start, entry.end - entry.start, prefix + value + entry.suffix + entry.listTrivia};
}

NoteFrontMatter::Edit NoteFrontMatter::removeProperty(const QString &key) const {
    const int i = indexOf(key);
    if (i < 0) {
        return {};
    }
    const SourceEntry &entry = _entries.at(i);
    return {entry.start, entry.end - entry.start, entry.comment + entry.listTrivia};
}

}    // namespace Utils
