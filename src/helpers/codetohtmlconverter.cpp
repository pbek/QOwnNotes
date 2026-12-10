#include "codetohtmlconverter.h"

#include <QDebug>
#include <QStringBuilder>
#include <QtCore/QRegularExpression>
#include <algorithm>
#include <utility>

#include "libraries/qmarkdowntextedit/qownlanguagedata.h"
#include "markdownsyntaxhighlighter.h"

QHash<QString, CodeToHtmlConverter::Lang> CodeToHtmlConverter::_langStringToEnum;

// Send the same tokens to the preview renderer or to the editor as source ranges.
struct CodeToHtmlConverter::Output {
    explicit Output(QString *target = nullptr) : html(target) {}

    QString *html;
    QVector<HighlightRange> ranges;

    void plain(QChar c) {
        if (html) *html += escape(c);
    }

    void plain(StringView input, int start, int length) {
        if (html) *html += escapeString(input.mid(start, length));
    }

    void token(StringView input, int start, int length, Format format) {
        if (html) {
            *html += setFormat(input.mid(start, length), format);
        } else if (length > 0) {
            ranges.append({start, length, format});
        }
    }

    qsizetype size() const { return html ? html->size() : ranges.size(); }

    void truncate(qsizetype size) {
        if (html) {
            html->truncate(size);
        } else {
            ranges.resize(size);
        }
    }
};

CodeToHtmlConverter::CodeToHtmlConverter(const QString &lang) Q_DECL_NOTHROW {
    if (_langStringToEnum.isEmpty()) initCodeLangs();

    _currentLang = _langStringToEnum.value(fenceLanguage(lang));
    qDebug() << "Code block of lang detected:" << lang << _currentLang;
}

QString CodeToHtmlConverter::fenceLanguage(QString info) {
    info = info.trimmed().toLower();
    const bool hasAttributes = info.startsWith(QLatin1String("{."));
    if (hasAttributes) info.remove(0, 2);
    const auto end = std::find_if(info.cbegin(), info.cend(), [hasAttributes](QChar c) {
        return c.isSpace() || (hasAttributes && c == QLatin1Char('}'));
    });
    return info.left(end - info.cbegin());
}

bool CodeToHtmlConverter::isMarkdownLanguage(const QString &language) {
    return language == QLatin1String("markdown") || language == QLatin1String("md");
}

QString CodeToHtmlConverter::fenceMarker(const QString &line) {
    int start = 0;
    while (start < line.size() && start < 4 && line.at(start) == QLatin1Char(' ')) ++start;
    if (start == 4 || start == line.size()) return {};
    const QChar marker = line.at(start);
    if (marker != QLatin1Char('`') && marker != QLatin1Char('~')) return {};

    int end = start;
    while (end < line.size() && line.at(end) == marker) ++end;
    return end - start >= 3 ? line.mid(start, end - start) : QString();
}

bool CodeToHtmlConverter::closesFence(const QString &line, const QString &marker) {
    const QString closing = fenceMarker(line);
    if (marker.isEmpty() || !closing.startsWith(marker)) return false;
    for (int i = line.indexOf(closing) + closing.size(); i < line.size(); ++i) {
        const QChar ch = line.at(i);
        if (ch != QLatin1Char(' ') && ch != QLatin1Char('\t') &&
            !(ch == QLatin1Char('\r') && i + 1 == line.size())) {
            return false;
        }
    }
    return true;
}

void CodeToHtmlConverter::initCodeLangs() Q_DECL_NOTHROW {
    if (!_langStringToEnum.isEmpty()) return;
    _langStringToEnum = QHash<QString, CodeToHtmlConverter::Lang>{
        {QStringLiteral("bash"), CodeToHtmlConverter::CodeBash},
        {QStringLiteral("zsh"), CodeToHtmlConverter::CodeBash},
        {QStringLiteral("c"), CodeToHtmlConverter::CodeC},
        {QStringLiteral("h"), CodeToHtmlConverter::CodeC},
        {QStringLiteral("console"), CodeToHtmlConverter::CodeConsole},
        {QStringLiteral("terminal"), CodeToHtmlConverter::CodeConsole},
        {QStringLiteral("shell"), CodeToHtmlConverter::CodeBash},
        {QStringLiteral("cpp"), CodeToHtmlConverter::CodeCpp},
        {QStringLiteral("cc"), CodeToHtmlConverter::CodeCpp},
        {QStringLiteral("cxx"), CodeToHtmlConverter::CodeCpp},
        {QStringLiteral("c++"), CodeToHtmlConverter::CodeCpp},
        {QStringLiteral("hpp"), CodeToHtmlConverter::CodeCpp},
        {QStringLiteral("hxx"), CodeToHtmlConverter::CodeCpp},
        {QStringLiteral("c#"), CodeToHtmlConverter::CodeCSharp},
        {QStringLiteral("cs"), CodeToHtmlConverter::CodeCSharp},
        {QStringLiteral("cmake"), CodeToHtmlConverter::CodeCMake},
        {QStringLiteral("csharp"), CodeToHtmlConverter::CodeCSharp},
        {QStringLiteral("css"), CodeToHtmlConverter::CodeCSS},
        {QStringLiteral("go"), CodeToHtmlConverter::CodeGo},
        {QStringLiteral("golang"), CodeToHtmlConverter::CodeGo},
        {QStringLiteral("html"), CodeToHtmlConverter::CodeXML},
        {QStringLiteral("xhtml"), CodeToHtmlConverter::CodeXML},
        {QStringLiteral("svg"), CodeToHtmlConverter::CodeXML},
        {QStringLiteral("ini"), CodeToHtmlConverter::CodeINI},
        {QStringLiteral("cfg"), CodeToHtmlConverter::CodeINI},
        {QStringLiteral("java"), CodeToHtmlConverter::CodeJava},
        {QStringLiteral("javascript"), CodeToHtmlConverter::CodeJs},
        {QStringLiteral("js"), CodeToHtmlConverter::CodeJs},
        {QStringLiteral("jsx"), CodeToHtmlConverter::CodeJsx},
        {QStringLiteral("node"), CodeToHtmlConverter::CodeJs},
        {QStringLiteral("react"), CodeToHtmlConverter::CodeJsx},
        {QStringLiteral("json"), CodeToHtmlConverter::CodeJSON},
        {QStringLiteral("jsonc"), CodeToHtmlConverter::CodeJSON},
        {QStringLiteral("make"), CodeToHtmlConverter::CodeMake},
        {QStringLiteral("makefile"), CodeToHtmlConverter::CodeMake},
        {QLatin1String("nix"), CodeToHtmlConverter::CodeNix},
        {QStringLiteral("php"), CodeToHtmlConverter::CodePHP},
        {QStringLiteral("py"), CodeToHtmlConverter::CodePython},
        {QStringLiteral("python"), CodeToHtmlConverter::CodePython},
        {QStringLiteral("python3"), CodeToHtmlConverter::CodePython},
        {QStringLiteral("qml"), CodeToHtmlConverter::CodeQML},
        {QStringLiteral("r"), CodeToHtmlConverter::CodeR},
        {QStringLiteral("rust"), CodeToHtmlConverter::CodeRust},
        {QStringLiteral("rs"), CodeToHtmlConverter::CodeRust},
        {QStringLiteral("sh"), CodeToHtmlConverter::CodeBash},
        {QStringLiteral("shell-session"), CodeToHtmlConverter::CodeConsole},
        {QStringLiteral("sql"), CodeToHtmlConverter::CodeSQL},
        {QStringLiteral("ts"), CodeToHtmlConverter::CodeTypeScript},
        {QStringLiteral("tsx"), CodeToHtmlConverter::CodeTsx},
        {QStringLiteral("typescript"), CodeToHtmlConverter::CodeTypeScript},
        {QStringLiteral("v"), CodeToHtmlConverter::CodeV},
        {QStringLiteral("vex"), CodeToHtmlConverter::CodeVex},
        {QStringLiteral("xml"), CodeToHtmlConverter::CodeXML},
        {QStringLiteral("yml"), CodeToHtmlConverter::CodeYAML},
        {QStringLiteral("yaml"), CodeToHtmlConverter::CodeYAML},
        {QStringLiteral("forth"), CodeToHtmlConverter::CodeForth},
        {QStringLiteral("systemverilog"), CodeToHtmlConverter::CodeSystemVerilog},
        {QStringLiteral("sv"), CodeToHtmlConverter::CodeSystemVerilog},
        {QStringLiteral("gdscript"), CodeToHtmlConverter::CodeGDScript},
        {QStringLiteral("markdown"), CodeToHtmlConverter::CodeMarkdown},
        {QStringLiteral("md"), CodeToHtmlConverter::CodeMarkdown}};
}

QString CodeToHtmlConverter::process(const QString &input) const {
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 2)
    qDebug() << "Going to highlight input:" << StringView(input).mid(0, 12)
             << ", with lang:" << _currentLang;
    return process(StringView(input));
#else
    qDebug() << "Going to highlight input:" << StringView(&input).mid(0, 12)
             << ", with lang:" << _currentLang;
    return process(StringView(&input));
#endif
}

QString CodeToHtmlConverter::process(StringView input) const {
    if (input.isEmpty()) {
        return QLatin1String("");
    }

    CodeData data;
    auto &types = data.types;
    auto &keywords = data.keywords;
    auto &builtin = data.builtin;
    auto &literals = data.literals;
    auto &others = data.others;

    QChar comment;
    QString output = QLatin1String("");

    switch (_currentLang) {
        case CodeCpp:
            loadCppData(types, keywords, builtin, literals, others);
            break;
        case CodeJs:
        case CodeJsx:
            loadJSData(types, keywords, builtin, literals, others);
            break;
        case CodeC:
            loadCppData(types, keywords, builtin, literals, others);
            break;
        case CodeBash:
            loadShellData(types, keywords, builtin, literals, others);
            comment = QLatin1Char('#');
            break;
        case CodeConsole:
            return consoleHighlighter(input);
        case CodePHP:
            loadPHPData(types, keywords, builtin, literals, others);
            break;
        case CodeQML:
            loadQMLData(types, keywords, builtin, literals, others);
            break;
        case CodePython:
            loadPythonData(types, keywords, builtin, literals, others);
            comment = QLatin1Char('#');
            break;
        case CodeR:
            loadRData(types, keywords, builtin, literals, others);
            comment = QLatin1Char('#');
            break;
        case CodeRust:
            loadRustData(types, keywords, builtin, literals, others);
            break;
        case CodeJava:
            loadJavaData(types, keywords, builtin, literals, others);
            break;
        case CodeCSharp:
            loadCSharpData(types, keywords, builtin, literals, others);
            break;
        case CodeGo:
            loadGoData(types, keywords, builtin, literals, others);
            break;
        case CodeV:
            loadVData(types, keywords, builtin, literals, others);
            break;
        case CodeVex:
            loadVEXData(types, keywords, builtin, literals, others);
            break;
        case CodeSQL:
            loadSQLData(types, keywords, builtin, literals, others);
            break;
        case CodeJSON:
            loadJSONData(types, keywords, builtin, literals, others);
            break;
        case CodeXML:
            return xmlHighlighter(input);
        case CodeCSS:
            loadCSSData(types, keywords, builtin, literals, others);
            return cssHighlighter(input, types, keywords);
        case CodeTypeScript:
        case CodeTsx:
            loadTypescriptData(types, keywords, builtin, literals, others);
            break;
        case CodeYAML:
            return ymlHighlighter(input);
        case CodeMarkdown:
            return markdownHighlighter(input.toString());
        case CodeINI:
            return iniHighlighter(input);
        case CodeMake:
            loadMakeData(types, keywords, builtin, literals, others);
            comment = QLatin1Char('#');
            break;
        case CodeNix:
            loadNixData(types, keywords, builtin, literals, others);
            comment = QLatin1Char('#');
            break;
        case CodeCMake:
            loadCMakeData(types, keywords, builtin, literals, others);
            comment = QLatin1Char('#');
            break;
        case CodeForth:
            loadForthData(types, keywords, builtin, literals, others);
            comment = QLatin1Char('\\');
            break;
        case CodeSystemVerilog:
            loadSystemVerilogData(types, keywords, builtin, literals, others);
            break;
        case CodeGDScript:
            loadGDScriptData(types, keywords, builtin, literals, others);
            comment = QLatin1Char('#');
            break;
        default:
            output += escapeString(input);
            return output;
    }

    output.reserve(input.size() + 100);
    // Bound speculative work when malformed JSX falls back to plain JavaScript or TypeScript.
    qint64 jsxBudget = qint64(input.size()) * 4;
    Output sink(&output);
    highlightCode(input, sink, data, comment, jsxBudget);
    output.squeeze();
    return output;
}

QString CodeToHtmlConverter::markdownHighlighter(QString input, int fenceIndent, bool underline) {
    input.replace(QLatin1String("\r\n"), QLatin1String("\n"));
    input.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    if (fenceIndent > 0) {
        const QRegularExpression indent(QStringLiteral("^ {1,%1}").arg(fenceIndent),
                                        QRegularExpression::MultilineOption);
        input.remove(indent);
    }
    const auto ranges = MarkdownSyntaxHighlighter::markdownCodeFormats(
        input, underline ? MarkdownHighlighter::Underline : MarkdownHighlighter::None);

    QString html;
    int offset = 0;
    for (const auto &range : ranges) {
        const auto &format = range.format;
        QString style;
        if (format.foreground().style() == Qt::SolidPattern) {
            style += QStringLiteral("color:%1;").arg(format.foreground().color().name());
        }
        if (format.background().style() == Qt::SolidPattern && format.background().isOpaque()) {
            style += QStringLiteral("background-color:%1;").arg(format.background().color().name());
        }
        if (format.fontWeight() >= QFont::Bold) style += QStringLiteral("font-weight:bold;");
        if (format.fontItalic()) style += QStringLiteral("font-style:italic;");
        if (format.fontStrikeOut() || format.fontUnderline()) {
            style += QStringLiteral("text-decoration:");
            if (format.fontUnderline()) style += QStringLiteral(" underline");
            if (format.fontStrikeOut()) style += QStringLiteral(" line-through");
            style += QLatin1Char(';');
        }
        if (style.isEmpty()) continue;
        html += escapeString(input.mid(offset, range.start - offset));
        html += QStringLiteral("<span style=\"%1\">").arg(style);
        html += escapeString(input.mid(range.start, range.length));
        html += QStringLiteral("</span>");
        offset = range.start + range.length;
    }
    html += escapeString(input.mid(offset));
    if (fenceIndent > 0) {
        // MD4C removes this indentation again when it renders the fenced block.
        static const QRegularExpression lineStart(QStringLiteral("^(?=.)"),
                                                  QRegularExpression::MultilineOption);
        html.replace(lineStart, QString(fenceIndent, QLatin1Char(' ')));
    }
    return html;
}

QVector<CodeToHtmlConverter::HighlightRange> CodeToHtmlConverter::reactHighlights(
    const QString &input) const {
    CodeData data;
    if (_currentLang == CodeJsx) {
        loadJSData(data.types, data.keywords, data.builtin, data.literals, data.others);
    } else if (_currentLang == CodeTsx) {
        loadTypescriptData(data.types, data.keywords, data.builtin, data.literals, data.others);
    } else {
        return {};
    }
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 2)
    const QStringView view(input);
#else
    const QStringRef view(&input);
#endif
    Output sink;
    qint64 jsxBudget = qint64(input.size()) * 4;
    highlightCode(view, sink, data, QChar(), jsxBudget);
    return std::move(sink.ranges);
}

int CodeToHtmlConverter::highlightCode(StringView input, Output &output, const CodeData &data,
                                       QChar comment, qint64 &jsxBudget, int start,
                                       int jsxDepth) const {
    const bool jsx = _currentLang == CodeJsx || _currentLang == CodeTsx;
    const auto textLen = input.length();
    int braces = 0;
    for (int i = start; i < textLen; ++i) {
        if (jsxDepth > 0 && --jsxBudget < 0) return -1;
        const int tokenStart = i;
        const QChar c = input.at(i);
        if (jsxDepth > 0 && c == QLatin1Char('}') && braces == 0) {
            return i;
        }
        if (jsxDepth > 0) {
            if (c == QLatin1Char('{')) ++braces;
            if (c == QLatin1Char('}')) --braces;
        }
        if (jsx && c == QLatin1Char('<') && jsxBudget > 0) {
            const auto outputSize = output.size();
            const int end = highlightJsxElement(input, output, data, jsxBudget, i, jsxDepth + 1);
            if (end != -1) {
                i = end - 1;
                continue;
            }
            output.truncate(outputSize);
            output.plain(c);
        } else if (c == QLatin1Char('\'') || c == QLatin1Char('"') ||
                   (jsx && c == QLatin1Char('`'))) {
            if (_currentLang == CodeRust && c == QLatin1Char('\'')) {
                const int end = rustLifetimeEnd(input.data(), textLen, i);
                if (end != i) {
                    output.plain(input, i, end - i);
                    i = end - 1;
                    continue;
                }
            }
            i = highlightStringLiterals(input, c, output, i);
        } else if (c.isDigit()) {
            i = highlightNumericLit(input, output, i);
        } else if (comment.isNull() && c == QLatin1Char('/') && i + 1 < textLen) {
            if (input.at(i + 1) == QLatin1Char('/')) {
                i = highlightComment(input, output, i);
            } else if (input.at(i + 1) == QLatin1Char('*')) {
                i = highlightComment(input, output, i, false);
            } else {
                output.plain(c);
            }
        } else if (c == comment) {
            i = highlightComment(input, output, i);
        } else if (c.isLetter()) {
            const int startWord = i;
            i = highlightWord(startWord, data.types, input, output, Format::Type);
            if (i == startWord) i = highlightWord(i, data.keywords, input, output, Format::Keyword);
            if (i == startWord) i = highlightWord(i, data.literals, input, output, Format::Literal);
            if (i == startWord) i = highlightWord(i, data.builtin, input, output, Format::Builtin);
            if (i == startWord) i = highlightWord(i, data.others, input, output, Format::Other);
            if (i == startWord) {
                while (i < textLen && input.at(i).isLetter()) ++i;
                output.plain(input, startWord, i - startWord);
            }
            --i;
        } else {
            output.plain(c);
        }
        if (jsxDepth > 0) jsxBudget -= i - tokenStart;
    }
    return textLen;
}

int CodeToHtmlConverter::highlightJsxElement(StringView input, Output &output, const CodeData &data,
                                             qint64 &budget, int start, int depth) const {
    // Bound recursion for nested elements and elements inside expressions.
    if (depth > 32 || --budget < 0) return -1;

    const auto size = input.size();
    int i = start + 1;
    const auto at = [&]() { return i < size ? input.at(i) : QChar(); };
    const auto isNameStart = [](QChar c) {
        return c.isLetter() || c == QLatin1Char('_') || c == QLatin1Char('$');
    };
    const auto scanName = [&]() {
        ++i;
        while (isNameStart(at()) || at().isDigit() || at() == QLatin1Char('-') ||
               at() == QLatin1Char('.') || at() == QLatin1Char(':')) {
            ++i;
        }
    };
    const auto skipSpace = [&]() {
        const int begin = i;
        while (at().isSpace()) ++i;
        output.plain(input, begin, i - begin);
    };

    const bool fragment = at() == QLatin1Char('>');
    if (!fragment && !isNameStart(at())) return -1;
    output.plain(input, start, 1);
    const int nameStart = i;
    if (!fragment) scanName();
    const int nameLength = i - nameStart;
    if (!fragment) {
        output.token(input, nameStart, nameLength, Format::Builtin);
        for (;;) {
            if (--budget < 0) return -1;
            const int beforeSpace = i;
            skipSpace();
            if (at() == QLatin1Char('>')) break;
            if (input.mid(i, 2) == QLatin1String("/>")) {
                output.plain(input, i, 2);
                return i + 2;
            }
            if (at() == QLatin1Char('{')) {
                i = highlightJsxExpression(input, output, data, budget, i, depth);
                if (i == -1) return -1;
                continue;
            }
            if (i == beforeSpace || !isNameStart(at())) return -1;
            const int attrStart = i;
            scanName();
            output.token(input, attrStart, i - attrStart, Format::Other);
            const int afterName = i;
            while (at().isSpace()) ++i;
            const QChar delimiter = at();
            i = afterName;
            if (delimiter != QLatin1Char('=')) continue;
            skipSpace();
            output.plain(at());
            ++i;
            skipSpace();
            if (at() == QLatin1Char('\'') || at() == QLatin1Char('"')) {
                const int end = input.indexOf(at(), i + 1);
                if (end == -1) return -1;
                output.token(input, i, end + 1 - i, Format::String);
                i = end + 1;
            } else if (at() == QLatin1Char('{')) {
                i = highlightJsxExpression(input, output, data, budget, i, depth);
                if (i == -1) return -1;
            } else {
                return -1;
            }
        }
    }
    output.plain(at());
    ++i;

    // Require a matching closing tag before committing to JSX. TypeScript generics
    // and less-than comparisons can also look like opening tags.
    const QString close = QStringLiteral("</") + input.mid(nameStart, nameLength).toString();
    while (i < size) {
        if (--budget < 0) return -1;
        if (at() == QLatin1Char('<')) {
            if (input.mid(i, close.size()) == close) {
                const int endName = i + close.size();
                if (endName < size &&
                    (input.at(endName) == QLatin1Char('>') || input.at(endName).isSpace())) {
                    output.plain(input, i, 2);
                    if (!fragment) output.token(input, i + 2, nameLength, Format::Builtin);
                    i = endName;
                    skipSpace();
                    if (at() != QLatin1Char('>')) return -1;
                    output.plain(at());
                    return i + 1;
                }
            }
            i = highlightJsxElement(input, output, data, budget, i, depth + 1);
            if (i == -1) return -1;
        } else if (at() == QLatin1Char('{')) {
            i = highlightJsxExpression(input, output, data, budget, i, depth);
            if (i == -1) return -1;
        } else {
            output.plain(input.at(i++));
        }
    }
    return -1;
}

int CodeToHtmlConverter::highlightJsxExpression(StringView input, Output &output,
                                                const CodeData &data, qint64 &budget, int start,
                                                int depth) const {
    output.plain(input.at(start));
    const int end = highlightCode(input, output, data, QChar(), budget, start + 1, depth);
    if (end == -1 || end == input.size()) return -1;
    output.plain(input.at(end));
    return end + 1;
}

int CodeToHtmlConverter::highlightNumericLit(StringView input, Output &output, int i) const {
    bool isPreAllowed = false;
    if (i == 0)
        isPreAllowed = true;
    else {
        // these values are allowed before a number
        switch (input.at(i - 1).toLatin1()) {
            case '\n':
            case '[':
            case '(':
            case '{':
            case ' ':
            case ',':
            case '=':
            case '+':
            case '-':
            case '*':
            case '/':
            case '%':
            case '<':
            case '>':
                isPreAllowed = true;
                break;
            case ':':
                if (_currentLang == CodeCSS) {
                    isPreAllowed = true;
                }
                break;
        }
    }

    if (!isPreAllowed) {
        output.plain(input.at(i));
        return i;
    }

    int start = i;

    if ((i + 1) >= input.length()) {
        output.token(input, i, 1, Format::Literal);
        return ++i;
    }

    ++i;

    // hex numbers highlighting (only if there's a preceding zero)
    if (input.at(i) == QLatin1Char('x') && input.at(i - 1) == QLatin1Char('0')) ++i;

    // unroll till we find a non number
    while (i < input.length()) {
        if (!input.at(i).isNumber() && input.at(i) != QLatin1Char('.')) break;
        ++i;
    }

    // decrement to go back to the last number in sequence
    i--;

    bool isPostAllowed = false;
    if (i + 1 == input.length())
        isPostAllowed = true;
    else {
        // these values are allowed after a number
        switch (input.at(i + 1).toLatin1()) {
            case '\n':
            case ']':
            case ')':
            case '}':
            case ' ':
            case ',':
            case '=':
            case '+':
            case '-':
            case '*':
            case '/':
            case '%':
            case '>':
            case '<':
            case ';':
                isPostAllowed = true;
                break;
            case 'p':
                if (_currentLang == CodeCSS && input.at(i + 2) == QLatin1Char('x'))
                    if ((i + 3 < input.length()) && (input.at(i + 3) == QLatin1Char(';') ||
                                                     input.at(i + 3) == QLatin1Char('\n')))
                        isPostAllowed = true;
                break;
            case 'e':
                if (_currentLang == CodeCSS && input.at(i + 2) == QLatin1Char('m'))
                    if ((i + 3 < input.length()) && (input.at(i + 3) == QLatin1Char(';') ||
                                                     input.at(i + 3) == QLatin1Char('\n')))
                        isPostAllowed = true;
                break;
            // for 100u, 1.0F
            case 'u':
            case 'l':
            case 'f':
            case 'U':
            case 'L':
            case 'F':
                isPostAllowed = true;
                ++i;
                break;
        }
    }
    if (isPostAllowed) {
        const int end = ++i;
        output.token(input, start, end - start, Format::Literal);
        return --i;
    }
    // this is not a number, add this to the output but no formatting
    // no escaping necessary as we know these are only numbers
    else {
        // inc to capture full number
        ++i;
        output.plain(input, start, i - start);
        // decrement, so that the current index can be used in the main loop.
        // otherwise it will be skipped. We can add it to output right here
        // but in some cases like px or em after a number 100px, p will be added
        // to output but the main loop will not be able to get px highlighted
        // properly
        return --i;
    }
}

int CodeToHtmlConverter::highlightStringLiterals(StringView input, QChar strType, Output &output,
                                                 int i) {
    int start = i;
    ++i;

    while (i < input.length()) {
        // look for string end
        // make sure it's not an escape seq
        if (input.at(i) == strType && input.at(i - 1) != '\\') {
            ++i;
            break;
        }
        // look for escape sequence
        if (input.at(i) == '\\' && (i + 1) < input.length()) {
            int len = 0;
            switch (input.at(i + 1).toLatin1()) {
                case 'a':
                case 'b':
                case 'e':
                case 'f':
                case 'n':
                case 'r':
                case 't':
                case 'v':
                case '\'':
                case '"':
                case '\\':
                case '\?':
                    // 2 because we have to highlight \ as well as the following
                    // char
                    len = 2;
                    break;
                // octal esc sequence \123
                case '0':
                case '1':
                case '2':
                case '3':
                case '4':
                case '5':
                case '6':
                case '7': {
                    if (i + 4 <= input.length()) {
                        const bool isCurrentOctal = (isOctal(input.at(i + 2).toLatin1()) &&
                                                     isOctal(input.at(i + 3).toLatin1()))
                                                        ? true
                                                        : false;
                        if (!isCurrentOctal) break;
                        len = isCurrentOctal ? 4 : 0;
                    }
                    break;
                }
                // hex numbers \xFA
                case 'x': {
                    if (i + 3 <= input.length()) {
                        const bool isCurrentHex =
                            (isHex(input.at(i + 2).toLatin1()) && isHex(input.at(i + 3).toLatin1()))
                                ? true
                                : false;
                        if (!isCurrentHex) break;
                        len = isCurrentHex ? 4 : 0;
                    }
                    break;
                }
                // TODO: implement unicode code point escaping
                default:
                    break;
            }

            // if len is zero, that means this wasn't an esc seq
            // increment i so that we skip this backslash
            if (len == 0) {
                ++i;
                continue;
            }

            // first highlight everything till this point as string
            output.token(input, start, i - start, Format::String);
            // then highlight the escape sequence
            output.token(input, i, len, Format::Literal);
            i += len;
            // set start to current pos
            start = i;
            continue;
        }
        ++i;
    }

    if (!input.isEmpty() && i >= input.length() &&
        input.at(input.length() - 1) == QLatin1Char('\n')) {
        // move one position backwards, we want to insert </span> so
        // that it's like </span>\n and not \n</span> i.e., new line
        // should be after
        i--;
    }
    output.token(input, start, i - start, Format::String);

    // decrement i, this ensures that
    // - if current pos wasn't a string we are back to the string start char
    // - if it was a string, we will be at string end char thus not skipping the next character in
    // the next loop iteration
    --i;

    return i;
}

int CodeToHtmlConverter::highlightComment(StringView input, Output &output, int i,
                                          bool isSingleLine) {
    int endPos;
    if (isSingleLine) {
        endPos = input.indexOf(QLatin1Char('\n'), i);
    } else {
        endPos = input.indexOf(QLatin1String("*/"), i + 2);
        if (endPos >= 0) endPos += 2;
    }
    if (endPos == -1) {
        endPos = input.size();
        if (input.at(endPos - 1) == QLatin1Char('\n')) --endPos;
    }
    output.token(input, i, endPos - i, Format::Comment);
    return endPos - 1;
}

int CodeToHtmlConverter::highlightWord(int i, const LangData &data, StringView input,
                                       Output &output, CodeToHtmlConverter::Format f) {
    if (data.isEmpty()) return i;
    // check if we are at the beginning OR if this is the start of a word
    // AND the current char is present in the data structure
    if (i == 0 || (!input.at(i - 1).isLetterOrNumber() && input.at(i - 1) != QLatin1Char('_'))) {
        const auto wordList = data.values(input.at(i).toLatin1());
        for (const auto &word : wordList) {
            if (word == input.mid(i, word.size())) {
                // check if we are at the end of text OR if we have a complete
                // word
                if (i + word.size() == input.length() ||
                    !input.at(i + word.size()).isLetterOrNumber()) {
                    output.token(input, i, word.size(), f);
                    i += word.size();
                }
            }
        }
    }
    return i;
}

QString CodeToHtmlConverter::xmlHighlighter(StringView input) const {
    if (input.isEmpty()) return QLatin1String("");
    const auto textLen = input.length();
    QString output = QLatin1String("");

    for (int i = 0; i < textLen; ++i) {
        if (input.at(i) == QLatin1Char('<') && (i + 1 < textLen) &&
            input.at(i + 1) != QLatin1Char('!')) {
            const int found = input.indexOf(QLatin1Char('>'), i);
            if (found > 0) {
                // Escape the opening '<'
                output += escape(input.at(i));
                ++i;
                if (input.at(i) == QLatin1Char('/')) {
                    output += escape(input.at(i));
                    ++i;
                }

                StringView tag = input.mid(i, found - i);

                static const QRegularExpression re(R"(([a-zA-Z0-9]+(\s*=\s*"[^"]*")?))");
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
                // Qt 6.5+: use globalMatchView with StringView
                QRegularExpressionMatchIterator matchIt = re.globalMatchView(tag);
#else
                // Qt 5.x and Qt 6.0-6.4: use globalMatch with QString
                QRegularExpressionMatchIterator matchIt = re.globalMatch(TO_QSTRING(tag));
#endif

                // Track position within the tag to preserve characters
                // between regex matches (e.g. '?' in '<?xml ... ?>')
                int lastMatchEnd = 0;
                while (matchIt.hasNext()) {
                    QRegularExpressionMatch match = matchIt.next();
                    int matchStart = match.capturedStart(0);
                    QString captured = match.captured(0);

                    // Escape any characters between the previous match
                    // and this one (e.g. '?' before 'xml' in '<?xml')
                    for (int j = lastMatchEnd; j < matchStart; ++j) {
                        output += escape(tag.at(j));
                    }
                    lastMatchEnd = matchStart + match.capturedLength(0);

                    if (!captured.contains(QLatin1Char('='))) {
                        output += setFormat(captured, Format::Builtin);
                    } else {
                        int eqPos = captured.indexOf(QLatin1Char('='));
                        output += setFormat(captured.left(eqPos), Format::Builtin) + "=" +
                                  setFormat(captured.mid(eqPos + 1, captured.length() - eqPos - 1),
                                            Format::String);
                    }
                }

                // Escape any trailing characters after the last match
                // (e.g. '?' before '>' in '<?xml ...?>')
                for (int j = lastMatchEnd; j < tag.length(); ++j) {
                    output += escape(tag.at(j));
                }

                // Escape the closing '>'
                output += QStringLiteral("&gt;");

                i = found;
            }
        }

        else if (input.at(i) == QLatin1Char('\"') || input.at(i) == QLatin1Char('\'')) {
            // find the next end of string
            int next = input.indexOf(input.at(i), i + 1);
            bool isEndline = false;
            // if not found
            if (next == -1) {
                // search for endline
                next = input.indexOf(QLatin1Char('\n'), i);
                isEndline = true;
            }
            // extract it
            // next + 1 because we have to include the ' or "
            StringView str = input.mid(i, (next + 1) - i);
            output += setFormat(str, Format::String);
            if (isEndline) output += QLatin1Char('\n');
            i = next;
        } else {
            output += escape(input.at(i));
        }
    }
    return output;
}

QString CodeToHtmlConverter::consoleHighlighter(StringView input) const {
    QString output;
    const QString source = input.toString();
    output.reserve(source.size() + 100);

    const CodeToHtmlConverter shellConverter(QStringLiteral("bash"));
    static const QRegularExpression promptRe(QStringLiteral(
        R"(^((?:[A-Za-z]:[^\n>]*>|(?:\[[^\]\n]+\]\s*)?(?:(?:[\w.-]+@[\w.-]+(?::[^\n$#>]*)?)\s*)?[$#>])\s*)(.*)$)"));

    int pos = 0;
    while (pos < source.length()) {
        const int newline = source.indexOf(QChar('\n'), pos);
        const bool hasNewline = newline != -1;
        const QString line = source.mid(pos, hasNewline ? newline - pos : source.length() - pos);
        const QRegularExpressionMatch match = promptRe.match(line);

        if (match.hasMatch()) {
            output += setFormat(match.captured(1), Format::ConsolePrompt);
            const QString command = match.captured(2);
            static const QRegularExpression commandRe(QStringLiteral(R"(^(\s*)(\S+)(.*)$)"));
            const QRegularExpressionMatch commandMatch = commandRe.match(command);
            if (commandMatch.hasMatch()) {
                output += escapeString(commandMatch.captured(1));
                output += setFormat(commandMatch.captured(2), Format::Builtin);
                output += shellConverter.process(commandMatch.captured(3));
            } else {
                output += shellConverter.process(command);
            }
        } else {
            output += escapeString(line);
        }

        if (!hasNewline) break;
        output += QLatin1Char('\n');
        pos = newline + 1;
    }

    output.squeeze();
    return output;
}

/**
 * @brief CSS highlighter
 * @return
 */
QString CodeToHtmlConverter::cssHighlighter(StringView input, const LangData &types,
                                            const LangData &keywords) const {
    if (input.isEmpty()) return QLatin1String("");
    const auto textLen = input.length();
    QString output = QLatin1String("");
    // reserve extra space
    output.reserve(textLen + 100);
    Output sink(&output);

    for (int i = 0; i < textLen; ++i) {
        if (input.at(i) == QLatin1Char(' ')) {
            output += (QLatin1Char(' '));
        } else if (input.at(i) == QLatin1Char('.') || input.at(i) == QLatin1Char('#')) {
            if (input.at(i + 1).isSpace() || input.at(i + 1).isNumber()) {
                output += input.at(i);
                continue;
            }
            int bracketOpen = input.indexOf(QLatin1Char('{'), i);
            if (bracketOpen < 0) {
                bracketOpen = input.indexOf(QLatin1Char('\n'), i);
            }
            output += setFormat(input.mid(i, bracketOpen - i), Format::Keyword);
            i = bracketOpen;
            output += input.at(i);
        } else if (input.at(i) == QLatin1Char('\'') || input.at(i) == QLatin1Char('"')) {
            i = highlightStringLiterals(input, input.at(i), sink, i);
            // escape text at i, otherwise it gets skipped and won't be present
            // in output
            if (i < textLen) output += escape(input.at(i));
        } else if (input.at(i).isDigit()) {
            i = highlightNumericLit(input, sink, i);
        } else if (input.at(i) == QLatin1Char('/')) {
            if (input.at(i + 1) == QLatin1Char('/'))
                i = highlightComment(input, sink, i);
            else if (input.at(i + 1) == QLatin1Char('*'))
                i = highlightComment(input, sink, i, false);
            else
                output += escape(input.at(i));
        } else if (input.at(i) == QLatin1Char('<') || input.at(i) == QLatin1Char('>') ||
                   input.at(i) == QLatin1Char('&')) {
            output += escape(input.at(i));
        } else if (input.at(i).isLetter()) {
            int pos = i;
            i = highlightWord(i, types, input, sink, Format::Type);
            if (i < textLen && !input.at(i).isLetter()) {
                output += escape(input.at(i));
                continue;
            }

            i = highlightWord(i, keywords, input, sink, Format::Keyword);
            if (i < textLen && !input.at(i).isLetter()) {
                output += escape(input.at(i));
                continue;
            }

            if (pos == i) {
                int cnt = i;
                while (cnt < textLen) {
                    if (!input.at(cnt).isLetter()) break;
                    output += input.at(cnt);
                    ++cnt;
                }
                i = cnt;
                if (i < textLen) output += escape(input.at(i));
            }
        } else {
            output += input.at(i);
        }
    }
    // release extra memory
    output.squeeze();
    return output;
}

/**
 * @brief YAML highlighter
 * @return
 */
QString CodeToHtmlConverter::ymlHighlighter(StringView input) const {
    if (input.isEmpty()) return QLatin1String("");
    const auto textLen = input.length();

    QString output = QLatin1String("");
    output.reserve(textLen + 100);
    Output sink(&output);

    int plainStart = 0;
    int lineStart = 0;
    bool lookingForKey = true;
    for (int i = 0; i < textLen; ++i) {
        const QChar c = input.at(i);
        const QChar previous = i == 0 ? QChar() : input.at(i - 1);
        const bool separated = i == 0 || previous.isSpace();
        if (c == QLatin1Char('\n')) {
            lineStart = i + 1;
            lookingForKey = true;
        } else if (c == QLatin1Char('#') && separated) {
            sink.plain(input, plainStart, i - plainStart);
            i = highlightComment(input, sink, i);
            plainStart = i + 1;
        } else if ((c == QLatin1Char('"') || c == QLatin1Char('\'')) &&
                   (separated || previous == QLatin1Char('[') || previous == QLatin1Char('{') ||
                    previous == QLatin1Char(',') || previous == QLatin1Char(':'))) {
            // Consume quoted scalars before looking for mapping separators or comments.
            sink.plain(input, plainStart, i - plainStart);
            if (c == QLatin1Char('"')) {
                i = highlightStringLiterals(input, c, sink, i);
            } else {
                // Single-quoted YAML uses doubled quotes, not backslash escapes.
                int end = i + 1;
                while (end < textLen) {
                    if (input.at(end++) != c) continue;
                    if (end == textLen || input.at(end) != c) break;
                    ++end;
                }
                if (input.at(end - 1) == QLatin1Char('\n')) --end;
                sink.token(input, i, end - i, Format::String);
                i = end - 1;
            }
            plainStart = i + 1;
            lookingForKey = false;
        } else if (lookingForKey && c == QLatin1Char(':') &&
                   (i + 1 == textLen || input.at(i + 1).isSpace())) {
            // Keep indentation and leading collection markers outside the key highlight.
            int start = lineStart;
            while (start < i && input.at(start).isSpace()) ++start;
            if (start + 1 < i && input.at(start) == QLatin1Char('-') &&
                input.at(start + 1).isSpace()) {
                ++start;
            }
            while (start < i && (input.at(start).isSpace() || input.at(start) == QLatin1Char('[') ||
                                 input.at(start) == QLatin1Char('{'))) {
                ++start;
            }

            int end = i;
            while (end > start && input.at(end - 1).isSpace()) --end;
            if (start < end) {
                sink.plain(input, plainStart, start - plainStart);
                sink.token(input, start, end - start, Format::Keyword);
                plainStart = end;
            }
            lookingForKey = false;
        }
    }

    sink.plain(input, plainStart, textLen - plainStart);
    output.squeeze();
    return output;
}

QString CodeToHtmlConverter::iniHighlighter(StringView input) const {
    if (input.isEmpty()) return QLatin1String("");
    const auto textLen = input.length();
    QString output;
    output.reserve(input.size() + 100);

    for (int i = 0; i < textLen; ++i) {
        // start of a [section]
        if (input.at(i) == QLatin1Char('[')) {
            int sectionEnd = input.indexOf(QLatin1Char(']'), i);
            if (sectionEnd == -1)
                sectionEnd = input.indexOf(QLatin1Char('\n'), i);
            else
                ++sectionEnd;
            output += setFormat(input.mid(i, sectionEnd - i), Format::Type);
            i = sectionEnd;
            output += escape(input.at(i));
            if (i >= textLen) break;
        }

        // comment ';'
        else if (input.at(i) == QLatin1Char(';')) {
            int end = input.indexOf(QLatin1Char('\n'), i);
            output += setFormat(input.mid(i, end - i), Format::Comment);
            i = end - 1;
            if (i >= textLen) break;
        }

        // key-val
        else if (i == 0 || (input.at(i) == QLatin1Char('\n') && i + 1 < textLen &&
                            input.at(i + 1).isLetter())) {
            int equalsPos = input.indexOf(QLatin1Char('='), i);
            if (equalsPos == -1) equalsPos = input.indexOf(QLatin1Char('\n'), i);
            output += setFormat(input.mid(i, equalsPos - i), Format::Keyword);
            i = equalsPos;
            output += escape(input.at(i));
            if (i >= textLen) break;
        } else {
            output += escape(input.at(i));
        }
    }
    output.squeeze();
    return output;
}

QString CodeToHtmlConverter::escape(QChar c) {
    switch (c.toLatin1()) {
        case '\'':
            return QStringLiteral("&#39;");
        case '"':
            return QStringLiteral("&quot;");
        case '&':
            return QStringLiteral("&amp;");
        case '<':
            return QStringLiteral("&lt;");
        case '>':
            return QStringLiteral("&gt;");
        case '/':
            return QStringLiteral("&#47;");
        case '~':
            return QStringLiteral("&#126;");
        case '`':
            return QStringLiteral("&#96;");
        case '(':
            return QStringLiteral("&#40;");
        case ')':
            return QStringLiteral("&#41;");
    }
    return c;
}

QString CodeToHtmlConverter::escapeString(StringView s) {
    QString ret = QLatin1String("");
    ret.reserve(s.length());
    for (int i = 0; i < s.length(); ++i) {
        ret += escape(s.at(i));
    }
    return ret;
}

QString CodeToHtmlConverter::escapeString(const QString &s) {
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 2)
    return escapeString(StringView(s));
#else
    return escapeString(StringView(&s));
#endif
}

QString CodeToHtmlConverter::setFormat(StringView str, CodeToHtmlConverter::Format format) {
    switch (format) {
        case Type:
            return QStringLiteral("<span class=\"code-type\">") % escapeString(str) %
                   QStringLiteral("</span>");
        case Keyword:
            return QStringLiteral("<span class=\"code-keyword\">") % escapeString(str) %
                   QStringLiteral("</span>");
        case Literal:
            return QStringLiteral("<span class=\"code-literal\">") % escapeString(str) %
                   QStringLiteral("</span>");
        case String:
            return QStringLiteral("<span class=\"code-string\">") % escapeString(str) %
                   QStringLiteral("</span>");
        case Builtin:
            return QStringLiteral("<span class=\"code-builtin\">") % escapeString(str) %
                   QStringLiteral("</span>");
        case Other:
            return QStringLiteral("<span class=\"code-other\">") % escapeString(str) %
                   QStringLiteral("</span>");
        case ConsolePrompt:
            return QStringLiteral("<span class=\"code-console-prompt code-type\">") %
                   escapeString(str) % QStringLiteral("</span>");
        case Comment:
            return QStringLiteral("<span class=\"code-comment\">") % escapeString(str) %
                   QStringLiteral("</span>");
    }

    return str.toString();
}

QString CodeToHtmlConverter::setFormat(const QString &str, CodeToHtmlConverter::Format format) {
#if QT_VERSION >= QT_VERSION_CHECK(5, 15, 2)
    return setFormat(StringView(str), format);
#else
    return setFormat(StringView(&str), format);
#endif
}
