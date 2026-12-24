#include "callouts.h"

#include <QRegularExpression>
#include <utility>

#include "libraries/md4c/src/md4c.h"
#include "schema.h"
#include "services/settingsservice.h"

namespace {
/**
 * Collects where the first paragraph of every blockquote starts with plain text
 */
struct QuoteParser {
    const MD_CHAR *source = nullptr;
    QVector<MD_OFFSET> starts;
    bool quoteOpened = false;
    bool awaitsText = false;

    static int enterBlock(MD_BLOCKTYPE type, void *, void *data) {
        auto *self = static_cast<QuoteParser *>(data);
        self->awaitsText = type == MD_BLOCK_P && self->quoteOpened;
        self->quoteOpened = type == MD_BLOCK_QUOTE;
        return 0;
    }

    static int leaveBlock(MD_BLOCKTYPE, void *, void *data) {
        auto *self = static_cast<QuoteParser *>(data);
        self->awaitsText = self->quoteOpened = false;
        return 0;
    }

    static int enterSpan(MD_SPANTYPE, void *, void *data) {
        static_cast<QuoteParser *>(data)->awaitsText = false;
        return 0;
    }

    static int leaveSpan(MD_SPANTYPE, void *, void *) { return 0; }

    static int text(MD_TEXTTYPE type, const MD_CHAR *text, MD_SIZE, void *data) {
        auto *self = static_cast<QuoteParser *>(data);
        if (self->awaitsText && type == MD_TEXT_NORMAL) {
            self->starts.append(MD_OFFSET(text - self->source));
        }
        self->awaitsText = false;
        return 0;
    }
};

/**
 * An empty quote line in front of the header is not part of the parsed paragraph, but
 * the header has to be on the first line of the blockquote
 */
bool followsEmptyQuoteLine(const QString &text, int lineStart, const QString &containers) {
    static const QRegularExpression listMarkerRE(QStringLiteral(R"((?:[-+*]|\d[.)]))"));
    if (lineStart == 0 || containers.contains(listMarkerRE)) {
        return false;
    }
    const int previousStart =
        lineStart > 1 ? int(text.lastIndexOf(QLatin1Char('\n'), lineStart - 2)) + 1 : 0;
    const QString previous = text.mid(previousStart, lineStart - previousStart);
    static const QRegularExpression emptyQuoteRE(QStringLiteral(R"(^[\s>]*$)"));
    return emptyQuoteRE.match(previous).hasMatch() &&
           previous.count(QLatin1Char('>')) >= containers.count(QLatin1Char('>'));
}
}    // namespace

bool Utils::Callouts::isRenderingEnabled() {
    return SettingsService().value(QLatin1String(settingKey), enabledByDefault).toBool();
}

QVector<Utils::Callouts::Callout> Utils::Callouts::find(const QString &text) {
    QVector<Callout> callouts;
    // Most notes don't contain callouts and don't need to be parsed
    static const QRegularExpression typeRE(QStringLiteral(R"(\[!(?:NOTE|TIP|WARNING)\])"),
                                           QRegularExpression::CaseInsensitiveOption);
    if (!text.contains(typeRE)) {
        return callouts;
    }

    // Let MD4C decide where blockquotes start, so code, raw HTML, escaped characters
    // and lazy continuation lines are never mistaken for a callout header
    const QByteArray source = text.toUtf8();
    QuoteParser quotes;
    quotes.source = source.constData();
    MD_PARSER parser{};
    parser.flags = MD_DIALECT_GITHUB;
    parser.enter_block = &QuoteParser::enterBlock;
    parser.leave_block = &QuoteParser::leaveBlock;
    parser.enter_span = &QuoteParser::enterSpan;
    parser.leave_span = &QuoteParser::leaveSpan;
    parser.text = &QuoteParser::text;
    if (md_parse(source.constData(), MD_SIZE(source.size()), &parser, &quotes) != 0) {
        return callouts;
    }

    // Foldable callouts like "[!TIP]-" are not supported
    static const QRegularExpression headerRE(
        QStringLiteral(R"(^(\[!(NOTE|TIP|WARNING)\](?:[ \t]+(.*?))?[ \t]*)\r?$)"),
        QRegularExpression::CaseInsensitiveOption);
    int start = 0;
    MD_OFFSET sourceOffset = 0;
    for (const MD_OFFSET quoteStart : std::as_const(quotes.starts)) {
        // The parser counts bytes
        start +=
            int(QString::fromUtf8(source.constData() + sourceOffset, int(quoteStart - sourceOffset))
                    .size());
        sourceOffset = quoteStart;

        int end = int(text.indexOf(QLatin1Char('\n'), start));
        if (end < 0) {
            end = int(text.size());
        }
        const auto header = headerRE.match(text.mid(start, end - start));
        if (!header.hasMatch()) {
            continue;
        }
        const int lineStart =
            start > 0 ? int(text.lastIndexOf(QLatin1Char('\n'), start - 1)) + 1 : 0;
        const QString containers = text.mid(lineStart, start - lineStart);
        if (!containers.trimmed().endsWith(QLatin1Char('>')) ||
            followsEmptyQuoteLine(text, lineStart, containers)) {
            continue;
        }
        callouts.append({header.captured(2).toLower(), header.captured(3), start,
                         int(header.capturedLength(1))});
    }
    return callouts;
}

int Utils::Callouts::schemaIndex(const QString &type) {
    if (type == QLatin1String("tip")) {
        return Schema::CalloutTipPresetIndex;
    }
    return type == QLatin1String("warning") ? Schema::CalloutWarningPresetIndex
                                            : Schema::CalloutNotePresetIndex;
}
