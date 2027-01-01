#include "markdownformatting.h"

#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QStringList>
#include <QTextBlock>
#include <QTextDocumentFragment>

#include "helpers/codetohtmlconverter.h"
#include "libraries/md4c/src/md4c.h"

void Utils::MarkdownFormatting::applyFormatter(QPlainTextEdit *editor, const QString &formatter,
                                               bool multilineInlineHighlighting) {
    if (editor->isReadOnly() || formatter.isEmpty()) {
        return;
    }

    QTextCursor cursor = editor->textCursor();
    QString selectedText = cursor.selectedText();
    const int start = cursor.selectionStart();
    const int end = cursor.selectionEnd();
    const int length = formatter.size();

    // Only inspect surrounding delimiters when they are inside the document.
    if (start >= length && end + length < editor->document()->characterCount()) {
        QTextCursor surrounding = cursor;
        surrounding.setPosition(start - length);
        surrounding.setPosition(end + length, QTextCursor::KeepAnchor);
        const QString text = surrounding.selectedText();
        if (text.startsWith(formatter) && text.endsWith(formatter)) {
            surrounding.beginEditBlock();
            surrounding.insertText(selectedText);
            surrounding.setPosition(start - length);
            surrounding.setPosition(start - length + selectedText.size(), QTextCursor::KeepAnchor);
            surrounding.endEditBlock();
            editor->setTextCursor(surrounding);
            return;
        }
    }

    const bool endsWithLineBreak = selectedText.endsWith(QChar::ParagraphSeparator);
    if (endsWithLineBreak) {
        selectedText.chop(1);
    }

    if (selectedText.isEmpty()) {
        cursor.insertText(formatter.repeated(2));
        cursor.movePosition(QTextCursor::Left, QTextCursor::MoveAnchor, length);
        editor->setTextCursor(cursor);
        return;
    }

    const auto options = multilineInlineHighlighting
                             ? QRegularExpression::DotMatchesEverythingOption
                             : QRegularExpression::NoPatternOption;
    const auto match =
        QRegularExpression(QStringLiteral(R"(^(\s*)(.+?)(\s*)$)"), options).match(selectedText);
    if (!match.hasMatch()) {
        return;
    }

    QString formatted =
        match.captured(1) + formatter + match.captured(2) + formatter + match.captured(3);
    if (endsWithLineBreak) {
        formatted += QChar::ParagraphSeparator;
    }
    cursor.beginEditBlock();
    cursor.insertText(formatted);
    cursor.setPosition(start + match.captured(1).size() + length);
    cursor.setPosition(cursor.position() + match.captured(2).size(), QTextCursor::KeepAnchor);
    cursor.endEditBlock();
    editor->setTextCursor(cursor);
}

namespace {
// The state of a wiki link before its completion
struct WikiLinkInfo {
    int targetEnd = -1;    // -1 if the link isn't closed
    QString heading;
    bool isInBrackets = false;    // There is an open bracket before the link
};
}    // namespace

static WikiLinkInfo inspectWikiLink(const QPlainTextEdit *editor, int start) {
    QString text = editor->toPlainText();
    const int cursorPosition = editor->textCursor().position();
    // MD4C would take a footnote for the address of a link
    static const QRegularExpression footnoteRegex(QStringLiteral(R"(^([ \t]{0,3}\[\^[^\]\n]+\]):)"),
                                                  QRegularExpression::MultilineOption);
    text.replace(footnoteRegex, QStringLiteral("\\1 "));

    // Let MD4C decide if the link is closed, like for the preview. It also knows which brackets
    // are only text in code, math or HTML, and where a table cell or list item ends. With the
    // comma there is always a text that ends at the link, and the "!" of an embed doesn't start
    // an image. MD4C ignores links without a target, so an "x" fills it.
    const int fillLength = QStringLiteral("]|").contains(text.mid(start, 1)) ? 1 : 0;
    QByteArray markdown = text.left(start - 2).toUtf8() + ',';
    const auto linkPosition = markdown.size();
    markdown += "[[" + QByteArray(fillLength, 'x') + text.mid(start).toUtf8();

    struct Scan {
        const MD_CHAR *const begin;
        const MD_CHAR *const link;
        bool isAtLink;             // The last text ended at the link
        QByteArray target;         // The target and heading of the closed link
        bool isText;               // The "[[" is only text because the link isn't closed
        int codeLength;            // Length of the code or HTML from the "[[" on
        int openBrackets;          // Open brackets before the link in the same block
        const MD_CHAR *escaped;    // Last escaped character
    } scan{markdown.constData(), markdown.constData() + linkPosition, false, {}, false, -1, 0, {}};
    MD_PARSER parser{};
    parser.flags = MD_DIALECT_GITHUB | MD_FLAG_WIKILINKS | MD_FLAG_LATEXMATHSPANS;
    parser.enter_block = [](MD_BLOCKTYPE, void *, void *data) {
        static_cast<Scan *>(data)->openBrackets = 0;
        return 0;
    };
    parser.leave_block = [](MD_BLOCKTYPE, void *, void *) { return 0; };
    parser.enter_span = [](MD_SPANTYPE type, void *detail, void *data) {
        auto &scan = *static_cast<Scan *>(data);
        if (type == MD_SPAN_WIKILINK && scan.isAtLink) {
            const MD_ATTRIBUTE &target = static_cast<MD_SPAN_WIKILINK_DETAIL *>(detail)->target;
            scan.target = QByteArray(target.text, int(target.size));
            return -1;    // Stops MD4C
        }
        return 0;
    };
    parser.leave_span = [](MD_SPANTYPE, void *, void *) { return 0; };
    parser.text = [](MD_TEXTTYPE type, const MD_CHAR *text, MD_SIZE size, void *data) {
        auto &scan = *static_cast<Scan *>(data);
        const MD_CHAR *const end = text + size;
        const bool isText = type == MD_TEXT_NORMAL;
        scan.isAtLink = end == scan.link;
        // MD4C returns the "[" of "\[" on its own
        if (isText && size == 1 && text != scan.begin && text[-1] == '\\' &&
            text - 1 != scan.escaped) {
            scan.escaped = text;
            return 0;
        }
        for (; text != end; ++text) {
            if (text == scan.link) {
                scan.isText = isText;
                scan.codeLength = int(QString::fromUtf8(text, int(end - text)).size());
                return -1;
            }
            if (isText && *text == '[') {
                ++scan.openBrackets;
            } else if (isText && *text == ']' && scan.openBrackets > 0) {
                --scan.openBrackets;
            }
        }
        return 0;
    };
    md_parse(markdown.constData(), MD_SIZE(markdown.size()), &parser, &scan);

    WikiLinkInfo link;
    link.isInBrackets = scan.isText && scan.openBrackets > 0;
    int end = -1;
    if (!scan.target.isEmpty()) {
        end = start;
        const QString target = QString::fromUtf8(scan.target.mid(fillLength));
        for (const QChar character : target) {
            // MD4C removes the backslash before an escaped character
            if (text.at(end) == QLatin1Char('\\') &&
                (character != QLatin1Char('\\') || text.at(end + 1) == QLatin1Char('\\'))) {
                ++end;
            }
            ++end;
        }
    } else if (!scan.isText) {
        // The preview has no links in code or HTML, but the editor can follow simple ones. The
        // rest of the target has to look like a name, because "]]" can also belong to other code.
        if (scan.codeLength >= 0) {
            text.truncate(start - 2 + scan.codeLength - fillLength);
        }
        static const QRegularExpression linkRegex(
            QStringLiteral(R"(\G[\w ./()-]*(#[^\[\]|\n]*)?(?=(\|[^\[\]\n]*)?\]\]))"),
            QRegularExpression::UseUnicodePropertiesOption);
        end = int(linkRegex.match(text, cursorPosition).capturedEnd());
    }
    if (end >= 0) {
        const int headingStart = int(text.indexOf(QLatin1Char('#'), cursorPosition));
        link.targetEnd = headingStart < 0 ? end : qMin(headingStart, end);
        link.heading = text.mid(link.targetEnd, end - link.targetEnd);
    }
    return link;
}

QString Utils::MarkdownFormatting::wikiLinkHeading(const QPlainTextEdit *editor, int start) {
    return inspectWikiLink(editor, start).heading;
}

void Utils::MarkdownFormatting::completeWikiLink(QPlainTextEdit *editor, int start,
                                                 const QString &target,
                                                 const QString &displayText) {
    const WikiLinkInfo link = inspectWikiLink(editor, start);
    const bool isClosed = link.targetEnd >= 0;
    const QTextDocument *document = editor->document();
    QTextCursor cursor = editor->textCursor();
    const bool hasBracket = document->characterAt(cursor.position()) == QLatin1Char(']');
    // A closed link keeps its heading and display text. Embeds don't have a display text.
    const bool isEmbed = document->characterAt(start - 3) == QLatin1Char('!');
    const bool addDisplayText =
        !displayText.isEmpty() && !isEmbed &&
        (!isClosed || document->characterAt(link.targetEnd) == QLatin1Char(']'));

    cursor.beginEditBlock();
    const int end = isClosed ? link.targetEnd : cursor.position();
    cursor.setPosition(start);
    cursor.setPosition(end, QTextCursor::KeepAnchor);
    cursor.insertText(addDisplayText ? target + QLatin1Char('|') + displayText : target);
    if (!isClosed) {
        // Automatic bracket closing only adds one bracket if "[[" was typed. If there is an
        // open bracket before the link, the closing bracket can belong to that one.
        const int missingBrackets = hasBracket && !link.isInBrackets ? 1 : 2;
        cursor.insertText(QString(missingBrackets, QLatin1Char(']')));
        cursor.movePosition(QTextCursor::Left, QTextCursor::MoveAnchor, missingBrackets);
    }
    cursor.endEditBlock();
    editor->setTextCursor(cursor);
}

QTextCursor Utils::MarkdownFormatting::fullLineSelectionCursor(const QPlainTextEdit *editor) {
    QTextCursor cursor = editor->textCursor();
    if (!cursor.hasSelection()) {
        cursor.movePosition(QTextCursor::StartOfBlock);
        cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        return cursor;
    }

    const int start = cursor.selectionStart();
    const int end = cursor.selectionEnd();
    QTextCursor lineCursor(editor->document());
    lineCursor.setPosition(start);
    lineCursor.movePosition(QTextCursor::StartOfBlock);
    QTextCursor endCursor(editor->document());
    endCursor.setPosition(end);
    // A selection ending at the next line's start does not include that line.
    if (end > start && endCursor.atBlockStart()) {
        endCursor.movePosition(QTextCursor::PreviousCharacter);
    }
    endCursor.movePosition(QTextCursor::EndOfBlock);
    lineCursor.setPosition(endCursor.position(), QTextCursor::KeepAnchor);
    return lineCursor;
}

void Utils::MarkdownFormatting::insertCodeBlock(QPlainTextEdit *editor, bool fenced) {
    if (editor->isReadOnly()) {
        return;
    }
    QTextCursor cursor = editor->textCursor();
    QString selectedText = cursor.selection().toPlainText();
    cursor.beginEditBlock();
    if (fenced) {
        QTextCursor startCursor = cursor;
        startCursor.setPosition(cursor.selectionStart());
        QTextCursor endCursor = cursor;
        endCursor.setPosition(cursor.selectionEnd());
        const QString prefix = startCursor.atBlockStart() ? QString() : QStringLiteral("\n");
        const QString suffix = endCursor.atBlockEnd() ? QString() : QStringLiteral("\n");
        const int contentStart = cursor.selectionStart() + prefix.size() + 4;
        if (!selectedText.endsWith(QLatin1Char('\n'))) {
            selectedText += QLatin1Char('\n');
        }
        cursor.insertText(prefix + QStringLiteral("```\n") + selectedText + QStringLiteral("```") +
                          suffix);
        cursor.setPosition(contentStart);
        cursor.endEditBlock();
        editor->setTextCursor(cursor);
        return;
    }
    if (selectedText.isEmpty()) {
        if (cursor.atBlockStart() && cursor.atBlockEnd()) {
            cursor.insertText(QStringLiteral("```\n\n```"));
            cursor.movePosition(QTextCursor::Left, QTextCursor::MoveAnchor, 3);
        } else {
            cursor.insertText(QStringLiteral("``"));
        }
        cursor.movePosition(QTextCursor::Left, QTextCursor::MoveAnchor);
    } else {
        const bool multiline = selectedText.contains(QLatin1Char('\n'));
        if (multiline) {
            const QString endNewline =
                selectedText.endsWith(QLatin1Char('\n')) ? QString() : QStringLiteral("\n");
            selectedText =
                QStringLiteral("``\n") + selectedText + endNewline + QStringLiteral("``");
        }
        cursor.insertText(QStringLiteral("`") + selectedText + QStringLiteral("`"));
        if (multiline) {
            cursor.insertText(QStringLiteral("\n"));
        }
    }
    cursor.endEditBlock();
    editor->setTextCursor(cursor);
}

void Utils::MarkdownFormatting::insertLink(QPlainTextEdit *editor, const QString &url,
                                           const QString &label) {
    if (editor->isReadOnly() || url.trimmed().isEmpty()) {
        return;
    }
    QTextCursor cursor = editor->textCursor();
    const int start = cursor.selectionStart();
    // Escape syntax characters so labels and URLs cannot break the Markdown link.
    QString escapedLabel = label;
    escapedLabel.replace(QStringLiteral("\\"), QStringLiteral("\\\\"));
    escapedLabel.replace(QStringLiteral("["), QStringLiteral("\\["));
    escapedLabel.replace(QStringLiteral("]"), QStringLiteral("\\]"));
    QString escapedUrl = url.trimmed();
    escapedUrl.replace(QStringLiteral(" "), QStringLiteral("%20"));
    escapedUrl.replace(QStringLiteral("("), QStringLiteral("%28"));
    escapedUrl.replace(QStringLiteral(")"), QStringLiteral("%29"));
    cursor.beginEditBlock();
    cursor.insertText(QStringLiteral("[%1](%2)").arg(escapedLabel, escapedUrl));
    cursor.setPosition(start + 1);
    cursor.setPosition(start + 1 + escapedLabel.size(), QTextCursor::KeepAnchor);
    cursor.endEditBlock();
    editor->setTextCursor(cursor);
}

void Utils::MarkdownFormatting::toggleBlockQuote(QPlainTextEdit *editor) {
    if (editor->isReadOnly()) {
        return;
    }
    QTextCursor cursor = fullLineSelectionCursor(editor);
    const int start = cursor.selectionStart();
    QString selectedText = cursor.selectedText();
    selectedText.replace(QChar::ParagraphSeparator, QLatin1Char('\n'));
    QStringList lines = selectedText.split(QLatin1Char('\n'));

    // Remove quoting only if every non-empty line is already quoted
    bool hasContent = false;
    bool allQuoted = true;
    const QStringList &constLines = lines;
    for (const QString &line : constLines) {
        if (!line.trimmed().isEmpty()) {
            hasContent = true;
            allQuoted = allQuoted && line.startsWith(QLatin1Char('>'));
        }
    }
    allQuoted = allQuoted && hasContent;

    for (QString &line : lines) {
        if (allQuoted) {
            if (line.startsWith(QLatin1Char('>'))) {
                line.remove(0, line.startsWith(QLatin1String("> ")) ? 2 : 1);
            }
        } else if (!hasContent || !line.trimmed().isEmpty()) {
            line.prepend(QStringLiteral("> "));
        }
    }

    const QString text = lines.join(QLatin1Char('\n'));
    cursor.beginEditBlock();
    cursor.insertText(text);
    if (hasContent) {
        cursor.setPosition(start);
        cursor.setPosition(start + text.size(), QTextCursor::KeepAnchor);
    }
    cursor.endEditBlock();
    editor->setTextCursor(cursor);
}

void Utils::MarkdownFormatting::insertCallout(QPlainTextEdit *editor, const QString &type,
                                              const QString &title) {
    if (editor->isReadOnly()) {
        return;
    }
    const bool wrapSelection = editor->textCursor().hasSelection();
    QTextCursor cursor = wrapSelection ? fullLineSelectionCursor(editor) : editor->textCursor();
    QString selectedText = cursor.selectedText();
    selectedText.replace(QChar::ParagraphSeparator, QLatin1Char('\n'));

    QString header = QStringLiteral("> [!%1]").arg(type);
    if (!title.simplified().isEmpty()) {
        header += QLatin1Char(' ') + title.simplified();
    }
    QStringList lines{header};
    QString fence;
    const QStringList bodyLines = selectedText.split(QLatin1Char('\n'));
    for (QString line : bodyLines) {
        if (fence.isEmpty()) {
            fence = CodeToHtmlConverter::fenceMarker(line);
            // The quote marker shifts tab stops, so expand the indentation outside of
            // fenced code to keep nested lists and indented code blocks intact
            int indent = 0;
            int column = 0;
            for (; indent < line.size() && line.at(indent).isSpace(); ++indent) {
                column += line.at(indent) == QLatin1Char('\t') ? 4 - column % 4 : 1;
            }
            line.replace(0, indent, QString(column, QLatin1Char(' ')));
        } else if (CodeToHtmlConverter::closesFence(line, fence)) {
            fence.clear();
        }
        // Keep the space on an empty callout, so the text can be entered right away
        lines << (line.trimmed().isEmpty() && wrapSelection ? QStringLiteral(">")
                                                            : QStringLiteral("> ") + line);
    }
    QString markup = lines.join(QLatin1Char('\n'));

    // Separate the callout from the surrounding text, so they don't get merged
    QTextCursor startCursor(editor->document());
    startCursor.setPosition(cursor.selectionStart());
    if (!startCursor.atBlockStart()) {
        markup.prepend(QStringLiteral("\n\n"));
    } else if (!startCursor.block().previous().text().trimmed().isEmpty()) {
        markup.prepend(QLatin1Char('\n'));
    }
    QTextCursor endCursor(editor->document());
    endCursor.setPosition(cursor.selectionEnd());
    QString suffix;
    if (!endCursor.atBlockEnd()) {
        suffix = QStringLiteral("\n\n");
    } else if (!endCursor.block().next().text().trimmed().isEmpty()) {
        suffix = QLatin1Char('\n');
    }

    const int start = cursor.selectionStart();
    cursor.beginEditBlock();
    cursor.insertText(markup + suffix);
    cursor.setPosition(start + int(markup.size()));
    cursor.endEditBlock();
    editor->setTextCursor(cursor);
}
