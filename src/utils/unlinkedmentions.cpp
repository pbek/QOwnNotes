#include "unlinkedmentions.h"

#include <QCryptographicHash>

#include "libraries/md4c/src/md4c.h"

namespace UnlinkedMentions {
namespace {
bool isWordCharacter(uint ch) {
    return QChar::isLetterOrNumber(ch) || QChar::isMark(ch) || ch == '_';
}

bool isLink(MD_SPANTYPE span) {
    return span == MD_SPAN_A || span == MD_SPAN_IMG || span == MD_SPAN_WIKILINK;
}

struct Scan {
    QByteArray utf8;
    // MD4C reports UTF-8 byte ranges; keep a running UTF-16 position for QTextCursor.
    int bytePosition = 0;
    int textPosition = 0;
    int linkDepth = 0;
    int htmlDepth = 0;
    bool inHtmlBlock = false;
    QVector<QPair<int, int>> plainRanges;
};

int visitText(MD_TEXTTYPE type, const MD_CHAR *text, MD_SIZE size, void *data) {
    auto &scan = *static_cast<Scan *>(data);
    if (type == MD_TEXT_HTML && !scan.inHtmlBlock) {
        static const QRegularExpression opening(QStringLiteral(R"(^<(a|code|pre)(?=[\s>]))"),
                                                QRegularExpression::CaseInsensitiveOption);
        static const QRegularExpression closing(QStringLiteral(R"(^</(a|code|pre)\s*>)"),
                                                QRegularExpression::CaseInsensitiveOption);
        const QString tag = QString::fromUtf8(text, int(size));
        if (opening.match(tag).hasMatch()) {
            ++scan.htmlDepth;
        } else if (scan.htmlDepth > 0 && closing.match(tag).hasMatch()) {
            --scan.htmlDepth;
        }
    }

    if (type != MD_TEXT_NORMAL || scan.linkDepth > 0 || scan.htmlDepth > 0 || size == 0) {
        return 0;
    }

    // NORMAL text points into the input, unlike synthesized breaks and code padding.
    const auto offset = text - scan.utf8.constData();
    scan.textPosition += QString::fromUtf8(scan.utf8.constData() + scan.bytePosition,
                                           int(offset - scan.bytePosition))
                             .size();
    const int start = scan.textPosition;
    scan.textPosition += QString::fromUtf8(text, int(size)).size();
    scan.bytePosition = int(offset + size);
    if (!scan.plainRanges.isEmpty() && scan.plainRanges.last().second == start) {
        scan.plainRanges.last().second = scan.textPosition;
    } else {
        scan.plainRanges.append(qMakePair(start, scan.textPosition));
    }
    return 0;
}

QString snippet(const QString &text, int start, int end) {
    constexpr int context = 35;
    int left = qMax(0, start - context);
    int right = qMin(int(text.size()), end + context);
    const int previousLine = text.mid(left, start - left).lastIndexOf(QLatin1Char('\n'));
    const int nextLine = text.mid(end, right - end).indexOf(QLatin1Char('\n'));
    const bool truncatedLeft = previousLine < 0 && left > 0;
    const bool truncatedRight = nextLine < 0 && right < text.size();
    if (previousLine >= 0) {
        left += previousLine + 1;
    }
    if (nextLine >= 0) {
        right = end + nextLine;
    }
    if (text.at(left).isLowSurrogate()) {
        ++left;
    }
    if (right < text.size() && text.at(right).isLowSurrogate()) {
        --right;
    }
    // Mark which literal occurrence this row represents, even if they share a line.
    const auto contextText = text.mid(left, start - left) + QStringLiteral("‹") +
                             text.mid(start, end - start) + QStringLiteral("›") +
                             text.mid(end, right - end);
    return (truncatedLeft ? QStringLiteral("…") : QString()) + contextText.simplified() +
           (truncatedRight ? QStringLiteral("…") : QString());
}
}    // namespace

QRegularExpression titlePattern(const QString &title) {
    if (title.isEmpty() || title.contains(QLatin1Char('\n'))) {
        return {};
    }
    // Use boundaries only at word-like edges (e.g. "C++" should match in "C++17").
    const auto word = QStringLiteral(R"([\p{L}\p{N}\p{M}_])");
    const auto characters = title.toUcs4();
    const auto pattern =
        (isWordCharacter(characters.front()) ? QStringLiteral("(?<!") + word + ')' : QString()) +
        QRegularExpression::escape(title) +
        (isWordCharacter(characters.back()) ? QStringLiteral("(?!") + word + ')' : QString());
    return QRegularExpression(pattern, QRegularExpression::CaseInsensitiveOption);
}

QVector<Hit> find(const QString &text, const QRegularExpression &pattern) {
    QVector<Hit> hits;
    if (pattern.pattern().isEmpty()) {
        return hits;
    }
    auto candidates = pattern.globalMatch(text);
    if (!candidates.hasNext()) {
        return hits;
    }

    Scan scan;
    scan.utf8 = text.toUtf8();
    MD_PARSER parser{};
    parser.flags = MD_DIALECT_GITHUB | MD_FLAG_WIKILINKS | MD_FLAG_LATEXMATHSPANS;
    parser.enter_block = [](MD_BLOCKTYPE type, void *, void *data) {
        static_cast<Scan *>(data)->inHtmlBlock = type == MD_BLOCK_HTML;
        return 0;
    };
    parser.leave_block = [](MD_BLOCKTYPE, void *, void *data) {
        static_cast<Scan *>(data)->inHtmlBlock = false;
        return 0;
    };
    parser.enter_span = [](MD_SPANTYPE type, void *, void *data) {
        if (isLink(type)) {
            ++static_cast<Scan *>(data)->linkDepth;
        }
        return 0;
    };
    parser.leave_span = [](MD_SPANTYPE type, void *, void *data) {
        if (isLink(type)) {
            --static_cast<Scan *>(data)->linkDepth;
        }
        return 0;
    };
    parser.text = visitText;
    if (md_parse(scan.utf8.constData(), MD_SIZE(scan.utf8.size()), &parser, &scan) != 0) {
        return hits;
    }

    // QOwnNotes also accepts angle-bracket file links that CommonMark sees as text.
    static const QRegularExpression fileLink(QStringLiteral(R"(<[^<>\n]+\.[\w-]+(?:#[^<>\n]*)?>)"));
    auto fileLinks = fileLink.globalMatch(text);
    QRegularExpressionMatch nextFile;
    int range = 0;
    while (candidates.hasNext()) {
        const auto candidate = candidates.next();
        const int start = candidate.capturedStart();
        const int end = candidate.capturedEnd();
        while (range < scan.plainRanges.size() && scan.plainRanges.at(range).second <= start) {
            ++range;
        }
        if (range == scan.plainRanges.size()) {
            break;
        }
        const auto &plain = scan.plainRanges.at(range);
        if (start < plain.first || end > plain.second) {
            continue;
        }
        while (nextFile.capturedEnd() <= start && fileLinks.hasNext()) {
            nextFile = fileLinks.next();
        }
        if (nextFile.capturedStart() < end && nextFile.capturedEnd() > start) {
            continue;
        }
        // A backslash escaping the first character would also escape the new link opener.
        int before = start;
        while (before > 0 && text.at(before - 1) == QLatin1Char('\\')) {
            --before;
        }
        if ((start - before) % 2 == 0) {
            hits.append({start, candidate.captured(), snippet(text, start, end)});
        }
    }
    return hits;
}

QString normalizedText(QString text) {
    return text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"))
        .replace(QLatin1Char('\r'), QLatin1Char('\n'))
        .replace(QChar::ParagraphSeparator, QLatin1Char('\n'));
}

QByteArray textHash(const QString &text) {
    return QCryptographicHash::hash(text.toUtf8(), QCryptographicHash::Sha256);
}
}    // namespace UnlinkedMentions
