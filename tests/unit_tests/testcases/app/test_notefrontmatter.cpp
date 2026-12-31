#include "test_notefrontmatter.h"

#include <QComboBox>
#include <QCompleter>
#include <QDateEdit>
#include <QDialogButtonBox>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScopeGuard>
#include <QTableWidget>
#include <QTest>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>

#include "entities/note.h"
#include "utils/notefrontmatter.h"
#include "widgets/notepropertieswidget.h"

using FrontMatter = Utils::NoteFrontMatter;
using Status = FrontMatter::Status;
using Type = FrontMatter::Type;

namespace {
QString applyEdit(QString source, const FrontMatter::Edit &edit) {
    return edit.isValid() ? source.replace(edit.start, edit.length, edit.replacement) : QString();
}

QPushButton *panelButton(NotePropertiesWidget &panel, const QString &text) {
    const auto buttons = panel.findChildren<QPushButton *>();
    for (auto *button : buttons) {
        if (button->text() == text) {
            return button;
        }
    }
    return nullptr;
}

void savePropertyDialog(const QString &key, const QString &value) {
    auto *dialog = QApplication::activeModalWidget();
    QVERIFY(dialog != nullptr);
    auto *keyEdit = dialog->findChild<QLineEdit *>(QStringLiteral("notePropertyKey"));
    auto *valueEdit = dialog->findChild<QLineEdit *>(QStringLiteral("notePropertyValue"));
    auto *buttons = dialog->findChild<QDialogButtonBox *>();
    QVERIFY(keyEdit != nullptr);
    QVERIFY(valueEdit != nullptr);
    QVERIFY(buttons != nullptr);
    keyEdit->setText(key);
    valueEdit->setText(value);
    buttons->button(QDialogButtonBox::Save)->click();
}
}    // namespace

void TestNoteFrontMatter::readTypes() {
    const QString source = QStringLiteral(
        "---\n"
        "# comment\n"
        "status: unread\n"
        "url: https://example.org/a#fragment\n"
        "\"📝 author\": 'It''s a name' # comment\n"
        "count: 1234567890123456789012345\n"
        "rating: -3.50e+2\n"
        "published: True\n"
        "due: 2028-02-29\n"
        "literal date: \"2028-02-29\"\n"
        "colors: [red, \"blue, green\", false, 1, 2028-02-29,]\n"
        "indentless:\n"
        "- red\n"
        "- 'blue'\n"
        "empty: []\n"
        "---\n"
        "# Body\n");
    const FrontMatter yaml(source);
    const QVector<FrontMatter::Property> expected{
        {QStringLiteral("status"), Type::Text, QStringLiteral("unread")},
        {QStringLiteral("url"), Type::Text, QStringLiteral("https://example.org/a#fragment")},
        {QStringLiteral("📝 author"), Type::Text, QStringLiteral("It's a name")},
        {QStringLiteral("count"), Type::Number, QStringLiteral("1234567890123456789012345")},
        {QStringLiteral("rating"), Type::Number, QStringLiteral("-3.50e+2")},
        {QStringLiteral("published"), Type::Boolean, QStringLiteral("true")},
        {QStringLiteral("due"), Type::Date, QStringLiteral("2028-02-29")},
        {QStringLiteral("literal date"), Type::Text, QStringLiteral("2028-02-29")},
        {QStringLiteral("colors"), Type::List,
         QStringLiteral("[\"red\", \"blue, green\", false, 1, 2028-02-29]")},
        {QStringLiteral("indentless"), Type::List, QStringLiteral("[\"red\", \"blue\"]")},
        {QStringLiteral("empty"), Type::List, QStringLiteral("[]")}};
    QCOMPARE(yaml.status(), Status::Supported);
    QCOMPARE(yaml.properties().size(), expected.size());
    for (int i = 0; i < expected.size(); ++i) {
        QCOMPARE(yaml.properties().at(i).key, expected.at(i).key);
        QCOMPARE(yaml.properties().at(i).type, expected.at(i).type);
        QCOMPARE(yaml.properties().at(i).value, expected.at(i).value);
    }
    QCOMPARE(source.mid(FrontMatter::bodyStart(source)), QStringLiteral("# Body\n"));
}

void TestNoteFrontMatter::preserveSource() {
    const QString source = QStringLiteral(
        "---\r\n"
        "# front comment\r\n"
        "\"status\" :  unread  # leave this comment\r\n"
        "colors: # header comment\r\n"
        "  - red # item comment\r\n"
        "\r\n"
        "  # own line comment\r\n"
        "  - blue\r\n"
        "# belongs to due\r\n"
        "due: 2028-02-29\r\n"
        "---\r\n"
        "\r\n# Body\r\n---\r\nLast line\u00a0of body");
    const FrontMatter yaml(source);
    const QString status = QStringLiteral("status");
    QCOMPARE(
        applyEdit(source, yaml.setProperty(status, {status, Type::Text, QStringLiteral("unread")})),
        source);

    QString expected = source;
    expected.replace(QStringLiteral("unread"), QStringLiteral("\"a: # \\\"quoted\\\" value\""));
    QCOMPARE(applyEdit(source, yaml.setProperty(status, {status, Type::Text,
                                                         QStringLiteral("a: # \"quoted\" value")})),
             expected);
    QCOMPARE(FrontMatter(expected).properties().first().value,
             QStringLiteral("a: # \"quoted\" value"));

    const QString colors = QStringLiteral("colors");
    expected = source;
    expected.replace(QStringLiteral("colors:"), QStringLiteral("labels:"));
    QCOMPARE(applyEdit(source, yaml.setProperty(colors, {QStringLiteral("labels"), Type::List,
                                                         QStringLiteral("[red, blue]")})),
             expected);

    expected = source;
    expected.replace(QStringLiteral("colors: # header comment\r\n  - red # item comment\r\n"),
                     QStringLiteral("colors: [\"teal\"] # header comment\r\n  # item comment\r\n"));
    expected.remove(QStringLiteral("  - blue\r\n"));
    QCOMPARE(
        applyEdit(source, yaml.setProperty(colors, {colors, Type::List, QStringLiteral("[teal]")})),
        expected);
    QCOMPARE(FrontMatter(expected).status(), Status::Supported);

    expected = source;
    expected.replace(QStringLiteral("\"status\" :  unread  # leave this comment"),
                     QStringLiteral("# leave this comment"));
    QCOMPARE(applyEdit(source, yaml.removeProperty(status)), expected);
    expected = source;
    expected.replace(QStringLiteral("colors: # header comment\r\n  - red # item comment\r\n"),
                     QStringLiteral("# header comment\r\n  # item comment\r\n"));
    expected.remove(QStringLiteral("  - blue\r\n"));
    QCOMPARE(applyEdit(source, yaml.removeProperty(colors)), expected);
}

void TestNoteFrontMatter::addAndRemove() {
    const QString body = QStringLiteral("# Body\n\nStill\u00a0Markdown");
    const QString key = QStringLiteral("reviewed");
    const FrontMatter noProperties(body);
    QCOMPARE(noProperties.status(), Status::Absent);
    QCOMPARE(FrontMatter::bodyStart(body), 0);
    const QString withProperties =
        applyEdit(body, noProperties.setProperty({}, {key, Type::Boolean, QStringLiteral("true")}));
    QCOMPARE(withProperties, QStringLiteral("---\nreviewed: true\n---\n") + body);
    const QString removed =
        applyEdit(withProperties, FrontMatter(withProperties).removeProperty(key));
    QCOMPARE(removed, QStringLiteral("---\n---\n") + body);
    QCOMPARE(FrontMatter(removed).status(), Status::Supported);
    QCOMPARE(removed.mid(FrontMatter::bodyStart(removed)), body);

    const QString bomSource = QStringLiteral("\ufeff---\r\n---");
    const QString withQuotedKey =
        applyEdit(bomSource,
                  FrontMatter(bomSource).setProperty({}, {QStringLiteral("a: b"), Type::Text, {}}));
    QCOMPARE(withQuotedKey, QStringLiteral("\ufeff---\r\n\"a: b\": \"\"\r\n---"));
    QCOMPARE(FrontMatter::bodyStart(withQuotedKey), withQuotedKey.size());
}

void TestNoteFrontMatter::invalidEdits() {
    const FrontMatter yaml(QStringLiteral("---\nstatus: unread\ndue: 2028-02-29\n---"));
    const QString key = QStringLiteral("status");
    QVERIFY(!yaml.setProperty({}, {key, Type::Text, {}}).isValid());
    QVERIFY(!yaml.setProperty(key, {QStringLiteral("due"), Type::Text, {}}).isValid());
    QVERIFY(!yaml.setProperty({}, {QStringLiteral("  "), Type::Text, {}}).isValid());
    QVERIFY(!yaml.setProperty(key, {key, Type::Date, QStringLiteral("2027-02-29")}).isValid());
    QVERIFY(!yaml.setProperty(key, {key, Type::Boolean, QStringLiteral("1")}).isValid());
    QVERIFY(!yaml.setProperty(key, {key, Type::Number, QStringLiteral("3,5")}).isValid());
    QVERIFY(!yaml.setProperty(key, {key, Type::List, QStringLiteral("[[nested]]")}).isValid());
    QVERIFY(!yaml.setProperty(key, {key, Type::Text, QStringLiteral("one\ntwo")}).isValid());
    QVERIFY(!yaml.setProperty({}, {QString(1025, u'a'), Type::Text, {}}).isValid());
    QVERIFY(!yaml.setProperty(key, {key, Type::Text, QString(QChar(0xd800))}).isValid());
    QVERIFY(!yaml.removeProperty(QStringLiteral("missing")).isValid());
}

void TestNoteFrontMatter::unsupportedYaml_data() {
    QTest::addColumn<QString>("yaml");
    QTest::newRow("unclosed") << QStringLiteral("---\nkey: value\n");
    QTest::newRow("nonstandard delimiter") << QStringLiteral("---  \nkey: value\n---\n");
    QTest::newRow("duplicate") << QStringLiteral("---\nkey: first\n\"key\": second\n---\n");
    QTest::newRow("key too long") << QStringLiteral("---\n") + QString(1025, u'a') +
                                         QStringLiteral(": value\n---\n");
    QTest::newRow("nested") << QStringLiteral("---\nkey:\n  nested: value\n---\n");
    QTest::newRow("flow mapping") << QStringLiteral("---\nkey: { nested: value }\n---\n");
    QTest::newRow("block scalar") << QStringLiteral("---\nkey: |\n  text\n---\n");
    QTest::newRow("anchor") << QStringLiteral("---\nkey: &anchor text\nother: *anchor\n---\n");
    QTest::newRow("tag") << QStringLiteral("---\nkey: !custom text\n---\n");
    QTest::newRow("missing bracket") << QStringLiteral("---\nkey: [uno, dos\n---\n");
    QTest::newRow("missing quote") << QStringLiteral("---\nkey: \"text\n---\n");
    QTest::newRow("extra value") << QStringLiteral("---\nkey: 'text' and more\n---\n");
    QTest::newRow("null") << QStringLiteral("---\nkey: null\n---");
    QTest::newRow("nested list") << QStringLiteral("---\nkey:\n  - red\n    - blue\n---\n");
    QTest::newRow("flow pair") << QStringLiteral("---\nkey: [name: value]\n---\n");
    QTest::newRow("flow indicator") << QStringLiteral("---\nkey: [red, -, blue]\n---\n");
    QTest::newRow("plain mapping separator") << QStringLiteral("---\nkey: invalid: text\n---\n");
    QTest::newRow("null list entry") << QStringLiteral("---\nkey: [red,, blue]\n---");
    QTest::newRow("trailing tab indentation") << QStringLiteral("---\nkey:\n \t- red\n---\n");
    QTest::newRow("multiline value") << QStringLiteral("---\nkey: first line\n  next line\n---\n");
    QTest::newRow("partially supported")
        << QStringLiteral("---\nstatus: unread\nunsupported: [a, {b: c}]\n---\n");
}

void TestNoteFrontMatter::unsupportedYaml() {
    QFETCH(QString, yaml);
    const FrontMatter parsed(yaml);
    QCOMPARE(parsed.status(), Status::Unsupported);
    QVERIFY(parsed.properties().isEmpty());
    QVERIFY(!parsed.setProperty({}, {QStringLiteral("new"), Type::Text, {}}).isValid());
    QVERIFY(!parsed.removeProperty(QStringLiteral("status")).isValid());
}

void TestNoteFrontMatter::aliases_data() {
    QTest::addColumn<QString>("yaml");
    QTest::addColumn<QStringList>("expected");
    QTest::newRow("block list") << "aliases:\n  - AI\n  - Machine intelligence\n"
                                << QStringList{"AI", "Machine intelligence"};
    QTest::newRow("flow list") << "tags: [a]\naliases: [AI, 'ML, DL', C#]\n"
                               << QStringList{"AI", "ML, DL", "C#"};
    QTest::newRow("trimmed and unique") << "aliases: [\" AI \", ai, \"  \", \"\", ML, Ai]\n"
                                        << QStringList{"AI", "ML"};
    QTest::newRow("only text") << "aliases: [2026, true, 2026-12-31, \"1984\"]\n"
                               << QStringList{"1984"};
    QTest::newRow("unsafe display text")
        << "aliases: ['a|b', '[a', 'a]', 'a`b', '<!--a-->', 'https://a.b', 'a\\', 'a\\b']\n"
        << QStringList{"a\\b"};
    QTest::newRow("line break") << "aliases: [AI, \"a\\nb\"]\n" << QStringList();
    QTest::newRow("not a list") << "aliases: AI\n" << QStringList();
    QTest::newRow("other key") << "Aliases: [AI]\nalias: [ML]\n" << QStringList();
    QTest::newRow("unsupported YAML") << "aliases: [AI]\nother: {a: b}\n" << QStringList();
}

void TestNoteFrontMatter::aliases() {
    QFETCH(QString, yaml);
    QFETCH(QStringList, expected);
    const QString source = QStringLiteral("---\n") + yaml + QStringLiteral("---\n# Note\n");
    QCOMPARE(FrontMatter(source).aliases(), expected);
}

void TestNoteFrontMatter::panelEdits() {
    const QString original = QStringLiteral("# Body\nA\u00a0B");
    QPlainTextEdit editor;
    editor.setPlainText(original);
    NotePropertiesWidget panel(&editor);
    panel.setNoteState(QStringLiteral("first"), false);
    panel.show();
    auto *table = panel.findChild<QTableWidget *>();
    auto *add = panelButton(panel, QStringLiteral("&Add…"));
    auto *edit = panelButton(panel, QStringLiteral("&Edit…"));
    auto *remove = panelButton(panel, QStringLiteral("&Remove"));
    QVERIFY(table && add && edit && remove);
    QCOMPARE(table->rowCount(), 0);

    QTimer::singleShot(0, &panel, []() {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        QVERIFY(dialog != nullptr);
        dialog->reject();
    });
    add->click();
    QCOMPARE(editor.document()->toRawText(),
             QString(original).replace(u'\n', QChar::ParagraphSeparator));
    QVERIFY(!editor.document()->isUndoAvailable());

    QTimer::singleShot(0, &panel, []() {
        savePropertyDialog(QStringLiteral("status"), QStringLiteral("unread"));
    });
    add->click();
    QCOMPARE(table->rowCount(), 1);
    QCOMPARE(table->item(0, 0)->text(), QStringLiteral("status"));
    QCOMPARE(table->item(0, 2)->text(), QStringLiteral("unread"));
    QVERIFY(editor.toPlainText().startsWith(QStringLiteral("---\nstatus: \"unread\"\n---\n")));
    QVERIFY(editor.document()->toRawText().endsWith(QStringLiteral("A\u00a0B")));

    table->selectRow(0);
    QTimer::singleShot(
        0, &panel, []() { savePropertyDialog(QStringLiteral("status"), QStringLiteral("read")); });
    edit->click();
    QCOMPARE(table->item(0, 2)->text(), QStringLiteral("read"));
    remove->click();
    QCOMPARE(table->rowCount(), 0);
    editor.undo();
    QTRY_COMPARE(table->rowCount(), 1);
    QCOMPARE(table->item(0, 2)->text(), QStringLiteral("read"));
    editor.undo();
    QTRY_COMPARE(table->item(0, 2)->text(), QStringLiteral("unread"));
    editor.undo();
    QTRY_COMPARE(table->rowCount(), 0);
    QVERIFY(editor.document()->toRawText().endsWith(QStringLiteral("A\u00a0B")));

    editor.setPlainText(QStringLiteral("---\nlocked: true\n---\nBody"));
    editor.setReadOnly(true);
    QTRY_COMPARE(table->rowCount(), 1);
    QVERIFY(!add->isEnabled());
    panel.setNoteState(QStringLiteral("first"), true);
    QCOMPARE(table->rowCount(), 0);
    QVERIFY(!add->isEnabled());

    editor.setReadOnly(false);
    editor.setPlainText(QStringLiteral("---\nkey: {nested: value}\n---\n"));
    panel.setNoteState(QStringLiteral("second"), false);
    QCOMPARE(table->rowCount(), 0);
    QVERIFY(!add->isEnabled());
}

void TestNoteFrontMatter::panelTypedFields() {
    QPlainTextEdit editor;
    editor.setPlainText(QStringLiteral("---\nreviewed: false\ndue: 2028-02-29\n---\n# Body"));
    NotePropertiesWidget panel(&editor);
    panel.setNoteState(QStringLiteral("first"), false);
    panel.show();
    auto *edit = panelButton(panel, QStringLiteral("&Edit…"));
    auto *table = panel.findChild<QTableWidget *>();
    QVERIFY(edit && table);
    table->selectRow(0);
    QTimer::singleShot(0, &panel, []() {
        auto *dialog = QApplication::activeModalWidget();
        QVERIFY(dialog != nullptr);
        auto *boolean = dialog->findChild<QComboBox *>(QStringLiteral("notePropertyBoolean"));
        QVERIFY(boolean && boolean->isVisible());
        QCOMPARE(boolean->currentData().toString(), QStringLiteral("false"));
        boolean->setCurrentIndex(boolean->findData(QStringLiteral("true")));
        dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save)->click();
    });
    edit->click();
    QCOMPARE(table->item(0, 2)->text(), QStringLiteral("true"));

    table->selectRow(1);
    QTimer::singleShot(0, &panel, []() {
        auto *dialog = QApplication::activeModalWidget();
        QVERIFY(dialog != nullptr);
        auto *date = dialog->findChild<QDateEdit *>(QStringLiteral("notePropertyDate"));
        QVERIFY(date && date->isVisible() && date->calendarPopup());
        QCOMPARE(date->date(), QDate(2028, 2, 29));
        date->setDate(QDate(2028, 3, 1));
        dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save)->click();
    });
    edit->click();
    QCOMPARE(editor.toPlainText(),
             QStringLiteral("---\nreviewed: true\ndue: 2028-03-01\n---\n# Body"));
}

void TestNoteFrontMatter::panelListItems() {
    const QString original = QStringLiteral(
        "---\ncolors: # header\n  - 'red'\n  - TRUE # keep\n  - 1.50\n  - 2028-02-29\n---\nBody");
    QPlainTextEdit editor;
    editor.setPlainText(original);
    NotePropertiesWidget panel(&editor);
    panel.setNoteState(QStringLiteral("first"), false);
    panel.show();
    auto *edit = panelButton(panel, QStringLiteral("&Edit…"));
    auto *table = panel.findChild<QTableWidget *>();
    QVERIFY(edit && table);
    table->selectRow(0);

    QTimer::singleShot(0, &panel, []() {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        QVERIFY(dialog);
        const auto guard = qScopeGuard([dialog] {
            if (dialog->isVisible()) dialog->reject();
        });
        auto *items = dialog->findChild<QTreeWidget *>(QStringLiteral("notePropertyList"));
        QVERIFY(items && items->isVisible());
        QCOMPARE(items->topLevelItemCount(), 4);
        QCOMPARE(items->topLevelItem(0)->text(0), QStringLiteral("red"));
        QCOMPARE(items->topLevelItem(1)->text(1), QStringLiteral("Boolean"));
        dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save)->click();
    });
    edit->click();
    QCOMPARE(editor.toPlainText(), original);
    QVERIFY(!editor.document()->isUndoAvailable());

    QTimer::singleShot(0, &panel, []() {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        QVERIFY(dialog);
        const auto guard = qScopeGuard([dialog] {
            if (dialog->isVisible()) dialog->reject();
        });
        auto *items = dialog->findChild<QTreeWidget *>(QStringLiteral("notePropertyList"));
        auto *type = dialog->findChild<QComboBox *>(QStringLiteral("notePropertyListItemType"));
        auto *value = dialog->findChild<QLineEdit *>(QStringLiteral("notePropertyListItemValue"));
        auto *up = dialog->findChild<QToolButton *>(QStringLiteral("moveListItemUp"));
        auto *remove = dialog->findChild<QPushButton *>(QStringLiteral("removeListItem"));
        auto *add = dialog->findChild<QPushButton *>(QStringLiteral("addListItem"));
        auto *save = dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save);
        QVERIFY(items && type && value && up && remove && add);
        items->setCurrentItem(items->topLevelItem(1));
        QCOMPARE(type->currentData().toInt(), int(Type::Boolean));
        up->click();
        QCOMPARE(items->topLevelItem(0)->text(0), QStringLiteral("true"));
        items->setCurrentItem(items->topLevelItem(1));
        remove->click();
        add->click();
        QCOMPARE(items->topLevelItemCount(), 4);
        QCOMPARE(type->currentData().toInt(), int(Type::Text));
        value->setText(QStringLiteral("true, \"blue\""));
        type->setCurrentIndex(type->findData(int(Type::Number)));
        save->click();
        QVERIFY(dialog->isVisible());
        QCOMPARE(value->selectedText(), QStringLiteral("true, \"blue\""));
        type->setCurrentIndex(type->findData(int(Type::Text)));
        save->click();
    });
    edit->click();
    QCOMPARE(editor.toPlainText(), QStringLiteral("---\ncolors: [true, 1.50, 2028-02-29, \"true, "
                                                  "\\\"blue\\\"\"] # header\n  # keep\n---\nBody"));
    editor.undo();
    QCOMPARE(editor.toPlainText(), original);

    QTimer::singleShot(0, &panel, []() {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        QVERIFY(dialog);
        const auto guard = qScopeGuard([dialog] {
            if (dialog->isVisible()) dialog->reject();
        });
        auto *items = dialog->findChild<QTreeWidget *>(QStringLiteral("notePropertyList"));
        auto *remove = dialog->findChild<QPushButton *>(QStringLiteral("removeListItem"));
        auto *add = dialog->findChild<QPushButton *>(QStringLiteral("addListItem"));
        QVERIFY(items && remove && add);
        while (items->topLevelItemCount() > 0) {
            items->setCurrentItem(items->topLevelItem(0));
            const int count = items->topLevelItemCount();
            remove->click();
            QCOMPARE(items->topLevelItemCount(), count - 1);
        }
        QVERIFY(!items->isVisible());
        QVERIFY(add->isEnabled());
        QVERIFY(!remove->isEnabled());
        dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save)->click();
    });
    edit->click();
    QCOMPARE(editor.toPlainText(), QStringLiteral("---\ncolors: [] # header\n  # keep\n---\nBody"));
}

void TestNoteFrontMatter::panelPropertyNameSuggestions() {
    Note indexedNote;
    indexedNote.setName(QStringLiteral("Test note property suggestions"));
    indexedNote.setNoteText(QStringLiteral("---\nreview Status: draft\nstage: todo\n---\nBody"));
    QVERIFY(indexedNote.store());
    const auto cleanup = qScopeGuard([&indexedNote] { indexedNote.remove(false); });
    QPlainTextEdit editor;
    editor.setPlainText(QStringLiteral("---\nstage: done\n---\nBody"));
    NotePropertiesWidget panel(&editor);
    panel.setNoteState(QStringLiteral("first"), false);
    panel.show();
    auto *add = panelButton(panel, QStringLiteral("&Add…"));
    QVERIFY(add);

    QTimer::singleShot(0, &panel, []() {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        QVERIFY(dialog);
        const auto guard = qScopeGuard([dialog] {
            if (dialog->isVisible()) dialog->reject();
        });
        auto *name = dialog->findChild<QComboBox *>(QStringLiteral("notePropertyName"));
        QVERIFY(name && name->isEditable());
        QVERIFY(name->currentText().isEmpty());
        QCOMPARE(name->findText(QStringLiteral("stage")), -1);
        name->completer()->setCompletionPrefix(QStringLiteral("REVIEW ST"));
        QCOMPARE(name->completer()->completionCount(), 1);
        QVERIFY(name->completer()->setCurrentRow(0));
        const QString suggestion = name->completer()->currentCompletion();
        QCOMPARE(suggestion, QStringLiteral("review Status"));
        const int index = name->findText(suggestion);
        QVERIFY(index >= 0);
        name->setCurrentIndex(index);
        dialog->findChild<QDialogButtonBox *>()->button(QDialogButtonBox::Save)->click();
    });
    add->click();
    QCOMPARE(editor.toPlainText(),
             QStringLiteral("---\nstage: done\nreview Status: \"\"\n---\nBody"));
}

void TestNoteFrontMatter::panelRejectsStaleEdit() {
    QPlainTextEdit editor;
    editor.setPlainText(QStringLiteral("---\nstatus: unread\n---\nFirst"));
    NotePropertiesWidget panel(&editor);
    panel.setNoteState(QStringLiteral("first"), false);
    panel.show();
    auto *edit = panelButton(panel, QStringLiteral("&Edit…"));
    auto *table = panel.findChild<QTableWidget *>();
    QVERIFY(edit && table);
    table->selectRow(0);
    // The new note has identical YAML, so checking the front matter alone would not be enough.
    const QString second = QStringLiteral("---\nstatus: unread\n---\nSecond");
    QTimer::singleShot(0, &panel, [&]() {
        editor.setPlainText(second);
        panel.setNoteState(QStringLiteral("second"), false);
        QTimer::singleShot(0, &panel, []() {
            auto *message = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
            QVERIFY(message != nullptr);
            message->accept();
        });
        savePropertyDialog(QStringLiteral("status"), QStringLiteral("read"));
    });
    edit->click();
    QCOMPARE(editor.toPlainText(), second);
}
