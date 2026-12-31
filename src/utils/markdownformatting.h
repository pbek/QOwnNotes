#pragma once

#include <QTextCursor>

class QPlainTextEdit;

namespace Utils {
namespace MarkdownFormatting {
void applyFormatter(QPlainTextEdit *editor, const QString &formatter,
                    bool multilineInlineHighlighting = true);
/**
 * @brief Replaces the wiki link target that begins at start and contains the cursor
 */
void completeWikiLink(QPlainTextEdit *editor, int start, const QString &target,
                      const QString &displayText = QString());
QTextCursor fullLineSelectionCursor(const QPlainTextEdit *editor);
void insertCallout(QPlainTextEdit *editor, const QString &type, const QString &title = QString());
void insertCodeBlock(QPlainTextEdit *editor, bool fenced = false);
void insertLink(QPlainTextEdit *editor, const QString &url, const QString &label);
void toggleBlockQuote(QPlainTextEdit *editor);
}    // namespace MarkdownFormatting
}    // namespace Utils
