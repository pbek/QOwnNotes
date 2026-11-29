#include "reactmarkdownhighlighter.h"

#include <QTextDocument>
#include <QTimer>
#include <algorithm>

ReactMarkdownHighlighter::ReactMarkdownHighlighter(QTextDocument *document,
                                                   HighlightingOptions highlightingOptions)
    : MarkdownHighlighter(document, highlightingOptions) {
    if (document) {
        _contentsConnection = connect(document, &QTextDocument::contentsChange, this,
                                      [this](int position, int removed, int added) {
                                          if (removed || added) queueFenceRefresh(position, added);
                                      });
    }
}

ReactMarkdownHighlighter::~ReactMarkdownHighlighter() {
    // The base highlighter can modify the document while detaching from it.
    disconnect(_contentsConnection);
}

bool ReactMarkdownHighlighter::isReactState(int state) {
    return state == Jsx || state == Tsx || state == Jsx + tildeOffset || state == Tsx + tildeOffset;
}

void ReactMarkdownHighlighter::highlightBlock(const QString &text) {
    MarkdownHighlighter::highlightBlock(text);
    if (_markdownHighlightingEnabled) {
        highlightReactCode(text);
        if (isReactState(currentBlockState())) highlightWhitespaceMarkers(text);
    }
}

void ReactMarkdownHighlighter::highlightReactCode(const QString &text) {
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

QTextBlock ReactMarkdownHighlighter::findOpener(QTextBlock block, int state) {
    for (auto previous = block.previous(); previous.isValid() && previous.userState() == state;
         previous = previous.previous()) {
        block = previous;
    }
    return block;
}

void ReactMarkdownHighlighter::cacheFence(const QTextBlock &opener, int state) {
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

void ReactMarkdownHighlighter::queueFenceRefresh(int position, int charsAdded) {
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
        QTimer::singleShot(0, this, &ReactMarkdownHighlighter::refreshFences);
    }
}

void ReactMarkdownHighlighter::refreshFences() {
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
