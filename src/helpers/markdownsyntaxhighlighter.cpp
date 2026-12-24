#include "markdownsyntaxhighlighter.h"

#include <QTextDocument>
#include <QTimer>
#include <algorithm>
#include <utility>

#include "utils/callouts.h"
#include "utils/notefrontmatter.h"
#include "utils/schema.h"

std::unique_ptr<MarkdownHighlighter> MarkdownSyntaxHighlighter::createScratchHighlighter(
    QTextDocument &document, HighlightingOptions options) {
    // The library's constructor initializes shared formats and appends shared rules.
    // Preserve the editor's settings while allowing defaults on first use.
    auto formats = std::exchange(_formats, {});
    auto rules = std::exchange(_highlightingRules, {});
    auto highlighter = std::make_unique<MarkdownHighlighter>(&document, options);
    if (!formats.isEmpty()) _formats.swap(formats);
    if (!rules.isEmpty()) _highlightingRules.swap(rules);
    return highlighter;
}

QVector<QTextLayout::FormatRange> MarkdownSyntaxHighlighter::markdownCodeFormats(
    const QString &source, HighlightingOptions options) {
    QTextDocument document;
    // Prevent the inline emphasis pass from treating escaped markers as delimiters.
    // Substitute only in the scratch document, keeping all source offsets unchanged.
    QString syntax = source;
    static const QRegularExpression escapes(QStringLiteral(R"(\\(?:\\|([*_])))"));
    auto matches = escapes.globalMatch(source);
    while (matches.hasNext()) {
        const auto match = matches.next();
        if (match.capturedStart(1) >= 0) syntax[match.capturedStart(1)] = QChar(0x2022);
    }
    document.setPlainText(syntax);
    auto highlighter = createScratchHighlighter(document, options);
    const auto inlineCode = _formats.value(InlineCodeBlock);
    const auto nestedCode = _formats.value(CodeBlock);
    const auto codeColor = _formats.value(CodeString).foreground();
    if (inlineCode.foreground().style() == Qt::NoBrush ||
        inlineCode.foreground() == nestedCode.foreground()) {
        // The usual fixed font alone cannot distinguish inline code inside a fixed-font block.
        _formats[InlineCodeBlock].setForeground(codeColor);
    }
    // Likewise, distinguish verbatim code from the surrounding Markdown source.
    _formats[CodeBlock].setForeground(codeColor);
    highlighter->rehighlight();
    _formats[InlineCodeBlock] = inlineCode;
    _formats[CodeBlock] = nestedCode;

    QVector<QTextLayout::FormatRange> result;
    for (auto block = document.firstBlock(); block.isValid(); block = block.next()) {
        const auto ranges = block.layout()->formats();
        for (auto range : ranges) {
            range.start += block.position();
            result.append(range);
        }
    }
    return result;
}

MarkdownSyntaxHighlighter::MarkdownSyntaxHighlighter(QTextDocument *document,
                                                     HighlightingOptions highlightingOptions)
    : MarkdownHighlighter(document, highlightingOptions) {
    if (document) {
        _contentsConnection = connect(document, &QTextDocument::contentsChange, this,
                                      [this](int position, int removed, int added) {
                                          if (removed || added) {
                                              queueFenceRefresh(position, added);
                                              queueCalloutRefresh();
                                          }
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

bool MarkdownSyntaxHighlighter::isMarkdownState(int state) {
    return state == Markdown || state == Markdown + tildeOffset;
}

void MarkdownSyntaxHighlighter::highlightBlock(const QString &text) {
    MarkdownHighlighter::highlightBlock(text);
    if (_markdownHighlightingEnabled) {
        highlightMarkdownCode(text);
        highlightReactCode(text);
        highlightCallout(text);
        highlightMath(text);
        if (isReactState(currentBlockState()) || isMarkdownState(currentBlockState()) ||
            isMarkdownState(previousBlockState()) || currentBlockState() == DisplayMath ||
            previousBlockState() == DisplayMath || text.contains(QLatin1Char('$')) ||
            text.contains(QLatin1String("[!"))) {
            highlightWhitespaceMarkers(text);
        }
    }
}

void MarkdownSyntaxHighlighter::highlightMarkdownCode(const QString &text) {
    const int previous = previousBlockState();
    const auto formatFence = [&]() {
        auto format = currentMaskedFormat();
        if (!isHidingForCurrentBlock())
            format.setFontPointSize(_formats[CodeBlock].fontPointSize());
        setFormat(0, text.size(), format);
    };

    if (isMarkdownState(previous)) {
        const int position = currentBlock().position();
        if (!_fence.opener.isValid() || _fence.opener.userState() != previous ||
            position < _fence.first || position > _fence.end) {
            cacheFence(findOpener(currentBlock().previous(), previous), previous);
        }
        if (CodeToHtmlConverter::closesFence(text, _fence.marker)) {
            setCurrentBlockState(previous == Markdown ? CodeBlockEnd : CodeBlockTildeEnd);
            formatFence();
            return;
        }

        setCurrentBlockState(previous);
        const auto &codeFormat = _formats[CodeBlock];
        setFormat(0, text.size(), codeFormat);
        const int start = position - _fence.first;
        const int end = start + text.size();
        auto range = std::lower_bound(
            _fence.markdownRanges.cbegin(), _fence.markdownRanges.cend(), start,
            [](const auto &token, int pos) { return token.start + token.length <= pos; });
        for (; range != _fence.markdownRanges.cend() && range->start < end; ++range) {
            auto format = codeFormat;
            // Keep the code block font and size even for headings or inline code.
            if (range->format.hasProperty(QTextFormat::ForegroundBrush)) {
                format.setForeground(range->format.foreground());
            }
            if (range->format.hasProperty(QTextFormat::BackgroundBrush)) {
                format.setBackground(range->format.background());
            }
            if (range->format.fontWeight() >= QFont::Bold) format.setFontWeight(QFont::Bold);
            if (range->format.fontItalic()) format.setFontItalic(true);
            if (range->format.fontUnderline()) format.setFontUnderline(true);
            if (range->format.fontStrikeOut()) format.setFontStrikeOut(true);
            setFormat(range->start - start, range->length, format);
        }
        return;
    }

    if (isCodeBlock(previous) || previous == Comment || previous == FrontmatterBlock) return;
    const auto marker = CodeToHtmlConverter::fenceMarker(text);
    if (marker.isEmpty()) return;
    const auto info = text.mid(text.indexOf(marker) + marker.size());
    const bool tilde = marker.at(0) == QLatin1Char('~');
    if ((!tilde && info.contains(QLatin1Char('`'))) ||
        !CodeToHtmlConverter::isMarkdownLanguage(CodeToHtmlConverter::fenceLanguage(info))) {
        return;
    }

    setCurrentBlockState(Markdown + (tilde ? tildeOffset : 0));
    formatFence();
    _fence = {};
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
    const int start = opener.position() + opener.length();
    if (isMarkdownState(state)) {
        const auto openingLine = opener.text();
        const auto marker = CodeToHtmlConverter::fenceMarker(openingLine);
        const int indent = openingLine.indexOf(marker);
        QString source;
        QVector<int> lineStarts;
        QVector<int> removedSpaces;
        auto block = opener.next();
        for (; block.isValid() && !CodeToHtmlConverter::closesFence(block.text(), marker);
             block = block.next()) {
            const auto line = block.text();
            int removed = 0;
            while (removed < indent && removed < line.size() &&
                   line.at(removed) == QLatin1Char(' ')) {
                ++removed;
            }
            lineStarts.append(source.size());
            removedSpaces.append(block.position() - start - source.size() + removed);
            source += line.mid(removed);
            source += QLatin1Char('\n');
        }
        auto ranges = markdownCodeFormats(source, _highlightingOptions);
        int line = 0;
        for (auto &range : ranges) {
            while (line + 1 < lineStarts.size() && range.start >= lineStarts.at(line + 1)) ++line;
            range.start += removedSpaces.at(line);
        }
        const int end = block.isValid() ? block.position() : document()->characterCount();
        _fence = {opener, start, end, {}, marker, std::move(ranges)};
        return;
    }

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
    _fence = {opener, start, start + int(code.size()), converter.reactHighlights(code), {}, {}};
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
        if (isReactState(state) || isMarkdownState(state)) {
            const auto opener = findOpener(block, state);
            if (!_pendingFences.contains(opener)) _pendingFences.append(opener);
            while (block != last && block.next().userState() == state) block = block.next();
        }
        if (block == last) break;
    }
    if (schedule && !_pendingFences.isEmpty()) {
        // A closing tag or Markdown delimiter can change how earlier lines are parsed.
        // Qt normally rehighlights only edited lines and later blocks whose state changed.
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
        if (!isReactState(state) && !isMarkdownState(state)) continue;
        int closing = -1;
        if (isMarkdownState(state)) {
            cacheFence(opener, state);
            closing = _fence.end;
        }
        for (auto block = opener.next();
             block.isValid() && (block.userState() == state || block.position() <= closing);
             block = block.next()) {
            rehighlightBlock(block);
        }
    }
}

void MarkdownSyntaxHighlighter::setCalloutFormats(const QString &schemaKey) {
    const auto *schema = Utils::Schema::schemaSettings;
    const auto setCalloutFormat = [&](int key, int schemaIndex) {
        QTextCharFormat format;
        schema->setFormatStyle(BlockQuote, format, schemaKey);
        format.setForeground(schema->getForegroundColor(schemaIndex, schemaKey));
        format.setFontWeight(QFont::Bold);
        setTextFormat(static_cast<HighlighterState>(key), std::move(format));
    };
    setCalloutFormat(CalloutNote, Utils::Schema::CalloutNotePresetIndex);
    setCalloutFormat(CalloutTip, Utils::Schema::CalloutTipPresetIndex);
    setCalloutFormat(CalloutWarning, Utils::Schema::CalloutWarningPresetIndex);
}

void MarkdownSyntaxHighlighter::highlightCallout(const QString &text) {
    const auto block = currentBlock();
    _highlightedCallouts.erase(
        std::remove_if(_highlightedCallouts.begin(), _highlightedCallouts.end(),
                       [&block](const CalloutHeader &header) { return header.block == block; }),
        _highlightedCallouts.end());
    if (!text.contains(QLatin1String("[!"))) return;

    _hasCalloutSyntax = true;
    if (_calloutRevision != document()->revision()) findCalloutHeaders();
    for (const auto &header : std::as_const(_calloutHeaders)) {
        if (header.block != block) continue;
        setFormat(header.start, header.length,
                  _formats.value(static_cast<HighlighterState>(header.format)));
        _highlightedCallouts.append(header);
    }
}

void MarkdownSyntaxHighlighter::findCalloutHeaders() {
    // Whether a line starts a callout depends on the lines around it, like code fences.
    const auto text = document()->toPlainText();
    const int bodyStart = Utils::NoteFrontMatter::bodyStart(text);
    _calloutRevision = document()->revision();
    _hasCalloutSyntax = text.contains(QLatin1String("[!"));
    _calloutHeaders.clear();
    const auto callouts = Utils::Callouts::find(text.mid(bodyStart));
    for (const auto &callout : callouts) {
        const int position = bodyStart + callout.start;
        const auto block = document()->findBlock(position);
        const int format = callout.type == QLatin1String("tip")       ? CalloutTip
                           : callout.type == QLatin1String("warning") ? CalloutWarning
                                                                      : CalloutNote;
        _calloutHeaders.append({block, format, position - block.position(), callout.length});
    }
}

void MarkdownSyntaxHighlighter::queueCalloutRefresh() {
    if (!_hasCalloutSyntax || _calloutRefreshPending) return;
    _calloutRefreshPending = true;
    QTimer::singleShot(0, this, &MarkdownSyntaxHighlighter::refreshCallouts);
}

void MarkdownSyntaxHighlighter::refreshCallouts() {
    _calloutRefreshPending = false;
    if (!_markdownHighlightingEnabled) return;
    findCalloutHeaders();
    // Rehighlight only the lines that became or no longer are a callout header.
    QVector<QTextBlock> blocks;
    const auto addChanged = [&blocks](const auto &headers, const auto &others) {
        for (const auto &header : headers) {
            if (header.block.isValid() && !others.contains(header)) blocks.append(header.block);
        }
    };
    addChanged(_highlightedCallouts, _calloutHeaders);
    addChanged(_calloutHeaders, _highlightedCallouts);
    for (const auto &block : std::as_const(blocks)) rehighlightBlock(block);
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
