#include "test_qmarkdowntextedit.h"

#include <QApplication>
#include <QScopeGuard>
#include <QTextBlock>
#include <QTextLayout>
#include <QtTest>

#include "helpers/markdownsyntaxhighlighter.h"
#include "libraries/qmarkdowntextedit/qmarkdowntextedit.h"
#include "services/settingsservice.h"
#include "utils/gui.h"
#include "utils/schema.h"

namespace {
QTextCharFormat formatAt(const QTextBlock &block, int position) {
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    const auto formats = block.layout()->additionalFormats();
#else
    const auto formats = block.layout()->formats();
#endif
    for (const QTextLayout::FormatRange &range : formats) {
        if (position >= range.start && position < range.start + range.length) {
            return range.format;
        }
    }

    return {};
}
}    // namespace

void TestQMarkdownTextEdit::testBareLinkHighlighting_data() {
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("linkText");
    QTest::addColumn<bool>("isLink");

    QTest::newRow("word-suffix") << QStringLiteral("De volgende personen hebben een huissleutel:")
                                 << QStringLiteral("tel:") << false;
    QTest::newRow("within-word") << QStringLiteral("xhttps://example.org")
                                 << QStringLiteral("https://example.org") << false;
    QTest::newRow("after-digit") << QStringLiteral("1www.example.org")
                                 << QStringLiteral("www.example.org") << false;
    QTest::newRow("after-underscore")
        << QStringLiteral("key_tel:+1234") << QStringLiteral("tel:+1234") << false;
    QTest::newRow("after-unicode-letter")
        << QStringLiteral("\U00010400tel:+1234") << QStringLiteral("tel:+1234") << false;
    QTest::newRow("after-combining-mark")
        << QStringLiteral("e\u0301tel:+1234") << QStringLiteral("tel:+1234") << false;
    QTest::newRow("start-of-line")
        << QStringLiteral("tel:+1234") << QStringLiteral("tel:+1234") << true;
    QTest::newRow("after-space") << QStringLiteral("Visit www.example.org")
                                 << QStringLiteral("www.example.org") << true;
    QTest::newRow("after-punctuation") << QStringLiteral("Visit (https://example.org)")
                                       << QStringLiteral("https://example.org") << true;
    QTest::newRow("inside-emphasis") << QStringLiteral("Visit __https://example.org__")
                                     << QStringLiteral("https://example.org") << true;
}

void TestQMarkdownTextEdit::testBareLinkHighlighting() {
    QFETCH(QString, text);
    QFETCH(QString, linkText);
    QFETCH(bool, isLink);

    QTextDocument document(text);
    MarkdownSyntaxHighlighter highlighter(&document);
    highlighter.rehighlight();

    const int start = text.indexOf(linkText);
    QVERIFY(start >= 0);
    QCOMPARE(highlighter.isPosInALink(0, start + 1), isLink);
    QCOMPARE(formatAt(document.firstBlock(), start).hasProperty(QTextFormat::ForegroundBrush),
             isLink);
}

void TestQMarkdownTextEdit::testReactCodeBlockHighlighting_data() {
    QTest::addColumn<QString>("fence");
    QTest::addColumn<QString>("language");
    QTest::addColumn<QString>("declaration");
    QTest::newRow("jsx") << QStringLiteral("```") << QStringLiteral("jsx")
                         << QStringLiteral("const view = <Card");
    QTest::newRow("react") << QStringLiteral("~~~") << QStringLiteral("react")
                           << QStringLiteral("const view = <Card");
    QTest::newRow("react-with-info") << QStringLiteral("```") << QStringLiteral("react example")
                                     << QStringLiteral("const view = <Card");
    QTest::newRow("tsx") << QStringLiteral("```") << QStringLiteral("tsx")
                         << QStringLiteral("const view: number = <Card");
    QTest::newRow("tsx-attribute") << QStringLiteral("```") << QStringLiteral("{.tsx}")
                                   << QStringLiteral("const view: number = <Card");
}

void TestQMarkdownTextEdit::testReactCodeBlockHighlighting() {
    QFETCH(QString, fence);
    QFETCH(QString, language);
    QFETCH(QString, declaration);

    QTextDocument document(QStringLiteral("%1%2\n"
                                          "%3\n"
                                          "  data-name=\"hello\" disabled={false}>\n"
                                          "  It's true {/*\n"
                                          "  comment */}<Icon />\n"
                                          "</Card>;\n"
                                          "%1\n"
                                          "```js\n"
                                          "const plain = <Card />;\n"
                                          "```\n")
                               .arg(fence, language, declaration));
    MarkdownSyntaxHighlighter highlighter(&document);
    highlighter.rehighlight();
    const auto colorAt = [&](int line, const QString &token) {
        const auto block = document.findBlockByNumber(line);
        return formatAt(block, block.text().indexOf(token)).foreground().color();
    };

    const auto tagColor = colorAt(1, QStringLiteral("Card"));
    const auto textColor = colorAt(3, QStringLiteral("true"));
    QVERIFY(tagColor != textColor);
    QCOMPARE(colorAt(4, QStringLiteral("Icon")), tagColor);
    QCOMPARE(colorAt(5, QStringLiteral("Card")), tagColor);
    QCOMPARE(colorAt(8, QStringLiteral("Card")), textColor);
    QCOMPARE(colorAt(2, QStringLiteral("disabled")), colorAt(2, QStringLiteral("data-name")));
    QVERIFY(colorAt(2, QStringLiteral("data-name")) != textColor);
    QVERIFY(colorAt(2, QStringLiteral("hello")) != textColor);
    QVERIFY(colorAt(2, QStringLiteral("false")) != textColor);
    QCOMPARE(colorAt(3, QStringLiteral("/*")), colorAt(4, QStringLiteral("comment")));
    QVERIFY(colorAt(4, QStringLiteral("comment")) != textColor);
    if (declaration.contains(QLatin1String("number"))) {
        QCOMPARE(colorAt(1, QStringLiteral("number")), tagColor);
    }
}

void TestQMarkdownTextEdit::testReactCodeBlockRehighlightsEarlierLines() {
    QPlainTextEdit editor;
    editor.setPlainText(
        QStringLiteral("```react\n"
                       "const view = <Card>\n"
                       "  Text\n"
                       "</Broken>;\n"
                       "```\n"));
    auto *document = editor.document();
    MarkdownSyntaxHighlighter highlighter(document);
    highlighter.rehighlight();
    const auto firstLine = document->findBlockByNumber(1);
    const auto cardColor = [&]() { return formatAt(firstLine, 14).foreground().color(); };
    const auto plainColor = cardColor();

    const auto closingLine = document->findBlockByNumber(3);
    QTextCursor cursor(closingLine);
    cursor.setPosition(closingLine.position() + 2);
    cursor.setPosition(cursor.position() + 6, QTextCursor::KeepAnchor);
    cursor.insertText(QStringLiteral("Card"));
    QTRY_VERIFY(cardColor() != plainColor);

    editor.undo();
    QTRY_COMPARE(cardColor(), plainColor);
}

void TestQMarkdownTextEdit::testMarkdownCodeBlockHighlighting() {
    QTextDocument document(
        QStringLiteral("````markdown\n"
                       "# Heading\n"
                       "*italic* and **bold with _both_** and ~~strike~~.\n"
                       "```text\n"
                       "*code*\n"
                       "```\n"
                       "*still in the block*\n"
                       "````\n\n"
                       "~~~md\n"
                       "*alias*\n"
                       "~~~\n\n"
                       "```\n"
                       "*plain*\n"
                       "```\n"));
    MarkdownSyntaxHighlighter highlighter(&document);
    highlighter.setHideFormattingSyntax(true);
    highlighter.rehighlight();

    const auto formatOf = [&](int line, const QString &token) {
        const auto block = document.findBlockByNumber(line);
        return formatAt(block, block.text().indexOf(token));
    };
    const auto plain = formatOf(14, QStringLiteral("plain"));
    const auto heading = formatOf(1, QStringLiteral("Heading"));
    QVERIFY(heading.fontWeight() >= QFont::Bold);
    QCOMPARE(heading.fontPointSize(), plain.fontPointSize());
    QVERIFY(formatOf(2, QStringLiteral("italic")).fontItalic());
    QVERIFY(formatOf(2, QStringLiteral("bold")).fontWeight() >= QFont::Bold);
    const auto both = formatOf(2, QStringLiteral("both"));
    QVERIFY(both.fontItalic());
    QVERIFY(both.fontWeight() >= QFont::Bold);
    QVERIFY(formatOf(2, QStringLiteral("strike")).fontStrikeOut());
    QCOMPARE(formatOf(2, QStringLiteral("*")).fontPointSize(), plain.fontPointSize());
    QVERIFY(!formatOf(4, QStringLiteral("code")).fontItalic());
    QVERIFY(formatOf(6, QStringLiteral("still")).fontItalic());
    QVERIFY(formatOf(10, QStringLiteral("alias")).fontItalic());
    QVERIFY(!plain.fontItalic());
}

void TestQMarkdownTextEdit::testMarkdownCodeBlockBasicSyntax() {
    QTextDocument document(
        QStringLiteral("```markdown\n"
                       "Plain paragraph  \n\n"
                       "Setext heading\n"
                       "--------------\n\n"
                       "> Quoted text\n\n"
                       "- List item\n"
                       "1. Numbered item\n\n"
                       "[link](https://example.org) ![image](example.png)\n"
                       "`inline code` and \\*escaped\\*\n\n"
                       "***\n\n"
                       "    Indented code\n"
                       "```\n"));
    MarkdownSyntaxHighlighter highlighter(&document);
    highlighter.rehighlight();
    const auto colorAt = [&](int line, int column = 0) {
        return formatAt(document.findBlockByNumber(line), column).foreground();
    };

    const auto plain = colorAt(1);
    for (const int line : {3, 6, 8, 9, 14, 16}) {
        QVERIFY(colorAt(line) != plain);
    }
    const auto paragraph = document.findBlockByNumber(1);
    QVERIFY(formatAt(paragraph, 0).background() != formatAt(paragraph, 16).background());
    const auto links = document.findBlockByNumber(11);
    QVERIFY(formatAt(links, 1).fontUnderline());
    QVERIFY(colorAt(11, links.text().indexOf(QStringLiteral("image"))) != plain);
    QVERIFY(colorAt(12, 1) != plain);
    const auto code = document.findBlockByNumber(12);
    QVERIFY(!formatAt(code, code.text().indexOf(QStringLiteral("escaped"))).fontItalic());
}

void TestQMarkdownTextEdit::testMarkdownCodeBlockRehighlightsEarlierLines() {
    QPlainTextEdit editor;
    editor.setPlainText(
        QStringLiteral("```md\n"
                       "*first\n"
                       "second\n"
                       "```\n"
                       "After\n"));
    auto *document = editor.document();
    MarkdownSyntaxHighlighter highlighter(document);
    highlighter.rehighlight();
    const auto firstLine = document->findBlockByNumber(1);
    const auto earlierIsItalic = [&]() { return formatAt(firstLine, 1).fontItalic(); };
    QVERIFY(!earlierIsItalic());

    QTextCursor cursor(document->findBlockByNumber(2));
    cursor.movePosition(QTextCursor::EndOfBlock);
    cursor.insertText(QStringLiteral("*"));
    QTRY_VERIFY(earlierIsItalic());
    editor.undo();
    QTRY_VERIFY(!earlierIsItalic());

    const auto after = document->findBlockByNumber(4);
    QVERIFY(!MarkdownHighlighter::isCodeBlock(after.userState()));
    cursor = QTextCursor(document->firstBlock());
    cursor.insertText(QStringLiteral("`"));
    QTRY_VERIFY(MarkdownHighlighter::isCodeBlock(after.userState()));
    editor.undo();
    QTRY_VERIFY(!MarkdownHighlighter::isCodeBlock(after.userState()));
}

void TestQMarkdownTextEdit::testCalloutHighlighting_data() {
    QTest::addColumn<QString>("text");
    QTest::addColumn<int>("line");
    QTest::addColumn<QString>("header");
    QTest::addColumn<int>("schemaIndex");

    const int note = Utils::Schema::CalloutNotePresetIndex;
    const int none = 0;
    const auto header = QStringLiteral("[!NOTE]");
    QTest::newRow("note") << "text\n\n> [!NOTE]\n> body" << 2 << header << note;
    QTest::newRow("tip with title") << "> [!tip] Some *title*\n> body" << 0 << "[!tip] Some *title*"
                                    << int(Utils::Schema::CalloutTipPresetIndex);
    QTest::newRow("warning") << "> [!WARNING]" << 0 << "[!WARNING]"
                             << int(Utils::Schema::CalloutWarningPresetIndex);
    QTest::newRow("nested") << "> text\n> > [!NOTE]" << 1 << header << note;
    QTest::newRow("in list") << "- > [!NOTE]" << 0 << header << note;
    QTest::newRow("after empty quote line in list") << "- >\n  > [!NOTE]" << 1 << header << none;
    QTest::newRow("outdented from empty quote in list") << "- >\n> [!NOTE]" << 1 << header << note;
    QTest::newRow("after front matter") << "---\na: b\n---\n> [!NOTE]" << 3 << header << note;
    QTest::newRow("after non-ASCII text")
        << QString::fromUtf8("\xc3\xa4 \xf0\x9f\x98\x80\n\n> [!NOTE]") << 2 << header << note;

    QTest::newRow("unsupported type") << "> [!DANGER]" << 0 << "[!DANGER]" << none;
    QTest::newRow("foldable") << "> [!NOTE]- Title" << 0 << header << none;
    QTest::newRow("not first line") << "> text\n> [!NOTE]" << 1 << header << none;
    QTest::newRow("after lazy continuation")
        << "> quoted\nlazy\n> [!NOTE]\n> body" << 2 << header << none;
    QTest::newRow("no quote") << "[!NOTE]" << 0 << header << none;
    QTest::newRow("fenced code") << "```\n> [!NOTE]\n```" << 1 << header << none;
    QTest::newRow("Markdown code") << "```markdown\n> [!NOTE]\n```" << 1 << header << none;
    QTest::newRow("indented code") << "    > [!NOTE]" << 0 << header << none;
    QTest::newRow("quoted code") << "> ```\n> > [!NOTE]\n> ```" << 1 << header << none;
    QTest::newRow("inline code") << "> `[!NOTE]`" << 0 << header << none;
    QTest::newRow("raw HTML") << "<pre>\n> [!NOTE]\n</pre>" << 1 << header << none;
}

void TestQMarkdownTextEdit::testCalloutHighlighting() {
    QFETCH(QString, text);
    QFETCH(int, line);
    QFETCH(QString, header);
    QFETCH(int, schemaIndex);

    QTextDocument document(text);
    MarkdownSyntaxHighlighter highlighter(&document);
    highlighter.setCalloutFormats();
    highlighter.rehighlight();

    const auto block = document.findBlockByNumber(line);
    const int start = block.text().indexOf(header);
    const auto accentOf = [](int index) {
        return Utils::Schema::schemaSettings->getForegroundColor(index);
    };
    for (int i = 0; i < block.text().size(); ++i) {
        const bool inHeader = i >= start && i < start + header.size();
        const auto color = formatAt(block, i).foreground().color();
        if (schemaIndex != 0 && inHeader) {
            QCOMPARE(color, accentOf(schemaIndex));
            QVERIFY(formatAt(block, i).fontWeight() >= QFont::Bold);
        } else {
            QVERIFY(color != accentOf(Utils::Schema::CalloutNotePresetIndex));
            QVERIFY(color != accentOf(Utils::Schema::CalloutTipPresetIndex));
            QVERIFY(color != accentOf(Utils::Schema::CalloutWarningPresetIndex));
        }
    }
    QCOMPARE(document.toPlainText(), text);
}

void TestQMarkdownTextEdit::testCalloutRehighlighting() {
    QPlainTextEdit editor;
    editor.setPlainText(QStringLiteral("text\n\n> [!NOTE]\n> body"));
    auto *document = editor.document();
    MarkdownSyntaxHighlighter highlighter(document);
    highlighter.setCalloutFormats();
    highlighter.rehighlight();
    const auto accent =
        Utils::Schema::schemaSettings->getForegroundColor(Utils::Schema::CalloutNotePresetIndex);
    const auto isHighlighted = [&](int line) {
        return formatAt(document->findBlockByNumber(line), 3).foreground().color() == accent;
    };
    QVERIFY(isHighlighted(2));

    // Edits in other lines decide whether the header starts a blockquote
    QTextCursor cursor(document);
    cursor.insertText(QStringLiteral("> "));
    cursor.setPosition(document->findBlockByNumber(1).position());
    cursor.insertText(QStringLiteral("lazy"));
    QTRY_VERIFY(!isHighlighted(2));
    cursor.setPosition(document->findBlockByNumber(1).position());
    cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
    cursor.removeSelectedText();
    QTRY_VERIFY(isHighlighted(2));

    // Lines can also be moved or completed
    cursor.movePosition(QTextCursor::Start);
    cursor.insertText(QStringLiteral("first\n"));
    QTRY_VERIFY(isHighlighted(3));
    QVERIFY(!isHighlighted(2));
    cursor.setPosition(document->findBlockByNumber(3).position());
    cursor.movePosition(QTextCursor::EndOfBlock);
    cursor.insertText(QStringLiteral("-"));
    QTRY_VERIFY(!isHighlighted(3));

    editor.setPlainText(QStringLiteral("> [!NOTE]\n> [!NOTE]"));
    QTRY_VERIFY(isHighlighted(0));
    QTRY_VERIFY(!isHighlighted(1));
}

void TestQMarkdownTextEdit::testCalloutHighlightingKeepsEachSchema() {
    SettingsService settings;
    const QString editorSchema = QStringLiteral("EditorColorSchema-callout-editor-test");
    const QString exportSchema = QStringLiteral("EditorColorSchema-callout-export-test");
    const auto restoreSettings = qScopeGuard([&]() {
        settings.remove(editorSchema);
        settings.remove(exportSchema);
    });
    const int index = Utils::Schema::CalloutNotePresetIndex;
    const auto setAccent = [&](const QString &schemaKey, const QColor &color) {
        const QString prefix = schemaKey + QLatin1Char('/');
        settings.setValue(prefix + Utils::Schema::textSettingsKey(
                                       QStringLiteral("ForegroundColorEnabled"), index),
                          true);
        settings.setValue(
            prefix + Utils::Schema::textSettingsKey(QStringLiteral("ForegroundColor"), index),
            color);
    };
    const QColor editorColor(QStringLiteral("#78b9fa"));
    const QColor exportColor(QStringLiteral("#123456"));
    setAccent(editorSchema, editorColor);
    setAccent(exportSchema, exportColor);

    const QString text = QStringLiteral("> [!NOTE]");
    QTextDocument editor(text);
    MarkdownSyntaxHighlighter editorHighlighter(&editor);
    editorHighlighter.setCalloutFormats(editorSchema);
    {
        QTextDocument exported(text);
        MarkdownSyntaxHighlighter exportHighlighter(&exported);
        exportHighlighter.setCalloutFormats(exportSchema);
        exportHighlighter.rehighlight();
        QCOMPARE(formatAt(exported.firstBlock(), 2).foreground().color(), exportColor);
    }

    editorHighlighter.rehighlight();
    QCOMPARE(formatAt(editor.firstBlock(), 2).foreground().color(), editorColor);
}

void TestQMarkdownTextEdit::testLatexMathHighlighting() {
    QTextDocument document(
        QStringLiteral("Before $\\frac{x_1}{2} + \\$3$ and $$\\sqrt{4}$$ after.\n"
                       "Costs $5 or $10.\n"
                       "Escaped: \\$x$, code: `$\\alpha$`.\n"
                       "Not math: x$y$ or $y$z or $$$y$$$.\n"
                       "A [link](https://example.org/$x$) and <!-- $\\alpha$ -->.\n"
                       "\n"
                       "    $\\alpha$\n"
                       "```\n"
                       "$\\alpha$\n"
                       "```\n"));
    MarkdownSyntaxHighlighter highlighter(&document);
    highlighter.rehighlight();
    const auto formatOf = [&](int line, const QString &token) {
        const auto block = document.findBlockByNumber(line);
        return formatAt(block, block.text().indexOf(token));
    };
    const auto command = formatOf(0, QStringLiteral("\\frac"));
    const auto number = formatOf(0, QStringLiteral("1"));
    const auto grouping = formatOf(0, QStringLiteral("_"));
    const auto delimiter = formatOf(0, QStringLiteral("$"));
    QVERIFY(command.hasProperty(QTextFormat::ForegroundBrush));
    QVERIFY(command.foreground() != number.foreground());
    QVERIFY(command.foreground() != grouping.foreground());
    QVERIFY(command.foreground() != delimiter.foreground());
    QCOMPARE(formatOf(0, QStringLiteral("\\$")), command);
    QCOMPARE(formatOf(0, QStringLiteral("\\sqrt")), command);
    QCOMPARE(formatOf(0, QStringLiteral("4")), number);
    QCOMPARE(formatOf(0, QStringLiteral("+")), grouping);
    QCOMPARE(formatOf(0, QStringLiteral("$$")), delimiter);
    for (const auto &token :
         {QStringLiteral("Before"), QStringLiteral(" and "), QStringLiteral(" after")}) {
        QVERIFY(formatOf(0, token).isEmpty());
    }
    for (const auto &token : {QStringLiteral("$5"), QStringLiteral("$10")}) {
        QVERIFY(formatOf(1, token).isEmpty());
    }
    QVERIFY(formatOf(2, QStringLiteral("$x")).isEmpty());
    QVERIFY(formatOf(2, QStringLiteral("\\alpha")) != command);
    QVERIFY(formatOf(3, QStringLiteral("$y$")).isEmpty());
    QVERIFY(formatOf(3, QStringLiteral("$$$")).isEmpty());
    QVERIFY(formatOf(4, QStringLiteral("$x$")) != delimiter);
    QVERIFY(formatOf(4, QStringLiteral("\\alpha")) != command);
    QVERIFY(formatOf(6, QStringLiteral("\\alpha")) != command);
    QVERIFY(formatOf(8, QStringLiteral("\\alpha")) != command);

    highlighter.setMarkdownHighlightingEnabled(false);
    QVERIFY(formatOf(0, QStringLiteral("\\frac")).isEmpty());
}

void TestQMarkdownTextEdit::testLatexDisplayMathRehighlighting() {
    QPlainTextEdit editor;
    editor.setPlainText(QStringLiteral("$$\n    \\frac{1}{2}\n$$ and $\\alpha$.\nProse\n"));
    auto *document = editor.document();
    MarkdownSyntaxHighlighter highlighter(document);
    highlighter.rehighlight();
    const auto body = document->findBlockByNumber(1);
    const auto closing = document->findBlockByNumber(2);
    const auto command = formatAt(body, 4);
    QVERIFY(command.hasProperty(QTextFormat::ForegroundBrush));
    QCOMPARE(formatAt(closing, 9), command);
    QVERIFY(formatAt(closing, 3).isEmpty());
    QVERIFY(formatAt(document->findBlockByNumber(3), 0).isEmpty());

    // Changing either delimiter must update the continuation blocks without a full rehighlight.
    QTextCursor cursor(closing);
    cursor.setPosition(closing.position() + 2, QTextCursor::KeepAnchor);
    cursor.removeSelectedText();
    QVERIFY(!formatAt(document->findBlockByNumber(3), 0).isEmpty());
    editor.undo();
    QVERIFY(formatAt(document->findBlockByNumber(3), 0).isEmpty());

    cursor = QTextCursor(document->firstBlock());
    cursor.setPosition(2, QTextCursor::KeepAnchor);
    cursor.insertText(QStringLiteral("Not display math"));
    QVERIFY(formatAt(body, 4) != command);
    editor.undo();
    QCOMPARE(formatAt(body, 4), command);
}

void TestQMarkdownTextEdit::testEditorFontLigatures() {
#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
    SettingsService settings;
    const auto key = QStringLiteral("Editor/enableFontLigatures");
    const bool hadValue = settings.contains(key);
    const auto oldValue = settings.value(key);
    auto *schema = Utils::Schema::schemaSettings;

    settings.remove(key);
    const QFont defaultTextFont = schema->getEditorTextFont();
    const QFont defaultCodeFont = schema->getEditorFixedFont();
    settings.setValue(key, true);
    const QFont textFont = schema->getEditorTextFont();
    const QFont codeFont = schema->getEditorFixedFont();
    settings.setValue(key, false);
    const QFont restoredTextFont = schema->getEditorTextFont();
    const QFont restoredCodeFont = schema->getEditorFixedFont();

    if (hadValue) {
        settings.setValue(key, oldValue);
    } else {
        settings.remove(key);
    }

    for (const QFont &font : {textFont, codeFont}) {
        QCOMPARE(font.featureValue("liga"), quint32(1));
        QCOMPARE(font.featureValue("clig"), quint32(1));
        QCOMPARE(font.featureValue("calt"), quint32(1));
        QVERIFY(!(font.styleStrategy() & QFont::PreferNoShaping));
    }
    QCOMPARE(restoredTextFont, defaultTextFont);
    QCOMPARE(restoredCodeFont, defaultCodeFont);
    QCOMPARE(textFont.family(), defaultTextFont.family());
    QCOMPARE(codeFont.family(), defaultCodeFont.family());
#else
    QSKIP("Explicit font ligature control requires Qt 6.7 or newer.");
#endif
}

void TestQMarkdownTextEdit::testUpFromStartOfSecondLineMovesToFirstLine() {
    QMarkdownTextEdit editor;
    editor.resize(400, 200);
    editor.setPlainText(QStringLiteral("first line\nsecond line"));
    editor.show();
    editor.setFocus();
    QApplication::processEvents();

    QTextCursor cursor = editor.textCursor();
    cursor.setPosition(editor.document()->findBlockByNumber(1).position());
    editor.setTextCursor(cursor);

    QTest::keyClick(&editor, Qt::Key_Up);

    QCOMPARE(editor.textCursor().position(), 0);
}

void TestQMarkdownTextEdit::testEditingWrappedListDoesNotRestoreInvalidLayout() {
    QMarkdownTextEdit editor;
    editor.resize(140, 200);
    editor.setPlainText(QStringLiteral(
        "first paragraph\n- a list item long enough to wrap onto multiple visual lines"));
    editor.show();
    editor.setFocus();
    QApplication::processEvents();

    const QTextBlock listBlock = editor.document()->findBlockByNumber(1);
    QVERIFY(listBlock.layout()->lineCount() > 1);

    QTextCursor cursor = editor.textCursor();
    cursor.setPosition(listBlock.position());
    editor.setTextCursor(cursor);

    QTest::keyClick(&editor, Qt::Key_Backspace);

    QCOMPARE(editor.document()->blockCount(), 1);
    QCOMPARE(editor.toPlainText(),
             QStringLiteral(
                 "first paragraph- a list item long enough to wrap onto multiple visual lines"));
}

void TestQMarkdownTextEdit::testHangingIndentLinkHitTesting_data() {
    QTest::addColumn<int>("tailItems");
    QTest::newRow("without-scrollbar") << 0;
    QTest::newRow("with-scrollbar") << 100;
}

void TestQMarkdownTextEdit::testHangingIndentLinkHitTesting() {
    QFETCH(int, tailItems);
    class Editor : public QMarkdownTextEdit {
       public:
        using QMarkdownTextEdit::updateLinkCursor;
    };

    Editor editor;
    editor.resize(320, 1500);
    editor.setFont(QFont(QStringLiteral("monospace"), 12));
    editor.setHighlightingEnabled(false);
    editor.setHangingIndentEnabled(true);
    const QString listPrefix = QStringLiteral("        - [ ] ");
    const QString listText = listPrefix + QStringLiteral("wrapped list content ").repeated(10);
    const QString destination = QStringLiteral("https://example.org/?q=link-test");
    editor.setPlainText(QStringLiteral("- [ ] Parent task\n    - [ ] Nested task\n") + listText +
                        QStringLiteral("\n\n- [-] [Example](") + destination +
                        QStringLiteral(")?\n") +
                        QStringLiteral("- [ ] more items\n").repeated(tailItems));
    editor.show();
    editor.setFocus();
    QApplication::processEvents();

    const QTextBlock listBlock = editor.document()->findBlockByNumber(2);
    const QTextLayout *originalLayout = listBlock.layout();
    const int originalLineCount = originalLayout->lineCount();
    QVERIFY(originalLineCount > 1);
    const QTextLine firstLine = originalLayout->lineAt(0);
    const qreal firstLineWidth = firstLine.width();
    const qreal indentX = firstLine.cursorToX(listPrefix.size());
    const qreal originalHeight = originalLayout->boundingRect().height();

    // Independently calculate the painted height, including any extra lines
    // introduced by the narrower hanging-indented continuation lines.
    QTextLayout renderedLayout(listText, editor.document()->defaultFont());
    renderedLayout.setTextOption(originalLayout->textOption());
    renderedLayout.beginLayout();
    qreal y = firstLine.y();
    for (int i = 0;; ++i) {
        QTextLine line = renderedLayout.createLine();
        if (!line.isValid()) {
            break;
        }
        line.setLineWidth(i == 0 ? firstLineWidth
                                 : firstLineWidth - (indentX - firstLine.x()) +
                                       qMax<qreal>(4.0, editor.cursorWidth() + 2.0));
        line.setPosition(QPointF(i == 0 ? firstLine.x() : indentX, y));
        y += line.height();
    }
    renderedLayout.endLayout();
    QVERIFY(renderedLayout.lineCount() > originalLineCount);
    const int extraHeight = qRound(renderedLayout.boundingRect().height() - originalHeight);

    QTextCursor linkCursor(editor.document());
    const QTextBlock linkBlock = editor.document()->findBlockByNumber(4);
    linkCursor.setPosition(linkBlock.position() + linkBlock.text().indexOf("Example") + 2);
    const QPoint paintedPosition = editor.cursorRect(linkCursor).center() + QPoint(0, extraHeight);
    QVERIFY(editor.viewport()->rect().contains(paintedPosition));
    QVERIFY(editor.QPlainTextEdit::cursorForPosition(paintedPosition).block() != linkBlock);

    QCOMPARE(editor.cursorForPosition(paintedPosition).position(), linkCursor.position());
    editor.updateLinkCursor(paintedPosition, Qt::ControlModifier);
    QCOMPARE(editor.viewport()->cursor().shape(), Qt::PointingHandCursor);
    QCOMPARE(listBlock.layout()->lineCount(), originalLineCount);
    QCOMPARE(listBlock.layout()->lineAt(0).width(), firstLineWidth);

    QSignalSpy clicked(&editor, &QMarkdownTextEdit::urlClicked);
    QTest::keyPress(&editor, Qt::Key_Control);
    QTest::mouseClick(editor.viewport(), Qt::LeftButton, Qt::ControlModifier, paintedPosition);
    QTest::keyRelease(&editor, Qt::Key_Control);
    QCOMPARE(clicked.count(), 1);
    QCOMPARE(clicked.at(0).at(0).toString(), destination);

    editor.setHangingIndentEnabled(false);
    QCOMPARE(editor.cursorForPosition(paintedPosition).position(),
             editor.QPlainTextEdit::cursorForPosition(paintedPosition).position());
}

void TestQMarkdownTextEdit::testToPlainTextPreservesNoBreakSpaces() {
    QMarkdownTextEdit editor;
    const QString text = QStringLiteral("U+00A0") + QChar(0x00A0) + QStringLiteral("NBSP\n") +
                         QStringLiteral("U+202F") + QChar(0x202F) + QStringLiteral("NNBSP");

    editor.setPlainText(text);

    QCOMPARE(editor.toPlainText(), text);
}

void TestQMarkdownTextEdit::testConsecutiveTypingUsesSingleUndoStep() {
    QTextDocument document;
    QTextCursor cursor(&document);
    const QString text = QStringLiteral("A sentence with several words.");

    for (const QChar character : text) {
        cursor.insertText(character);
    }

    QCOMPARE(document.availableUndoSteps(), 1);
    document.undo();
    QVERIFY(document.toPlainText().isEmpty());
    document.redo();
    QCOMPARE(document.toPlainText(), text);
}

void TestQMarkdownTextEdit::testRCodeBlockHighlighting() {
    QMarkdownTextEdit editor;
    editor.setPlainText(QStringLiteral("```r\nif (is.numeric(value)) print(TRUE) # result\n```"));

    const QTextBlock codeBlock = editor.document()->findBlockByNumber(1);
    QCOMPARE(editor.document()->firstBlock().userState(), int(MarkdownHighlighter::CodeR));
    QCOMPARE(codeBlock.userState(), int(MarkdownHighlighter::CodeR));

    const QTextCharFormat defaultFormat = formatAt(codeBlock, codeBlock.text().indexOf("value"));
    const QTextCharFormat keywordFormat = formatAt(codeBlock, codeBlock.text().indexOf("if"));
    const QTextCharFormat builtinFormat =
        formatAt(codeBlock, codeBlock.text().indexOf("is.numeric"));
    const QTextCharFormat literalFormat = formatAt(codeBlock, codeBlock.text().indexOf("TRUE"));
    const int commentPosition = codeBlock.text().indexOf('#');
    const QTextCharFormat commentFormat = formatAt(codeBlock, commentPosition);

    QVERIFY(keywordFormat.foreground() != defaultFormat.foreground());
    QVERIFY(builtinFormat.foreground() != defaultFormat.foreground());
    QVERIFY(literalFormat.foreground() != defaultFormat.foreground());
    QVERIFY(commentFormat.foreground() != defaultFormat.foreground());
    QCOMPARE(formatAt(codeBlock, commentPosition + 2).foreground(), commentFormat.foreground());
}

void TestQMarkdownTextEdit::testRustCodeBlockHighlighting() {
    QMarkdownTextEdit editor;
    editor.setPlainText(
        QStringLiteral("~~~rs\n"
                       "fn example<'a, 'long_2>(x: &'a str, y: &'static str, z: &'_ str) {\n"
                       "    let a = 'a'; let newline = '\\n';\n"
                       "}\n"
                       "~~~"));

    const QTextBlock signature = editor.document()->findBlockByNumber(1);
    const QTextCharFormat plain = formatAt(signature, signature.text().indexOf("example"));
    const QTextCharFormat keyword = formatAt(signature, 0);
    QVERIFY(keyword != plain);
    for (const auto &lifetime : {"'a", "'long_2", "'static", "'_"}) {
        const int start = signature.text().indexOf(QLatin1String(lifetime));
        QVERIFY(start >= 0);
        for (int i = 0; lifetime[i] != '\0'; ++i) {
            QCOMPARE(formatAt(signature, start + i), plain);
        }
    }

    const QTextBlock body = signature.next();
    const int character = body.text().indexOf("'a'");
    const QTextCharFormat characterFormat = formatAt(body, character);
    QVERIFY(characterFormat != plain);
    QCOMPARE(formatAt(body, character + 1), characterFormat);
    QCOMPARE(formatAt(body, character + 2), characterFormat);
    QCOMPARE(formatAt(body, body.text().lastIndexOf("let")), keyword);
    const int escapedCharacter = body.text().indexOf("'\\n'");
    QCOMPARE(formatAt(body, escapedCharacter), characterFormat);
    QCOMPARE(formatAt(body, escapedCharacter + 3), characterFormat);
    QVERIFY(formatAt(body, escapedCharacter + 1) != plain);
}

void TestQMarkdownTextEdit::testCodeBlockLanguageAliases_data() {
    QTest::addColumn<QString>("language");
    QTest::addColumn<int>("state");

    const auto addAliases = [](MarkdownHighlighter::HighlighterState state,
                               const QStringList &aliases) {
        for (const QString &alias : aliases) {
            QTest::newRow(qPrintable(alias)) << alias << int(state);
        }
    };

    addAliases(MarkdownHighlighter::CodeBash, {QStringLiteral("bash"), QStringLiteral("sh"),
                                               QStringLiteral("shell"), QStringLiteral("zsh")});
    addAliases(MarkdownHighlighter::CodeC, {QStringLiteral("c"), QStringLiteral("h")});
    addAliases(MarkdownHighlighter::CodeCpp,
               {QStringLiteral("c++"), QStringLiteral("cc"), QStringLiteral("cpp"),
                QStringLiteral("cxx"), QStringLiteral("hpp"), QStringLiteral("hxx")});
    addAliases(MarkdownHighlighter::CodeCSharp,
               {QStringLiteral("c#"), QStringLiteral("cs"), QStringLiteral("csharp")});
    addAliases(
        MarkdownHighlighter::CodeConsole,
        {QStringLiteral("console"), QStringLiteral("shell-session"), QStringLiteral("terminal")});
    addAliases(MarkdownHighlighter::CodeGo, {QStringLiteral("go"), QStringLiteral("golang")});
    addAliases(MarkdownHighlighter::CodeXML, {QStringLiteral("html"), QStringLiteral("svg"),
                                              QStringLiteral("xhtml"), QStringLiteral("xml")});
    addAliases(MarkdownHighlighter::CodeINI, {QStringLiteral("cfg"), QStringLiteral("ini")});
    addAliases(MarkdownHighlighter::CodeJs, {QStringLiteral("javascript"), QStringLiteral("js"),
                                             QStringLiteral("jsx"), QStringLiteral("node")});
    addAliases(MarkdownHighlighter::CodeJSON, {QStringLiteral("json"), QStringLiteral("jsonc")});
    addAliases(MarkdownHighlighter::CodeMake, {QStringLiteral("make"), QStringLiteral("makefile")});
    addAliases(MarkdownHighlighter::CodePython,
               {QStringLiteral("py"), QStringLiteral("python"), QStringLiteral("python3")});
    addAliases(MarkdownHighlighter::CodeRust, {QStringLiteral("rs"), QStringLiteral("rust")});
    addAliases(MarkdownHighlighter::CodeSystemVerilog,
               {QStringLiteral("sv"), QStringLiteral("systemverilog")});
    addAliases(MarkdownHighlighter::CodeTypeScript,
               {QStringLiteral("ts"), QStringLiteral("tsx"), QStringLiteral("typescript")});
}

void TestQMarkdownTextEdit::testCodeBlockLanguageAliases() {
    QFETCH(QString, language);
    QFETCH(int, state);

    QMarkdownTextEdit editor;
    editor.setPlainText(QStringLiteral("```") + language + QStringLiteral("\nvalue\n```"));

    QCOMPARE(editor.document()->firstBlock().userState(), state);
    QCOMPARE(editor.document()->findBlockByNumber(1).userState(), state);
}

void TestQMarkdownTextEdit::testCodeBlockInfoStrings() {
    QMarkdownTextEdit editor;
    editor.setPlainText(QStringLiteral("```JavaScript title=app.js\nconst value = true;\n```"));
    QCOMPARE(editor.document()->firstBlock().userState(), int(MarkdownHighlighter::CodeJs));

    editor.setPlainText(QStringLiteral("```{.python #example}\nprint(True)\n```"));
    QCOMPARE(editor.document()->firstBlock().userState(), int(MarkdownHighlighter::CodePython));
}

void TestQMarkdownTextEdit::testClosingCodeFence_data() {
    QTest::addColumn<QString>("opener");
    QTest::addColumn<QString>("fence");
    QTest::addColumn<QString>("suffix");
    QTest::addColumn<bool>("closes");

    const QString backticks = QStringLiteral("```");
    const QString tildes = QStringLiteral("~~~");
    const QString python = backticks + QStringLiteral("python");
    QTest::newRow("backticks-with-text") << python << backticks << QStringLiteral("text") << false;
    QTest::newRow("backticks-with-space-and-text")
        << backticks << backticks << QStringLiteral(" text") << false;
    QTest::newRow("backticks-with-inline-like-text")
        << python << backticks << QStringLiteral(" text```") << false;
    QTest::newRow("backticks-with-nbsp")
        << backticks << backticks << QString(QChar(0x00a0)) << false;
    QTest::newRow("tildes-with-text") << tildes << tildes << QStringLiteral(" text") << false;
    QTest::newRow("plain-backticks") << python << backticks << QString() << true;
    QTest::newRow("backticks-with-whitespace")
        << backticks << backticks << QStringLiteral(" \t") << true;
    QTest::newRow("four-backticks") << backticks << backticks << QStringLiteral("`") << true;
    QTest::newRow("six-backticks") << python << backticks << backticks << true;
    QTest::newRow("longer-backticks-with-text")
        << python << backticks << QStringLiteral("` text") << false;
    QTest::newRow("longer-tildes-with-whitespace")
        << tildes << tildes << QStringLiteral("~ \t") << true;
}

void TestQMarkdownTextEdit::testClosingCodeFence() {
    QFETCH(QString, opener);
    QFETCH(QString, fence);
    QFETCH(QString, suffix);
    QFETCH(bool, closes);

    const QString remainingCode =
        closes ? QString() : QStringLiteral("code after\n%1\n").arg(fence);
    QMarkdownTextEdit editor;
    editor.setPlainText(QStringLiteral("%1\ncode before\n%2%3\n%4\n# Outside code")
                            .arg(opener, fence, suffix, remainingCode));

    auto *document = editor.document();
    const int codeState = document->firstBlock().userState();
    QVERIFY(MarkdownHighlighter::isCodeBlock(codeState));
    QCOMPARE(document->findBlockByNumber(1).userState(), codeState);

    const int candidateState = document->findBlockByNumber(2).userState();
    const int endState = fence.at(0) == QLatin1Char('`') ? MarkdownHighlighter::CodeBlockEnd
                                                         : MarkdownHighlighter::CodeBlockTildeEnd;
    if (closes) {
        QCOMPARE(candidateState, endState);
    } else {
        QCOMPARE(candidateState, codeState);
        QCOMPARE(document->findBlockByNumber(3).userState(), codeState);
        QCOMPARE(document->findBlockByNumber(4).userState(), endState);
    }
    QCOMPARE(document->lastBlock().userState(), int(MarkdownHighlighter::H1));
}

void TestQMarkdownTextEdit::testTripleBacktickInlineCode() {
    QMarkdownTextEdit editor;
    editor.setPlainText(QStringLiteral("```inline```\n# Outside code"));

    const auto firstBlock = editor.document()->firstBlock();
    QVERIFY(!MarkdownHighlighter::isCodeBlock(firstBlock.userState()));
    QVERIFY(formatAt(firstBlock, 3) != QTextCharFormat());
    QVERIFY(formatAt(firstBlock, 3) != formatAt(firstBlock, 0));
    QCOMPARE(editor.document()->lastBlock().userState(), int(MarkdownHighlighter::H1));
}

void TestQMarkdownTextEdit::testDigitPrefixedIndentedCodeBlock() {
    QMarkdownTextEdit editor;
    editor.setPlainText(
        QStringLiteral("    regular code\n    1234digit-prefixed code\n    subsequent code"));

    for (QTextBlock block = editor.document()->firstBlock(); block.isValid();
         block = block.next()) {
        QCOMPARE(block.userState(), int(MarkdownHighlighter::CodeBlockIndented));
    }
}

void TestQMarkdownTextEdit::testListMarkerPrefixedIndentedCodeBlock() {
    QMarkdownTextEdit editor;
    editor.setPlainText(
        QStringLiteral("    this is fine\n    123 this fine too\n    - 123 list marker\n"
                       "    * another marker\n    + plus marker\n    1. ordered marker\n\n"
                       "    - after blank line\n    and it stays that way"));

    for (QTextBlock block = editor.document()->firstBlock(); block.isValid();
         block = block.next()) {
        if (block.text().isEmpty()) {
            continue;
        }

        QCOMPARE(block.userState(), int(MarkdownHighlighter::CodeBlockIndented));
    }
}

void TestQMarkdownTextEdit::testIndentedNestedListIsNotCodeBlock() {
    QMarkdownTextEdit editor;
    editor.setPlainText(QStringLiteral("- item\n    - nested item"));

    QVERIFY(editor.document()->lastBlock().userState() !=
            int(MarkdownHighlighter::CodeBlockIndented));
}

void TestQMarkdownTextEdit::testTildeSystemVerilogHighlighting() {
    QMarkdownTextEdit editor;
    editor.setPlainText(QStringLiteral("~~~sv\nmodule counter;\n~~~"));

    const QTextBlock codeBlock = editor.document()->findBlockByNumber(1);
    QCOMPARE(codeBlock.userState(), int(MarkdownHighlighter::CodeSystemVerilog) + 300);
    QVERIFY(formatAt(codeBlock, 0).foreground() !=
            formatAt(codeBlock, codeBlock.text().indexOf("counter")).foreground());
}

void TestQMarkdownTextEdit::testSqlCodeBlockHighlighting() {
    QMarkdownTextEdit editor;
    editor.setPlainText(QStringLiteral(
        "```sql\nSELECT total - discount AS value;\nSELECT '-- text'; -- comment\n```"));

    const QTextBlock expressionBlock = editor.document()->findBlockByNumber(1);
    const QTextCharFormat defaultFormat =
        formatAt(expressionBlock, expressionBlock.text().indexOf("discount"));
    QCOMPARE(formatAt(expressionBlock, expressionBlock.text().indexOf('-')).foreground(),
             defaultFormat.foreground());

    const QTextBlock stringBlock = editor.document()->findBlockByNumber(2);
    const int stringDash = stringBlock.text().indexOf('-');
    const int commentDash = stringBlock.text().lastIndexOf(QLatin1String("--"));
    QVERIFY(formatAt(stringBlock, stringDash).foreground() !=
            formatAt(stringBlock, commentDash).foreground());
    QCOMPARE(formatAt(stringBlock, commentDash).foreground(),
             formatAt(stringBlock, commentDash + 3).foreground());
}

void TestQMarkdownTextEdit::testForthCommentHighlighting() {
    QMarkdownTextEdit editor;
    editor.setPlainText(QStringLiteral("```forth\n1 2 + \\ comment\n( stack effect ) DUP\n```"));

    const QTextBlock lineComment = editor.document()->findBlockByNumber(1);
    const int slash = lineComment.text().indexOf(QLatin1Char('\\'));
    QVERIFY(formatAt(lineComment, slash).foreground() != formatAt(lineComment, 0).foreground());
    QCOMPARE(formatAt(lineComment, slash).foreground(),
             formatAt(lineComment, lineComment.text().length() - 1).foreground());

    const QTextBlock parenComment = editor.document()->findBlockByNumber(2);
    const int closingParen = parenComment.text().indexOf(QLatin1Char(')'));
    QCOMPARE(formatAt(parenComment, 0).foreground(),
             formatAt(parenComment, closingParen).foreground());
    QVERIFY(formatAt(parenComment, closingParen).foreground() !=
            formatAt(parenComment, parenComment.text().indexOf("DUP")).foreground());
}

void TestQMarkdownTextEdit::testMultilineInlineHighlighting() {
    QMarkdownTextEdit editor;

    editor.setPlainText(QStringLiteral("~~first line\nsecond line\nthird line~~"));
    editor.highlighter()->rehighlight();
    QVERIFY(formatAt(editor.document()->findBlockByNumber(0), 2).fontStrikeOut());
    QVERIFY(formatAt(editor.document()->findBlockByNumber(1), 0).fontStrikeOut());
    QVERIFY(formatAt(editor.document()->findBlockByNumber(2), 0).fontStrikeOut());

    editor.setPlainText(QStringLiteral("**first line\nsecond line**"));
    editor.highlighter()->rehighlight();
    QCOMPARE(formatAt(editor.document()->findBlockByNumber(0), 2).fontWeight(), int(QFont::Bold));
    QCOMPARE(formatAt(editor.document()->findBlockByNumber(1), 0).fontWeight(), int(QFont::Bold));

    editor.setPlainText(QStringLiteral("*first line\nsecond line\nthird line*"));
    editor.highlighter()->rehighlight();
    QVERIFY(formatAt(editor.document()->findBlockByNumber(0), 1).fontItalic());
    QVERIFY(formatAt(editor.document()->findBlockByNumber(1), 0).fontItalic());
    QVERIFY(formatAt(editor.document()->findBlockByNumber(2), 0).fontItalic());

    editor.highlighter()->setHighlightingOptions(MarkdownHighlighter::Underline);
    editor.setPlainText(QStringLiteral("__first line\nsecond line__"));
    editor.highlighter()->rehighlight();
    QVERIFY(formatAt(editor.document()->findBlockByNumber(0), 2).fontUnderline());
    QVERIFY(formatAt(editor.document()->findBlockByNumber(1), 0).fontUnderline());

    editor.setPlainText(QStringLiteral("#1 | ABC [*1]\n#2 | XYZ [*2]\n#3 | XXX [*3]"));
    editor.highlighter()->rehighlight();
    QVERIFY(!formatAt(editor.document()->findBlockByNumber(0), 11).fontItalic());
    QVERIFY(!formatAt(editor.document()->findBlockByNumber(1), 0).fontItalic());
    QVERIFY(!formatAt(editor.document()->findBlockByNumber(2), 0).fontItalic());

    editor.setPlainText(
        QStringLiteral("!!_1) Text\ncontinued\n\n__Test__Broken - because of a missing space after "
                       "the closing \"__\" !!!\ncontinued"));
    editor.highlighter()->rehighlight();
    QVERIFY(!formatAt(editor.document()->findBlockByNumber(0), 3).fontItalic());
    QVERIFY(!formatAt(editor.document()->findBlockByNumber(1), 0).fontItalic());
    QVERIFY(!formatAt(editor.document()->findBlockByNumber(3), 2).fontUnderline());
    QVERIFY(!formatAt(editor.document()->findBlockByNumber(3), 8).fontUnderline());
    QVERIFY(formatAt(editor.document()->findBlockByNumber(4), 0).fontWeight() != int(QFont::Bold));

    editor.setPlainText(QStringLiteral("__foo_bar__"));
    editor.highlighter()->rehighlight();
    QVERIFY(formatAt(editor.document()->firstBlock(), 2).fontUnderline());
    QVERIFY(formatAt(editor.document()->firstBlock(), 6).fontUnderline());
}

void TestQMarkdownTextEdit::testMultilineInlineHighlightingDisabled() {
    QMarkdownTextEdit editor;
    editor.highlighter()->setMultilineInlineHighlightingEnabled(false);

    editor.setPlainText(QStringLiteral("~~first line\nsecond line\nthird line~~"));
    editor.highlighter()->rehighlight();
    QVERIFY(!formatAt(editor.document()->findBlockByNumber(1), 0).fontStrikeOut());
    QVERIFY(!formatAt(editor.document()->findBlockByNumber(2), 0).fontStrikeOut());

    editor.setPlainText(QStringLiteral("**first line\nsecond line**"));
    editor.highlighter()->rehighlight();
    QVERIFY(formatAt(editor.document()->findBlockByNumber(1), 0).fontWeight() != int(QFont::Bold));

    editor.setPlainText(QStringLiteral("*first line\nsecond line\nthird line*"));
    editor.highlighter()->rehighlight();
    QVERIFY(!formatAt(editor.document()->findBlockByNumber(1), 0).fontItalic());
    QVERIFY(!formatAt(editor.document()->findBlockByNumber(2), 0).fontItalic());

    // Turning it back on re-enables multi-line highlighting
    editor.highlighter()->setMultilineInlineHighlightingEnabled(true);
    QVERIFY(formatAt(editor.document()->findBlockByNumber(1), 0).fontItalic());
    QVERIFY(formatAt(editor.document()->findBlockByNumber(2), 0).fontItalic());
}

void TestQMarkdownTextEdit::testWhitespaceMarkerHighlighting() {
    QCOMPARE(int(MarkdownHighlighter::LinkInternal), 34);
    QCOMPARE(int(MarkdownHighlighter::Whitespace), 35);

    QMarkdownTextEdit editor;
    const QColor markerColor(QStringLiteral("#789abc"));
    editor.setPlainText(QStringLiteral("# heading\ttext\u00a0\nplain  "));
    editor.highlighter()->rehighlight();

    const QTextBlock block = editor.document()->firstBlock();
    const int firstSpace = block.text().indexOf(QLatin1Char(' '));
    const int tab = block.text().indexOf(QLatin1Char('\t'));
    const int noBreakSpace = block.text().indexOf(QChar(0x00a0));
    const QTextBlock trailingBlock = block.next();
    const int trailingSpace = trailingBlock.text().lastIndexOf(QStringLiteral("  "));
    const QTextCharFormat headingSpaceFormat = formatAt(block, firstSpace);
    const QTextCharFormat trailingSpaceFormat = formatAt(trailingBlock, trailingSpace);

    editor.highlighter()->setWhitespaceMarkerHighlighting(true, markerColor);

    QCOMPARE(formatAt(block, firstSpace).foreground().color(), markerColor);
    QCOMPARE(formatAt(block, tab).foreground().color(), markerColor);
    QCOMPARE(formatAt(trailingBlock, trailingSpace).foreground().color(), markerColor);
    QCOMPARE(formatAt(trailingBlock, trailingSpace).background(), trailingSpaceFormat.background());
    QCOMPARE(formatAt(block, firstSpace).fontWeight(), headingSpaceFormat.fontWeight());
    QVERIFY(formatAt(block, noBreakSpace).foreground().color() != markerColor);

    editor.setHighlightingEnabled(false);
    QCOMPARE(formatAt(block, firstSpace).foreground().color(), markerColor);
    QVERIFY(formatAt(block, firstSpace).fontWeight() != int(QFont::Bold));

    editor.highlighter()->setWhitespaceMarkerHighlighting(false, markerColor);
    QVERIFY(formatAt(block, firstSpace).foreground().color() != markerColor);
}

void TestQMarkdownTextEdit::testLinkedCheckBoxDetectionInReadOnlyEditor() {
    QMarkdownTextEdit editor;
    editor.setPlainText(
        QStringLiteral("- [ ] [Update contact information](https://example.com/tasks/123)"));
    editor.setReadOnly(true);

    QTextCursor cursor = editor.textCursor();
    cursor.setPosition(3);
    editor.setTextCursor(cursor);

    QVERIFY(Utils::Gui::isCheckBoxAtCursor(&editor));
    QVERIFY(editor.toPlainText().startsWith(QStringLiteral("- [ ]")));

    editor.setReadOnly(false);
    QVERIFY(Utils::Gui::toggleCheckBoxAtCursor(&editor));
    QVERIFY(editor.toPlainText().startsWith(QStringLiteral("- [x]")));
}

void TestQMarkdownTextEdit::testPercentEncodedAttachmentLinkDetection() {
    QMarkdownTextEdit editor;
    const QString label = QStringLiteral("Task 74776: Bulletin authorization plan.md");
    const QString destination =
        QStringLiteral("attachments/Task%2074776%3A%20Bulletin%20authorization%20plan.md");
    const QString markdown =
        QStringLiteral("[") + label + QStringLiteral("](") + destination + QStringLiteral(")");

    QCOMPARE(editor.getMarkdownUrlAtPosition(markdown, 1), destination);
    QCOMPARE(editor.getMarkdownUrlAtPosition(markdown, markdown.indexOf(destination)), destination);
}

void TestQMarkdownTextEdit::testFootnoteNavigationAndHighlighting() {
    QMarkdownTextEdit editor;
    editor.setPlainText(QStringLiteral("Text[^source]\n\n[^source]: Explanation"));
    editor.highlighter()->rehighlight();

    const QTextBlock referenceBlock = editor.document()->firstBlock();
    QVERIFY(formatAt(referenceBlock, referenceBlock.text().indexOf(QStringLiteral("[^source]")))
                .fontUnderline());

    QTextCursor cursor = editor.textCursor();
    cursor.setPosition(referenceBlock.position() +
                       referenceBlock.text().indexOf(QStringLiteral("source")));
    editor.setTextCursor(cursor);
    QVERIFY(editor.openLinkAtCursorPosition());
    QCOMPARE(editor.textCursor().blockNumber(), 2);

    cursor = editor.textCursor();
    cursor.setPosition(cursor.block().position() + 2);
    editor.setTextCursor(cursor);
    QVERIFY(editor.openLinkAtCursorPosition());
    QCOMPARE(editor.textCursor().blockNumber(), 0);
}

void TestQMarkdownTextEdit::testAutoFormatTableAtCursor() {
    QMarkdownTextEdit editor;
    editor.setPlainText(QStringLiteral("| Name|Value|\n|-|-|\n|one|123|\n|longer|4|"));

    QTextCursor cursor = editor.textCursor();
    cursor.setPosition(editor.document()->findBlockByNumber(2).position());
    editor.setTextCursor(cursor);

    QVERIFY(Utils::Gui::autoFormatTableAtCursor(&editor));
    QCOMPARE(editor.toPlainText(), QStringLiteral("| Name   | Value |\n"
                                                  "| ------ | ----- |\n"
                                                  "| one    | 123   |\n"
                                                  "| longer | 4     |"));
    QVERIFY(!Utils::Gui::autoFormatTableAtCursor(&editor));
}
