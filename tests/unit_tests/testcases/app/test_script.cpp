#include "test_script.h"

#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QQmlEngine>
#include <QQmlExpression>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>

#include "api/noteapi.h"
#include "dialogs/scripteditordialog.h"
#include "entities/notefolder.h"
#include "entities/script.h"
#include "entities/tag.h"
#include "services/databaseservice.h"
#include "services/scriptingservice.h"
#include "services/settingsservice.h"
#include "widgets/settings/scriptingsettingswidget.h"

void TestScript::testNotePropertyApi() {
    NoteApi note;
    const QString body = QStringLiteral("# Title\n\nLeave the body alone.\n");
    const QString original = QStringLiteral("---\nstatus: unread # keep\n---\n") + body;
    note.setNoteText(original);
    auto property = note.noteProperty(QStringLiteral("status"));
    QCOMPARE(property.value(QStringLiteral("value")).toString(), QStringLiteral("unread"));
    QCOMPARE(property.value(QStringLiteral("type")).toString(), QStringLiteral("text"));
    QVERIFY(note.setNoteProperty(QStringLiteral("status"), QStringLiteral("text"),
                                 QStringLiteral("done")));
    QCOMPARE(note.getNoteText(), QStringLiteral("---\nstatus: \"done\" # keep\n---\n") + body);
    QVERIFY(note.setNoteProperty(QStringLiteral("labels"), QStringLiteral("list"),
                                 QStringLiteral("[one, true]")));
    QCOMPARE(note.noteProperties().size(), 2);
    QVERIFY(note.removeNoteProperty(QStringLiteral("labels")));
    QVERIFY(note.noteProperty(QStringLiteral("labels")).isEmpty());
    const QString updated = note.getNoteText();
    QVERIFY(!note.setNoteProperty(QStringLiteral("status"), QStringLiteral("date"),
                                  QStringLiteral("not a date")));
    QVERIFY(!note.removeNoteProperty(QStringLiteral("missing")));
    QCOMPARE(note.getNoteText(), updated);

    const QString unsupported = QStringLiteral("---\nstatus: {nested: value}\n---\n") + body;
    note.setNoteText(unsupported);
    QVERIFY(note.noteProperties().isEmpty());
    QVERIFY(!note.setNoteProperty(QStringLiteral("status"), QStringLiteral("text"),
                                  QStringLiteral("done")));
    QVERIFY(!note.removeNoteProperty(QStringLiteral("status")));
    QCOMPARE(note.getNoteText(), unsupported);
}

void TestScript::testStarterScripts() {
    auto *service = ScriptingService::instance();
    const QStringList names{QStringLiteral("new-script"), QStringLiteral("new-note-name"),
                            QStringLiteral("new-note-properties")};
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QList<Script> scripts;
    const auto cleanup = qScopeGuard([&]() {
        for (auto &script : scripts) {
            script.remove();
        }
        service->reloadEngine();
    });
    for (const auto &name : names) {
        const QString fileName = name + QStringLiteral(".qml");
        const QString path = directory.filePath(fileName);
        QVERIFY(QFile::copy(QStringLiteral(":/scripting/templates/") + fileName, path));
        Script script;
        script.setName(name);
        script.setScriptPath(path);
        QString error;
        QVERIFY2(ScriptingService::validateScript(script, error), qPrintable(error));
        QVERIFY(script.store());
        scripts.append(script);
    }
    service->reloadEngine();

    const QString headline = service->callHandleNewNoteHeadlineHook(QStringLiteral("Example"));
    QVERIFY(headline.startsWith(QStringLiteral("# ")));
    QVERIFY(headline.endsWith(QStringLiteral(" Example")));

    Note note;
    note.setName(QStringLiteral("Example"));
    note.setNoteText(headline + QStringLiteral("\n"));
    service->callNewNoteHook(note);
    QVERIFY(note.getNoteText().contains(QStringLiteral("status: \"draft\"")));
    QVERIFY(note.getNoteText().contains(QStringLiteral("created: ")));
    QVERIFY(note.getNoteText().endsWith(headline + QStringLiteral("\n")));
    const QString initial = note.getNoteText();
    service->callNewNoteHook(note);
    QCOMPARE(note.getNoteText(), initial);
}

void TestScript::testLocalScriptEditor() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("local.qml"));
    const QByteArray original(
        "\xef\xbb\xbfimport QtQml 2.0\r\nQtObject { property string text: \"x\xc2\xa0y\" }\r\n");
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QCOMPARE(file.write(original), original.size());
    file.close();

    const auto saveButton = [](const ScriptEditorDialog &dialog) {
        const auto buttons = dialog.findChildren<QPushButton *>();
        for (auto *button : buttons) {
            if (button->text() == QStringLiteral("Save changes")) {
                return button;
            }
        }
        return static_cast<QPushButton *>(nullptr);
    };

    ScriptEditorDialog dialog(nullptr, path);
    QVERIFY(dialog.load());
    auto *editor = dialog.findChild<QPlainTextEdit *>();
    auto *save = saveButton(dialog);
    QVERIFY(editor);
    QVERIFY(save);
    QVERIFY(!save->isEnabled());
    editor->moveCursor(QTextCursor::End);
    editor->insertPlainText(QStringLiteral("// edited\n"));
    QVERIFY(save->isEnabled());
    save->click();
    QCOMPARE(dialog.savedPath(), path);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), original + QByteArray("// edited\r\n"));
    file.close();

    ScriptEditorDialog conflictingDialog(nullptr, path);
    QVERIFY(conflictingDialog.load());
    auto *conflictingEditor = conflictingDialog.findChild<QPlainTextEdit *>();
    QVERIFY(conflictingEditor);
    conflictingEditor->insertPlainText(QStringLiteral("// local change\n"));
    QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QCOMPARE(file.write(original), original.size());
    file.close();
    auto *conflictingSave = saveButton(conflictingDialog);
    QVERIFY(conflictingSave);
    conflictingSave->click();
    QVERIFY(conflictingDialog.savedPath().isEmpty());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(file.readAll(), original);

    ScriptEditorDialog newDialog(nullptr);
    auto *templates = newDialog.findChild<QComboBox *>();
    auto *newEditor = newDialog.findChild<QPlainTextEdit *>();
    QVERIFY(templates);
    QVERIFY(newEditor);
    QCOMPARE(templates->count(), 3);
    templates->setCurrentIndex(1);
    QVERIFY(newEditor->toPlainText().contains(QStringLiteral("function onNewNote")));
    templates->setCurrentIndex(2);
    QVERIFY(
        newEditor->toPlainText().contains(QStringLiteral("function handleNewNoteHeadlineHook")));
}

void TestScript::testLocalScriptEditorGutterPalette() {
    ScriptEditorDialog dialog(nullptr);
    auto *editor = dialog.findChild<QPlainTextEdit *>();
    QVERIFY(editor);
    auto *gutter = editor->findChild<QWidget *>(QStringLiteral("scriptLineNumbers"));
    QVERIFY(gutter);

    QPalette palette = editor->palette();
    palette.setColor(QPalette::Base, QColor("#201f1f"));
    palette.setColor(QPalette::Text, Qt::white);
    // The app's dark stylesheet sets Base and Text but can leave AlternateBase light.
    palette.setColor(QPalette::AlternateBase, Qt::white);
    editor->setPalette(palette);
    dialog.show();
    const QImage darkGutter = gutter->grab().toImage();
    QVERIFY(!darkGutter.isNull());
    QVERIFY(darkGutter.pixelColor(0, 0).lightness() < 80);

    palette.setColor(QPalette::Base, Qt::white);
    palette.setColor(QPalette::Text, Qt::black);
    editor->setPalette(palette);
    const QImage lightGutter = gutter->grab().toImage();
    QVERIFY(!lightGutter.isNull());
    QVERIFY(lightGutter.pixelColor(0, 0).lightness() > 200);
}

void TestScript::testCreateLocalScriptFromSettings() {
#ifndef Q_OS_LINUX
    QSKIP("This test isolates the application data directory with XDG_DATA_HOME.");
#endif
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QByteArray oldDataHome = qgetenv("XDG_DATA_HOME");
    qputenv("XDG_DATA_HOME", directory.path().toUtf8());
    const auto restoreDataHome = qScopeGuard([&]() {
        if (oldDataHome.isNull()) {
            qunsetenv("XDG_DATA_HOME");
        } else {
            qputenv("XDG_DATA_HOME", oldDataHome);
        }
    });

    const QString folder = ScriptEditorDialog::localScriptsPath();
    QVERIFY(QDir().mkpath(folder));
    QFile existing(QDir(folder).filePath(QStringLiteral("new-note-properties.qml")));
    QVERIFY(existing.open(QIODevice::WriteOnly));
    QCOMPARE(existing.write("existing"), 8);
    existing.close();

    ScriptingSettingsWidget settings;
    settings.initialize();
    settings.show();
    auto *add = settings.findChild<QPushButton *>(QStringLiteral("scriptAddButton"));
    QVERIFY(add && add->menu());
    const auto actions = add->menu()->actions();
    QVERIFY(!actions.isEmpty());

    QTimer::singleShot(0, &settings, [&]() {
        auto *modal = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        const auto closeOnFailure = qScopeGuard([&]() {
            if (modal != nullptr && modal->isVisible()) {
                modal->done(QDialog::Rejected);
            }
        });
        auto *dialog = qobject_cast<ScriptEditorDialog *>(modal);
        QVERIFY(dialog);
        auto *templates = dialog->findChild<QComboBox *>();
        auto *fileName = dialog->findChild<QLineEdit *>();
        QVERIFY(templates);
        QVERIFY(fileName);
        QPushButton *create = nullptr;
        const auto buttons = dialog->findChildren<QPushButton *>();
        for (auto *button : buttons) {
            if (button->text() == QStringLiteral("Create script")) {
                create = button;
            }
        }
        QVERIFY(create);
        templates->setCurrentIndex(1);
        create->click();
        QVERIFY(dialog->savedPath().isEmpty());
        fileName->setText(QStringLiteral("../outside"));
        QVERIFY(!create->isEnabled());
        fileName->setText(QStringLiteral("my note properties"));
        create->click();
        QVERIFY(!dialog->savedPath().isEmpty());
    });
    actions.constFirst()->trigger();

    auto *list = settings.findChild<QListWidget *>(QStringLiteral("scriptListWidget"));
    QVERIFY(list && list->currentItem());
    Script script = Script::fetch(list->currentItem()->data(Qt::UserRole).toInt());
    QVERIFY(script.isFetched());
    const auto cleanup = qScopeGuard([&]() { script.remove(); });
    QCOMPARE(script.getName(), QStringLiteral("my note properties"));
    QVERIFY(!script.getEnabled());
    QCOMPARE(list->currentItem()->checkState(), Qt::Unchecked);
    QCOMPARE(script.getScriptPath(),
             QDir(folder).filePath(QStringLiteral("my note properties.qml")));
    auto *validate = settings.findChild<QPushButton *>(QStringLiteral("scriptValidationButton"));
    auto *validation = settings.findChild<QLabel *>(QStringLiteral("scriptValidationLabel"));
    QVERIFY(validate);
    QVERIFY(validation);
    validate->click();
    QCOMPARE(validation->textFormat(), Qt::PlainText);
    QCOMPARE(validation->text(), QStringLiteral("No syntax errors found. The script was not run."));

    QFile created(script.getScriptPath());
    QVERIFY(created.open(QIODevice::ReadOnly));
    QVERIFY(created.readAll().contains("function onNewNote"));
    QVERIFY(existing.open(QIODevice::ReadOnly));
    QCOMPARE(existing.readAll(), QByteArray("existing"));
}

void TestScript::testChangelogForVersionRange() {
    const QString changelog = QStringLiteral(
        "# Changelog\n\n"
        "## 2.1.0 - 2026-08-25\n\n- Newer change.\n\n"
        "## 2.0.0 - 2026-08-20\n\n- Target change.\n\n"
        "## 1.5.0 - 2026-08-10\n\n- Intermediate change.\n\n"
        "## 1.0.0 - 2026-08-01\n\n- Installed change.\n");

    const QString result = Script::changelogForVersionRange(changelog, QStringLiteral("1.0.0"),
                                                            QStringLiteral("2.0.0"));

    QVERIFY(result.contains(QStringLiteral("## 2.0.0")));
    QVERIFY(result.contains(QStringLiteral("## 1.5.0")));
    QVERIFY(!result.contains(QStringLiteral("## 2.1.0")));
    QVERIFY(!result.contains(QStringLiteral("## 1.0.0")));
}

void TestScript::testChangelogVersionOnlyHeadings() {
    const QString changelog = QStringLiteral(
        "# Changelog\r\n\r\n"
        "## 1.2.0\r\n\r\n- Latest change.\r\n\r\n"
        "## 1.1.0\r\n\r\n- Earlier change.\r\n");

    const QString result = Script::changelogForVersionRange(changelog, QStringLiteral("1.0.5"),
                                                            QStringLiteral("1.2.0"));

    QVERIFY(result.contains(QStringLiteral("## 1.2.0")));
    QVERIFY(result.contains(QStringLiteral("## 1.1.0")));
}

void TestScript::testChangelogForVersionRangeIgnoresNonVersionHeadings() {
    const QString changelog = QStringLiteral(
        "# Changelog\n\n"
        "## Unreleased\n\n- Future change.\n\n"
        "## 1.1.0 - 2026-08-25\n\n- Released change.\n");

    const QString result = Script::changelogForVersionRange(changelog, QStringLiteral("1.0.0"),
                                                            QStringLiteral("1.1.0"));

    QVERIFY(!result.contains(QStringLiteral("Future change")));
    QVERIFY(result.contains(QStringLiteral("Released change")));
}

void TestScript::testChangelogHtmlForVersionRange() {
    const QString changelog = QStringLiteral(
        "# Changelog\n\n"
        "## 2.0.0 - 2026-08-25\n\n- **Target** change.\n\n"
        "## 1.0.0 - 2026-08-01\n\n- Installed change.\n");

    const QString result = Script::changelogHtmlForVersionRange(changelog, QStringLiteral("1.0.0"),
                                                                QStringLiteral("2.0.0"));

    QVERIFY(result.contains(QStringLiteral("<h2>2.0.0 - 2026-08-25</h2>")));
    QVERIFY(result.contains(QStringLiteral("<strong>Target</strong> change.")));
    QVERIFY(!result.contains(QStringLiteral("Installed change")));
}

void TestScript::testRepositoryUrlsUseMainBranch() {
    Script script;
    script.setIdentifier(QStringLiteral("example-script"));

    QCOMPARE(script.remoteChangelogUrl(),
             QUrl(QStringLiteral("https://raw.githubusercontent.com/qownnotes/scripts/main/"
                                 "example-script/CHANGELOG.md")));
    QCOMPARE(script.repositoryChangelogUrl(),
             QUrl(QStringLiteral("https://github.com/qownnotes/scripts/blob/main/"
                                 "example-script/CHANGELOG.md")));
}

void TestScript::testSnapRepositoryPathUsesCurrentRevision() {
#ifndef Q_OS_LINUX
    QSKIP("Snap packages are only supported on Linux.");
#endif

    QTemporaryDir temporaryDir;
    QVERIFY(temporaryDir.isValid());

    const QByteArray oldXdgDataHome = qgetenv("XDG_DATA_HOME");
    const QByteArray oldSnapUserData = qgetenv("SNAP_USER_DATA");
    const QString snapUserData = temporaryDir.path() + QStringLiteral("/13781");
    QDir().mkpath(snapUserData);
    qputenv("XDG_DATA_HOME", (snapUserData + QStringLiteral("/.local/share")).toUtf8());
    qputenv("SNAP_USER_DATA", snapUserData.toUtf8());

    Script script;
    script.setIdentifier(QStringLiteral("example-script"));
    script.setInfoJson(QStringLiteral(R"({"script":"example.qml"})"));
    script.setScriptPath(temporaryDir.path() +
                         QStringLiteral("/13780/.local/share/PBE/QOwnNotesTests/scripts/"
                                        "example-script/example.qml"));
    const QString scriptPath = script.getScriptPath();

    if (oldXdgDataHome.isNull()) {
        qunsetenv("XDG_DATA_HOME");
    } else {
        qputenv("XDG_DATA_HOME", oldXdgDataHome);
    }
    if (oldSnapUserData.isNull()) {
        qunsetenv("SNAP_USER_DATA");
    } else {
        qputenv("SNAP_USER_DATA", oldSnapUserData);
    }

    QCOMPARE(scriptPath, temporaryDir.path() +
                             QStringLiteral("/current/.local/share/PBE/QOwnNotesTests/scripts/"
                                            "example-script/example.qml"));
}

void TestScript::testRepositoryPathsRejectUnsafeNames() {
    QTemporaryDir temporaryDir;
    QVERIFY(temporaryDir.isValid());
    const QByteArray oldXdgDataHome = qgetenv("XDG_DATA_HOME");
    qputenv("XDG_DATA_HOME", temporaryDir.filePath(QStringLiteral("data")).toUtf8());

    // Unsafe identifiers from the remote repository must never resolve to a
    // path that could be recursively removed or written to
    Script unsafeIdentifierScript;
    unsafeIdentifierScript.setIdentifier(QStringLiteral("../.."));
    unsafeIdentifierScript.setScriptPath(QStringLiteral("/stored/script.qml"));
    const QString unsafeIdentifierRepositoryPath =
        unsafeIdentifierScript.scriptRepositoryPath(true);
    const QString unsafeIdentifierScriptPath = unsafeIdentifierScript.getScriptPath();

    // Unsafe script names fall back to the file name of the stored script path
    Script unsafeScriptNameScript;
    unsafeScriptNameScript.setIdentifier(QStringLiteral("example-script"));
    unsafeScriptNameScript.setInfoJson(QStringLiteral(R"({"script":"../../evil.qml"})"));
    unsafeScriptNameScript.setScriptPath(QStringLiteral("/stored/example.qml"));
    const QString repositoryPath = unsafeScriptNameScript.scriptRepositoryPath();
    const QString unsafeScriptNamePath = unsafeScriptNameScript.getScriptPath();

    if (oldXdgDataHome.isNull()) {
        qunsetenv("XDG_DATA_HOME");
    } else {
        qputenv("XDG_DATA_HOME", oldXdgDataHome);
    }

    QVERIFY(unsafeIdentifierRepositoryPath.isEmpty());
    QCOMPARE(unsafeIdentifierScriptPath, QStringLiteral("/stored/script.qml"));
    QVERIFY(!repositoryPath.isEmpty());
    QCOMPARE(unsafeScriptNamePath, repositoryPath + QStringLiteral("/example.qml"));
}

void TestScript::testApplySettingsAndReloadEngine() {
    SettingsService appSettings;
    const QString trackingKey = QStringLiteral("appMetrics/disableTracking");
    const QVariant previousTrackingSetting = appSettings.value(trackingKey);
    appSettings.setValue(trackingKey, true);
    const auto restoreTracking = qScopeGuard([&]() {
        if (previousTrackingSetting.isValid()) {
            appSettings.setValue(trackingKey, previousTrackingSetting);
        } else {
            appSettings.remove(trackingKey);
        }
    });

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("url-title.qml"));
    const QDateTime initialTimestamp = QDateTime::currentDateTime().addSecs(-60);
    const auto writeScript = [&](const QByteArray &prefix, int revision) {
        const QByteArray source = QByteArray(R"(
import QtQml
QtObject {
    property string title
    property var settingsVariables: [
        { identifier: "title", name: "Title", type: "string", default: "initial" }
    ]
    function fetchUrlTitleHook(url) { return ")") +
                                  prefix + QByteArray(R"(" + title }
})");
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate) ||
            file.write(source) != source.size() || !file.flush()) {
            return false;
        }
        // Give each edit a distinct timestamp for QML's disk cache.
        return file.setFileTime(initialTimestamp.addSecs(revision),
                                QFileDevice::FileModificationTime);
    };
    QVERIFY(writeScript("", 0));

    Script script;
    script.setName(QStringLiteral("URL title test"));
    script.setScriptPath(path);
    script.setEnabled(true);
    QVERIFY(script.store());
    auto *service = ScriptingService::instance();
    const auto cleanup = qScopeGuard([&]() {
        script.remove();
        service->reloadEngine();
    });
    service->reloadEngine();

    const auto title = [service]() {
        return service->callFetchUrlTitleHook(QStringLiteral("https://example.com"));
    };
    QCOMPARE(title(), QStringLiteral("initial"));

    ScriptingSettingsWidget settings;
    settings.initialize();
    auto *editor = settings.findChild<QLineEdit *>(QStringLiteral("stringLineEdit"));
    QVERIFY(editor);
    QCOMPARE(editor->text(), QStringLiteral("initial"));
    QVERIFY(Script::fetch(script.getId()).getSettingsVariablesJsonObject().isEmpty());

    editor->setText(QStringLiteral("updated"));
    QCOMPARE(title(), QStringLiteral("initial"));
    settings.storeSettings();
    QCOMPARE(title(), QStringLiteral("updated"));

    QVERIFY(writeScript("First edit: ", 1));
    settings.storeSettings();
    QCOMPARE(title(), QStringLiteral("updated"));

    auto *reload = settings.findChild<QPushButton *>(QStringLiteral("scriptReloadEngineButton"));
    QVERIFY(reload);
    reload->click();
    QCOMPARE(title(), QStringLiteral("First edit: updated"));

    QVERIFY(writeScript("Second edit: ", 2));
    auto *reload2 = settings.findChild<QPushButton *>(QStringLiteral("scriptReloadEngineButton2"));
    QVERIFY(reload2);
    reload2->click();
    QCOMPARE(title(), QStringLiteral("Second edit: updated"));
}

void TestScript::testTagActionsApi() {
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    NoteFolder folder;
    folder.setName(QStringLiteral("Tag action test folder"));
    folder.setLocalPath(directory.path());
    QVERIFY(folder.store());

    SettingsService settings;
    const QString folderKey = QStringLiteral("currentNoteFolderId");
    const QVariant previousFolder = settings.value(folderKey);
    const auto cleanup = qScopeGuard([&]() {
        QSqlDatabase::removeDatabase(QStringLiteral("note_folder"));
        if (previousFolder.isValid()) {
            settings.setValue(folderKey, previousFolder);
        } else {
            settings.remove(folderKey);
        }
        folder.remove();
    });
    settings.setValue(folderKey, folder.getId());
    QVERIFY(DatabaseService::createNoteFolderConnection());
    QVERIFY(DatabaseService::setupNoteFolderTables());

    const Tag first = Tag::getTagByNameBreadcrumbList(
        {QStringLiteral("First branch"), QStringLiteral("Shared tag")}, true);
    const Tag second = Tag::getTagByNameBreadcrumbList(
        {QStringLiteral("Second branch"), QStringLiteral("Shared tag")}, true);
    QVERIFY(first.isFetched());
    QVERIFY(second.isFetched());
    QVERIFY(first.getId() != second.getId());
    QVERIFY(first.getParentId() != second.getParentId());

    const QString source = QStringLiteral(R"(
            (function() {
                script.registerCustomAction("minimal", "Minimal action");
                script.registerCustomAction("legacy", "Note-list action",
                                            "", "", false, true, true);
                script.registerCustomAction("tag", "Tag-list action",
                                            "", "", false, true, false, true);
                const first = script.fetchTagById(%1);
                const second = script.fetchTagById(%2);
                return script.selectedTagIds().length === 0 &&
                       first.id === %1 && second.id === %2 &&
                       first.name === second.name && first.parentId !== second.parentId &&
                       script.fetchTagById(-1) === null;
            })()
        )")
                               .arg(first.getId())
                               .arg(second.getId());
    QQmlExpression expression(ScriptingService::instance()->engine()->rootContext(), nullptr,
                              source);

    const QVariant result = expression.evaluate();
    QVERIFY2(!expression.hasError(), qPrintable(expression.error().toString()));
    QVERIFY(result.toBool());
}
