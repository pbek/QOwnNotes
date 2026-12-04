#include "markdownsyntaxhighlighter.h"

#include <QTextDocument>
#include <QTimer>
#include <algorithm>

MarkdownSyntaxHighlighter::MarkdownSyntaxHighlighter(QTextDocument *document,
                                                     HighlightingOptions highlightingOptions)
    : MarkdownHighlighter(document, highlightingOptions) {
    if (document) {
        _contentsConnection = connect(document, &QTextDocument::contentsChange, this,
                                      [this](int position, int removed, int added) {
                                          if (removed || added) queueFenceRefresh(position, added);
                                      });
    }
}

MarkdownSyntaxHighlighter::~MarkdownSyntaxHighlighter() {
    // The base highlighter can modify the document while detaching from it.
    disconnect(_contentsConnection);
}

bool MarkdownSyntaxHighlighter::isReactState(int state) {
    return state == Jsx || state == Tsx || state == Jsx + tildeOffset || state == Tsx + tildeOffset;
}

void MarkdownSyntaxHighlighter::highlightBlock(const QString &text) {
    MarkdownHighlighter::highlightBlock(text);
    if (_markdownHighlightingEnabled) {
        highlightReactCode(text);
        highlightMath(text);
        if (isReactState(currentBlockState()) || currentBlockState() == DisplayMath ||
            previousBlockState() == DisplayMath || text.contains(QLatin1Char('$'))) {
            highlightWhitespaceMarkers(text);
        }
    }
}

void MarkdownSyntaxHighlighter::highlightReactCode(const QString &text) {
    const int state = currentBlockState();
    const int previous = previousBlockState();
    if (!isCodeBlock(previous) && isCodeBlock(state)) {
        // Use the library's fence detection, then select our own JSX/TSX states.
        const bool tilde = text.startsWith(QLatin1String("~~~"));
        if (tilde || text.startsWith(QLatin1String("```"))) {
            const QString language = CodeToHtmlConverter::fenceLanguage(text.mid(3));
            const bool typescript = language == QLatin1String("tsx");
            if (!typescript && language != QLatin1String("jsx") &&
                language != QLatin1String("react")) {
                return;
            }
            const int lang = typescript ? Tsx : Jsx;
            setCurrentBlockState(lang + (tilde ? tildeOffset : 0));
        }
        return;
    }
    if (!isReactState(state) || text.isEmpty()) return;

    const int position = currentBlock().position();
    if (!_fence.opener.isValid() || _fence.opener.userState() != state || position < _fence.first ||
        position >= _fence.end) {
        cacheFence(findOpener(currentBlock(), state), state);
    }

    const int start = position - _fence.first;
    const int end = start + text.size();
    auto range = std::lower_bound(_fence.ranges.cbegin(), _fence.ranges.cend(), start,
                                  [](const CodeToHtmlConverter::HighlightRange &token, int pos) {
                                      return token.start + token.length <= pos;
                                  });
    static constexpr HighlighterState formats[] = {CodeType,   CodeKeyWord, CodeNumLiteral,
                                                   CodeString, CodeComment, CodeBuiltIn,
                                                   CodeOther,  CodeType};
    for (; range != _fence.ranges.cend() && range->start < end; ++range) {
        const int from = qMax(range->start, start);
        const int to = qMin(range->start + range->length, end);
        setFormat(from - start, to - from, _formats[formats[range->format]]);
    }
}

QTextBlock MarkdownSyntaxHighlighter::findOpener(QTextBlock block, int state) {
    for (auto previous = block.previous(); previous.isValid() && previous.userState() == state;
         previous = previous.previous()) {
        block = previous;
    }
    return block;
}

void MarkdownSyntaxHighlighter::cacheFence(const QTextBlock &opener, int state) {
    const bool tilde = state >= CodeCpp + tildeOffset;
    const QLatin1String delimiter(tilde ? "~~~" : "```");
    QString code;
    for (auto block = opener.next(); block.isValid() && !block.text().startsWith(delimiter);
         block = block.next()) {
        code += block.text();
        code += QLatin1Char('\n');
    }
    static const CodeToHtmlConverter jsx(QStringLiteral("jsx"));
    static const CodeToHtmlConverter tsx(QStringLiteral("tsx"));
    const auto &converter = state == Tsx || state == Tsx + tildeOffset ? tsx : jsx;
    const int start = opener.position() + opener.length();
    _fence = {opener, start, start + int(code.size()), converter.reactHighlights(code)};
}

void MarkdownSyntaxHighlighter::queueFenceRefresh(int position, int charsAdded) {
    _fence = {};
    if (!_markdownHighlightingEnabled) return;
    const auto first = document()->findBlock(position);
    const auto last = document()->findBlock(position + charsAdded).next();
    const bool schedule = _pendingFences.isEmpty();
    for (auto block = first.previous().isValid() ? first.previous() : first; block.isValid();
         block = block.next()) {
        const int state = block.userState();
        if (isReactState(state)) {
            const auto opener = findOpener(block, state);
            if (!_pendingFences.contains(opener)) _pendingFences.append(opener);
            while (block != last && block.next().userState() == state) block = block.next();
        }
        if (block == last) break;
    }
    if (schedule && !_pendingFences.isEmpty()) {
        // A closing tag can change how earlier lines are parsed. Qt normally rehighlights
        // only the edited lines and later blocks whose state changed.
        QTimer::singleShot(0, this, &MarkdownSyntaxHighlighter::refreshFences);
    }
}

void MarkdownSyntaxHighlighter::refreshFences() {
    QVector<QTextBlock> fences;
    fences.swap(_pendingFences);
    if (!_markdownHighlightingEnabled) return;
    _fence = {};
    for (const auto &opener : fences) {
        if (!opener.isValid() || opener.document() != document()) continue;
        const int state = opener.userState();
        if (!isReactState(state)) continue;
        for (auto block = opener.next(); block.isValid() && block.userState() == state;
             block = block.next()) {
            rehighlightBlock(block);
        }
    }
}

void MarkdownSyntaxHighlighter::highlightMath(const QString &text) {
    const int state = currentBlockState();
    bool inDisplay = previousBlockState() == DisplayMath;
    if ((!inDisplay && !text.contains(QLatin1Char('$'))) || isCodeBlock(state) ||
        isCodeBlockEnd(state) || state == CodeBlockIndented || state == Comment ||
        state == FrontmatterBlock || state == FrontmatterBlockEnd ||
        (inDisplay && (text.trimmed().isEmpty() || isHeading(state) || state == HorizontalRule))) {
        return;
    }

    // Consume escaped dollars and backslashes before looking for delimiter runs.
    static const QRegularExpression delimiters(QStringLiteral(R"(\\[\\$]|\$++)"));
    const auto isBoundary = [](QChar ch) { return ch.isSpace() || ch.isPunct() || ch.isSymbol(); };
    const int blockNumber = currentBlock().blockNumber();
    const bool hasComment = previousBlockState() == Comment || text.contains(QLatin1String("<!--"));
    const bool hasNamedLink = text.contains(QLatin1String("]("));
    int opener = -1;
    int openerLength = 0;
    auto matches = delimiters.globalMatch(text);
    while (matches.hasNext()) {
        const auto match = matches.next();
        const int start = match.capturedStart();
        const int length = match.capturedLength();
        const int end = start + length;
        if (text.at(start) != QLatin1Char('$') || length > 2 ||
            isPosInACodeSpan(blockNumber, start) || isPosInALink(blockNumber, start)) {
            continue;
        }
        // The base highlighter masks named link destinations without recording a link range.
        const QBrush foreground = format(start).foreground();
        if ((hasComment && foreground == _formats[Comment].foreground()) ||
            (hasNamedLink && foreground == _formats[MaskedSyntax].foreground())) {
            continue;
        }

        // Like the preview, require matching delimiter lengths and a non-word
        // boundary on the outside of each delimiter.
        const bool canClose = end == text.size() || isBoundary(text.at(end));
        if (canClose && inDisplay && length == 2) {
            formatMath(text, 0, start);
            setFormat(start, length, _formats[CodeType]);
            inDisplay = false;
        } else if (canClose && !inDisplay && length == openerLength) {
            setFormat(opener, openerLength, _formats[CodeType]);
            formatMath(text, opener + openerLength, start - opener - openerLength);
            setFormat(start, length, _formats[CodeType]);
            openerLength = 0;
        } else if (!inDisplay && (start == 0 || isBoundary(text.at(start - 1)))) {
            opener = start;
            openerLength = length;
        }
    }

    if (inDisplay) {
        formatMath(text, 0, text.size());
        setCurrentBlockState(DisplayMath);
    } else if (openerLength == 2 && text.trimmed() == QLatin1String("$$")) {
        // Keep highlighting a display formula while its closing delimiter is being typed.
        setFormat(opener, openerLength, _formats[CodeType]);
        setCurrentBlockState(DisplayMath);
    }
}

void MarkdownSyntaxHighlighter::formatMath(const QString &text, int start, int length) {
    if (length <= 0) return;
    setFormat(start, length, _formats[CodeBlock]);

    static const QRegularExpression tokens(
        QStringLiteral(R"((\\(?:[A-Za-z]+|.))|([0-9]+(?:\.[0-9]+)?)|[{}\[\]()^_&+=*/<>|!-])"));
    auto matches = tokens.globalMatch(text.mid(start, length));
    while (matches.hasNext()) {
        const auto match = matches.next();
        const auto state = match.capturedStart(1) >= 0   ? CodeKeyWord
                           : match.capturedStart(2) >= 0 ? CodeNumLiteral
                                                         : CodeOther;
        setFormat(start + match.capturedStart(), match.capturedLength(), _formats[state]);
    }
}
