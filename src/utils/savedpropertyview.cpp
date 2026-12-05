#include "savedpropertyview.h"

#include <QDate>
#include <QJsonArray>
#include <cmath>

namespace Utils {
namespace {
using Type = NoteFrontMatter::Type;

bool validNumber(const QString &value) {
    bool ok = false;
    const double number = value.toDouble(&ok);
    return ok && std::isfinite(number);
}

int compareNumbers(double left, double right) { return (left > right) - (left < right); }
}    // namespace

bool SavedPropertyView::Filter::isValid() const {
    if (key.isEmpty()) return false;
    if (op == Operator::Exists) return true;
    if (op == Operator::Contains) return type == Type::Text && !value.isEmpty();
    if ((op == Operator::Less || op == Operator::Greater) && type != Type::Number &&
        type != Type::Date)
        return false;

    switch (type) {
        case Type::Text:
            return true;
        case Type::Number:
            return validNumber(value);
        case Type::Date:
            return QDate::fromString(value, Qt::ISODate).isValid();
        case Type::Boolean:
            return value == QStringLiteral("true") || value == QStringLiteral("false");
        case Type::List:
            return false;
    }
    return false;
}

QJsonObject SavedPropertyView::toJson() const {
    QJsonArray conditions;
    for (const auto &filter : filters) {
        conditions.append(QJsonObject{{QStringLiteral("key"), filter.key},
                                      {QStringLiteral("operator"), int(filter.op)},
                                      {QStringLiteral("type"), int(filter.type)},
                                      {QStringLiteral("value"), filter.value}});
    }
    return {{QStringLiteral("version"), 1},
            {QStringLiteral("columns"), QJsonArray::fromStringList(columns)},
            {QStringLiteral("filters"), conditions},
            {QStringLiteral("sort"), sortKey},
            {QStringLiteral("descending"), descending}};
}

bool SavedPropertyView::fromJson(const QJsonObject &json, SavedPropertyView &view) {
    if (json.value(QStringLiteral("version")).toInt(-1) != 1 ||
        !json.value(QStringLiteral("columns")).isArray() ||
        !json.value(QStringLiteral("filters")).isArray() ||
        !json.value(QStringLiteral("sort")).isString() ||
        !json.value(QStringLiteral("descending")).isBool())
        return false;

    SavedPropertyView parsed;
    for (const auto column : json.value(QStringLiteral("columns")).toArray()) {
        const QString key = column.toString();
        if (key.isEmpty() || parsed.columns.contains(key)) return false;
        parsed.columns.append(key);
    }
    for (const auto condition : json.value(QStringLiteral("filters")).toArray()) {
        const auto object = condition.toObject();
        const int op = object.value(QStringLiteral("operator")).toInt(-1);
        const int type = object.value(QStringLiteral("type")).toInt(-1);
        if (op < 0 || op > int(Operator::Greater) || type < 0 || type > int(Type::List) ||
            !object.value(QStringLiteral("value")).isString())
            return false;
        const Filter filter{object.value(QStringLiteral("key")).toString(), Operator(op),
                            Type(type), object.value(QStringLiteral("value")).toString()};
        if (!filter.isValid()) return false;
        parsed.filters.append(filter);
    }
    parsed.sortKey = json.value(QStringLiteral("sort")).toString();
    parsed.descending = json.value(QStringLiteral("descending")).toBool();
    view = std::move(parsed);
    return true;
}

bool SavedPropertyView::matches(const Properties &properties, bool available) const {
    for (const auto &filter : filters) {
        if (!available) return false;
        const auto property = properties.constFind(filter.key);
        if (property == properties.cend()) return false;
        if (filter.op == Operator::Exists) continue;
        if (property->type != filter.type) return false;
        if (filter.op == Operator::Contains) {
            if (!property->value.contains(filter.value, Qt::CaseInsensitive)) return false;
            continue;
        }
        if (filter.type == Type::Number && !validNumber(property->value)) return false;
        const int order = compare(*property, {filter.key, filter.type, filter.value});
        if ((filter.op == Operator::Equals && order != 0) ||
            (filter.op == Operator::Less && order >= 0) ||
            (filter.op == Operator::Greater && order <= 0))
            return false;
    }
    return true;
}

int SavedPropertyView::compare(const NoteFrontMatter::Property &left,
                               const NoteFrontMatter::Property &right) {
    if (left.type != right.type) return int(left.type) - int(right.type);
    if (left.type == Type::Number) {
        const bool leftValid = validNumber(left.value);
        const bool rightValid = validNumber(right.value);
        if (leftValid && rightValid)
            return compareNumbers(left.value.toDouble(), right.value.toDouble());
        if (leftValid != rightValid) return leftValid ? -1 : 1;
    } else if (left.type == Type::Date) {
        const auto l = QDate::fromString(left.value, Qt::ISODate);
        const auto r = QDate::fromString(right.value, Qt::ISODate);
        return (l > r) - (l < r);
    }
    return QString::compare(left.value, right.value);
}

}    // namespace Utils
