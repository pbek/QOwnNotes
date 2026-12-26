#pragma once

#include <QString>
#include <QVector>

namespace Utils {
namespace Callouts {
struct Callout {
    // "note", "tip" or "warning"
    QString type;
    QString title;
    // Position and length of "[!TYPE] title" in the Markdown text
    int start = 0;
    int length = 0;
};

constexpr const char *settingKey = "MainWindow/noteTextView.renderCallouts";
constexpr bool enabledByDefault = true;

bool isRenderingEnabled();

/**
 * @brief Finds callout headers like "> [!NOTE] Title" on the first line of a blockquote
 */
QVector<Callout> find(const QString &text);

/**
 * @brief Returns the color schema index of the accent for a callout type
 */
int schemaIndex(const QString &type);
}    // namespace Callouts
}    // namespace Utils
