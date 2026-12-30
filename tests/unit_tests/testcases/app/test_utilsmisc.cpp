#include "test_utilsmisc.h"

#include <QAbstractTextDocumentLayout>
#include <QDir>
#include <QFile>
#include <QPrinter>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QTest>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextFrame>
#include <QTextLayout>
#include <memory>

#include "entities/cloudconnection.h"
#include "entities/notefolder.h"
#include "libraries/md4c/src/md4c-html.h"
#include "services/settingsservice.h"
#include "utils/listutils.h"
#include "utils/misc.h"

using namespace Utils::Misc;

void TestUtilsMisc::initTestCase() {}

void TestUtilsMisc::testDebugInformationAnonymizesConnectionNameAndMail() {
    SettingsService settings;
    const QString key = QStringLiteral("webAppClientService/connectionName");
    const QVariant previousName = settings.value(key);
    const bool hadMail = qEnvironmentVariableIsSet("MAIL");
    const QByteArray previousMail = qgetenv("MAIL");
    const auto restore = qScopeGuard([&] {
        if (previousName.isValid()) {
            settings.setValue(key, previousName);
        } else {
            settings.remove(key);
        }
        if (hadMail) {
            qputenv("MAIL", previousMail);
        } else {
            qunsetenv("MAIL");
        }
    });

    const QString connectionName = QStringLiteral("qownnotes-privacy-test-user-test-host");
    const QByteArray mailPath("/var/spool/mail/privacy-test-user");
    settings.setValue(key, connectionName);
    QVERIFY(qputenv("MAIL", mailPath));

    const auto connectionLine = [&](const QString &value) {
        return prepareDebugInformationLine(key, value, true, QStringLiteral("QString"));
    };
    const auto mailLine = [](const QString &value) {
        return prepareDebugInformationLine(QStringLiteral("MAIL"), value, true);
    };
    const QString anonymized = generateDebugInformation(true, true);
    QVERIFY(anonymized.contains(connectionLine(QStringLiteral("<anonymized>"))));
    QVERIFY(anonymized.contains(mailLine(QStringLiteral("<anonymized>"))));
    QVERIFY(!anonymized.contains(connectionName));
    QVERIFY(!anonymized.contains(QString::fromLatin1(mailPath)));

    const QString raw = generateDebugInformation(true, false);
    QVERIFY(raw.contains(connectionLine(connectionName)));
    QVERIFY(raw.contains(mailLine(QString::fromLatin1(mailPath))));
}

void TestUtilsMisc::testDebugInformationAnonymizesCloudAndCalendarDetails() {
    const QString serverUrl = QStringLiteral("https://private-cloud.example.test/nextcloud");
    const QString cloudUser = QStringLiteral("private-cloud-user");
    CloudConnection connection;
    connection.setName(QStringLiteral("Private Cloud"));
    connection.setServerUrl(serverUrl);
    connection.setUsername(cloudUser);
    QVERIFY(connection.store());
    const auto removeConnection = qScopeGuard([&] { connection.remove(); });

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    NoteFolder folder;
    folder.setLocalPath(directory.path());
    folder.setCloudConnectionId(connection.getId());
    QVERIFY(folder.store());
    const auto removeFolder = qScopeGuard([&] { folder.remove(); });

    const QString error = QStringLiteral("Host private-cloud.example.test not found");
    const QString errorKey = QStringLiteral("ownCloudInfo/connectionErrorMessage");
    const QString calendarUrl = QStringLiteral("https://private-dav.example.test/calendars/");
    const QString calendarName = QStringLiteral("Private Calendar");
    const QVariantMap privateSettings = {
        {QStringLiteral("ownCloud/serverUrl"), serverUrl},
        {QStringLiteral("ownCloud/userName"), cloudUser},
        {QStringLiteral("ownCloud/todoCalendarCalDAVServerUrl"), calendarUrl},
        {QStringLiteral("ownCloud/todoCalendarCalDAVUsername"), QStringLiteral("private-dav-user")},
        {QStringLiteral("ownCloud/todoCalendarUrlList"),
         QStringList{calendarUrl + QStringLiteral("work"), calendarUrl + QStringLiteral("home")}},
        {QStringLiteral("ownCloud/todoCalendarDisplayNameList"),
         QStringList{calendarName, QStringLiteral("Other Private Calendar")}},
        {QStringLiteral("ownCloud/todoCalendarEnabledList"), QStringList{calendarName}},
        {QStringLiteral("ownCloud/todoCalendarEnabledUrlList"),
         QStringList{calendarUrl + QStringLiteral("work")}},
        {QStringLiteral("TodoDialog/todoListSelectorSelectedItem"), calendarName},
        {errorKey, error},
    };
    const QString appIsValidKey = QStringLiteral("ownCloudInfo/appIsValid");
    const QString serverVersionKey = QStringLiteral("ownCloudInfo/serverVersion");
    const QVariantMap diagnosticSettings = {
        {QStringLiteral("currentNoteFolderId"), folder.getId()},
        {QStringLiteral("ownCloud/todoCalendarBackend"), 1},
        {appIsValidKey, false},
        {serverVersionKey, QStringLiteral("31.0.1")},
    };
    SettingsService settings;
    QVariantMap previousSettings;
    const auto restore = qScopeGuard([&] {
        for (auto it = previousSettings.cbegin(); it != previousSettings.cend(); ++it) {
            if (it.value().isValid()) {
                settings.setValue(it.key(), it.value());
            } else {
                settings.remove(it.key());
            }
        }
    });
    const auto applySettings = [&](const QVariantMap &values) {
        for (auto it = values.cbegin(); it != values.cend(); ++it) {
            previousSettings.insert(it.key(), settings.value(it.key()));
            settings.setValue(it.key(), it.value());
        }
    };
    applySettings(privateSettings);
    applySettings(diagnosticSettings);

    const QString anonymized = generateDebugInformation(true, true);
    const QString raw = generateDebugInformation(true, false);
    const QString placeholder = QStringLiteral("<anonymized>");
    const QString urlLabel = QStringLiteral("serverUrl");
    QCOMPARE(raw.count(prepareDebugInformationLine(urlLabel, serverUrl, true)), 2);
    QVERIFY(anonymized.count(prepareDebugInformationLine(urlLabel, placeholder, true)) >= 2);
    const QString errorLabel = QStringLiteral("connectionErrorMessage");
    QVERIFY(raw.contains(prepareDebugInformationLine(errorLabel, error, true)));
    QVERIFY(anonymized.contains(prepareDebugInformationLine(errorLabel, placeholder, true)));
    for (auto it = privateSettings.cbegin(); it != privateSettings.cend(); ++it) {
        const bool isList = it.value().typeId() == QMetaType::QStringList;
        const QStringList values =
            isList ? it.value().toStringList() : QStringList{it.value().toString()};
        const QString type = QString::fromLatin1(it.value().typeName());
        const QString masked =
            isList ? QStringLiteral("<anonymized string list with %1 item(s)>").arg(values.size())
                   : placeholder;
        QVERIFY(raw.contains(
            prepareDebugInformationLine(it.key(), values.join(QStringLiteral(", ")), true, type)));
        QVERIFY(anonymized.contains(prepareDebugInformationLine(it.key(), masked, true, type)));
        for (const QString &value : values) {
            QVERIFY(!anonymized.contains(value));
        }
    }
    QVERIFY(anonymized.contains(QStringLiteral("**appIsValid**: `no`")));
    QVERIFY(anonymized.contains(QStringLiteral("**ownCloud/todoCalendarBackend** (int): `1`")));
    settings.setValue(appIsValidKey, true);
    const QString anonymizedSuccess = generateDebugInformation(true, true);
    QVERIFY(anonymizedSuccess.contains(QStringLiteral("**appIsValid**: `yes`")));
    QVERIFY(anonymizedSuccess.contains(QStringLiteral("**serverVersion**: `31.0.1`")));
}

void TestUtilsMisc::testDocumentForPDFExport_data() {
    QTest::addColumn<int>("resolution");
    QTest::addColumn<bool>("landscape");
    QTest::addColumn<QMarginsF>("margins");
    QTest::addColumn<bool>("html");

    QTest::newRow("plain-10mm") << 96 << false << QMarginsF(10, 10, 10, 10) << false;
    QTest::newRow("html-high-resolution") << 1200 << false << QMarginsF(10, 10, 10, 10) << true;
    QTest::newRow("landscape-asymmetric") << 300 << true << QMarginsF(5, 12, 20, 8) << true;
    QTest::newRow("zero-margins") << 1200 << false << QMarginsF() << false;
}

void TestUtilsMisc::testDocumentForPDFExport() {
    QFETCH(int, resolution);
    QFETCH(bool, landscape);
    QFETCH(QMarginsF, margins);
    QFETCH(bool, html);

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QPrinter printer(QPrinter::HighResolution);
    printer.setOutputFormat(QPrinter::PdfFormat);
    printer.setResolution(resolution);
    printer.setPageSize(QPageSize(QPageSize::A4));
    printer.setPageOrientation(landscape ? QPageLayout::Landscape : QPageLayout::Portrait);
    printer.setPageMargins(margins, QPageLayout::Millimeter);
    printer.setOutputFileName(directory.filePath(QStringLiteral("export.pdf")));
    const QPageLayout originalPageLayout = printer.pageLayout();

    QTextDocument source;
    source.setDefaultFont(QFont(QStringLiteral("Sans Serif"), 12));
    const QString text = QStringLiteral("Margin regression test\n").repeated(200);
    if (html) {
        source.setHtml(
            QStringLiteral("<p>%1</p>")
                .arg(text.toHtmlEscaped().replace(QLatin1Char('\n'), QStringLiteral("<br>"))));
    } else {
        source.setPlainText(text);
    }
    QTextLayout::FormatRange highlight;
    highlight.start = 0;
    highlight.length = 6;
    highlight.format.setForeground(Qt::red);
    source.firstBlock().layout()->setFormats({highlight});
    const QSizeF originalPageSize = source.pageSize();
    const qreal originalMargin = source.documentMargin();
    const QString originalHtml = source.toHtml();

    std::unique_ptr<QTextDocument> document(createDocumentForPDFExport(&source, &printer));
    QCOMPARE(document->pageSize(), printer.pageRect(QPrinter::DevicePixel).size());
    QCOMPARE(document->documentLayout()->paintDevice(), &printer);
    const QTextFrameFormat rootFormat = document->rootFrame()->frameFormat();
    QCOMPARE(rootFormat.leftMargin(), 0.0);
    QCOMPARE(rootFormat.rightMargin(), 0.0);
    QCOMPARE(rootFormat.topMargin(), 0.0);
    QCOMPARE(rootFormat.bottomMargin(), 0.0);
    QCOMPARE(document->defaultFont(), source.defaultFont());
    QCOMPARE(document->toPlainText(), source.toPlainText());
    const auto formats = document->firstBlock().layout()->formats();
    QCOMPARE(formats.size(), 1);
    QCOMPARE(formats.first().format.foreground().color(), QColor(Qt::red));
    QVERIFY(document->pageCount() > 1);
    QCOMPARE(document->documentLayout()->blockBoundingRect(document->firstBlock()).left(), 0.0);

    document->print(&printer);
    QFile pdf(printer.outputFileName());
    QVERIFY(pdf.open(QIODevice::ReadOnly));
    QVERIFY(pdf.read(5) == QByteArray("%PDF-"));
    QVERIFY(printer.pageLayout() == originalPageLayout);
    QCOMPARE(source.pageSize(), originalPageSize);
    QCOMPARE(source.documentMargin(), originalMargin);
    QCOMPARE(source.toHtml(), originalHtml);
    QCOMPARE(source.documentLayout()->paintDevice(), nullptr);
}

void TestUtilsMisc::testRemoveIfStartsWith() {
    QString s = QStringLiteral("--*--testString");
    QString result = removeIfStartsWith(s, QStringLiteral("--*--"));
    QString expected = QStringLiteral("testString");
    QVERIFY(result == expected);
}

void TestUtilsMisc::testRemoveIfEndsWith() {
    QString s = QStringLiteral("testString--*--");
    QString result = removeIfEndsWith(s, QStringLiteral("--*--"));
    QString expected = QStringLiteral("testString");
    QVERIFY(result == expected);
}

void TestUtilsMisc::testPrependIfDoesNotStartWith() {
    QString s = QStringLiteral("testString");
    QString result = prependIfDoesNotStartWith(s, QStringLiteral("--*--"));
    QString expected = QStringLiteral("--*--testString");
    QVERIFY(result == expected);
}

void TestUtilsMisc::testAppendIfDoesNotEndWith() {
    QString s = QStringLiteral("testString");
    QString result = appendIfDoesNotEndWith(s, QStringLiteral("--*--"));
    QString expected = QStringLiteral("testString--*--");
    QVERIFY(result == expected);
}

void TestUtilsMisc::testStartDetachedProcess() {
#ifdef Q_OS_UNIX
    auto result = startDetachedProcess("pwd", {});
    QVERIFY2(result == true, "Failed to start detached process");
#else
    QSKIP("This test is skipped on non unix OS");
#endif
}

void TestUtilsMisc::testPrepareRestartApplicationArguments() {
    const QStringList arguments{QStringLiteral("QOwnNotes"), QStringLiteral("--portable"),
                                QStringLiteral("--clear-settings"),
                                QStringLiteral("--clear-settings")};
    const QStringList expected{QStringLiteral("--portable")};

    QCOMPARE(prepareRestartApplicationArguments(arguments), expected);

    const QStringList multipleInstanceArguments{QStringLiteral("QOwnNotes"),
                                                QStringLiteral("--allow-multiple-instances")};
    const QStringList multipleInstanceExpected{QStringLiteral("--allow-multiple-instances")};
    QCOMPARE(prepareRestartApplicationArguments(multipleInstanceArguments),
             multipleInstanceExpected);
    QVERIFY(prepareRestartApplicationArguments({}).isEmpty());
}

void TestUtilsMisc::testShorten() {
    QString s = QStringLiteral("A Long test string with lots of words");
    const auto result = shorten(s, 10);
    QString expected = QStringLiteral("A Long ...");
    QVERIFY(result == expected);
}

void TestUtilsMisc::testCycleTextCase() {
    // test empty string
    QString s = "";
    QString result = cycleTextCase(s);
    QString expected = "";
    QVERIFY(result == expected);

    // lower
    s = "lower case sentence";
    result = cycleTextCase(s);
    expected = "LOWER CASE SENTENCE";
    QVERIFY(result == expected);

    // upper
    s = "LOWER CASE SENTENCE";
    result = cycleTextCase(s);
    expected = "Lower Case Sentence";
    QVERIFY(result == expected);

    // start case
    s = "Lower Case Sentence";
    result = cycleTextCase(s);
    expected = "Lower case sentence";
    QVERIFY(result == expected);

    // sentence case
    s = "Lower case sentence";
    result = cycleTextCase(s);
    expected = "lower case sentence";
    QVERIFY(result == expected);

    // random 1
    s = "LOWER CASE Sentence";
    result = cycleTextCase(s);
    expected = "lower case sentence";
    QVERIFY(result == expected);

    // random 2
    s = "lower CASE Sentence";
    result = cycleTextCase(s);
    expected = "lower case sentence";
    QVERIFY(result == expected);
}

void TestUtilsMisc::testHtmlToMarkdown() {
    QString html = "<head><meta charset=\"utf-8\"></head>";
    html += "<script>script</script>";
    html += "<style>style</style>";
    html += "<h1>Heading <em>italic</em></h1>";
    html += "<h2>Heading <strong>italic</strong></h2>";
    html += "<h3>Heading <em>italic</em></h3>";
    html += "<h4>Heading <em>italic</em></h4>";
    html += "<h5>Heading <em>italic</em></h5>";
    html += "<h6>Heading <em>italic</em></h6>";
    html += "<code>hello</code>";
    html += "<i>hello</i>";

    QString result = htmlToMarkdown(html);

    // Check that all expected elements are present
    QVERIFY(result.contains("# Heading *italic*"));
    QVERIFY(result.contains("## Heading **italic**"));
    QVERIFY(result.contains("### Heading *italic*"));
    QVERIFY(result.contains("#### Heading *italic*"));
    QVERIFY(result.contains("##### Heading *italic*"));
    QVERIFY(result.contains("###### Heading *italic*"));
    QVERIFY(result.contains("hello"));
    QVERIFY(!result.contains("<script>"));
    QVERIFY(!result.contains("<style>"));
    QVERIFY(!result.contains("<head>"));
}

void TestUtilsMisc::testHtmlToMarkdownTables() {
    QString html = R"(
<table>
    <tr>
        <th>Name</th>
        <th>Age</th>
        <th>City</th>
    </tr>
    <tr>
        <td>John</td>
        <td>30</td>
        <td>New York</td>
    </tr>
    <tr>
        <td>Jane</td>
        <td>25</td>
        <td>London</td>
    </tr>
</table>
)";

    QString result = htmlToMarkdown(html);

    // Check for table structure
    QVERIFY(result.contains("| Name | Age | City |"));
    QVERIFY(result.contains("| --- | --- | --- |"));
    QVERIFY(result.contains("| John | 30 | New York |"));
    QVERIFY(result.contains("| Jane | 25 | London |"));
}

void TestUtilsMisc::testHtmlToMarkdownTableSpecialChars() {
    QString html = R"(
<table>
    <tr>
        <th>Operator</th>
        <th>Description</th>
    </tr>
    <tr>
        <td>|</td>
        <td>Pipe operator</td>
    </tr>
    <tr>
        <td>||</td>
        <td>Logical OR</td>
    </tr>
</table>
)";

    QString result = htmlToMarkdown(html);

    // Pipes should be escaped in table cells
    QVERIFY(result.contains("| Operator | Description |"));
    QVERIFY(result.contains("\\|"));
}

void TestUtilsMisc::testHtmlToMarkdownImages() {
    QCOMPARE(htmlToMarkdown(QStringLiteral("<img src=\"https://a.com/1.png\">")),
             QStringLiteral("![](https://a.com/1.png)"));
    QCOMPARE(htmlToMarkdown(QStringLiteral("<img src='https://a.com/1.png'>")),
             QStringLiteral("![](https://a.com/1.png)"));
    QCOMPARE(htmlToMarkdown(QStringLiteral("<img src=\"https://a.com/1.png\" alt=\"Alt\">")),
             QStringLiteral("![Alt](https://a.com/1.png)"));
    QCOMPARE(
        htmlToMarkdown(QStringLiteral("<img alt='Alt' width=\"5\" src='https://a.com/1.png'>")),
        QStringLiteral("![Alt](https://a.com/1.png)"));
    QCOMPARE(htmlToMarkdown(QStringLiteral("<img src=\"https://a.com/1.png\" alt=\"\">")),
             QStringLiteral("![](https://a.com/1.png)"));

    // Lazy loading attributes like "data-src" must not be taken for the "src" attribute
    QCOMPARE(htmlToMarkdown(QStringLiteral(
                 "<img data-src=\"https://a.com/lazy.png\" src=\"https://a.com/1.png\">")),
             QStringLiteral("![](https://a.com/1.png)"));
    QCOMPARE(htmlToMarkdown(QStringLiteral(
                 "<img src=\"https://a.com/1.png\" data-src=\"https://a.com/lazy.png\">")),
             QStringLiteral("![](https://a.com/1.png)"));

    // Html entities in urls are decoded
    QCOMPARE(htmlToMarkdown(QStringLiteral("<img src=\"https://a.com/1.png?a=1&amp;b=2\">")),
             QStringLiteral("![](https://a.com/1.png?a=1&b=2)"));
}

void TestUtilsMisc::testHtmlToMarkdownSimilarTagNames() {
    // Tags like "<br>" or "<body>" must not be taken for "<b>"
    QCOMPARE(htmlToMarkdown(QStringLiteral("First line<br>Second line with <b>bold</b> text")),
             QStringLiteral("First line\nSecond line with **bold** text"));
    QCOMPARE(htmlToMarkdown(QStringLiteral(
                 "<html><body><p>Text with <b class=\"x\">bold</b> words</p></body></html>")),
             QStringLiteral("Text with **bold** words"));

    // "<input>" is not "<i>" and "<embed>" is not "<em>"
    QCOMPARE(htmlToMarkdown(QStringLiteral("<input type=\"checkbox\"> Task with <i>italic</i>")),
             QStringLiteral("Task with *italic*"));
    QCOMPARE(htmlToMarkdown(QStringLiteral("<embed src=\"a.mp4\">Text with <em>italic</em>")),
             QStringLiteral("Text with *italic*"));

    // "<ul>" is not "<u>" and "<span>" is not "<s>"
    QCOMPARE(htmlToMarkdown(QStringLiteral("<ul><li>Item</li></ul><p>Text <u>underline</u></p>")),
             QStringLiteral("- Item\n\nText _underline_"));
    QCOMPARE(htmlToMarkdown(QStringLiteral("<span>Price</span> <s>10</s> <span>5</span>")),
             QStringLiteral("Price ~~10~~ 5"));

    // "<link>" is not "<li>"
    QCOMPARE(
        htmlToMarkdown(QStringLiteral("<link href=\"a.css\"><p>Text</p><ul><li>Item</li></ul>")),
        QStringLiteral("Text\n\n- Item"));

    // "<picture>" is not "<p>"
    QCOMPARE(htmlToMarkdown(
                 QStringLiteral("<picture><img src=\"https://a.com/1.png\"></picture><p>Text</p>")),
             QStringLiteral("![](https://a.com/1.png)\n\nText"));
}

void TestUtilsMisc::testHtmlToMarkdownLinks() {
    QCOMPARE(htmlToMarkdown(QStringLiteral(
                 "<address data-href=\"/wrong\">See <a href=\"/right\">here</a></address>")),
             QStringLiteral("See [here](/right)"));
    QCOMPARE(htmlToMarkdown(QStringLiteral("<a data-href=\"/wrong\" href=\"/right\">here</a>")),
             QStringLiteral("[here](/right)"));
    QCOMPARE(htmlToMarkdown(QStringLiteral(
                 "<a title='Text href=\"/wrong\"' href=\"/right\" aria-label=\"a > b\">here</a>")),
             QStringLiteral("[here](/right)"));
}

static QString renderMarkdown(const QString &markdown) {
    const QByteArray data = markdown.toUtf8();
    QByteArray html;
    md_html(
        data.constData(), MD_SIZE(data.size()),
        [](const MD_CHAR *text, MD_SIZE size, void *userData) {
            static_cast<QByteArray *>(userData)->append(text, int(size));
        },
        &html, MD_DIALECT_GITHUB, 0);

    return QString::fromUtf8(html);
}

void TestUtilsMisc::testHtmlToMarkdownCodeBlocks() {
    // Indentation, blank lines and special characters of code have to be kept
    QCOMPARE(htmlToMarkdown(QStringLiteral(
                 "<p>Text</p><pre><code>#include &lt;stdio.h&gt;\n\n\nint main() {\n    return "
                 "0;\n}\n</code></pre><p>More</p>")),
             QStringLiteral("Text\n\n```\n#include <stdio.h>\n\n\nint main() {\n    return 0;\n}\n"
                            "```\n\nMore"));

    // The first line can be indented too and the language is used
    QCOMPARE(htmlToMarkdown(QStringLiteral("<pre class=\"x\"><code class=\"hljs language-python\">"
                                           "\n    if a &lt; b:\n        pass\n</code></pre>")),
             QStringLiteral("```python\n    if a < b:\n        pass\n```"));

    // Tags of a syntax highlighter are removed and not converted to Markdown
    QCOMPARE(
        htmlToMarkdown(QStringLiteral("<pre><b>if</b> x:\n    <a href=\"/print\">print</a>(<span "
                                      "class=\"s\">&quot;a&quot;</span>)</pre>")),
        QStringLiteral("```\nif x:\n    print(\"a\")\n```"));

    // Lines can also be separated by tags
    QCOMPARE(htmlToMarkdown(QStringLiteral("<pre>a {<br>  b<br/>}</pre>")),
             QStringLiteral("```\na {\n  b\n}\n```"));
    QCOMPARE(htmlToMarkdown(QStringLiteral(
                 "<pre><code><div>a {<br></div><div><span>  b</span><br></div><div>}<br></div>"
                 "</code></pre>")),
             QStringLiteral("```\na {\n  b\n}\n```"));

    // Existing Markdown code blocks are kept, but other "```" are normal text
    QCOMPARE(htmlToMarkdown(QStringLiteral("Text\n```\n  <b>code</b> &lt;\n```\n<b>bold</b>")),
             QStringLiteral("Text\n```\n  <b>code</b> &lt;\n```\n**bold**"));
    QCOMPARE(htmlToMarkdown(QStringLiteral("Between ``` and <b>bold</b> &lt; ```")),
             QStringLiteral("Between ``` and **bold** < ```"));

    // Their fences can be indented by up to three spaces or be longer
    const QString indentedCodeBlock =
        QStringLiteral("  ```html\n  <b>literal</b> &lt;\n    `a`\n   ```");
    QCOMPARE(htmlToMarkdown(indentedCodeBlock), indentedCodeBlock);
    QCOMPARE(htmlToMarkdown(QStringLiteral("<b>Text</b>\n\n") + indentedCodeBlock +
                            QStringLiteral("\n<b>bold</b>")),
             QStringLiteral("**Text**\n\n") + indentedCodeBlock + QStringLiteral("\n**bold**"));
    const QString longerCodeBlock =
        QStringLiteral("````\n<b>1</b>\n```\n<b>2</b>\n```\n<b>3</b>\n````");
    QCOMPARE(htmlToMarkdown(longerCodeBlock), longerCodeBlock);

    // Only a line with nothing but the fence closes a code block
    const QString codeBlockWithInfoLine =
        QStringLiteral("````html\n````example\n<b>literal</b>\n````");
    QCOMPARE(htmlToMarkdown(codeBlockWithInfoLine), codeBlockWithInfoLine);
    const QString codeBlockWithBackticks =
        QStringLiteral("```\n<b>1</b> inline```marker\n<b>2</b>\n``` \t");
    QCOMPARE(htmlToMarkdown(codeBlockWithBackticks + QStringLiteral("\n<b>bold</b>")),
             codeBlockWithBackticks + QStringLiteral("\n**bold**"));
    const QString codeBlockWithTildes = QStringLiteral("~~~\n<pre>\n```\n~~~");
    QCOMPARE(htmlToMarkdown(codeBlockWithTildes + QStringLiteral("\n<pre>a</pre>")),
             codeBlockWithTildes + QStringLiteral("\n\n```\na\n```"));

    // A fence that isn't closed or that belongs to the code of a pre block doesn't protect the
    // text after it
    QCOMPARE(htmlToMarkdown(QStringLiteral("````\n<b>1</b>\n```\n<b>2</b>\n```")),
             QStringLiteral("````\n**1**\n```\n<b>2</b>\n```"));
    QCOMPARE(htmlToMarkdown(
                 QStringLiteral("<pre>\n```js\na\n```</pre>\n<b>bold</b>\n<pre>b\n```\n</pre>")),
             QStringLiteral("````\n```js\na\n```\n````\n\n**bold**\n\n````\nb\n```\n````"));

    // Text that looks like an internal placeholder isn't replaced
    QCOMPARE(htmlToMarkdown(
                 QStringLiteral("<p>___CODE_BLOCK_PLACEHOLDER_0___ 0; &#0;0;</p><pre>first</pre>")),
             QStringLiteral("___CODE_BLOCK_PLACEHOLDER_0___ 0; &#0;0;\n\n```\nfirst\n```"));

    // The code must not be able to close its own code block
    const QString nestedCodeBlock =
        htmlToMarkdown(QStringLiteral("<pre>Text\n~~~\n```\na &lt; b\n```\n~~~</pre><p>More</p>"));
    QCOMPARE(nestedCodeBlock,
             QStringLiteral("````\nText\n~~~\n```\na < b\n```\n~~~\n````\n\nMore"));
    QCOMPARE(renderMarkdown(nestedCodeBlock),
             QStringLiteral("<pre><code>Text\n~~~\n```\na < b\n```\n~~~\n</code></pre>\n"
                            "<p>More</p>\n"));
}

void TestUtilsMisc::testHtmlToMarkdownEntities() {
    QCOMPARE(htmlToMarkdown(QStringLiteral("<p>Use <code>&lt;div&gt;</code> if a &lt; b</p>")),
             QStringLiteral("Use `<div>` if a < b"));

    // Entities must only be decoded once
    QCOMPARE(htmlToMarkdown(QStringLiteral("<code>&amp;lt;</code> is &lt;")),
             QStringLiteral("`&lt;` is <"));

    QCOMPARE(htmlToMarkdown(QStringLiteral("caf&eacute;&nbsp;&mdash; &#39;x&#x27; &unknown; &")),
             QString::fromUtf8("caf\xC3\xA9 \xE2\x80\x94 'x' &unknown; &"));
    QCOMPARE(htmlToMarkdown(QStringLiteral("&#128512; &#x1F600;")),
             QString::fromUtf8("\xF0\x9F\x98\x80 \xF0\x9F\x98\x80"));
}

void TestUtilsMisc::testReplaceRemoteMarkdownImages() {
    const QString markdown = QStringLiteral(
        "Text ![Alt](https://a.com/1.png) more\n"
        "![](http://b.com/2.png?x=1&y=2)\n"
        "![local](media/3.png) [link](https://c.com)\n"
        "![](data:image/png;base64,iVBORw0KGgo=)\n"
        "![fail](https://a.com/fail.png)");

    QStringList calls;
    const QString result = replaceRemoteMarkdownImages(
        markdown, [&calls](const QString &altText, const QString &url) -> QString {
            calls << altText + QStringLiteral("|") + url;

            if (url.contains(QLatin1String("fail"))) {
                return {};
            }

            return QStringLiteral("![%1](media/%2)").arg(altText).arg(calls.count());
        });

    const QStringList expectedCalls{
        QStringLiteral("Alt|https://a.com/1.png"),
        QStringLiteral("|http://b.com/2.png?x=1&y=2"),
        QStringLiteral("|data:image/png;base64,iVBORw0KGgo="),
        QStringLiteral("fail|https://a.com/fail.png"),
    };
    QCOMPARE(calls, expectedCalls);

    QCOMPARE(result, QStringLiteral("Text ![Alt](media/1) more\n"
                                    "![](media/2)\n"
                                    "![local](media/3.png) [link](https://c.com)\n"
                                    "![](media/3)\n"
                                    "![fail](https://a.com/fail.png)"));
}

void TestUtilsMisc::testParseTaskList() {
    const auto listTag = QStringLiteral("<li style=\"list-style-type:square\">");
    const QString &t1 = "<li> [ ] task 1</li>";
    const QString &r1 = parseTaskList(t1, true);
    QString expec = listTag +
                    " <a class=\"task-list-item-checkbox\" "
                    "href=\"checkbox://_0\">&#9744;</a> task 1</li>";
    QVERIFY(r1 == expec);

    const QString &t2 = "<li> [x] task 2</li>";
    const QString &r2 = parseTaskList(t2, true);
    expec = listTag +
            " <a class=\"task-list-item-checkbox\" "
            "href=\"checkbox://_0\">&#9745;</a> task 2</li>";
    QVERIFY(r2 == expec);

    const QString &t3 = "<li> [x] task 3</li>";
    const QString &r3 = parseTaskList(t3, false);
    expec = listTag + " &#9745; task 3</li>";
    QVERIFY(r3 == expec);

    const QString &t4 = "<li> [ ] task 4</li>";
    const QString &r4 = parseTaskList(t4, false);
    expec = listTag + " &#9744; task 4</li>";
    QVERIFY(r4 == expec);
}

void TestUtilsMisc::testToggleCheckboxesDoesNotCreateCheckboxListItems() {
    const QString input = QStringLiteral("- item\nplain line\n1. ordered item\n* [x] done");
    const QString expected = QStringLiteral("- item\nplain line\n1. ordered item\n* [-] done");

    QCOMPARE(Utils::ListUtils::toggleCheckboxes(input), expected);
}

void TestUtilsMisc::testSetCheckboxState() {
    using Utils::ListUtils::CheckboxState;
    using Utils::ListUtils::setCheckboxState;

    const QString plainLines = QStringLiteral("\n- plain\n[x] text\n- [x](link)");
    const QString input =
        QStringLiteral("- [ ] todo\u2029\t* [X]   done\n12. [-] skipped\n+ [x]") + plainLines;
    const QString checked =
        QStringLiteral("- [x] todo\n\t* [X]   done\n12. [x] skipped\n+ [x]") + plainLines;
    const QString unchecked =
        QStringLiteral("- [ ] todo\n\t* [ ]   done\n12. [ ] skipped\n+ [ ]") + plainLines;
    const QString disabled =
        QStringLiteral("- [-] todo\n\t* [-]   done\n12. [-] skipped\n+ [-]") + plainLines;

    QCOMPARE(setCheckboxState(input, CheckboxState::Checked), checked);
    QCOMPARE(setCheckboxState(input, CheckboxState::Unchecked), unchecked);
    QCOMPARE(setCheckboxState(input, CheckboxState::Disabled), disabled);
    QCOMPARE(setCheckboxState(checked, CheckboxState::Checked), checked);
    QCOMPARE(setCheckboxState(unchecked, CheckboxState::Unchecked), unchecked);
    QCOMPARE(setCheckboxState(disabled, CheckboxState::Disabled), disabled);
}

void TestUtilsMisc::testUnescapeHtml() {
    QString html = "<h1>hello</h1>\n<p>hello</p>";
    QString result = unescapeHtml(html);
    QString expected = "hello\n\n\nhello";
    QVERIFY(result == expected);
}

void TestUtilsMisc::testHtmlSpecialChars() {
    QString str = "& \" \' < >";
    QString result = htmlspecialchars(str);
    QString expected = "&amp; &quot; &apos; &lt; &gt;";
    QVERIFY(result == expected);
}

void TestUtilsMisc::testToHumanReadableByteSize() {
    qint64 bytes = 8712492;
    QString result = toHumanReadableByteSize(bytes);
    QString expected = "8.31 MB";
    QVERIFY(result == expected);
}

void TestUtilsMisc::testTransformEvernoteImportCodeBlock() {
    QString content = R"(<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE en-export SYSTEM "http://xml.evernote.com/pub/evernote-export2.dtd">
<en-export export-date="20181021T174838Z" application="Evernote/Windows" version="6.x">
<note><title>test</title><content><![CDATA[<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE en-note SYSTEM "http://xml.evernote.com/pub/enml2.dtd">

<en-note><div>This is a test note with some code blocks</div><div style="box-sizing: border-box; padding: 8px; font-family: Monaco, Menlo, Consolas, &quot;Courier New&quot;, monospace; font-size: 12px; color: rgb(51, 51, 51); border-radius: 4px; background-color: rgb(251, 250, 248); border: 1px solid rgba(0, 0, 0, 0.15);-en-codeblock:true;"><div>&lt;?php</div><div><br/></div><div>phpinfo();</div><div><br/></div><div>?&gt;</div></div><div><br/></div></en-note>]]></content><created>20181021T111619Z</created><updated>20181021T111738Z</updated><note-attributes><author>myemail@example.com</author><source>desktop.win</source><source-application>evernote.win32</source-application></note-attributes></note></en-export>
)";

    QVERIFY(testEvernoteImportText(content) == R"(This is a test note with some code blocks

```
<?php

phpinfo();

?>
```)");
}

void TestUtilsMisc::testTransformEvernoteImportCodeBlock2() {
    QString content = R"(<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE en-export SYSTEM "http://xml.evernote.com/pub/evernote-export2.dtd">
<en-export export-date="20181029T161628Z" application="Evernote/Windows" version="6.x">
<note><title>File manager</title><content><![CDATA[<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE en-note SYSTEM "http://xml.evernote.com/pub/enml2.dtd">

<en-note><div><br/></div><div style="-en-codeblock: true; box-sizing: border-box; padding: 8px; font-family: Monaco, Menlo, Consolas, &quot;Courier New&quot;, monospace; font-size: 12px; color: rgb(51, 51, 51); border-top-left-radius: 4px; border-top-right-radius: 4px; border-bottom-right-radius: 4px; border-bottom-left-radius: 4px; background-color: rgb(251, 250, 248); border: 1px solid rgba(0, 0, 0, 0.14902); background-position: initial initial; background-repeat: initial initial;"><div>&nbsp; &nbsp; /**</div><div>&nbsp; &nbsp; &nbsp;* Gets the configuration path depending on the operation system</div><div>&nbsp; &nbsp; &nbsp;*</div><div>&nbsp; &nbsp; &nbsp;* @return bool|string</div><div>&nbsp; &nbsp; &nbsp;*/</div><div>&nbsp; &nbsp; private static function getConfigPath()</div><div>&nbsp; &nbsp; {</div><div>&nbsp; &nbsp; &nbsp; &nbsp; $file_manager = new pm_ServerFileManager();</div><div>&nbsp; &nbsp; &nbsp; &nbsp; if ($file_manager-&gt;fileExists(&apos;/etc/httpd/conf.d/pagespeed.conf&apos;)) {</div><div>&nbsp; &nbsp; &nbsp; &nbsp; &nbsp; &nbsp; // CentOS</div><div>&nbsp; &nbsp; &nbsp; &nbsp; &nbsp; &nbsp; return &apos;/etc/httpd/conf.d/pagespeed.conf&apos;;</div><div>&nbsp; &nbsp; &nbsp; &nbsp; } elseif ($file_manager-&gt;fileExists(&apos;/etc/apache2/mods-available/pagespeed.conf&apos;)) {</div><div>&nbsp; &nbsp; &nbsp; &nbsp; &nbsp; &nbsp; // Ubuntu</div><div>&nbsp; &nbsp; &nbsp; &nbsp; &nbsp; &nbsp; return &apos;/etc/apache2/mods-available/pagespeed.conf&apos;;</div><div>&nbsp; &nbsp; &nbsp; &nbsp; }</div><div>&nbsp; &nbsp; &nbsp; &nbsp; return false;</div><div>&nbsp; &nbsp; }</div></div><div><br/></div></en-note>]]></content><created>20170703T093015Z</created><updated>20170703T093022Z</updated><note-attributes><author>myemail@domain.com</author><source>desktop.win</source><source-application>evernote.win32</source-application></note-attributes></note></en-export>
)";

    QVERIFY(testEvernoteImportText(content) == R"(```
    /**

* Gets the configuration path depending on the operation system

*

* @return bool|string

*/

private static function getConfigPath()

{

$file_manager = new pm_ServerFileManager();

if ($file_manager->fileExists('/etc/httpd/conf.d/pagespeed.conf')) {

// CentOS

return '/etc/httpd/conf.d/pagespeed.conf';

} elseif ($file_manager->fileExists('/etc/apache2/mods-available/pagespeed.conf')) {

// Ubuntu

return '/etc/apache2/mods-available/pagespeed.conf';

}

return false;

}
```)");
}

void TestUtilsMisc::testTransformEvernoteImportRussian() {
    QString content = R"(<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE en-export SYSTEM "http://xml.evernote.com/pub/evernote-export2.dtd">
<en-export export-date="20191111T145250Z" application="Evernote/Windows" version="6.x">
<note><title>15-3.1</title><content><![CDATA[<?xml version="1.0" encoding="UTF-8"?><!DOCTYPE en-note SYSTEM "http://xml.evernote.com/pub/enml2.dtd"><en-note style="word-wrap: break-word; -webkit-nbsp-mode: space; -webkit-line-break: after-white-space;"><div>&#1059; &#1084;&#1077;&#1085;&#1103; &#1076;&#1086;&#1084;&#1072; &#1076;&#1074;&#1077; &#1082;&#1086;&#1084;&#1085;&#1072;&#1090;&#1099;, &#1082;&#1091;&#1093;&#1085;&#1103;, &#1090;&#1091;&#1072;&#1083;&#1077;&#1090; &#1080; &#1074;&#1072;&#1085;&#1085;&#1072;.</div></en-note>]]></content><created>20150714T065518Z</created><updated>20150714T073706Z</updated><note-attributes><source>mobile.android</source></note-attributes></note></en-export>
)";

    QVERIFY(testEvernoteImportText(content) ==
            R"(У меня дома две комнаты, кухня, туалет и ванна.)");
}

void TestUtilsMisc::testTransformEvernoteImportHyperlinks() {
    QString content = R"(<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE en-export SYSTEM "http://xml.evernote.com/pub/evernote-export2.dtd">
<en-export export-date="20210924T214029Z" application="Evernote/Windows" version="6.x">
<note><title>Fwd: Your 4 HIgh Value Trainings Access</title><content><![CDATA[<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE en-note SYSTEM "http://xml.evernote.com/pub/enml2.dtd">
<en-note bgcolor="#FFFFFF" text="#000000">
    <br clear="none"/>
    <div><br clear="none"/>
      <p>
        <a href="https://seanmize.infusionsoft.com/app/linkClick/24286/45b5a4e4c9f46ab6/13909690/64482e72b8e684a3">4 High Value Trainings Access</a>
      </p>
    </div>
    <br clear="none"/>
  </en-note>]]></content><created>20151005T190855Z</created><updated>20151005T190915Z</updated><tag>~ Reference</tag><tag>R - Purchases</tag><tag>RP - Sean Mize</tag><tag>RPSM - 4 High Value Trainings</tag><note-attributes><subject-date>20151005T190849Z</subject-date><author>Rick Smith &lt;rick@netguerrilla.org&gt;</author><source>mail.smtp</source><application-data key="mg-post-tier">1</application-data></note-attributes></note></en-export>
)";

    QVERIFY(
        testEvernoteImportText(content) ==
        R"([4 High Value Trainings Access](https://seanmize.infusionsoft.com/app/linkClick/24286/45b5a4e4c9f46ab6/13909690/64482e72b8e684a3))");
}

void TestUtilsMisc::testGetBaseUrlFromUrlString() {
    QString url = "https://www.example.com/path/to/file.html";
    QString baseUrl = "https://www.example.com";
    QString baseUrlWithBasePath = "https://www.example.com/path/to/";

    QVERIFY(getBaseUrlFromUrlString(url) == baseUrl);
    QVERIFY(getBaseUrlFromUrlString(url, true) == baseUrlWithBasePath);
}

void TestUtilsMisc::testCreateAbsolutePathsInHtml() {
    QString url = "https://www.example.com/path/to/file.html";
    QString html =
        R"(<html><head><title>Test</title></head><body><a href="/absolute.html">Link</a> <a href="relative.html">Link</a></body></html>)";
    QString expectedHtml =
        R"(<html><head><title>Test</title></head><body><a href="https://www.example.com/absolute.html">Link</a> <a href="https://www.example.com/path/to/relative.html">Link</a></body></html>)";

    QVERIFY(createAbsolutePathsInHtml(html, url) == expectedHtml);
}

void TestUtilsMisc::testDetectFileFormatTxt() {
    QString text =
        "This is a plain text file.\nIt doesn't match any of the specific formats.\nJust regular "
        "text content.";
    QCOMPARE(detectFileFormat(text), QString("txt"));
}

void TestUtilsMisc::testDetectFileFormatJson() {
    QString text = R"({
  "name": "John Doe",
  "age": 30,
  "email": "john@example.com",
  "address": {
    "street": "123 Main St",
    "city": "Anytown",
    "zip": "12345"
  },
  "phoneNumbers": [
    "555-1234",
    "555-5678"
  ]
})";
    QCOMPARE(detectFileFormat(text), QString("json"));
}

void TestUtilsMisc::testDetectFileFormatXml() {
    QString text = R"(<?xml version="1.0" encoding="UTF-8"?>
<root>
  <person id="1">
    <name>John Doe</name>
    <age>30</age>
    <email>john@example.com</email>
  </person>
  <person id="2">
    <name>Jane Smith</name>
    <age>28</age>
    <email>jane@example.com</email>
  </person>
</root>)";
    QCOMPARE(detectFileFormat(text), QString("xml"));
}

void TestUtilsMisc::testDetectFileFormatXmlWithoutDeclaration() {
    QString text = R"(<AppDeliveryID>12399_AE_W_Rsa_1</AppDeliveryID>
<Status>
<Code>0</Code>
<Text>SUCCESS</Text>
</Status>
<DualDeliveryID>131506</DualDeliveryID>
<ns4:AddressingResults/>)";
    QCOMPARE(detectFileFormat(text), QString("xml"));
}

void TestUtilsMisc::testDetectFileFormatHtml() {
    QString text = R"(<!DOCTYPE html>
<html>
<head>
    <title>Sample Page</title>
    <meta charset="utf-8">
</head>
<body>
    <h1>Hello World</h1>
    <p>This is a sample HTML page.</p>
    <ul>
        <li>Item 1</li>
        <li>Item 2</li>
    </ul>
</body>
</html>)";
    QCOMPARE(detectFileFormat(text), QString("html"));
}

void TestUtilsMisc::testDetectFileFormatCsv() {
    QString text = R"(Name,Age,Email,Department
John Doe,30,john@example.com,Engineering
Jane Smith,28,jane@example.com,Marketing
Bob Johnson,35,bob@example.com,Finance
Alice Williams,32,alice@example.com,HR)";
    QCOMPARE(detectFileFormat(text), QString("csv"));
}

void TestUtilsMisc::testDetectFileFormatIni() {
    QString text = R"([Database]
host=localhost
port=3306
user=root
password=secret

[Application]
debug=true
log_level=info
cache_enabled=1

; This is a comment
timeout=30)";
    QCOMPARE(detectFileFormat(text), QString("ini"));
}

void TestUtilsMisc::testDetectFileFormatNix() {
    QString text = R"({ pkgs ? import <nixpkgs> {} }:

with pkgs;

stdenv.mkDerivation {
  name = "my-application";
  version = "1.0.0";

  src = fetchurl {
    url = "https://example.com/my-application-1.0.0.tar.gz";
    sha256 = "0000000000000000000000000000000000000000000000000000";
  };

  buildInputs = [
    gcc
    cmake
    zlib
  ];

  configurePhase = ''
    cmake .
  '';

  buildPhase = ''
    make
  '';

  installPhase = ''
    make install
  '';
})";
    QCOMPARE(detectFileFormat(text), QString("nix"));
}

void TestUtilsMisc::testDetectFileFormatYaml() {
    QString text = R"(name: project-config
version: 1.0.0
description: Sample YAML configuration file

environment:
  production:
    database:
      host: db.example.com
      port: 5432
      user: admin
      password: secret
    cache:
      enabled: true
      ttl: 3600

  development:
    database:
      host: localhost
      port: 5432
      user: dev
      password: dev123
    cache:
      enabled: false

dependencies:
  - name: library1
    version: "^2.0.0"
  - name: library2
    version: "~1.5.0"

logging:
  level: info
  format: json
  path: /var/log/app.log)";
    QCOMPARE(detectFileFormat(text), QString("yaml"));
}

void TestUtilsMisc::testDetectFileFormatSql() {
    QString text = R"(CREATE TABLE employees (
    employee_id SERIAL PRIMARY KEY,
    first_name VARCHAR(50) NOT NULL,
    last_name VARCHAR(50) NOT NULL,
    email VARCHAR(100) UNIQUE NOT NULL,
    hire_date DATE NOT NULL,
    salary NUMERIC(10, 2),
    department_id INTEGER REFERENCES departments(id)
);

INSERT INTO employees (first_name, last_name, email, hire_date, salary, department_id)
VALUES
    ('John', 'Doe', 'john.doe@example.com', '2023-01-15', 75000.00, 1),
    ('Jane', 'Smith', 'jane.smith@example.com', '2023-02-20', 82000.00, 2),
    ('Bob', 'Johnson', 'bob.johnson@example.com', '2023-03-10', 65000.00, 1);

SELECT e.first_name, e.last_name, d.name AS department
FROM employees e
JOIN departments d ON e.department_id = d.id
WHERE e.salary > 70000
ORDER BY e.last_name ASC;)";
    QCOMPARE(detectFileFormat(text), QString("sql"));
}

void TestUtilsMisc::testDetectFileFormatJavaScript() {
    QString text = R"(// Sample JavaScript module for data processing
import { formatDate } from './utils.js';
import * as math from 'mathjs';

const CONFIG = {
  precision: 2,
  dateFormat: 'YYYY-MM-DD',
  threshold: 0.5
};

class DataAnalyzer {
  constructor(data) {
    this.data = data;
    this.results = null;
  }

  preprocess() {
    // Filter out invalid entries
    return this.data.filter(item => item.value !== null && !isNaN(item.value));
  }

  analyze() {
    const processed = this.preprocess();

    // Calculate statistics
    const values = processed.map(item => item.value);
    const result = {
      mean: math.mean(values).toFixed(CONFIG.precision),
      median: math.median(values).toFixed(CONFIG.precision),
      stdDev: math.std(values).toFixed(CONFIG.precision),
      timestamp: formatDate(new Date(), CONFIG.dateFormat)
    };

    this.results = result;
    return result;
  }

  generateReport() {
    if (!this.results) {
      this.analyze();
    }

    return `
      Data Analysis Report
      --------------------
      Date: ${this.results.timestamp}
      Sample size: ${this.data.length}
      Mean value: ${this.results.mean}
      Median value: ${this.results.median}
      Standard deviation: ${this.results.stdDev}
    `;
  }
}

function processDataset(dataset) {
  const analyzer = new DataAnalyzer(dataset);
  const results = analyzer.analyze();

  if (results.mean > CONFIG.threshold) {
    console.log("Warning: Mean value exceeds threshold");
  }

  return analyzer.generateReport();
}

export default {
  DataAnalyzer,
  processDataset
};)";
    QCOMPARE(detectFileFormat(text), QString("js"));
}

void TestUtilsMisc::testDetectFileFormatEdgeCases() {
    // Empty file
    QCOMPARE(detectFileFormat(""), QString("txt"));

    // Short text that doesn't match any format
    QCOMPARE(detectFileFormat("Hello world"), QString("txt"));

    // File with ambiguous format (INI vs CSV test case)
    QString ambiguousText = R"(zend_extension=xdebug.so
xdebug.remote_enable=1
xdebug.remote_autostart=1)";
    QCOMPARE(detectFileFormat(ambiguousText), QString("ini"));
}

void TestUtilsMisc::testFindAvailableFileNameOverrideSuffix() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());

    // The override suffix must be used when the file path has no suffix at all,
    // like a temporary file created from a QTemporaryFile template
    QCOMPARE(findAvailableFileName(QStringLiteral("qownnotes-media-AbCdEf"), dir.path(),
                                   QStringLiteral("png")),
             QStringLiteral("qownnotes-media-AbCdEf.png"));

    // The override suffix must also win over the suffix of the file path, because it is
    // determined from the mime type of the file
    QCOMPARE(
        findAvailableFileName(QStringLiteral("screenshot.jpeg"), dir.path(), QStringLiteral("jpg")),
        QStringLiteral("screenshot.jpg"));

    // Without an override suffix the suffix of the file path is still used
    QCOMPARE(findAvailableFileName(QStringLiteral("screenshot.jpeg"), dir.path()),
             QStringLiteral("screenshot.jpeg"));

    // A name that is already taken gets a counter appended, keeping the override suffix
    QVERIFY(QFile(dir.filePath(QStringLiteral("image.png"))).open(QIODevice::WriteOnly));
    QCOMPARE(findAvailableFileName(QStringLiteral("image"), dir.path(), QStringLiteral("png")),
             QStringLiteral("image-1.png"));
}

void TestUtilsMisc::testIsSafeFileName_data() {
    QTest::addColumn<QString>("fileName");
    QTest::addColumn<bool>("expected");
    QTest::newRow("plain") << QStringLiteral("image.png") << true;
    QTest::newRow("spaces-and-unicode") << QString::fromUtf8("café image.png") << true;
    QTest::newRow("double-dots-in-name") << QStringLiteral("image..png") << true;
    QTest::newRow("hidden-file") << QStringLiteral(".hidden") << true;
    QTest::newRow("empty") << QString() << false;
    QTest::newRow("dot") << QStringLiteral(".") << false;
    QTest::newRow("dot-dot") << QStringLiteral("..") << false;
    QTest::newRow("parent") << QStringLiteral("../secret") << false;
    QTest::newRow("subfolder") << QStringLiteral("sub/image.png") << false;
    QTest::newRow("absolute") << QStringLiteral("/etc/passwd") << false;
#ifdef Q_OS_WIN
    const bool isWindows = true;
#else
    const bool isWindows = false;
#endif
    // Backslashes and colons are only separators or drive syntax on Windows
    QTest::newRow("backslash") << QStringLiteral("..\\secret") << !isWindows;
    QTest::newRow("drive") << QStringLiteral("C:secret") << !isWindows;
    QTest::newRow("colon") << QStringLiteral("10:30 meeting.pdf") << !isWindows;
    QTest::newRow("nul") << QStringLiteral("image") + QChar(QChar::Null) + QStringLiteral(".png")
                         << false;
}

void TestUtilsMisc::testIsSafeFileName() {
    QFETCH(QString, fileName);
    QFETCH(bool, expected);
    QCOMPARE(isSafeFileName(fileName), expected);
}

void TestUtilsMisc::testIsSafeRelativePath_data() {
    QTest::addColumn<QString>("path");
    QTest::addColumn<bool>("expected");
    QTest::newRow("file") << QStringLiteral("note.md") << true;
    QTest::newRow("subfolder") << QStringLiteral("sub/folder/note.md") << true;
    QTest::newRow("dots-in-names") << QStringLiteral("..sub/...md") << true;
    QTest::newRow("empty") << QString() << false;
    QTest::newRow("parent") << QStringLiteral("../note.md") << false;
    QTest::newRow("nested-parent") << QStringLiteral("sub/../../note.md") << false;
    QTest::newRow("only-parent") << QStringLiteral("..") << false;
    QTest::newRow("current-folder") << QStringLiteral("./note.md") << true;
    QTest::newRow("absolute") << QStringLiteral("/tmp/note.md") << false;
#ifdef Q_OS_WIN
    const bool isWindows = true;
#else
    const bool isWindows = false;
#endif
    // Backslashes are only path separators on Windows
    QTest::newRow("backslash-parent") << QStringLiteral("sub\\..\\..\\note.md") << !isWindows;
    QTest::newRow("backslash-absolute")
        << QStringLiteral("\\\\server\\share\\note.md") << !isWindows;
    QTest::newRow("colon") << QStringLiteral("sub/10:30.md") << !isWindows;
}

void TestUtilsMisc::testIsSafeRelativePath() {
    QFETCH(QString, path);
    QFETCH(bool, expected);
    QCOMPARE(isSafeRelativePath(path), expected);
}

void TestUtilsMisc::testPathContainment() {
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const QString root = temporary.filePath(QStringLiteral("root"));
    const QString outside = temporary.filePath(QStringLiteral("outside"));
    QVERIFY(QDir().mkpath(root));
    QVERIFY(QDir().mkpath(outside));
    QVERIFY(isPathInDirectory(QDir(root).filePath(QStringLiteral("sub/new.md")), root));
    QVERIFY(!isPathInDirectory(QDir(outside).filePath(QStringLiteral("new.md")), root));
    QVERIFY(!isPathInDirectory(QDir(root).filePath(QStringLiteral("../outside/new.md")), root));
#ifdef Q_OS_UNIX
    const QString link = QDir(root).filePath(QStringLiteral("link"));
    QVERIFY(QFile::link(outside, link));
    QVERIFY(!isPathInDirectory(QDir(link).filePath(QStringLiteral("new.md")), root));
    const QString insideDirectory = QDir(root).filePath(QStringLiteral("sub"));
    QVERIFY(QDir().mkpath(insideDirectory));
    const QString insideLink = QDir(root).filePath(QStringLiteral("inside-link"));
    QVERIFY(QFile::link(insideDirectory, insideLink));
    QVERIFY(isPathInDirectory(QDir(insideLink).filePath(QStringLiteral("new.md")), root));
    const QString rootLink = temporary.filePath(QStringLiteral("root-link"));
    QVERIFY(QFile::link(root, rootLink));
    QVERIFY(isPathInDirectory(QDir(rootLink).filePath(QStringLiteral("sub/new.md")), rootLink));
    const QString brokenLink = QDir(root).filePath(QStringLiteral("broken-link"));
    QVERIFY(QFile::link(temporary.filePath(QStringLiteral("missing")), brokenLink));
    QVERIFY(!isPathInDirectory(brokenLink, root));
#endif
}
