#include "test_notes.h"

#include <QAbstractButton>
#include <QCheckBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QDir>
#include <QDrag>
#include <QDragEnterEvent>
#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QHelpEvent>
#include <QHoverEvent>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QSaveFile>
#include <QScopeGuard>
#include <QSet>
#include <QSqlQuery>
#include <QString>
#include <QTabBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextDocument>
#include <QTextLayout>
#include <QTextStream>
#include <QToolTip>
#include <QTreeWidget>
#include <QUuid>
#include <QtTest>
#include <memory>

#include "dialogs/joplinimportdialog.h"
#include "dialogs/localtrashdialog.h"
#include "dialogs/quickopennotedialog.h"
#include "entities/bookmark.h"
#include "entities/commandsnippet.h"
#include "entities/notefolder.h"
#include "entities/notehistory.h"
#include "entities/notesubfolder.h"
#include "entities/tag.h"
#include "entities/trashitem.h"
#include "helpers/notetabmenu.h"
#include "libraries/qmarkdowntextedit/markdownhighlighter.h"
#include "libraries/qmarkdowntextedit/qmarkdowntextedit.h"
#include "libraries/qmarkdowntextedit/qplaintexteditsearchwidget.h"
#include "mainwindow.h"
#include "services/savedpropertyviewstore.h"
#include "services/settingsservice.h"
#include "utils/callouts.h"
#include "utils/directorycopy.h"
#include "utils/gui.h"
#include "utils/mathpreview.h"
#include "utils/misc.h"
#include "utils/schema.h"
#include "utils/unlinkedmentions.h"
#include "utils/urlhandler.h"
#include "widgets/backlinkwidget.h"
#include "widgets/notedragtreewidget.h"
#include "widgets/notelinkpreview.h"
#include "widgets/savedpropertyviewswidget.h"

#ifdef USE_QLITEHTML
#include "widgets/htmlpreviewwidget.h"
#endif

#if QT_VERSION >= QT_VERSION_CHECK(5, 10, 0)
#include <QRandomGenerator>
#endif

#ifdef Q_OS_UNIX
#include <unistd.h>
#endif

#include "helpers/codetohtmlconverter.h"
#include "services/databaseservice.h"

// TestNotes::TestNotes()
//{
//}

QString TestNotes::uniqueTestName(const QString &baseName) const {
#if QT_VERSION >= QT_VERSION_CHECK(5, 11, 0)
    return baseName + QStringLiteral("-") + QUuid::createUuid().toString(QUuid::WithoutBraces);
#else
    // QUuid::WithoutBraces was introduced in Qt 5.11; strip the surrounding braces manually
    return baseName + QStringLiteral("-") + QUuid::createUuid().toString().mid(1, 36);
#endif
}

void TestNotes::testUnlinkedMentionsRequestedOnlyWhenVisibleAndExpanded() {
    BacklinkWidget widget;
    QSignalSpy requests(&widget, &BacklinkWidget::mentionsRequested);
    widget.setResults({}, {}, QStringLiteral("Atlas"), 1);
    QCOMPARE(widget.topLevelItemCount(), 1);
    widget.show();
    widget.filterResults(QStringLiteral("Atlas"));
    QVERIFY(!widget.shouldScanMentions());
    QCOMPARE(requests.size(), 0);

    widget.topLevelItem(0)->setExpanded(true);
    QVERIFY(widget.shouldScanMentions());
    QCOMPARE(requests.size(), 1);
    widget.setResults({}, {}, QStringLiteral("Atlas"), 1, true);
    QVERIFY(widget.shouldScanMentions());
    QCOMPARE(requests.size(), 1);

    widget.hide();
    QVERIFY(!widget.shouldScanMentions());
    widget.show();
    QCOMPARE(requests.size(), 2);
    widget.setResults({}, {}, QStringLiteral("Another note"), 2);
    QVERIFY(!widget.shouldScanMentions());
    QCOMPARE(requests.size(), 2);
}

void TestNotes::testUnlinkedMentionBoundariesAndOffsets() {
    const auto text = UnlinkedMentions::normalizedText(
        QStringLiteral("🐈 café; cafés; décafé; café_2;\r\n**CAFÉ** and café"));
    const auto hits =
        UnlinkedMentions::find(text, UnlinkedMentions::titlePattern(QStringLiteral("café")));
    QCOMPARE(hits.size(), 3);
    QCOMPARE(hits.at(0).position, text.indexOf(QStringLiteral("café")));
    QCOMPARE(hits.at(1).position, text.indexOf(QStringLiteral("CAFÉ")));
    QCOMPARE(hits.at(1).text, QStringLiteral("CAFÉ"));
    QCOMPARE(hits.at(2).position, text.lastIndexOf(QStringLiteral("café")));
    QCOMPARE(hits.at(2).snippet, QStringLiteral("**CAFÉ** and ‹café›"));

    QTextDocument document;
    document.setPlainText(text);
    QCOMPARE(UnlinkedMentions::normalizedText(document.toRawText()), text);
    QTextCursor cursor(&document);
    cursor.setPosition(hits.at(2).position);
    cursor.setPosition(hits.at(2).position + hits.at(2).text.size(), QTextCursor::KeepAnchor);
    QCOMPARE(cursor.selectedText(), QStringLiteral("café"));

    const auto cpp = UnlinkedMentions::find(QStringLiteral("XC++ C++17"),
                                            UnlinkedMentions::titlePattern(QStringLiteral("C++")));
    QCOMPARE(cpp.size(), 1);
    QCOMPARE(cpp.at(0).position, 5);
}

void TestNotes::testUnlinkedMentionsSkipLinksAndCode() {
    const auto text = QStringLiteral(
        "[Project Atlas](https://example.com/a_(b))\n"
        "[**Project Atlas**][ref] ![Project Atlas](pic.png) [[Project Atlas|alias]]\n"
        "<Project Atlas.md> <a href=\"url\">Project Atlas</a> <code>Project Atlas</code>\n"
        "`Project Atlas` `` ` Project Atlas ``\n\n"
        "[ref]: <Project Atlas.md> \"Project Atlas\"\n\n"
        "    Project Atlas\n\n"
        "> ~~~ text\n> Project Atlas\n> ~~~\n\n"
        "```md\nProject Atlas\n````\n\n"
        "<pre>Project Atlas</pre>\n\n"
        "Project Atlas and Project Atlas");
    const auto pattern = UnlinkedMentions::titlePattern(QStringLiteral("Project Atlas"));
    const auto hits = UnlinkedMentions::find(text, pattern);
    QCOMPARE(hits.size(), 2);
    QCOMPARE(hits.at(0).position, text.lastIndexOf(QLatin1Char('\n')) + 1);
    QCOMPARE(hits.at(1).position, text.lastIndexOf(QStringLiteral("Project Atlas")));
    QVERIFY(hits.at(0).snippet != hits.at(1).snippet);

    const auto urlText = QStringLiteral("<note://Atlas> https://example.com/Atlas Atlas");
    const auto urls =
        UnlinkedMentions::find(urlText, UnlinkedMentions::titlePattern(QStringLiteral("Atlas")));
    QCOMPARE(urls.size(), 1);
    QCOMPARE(urls.at(0).position, urlText.lastIndexOf(QStringLiteral("Atlas")));
}

namespace {
class TestableNoteDragTree : public NoteDragTreeWidget {
   public:
    using NoteDragTreeWidget::canDropItems;
    using NoteDragTreeWidget::chooseDropAction;
    using NoteDragTreeWidget::dragEnterEvent;
    using NoteDragTreeWidget::dragLeaveEvent;
    using NoteDragTreeWidget::dropEvent;
    using NoteDragTreeWidget::mimeData;
    using NoteDragTreeWidget::setInternalDragCursor;
    using NoteDragTreeWidget::startDrag;
};
}    // namespace

void TestNotes::testFolderExpansionActions_data() {
    QTest::addColumn<bool>("noteTreeMode");
    QTest::newRow("note-list-tree") << true;
    QTest::newRow("subfolders-panel") << false;
}

void TestNotes::testFolderExpansionActions() {
    QFETCH(bool, noteTreeMode);
    TestableNoteDragTree tree;
    auto *root = noteTreeMode ? new QTreeWidgetItem(&tree) : tree.invisibleRootItem();
    auto *branch = new QTreeWidgetItem(root);
    auto *nested = new QTreeWidgetItem(branch);
    new QTreeWidgetItem(nested);
    auto *sibling = new QTreeWidgetItem(root);
    new QTreeWidgetItem(sibling);

    QTreeWidgetItem *note = nullptr;
    if (noteTreeMode) {
        note = new QTreeWidgetItem(branch);
        note->setData(0, Qt::UserRole + 1, MainWindow::NoteType);
        tree.setCurrentItem(note);
    }

    QMenu menu;
    tree.addFolderExpansionActions(menu, tree.indexFromItem(branch));
    const auto actions = menu.actions();
    QCOMPARE(actions.size(), 4);
    auto action = [&actions](const QString &text) -> QAction * {
        for (auto *entry : actions) {
            if (entry->text() == text) {
                return entry;
            }
        }
        return nullptr;
    };
    auto *collapseAll = action(QStringLiteral("Collapse all folders"));
    auto *expandAll = action(QStringLiteral("Expand all folders"));
    auto *collapseBranch = action(QStringLiteral("Collapse this branch"));
    auto *expandBranch = action(QStringLiteral("Expand this branch"));
    QVERIFY(collapseAll && expandAll && collapseBranch && expandBranch);

    expandAll->trigger();
    QVERIFY(branch->isExpanded() && nested->isExpanded() && sibling->isExpanded());
    if (noteTreeMode) {
        QVERIFY(root->isExpanded());
        QVERIFY(!note->isExpanded());
    }

    QSignalSpy collapsed(&tree, &QTreeWidget::itemCollapsed);
    collapseBranch->trigger();
    QCOMPARE(collapsed.count(), 2);
    QVERIFY(!branch->isExpanded() && !nested->isExpanded() && sibling->isExpanded());

    expandBranch->trigger();
    QVERIFY(branch->isExpanded() && nested->isExpanded() && sibling->isExpanded());

    collapseAll->trigger();
    QVERIFY(!branch->isExpanded() && !nested->isExpanded() && !sibling->isExpanded());
    if (noteTreeMode) {
        QVERIFY(!root->isExpanded());
        QCOMPARE(tree.currentItem(), note);
    }

    QMenu backgroundMenu;
    tree.addFolderExpansionActions(backgroundMenu);
    QCOMPARE(backgroundMenu.actions().size(), 2);
}

void TestNotes::testNoteDragMimeData() {
    NoteSubFolder parent;
    parent.setName(uniqueTestName(QString::fromUtf8("Drag café folder")));
    QVERIFY(parent.store());
    NoteSubFolder child;
    child.setName(QStringLiteral("child"));
    child.setParentId(parent.getId());
    QVERIFY(child.store());
    Note nested;
    nested.setName(uniqueTestName(QStringLiteral("Nested")));
    nested.setNoteSubFolderId(child.getId());
    QVERIFY(nested.store());
    Note loose;
    loose.setName(uniqueTestName(QString::fromUtf8("Loose café note")));
    QVERIFY(loose.store());

    TestableNoteDragTree tree;
    auto addItem = [&tree](int id, int type) {
        auto *item = new QTreeWidgetItem(&tree);
        item->setData(0, Qt::UserRole, id);
        item->setData(0, Qt::UserRole + 1, type);
        return item;
    };
    // Deliberately use a flat tree: ancestor filtering must use the folder database.
    auto *parentItem = addItem(parent.getId(), MainWindow::FolderType);
    auto *childItem = addItem(child.getId(), MainWindow::FolderType);
    auto *nestedItem = addItem(nested.getId(), MainWindow::NoteType);
    auto *looseItem = addItem(loose.getId(), MainWindow::NoteType);
    auto *rootItem = addItem(0, MainWindow::FolderType);
    auto *invalidItem = addItem(-1, MainWindow::FolderType);
    std::unique_ptr<QMimeData> mixed(
        tree.mimeData({parentItem, childItem, nestedItem, looseItem, rootItem, invalidItem}));
    QCOMPARE(mixed->urls(), QList<QUrl>({QUrl::fromLocalFile(parent.fullPath()),
                                         QUrl::fromLocalFile(loose.fullNoteFilePath())}));
    QVERIFY(mixed->hasFormat(QStringLiteral("application/x-qownnotes-items")));
    QCOMPARE(tree.model()->supportedDropActions(), Qt::DropActions(Qt::CopyAction));
    QVERIFY(!tree.model()->dropMimeData(mixed.get(), Qt::CopyAction, -1, 0, QModelIndex()));
    std::unique_ptr<QMimeData> notes(tree.mimeData({nestedItem, looseItem}));
    QCOMPARE(notes->urls().size(), 2);
    QCOMPARE(notes->urls().first().toLocalFile(), nested.fullNoteFilePath());
    std::unique_ptr<QMimeData> nestedOnly(tree.mimeData({nestedItem}));
    QVERIFY(!tree.canDropItems(nestedOnly.get(), child.getId()));
    QVERIFY(tree.canDropItems(nestedOnly.get(), parent.getId()));
    std::unique_ptr<QMimeData> rootOnly(tree.mimeData({looseItem}));
    QVERIFY(!tree.canDropItems(rootOnly.get(), 0));
    QVERIFY(tree.canDropItems(rootOnly.get(), child.getId()));
    QVERIFY(tree.canDropItems(notes.get(), child.getId()));
    QVERIFY(!tree.canDropItems(mixed.get(), child.getId()));
    std::unique_ptr<QMimeData> empty(tree.mimeData({rootItem, invalidItem}));
    QVERIFY(empty->urls().isEmpty());
    QVERIFY(!tree.canDropItems(empty.get(), 0));

    QVERIFY(nested.remove(false));
    QVERIFY(loose.remove(false));
    QVERIFY(child.remove());
    QVERIFY(parent.remove());
}

void TestNotes::testNoteDragRejectsExternalDrops() {
    TestableNoteDragTree tree;
    QMimeData data;
    data.setUrls({QUrl::fromLocalFile(QStringLiteral("/external/note.md"))});
    // A MIME marker alone must not authorize an internal move.
    data.setData(QStringLiteral("application/x-qownnotes-items"), QByteArrayLiteral("1"));
    QDragEnterEvent enter(QPoint(1, 1), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    tree.dragEnterEvent(&enter);
    QVERIFY(!enter.isAccepted());
    QDropEvent drop(QPointF(1, 1), Qt::CopyAction, &data, Qt::LeftButton, Qt::NoModifier);
    QSignalSpy moves(&tree, &NoteDragTreeWidget::moveRequested);
    tree.dropEvent(&drop);
    QVERIFY(!drop.isAccepted());
    QCOMPARE(moves.count(), 0);
}

void TestNotes::testNoteDragStartsWithoutConfirmation() {
    SettingsService settings;
    const QString key = QStringLiteral("MessageBoxOverride/drag-notes-and-folders");
    const bool hadOverride = settings.contains(key);
    const QVariant previousOverride = settings.value(key);
    const auto restore = qScopeGuard([&]() {
        if (hadOverride) {
            settings.setValue(key, previousOverride);
        } else {
            settings.remove(key);
        }
    });
    settings.remove(key);
    Note note;
    note.setName(uniqueTestName(QStringLiteral("CancelledDrag")));
    QVERIFY(note.store());
    TestableNoteDragTree tree;
    auto *item = new QTreeWidgetItem(&tree);
    item->setData(0, Qt::UserRole, note.getId());
    item->setData(0, Qt::UserRole + 1, MainWindow::NoteType);
    item->setSelected(true);
    QSignalSpy saves(&tree, &NoteDragTreeWidget::saveRequested);
    QSignalSpy moves(&tree, &NoteDragTreeWidget::moveRequested);
    bool sawConfirmation = false;
    QTimer::singleShot(0, &tree, [&]() {
        auto *dialog = qobject_cast<QMessageBox *>(QApplication::activeModalWidget());
        if (dialog) {
            sawConfirmation = dialog->checkBox() != nullptr;
            dialog->done(QMessageBox::No);
        }
        // Cancel the native drag without dropping anything or changing the filesystem.
        QDrag::cancel();
    });
    tree.startDrag(Qt::CopyAction);
    QVERIFY(!sawConfirmation);
    QCOMPARE(saves.count(), 1);
    QCOMPARE(moves.count(), 0);
    if (QApplication::platformName() == QStringLiteral("minimal") ||
        QApplication::platformName() == QStringLiteral("offscreen")) {
        // Headless Qt schedules drag cleanup after exec(), even for a cancelled drag.
        // A stack-allocated drag would already be destroyed here and can also be
        // deleted while still on the stack during a nested confirmation dialog.
        QPointer<QDrag> drag = tree.findChild<QDrag *>();
        QVERIFY(!drag.isNull());
        QPointer<QMimeData> mimeData = drag->mimeData();
        QVERIFY(!mimeData.isNull());
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QVERIFY(drag.isNull());
        QVERIFY(mimeData.isNull());
    }
    QVERIFY(Note::fetch(note.getId()).isFetched());
    QVERIFY(note.remove(false));
}

void TestNotes::testNoteDropChoice_data() {
    QTest::addColumn<int>("modifiers");
    QTest::addColumn<QString>("button");
    QTest::addColumn<int>("expectedAction");
    QTest::newRow("ctrl") << int(Qt::ControlModifier) << QString() << int(Qt::CopyAction);
    QTest::newRow("shift") << int(Qt::ShiftModifier) << QString() << int(Qt::MoveAction);
    QTest::newRow("ctrl-shift") << int(Qt::ControlModifier | Qt::ShiftModifier) << QString()
                                << int(Qt::CopyAction);
    QTest::newRow("choose-copy") << 0 << QStringLiteral("Copy") << int(Qt::CopyAction);
    QTest::newRow("choose-move") << 0 << QStringLiteral("Move") << int(Qt::MoveAction);
    QTest::newRow("escape") << 0 << QStringLiteral("Escape") << int(Qt::IgnoreAction);
    QTest::newRow("cancel") << 0 << QStringLiteral("Cancel") << int(Qt::IgnoreAction);
}

void TestNotes::testNoteDropChoice() {
    QFETCH(int, modifiers);
    QFETCH(QString, button);
    QFETCH(int, expectedAction);
    TestableNoteDragTree tree;
    const QPoint dropPosition(80, 80);
    bool sawMenu = false;
    bool atDropPosition = false;
    if (!button.isEmpty()) {
        QTimer::singleShot(0, &tree, [&]() {
            auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
            if (!menu) {
                return;
            }
            sawMenu = true;
            atDropPosition = menu->geometry().contains(dropPosition);
            if (button == QStringLiteral("Escape")) {
                QTest::keyClick(menu, Qt::Key_Escape);
            } else {
                for (auto *choice : menu->actions()) {
                    if (choice->text() == button) {
                        QTest::mouseClick(menu, Qt::LeftButton, Qt::NoModifier,
                                          menu->actionGeometry(choice).center());
                        return;
                    }
                }
                menu->close();
            }
        });
    }
    QCOMPARE(int(tree.chooseDropAction(Qt::KeyboardModifiers(modifiers), dropPosition)),
             expectedAction);
    QCOMPARE(sawMenu, !button.isEmpty());
    QCOMPARE(atDropPosition, !button.isEmpty());
}

void TestNotes::testNoteDragCursor() {
    TestableNoteDragTree tree;
    auto *drag = new QDrag(&tree);
    const QPixmap copyCursor = drag->dragCursor(Qt::CopyAction);
    tree.setInternalDragCursor(drag, Qt::ShiftModifier);
    const QPixmap moveCursor = drag->dragCursor(Qt::CopyAction);
    QVERIFY(!moveCursor.isNull());
    QVERIFY(moveCursor.toImage() != copyCursor.toImage());
    tree.setInternalDragCursor(drag, Qt::ControlModifier);
    QCOMPARE(drag->dragCursor(Qt::CopyAction).toImage(), copyCursor.toImage());
    tree.setInternalDragCursor(drag, Qt::ControlModifier | Qt::ShiftModifier);
    QCOMPARE(drag->dragCursor(Qt::CopyAction).toImage(), copyCursor.toImage());
    tree.setInternalDragCursor(drag, Qt::ShiftModifier);
    QDragLeaveEvent leave;
    tree.dragLeaveEvent(&leave);
    QCOMPARE(drag->dragCursor(Qt::CopyAction).toImage(), copyCursor.toImage());
}

void TestNotes::testDirectoryCopy() {
    QTemporaryDir temp;
    QVERIFY(temp.isValid());
    const QString source = temp.filePath(QString::fromUtf8("source café"));
    const QString destination = temp.filePath(QStringLiteral("copy"));
    QVERIFY(QDir().mkpath(source + QStringLiteral("/child")));
    auto writeFile = [](const QString &path, const QByteArray &contents) {
        QFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
    };
    QVERIFY(writeFile(source + QStringLiteral("/.hidden"), "hidden"));
    QVERIFY(writeFile(source + QStringLiteral("/child/note.md"), "# Original"));
    QString error;
    QVERIFY2(Utils::copyDirectory(source, destination, &error), qPrintable(error));
    QFile copy(destination + QStringLiteral("/child/note.md"));
    QVERIFY(copy.open(QIODevice::ReadOnly));
    QCOMPARE(copy.readAll(), QByteArray("# Original"));
    QVERIFY(QFile::exists(destination + QStringLiteral("/.hidden")));
    QVERIFY(!Utils::copyDirectory(source, destination, &error));
    QVERIFY(!Utils::copyDirectory(source, source, &error));
    QVERIFY(!Utils::copyDirectory(source, source + QStringLiteral("/nested-copy"), &error));
#ifdef Q_OS_UNIX
    QVERIFY(
        QFile::link(source + QStringLiteral("/child/note.md"), source + QStringLiteral("/link")));
    const QString failedDestination = temp.filePath(QStringLiteral("failed-copy"));
    QVERIFY(!Utils::copyDirectory(source, failedDestination, &error));
    QVERIFY(!QFileInfo::exists(failedDestination));
    QVERIFY(QDir(temp.path())
                .entryList({QStringLiteral(".qownnotes-copy-*")},
                           QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot)
                .isEmpty());
#endif
    QVERIFY(QFile::exists(source + QStringLiteral("/child/note.md")));
}

void TestNotes::testCopiedNotePath() {
    QTemporaryDir target;
    QVERIFY(target.isValid());
    Note original = createTestNote(uniqueTestName(QStringLiteral("CopyPath")), 0,
                                   QStringLiteral("# Original\n"));
    QVERIFY(original.isFetched());
    QString firstPath;
    QVERIFY(original.copyToPath(target.path(), QString(), &firstPath));
    QVERIFY(QFile::exists(firstPath));
    QString secondPath;
    QVERIFY(original.copyToPath(target.path(), QString(), &secondPath));
    QVERIFY(QFile::exists(secondPath));
    QVERIFY(firstPath != secondPath);
    QVERIFY(original.fileExists());
    QFile first(firstPath);
    QVERIFY(first.open(QIODevice::ReadOnly));
    QCOMPARE(first.readAll(), original.getNoteText().toUtf8());
    QString failedPath = QStringLiteral("stale");
    QVERIFY(
        !original.copyToPath(target.filePath(QStringLiteral("missing")), QString(), &failedPath));
    QVERIFY(failedPath.isEmpty());
    QVERIFY(QFile::remove(original.fullNoteFilePath()));
    QVERIFY(original.remove(false));
}

void TestNotes::testEmojiDisplayName_data() {
    QTest::addColumn<bool>("allowDifferentFileName");
    QTest::addColumn<QString>("text");
    QTest::addColumn<QString>("name");
    QTest::addColumn<QString>("expectedName");
    QTest::addColumn<QString>("expectedEmoji");

    const QString emoji = QString::fromUtf8("😀");
    const QString name = QStringLiteral("test.01");
    QTest::newRow("independent-filename")
        << true << emoji + QStringLiteral(" Heading\nBody") << name << name << emoji;
    QTest::newRow("independent-filename-markdown-heading")
        << true << QStringLiteral("\n# ") + emoji + QStringLiteral(" Heading\nBody") << name << name
        << emoji;
    QTest::newRow("independent-filename-frontmatter")
        << true << QStringLiteral("---\nkey: value\n---\n") + emoji + QStringLiteral(" Heading")
        << name << name << emoji;
    QTest::newRow("independent-filename-with-emoji")
        << true << emoji + QStringLiteral(" Heading") << emoji + name << emoji + name << emoji;
    QTest::newRow("independent-filename-no-emoji")
        << true << QStringLiteral("Heading") << name << name << QString();
    QTest::newRow("headline-derived-name")
        << false << emoji + QStringLiteral(" Heading\nBody") << QStringLiteral("Heading")
        << QStringLiteral("Heading") << emoji;
    QTest::newRow("headline-derived-name-with-emoji")
        << false << emoji + QStringLiteral(" Heading") << emoji + QStringLiteral(" Heading")
        << QStringLiteral("Heading") << emoji;
}

void TestNotes::testEmojiDisplayName() {
    QFETCH(bool, allowDifferentFileName);
    QFETCH(QString, text);
    QFETCH(QString, name);
    QFETCH(QString, expectedName);
    QFETCH(QString, expectedEmoji);

    NoteFolder folder = NoteFolder::currentNoteFolder();
    const QString key = QStringLiteral("allowDifferentNoteFileName");
    const QVariant previous = folder.settingsValue(key);
    const auto restoreSetting = qScopeGuard([&]() { folder.setSettingsValue(key, previous); });
    folder.setSettingsValue(key, allowDifferentFileName);

    Note note;
    note.setName(name);
    note.setNoteText(text);
    QCOMPARE(note.getNameWithoutLeadingEmoji(), expectedName);
    QCOMPARE(note.getLeadingEmoji(), expectedEmoji);
    QCOMPARE(note.getName(), name);
}

void TestNotes::testResourceFileNames_data() {
    QTest::addColumn<QString>("encodedName");
    QTest::addColumn<QString>("expectedName");
    QTest::newRow("plain") << QStringLiteral("image.png") << QStringLiteral("image.png");
    QTest::newRow("encoded") << QStringLiteral("caf%C3%A9%20image.png")
                             << QString::fromUtf8("café image.png");
    QTest::newRow("dots-in-name") << QStringLiteral("image..png") << QStringLiteral("image..png");
    QTest::newRow("decode-once") << QStringLiteral("literal%252Fname.png")
                                 << QStringLiteral("literal%2Fname.png");
    QTest::newRow("subfolder") << QStringLiteral("sub/image.png")
                               << QStringLiteral("sub/image.png");
    QTest::newRow("encoded-subfolder")
        << QStringLiteral("sub%2Fimage.png") << QStringLiteral("sub/image.png");
    // A backslash is a subfolder separator on Windows and a file name character elsewhere
    QTest::newRow("backslash") << QStringLiteral("sub%5Cimage.png")
                               << QStringLiteral("sub\\image.png");
#ifdef Q_OS_WIN
    const QString expectedColonName;
#else
    // Colons are valid file name characters on Linux and macOS
    const QString expectedColonName = QStringLiteral("10:30 image.png");
#endif
    QTest::newRow("colon") << QStringLiteral("10%3A30%20image.png") << expectedColonName;
    const QStringList unsafeNames = {QStringLiteral("../secret"),
                                     QStringLiteral("../../secret"),
                                     QStringLiteral("..%2f..%2Fsecret"),
                                     QStringLiteral("%2e%2e%2fsecret"),
                                     QStringLiteral("sub/../../secret"),
                                     QStringLiteral("/secret"),
                                     QStringLiteral("%2Fsecret"),
                                     QStringLiteral("image%00.png"),
                                     QStringLiteral("..")};
    for (const QString &name : unsafeNames) {
        QTest::newRow(qPrintable(name)) << name << QString();
    }
#ifdef Q_OS_WIN
    const QStringList unsafeWindowsNames = {
        QStringLiteral("..%5c..%5Csecret"), QStringLiteral("..\\secret"),
        QStringLiteral("%5C%5Cserver%5Csecret"), QStringLiteral("C%3Asecret")};
    for (const QString &name : unsafeWindowsNames) {
        QTest::newRow(qPrintable(name)) << name << QString();
    }
#endif
}

void TestNotes::testResourceFileNames() {
    QFETCH(QString, encodedName);
    QFETCH(QString, expectedName);
    Note note;
    // Prefixes used for notes in subfolders and legacy file URLs remain supported.
    const QStringList prefixes = {QString(), QStringLiteral("../../"), QStringLiteral("file://")};
    for (const QString &prefix : prefixes) {
        note.setNoteText(QStringLiteral("![image](%1media/%2)\n[attachment](%1attachments/%2)")
                             .arg(prefix, encodedName));
        const QStringList expected =
            expectedName.isEmpty() ? QStringList() : QStringList{expectedName};
        QCOMPARE(note.getMediaFileList(), expected);
        QCOMPARE(note.getAttachmentsFileList(), expected);
    }
}

void TestNotes::testMoveNoteWithSeveralLinksOnOneLine() {
    NoteSubFolder subFolder = createTestNoteSubFolder(uniqueTestName(QStringLiteral("Links")));
    Note note = createTestNote(
        uniqueTestName(QStringLiteral("Links")), subFolder.getId(),
        QStringLiteral(
            "[website](https://example.com) with code 4417, "
            "see [all](attachments/) or [contract](attachments/contract.pdf)\n"
            "[Photo](photo) [3] itinerary.pdf](attachments/3%5D%20itinerary.pdf)\n"
            "For contract.pdf, see [trip](trip.md), `[a](b)` or "
            "[contract.v3](signed).pdf](attachments/contract.pdf)\n"
            "For my doc.pdf, see [trip](trip.md) or [download](attachments/my doc.pdf)\n"
            "[![map](media/map.png) Offer](signed).pdf](attachments/contract.pdf)\n"
            "[trip](trip.md) and contract.pdf](attachments/contract.pdf)\n"
            "![Photo by [Anna](trip.md)](media/city map.png)\n"
            "[![Preview\n[2025] [Q3]](thumb.png)](attachments/contract.pdf)\n"
            "[site](https://example.com/?q=[text](attachments/a.pdf)) and "
            "[3] itinerary.pdf](attachments/3%5D%20itinerary.pdf)\n"
            "[site](https://example.com/?q=[text](attachments/a.pdf)) and "
            "\"](attachments/example.pdf)\"\n"
            "C:\\\\[contract](attachments/contract.pdf)\n"
            "[offer](attachments/100%_final.pdf) ![خريطة](media/خريطة (1).png)\n"
            "![map](media/city%20map.png) walk to ![room](<media/room.png> \"Room\")\n"
            "[plan](media/plan.png) ![legacy](file%3A//media/legacy.png)\n"
            "<https://example.com/?a=1&q=![text](media/example.png)>\n"
            "<https://example.com/C:\\test?q=[text](attachments/example.pdf)>\n"
            "[Use `![`\nin a plan](media/plan.png)\n"
            "[site](https://example.com \"[text](attachments/example.pdf)\") <a\n"
            "href=\"https://example.com/?q=[text](attachments/example.pdf)\">site</a>\n\n"
            "[link]: https://example.com/?q=[text](attachments/example.pdf)\r\n\r\n"
            "[usb](file:///media/usb/plan.pdf) ![drive](/media/usb/map.png)\n"
            "[![small](media/small.png){ width=300 }](media/big.png)\n"
            "[![shop](media/shop.png)](https://example.com/media/shop.jpg)\n"
            "![open](media/open.png ![next (2)](media/next.png)\n"
            "![old](file:///Notes%20(old%20(2019))/media/old.png) "
            "![cut](file:///Notes%20(cut/media/cut.png)\n"
            "![map](file://media/map.png) Markdown example: `](media/example.png)`\n"
            "![map](media/map.png) and \"](media/example.png)\"\n"
            "![photo](media/photo (1.png) and ](media/example.png)\n"
            "[site](https://example.com/../../attachments/contract.pdf)\n"
            "![remote](//example.com/media/remote.png)\n"
            "- ```\n      ```\n  [example](attachments/example.pdf)\n  ```\n\n"
            "\t[indented](attachments/indented.pdf) `](attachments/example.pdf)`\n"
            "\n![docs](https://example.org) Search for ](media/example.png) or "
            "![named](../") +
            QDir(notesPath).dirName() + QStringLiteral("/media/named.png)"));

    // Moving a note must only change the folders of its media files and attachments
    QVERIFY(note.updateRelativeMediaFileLinks(notesPath));
    QVERIFY(note.updateRelativeAttachmentFileLinks(notesPath));
    QCOMPARE(note.getNoteText().remove(QChar('\r')),
             QStringLiteral(
                 "[website](https://example.com) with code 4417, "
                 "see [all](attachments/) or [contract](../attachments/contract.pdf)\n"
                 "[Photo](photo) [3\\] itinerary.pdf](../attachments/3%5D%20itinerary.pdf)\n"
                 "For contract.pdf, see [trip](trip.md), `[a](b)` or "
                 "[contract.v3\\]\\(signed).pdf](../attachments/contract.pdf)\n"
                 "For my doc.pdf, see [trip](trip.md) or [download](../attachments/my doc.pdf)\n"
                 "[![map](../media/map.png) Offer\\]\\(signed).pdf](../attachments/contract.pdf)\n"
                 "[trip](trip.md) and contract.pdf](../attachments/contract.pdf)\n"
                 "![Photo by [Anna](trip.md)](../media/city map.png)\n"
                 "[![Preview\n[2025] [Q3]](thumb.png)](../attachments/contract.pdf)\n"
                 "[site](https://example.com/?q=[text](attachments/a.pdf)) and "
                 "[3\\] itinerary.pdf](../attachments/3%5D%20itinerary.pdf)\n"
                 "[site](https://example.com/?q=[text](attachments/a.pdf)) and "
                 "\"](attachments/example.pdf)\"\n"
                 "C:\\\\[contract](../attachments/contract.pdf)\n"
                 "[offer](../attachments/100%_final.pdf) ![خريطة](../media/خريطة (1).png)\n"
                 "![map](../media/city%20map.png) walk to ![room](<../media/room.png> \"Room\")\n"
                 "[plan](media/plan.png) ![legacy](../media/legacy.png)\n"
                 "<https://example.com/?a=1&q=![text](media/example.png)>\n"
                 "<https://example.com/C:\\test?q=[text](attachments/example.pdf)>\n"
                 "[Use `![`\nin a plan](media/plan.png)\n"
                 "[site](https://example.com \"[text](attachments/example.pdf)\") <a\n"
                 "href=\"https://example.com/?q=[text](attachments/example.pdf)\">site</a>\n\n"
                 "[link]: https://example.com/?q=[text](attachments/example.pdf)\n\n"
                 "[usb](file:///media/usb/plan.pdf) ![drive](/media/usb/map.png)\n"
                 "[![small](../media/small.png){ width=300 }](../media/big.png)\n"
                 "[![shop](../media/shop.png)](https://example.com/media/shop.jpg)\n"
                 "![open](../media/open.png ![next (2)](../media/next.png)\n"
                 "![old](file:///Notes%20(old%20(2019))/media/old.png) "
                 "![cut](file:///Notes%20(cut/media/cut.png)\n"
                 "![map](file://media/map.png) Markdown example: `](media/example.png)`\n"
                 "![map](../media/map.png) and \"](media/example.png)\"\n"
                 "![photo](../media/photo (1.png) and ](../media/example.png)\n"
                 "[site](https://example.com/../../attachments/contract.pdf)\n"
                 "![remote](//example.com/media/remote.png)\n"
                 "- ```\n      ```\n  [example](attachments/example.pdf)\n  ```\n\n"
                 "\t[indented](../attachments/indented.pdf) `](attachments/example.pdf)`\n"
                 "\n![docs](https://example.org) Search for ](media/example.png) or "
                 "![named](../media/named.png)"));

    QVERIFY(QFile::remove(note.fullNoteFilePath()));
    QVERIFY(note.remove(false));
    QVERIFY(subFolder.remove());
}

void TestNotes::testMoveNoteWithLinksToOtherFolder() {
    // The links lead to the folders in "Trips" and "Berlin", not to the ones of the note folder
    NoteSubFolder trips = createTestNoteSubFolder(uniqueTestName(QStringLiteral("Trips")));
    NoteSubFolder berlin = createTestNoteSubFolder(QStringLiteral("Berlin"), trips.getId());
    NoteSubFolder paris = createTestNoteSubFolder(QStringLiteral("Paris"), trips.getId());
    const QString fileName = uniqueTestName(QStringLiteral("my plan")) + QStringLiteral(".pdf");
    for (const QString &path : {notesPath, trips.fullPath(), berlin.fullPath()}) {
        for (const QString &folder : {QStringLiteral("/media"), QStringLiteral("/attachments")}) {
            QVERIFY(QDir().mkpath(path + folder));
            QFile file(path + folder + QChar('/') + fileName);
            QVERIFY(file.open(QIODevice::WriteOnly));
        }
    }

    const QString url = QString::fromLatin1(QUrl::toPercentEncoding(fileName));
    const QString text = QStringLiteral(
        "[plan](../media/%1) ![plan](../media/%1) "
        "[plan](../media/%1#section-2.1) [plan](../attachments/%1#page=2) "
        "![plan](../attachments/%1) ![old](%2media/%1) ![old](%3media/%1)");
    for (const int subFolderId : {paris.getId(), 0}) {
        Note note = createTestNote(
            uniqueTestName(QStringLiteral("Links")), subFolderId,
            text.arg(url, QStringLiteral("../../../"), QStringLiteral("..%2F..%2F..%2F")));

        // Only the old links, which don't lead to a file, must change
        QVERIFY(note.updateRelativeMediaFileLinks(berlin.fullPath()));
        QVERIFY(!note.updateRelativeAttachmentFileLinks(berlin.fullPath()));
        const QString newPath = subFolderId > 0 ? QStringLiteral("../../") : QString();
        QCOMPARE(note.getNoteText(), text.arg(url, newPath, newPath));

        QVERIFY(QFile::remove(note.fullNoteFilePath()));
        QVERIFY(note.remove(false));
    }

    QVERIFY(QFile::remove(NoteFolder::currentMediaPath() + QChar('/') + fileName));
    QVERIFY(QFile::remove(NoteFolder::currentAttachmentsPath() + QChar('/') + fileName));
    QVERIFY(QDir(trips.fullPath()).removeRecursively());
    QVERIFY(paris.remove());
    QVERIFY(berlin.remove());
    QVERIFY(trips.remove());
}

void TestNotes::testExportNoteWithEqualFileNames() {
    SettingsService settings;
    const QString key = QStringLiteral("MessageBoxOverride/show-exported-note-in-file-manager");
    settings.setValue(key, static_cast<int>(QMessageBox::No));
    const auto restore = qScopeGuard([&]() { settings.remove(key); });

    // Links to files that would replace each other or the note in the folder of the export
    struct Link {
        QString label;
        QString path;
        QString exportedPath;
    };
    const QString id = uniqueTestName(QStringLiteral("test"));
    QVector<Link> links{
        {"![Map]", "media/map-%1.png", "./map-%1.png"},
        {"![Nested map]", "media/attachments/map-%1.png", "./media/attachments/map-%1.png"},
        {"[Attachment]", "attachments/map-%1.png", "./attachments/map-%1.png"},
        {"[Same attachment]", "attachments/map-%1.png", "./attachments/map-%1.png"},
        {"![Room]", "media/room-%1.png", "./room-%1.png"},
        {"[Upper case]", "attachments/ROOM-%1.png", "./attachments/ROOM-%1.png"},
        // Plain links to media files are only updated after a "![" in the same line
        {"[Media plan]", "media/plan-%1.pdf", "media/plan-%1.pdf"},
        {"[Attachment plan]", "attachments/plan-%1.pdf", "./plan-%1.pdf"},
        // Folders called like a file or the note
        {"![Cover]", "media/docs-%1/cover.png", "./media/docs-%1/cover.png"},
        {"[Docs]", "attachments/docs-%1", "./docs-%1"},
        {"![Other cover]", "media/%1.md/cover.png", "./media/%1.md/cover.png"},
        {"[Other note]", "attachments/%1.md", "./attachments/%1.md"},
        {"[C#]", "attachments/C#-%1", "./C#-%1"},
        {"[Plan]", "plan-%1", "plan-%1"},
    };
    // Each file contains its path
    const auto writeFile = [&](const Link &link, const QString &content) {
        const QString path = QDir(notesPath).filePath(link.path.arg(id));
        QFile file(path);
        return QDir().mkpath(QFileInfo(path).path()) && file.open(QIODevice::WriteOnly) &&
               file.write(content.toUtf8()) == content.size();
    };
    // An embedded picture must not stop the search for the links behind it
    const QString embeddedPicture =
        QStringLiteral("![Embedded](data:image/png;base64,%1)\n").arg(QString(100000, QChar('A')));
    QString text = embeddedPicture;
    for (const Link &link : links) {
        text += link.label + QChar('(') + link.path.arg(id) + QStringLiteral(")\n");
        QVERIFY(writeFile(link, link.path));
    }

    // The labels have the whole file name, but the attachments are only called "<id>-2026.pdf",
    // "<id>-2026-1.pdf" and so on
    const QTemporaryDir directory;
    const QVector<QPair<QString, QString>> insertedNames{
        {"%1-2026.v3](signed) .. [final](draft) (x).pdf",
         R"(%1-2026.v3\]\(signed) .. \[final\]\(draft) (x).pdf)"},
        {"%1-2026.v3](signed) .. [final](draft) (x).pdf",
         R"(%1-2026.v3\]\(signed) .. \[final\]\(draft) (x).pdf)"},
        {"%1-2026.v3](signed) [final](draft).pdf",
         R"(%1-2026.v3\]\(signed) \[final\]\(draft).pdf)"},
        {"%1-2026.v3](x)] [final] %1-2026.pdf", R"(%1-2026.v3\]\(x)\] \[final\] %1-2026.pdf)"},
        {"%1-2026.v3](#2) [final].pdf", R"(%1-2026.v3\]\(#2) \[final\].pdf)"},
        {"%1-2026.pdf](#2).pdf", R"(%1-2026.pdf\]\(#2).pdf)"},
        {"%1-2026.v3](media) [%1-2026.v2](draft).pdf",
         R"(%1-2026.v3\]\(media) \[%1-2026.v2\]\(draft).pdf)"},
    };
    const QString taskText = QStringLiteral(
                                 "- [x] [%1-2026.pdf](https://example.com/?tags[]=a) "
                                 "[%1-2026][plan], [%1-2026.pdf](plan-%1#page=2) and ")
                                 .arg(id);
    for (const auto &name : insertedNames) {
        QFile file(directory.filePath(name.first.arg(id)));
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("contract");
        file.close();
        text += taskText + Note().getInsertAttachmentMarkdown(&file) + QChar('\n');
    }

    Note note = createTestNote(id, 0, text);
    const QString exportedNotePath = directory.filePath(id + QStringLiteral(".md"));
    const auto readFile = [&](const QString &path) {
        QFile file(directory.filePath(path.arg(id)));
        return file.open(QIODevice::ReadOnly | QIODevice::Text) ? QString::fromUtf8(file.readAll())
                                                                : QString();
    };
    // Exporting the note again must use the same files, except for a picture that was changed
    for (const QString &map : {links.first().path, links.first().path, QStringLiteral("new map")}) {
        QVERIFY(writeFile(links.first(), map));
        if (map != links.first().path) {
            links.first().exportedPath = QStringLiteral("./media/map-%1.png");
        }
        QVERIFY(note.exportToPath(exportedNotePath, true));

        QString exportedText = embeddedPicture;
        for (const Link &link : links) {
            exportedText +=
                link.label + QChar('(') + link.exportedPath.arg(id) + QStringLiteral(")\n");
            const QString content = link.label == links.first().label ? map : link.path;
            QCOMPARE(readFile(link.exportedPath),
                     link.exportedPath == link.path ? QString() : content);
        }
        for (int i = 0; i < insertedNames.size(); ++i) {
            const QString path = QStringLiteral("./%1-2026%2.pdf")
                                     .arg(id, i > 0 ? QStringLiteral("-%1").arg(i) : QString());
            exportedText +=
                taskText +
                QStringLiteral("[%1](%2)\n").arg(insertedNames.at(i).second.arg(id), path);
            QCOMPARE(readFile(path), QStringLiteral("contract"));
        }
        QCOMPARE(readFile(QStringLiteral("%1.md")), exportedText);
        QCOMPARE(readFile(QStringLiteral("map-%1.png")), links.first().path);
    }

    for (const Link &link : links) {
        QFile::remove(QDir(notesPath).filePath(link.path.arg(id)));
    }
    const QDir attachmentsDir(NoteFolder::currentAttachmentsPath());
    for (const QString &name : attachmentsDir.entryList({id + QStringLiteral("-2026*.pdf")})) {
        QVERIFY(QFile::remove(attachmentsDir.filePath(name)));
    }
    QVERIFY(QFile::remove(note.fullNoteFilePath()));
    QVERIFY(note.remove(false));
}

void TestNotes::testResourceCopyContainment_data() {
    QTest::addColumn<bool>("media");
    QTest::addColumn<bool>("exportNote");
    QTest::newRow("copy-media") << true << false;
    QTest::newRow("copy-attachment") << false << false;
    QTest::newRow("export-media") << true << true;
    QTest::newRow("export-attachment") << false << true;
}

void TestNotes::testResourceCopyContainment() {
    QFETCH(bool, media);
    QFETCH(bool, exportNote);
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());
    const QString destination = temporaryDirectory.filePath(QStringLiteral("destination"));
    QVERIFY(QDir().mkpath(destination));
    NoteFolder destinationFolder;
    destinationFolder.setName(uniqueTestName(QStringLiteral("ResourceDestination")));
    destinationFolder.setLocalPath(destination);
    QVERIFY(destinationFolder.store());

    const QString resourceDirectory =
        media ? NoteFolder::currentMediaPath() : NoteFolder::currentAttachmentsPath();
    QVERIFY(QDir().mkpath(resourceDirectory));
    const QString safeName =
        uniqueTestName(QStringLiteral("safe resource")) + QStringLiteral(".png");
    const QString secretName = uniqueTestName(QStringLiteral("secret"));
    const QString secretPath = QDir(notesPath).filePath(secretName);
    const QString safePath = QDir(resourceDirectory).filePath(safeName);
    QFile secret(secretPath);
    QVERIFY(secret.open(QIODevice::WriteOnly));
    QCOMPARE(secret.write("secret"), qint64(6));
    secret.close();
    QFile safe(safePath);
    QVERIFY(safe.open(QIODevice::WriteOnly));
    QCOMPARE(safe.write("safe"), qint64(4));
    safe.close();

    const QString outsideLinkName = uniqueTestName(QStringLiteral("outside-resource"));
    const QString insideLinkName = uniqueTestName(QStringLiteral("inside-resource"));
#ifdef Q_OS_UNIX
    QVERIFY(QFile::link(secretPath, QDir(resourceDirectory).filePath(outsideLinkName)));
    QVERIFY(QFile::link(safePath, QDir(resourceDirectory).filePath(insideLinkName)));
#endif
    QFile remote(QDir(resourceDirectory).filePath(QStringLiteral("remote.png")));
    QVERIFY(remote.open(QIODevice::WriteOnly));
    remote.close();
    const QString pathName = uniqueTestName(QStringLiteral("path"));
    const QString urlName = uniqueTestName(QStringLiteral("url"));
    QVERIFY(safe.copy(QDir(resourceDirectory).filePath(pathName)));
    QVERIFY(safe.copy(QDir(resourceDirectory).filePath(urlName)));
    const QString folderName = QDir(resourceDirectory).dirName();
    // The note is in "Berlin" and also has a link to the media or attachments folder in "Trips"
    NoteSubFolder trips = createTestNoteSubFolder(uniqueTestName(QStringLiteral("Trips")));
    NoteSubFolder berlin = createTestNoteSubFolder(QStringLiteral("Berlin"), trips.getId());
    const QString otherDirectory = trips.fullPath() + QChar('/') + folderName;
    QVERIFY(QDir().mkpath(otherDirectory));
    QVERIFY(remote.copy(otherDirectory + QStringLiteral("/remote.png")));
    const QString fullPath = QDir::fromNativeSeparators(resourceDirectory) + QChar('/');
    // The second one is how the link dialog writes it in portable mode
    const QString fileUrl =
        media ? QUrl::fromLocalFile(fullPath).toString(QUrl::FullyEncoded)
              : QStringLiteral("file://../%1/%2/").arg(QDir(notesPath).dirName(), folderName);
    // Returns the note text with all links on one line
    const auto noteText = [&](const QString &address, const QString &path, const QString &url) {
        const QString format = media ? QStringLiteral("[![image](%1%2)](%1%3) ")
                                     : QStringLiteral("[3] attachment](%1%2) [attachment](%1%3) ");
        const QString safeUrl = QString::fromLatin1(QUrl::toPercentEncoding(safeName));
        return format.arg(address, safeUrl, insideLinkName) +
               format.arg(address, outsideLinkName, QStringLiteral("..%2F") + secretName) +
               QStringLiteral(
                   "![path](%1%5) ![url](%4%6) [usb](file:///run/%3/usb/%3/%2) "
                   "![remote](https://example.com/%3/remote.png) "
                   "![remote](//example.com/%3/remote.png) `![code](../../%3/remote.png)` "
                   "<https://example.com/?q=[text](%3/remote.png)> "
                   "[![other](../%3/remote.png)](../%3/remote.png)")
                   .arg(path, safeUrl, folderName, url, pathName, urlName);
    };
    const QString address = QStringLiteral("../../%1/").arg(folderName);
    Note note = createTestNote(uniqueTestName(QStringLiteral("ResourceContainment")),
                               berlin.getId(), noteText(address, fullPath, fileUrl));
    const auto copyOrExport = [&]() {
        if (!exportNote) {
            return note.copyToPath(destination);
        }

        SettingsService settings;
        const QString key = QStringLiteral("MessageBoxOverride/show-exported-note-in-file-manager");
        const QVariant previous = settings.value(key);
        settings.setValue(key, QMessageBox::No);
        const bool exported =
            note.exportToPath(QDir(destination).filePath(QStringLiteral("note.md")), true);
        if (previous.isValid()) {
            settings.setValue(key, previous);
        } else {
            settings.remove(key);
        }
        return exported;
    };
    QVERIFY(copyOrExport());

    const QString outputDirectory =
        exportNote ? destination
                   : QDir(destination)
                         .filePath(media ? QStringLiteral("media") : QStringLiteral("attachments"));
    QFile copiedSafe(QDir(outputDirectory).filePath(safeName));
    QVERIFY(copiedSafe.open(QIODevice::ReadOnly));
    QCOMPARE(copiedSafe.readAll(), QByteArray("safe"));
    copiedSafe.close();
    QVERIFY(!QFileInfo::exists(QDir(destination).filePath(secretName)));
    QVERIFY(!QFileInfo::exists(temporaryDirectory.filePath(secretName)));
    QVERIFY(QFileInfo::exists(QDir(outputDirectory).filePath(pathName)));
    QVERIFY(QFileInfo::exists(QDir(outputDirectory).filePath(urlName)));
    QVERIFY(!QFileInfo::exists(QDir(outputDirectory).filePath(QStringLiteral("remote.png"))));

    // Only the folders of the files must change in the saved note. The export doesn't change the
    // link to the secret, because it leaves out the file.
    QString exportedText =
        noteText(QStringLiteral("./"), QStringLiteral("./"), QStringLiteral("./"));
    exportedText.replace(QStringLiteral("(./..%2F"),
                         QChar('(') + address + QStringLiteral("..%2F"));
    QFile savedNote(
        QDir(destination).filePath(exportNote ? QStringLiteral("note.md") : note.getFileName()));
    QVERIFY(savedNote.open(QIODevice::ReadOnly | QIODevice::Text));
    QCOMPARE(QString::fromUtf8(savedNote.readAll()),
             exportNote ? exportedText
                        : noteText(folderName + QChar('/'), folderName + QChar('/'), fileUrl));
    savedNote.close();

#ifdef Q_OS_UNIX
    QVERIFY(!QFileInfo::exists(QDir(outputDirectory).filePath(outsideLinkName)));
    QFile copiedLink(QDir(outputDirectory).filePath(insideLinkName));
    QVERIFY(copiedLink.open(QIODevice::ReadOnly));
    QCOMPARE(copiedLink.readAll(), QByteArray("safe"));
    copiedLink.close();
    if (!exportNote) {
        // Destination media or attachments folders that are symlinks must keep working
        QVERIFY(QDir(outputDirectory).removeRecursively());
        const QString linkedDirectory = temporaryDirectory.filePath(QStringLiteral("linked"));
        QVERIFY(QDir().mkpath(linkedDirectory));
        QVERIFY(QFile::link(linkedDirectory, outputDirectory));
        QVERIFY(copyOrExport());
        QVERIFY(QFileInfo::exists(QDir(linkedDirectory).filePath(safeName)));
        QVERIFY(QFile::remove(outputDirectory));
    }
    QVERIFY(QFile::remove(QDir(resourceDirectory).filePath(outsideLinkName)));
    QVERIFY(QFile::remove(QDir(resourceDirectory).filePath(insideLinkName)));
#endif
    // Delete directly instead of trashing, so later tests keep an empty trash.
    QVERIFY(QFile::remove(note.fullNoteFilePath()));
    QVERIFY(note.remove(false));
    QVERIFY(QFile::remove(secretPath));
    QVERIFY(QFile::remove(safePath));
    QVERIFY(remote.remove());
    QVERIFY(QFile::remove(QDir(resourceDirectory).filePath(pathName)));
    QVERIFY(QFile::remove(QDir(resourceDirectory).filePath(urlName)));
    QVERIFY(QDir(trips.fullPath()).removeRecursively());
    QVERIFY(berlin.remove());
    QVERIFY(trips.remove());
    QVERIFY(destinationFolder.remove());
}

void TestNotes::testNoteFileWritesStayInsideNoteFolder() {
    NoteSubFolder parentSubFolder;
    parentSubFolder.setName(QStringLiteral(".."));
    parentSubFolder.setParentId(0);
    QVERIFY(parentSubFolder.store());

    const QString name = uniqueTestName(QStringLiteral("EscapingNote"));
    Note note;
    note.setName(name);
    note.setNoteText(QStringLiteral("# ") + name + QStringLiteral("\n"));
    note.setNoteSubFolderId(parentSubFolder.getId());
    QVERIFY(note.store());

    const QString outsidePath =
        QDir(notesPath).filePath(QStringLiteral("../") + name + QStringLiteral(".md"));
    QVERIFY(!note.storeNoteTextFileToDisk());
    QVERIFY(!note.canWriteToNoteFile());
    QVERIFY(!QFileInfo::exists(outsidePath));

    QVERIFY(note.remove(false));
    QVERIFY(parentSubFolder.remove());
#ifdef Q_OS_UNIX
    QTemporaryDir temporary;
    QVERIFY(temporary.isValid());
    const QString protectedPath = temporary.filePath(QStringLiteral("protected.md"));
    QFile protectedFile(protectedPath);
    QVERIFY(protectedFile.open(QIODevice::WriteOnly));
    QCOMPARE(protectedFile.write("unchanged"), qint64(9));
    protectedFile.close();
    Note linkedNote;
    linkedNote.setName(uniqueTestName(QStringLiteral("LinkedNote")));
    linkedNote.setNoteText(Note::createNoteHeader(linkedNote.getName()));
    QVERIFY(linkedNote.store());
    const QString link = linkedNote.fullNoteFilePath();
    QVERIFY(QFile::link(protectedPath, link));
    QVERIFY(!linkedNote.canWriteToNoteFile());
    QVERIFY(!linkedNote.storeNoteTextFileToDisk());
    QVERIFY(QFile::remove(link));
    QVERIFY(linkedNote.remove(false));
    QVERIFY(protectedFile.open(QIODevice::ReadOnly));
    QCOMPARE(protectedFile.readAll(), QByteArray("unchanged"));
#endif
}

void TestNotes::testExternalSymlinkPolicy() {
#ifndef Q_OS_UNIX
    QSKIP("Creating native symlinks requires platform-specific privileges on Windows");
#else
    NoteFolder folder = NoteFolder::currentNoteFolder();
    const bool previous = folder.allowExternalSymlinks();
    const auto restore =
        qScopeGuard([&folder, previous]() { folder.setAllowExternalSymlinks(previous); });
    folder.setAllowExternalSymlinks(false);

    QTemporaryDir external;
    QVERIFY(external.isValid());
    const QString target = external.filePath(QStringLiteral("target.md"));
    QFile targetFile(target);
    QVERIFY(targetFile.open(QIODevice::WriteOnly));
    targetFile.write("original");
    targetFile.close();

    Note note;
    note.setName(uniqueTestName(QStringLiteral("LinkedNote")));
    note.setNoteText(QStringLiteral("# Different headline\nEdited content\n"));
    QVERIFY(note.store());
    const QString link = note.fullNoteFilePath();
    QVERIFY(QFile::link(target, link));
    const auto removeNote = qScopeGuard([&note, link]() {
        QFile::remove(link);
        note.remove(false);
    });
    QVERIFY(!folder.isNotePathAllowed(link));
    QVERIFY(!note.canWriteToNoteFile());
    QVERIFY(!note.storeNoteTextFileToDisk());

    NoteSubFolder subfolder;
    subfolder.setName(uniqueTestName(QStringLiteral("LinkedFolder")));
    QVERIFY(subfolder.store());
    const QString directoryLink = QDir(notesPath).filePath(subfolder.getName());
    QVERIFY(QFile::link(external.path(), directoryLink));
    const auto removeSubfolder = qScopeGuard([&subfolder, directoryLink]() {
        QFile::remove(directoryLink);
        subfolder.remove();
    });
    const QString child = QDir(directoryLink).filePath(QStringLiteral("target.md"));
    QVERIFY(!folder.isNotePathAllowed(directoryLink));
    QVERIFY(!folder.isNotePathAllowed(child));

    // Internal links remain visible without the opt-in; cycles never do.
    const QString internalLink =
        QDir(notesPath).filePath(uniqueTestName(QStringLiteral("Internal")));
    QVERIFY(QFile::link(noteFileName, internalLink));
    const auto removeInternal = qScopeGuard([internalLink]() { QFile::remove(internalLink); });
    QVERIFY(folder.isNotePathAllowed(internalLink));
    QTemporaryDir internalDirectory(QDir(notesPath).filePath(QStringLiteral("internal-XXXXXX")));
    QVERIFY(internalDirectory.isValid());
    const QString internalDirectoryLink =
        QDir(notesPath).filePath(uniqueTestName(QStringLiteral("InternalFolder")));
    QVERIFY(QFile::link(internalDirectory.path(), internalDirectoryLink));
    const auto removeInternalDirectoryLink =
        qScopeGuard([internalDirectoryLink]() { QFile::remove(internalDirectoryLink); });
    QVERIFY(folder.isNotePathAllowed(internalDirectoryLink));
    const QString cycle = QDir(notesPath).filePath(uniqueTestName(QStringLiteral("Cycle")));
    QVERIFY(QFile::link(notesPath, cycle));
    const auto removeCycle = qScopeGuard([cycle]() { QFile::remove(cycle); });
    QVERIFY(!folder.isNotePathAllowed(cycle));

    folder.setAllowExternalSymlinks(true);
    QVERIFY(folder.isNotePathAllowed(link));
    QVERIFY(folder.isNotePathAllowed(directoryLink));
    QVERIFY(folder.isNotePathAllowed(child));
    QVERIFY(folder.isNotePathAllowed(internalDirectoryLink));
    QVERIFY(!folder.isNotePathAllowed(cycle));
    QVERIFY(!folder.isNotePathAllowed(target));
    QVERIFY(!folder.isNotePathAllowed(QDir(notesPath).filePath(QStringLiteral("../escape.md"))));
    QVERIFY(note.canWriteToNoteFile());
    QVERIFY(note.storeNoteTextFileToDisk());
    QCOMPARE(note.fullNoteFilePath(), link);
    QVERIFY(QFileInfo(link).isSymLink());
    QVERIFY(targetFile.open(QIODevice::ReadOnly));
    QCOMPARE(targetFile.readAll(), note.getNoteText().toUtf8());
    targetFile.close();

    // New notes can be saved through a linked folder, but not untrusted wiki paths.
    Note childNote;
    childNote.setName(QStringLiteral("New child"));
    childNote.setNoteSubFolderId(subfolder.getId());
    childNote.setNoteText(Note::createNoteHeader(childNote.getName()));
    QVERIFY(childNote.store());
    QVERIFY(childNote.canWriteToNoteFile());
    QVERIFY(childNote.storeNoteTextFileToDisk());
    QVERIFY(QFileInfo::exists(external.filePath(childNote.getFileName())));
    QVERIFY(childNote.remove(false));
    QVERIFY(!Utils::Misc::isPathInDirectory(child, notesPath));

    // A separate note folder never inherits this permission.
    NoteFolder other;
    other.setName(uniqueTestName(QStringLiteral("Other folder")));
    other.setLocalPath(notesPath);
    QVERIFY(other.store());
    QVERIFY(!other.allowExternalSymlinks());
    QVERIFY(!other.isNotePathAllowed(directoryLink));
    QVERIFY(other.remove());

    // Broken links are hidden in both modes.
    QVERIFY(targetFile.remove());
    QVERIFY(!folder.isNotePathAllowed(link));
    folder.setAllowExternalSymlinks(false);
    QVERIFY(!folder.isNotePathAllowed(link));
    QVERIFY(!folder.isNotePathAllowed(directoryLink));
    QVERIFY(!note.canWriteToNoteFile());

    // Removing the linked subfolder must not delete any target contents.
    QVERIFY(subfolder.removeFromFileSystem());
    QVERIFY(!QFileInfo(directoryLink).isSymLink());
    QVERIFY(QFileInfo::exists(external.filePath(childNote.getFileName())));
#endif
}

void TestNotes::testNewNoteTitleCleanup_data() {
    QTest::addColumn<QString>("titlePrefix");
    QTest::newRow("leading-slash") << QStringLiteral("/usr/bin ");
    QTest::newRow("parent-reference-in-title") << QStringLiteral("../ ");
    QTest::newRow("colon-in-title") << QStringLiteral("10:30 ");
}

void TestNotes::testNewNoteTitleCleanup() {
    QFETCH(QString, titlePrefix);
    DatabaseService::createNoteFolderConnection();
    DatabaseService::setupNoteFolderTables();
    NoteFolder folder = NoteFolder::currentNoteFolder();
    const QString key = QStringLiteral("allowDifferentNoteFileName");
    const QVariant previous = folder.settingsValue(key);
    folder.setSettingsValue(key, false);

    const QString title = titlePrefix + uniqueTestName(QStringLiteral("TitleCleanup"));
    Note note;
    note.setName(title);
    note.setNoteText(Note::createNoteHeader(title));
    const bool stored = note.store();
    const QString oldPath = note.fullNoteFilePath();
    const bool hasOutsideFile = titlePrefix.startsWith(QStringLiteral("../"));
    const QByteArray outsideContent("outside note must not change");
    if (hasOutsideFile) {
        QFile outside(oldPath);
        QVERIFY(outside.open(QIODevice::WriteOnly));
        QCOMPARE(outside.write(outsideContent), qint64(outsideContent.size()));
    }
    const bool saved = stored && note.storeNoteTextFileToDisk();
    const QString path = note.fullNoteFilePath();
    folder.setSettingsValue(key, previous);

    // Cleanup must permit a new headline without renaming an unsafe old path.
    const bool exists = QFileInfo::exists(path);
    if (exists) {
        QFile::remove(path);
    }
    if (stored) {
        note.remove(false);
    }
    if (hasOutsideFile) {
        QFile outside(oldPath);
        QVERIFY(outside.open(QIODevice::ReadOnly));
        const QByteArray content = outside.readAll();
        outside.close();
        QVERIFY(outside.remove());
        QCOMPARE(content, outsideContent);
    }
    QVERIFY(stored);
    QVERIFY(saved);
    QVERIFY(exists);
}

namespace {
class UnsafeTrashItem : public TrashItem {
   public:
    void setUnsafeFileName(const QString &name) { fileName = name; }
};
}    // namespace

void TestNotes::testTrashRestoreRejectsUnsafeFileName() {
    UnsafeTrashItem trashItem;
    trashItem.setUnsafeFileName(QStringLiteral("../escape.md"));
    QVERIFY(trashItem.restorationFilePath().isEmpty());

#ifdef Q_OS_WIN
    trashItem.setUnsafeFileName(QStringLiteral("..\\escape.md"));
    QVERIFY(trashItem.restorationFilePath().isEmpty());
#else
    // Colons are valid in note file names on Linux and macOS
    trashItem.setUnsafeFileName(uniqueTestName(QStringLiteral("10:30")) + QStringLiteral(".md"));
    QVERIFY(!trashItem.restorationFilePath().isEmpty());
#endif

    trashItem.setUnsafeFileName(uniqueTestName(QStringLiteral("restore")) + QStringLiteral(".md"));
    QVERIFY(!trashItem.restorationFilePath().isEmpty());
}

void TestNotes::testHtmlExportEmbedsOnlyImages() {
    QTemporaryDir temporaryDirectory;
    QVERIFY(temporaryDirectory.isValid());

    const QByteArray secretContent = QByteArrayLiteral("TOP-SECRET-PRIVATE-KEY-CONTENT");
    const QString secretPath = temporaryDirectory.filePath(QStringLiteral("secret.png"));
    QFile secretFile(secretPath);
    QVERIFY(secretFile.open(QIODevice::WriteOnly));
    QCOMPARE(secretFile.write(secretContent), qint64(secretContent.size()));
    secretFile.close();

    const QString imagePath = temporaryDirectory.filePath(QStringLiteral("image.png"));
    QImage image(2, 2, QImage::Format_ARGB32);
    image.fill(Qt::red);
    QVERIFY(image.save(imagePath, "PNG"));
    const QString extensionlessPath =
        temporaryDirectory.filePath(QStringLiteral("image-no-suffix"));
    QVERIFY(QFile::copy(imagePath, extensionlessPath));

    // SVG images with a long header must still be embedded
    const QString svgPath = temporaryDirectory.filePath(QStringLiteral("image.svg"));
    QFile svgFile(svgPath);
    QVERIFY(svgFile.open(QIODevice::WriteOnly));
    svgFile.write(
        QByteArrayLiteral("<?xml version=\"1.0\"?>\n<!--") + QByteArray(600, 'x') +
        QByteArrayLiteral("-->\n<svg xmlns=\"http://www.w3.org/2000/svg\" "
                          "width=\"2\" height=\"2\"><rect width=\"2\" height=\"2\"/></svg>\n"));
    svgFile.close();

    Note note;
    note.setNoteText(QStringLiteral("# Export\n\n![secret](%1)\n\n![image](%2)\n\n![svg](%3)\n"
                                    "\n![extensionless](%4)\n")
                         .arg(QUrl::fromLocalFile(secretPath).toString(),
                              QUrl::fromLocalFile(imagePath).toString(),
                              QUrl::fromLocalFile(svgPath).toString(),
                              QUrl::fromLocalFile(extensionlessPath).toString()));
    const QString html = note.toMarkdownHtml(notesPath, 980, true, true, true);

    QVERIFY(!html.contains(QString::fromLatin1(secretContent.toBase64())));
    QCOMPARE(html.count(QStringLiteral("data:image/png;base64,")), 2);
    QVERIFY(html.contains(QStringLiteral("data:image/svg+xml;base64,")));
}

void TestNotes::testJoplinImportRejectsUnsafePaths() {
    JoplinImportDialog dialog;

    // Folder names must not be able to create folders outside the note folder
    const QString escapeName = uniqueTestName(QStringLiteral("joplin-escape"));
    const QStringList unsafeFolderNames = {QStringLiteral(".."), QStringLiteral("../") + escapeName,
                                           QStringLiteral("sub/../../") + escapeName};
    for (const QString &folderName : unsafeFolderNames) {
        QCOMPARE(
            dialog
                .importFolder(folderName, folderName + QStringLiteral("\n\nid: unsafe\ntype_: 2\n"))
                .getId(),
            0);
    }
    QVERIFY(!QFileInfo::exists(QDir(notesPath).filePath(QStringLiteral("../") + escapeName)));

    // Regular folder names are imported unchanged
    const QString folderName = uniqueTestName(QStringLiteral("Notes 2024 #1"));
    NoteSubFolder subFolder = dialog.importFolder(
        QStringLiteral("safe-id"), folderName + QStringLiteral("\n\nid: safe-id\ntype_: 2\n"));
    QVERIFY(subFolder.getId() > 0);
    QCOMPARE(subFolder.getName(), folderName);
    QVERIFY(QDir(subFolder.fullPath()).exists());
    QVERIFY(QDir(subFolder.fullPath()).removeRecursively());
    QVERIFY(subFolder.remove());

    // Resource file extensions must not be able to point outside the export
    QTemporaryDir exportDirectory;
    QVERIFY(exportDirectory.isValid());
    const QString resourceId = QStringLiteral("abc123");
    QVERIFY(QDir().mkpath(exportDirectory.filePath(QStringLiteral("resources/abc123."))));
    QFile secretFile(exportDirectory.filePath(QStringLiteral("secret.txt")));
    QVERIFY(secretFile.open(QIODevice::WriteOnly));
    secretFile.close();
    QFile *unsafeResource = JoplinImportDialog::findResourceFile(
        exportDirectory.path(), resourceId, QStringLiteral("file_extension: /../../secret.txt\n"));
    QVERIFY(unsafeResource == nullptr);
    delete unsafeResource;

    QFile safeResourceFile(exportDirectory.filePath(QStringLiteral("resources/def456.png")));
    QVERIFY(safeResourceFile.open(QIODevice::WriteOnly));
    safeResourceFile.close();
    QFile *safeResource = JoplinImportDialog::findResourceFile(
        exportDirectory.path(), QStringLiteral("def456"), QStringLiteral("file_extension: png\n"));
    QVERIFY(safeResource != nullptr);
    QCOMPARE(QFileInfo(safeResource->fileName()).fileName(), QStringLiteral("def456.png"));
    delete safeResource;
}

void TestNotes::testLocalTrashTextSearch() {
    DatabaseService::createNoteFolderConnection();
    DatabaseService::setupNoteFolderTables();

    const QString name = uniqueTestName(QStringLiteral("TrashSearch"));
    const QString text = QStringLiteral("A distinctive body-only NEEDLE\nSecond line");
    Note note = createTestNote(name, 0, text);
    TrashItem trashItem = TrashItem::prepare(&note);
    QVERIFY(trashItem.doTrashing());

    LocalTrashDialog dialog;
    auto *search = dialog.findChild<QWidget *>(QStringLiteral("listFrame"))
                       ->findChild<QLineEdit *>(QStringLiteral("searchLineEdit"));
    auto *tree = dialog.findChild<QTreeWidget *>(QStringLiteral("trashTreeWidget"));
    auto *preview = dialog.findChild<QMarkdownTextEdit *>(QStringLiteral("noteBrowser"));
    QVERIFY(search);
    QVERIFY(tree);
    QVERIFY(preview);

    static_cast<QWidget &>(dialog).show();
    search->setFocus();
    QApplication::processEvents();
    search->setText(QStringLiteral("body-only needle"));
    QVERIFY(search->hasFocus());
    QVERIFY(tree->currentItem());
    QCOMPARE(tree->currentItem()->data(0, Qt::UserRole).toInt(), trashItem.getId());
    QVERIFY(!tree->currentItem()->isHidden());
    QCOMPARE(preview->toPlainText(), text);
    auto *inNoteSearch = preview->searchWidget();
    QVERIFY(!inNoteSearch->isHidden());
    QCOMPARE(inNoteSearch->findChild<QLineEdit *>(QStringLiteral("searchLineEdit"))->text(),
             search->text());
    QCOMPARE(preview->textCursor().selectedText(), QStringLiteral("body-only NEEDLE"));

    search->setText(QStringLiteral("missing-trash-search-term"));
    QVERIFY(!tree->currentItem());
    QVERIFY(tree->selectedItems().isEmpty());
    QVERIFY(preview->toPlainText().isEmpty());

    search->setText(name.toLower());
    QVERIFY(tree->currentItem());
    QCOMPARE(tree->currentItem()->data(0, Qt::UserRole).toInt(), trashItem.getId());
    search->clear();
    QVERIFY(search->hasFocus());
    QVERIFY(inNoteSearch->isHidden());
    QVERIFY(preview->extraSelections().isEmpty());
    for (int row = 0; row < tree->topLevelItemCount(); ++row) {
        QVERIFY(!tree->topLevelItem(row)->isHidden());
    }

    QVERIFY(trashItem.remove(true));
}

NoteSubFolder TestNotes::createTestNoteSubFolder(const QString &name, int parentId) const {
    NoteSubFolder subFolder;
    subFolder.setName(name);
    subFolder.setParentId(parentId);
    if (!subFolder.store()) {
        qFatal("Failed to store note subfolder in test setup");
    }

    QDir dir(notesPath);
    if (!dir.mkpath(subFolder.relativePath())) {
        qFatal("Failed to create note subfolder on disk");
    }

    return subFolder;
}

void TestNotes::testTagColorWithCachedSubfolderPath() {
    QVERIFY(DatabaseService::setupNoteFolderTables());
    NoteSubFolder parent = createTestNoteSubFolder(uniqueTestName(QStringLiteral("tag-parent")));
    NoteSubFolder child = createTestNoteSubFolder(QStringLiteral("child"), parent.getId());
    const auto cleanupFolders = qScopeGuard([&] {
        child.remove();
        parent.remove();
    });

    Note root;
    root.setName(uniqueTestName(QStringLiteral("Tag note")));
    Note nested = root;
    nested.setNoteSubFolderId(child.getId());

    Tag red;
    red.setName(uniqueTestName(QStringLiteral("Red tag")));
    red.setColor(Qt::red);
    QVERIFY(red.store());
    const auto cleanupRed = qScopeGuard([&] { red.remove(); });
    QVERIFY(red.linkToNote(root));

    Tag blue;
    blue.setName(uniqueTestName(QStringLiteral("Blue tag")));
    blue.setColor(Qt::blue);
    QVERIFY(blue.store());
    const auto cleanupBlue = qScopeGuard([&] { blue.remove(); });
    QVERIFY(blue.linkToNote(nested));

    const QString rootPath = root.relativeNoteSubFolderPath();
    const QString nestedPath = nested.relativeNoteSubFolderPath();
    QVERIFY(rootPath.isEmpty());
    QCOMPARE(nestedPath, parent.getName() + QStringLiteral("/child"));
    QCOMPARE(Tag::fetchOneOfNoteWithColor(root, &rootPath).getId(), red.getId());
    QCOMPARE(Tag::fetchOneOfNoteWithColor(nested, &nestedPath).getId(), blue.getId());
    QCOMPARE(Tag::fetchOneOfNoteWithColor(nested).getId(), blue.getId());
}

void TestNotes::testNoteTabToolTips() {
    QVERIFY(DatabaseService::setupNoteFolderTables());
    NoteSubFolder subfolder =
        createTestNoteSubFolder(uniqueTestName(QStringLiteral("Sub & folder")));
    const auto cleanupSubfolder = qScopeGuard([&] { subfolder.remove(); });
    Note first = createTestNote(uniqueTestName(QStringLiteral("First tab")));
    Note second = createTestNote(first.getName(), subfolder.getId());
    const auto cleanupNotes = qScopeGuard([&] {
        first.remove(false);
        second.remove(false);
    });
    Tag tag;
    tag.setName(uniqueTestName(QStringLiteral("Tag <b>&")));
    QVERIFY(tag.store());
    const auto cleanupTag = qScopeGuard([&] { tag.remove(); });
    QVERIFY(tag.linkToNote(second));

    QTabWidget tabs;
    auto *firstPage = new QWidget;
    auto *secondPage = new QWidget;
    tabs.addTab(firstPage, QString());
    tabs.addTab(secondPage, QString());
    Utils::Gui::installNoteTabToolTips(&tabs);
    Utils::Gui::updateTabWidgetTabData(&tabs, 0, first);
    Utils::Gui::updateTabWidgetTabData(&tabs, 1, second);
    Utils::Gui::setTabWidgetTabSticky(&tabs, 1, true);
    tabs.resize(600, 200);
    tabs.show();

    auto *bar = tabs.tabBar();
    const auto requestToolTip = [&](int index) {
        const QPoint pos = bar->tabRect(index).center();
        QHelpEvent event(QEvent::ToolTip, pos, bar->mapToGlobal(pos));
        QCoreApplication::sendEvent(bar, &event);
        return tabs.tabToolTip(index);
    };

    QCOMPARE(tabs.tabToolTip(0), QStringLiteral("Double-click to pin note to tab"));
    const QString firstTip = requestToolTip(0);
    QCOMPARE(QToolTip::text(), firstTip);
    QVERIFY(firstTip.contains(first.getName()));
    QVERIFY(!firstTip.contains(QStringLiteral("Subfolder:")));
    QVERIFY(!firstTip.contains(QStringLiteral("Tags:")));
    QVERIFY(firstTip.contains(QStringLiteral("Double-click to pin note to tab")));

    // Reordering must keep the tooltip tied to the note on the page, not to the old index.
    bar->moveTab(1, 0);
    QCOMPARE(tabs.widget(0), secondPage);
    QSignalSpy currentChanged(&tabs, &QTabWidget::currentChanged);
    const QString secondTip = requestToolTip(0);
    QVERIFY(secondTip.contains(second.getName()));
    QVERIFY(
        secondTip.contains(QStringLiteral("Subfolder: ") + subfolder.getName().toHtmlEscaped()));
    QVERIFY(secondTip.contains(tag.getName().toHtmlEscaped()));
    QVERIFY(!secondTip.contains(tag.getName()));
    QVERIFY(second.getFileLastModified().isValid());
    QVERIFY(secondTip.contains(
        QLocale().toString(second.getFileLastModified(), QLocale::ShortFormat).toHtmlEscaped()));
    QCOMPARE(secondTip.contains(QStringLiteral("Created:")), second.getFileCreated().isValid());
    QVERIFY(secondTip.contains(QStringLiteral("Double-click to unpin note from tab")));

    // An inactive tab picks up tag changes without being selected or reopened.
    QVERIFY(tag.removeLinkToNote(second));
    QVERIFY(!requestToolTip(0).contains(QStringLiteral("Tags:")));
    QVERIFY(second.remove(false));
    QCOMPARE(requestToolTip(0), QStringLiteral("Double-click to unpin note from tab"));
    QCOMPARE(tabs.currentWidget(), firstPage);
    QCOMPARE(currentChanged.count(), 0);
}

void TestNotes::testNoteTabTagColors() {
    QVERIFY(DatabaseService::setupNoteFolderTables());
    Note note = createTestNote(uniqueTestName(QStringLiteral("Colored tab")));
    const auto cleanupNote = qScopeGuard([&] { note.remove(false); });
    Tag tag;
    tag.setName(uniqueTestName(QStringLiteral("Tab color")));
    tag.setColor(Qt::red);
    QVERIFY(tag.store());
    const auto cleanupTag = qScopeGuard([&] { tag.remove(); });
    QVERIFY(tag.linkToNote(note));

    QTabWidget tabs;
    tabs.addTab(new QWidget, QString());
    tabs.addTab(new QWidget, QString());
    Utils::Gui::updateTabWidgetTabData(&tabs, 0, note);
    Utils::Gui::refreshNoteTabTagColors(&tabs);
    QVERIFY(tabs.tabIcon(0).isNull());
    Utils::Gui::setNoteTabTagColorsEnabled(&tabs, true);
    const auto originalIcon = tabs.tabIcon(0);
    QVERIFY(!originalIcon.isNull());
    QVERIFY(tabs.tabIcon(1).isNull());
    Utils::Gui::updateTabWidgetTabData(&tabs, 1, note);
    QVERIFY(!tabs.tabIcon(1).isNull());

    tag.setColor(Qt::blue);
    QVERIFY(tag.store());
    Utils::Gui::refreshNoteTabTagColors(&tabs);
    QVERIFY(!tabs.tabIcon(0).isNull());
    QVERIFY(tabs.tabIcon(0).cacheKey() != originalIcon.cacheKey());
    tag.setColor(QColor());
    QVERIFY(tag.store());
    Utils::Gui::refreshNoteTabTagColors(&tabs);
    QVERIFY(tabs.tabIcon(0).isNull());
    QVERIFY(tabs.tabIcon(1).isNull());

    tag.setColor(Qt::red);
    QVERIFY(tag.store());
    Utils::Gui::refreshNoteTabTagColors(&tabs);
    QVERIFY(!tabs.tabIcon(0).isNull());
    Utils::Gui::setNoteTabTagColorsEnabled(&tabs, false);
    QVERIFY(tabs.tabIcon(0).isNull());
    QVERIFY(tabs.tabIcon(1).isNull());
}

void TestNotes::testNoteTabHoverHighlight() {
    QTabWidget tabs;
    for (int noteId : {1, 2}) {
        auto *page = new QWidget;
        page->setProperty("note-id", noteId);
        tabs.addTab(page, QString::number(noteId));
    }
    tabs.resize(400, 160);
    tabs.show();

    QTreeWidget tree;
    tree.setHeaderHidden(true);
    auto *first = new QTreeWidgetItem(&tree, {QStringLiteral("First note")});
    first->setData(0, Qt::UserRole, 1);
    first->setData(0, Qt::UserRole + 1, MainWindow::NoteType);
    auto *folder = new QTreeWidgetItem(&tree, {QStringLiteral("Folder")});
    folder->setData(0, Qt::UserRole, 2);
    folder->setData(0, Qt::UserRole + 1, MainWindow::FolderType);
    auto *second = new QTreeWidgetItem(folder, {QStringLiteral("Second note")});
    second->setData(0, Qt::UserRole, 2);
    second->setData(0, Qt::UserRole + 1, MainWindow::NoteType);
    folder->setExpanded(true);
    tree.setCurrentItem(first);
    tree.resize(320, 200);
    tree.show();
    QCoreApplication::processEvents();

    auto *bar = tabs.tabBar();
    auto *viewport = tree.viewport();
    const QString outlineName = QStringLiteral("noteTabHoverOutline");
    Utils::Gui::setNoteTabHoverHighlightEnabled(&tabs, &tree, MainWindow::NoteType, false);
    QVERIFY(bar->findChild<QWidget *>(outlineName) == nullptr);

    const bool barHadHover = bar->testAttribute(Qt::WA_Hover);
    const bool viewportHadHover = viewport->testAttribute(Qt::WA_Hover);
    Utils::Gui::setNoteTabHoverHighlightEnabled(&tabs, &tree, MainWindow::NoteType, true);
    auto *tabOutline = bar->findChild<QWidget *>(outlineName);
    auto *rowOutline = viewport->findChild<QWidget *>(outlineName);
    QVERIFY(tabOutline != nullptr);
    QVERIFY(rowOutline != nullptr);
    QVERIFY(rowOutline->testAttribute(Qt::WA_TransparentForMouseEvents));

    const auto hover = [](QWidget *widget, const QPoint &pos) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 3, 0)
        QHoverEvent event(QEvent::HoverMove, pos, widget->mapToGlobal(pos), QPointF(-1, -1));
#else
        QHoverEvent event(QEvent::HoverMove, pos, QPointF(-1, -1));
#endif
        QCoreApplication::sendEvent(widget, &event);
    };
    QSignalSpy tabChanges(&tabs, &QTabWidget::currentChanged);
    QSignalSpy selectionChanges(&tree, &QTreeWidget::itemSelectionChanged);

    hover(bar, bar->tabRect(1).center());
    QVERIFY(rowOutline->isVisible());
    QCOMPARE(rowOutline->geometry().top(), tree.visualItemRect(second).top());
    folder->setExpanded(false);
    QVERIFY(!rowOutline->isVisible());
    hover(bar, bar->tabRect(1).center());
    QVERIFY(!rowOutline->isVisible());
    hover(viewport, tree.visualItemRect(folder).center());
    QVERIFY(!tabOutline->isVisible());

    folder->setExpanded(true);
    const QPoint secondRow = tree.visualItemRect(second).center();
    hover(viewport, secondRow);
    QVERIFY(tabOutline->isVisible());
    QCOMPARE(tabOutline->geometry(), bar->tabRect(1));
    QEvent leave(QEvent::Leave);
    QCoreApplication::sendEvent(viewport, &leave);
    QVERIFY(!tabOutline->isVisible());

    QCOMPARE(tabChanges.count(), 0);
    QCOMPARE(selectionChanges.count(), 0);
    QCOMPARE(tabs.currentIndex(), 0);
    QCOMPARE(tree.currentItem(), first);
    Utils::Gui::setNoteTabHoverHighlightEnabled(&tabs, &tree, MainWindow::NoteType, false);
    QVERIFY(bar->findChild<QWidget *>(outlineName) == nullptr);
    QVERIFY(viewport->findChild<QWidget *>(outlineName) == nullptr);
    QCOMPARE(bar->testAttribute(Qt::WA_Hover), barHadHover);
    QCOMPARE(viewport->testAttribute(Qt::WA_Hover), viewportHadHover);
}

void TestNotes::testNoteTabMenuActions() {
    const QStringList defaults{NoteTabMenu::togglePinId(), NoteTabMenu::closeOthersId(),
                               NoteTabMenu::closeTabId()};
    QCOMPARE(NoteTabMenu::visibleActions({}, {}), defaults);

    const QString close = NoteTabMenu::closeTabId();
    const QString pin = NoteTabMenu::togglePinId();
    const QString others = NoteTabMenu::closeOthersId();
    const QStringList storedOrder{close, QStringLiteral("retired"), pin, close};
    const QStringList expectedOrder{close, pin, others};
    QCOMPARE(NoteTabMenu::orderedActions(storedOrder), expectedOrder);
    QCOMPARE(NoteTabMenu::visibleActions(storedOrder, {pin, QStringLiteral("retired")}),
             (QStringList{close, others}));
    QVERIFY(NoteTabMenu::visibleActions(storedOrder, defaults).isEmpty());
}

Note TestNotes::createTestNote(const QString &name, int noteSubFolderId,
                               const QString &text) const {
    const QString filePath = Note::getFullFilePathForFile(
        noteSubFolderId > 0 ? NoteSubFolder::fetch(noteSubFolderId).relativePath() +
                                  QStringLiteral("/") + name + QStringLiteral(".md")
                            : name + QStringLiteral(".md"));

    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qFatal("Failed to create test note file");
    }
    QTextStream stream(&file);
    stream << (text.isEmpty() ? QStringLiteral("# ") + name + QStringLiteral("\n") : text);
    file.close();

    QFile createdFile(filePath);
    Note note;
    note.createFromFile(createdFile, noteSubFolderId);
    if (!note.isFetched()) {
        qFatal("Failed to create test note from file");
    }

    return note;
}

void TestNotes::testQuickOpenNote() {
    const auto folder = createTestNoteSubFolder(uniqueTestName(QStringLiteral("Quick Open")));
    const auto title = uniqueTestName(QStringLiteral("Quick open test"));
    Note exact = createTestNote(title);
    Note duplicate = createTestNote(title, folder.getId());
    Note prefix = createTestNote(title + QStringLiteral(" extra"));
    Note bodyOnly = createTestNote(uniqueTestName(QStringLiteral("Body only")), 0,
                                   QStringLiteral("# Other heading\n\n") + title);
    const auto cleanup = qScopeGuard([&] {
        exact.remove();
        duplicate.remove();
        prefix.remove();
        bodyOnly.remove();
    });

    NoteHistory history;
    history.add(prefix, nullptr);
    history.add(duplicate, nullptr);
    QuickOpenNoteDialog dialog(history, exact.getId(), nullptr);
    auto *search = dialog.findChild<QLineEdit *>();
    auto *results = dialog.findChild<QListWidget *>();
    QVERIFY(search);
    QVERIFY(results);
    QCOMPARE(results->count(), 2);
    QCOMPARE(results->item(0)->text(), title);
    QCOMPARE(results->item(0)->toolTip(), duplicate.relativeNoteFilePath(QStringLiteral("/")));

    // Exact titles precede prefix matches; note bodies are not searched.
    search->setText(title.toUpper());
    QCOMPARE(results->count(), 3);
    QCOMPARE(results->item(0)->text(), title);
    QCOMPARE(results->item(1)->text(), title);
    QCOMPARE(results->item(2)->text(), prefix.getName());

    const auto fuzzyTitle =
        QStringLiteral("qot") + title.mid(QStringLiteral("Quick open test").size());
    search->setText(fuzzyTitle);
    QCOMPARE(results->count(), 4);
    QCOMPARE(results->currentRow(), 0);
    QVERIFY(results->item(3)->text().contains(fuzzyTitle));

    search->setText(duplicate.getFileName());
    // The longer filename still matches as a subsequence, but ranks last.
    QCOMPARE(results->count(), 3);
    QCOMPARE(results->item(2)->text(), prefix.getName());
    QTest::keyClick(search, Qt::Key_Down);
    QCOMPARE(results->currentRow(), 1);
    const auto expected = results->currentItem()->toolTip() == exact.getFileName()
                              ? exact.getId()
                              : duplicate.getId();
    QTest::keyClick(search, Qt::Key_Return);
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    QCOMPARE(dialog.noteId(), expected);
    QVERIFY(dialog.newNoteTitle().isEmpty());

    QuickOpenNoteDialog fuzzyMatch(history, exact.getId(), nullptr);
    search = fuzzyMatch.findChild<QLineEdit *>();
    search->setText(fuzzyTitle);
    for (int i = 0; i < 3; ++i) {
        QTest::keyClick(search, Qt::Key_Down);
    }
    QTest::keyClick(search, Qt::Key_Return);
    QCOMPARE(fuzzyMatch.result(), int(QDialog::Accepted));
    QCOMPARE(fuzzyMatch.noteId(), 0);
    QCOMPARE(fuzzyMatch.newNoteTitle(), fuzzyTitle);

    const auto newTitle = uniqueTestName(QStringLiteral("Unmatched note title"));
    QuickOpenNoteDialog noMatches(history, exact.getId(), nullptr);
    search = noMatches.findChild<QLineEdit *>();
    results = noMatches.findChild<QListWidget *>();
    search->setText(QStringLiteral("   "));
    QCOMPARE(results->count(), 2);
    search->setText(QStringLiteral("  ") + newTitle + QStringLiteral("  "));
    QCOMPARE(results->count(), 1);
    QCOMPARE(results->currentRow(), 0);
    QTest::keyClick(search, Qt::Key_Return);
    QCOMPARE(noMatches.result(), int(QDialog::Accepted));
    QCOMPARE(noMatches.noteId(), 0);
    QCOMPARE(noMatches.newNoteTitle(), newTitle);

    QuickOpenNoteDialog cancelled(history, exact.getId(), nullptr);
    search = cancelled.findChild<QLineEdit *>();
    search->setText(newTitle);
    QTest::keyClick(search, Qt::Key_Escape);
    QCOMPARE(cancelled.result(), int(QDialog::Rejected));
    QVERIFY(cancelled.newNoteTitle().isEmpty());
}

void TestNotes::testDeferredCurrentNoteSave_data() {
    QTest::addColumn<bool>("checksumChecks");
    QTest::newRow("checksum-disabled") << false;
    QTest::newRow("checksum-enabled") << true;
}

void TestNotes::testDeferredCurrentNoteSave() {
    QFETCH(bool, checksumChecks);
    SettingsService settings;
    const QVariant previousChecksumSetting =
        settings.value(QStringLiteral("enableNoteChecksumChecks"));
    const auto restoreSetting = qScopeGuard([&]() {
        if (previousChecksumSetting.isValid()) {
            settings.setValue(QStringLiteral("enableNoteChecksumChecks"), previousChecksumSetting);
        } else {
            settings.remove(QStringLiteral("enableNoteChecksumChecks"));
        }
    });
    settings.setValue(QStringLiteral("enableNoteChecksumChecks"), checksumChecks);

    Note current = createTestNote(uniqueTestName(QStringLiteral("Deferred current")));
    Note other = createTestNote(uniqueTestName(QStringLiteral("Deferred background")));
    const QString externalText = current.getNoteText() + QStringLiteral("External update\n");
    const QString pendingText = current.getNoteText() + QStringLiteral("Pending local edit\n");
    const QString otherText = other.getNoteText() + QStringLiteral("Background edit\n");

    // Isolate this flush from dirty rows left by other tests, then restore those rows.
    QSqlDatabase db = QSqlDatabase::database(QStringLiteral("memory"));
    QVERIFY(db.transaction());
    const auto rollback = qScopeGuard([&]() { db.rollback(); });
    QSqlQuery query(db);
    QVERIFY(query.exec(QStringLiteral("UPDATE note SET has_dirty_data = 0")));
    QVERIFY(current.storeNewText(pendingText));
    QVERIFY(other.storeNewText(otherText));

    QFile currentFile(current.fullNoteFilePath());
    QVERIFY(currentFile.open(QIODevice::WriteOnly | QIODevice::Truncate));
    QCOMPARE(currentFile.write(externalText.toUtf8()), externalText.toUtf8().size());
    currentFile.close();

    bool currentChanged = false;
    bool renamed = false;
    bool currentTextChanged = false;
    const int count =
        Note::storeDirtyNotesToDisk(current, &currentChanged, &renamed, &currentTextChanged, true);
    QVERIFY(currentFile.open(QIODevice::ReadOnly));
    QCOMPARE(currentFile.readAll(), externalText.toUtf8());
    currentFile.close();
    QCOMPARE(Note::fetch(current.getId()).getNoteText(), pendingText);
    QVERIFY(Note::fetch(current.getId()).getHasDirtyData());
    QFile otherFile(other.fullNoteFilePath());
    QVERIFY(otherFile.open(QIODevice::ReadOnly));
    QCOMPARE(otherFile.readAll(), otherText.toUtf8());
    QCOMPARE(count, 1);
    QVERIFY(!currentChanged);
    QVERIFY(!renamed);
    QVERIFY(!currentTextChanged);

    // Reload is followed by a normal editor change and the next automatic flush.
    QVERIFY(current.updateNoteTextFromDisk());
    const QString afterReload = current.getNoteText() + QStringLiteral("After reload\n");
    QVERIFY(current.storeNewText(afterReload));
    QCOMPARE(Note::storeDirtyNotesToDisk(current, &currentChanged, &renamed, &currentTextChanged),
             1);
    QVERIFY(currentFile.open(QIODevice::ReadOnly));
    QCOMPARE(currentFile.readAll(), afterReload.toUtf8());
    QVERIFY(currentChanged);
    QVERIFY(!current.getHasDirtyData());
}

void TestNotes::testSavedViewPropertyWrite() {
    using Type = Utils::NoteFrontMatter::Type;
    using Result = Note::PropertySaveResult;
    const QString key = QStringLiteral("status");
    const QString labels = QStringLiteral("labels");
    const Utils::NoteFrontMatter::Property reviewed{key, Type::Text, QStringLiteral("reviewed")};
    Note note = createTestNote(uniqueTestName(QStringLiteral("Property write")));
    const auto cleanup = qScopeGuard([&] { note.remove(); });
    const auto writeBytes = [&](const QByteArray &bytes) {
        QFile file(note.fullNoteFilePath());
        return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
    };
    const auto diskBytes = [&] {
        QFile file(note.fullNoteFilePath());
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    };
    const QByteArray original(
        "\xef\xbb\xbf---\r\n# Keep this\r\nstatus: draft  # Status\r\n"
        "other: 'unchanged'\nlabels: [a, b]\r\n---\r\n# Body\n\ncaf\xc3\xa9");
    QVERIFY(writeBytes(original));
    const QString source = note.readPropertyEditSource();
    QCOMPARE(source.toUtf8(), original);
    QCOMPARE(note.savePropertyValue(source, {key, Type::Text, QStringLiteral("draft")}),
             Result::Unchanged);
    QCOMPARE(note.savePropertyValue(source, {labels, Type::List, QStringLiteral("[a, b]")}),
             Result::Unchanged);
    QCOMPARE(note.savePropertyValue(source, {labels, Type::List, QStringLiteral("[[c]]")}),
             Result::Unavailable);
    QCOMPARE(diskBytes(), original);

    QCOMPARE(note.savePropertyValue(source, reviewed), Result::Saved);
    QByteArray expected = original;
    expected.replace("status: draft", "status: \"reviewed\"");
    QCOMPARE(diskBytes(), expected);
    QCOMPARE(Note::fetch(note.getId()).getNoteText(), note.getNoteText());
    QCOMPARE(note.savePropertyValue(source, reviewed), Result::Conflict);
    QCOMPARE(note.savePropertyValue(note.readPropertyEditSource(),
                                    {labels, Type::List, QStringLiteral("[c, false]")}),
             Result::Saved);
    expected.replace("labels: [a, b]", "labels: [\"c\", false]");
    QCOMPARE(diskBytes(), expected);

    {
        SettingsService settings;
        const QString setting = QStringLiteral("allowNoteEditing");
        const QVariant previous = settings.value(setting);
        const auto restore = qScopeGuard([&] {
            if (previous.isValid())
                settings.setValue(setting, previous);
            else
                settings.remove(setting);
        });
        settings.setValue(setting, false);
        QCOMPARE(note.savePropertyValue(note.readPropertyEditSource(),
                                        {key, Type::Text, QStringLiteral("draft")}),
                 Result::Unavailable);
        QCOMPARE(diskBytes(), expected);
    }

    const QByteArray malformed("---\nstatus: draft\nnested:\n  x: y\n---\nBody");
    QVERIFY(writeBytes(malformed));
    QCOMPARE(note.savePropertyValue(note.readPropertyEditSource(), reviewed), Result::Unavailable);
    QCOMPARE(diskBytes(), malformed);

    QVERIFY(writeBytes(original));
    Note dirty = Note::fetch(note.getId());
    const QString pending = dirty.getNoteText() + QStringLiteral("\nUnsaved body");
    QVERIFY(dirty.storeNewText(pending));
    QCOMPARE(note.savePropertyValue(source, reviewed), Result::Conflict);
    QCOMPARE(Note::fetch(note.getId()).getNoteText(), pending);
    QCOMPARE(diskBytes(), original);
}

void TestNotes::testSavedViewPropertyEditing() {
    using View = Utils::SavedPropertyView;
    const QString status = QStringLiteral("status");
    const QString priority = QStringLiteral("priority");
    const QString labels = QStringLiteral("labels");
    const QString draft = QStringLiteral("view-edit-test-draft");
    const QString body =
        QStringLiteral("---\nstatus: %1\npriority: %2\nlabels: [a, true]\n---\nBody");
    Note first = createTestNote(uniqueTestName(QStringLiteral("View edit first")), 0,
                                body.arg(draft, QStringLiteral("1")));
    Note second = createTestNote(uniqueTestName(QStringLiteral("View edit second")), 0,
                                 body.arg(draft, QStringLiteral("2")));
    const auto cleanup = qScopeGuard([&] {
        first.remove();
        second.remove();
    });
    View view;
    view.columns = QStringList{status, priority, labels};
    view.sortKey = priority;
    view.filters = {{status, View::Operator::Equals, View::Type::Text, draft}};
    const SavedPropertyViewStore::Record record{
        QUuid::createUuid().toString(QUuid::WithoutBraces), QStringLiteral("Draft notes"),
        QJsonDocument(view.toJson()).toJson(QJsonDocument::Compact)};
    {
        auto db = DatabaseService::getNoteFolderDatabase();
        const bool inserted = SavedPropertyViewStore::insert(db, record);
        QSqlQuery query(db);
        DatabaseService::closeDatabaseConnection(db, query);
        QVERIFY(inserted);
    }

    SavedPropertyViewsWidget panel({});
    panel.show();
    auto *table = panel.findChild<QTableWidget *>();
    QVERIFY(table);
    QTRY_COMPARE(table->rowCount(), 2);
    QCOMPARE(table->item(0, 2)->text(), QStringLiteral("1"));
    table->setCurrentCell(0, 2);
    table->setFocus();
    QSignalSpy opened(&panel, &SavedPropertyViewsWidget::noteActivated);
    QTest::keyClick(table, Qt::Key_Return);
    QCOMPARE(opened.size(), 1);
    QCOMPARE(opened.first().first().toString(), first.relativeNoteFilePath(QStringLiteral("/")));

    int saved = 0;
    connect(&panel, &SavedPropertyViewsWidget::notePropertySaved, this,
            [&saved](const Note &) { ++saved; });
    QPushButton *editButton = nullptr;
    for (auto *button : panel.findChildren<QPushButton *>()) {
        if (button->text() == QStringLiteral("Edit property")) editButton = button;
    }
    QVERIFY(editButton);
    const auto editCell = [&](const QString &value, QDialogButtonBox::StandardButton button,
                              bool useShortcut = false) {
        bool visited = false;
        // A scoped timer also covers a failed shortcut without leaving a callback behind.
        QTimer timer;
        timer.setSingleShot(true);
        connect(&timer, &QTimer::timeout, &panel, [&] {
            auto *dialog = QApplication::activeModalWidget();
            if (!dialog) return;
            const QString editorName =
                table->horizontalHeaderItem(table->currentColumn())->text() == labels
                    ? QStringLiteral("notePropertyListItemValue")
                    : QStringLiteral("notePropertyValue");
            auto *editor = dialog->findChild<QLineEdit *>(editorName);
            auto *buttons = dialog->findChild<QDialogButtonBox *>();
            visited = editor && editor->isVisible() && buttons;
            if (!visited) {
                dialog->close();
                return;
            }
            editor->setText(value);
            buttons->button(button)->click();
            if (dialog->isVisible()) dialog->close();
        });
        timer.start(30);
        if (useShortcut)
            QTest::keyClick(table, Qt::Key_F2);
        else
            editButton->click();
        return visited;
    };
    QVERIFY(editCell(QStringLiteral("3"), QDialogButtonBox::Cancel, true));
    QCOMPARE(saved, 0);
    QCOMPARE(first.readPropertyEditSource(), body.arg(draft, QStringLiteral("1")));

    QVERIFY(editCell(QStringLiteral("3"), QDialogButtonBox::Save));
    QCOMPARE(saved, 1);
    QCOMPARE(table->currentRow(), 1);
    QCOMPARE(table->currentColumn(), 2);
    QCOMPARE(table->currentItem()->text(), QStringLiteral("3"));

    table->setCurrentCell(1, 3);
    const QString beforeListEdit = first.readPropertyEditSource();
    QVERIFY(editCell(QStringLiteral("edited"), QDialogButtonBox::Cancel));
    QCOMPARE(first.readPropertyEditSource(), beforeListEdit);
    QVERIFY(editCell(QStringLiteral("edited"), QDialogButtonBox::Save));
    QCOMPARE(saved, 2);
    const QString editedList = QStringLiteral("[\"edited\", true]");
    QCOMPARE(table->currentItem()->text(), editedList);
    QString expected = beforeListEdit;
    expected.replace(QStringLiteral("[a, true]"), editedList);
    QCOMPARE(first.readPropertyEditSource(), expected);

    table->setCurrentCell(1, 1);
    QVERIFY(editCell(QStringLiteral("reviewed"), QDialogButtonBox::Save));
    QCOMPARE(saved, 3);
    QCOMPARE(table->rowCount(), 1);
    QCOMPARE(table->currentRow(), 0);
    QCOMPARE(table->currentColumn(), 1);
    QCOMPARE(opened.size(), 1);

    auto db = DatabaseService::getNoteFolderDatabase();
    QVector<SavedPropertyViewStore::Record> records;
    const bool loaded = SavedPropertyViewStore::load(db, records);
    QSqlQuery query(db);
    DatabaseService::closeDatabaseConnection(db, query);
    QVERIFY(loaded);
    QCOMPARE(records.size(), 1);
    QCOMPARE(records.first().definition, record.definition);
}

void TestNotes::testForcedReadWithUnchangedFileMetadata() {
    const Note note = createTestNote(uniqueTestName(QStringLiteral("Same metadata")), 0,
                                     QStringLiteral("before"));
    QFile file(note.fullNoteFilePath());
    const QDateTime timestamp = QFileInfo(file).lastModified();

    QSaveFile replacement(file.fileName());
    QVERIFY(replacement.open(QIODevice::WriteOnly));
    QCOMPARE(replacement.write("after!"), qint64(6));
    QVERIFY(replacement.commit());
    QVERIFY(file.open(QIODevice::ReadWrite));
    QVERIFY(file.setFileTime(timestamp, QFileDevice::FileModificationTime));
    file.close();
    QCOMPARE(QFileInfo(file).lastModified(), timestamp);
    QCOMPARE(file.size(), qint64(note.getFileSize()));

    bool wasUpdated = false;
    QCOMPARE(Note::updateOrCreateFromFile(file, {}, false, &wasUpdated).getNoteText(),
             QStringLiteral("before"));
    QVERIFY(!wasUpdated);
    QCOMPARE(Note::updateOrCreateFromFile(file, {}, false, &wasUpdated, true).getNoteText(),
             QStringLiteral("after!"));
    QVERIFY(wasUpdated);
    QCOMPARE(Note::fetch(note.getId()).getNoteText(), QStringLiteral("after!"));
}

void TestNotes::initTestCase() {
    DatabaseService::createConnection();
    DatabaseService::setupTables();

#if QT_VERSION < QT_VERSION_CHECK(5, 10, 0)
    const quint32 number = qrand();
#else
    const quint32 number = QRandomGenerator::global()->generate();
#endif

    // generate a notes path
    notesPath = QDir::tempPath() + QDir::separator() + QStringLiteral("qownnotes_test_") +
                QString::number(number);
    // qDebug() << "generated notesPath:" << notesPath;

    // create temporary notes directory
    QDir dir;
    dir.mkpath(notesPath);

    // store notes path for notes
    SettingsService settings;
    settings.setValue(QStringLiteral("notesPath"), notesPath);
    wikiLinkSupportSetting = settings.value(QStringLiteral("Editor/wikiLinkSupport"));
    settings.setValue(QStringLiteral("Editor/wikiLinkSupport"), false);
    noteEmbedSupportSetting = settings.value(QStringLiteral("Editor/noteEmbedSupport"));
    settings.remove(QStringLiteral("Editor/noteEmbedSupport"));
    ensureEmptyLastLineSetting = settings.value(QStringLiteral("Editor/ensureEmptyLastLine"));
    settings.setValue(QStringLiteral("Editor/ensureEmptyLastLine"), false);
    useUNIXNewlineSetting = settings.value(QStringLiteral("useUNIXNewline"));
    settings.setValue(QStringLiteral("useUNIXNewline"), true);

    // A current NoteFolder DB row is needed for NoteFolder::currentMediaPath()
    // (used by Note::getInsertMediaMarkdown()) to resolve to notesPath/media
    // instead of an empty/unfetched path. Setting "currentNoteFolderId"
    // directly (rather than via NoteFolder::setAsCurrent()) avoids that
    // method's CloudService::instance(true) reset, which constructs a
    // QNetworkAccessManager -- unnecessary here, and prone to hanging this
    // offscreen/no-network test environment.
    NoteFolder testNoteFolder;
    testNoteFolder.setName(QStringLiteral("Test Note Folder"));
    testNoteFolder.setLocalPath(notesPath);
    if (!testNoteFolder.store()) {
        qFatal("Failed to store note folder in test setup");
    }
    settings.setValue(QStringLiteral("currentNoteFolderId"), testNoteFolder.getId());

    // create a note file
    noteName = QStringLiteral("MyTestNote");
    noteFile = noteName + QStringLiteral(".md");
    noteFileName = notesPath + QDir::separator() + noteFile;

    QFile file(noteFileName);
    if (file.open(QIODevice::ReadWrite)) {
        QTextStream stream(&file);
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
        stream << noteName << Qt::endl
               << "============" << Qt::endl
               << Qt::endl
#else
        stream << noteName << endl
               << "============" << endl
               << endl
#endif
               << "Some text";
        file.close();
    }
}

void TestNotes::cleanupTestCase() {
    SettingsService settings;
    if (wikiLinkSupportSetting.isValid()) {
        settings.setValue(QStringLiteral("Editor/wikiLinkSupport"), wikiLinkSupportSetting);
    } else {
        settings.remove(QStringLiteral("Editor/wikiLinkSupport"));
    }
    if (noteEmbedSupportSetting.isValid()) {
        settings.setValue(QStringLiteral("Editor/noteEmbedSupport"), noteEmbedSupportSetting);
    } else {
        settings.remove(QStringLiteral("Editor/noteEmbedSupport"));
    }
    if (ensureEmptyLastLineSetting.isValid()) {
        settings.setValue(QStringLiteral("Editor/ensureEmptyLastLine"), ensureEmptyLastLineSetting);
    } else {
        settings.remove(QStringLiteral("Editor/ensureEmptyLastLine"));
    }
    if (useUNIXNewlineSetting.isValid()) {
        settings.setValue(QStringLiteral("useUNIXNewline"), useUNIXNewlineSetting);
    } else {
        settings.remove(QStringLiteral("useUNIXNewline"));
    }

    QDir dir(notesPath);

    // remove temporary notes directory
    if (notesPath.startsWith(QDir::tempPath()) && dir.exists(notesPath)) {
        dir.removeRecursively();
    }
}

void TestNotes::testNoteCreating() {
    QFile file(noteFileName);
    Note note;
    note.createFromFile(file);

    QVERIFY(note.getId() == 1);
    QVERIFY(note.getName() == noteName);
    QVERIFY(note.getNoteText().startsWith(noteName));
}

void TestNotes::testNoteEncryption() {
    QFile file(noteFileName);
    Note note;
    note.createFromFile(file);

    note.setCryptoPassword(QStringLiteral("test"));
    note.encryptNoteText();

    QVERIFY(note.getId() == 2);
    QVERIFY(note.getName() == noteName);
    QVERIFY(note.getNoteText().startsWith(QStringLiteral(
        "MyTestNote\n============\n\n<!-- This note is encrypted. Do not edit the text between the "
        "BEGIN ENCRYPTED TEXT and END ENCRYPTED TEXT markers manually, or the note will not be "
        "decryptable anymore. -->\n\n<!-- BEGIN ENCRYPTED TEXT --\n")));
    QVERIFY(note.getNoteText().contains(QStringLiteral("qon-crypto: 2")));
    QVERIFY(note.getNoteText().contains(QStringLiteral("kdf: PBKDF2-HMAC-SHA1")));
    QVERIFY(note.getNoteText().contains(QStringLiteral("cipher: AES-256-CBC-PKCS7-HMAC-SHA1")));
    QVERIFY(note.getNoteText().contains(QStringLiteral("mac: ")));
    QVERIFY(note.getNoteText().endsWith(QStringLiteral("\n-- END ENCRYPTED TEXT -->")));
}

void TestNotes::testNoteDecryption() {
    auto note = Note::fetch(2);
    note.setCryptoPassword("test");

    QVERIFY(note.getId() == 2);
    QVERIFY(note.fetchDecryptedNoteText() ==
            QStringLiteral("MyTestNote\n============\n\nSome text"));
}

void TestNotes::testNoteDecryptionFail() {
    auto note = Note::fetch(2);
    note.setCryptoPassword("test2");

    QVERIFY(note.getId() == 2);
    QVERIFY(note.fetchDecryptedNoteText() !=
            QStringLiteral("MyTestNote\n============\n\nSome text"));
}

void TestNotes::testNoteEncryptionWithFrontMatter_data() {
    QTest::addColumn<QString>("publicText");
    QTest::addColumn<QString>("privateText");
    QTest::addColumn<QString>("warningSpacer");

    const QString frontMatter =
        QStringLiteral("---\nstatus: \"draft\"\n\ncreated: 2026-12-10\n---\n");
    QTest::newRow("atx") << frontMatter + QStringLiteral("# Encryption test\n")
                         << QStringLiteral("\nPrivate body\n\n## Private heading")
                         << QStringLiteral("\n");
    QTest::newRow("atx-without-blank-line")
        << frontMatter + QStringLiteral("# Encryption test\n")
        << QStringLiteral("Private body with literal \\1") << QStringLiteral("\n");
    QTest::newRow("setext") << frontMatter + QStringLiteral("\nEncryption test\n========\n")
                            << QStringLiteral("\nPrivate body") << QStringLiteral("\n");
    QTest::newRow("no-title") << frontMatter << QStringLiteral("Private body\n\n# Private heading")
                              << QString();
    QTest::newRow("list-is-not-a-title")
        << frontMatter << QStringLiteral("- Private list\n---\n") << QString();
    QTest::newRow("reference-is-not-a-title")
        << frontMatter << QStringLiteral("[Private]:\n ---\n") << QString();
    QTest::newRow("crlf-and-bom")
        << QStringLiteral("\ufeff---\r\nstatus: draft\r\n---\r\n\r\n# Encryption test\r\n")
        << QStringLiteral("\r\nPrivate body\r\n") << QStringLiteral("\r\n");
}

void TestNotes::testNoteEncryptionWithFrontMatter() {
    QFETCH(QString, publicText);
    QFETCH(QString, privateText);
    QFETCH(QString, warningSpacer);
    const QString original = publicText + privateText;
    Note note;
    note.setNoteText(original);
    note.setCryptoPassword(QStringLiteral("test"));

    const QString encrypted = note.encryptNoteText(false);
    QVERIFY(encrypted.startsWith(publicText + warningSpacer +
                                 QStringLiteral(NOTE_TEXT_ENCRYPTION_WARNING_COMMENT)));
    QVERIFY(!encrypted.contains(QStringLiteral("Private")));
    QVERIFY(note.hasEncryptedNoteText());
    QCOMPARE(note.fetchDecryptedNoteText(), original);

    if (!warningSpacer.isEmpty()) {
        // Notes written without the display spacer still decrypt to the same text.
        QString withoutSpacer = encrypted;
        withoutSpacer.remove(publicText.size(), warningSpacer.size());
        note.setNoteText(withoutSpacer);
        QCOMPARE(note.fetchDecryptedNoteText(), original);
    }
}

void TestNotes::testDecryptLegacySplitFrontMatter() {
    const QString legacyPrefix = QStringLiteral("---\nstatus: \"draft\"\n\n");
    const QString original =
        legacyPrefix +
        QStringLiteral("created: 2026-12-10\n---\n# Encryption test\n\nPrivate body");
    Note note;
    note.setCryptoPassword(QStringLiteral("test"));

    // Use the legacy two-line split to reproduce an existing encrypted note.
    const QString dummyTitle = QStringLiteral("Dummy\n=====\n\n");
    note.setNoteText(dummyTitle + original.mid(legacyPrefix.size()));
    QString encrypted = note.encryptNoteText(false);
    QVERIFY(encrypted.startsWith(dummyTitle));
    encrypted.replace(0, dummyTitle.size(), legacyPrefix);
    note.setNoteText(encrypted);
    QCOMPARE(note.fetchDecryptedNoteText(), original);

    note.setNoteText(note.fetchDecryptedNoteText());
    QVERIFY(note.encryptNoteText(false).startsWith(
        QStringLiteral("---\nstatus: \"draft\"\n\ncreated: 2026-12-10\n---\n# Encryption test\n")));
}

void TestNotes::testNoteEncryptionRejectsEmptyPassword() {
    const QString text = QStringLiteral("# Empty password\n\nSecret text");
    Note note = createTestNote(uniqueTestName(QStringLiteral("Empty password")), 0, text);
    const QString originalText = note.getNoteText();

    QVERIFY(note.encryptNoteText().isEmpty());
    QCOMPARE(note.getNoteText(), originalText);
    QCOMPARE(Note::fetch(note.getId()).getNoteText(), originalText);

    QFile file(note.fullNoteFilePath());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(QString::fromUtf8(file.readAll()), originalText);
}

void TestNotes::testEncryptedSaveRejectsMissingPassword_data() {
    QTest::addColumn<bool>("expirePassword");
    QTest::newRow("expired-password") << true;
    QTest::newRow("missing-password") << false;
}

void TestNotes::testEncryptedSaveRejectsMissingPassword() {
    QFETCH(bool, expirePassword);
    const QString title = uniqueTestName(QStringLiteral("Encrypted save"));
    const QString text = QStringLiteral("%1\n============\n\nSecret text").arg(title);
    const QString password = QStringLiteral("original password");
    Note note = createTestNote(title, 0, text);
    note.setCryptoPassword(password);
    QVERIFY(!note.encryptNoteText().isEmpty());
    QVERIFY(note.storeNoteTextFileToDisk());
    const QString ciphertext = note.getNoteText();

    if (expirePassword) {
        QSqlQuery query(QSqlDatabase::database(QStringLiteral("memory")));
        query.prepare(QStringLiteral("UPDATE note SET modified = :modified WHERE id = :id"));
        query.bindValue(QStringLiteral(":modified"), QDateTime::currentDateTime().addSecs(-1200));
        query.bindValue(QStringLiteral(":id"), note.getId());
        QVERIFY(query.exec());
        QVERIFY(Note::expireCryptoKeys());
        QVERIFY(note.refetch());
        QVERIFY(note.getCryptoPassword().isEmpty());
    } else {
        note.setCryptoPassword(QString());
    }

    const QString editedText = text + QStringLiteral("\nUnsaved edit");
    QVERIFY(note.storeNewDecryptedText(editedText, false));
    QVERIFY(!note.storeNoteTextFileToDisk());
    QCOMPARE(note.getNoteText(), ciphertext);
    QCOMPARE(note.getDecryptedNoteText(), editedText);
    QVERIFY(note.getHasDirtyData());
    QCOMPARE(Note::fetch(note.getId()).getNoteText(), ciphertext);

    QFile file(note.fullNoteFilePath());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(QString::fromUtf8(file.readAll()), ciphertext);
    file.close();

    // Restoring the original credentials saves the pending edit without changing its password.
    note.setCryptoPassword(password);
    QVERIFY(note.storeNoteTextFileToDisk());
    Note reopened;
    QFile savedFile(note.fullNoteFilePath());
    reopened.createFromFile(savedFile);
    QVERIFY(reopened.isFetched());
    QVERIFY(!reopened.canDecryptNoteText());
    reopened.setCryptoPassword(password);
    QVERIFY(reopened.canDecryptNoteText());
    QCOMPARE(reopened.fetchDecryptedNoteText(), editedText);
}

void TestNotes::testCryptoKeyExpiryKeepsUnlockedNote() {
    Note unlocked = createTestNote(uniqueTestName(QStringLiteral("Unlocked expiry")));
    Note inactive = createTestNote(uniqueTestName(QStringLiteral("Inactive expiry")));
    const QString password = QStringLiteral("expiry password");
    for (Note *note : {&unlocked, &inactive}) {
        note->setCryptoPassword(password);
        QVERIFY(!note->encryptNoteText().isEmpty());
        QVERIFY(note->storeNoteTextFileToDisk());

        QSqlQuery query(QSqlDatabase::database(QStringLiteral("memory")));
        query.prepare(QStringLiteral("UPDATE note SET modified = :modified WHERE id = :id"));
        query.bindValue(QStringLiteral(":modified"), QDateTime::currentDateTime().addSecs(-1200));
        query.bindValue(QStringLiteral(":id"), note->getId());
        QVERIFY(query.exec());
    }

    QVERIFY(Note::expireCryptoKeys(unlocked.getId()));
    QVERIFY(unlocked.refetch());
    QVERIFY(inactive.refetch());
    QCOMPARE(unlocked.getCryptoPassword(), password);
    QVERIFY(unlocked.canDecryptNoteText());
    QVERIFY(inactive.getCryptoPassword().isEmpty());
    QVERIFY(!inactive.canDecryptNoteText());

    const QString editedText = unlocked.fetchDecryptedNoteText() + QStringLiteral("\nLater edit");
    QVERIFY(unlocked.storeNewDecryptedText(editedText, false));
    QVERIFY(unlocked.storeNoteTextFileToDisk());
    Note reopened;
    QFile savedFile(unlocked.fullNoteFilePath());
    reopened.createFromFile(savedFile);
    QVERIFY(reopened.isFetched());
    QVERIFY(!reopened.canDecryptNoteText());
    reopened.setCryptoPassword(password);
    QCOMPARE(reopened.fetchDecryptedNoteText(), editedText);

    // Leaving the unlocked editor restores normal expiry behavior.
    QSqlQuery query(QSqlDatabase::database(QStringLiteral("memory")));
    query.prepare(QStringLiteral("UPDATE note SET modified = :modified WHERE id = :id"));
    query.bindValue(QStringLiteral(":modified"), QDateTime::currentDateTime().addSecs(-1200));
    query.bindValue(QStringLiteral(":id"), unlocked.getId());
    QVERIFY(query.exec());
    QVERIFY(Note::expireCryptoKeys());
    QVERIFY(unlocked.refetch());
    QVERIFY(unlocked.getCryptoPassword().isEmpty());
    QVERIFY(!unlocked.canDecryptNoteText());
}

void TestNotes::testFinalNewlineOnSave_data() {
    QTest::addColumn<bool>("enabled");
    QTest::addColumn<QString>("body");
    QTest::addColumn<QString>("expectedBody");

    QTest::newRow("disabled") << false << QStringLiteral("Body without newline")
                              << QStringLiteral("Body without newline");
    QTest::newRow("enabled") << true << QStringLiteral("Body without newline")
                             << QStringLiteral("Body without newline\n");
    QTest::newRow("already-terminated")
        << true << QStringLiteral("Body with newline\n") << QStringLiteral("Body with newline\n");
}

void TestNotes::testFinalNewlineOnSave() {
    QFETCH(bool, enabled);
    QFETCH(QString, body);
    QFETCH(QString, expectedBody);

    SettingsService().setValue(QStringLiteral("Editor/ensureEmptyLastLine"), enabled);

    const QString title = uniqueTestName(QStringLiteral("Final Newline"));
    Note note;
    note.setNoteText(QStringLiteral("# %1\n\n%2").arg(title, body));
    QVERIFY(note.handleNoteTextFileName());
    QVERIFY(note.store());
    QVERIFY(note.storeNoteTextFileToDisk());

    const QString expectedText = QStringLiteral("# %1\n\n%2").arg(title, expectedBody);
    QCOMPARE(note.getNoteText(), expectedText);
    QCOMPARE(Note::fetch(note.getId()).getNoteText(), expectedText);

    QFile file(note.fullNoteFilePath());
    QVERIFY(file.open(QIODevice::ReadOnly));
    QCOMPARE(QString::fromUtf8(file.readAll()), expectedText);
}

void TestNotes::testNoteToMarkdownHtml() {
    QFile file(noteFileName);
    Note note;
    note.createFromFile(file);

    QString html = note.toMarkdownHtml("", 980, true);
    QString expectedBody = QStringLiteral("<h1>MyTestNote</h1>\n<p>Some text</p>");

    QVERIFY(html.contains(expectedBody));
}

void TestNotes::testFrontMatterInTitleAndPreview() {
    const QString title = uniqueTestName(QStringLiteral("Front matter heading"));
    const QString body = QStringLiteral("# ") + title + QStringLiteral("\nBody");
    Note note;
    note.setNoteText(QStringLiteral("---\nstatus: unread\n---\n") + body);
    note.handleNoteTextFileName();
    const QString fileName = note.getFileName();
    QCOMPARE(note.getName(), title);
    const QString html = note.toMarkdownHtml(QString(), 980, true);
    QVERIFY(html.contains(QStringLiteral("<h1>") + title + QStringLiteral("</h1>")));
    QVERIFY(!html.contains(QStringLiteral("status: unread")));

    for (const QString &header : {QStringLiteral("---\n---\n"),
                                  QStringLiteral("---\nunsupported: {nested: value}\n---\n")}) {
        note.setNoteText(header + body);
        QVERIFY(!note.handleNoteTextFileName());
        QCOMPARE(note.getFileName(), fileName);
        QCOMPARE(note.toMarkdownHtml(QString(), 980, true), html);
    }
}

void TestNotes::testLatexMathPreview() {
    Note note;
    note.setNoteText(
        QStringLiteral("Inline $x^2 < y^2$.\n\n"
                       "$$\n\\frac{1}{2}\n$$\n\n"
                       "`$code$` and \\$escaped\\$.\n\n"
                       "```text\n$fenced$\n```\n"));

    const QString html = note.toMarkdownHtml(QString(), 980, false);
    QVERIFY2(html.contains(QStringLiteral("<x-equation>x^2 &lt; y^2</x-equation>")),
             qPrintable(html));
    const QString preview = Utils::MathPreview::render(html, Qt::black, 16);
    const QString imagePrefix = QStringLiteral("<img class=\"qon-math\" src=\"");
    QCOMPARE(preview.count(imagePrefix), 2);
    QVERIFY(preview.contains(QStringLiteral("<p align=\"center\">") + imagePrefix));
    QVERIFY(preview.contains(QStringLiteral("alt=\"$x^2 &lt; y^2$\"")));
    QVERIFY(preview.contains(QStringLiteral("$code$")));
    QVERIFY(preview.contains(QStringLiteral("$escaped$")));
    QVERIFY(preview.contains(QStringLiteral("$fenced$")));
    QVERIFY(!note.toMarkdownHtml(QString(), 980, true).contains(imagePrefix));

    const QRegularExpression formulaWidth(
        QStringLiteral(R"re(<img class="qon-math" [^>]+width="(\d+)")re"));
    const auto normal = formulaWidth.match(preview);
    const auto larger = formulaWidth.match(Utils::MathPreview::render(html, Qt::black, 24));
    QVERIFY(normal.hasMatch());
    QVERIFY(larger.hasMatch());
    QVERIFY(larger.captured(1).toInt() > normal.captured(1).toInt());

    // Verify that the standard Qt preview can actually decode the embedded image.
    const qsizetype start = preview.indexOf(imagePrefix) + imagePrefix.size();
    const QUrl imageUrl(preview.mid(start, preview.indexOf(QChar('"'), start) - start));
    QTextBrowser browser;
    browser.setHtml(preview);
    const QVariant resource = browser.document()->resource(QTextDocument::ImageResource, imageUrl);
    QVERIFY(resource.isValid());
    const QImage image = resource.canConvert<QImage>() ? resource.value<QImage>()
                                                       : QImage::fromData(resource.toByteArray());
    QVERIFY(!image.isNull());
    bool hasInk = false;
    for (int y = 0; y < image.height() && !hasInk; ++y) {
        for (int x = 0; x < image.width() && !hasInk; ++x) {
            hasInk = qAlpha(image.pixel(x, y)) > 0;
        }
    }
    QVERIFY(hasInk);

#ifdef USE_QLITEHTML
    HtmlPreviewWidgetInternal litePreview(nullptr);
    litePreview.resize(220, 120);
    litePreview.setHtml(Utils::MathPreview::render(QStringLiteral("<p><x-equation>"
                                                                  "x^2</x-equation></p>"),
                                                   Qt::red, 20));
    litePreview.show();
    const QImage painted = litePreview.viewport()->grab().toImage();
    bool hasRedInk = false;
    for (int y = 0; y < painted.height() && !hasRedInk; ++y) {
        for (int x = 0; x < painted.width() && !hasRedInk; ++x) {
            const QRgb pixel = painted.pixel(x, y);
            hasRedInk = qRed(pixel) > qGreen(pixel) + 64 && qRed(pixel) > qBlue(pixel) + 64;
        }
    }
    QVERIFY(hasRedInk);
#endif
}

void TestNotes::testLatexMathPreviewFallback() {
    const QString preserved = QStringLiteral(
        "<!-- <x-equation>x^2</x-equation> -->"
        "<span title='<x-equation>x^2</x-equation>'>Text</span>"
        "<img src=\"file:///formula.png\">");
    const QString html = preserved + QStringLiteral(
                                         "<p><x-equation>\\notASupportedCommand &lt; x"
                                         "</x-equation></p>");
    QCOMPARE(Utils::MathPreview::render(html, Qt::white, 18),
             preserved + QStringLiteral("<p>$\\notASupportedCommand &lt; x$</p>"));
}

void TestNotes::testExportFontToMarkdownHtml() {
    const QString settingKey = QStringLiteral("MainWindow/noteTextView.export.font");
    SettingsService settings;
    const QVariant previousValue = settings.value(settingKey);
    const bool hadPreviousValue = settings.contains(settingKey);

    QFont exportFont(QStringLiteral("Courier"));
    exportFont.setPointSize(9);
    settings.setValue(settingKey, exportFont.toString());

    Note note;
    note.setNoteText(QStringLiteral("Export font"));
    const QString html = note.toMarkdownHtml(QString(), 980, true);
    const bool hasExportFontSize = html.contains(QStringLiteral("font-size: 9pt"));

    if (hadPreviousValue) {
        settings.setValue(settingKey, previousValue);
    } else {
        settings.remove(settingKey);
    }

    QVERIFY2(hasExportFontSize, qPrintable(html));
}

void TestNotes::testBareUrlsToMarkdownHtml() {
    const QString youtubeUrl = QStringLiteral("https://www.youtube.com/@ecbeuro/videos");
    const QString mapUrl = QStringLiteral("https://www.openstreetmap.org/#map=11/48.7704/2.2079");
    Note note;
    note.setNoteText(youtubeUrl + QStringLiteral(".\n\n<") + youtubeUrl +
                     QStringLiteral(">\n\n[Videos](") + youtubeUrl + QStringLiteral(")\n\n`") +
                     youtubeUrl + QStringLiteral("`\n\n") + mapUrl);

    const QString html = note.toMarkdownHtml(QString(), 980, true);
    const QString youtubeAnchor = QStringLiteral("<a href=\"") + youtubeUrl + QStringLiteral("\">");
    const QString mapAnchor = QStringLiteral("<a href=\"") + mapUrl + QStringLiteral("\">");

    QCOMPARE(html.count(youtubeAnchor), 3);
    QCOMPARE(html.count(mapAnchor), 1);
    QVERIFY2(html.contains(QStringLiteral("<code>") + youtubeUrl + QStringLiteral("</code>")),
             qPrintable(html));
    QVERIFY2(!html.contains(youtubeUrl + QStringLiteral(".</a>")), qPrintable(html));
}

void TestNotes::testFootnotesToMarkdownHtml() {
    Note note;
    note.setNoteText(QStringLiteral("Text[^source]\n\n[^source]: Explanation\n\n`Code[^source]`"));

    const QString html = note.toMarkdownHtml(QString(), 980, true);

    QVERIFY2(
        html.contains(QStringLiteral(
            "Text<a id=\"qon-footnote-ref-source\" href=\"#qon-footnote-source\">[^source]</a>")),
        qPrintable(html));
    QVERIFY2(html.contains(
                 QStringLiteral("<a id=\"qon-footnote-source\" "
                                "href=\"#qon-footnote-ref-source\">[^source]</a>: Explanation")),
             qPrintable(html));
    QVERIFY2(html.contains(QStringLiteral("<code>Code[^source]</code>")), qPrintable(html));
}

void TestNotes::testMalformedUnderlineToMarkdownHtml() {
    Note note;
    note.setNoteText(QStringLiteral(
        "__Test__Broken - because of a missing space after the closing \"__\" !!!\n\n"
        "__foo_bar__"));

    const QString html = note.toMarkdownHtml(QString(), 980, true);

    QVERIFY2(html.contains(QStringLiteral("<p>__Test__Broken")), qPrintable(html));
    QVERIFY2(html.contains(QStringLiteral("<u><u>foo_bar</u></u>")), qPrintable(html));
}

void TestNotes::testMarkdownImageDimensionsToHtml() {
    Note note;
    note.setNoteText(
        QStringLiteral("![alt text](media/my-image.jpg){ width=300 }\n\n"
                       "![alt text](media/my-image.jpg){ height=200 }\n\n"
                       "![alt text](media/my-image.jpg){ width=300 height=200 }"));

    const QString html = note.toMarkdownHtml(QString(), 980, false);
    const QString imageUrl = QStringLiteral("file://%1/media/my-image.jpg").arg(notesPath);

    QVERIFY2(html.contains(
                 QStringLiteral("<img src=\"%1\" width=\"300\" alt=\"alt text\"").arg(imageUrl)),
             qPrintable(html));
    QVERIFY2(html.contains(
                 QStringLiteral("<img src=\"%1\" height=\"200\" alt=\"alt text\"").arg(imageUrl)),
             qPrintable(html));
    QVERIFY2(html.contains(
                 QStringLiteral("<img src=\"%1\" width=\"300\" height=\"200\" alt=\"alt text\"")
                     .arg(imageUrl)),
             qPrintable(html));
}

void TestNotes::testSearchQueryStringListModes() {
    QCOMPARE(Note::buildQueryStringList(QStringLiteral("note book")),
             QStringList() << QStringLiteral("note") << QStringLiteral("book"));
    QCOMPARE(Note::buildQueryStringList(QStringLiteral("\"note book\"")),
             QStringList() << QStringLiteral("note book"));
    QCOMPARE(Note::buildQueryStringList(QStringLiteral("n:book")), QStringList()
                                                                       << QStringLiteral("n:book"));
    QCOMPARE(Note::buildQueryStringList(QStringLiteral("name:book")),
             QStringList() << QStringLiteral("name:book"));
    QCOMPARE(Note::buildQueryStringList(QStringLiteral("n:\"note book\"")),
             QStringList() << QStringLiteral("n:note book"));
    QCOMPARE(Note::buildQueryStringList(QStringLiteral("name:\"note book\"")),
             QStringList() << QStringLiteral("name:note book"));
    QCOMPARE(Note::buildQueryStringList(QStringLiteral("n:\"note book\""), true, true),
             QStringList() << QStringLiteral("note\\ book"));
    QCOMPARE(Note::buildQueryStringList(QStringLiteral("name:\"note book\""), true, true),
             QStringList() << QStringLiteral("note\\ book"));

    const QVector<NoteSearchTerm> shortWordTerms =
        Note::buildSearchTermList(QStringLiteral("w:diff"));
    QCOMPARE(shortWordTerms.count(), 1);
    QCOMPARE(shortWordTerms.constFirst().text, QStringLiteral("diff"));
    QVERIFY(shortWordTerms.constFirst().wholeWord);
    QVERIFY(!shortWordTerms.constFirst().nameOnly);

    const QVector<NoteSearchTerm> longWordTerms =
        Note::buildSearchTermList(QStringLiteral("word:\"note book\""));
    QCOMPARE(longWordTerms.count(), 1);
    QCOMPARE(longWordTerms.constFirst().text, QStringLiteral("note book"));
    QVERIFY(longWordTerms.constFirst().wholeWord);

    const QVector<NoteSearchTerm> combinedTerms =
        Note::buildSearchTermList(QStringLiteral("n:w:diff"));
    QCOMPARE(combinedTerms.count(), 1);
    QVERIFY(combinedTerms.constFirst().wholeWord);
    QVERIFY(combinedTerms.constFirst().nameOnly);
}

void TestNotes::testSearchInNotesModes() {
    const QString title = uniqueTestName(QStringLiteral("Project Alpha"));
    const Note titleMatch = createTestNote(title, 0, QStringLiteral("# Different heading\n"));
    const Note textOnlyMatch = createTestNote(
        uniqueTestName(QStringLiteral("Different Project")), 0,
        QStringLiteral("# Different Project\nThis note mentions %1 in the text.\n").arg(title));

    const QVector<int> plainNoteIds = Note::searchInNotes(title, true);
    QVERIFY(plainNoteIds.contains(titleMatch.getId()));
    QVERIFY(plainNoteIds.contains(textOnlyMatch.getId()));

    const QVector<int> quotedNoteIds =
        Note::searchInNotes(QStringLiteral("\"") + title + QStringLiteral("\""), true);
    QVERIFY(quotedNoteIds.contains(titleMatch.getId()));
    QVERIFY(quotedNoteIds.contains(textOnlyMatch.getId()));

    const QVector<int> unquotedNameNoteIds = Note::searchInNotes(QStringLiteral("n:Alpha"), true);
    QVERIFY(unquotedNameNoteIds.contains(titleMatch.getId()));
    QVERIFY(!unquotedNameNoteIds.contains(textOnlyMatch.getId()));

    const QVector<int> unquotedLongNameNoteIds =
        Note::searchInNotes(QStringLiteral("name:Alpha"), true);
    QVERIFY(unquotedLongNameNoteIds.contains(titleMatch.getId()));
    QVERIFY(!unquotedLongNameNoteIds.contains(textOnlyMatch.getId()));

    const QVector<int> quotedShortNameNoteIds =
        Note::searchInNotes(QStringLiteral("n:\"") + title + QStringLiteral("\""), true);
    QVERIFY(quotedShortNameNoteIds.contains(titleMatch.getId()));
    QVERIFY(!quotedShortNameNoteIds.contains(textOnlyMatch.getId()));

    const QVector<int> quotedLongNameNoteIds =
        Note::searchInNotes(QStringLiteral("name:\"") + title + QStringLiteral("\""), true);
    QVERIFY(quotedLongNameNoteIds.contains(titleMatch.getId()));
    QVERIFY(!quotedLongNameNoteIds.contains(textOnlyMatch.getId()));

    QString wholeWord = uniqueTestName(QStringLiteral("wholeword"));
    wholeWord.remove(QChar('-'));
    const Note wholeWordMatch =
        createTestNote(uniqueTestName(QStringLiteral("Whole word match")), 0,
                       QStringLiteral("# Whole word match\n/%1/ and **%1**.\n").arg(wholeWord));
    const Note substringOnlyMatch =
        createTestNote(uniqueTestName(QStringLiteral("Substring-only match")), 0,
                       QStringLiteral("# Substring-only match\nprefix%1suffix\n").arg(wholeWord));

    const QVector<int> substringNoteIds = Note::searchInNotes(wholeWord, true);
    QVERIFY(substringNoteIds.contains(wholeWordMatch.getId()));
    QVERIFY(substringNoteIds.contains(substringOnlyMatch.getId()));

    const QVector<int> shortWholeWordNoteIds =
        Note::searchInNotes(QStringLiteral("w:") + wholeWord, true);
    QVERIFY(shortWholeWordNoteIds.contains(wholeWordMatch.getId()));
    QVERIFY(!shortWholeWordNoteIds.contains(substringOnlyMatch.getId()));

    const QVector<int> longWholeWordNoteIds =
        Note::searchInNotes(QStringLiteral("word:") + wholeWord, true);
    QVERIFY(longWholeWordNoteIds.contains(wholeWordMatch.getId()));
    QVERIFY(!longWholeWordNoteIds.contains(substringOnlyMatch.getId()));

    const QVector<int> nameWholeWordNoteIds =
        Note::searchInNotes(QStringLiteral("n:w:Whole"), true);
    QVERIFY(nameWholeWordNoteIds.contains(wholeWordMatch.getId()));
    QVERIFY(!nameWholeWordNoteIds.contains(substringOnlyMatch.getId()));

    const QString unicodeName = uniqueTestName(QStringLiteral("Über search"));
    const Note unicodeMatch = createTestNote(unicodeName, 0);
    const QVector<int> unicodeNoteIds = Note::searchInNotes(QStringLiteral("w:über"), true);
    QVERIFY(unicodeNoteIds.contains(unicodeMatch.getId()));

    QCOMPARE(wholeWordMatch.countSearchTextInNote(
                 Note::buildSearchTermList(QStringLiteral("w:") + wholeWord).constFirst()),
             2);
}

void TestNotes::testFoldLatinAccents() {
    QCOMPARE(Utils::Misc::foldLatinAccents(QStringLiteral("Avión")), QStringLiteral("Avion"));
    QCOMPARE(Utils::Misc::foldLatinAccents(QStringLiteral("ÁÉÍÓÚ áéíóú ñÑ çÇ")),
             QStringLiteral("AEIOU aeiou nN cC"));
    QCOMPARE(Utils::Misc::foldLatinAccents(QStringLiteral("Straße Ærø Œuvre Łódź Þór")),
             QStringLiteral("Strasse AEro OEuvre Lodz THor"));

    // Decomposed text (base letter followed by a combining mark)
    QCOMPARE(Utils::Misc::foldLatinAccents(QStringLiteral("Avio\u0301n")), QStringLiteral("Avion"));

    // Other scripts must not be changed
    const QStringList unchangedTexts = {
        QStringLiteral("\u0939\u093F\u0928\u094D\u0926\u0940"),          // Hindi
        QStringLiteral("\u304C\u304E"),                                  // Japanese
        QStringLiteral("\u304B\u3099"),                                  // Japanese decomposed
        QStringLiteral("\u0645\u064E\u0631\u062D\u064E\u0628\u0627"),    // Arabic
        QStringLiteral("\uD55C\uAD6D\uC5B4"),                            // Korean
        QStringLiteral("\u041F\u0440\u0438\u0432\u0435\u0442"),          // Cyrillic
        QStringLiteral("plain ASCII text 123 !?"),
    };
    for (const QString &text : unchangedTexts) {
        QCOMPARE(Utils::Misc::foldLatinAccents(text), text);
    }

    QVERIFY(Utils::Misc::isAccentInsensitiveSearchText(QStringLiteral("avion")));
    QVERIFY(Utils::Misc::isAccentInsensitiveSearchText(QStringLiteral("Avion 2")));
    QVERIFY(!Utils::Misc::isAccentInsensitiveSearchText(QStringLiteral("schön")));
    QVERIFY(!Utils::Misc::isAccentInsensitiveSearchText(QStringLiteral("Straße")));
    QVERIFY(!Utils::Misc::isAccentInsensitiveSearchText(QStringLiteral("123")));
    QVERIFY(!Utils::Misc::isAccentInsensitiveSearchText(QStringLiteral("\u304C\u304E")));

    QVERIFY(Utils::Misc::containsIgnoringAccents(QStringLiteral("Avión means plane"),
                                                 QStringLiteral("AVION")));
    QVERIFY(Utils::Misc::containsIgnoringAccents(QStringLiteral("Avion means plane"),
                                                 QStringLiteral("avión")));
    QVERIFY(!Utils::Misc::containsIgnoringAccents(QStringLiteral("Avion means plane"),
                                                  QStringLiteral("train")));
}

void TestNotes::testAccentInsensitiveRegularExpressionPattern() {
    const auto matchedText = [](const QString &searchText, const QString &text) {
        const QRegularExpression expression(
            Utils::Misc::accentInsensitiveRegularExpressionPattern(searchText),
            QRegularExpression::CaseInsensitiveOption |
                QRegularExpression::UseUnicodePropertiesOption);
        return expression.match(text).captured(0);
    };

    QCOMPARE(matchedText(QStringLiteral("avion"), QStringLiteral("An Avión here")),
             QStringLiteral("Avión"));
    QCOMPARE(matchedText(QStringLiteral("avion"), QStringLiteral("An AVIÓN here")),
             QStringLiteral("AVIÓN"));
    QCOMPARE(matchedText(QStringLiteral("avion"), QStringLiteral("An Avio\u0301n here")),
             QStringLiteral("Avio\u0301n"));
    QCOMPARE(matchedText(QStringLiteral("strasse"), QStringLiteral("Die Straße")),
             QStringLiteral("Straße"));
    QCOMPARE(matchedText(QStringLiteral("strasse"), QStringLiteral("Die Strasse")),
             QStringLiteral("Strasse"));
    QCOMPARE(matchedText(QStringLiteral("a.b (c)"), QStringLiteral("x á.b (ç) y")),
             QStringLiteral("á.b (ç)"));
    QVERIFY(matchedText(QStringLiteral("a.b"), QStringLiteral("axb")).isEmpty());
    QCOMPARE(matchedText(QStringLiteral("\u304C x"), QStringLiteral("\u304C x")),
             QStringLiteral("\u304C x"));
    QVERIFY(matchedText(QStringLiteral("avion"), QStringLiteral("train")).isEmpty());

    NoteSearchTerm term;
    term.text = QStringLiteral("avion");
    term.accentInsensitive = true;
    term.wholeWord = true;
    const QRegularExpression wholeWordExpression(
        Note::searchTermRegularExpression(term),
        QRegularExpression::CaseInsensitiveOption | QRegularExpression::UseUnicodePropertiesOption);
    QVERIFY(wholeWordExpression.match(QStringLiteral("un avión.")).hasMatch());
    QVERIFY(!wholeWordExpression.match(QStringLiteral("aviónica")).hasMatch());
}

void TestNotes::testSearchInNotesIgnoringAccents() {
    QString word = uniqueTestName(QStringLiteral("avion"));
    word.remove(QChar('-'));
    // The unique part of the name must not contain other Latin letters that
    // could be accented, so we only use the prefix for the accented variant
    const QString accentedWord = QStringLiteral("Avión") + word.mid(5);
    const QString umlautWord = QStringLiteral("schön") + word.mid(5);
    const QString plainUmlautWord = QStringLiteral("schon") + word.mid(5);

    const Note accentedTextNote =
        createTestNote(uniqueTestName(QStringLiteral("Accent text")), 0,
                       QStringLiteral("# Accent text\n%1 means plane\n").arg(accentedWord));
    const Note accentedWordNote =
        createTestNote(uniqueTestName(QStringLiteral("Accent word")), 0,
                       QStringLiteral("# Accent word\n%1ica\n").arg(accentedWord));
    const Note accentedNameNote = createTestNote(accentedWord, 0, QStringLiteral("# Name\n"));
    const Note plainUmlautNote =
        createTestNote(uniqueTestName(QStringLiteral("Umlaut")), 0,
                       QStringLiteral("# Umlaut\n%1\n").arg(plainUmlautWord));

    // Without ignoring accents (default, e.g. used for backlinks) only exact
    // matches are found
    const QVector<int> exactNoteIds = Note::searchInNotes(word, true);
    QVERIFY(!exactNoteIds.contains(accentedTextNote.getId()));
    QVERIFY(!exactNoteIds.contains(accentedNameNote.getId()));

    const QVector<int> noteIds =
        Note::searchInNotes(word, true, -1, QStringLiteral("memory"), true);
    QVERIFY(noteIds.contains(accentedTextNote.getId()));
    QVERIFY(noteIds.contains(accentedWordNote.getId()));
    QVERIFY(noteIds.contains(accentedNameNote.getId()));

    const QVector<int> upperCaseNoteIds =
        Note::searchInNotes(word.toUpper(), true, -1, QStringLiteral("memory"), true);
    QVERIFY(upperCaseNoteIds.contains(accentedTextNote.getId()));

    // Whole-word search
    const QVector<int> wholeWordNoteIds =
        Note::searchInNotes(QStringLiteral("w:") + word, true, -1, QStringLiteral("memory"), true);
    QVERIFY(wholeWordNoteIds.contains(accentedTextNote.getId()));
    QVERIFY(!wholeWordNoteIds.contains(accentedWordNote.getId()));

    // Name-only search
    const QVector<int> nameNoteIds =
        Note::searchInNotes(QStringLiteral("n:") + word, true, -1, QStringLiteral("memory"), true);
    QVERIFY(nameNoteIds.contains(accentedNameNote.getId()));
    QVERIFY(!nameNoteIds.contains(accentedTextNote.getId()));

    // Combined with a term that is still searched with SQL
    const QVector<int> combinedNoteIds = Note::searchInNotes(word + QStringLiteral(" plane"), true,
                                                             -1, QStringLiteral("memory"), true);
    QVERIFY(combinedNoteIds.contains(accentedTextNote.getId()));
    QVERIFY(!combinedNoteIds.contains(accentedWordNote.getId()));

    // Search texts with accents only find exact matches
    const QVector<int> umlautNoteIds =
        Note::searchInNotes(umlautWord, true, -1, QStringLiteral("memory"), true);
    QVERIFY(!umlautNoteIds.contains(plainUmlautNote.getId()));

    const NoteSearchTerm term = Note::buildSearchTermList(word, true).constFirst();
    QVERIFY(term.accentInsensitive);
    QVERIFY(!Note::buildSearchTermList(word).constFirst().accentInsensitive);
    QVERIFY(!Note::buildSearchTermList(umlautWord, true).constFirst().accentInsensitive);
    QCOMPARE(accentedTextNote.countSearchTextInNote(term), 1);
    QCOMPARE(accentedWordNote.countSearchTextInNote(term), 1);
    QVERIFY(Note::textMatchesSearchTerm(accentedWord, term));

    // Scripting API
    QVERIFY(!Note::fetchAllIdsByNoteTextPart(word).contains(accentedTextNote.getId()));
    QVERIFY(Note::fetchAllIdsByNoteTextPart(word, true).contains(accentedTextNote.getId()));
    QVERIFY(Note::fetchAllIdsByNoteTextPart(accentedWord.toLower(), true)
                .contains(accentedTextNote.getId()));
}

void TestNotes::testMarkdownTildeCodeFenceToHtml() {
    QString code = QStringLiteral("# Tilde Code Fence\n");
    code += QStringLiteral("~~~cpp\n");
    code += QStringLiteral("int main() {\n");
    code += QStringLiteral("return 0;\n");
    code += QStringLiteral("}\n");
    code += QStringLiteral("~~~\n");

    Note note;
    note.setNoteText(code);
    QString result = note.toMarkdownHtml("", 980, true);
    QString expected = QStringLiteral(
        "<h1>Tilde Code Fence</h1>\n<pre><code class=\"language-cpp\"><span "
        "class=\"code-type\">int</span> <span "
        "class=\"code-builtin\">main</span>&#40;&#41; {\n<span "
        "class=\"code-keyword\">return</span> <span "
        "class=\"code-literal\">0</span>;\n}</code></pre>");

    QVERIFY(result.contains(expected));
}

void TestNotes::testMarkdownBacktickCodeFenceToHtml() {
    QString code = QStringLiteral("# Backtick Code Fence\n");
    code += QStringLiteral("```cpp\n");
    code += QStringLiteral("int main() {\n");
    code += QStringLiteral("return 0;\n");
    code += QStringLiteral("}\n");
    code += QStringLiteral("```\n");

    Note note;
    note.setNoteText(code);
    QString result = note.toMarkdownHtml("", 980, true);
    QString expected = QStringLiteral(
        "<h1>Backtick Code Fence</h1>\n<pre><code class=\"language-cpp\"><span "
        "class=\"code-type\">int</span> <span "
        "class=\"code-builtin\">main</span>&#40;&#41; {\n<span "
        "class=\"code-keyword\">return</span> <span "
        "class=\"code-literal\">0</span>;\n}</code></pre>");

    QVERIFY(result.contains(expected));
}

void TestNotes::testMarkdownRustCodeFenceToHtml() {
    Note note;
    note.setNoteText(
        QStringLiteral("```rust\n"
                       "fn example<'a, 'long_2>(x: &'a str, y: &'static str, z: &'_ str) {\n"
                       "    let a = 'a'; let newline = '\\n';\n"
                       "}\n"
                       "```\n"));

    const QString html = note.toMarkdownHtml(QString(), 980, true);
    QVERIFY2(html.contains(QStringLiteral("example&lt;&#39;a, &#39;long_2&gt;")), qPrintable(html));
    QVERIFY2(html.contains(QStringLiteral("&amp;&#39;static ")), qPrintable(html));
    QVERIFY2(html.contains(QStringLiteral("&amp;&#39;_ ")), qPrintable(html));
    QVERIFY2(html.contains(QStringLiteral("<span class=\"code-keyword\">let</span> a = "
                                          "<span class=\"code-string\">&#39;a&#39;</span>; "
                                          "<span class=\"code-keyword\">let</span> newline = "
                                          "<span class=\"code-string\">&#39;</span>"
                                          "<span class=\"code-literal\">\\n</span>"
                                          "<span class=\"code-string\">&#39;</span>;")),
             qPrintable(html));
}

void TestNotes::testMarkdownYamlCodeFenceToHtml_data() {
    QTest::addColumn<QString>("fence");
    QTest::addColumn<QString>("language");
    QTest::newRow("backtick-yaml") << QStringLiteral("```") << QStringLiteral("yaml");
    QTest::newRow("tilde-yml") << QStringLiteral("~~~") << QStringLiteral("yml");
}

void TestNotes::testMarkdownYamlCodeFenceToHtml() {
    QFETCH(QString, fence);
    QFETCH(QString, language);

    Note note;
    note.setNoteText(QStringLiteral("%1%2\n"
                                    "ports:\n"
                                    "  - \"3306:3306\"\n"
                                    "  - '80:80'\n"
                                    "  - 127.0.0.1:8080\n"
                                    "label: 'it''s: <ready> # text' # comment: here\n"
                                    "services:\n"
                                    "  - name: \"line\\nbreak\"\n"
                                    "  - {name: worker}\n"
                                    "%1\n")
                         .arg(fence, language));

    const QString html = note.toMarkdownHtml(QString(), 980, true);
    const QString expected = QStringLiteral(
                                 "<pre><code class=\"language-%1\">"
                                 "<span class=\"code-keyword\">ports</span>:\n"
                                 "  - <span class=\"code-string\">&quot;3306:3306&quot;</span>\n"
                                 "  - <span class=\"code-string\">&#39;80:80&#39;</span>\n"
                                 "  - 127.0.0.1:8080\n"
                                 "<span class=\"code-keyword\">label</span>: "
                                 "<span class=\"code-string\">&#39;it&#39;&#39;s: "
                                 "&lt;ready&gt; # text&#39;</span> "
                                 "<span class=\"code-comment\"># comment: here</span>\n"
                                 "<span class=\"code-keyword\">services</span>:\n"
                                 "  - <span class=\"code-keyword\">name</span>: "
                                 "<span class=\"code-string\">&quot;line</span>"
                                 "<span class=\"code-literal\">\\n</span>"
                                 "<span class=\"code-string\">break&quot;</span>\n"
                                 "  - {<span class=\"code-keyword\">name</span>: worker}"
                                 "</code></pre>")
                                 .arg(language);
    QVERIFY2(html.count(expected) == 1, qPrintable(html));
}

void TestNotes::testMarkdownReactCodeFenceToHtml_data() {
    QTest::addColumn<QString>("fence");
    QTest::addColumn<QString>("language");
    QTest::newRow("jsx") << QStringLiteral("```") << QStringLiteral("jsx");
    QTest::newRow("react") << QStringLiteral("~~~") << QStringLiteral("react");
    QTest::newRow("react-with-info") << QStringLiteral("```") << QStringLiteral("react example");
    QTest::newRow("tsx-attribute") << QStringLiteral("```") << QStringLiteral("{.tsx}");
    QTest::newRow("tsx") << QStringLiteral("```") << QStringLiteral("tsx");
}

void TestNotes::testMarkdownReactCodeFenceToHtml() {
    QFETCH(QString, fence);
    QFETCH(QString, language);

    Note note;
    note.setNoteText(
        QStringLiteral("%1%2\nreturn <Card title=\"Hello\" />;\n%1\n").arg(fence, language));
    const QString html = note.toMarkdownHtml(QString(), 980, true);
    const QString expected = QStringLiteral(
        "<span class=\"code-keyword\">return</span> "
        "&lt;<span class=\"code-builtin\">Card</span> "
        "<span class=\"code-other\">title</span>="
        "<span class=\"code-string\">&quot;Hello&quot;</span> &#47;&gt;;");
    QVERIFY2(html.contains(expected), qPrintable(html));
}

void TestNotes::testMarkdownSourceCodeFenceToHtml_data() {
    QTest::addColumn<QString>("fence");
    QTest::addColumn<QString>("language");
    QTest::newRow("backticks") << QStringLiteral("````") << QStringLiteral("markdown");
    QTest::newRow("tildes") << QStringLiteral("~~~") << QStringLiteral("md");
    QTest::newRow("indented") << QStringLiteral("  ~~~") << QStringLiteral("MARKDOWN");
    QTest::newRow("attribute") << QStringLiteral("````") << QStringLiteral("{.md}");
}

void TestNotes::testMarkdownSourceCodeFenceToHtml() {
    QFETCH(QString, fence);
    QFETCH(QString, language);

    Note note;
    note.setNoteText(QStringLiteral("%1%2\n"
                                    "# Heading\n"
                                    "*italic* and **bold with *both* together** and ~~strike~~.\n"
                                    "[link](example.md) and <img src=\"example.png\"> &amp;\n"
                                    "![alt text](example.png) and `inline code`\n\n"
                                    "\\*escaped\\*\n\n"
                                    "> Quoted text\n\n"
                                    "- List item\n"
                                    "1. Numbered item\n\n"
                                    "***\n\n"
                                    "      indented code\n\n"
                                    "```text\n"
                                    "*literal inside the inner fence*\n"
                                    "```\n"
                                    "%1\n\n"
                                    "```\n"
                                    "*plain*\n"
                                    "```\n")
                         .arg(fence, language));

    const QString html = note.toMarkdownHtml(QString(), 980, false);
    QVERIFY2(html.contains(QStringLiteral("font-style:italic;\">italic</span>")), qPrintable(html));
    QVERIFY2(html.contains(QStringLiteral("font-weight:bold;\">bold with ")), qPrintable(html));
    QVERIFY2(html.contains(QStringLiteral("font-weight:bold;font-style:italic;\">both</span>")),
             qPrintable(html));
    QVERIFY2(html.contains(QStringLiteral("line-through;\">strike</span>")), qPrintable(html));
    for (const auto &token :
         {QStringLiteral("#"), QStringLiteral("alt text"), QStringLiteral("inline code"),
          QStringLiteral("&gt; "), QStringLiteral("-"), QStringLiteral("1."), QStringLiteral("***"),
          QStringLiteral("indented code")}) {
        QVERIFY2(html.contains(
                     QRegularExpression(QStringLiteral("<span style=\"color:[^\"]+\"> *%1</span>")
                                            .arg(QRegularExpression::escape(token)))),
                 qPrintable(html));
    }
    for (const auto &tag :
         {QStringLiteral("<a href="), QStringLiteral("<img src="), QStringLiteral("<blockquote>"),
          QStringLiteral("<ul>"), QStringLiteral("<ol"), QStringLiteral("<hr")}) {
        QVERIFY2(!html.contains(tag), qPrintable(html));
    }
    QVERIFY2(html.contains(QStringLiteral("<pre><code>*plain*</code></pre>")), qPrintable(html));

    QString source = html;
    source.remove(QRegularExpression(QStringLiteral("</?span\\b[^>]*>")));
    QVERIFY2(source.contains(QStringLiteral("*italic* and **bold with *both* together** and "
                                            "&#126;&#126;strike&#126;&#126;.")),
             qPrintable(source));
    QVERIFY2(source.contains(QStringLiteral("[link]&#40;example.md&#41; and "
                                            "&lt;img src=&quot;example.png&quot;&gt; &amp;amp;")),
             qPrintable(source));
    QVERIFY2(html.contains(QStringLiteral("\\*escaped\\*")), qPrintable(html));
    QVERIFY2(source.contains(QStringLiteral("&#96;&#96;&#96;text\n"
                                            "*literal inside the inner fence*\n"
                                            "&#96;&#96;&#96;")),
             qPrintable(source));
}

void TestNotes::testMarkdownCodeBlockPreviewPadding() {
    Note note;
    note.setNoteText(
        QStringLiteral("    Indented line one\n"
                       "    Indented line two\n\n"
                       "```\n"
                       "Fenced line one\n"
                       "Fenced line two\n"
                       "```\n"));

    const QString html = note.toMarkdownHtml(QString(), 980, false);

    QCOMPARE(html.count(QStringLiteral("<pre><code>")), 2);
    QVERIFY2(html.contains(QStringLiteral("pre > code { padding: 0; }")), qPrintable(html));
}

void TestNotes::testCodeToHtmlConversionPython() {
    QString pythonCode =
        "import hello\n"
        "if this()\n"
        "\tthat\n"
        "# this is a comment\n";

    CodeToHtmlConverter c("python");
    QString outputPython = c.process(pythonCode.mid(0, pythonCode.length()));

    QString expectedOutputPython = QStringLiteral(
        "<span class=\"code-other\">import</span> hello\n"
        "<span class=\"code-keyword\">if</span> this&#40;&#41;\n"
        "\tthat\n"
        "<span class=\"code-comment\"># this is a comment</span>\n");

    QVERIFY(outputPython == expectedOutputPython);
}

void TestNotes::testCodeToHtmlConversionR() {
    const QString rCode = QStringLiteral("if (is.numeric(value)) print(TRUE) # result\n");
    const CodeToHtmlConverter converter(QStringLiteral("r"));

    const QString expected = QStringLiteral(
        "<span class=\"code-keyword\">if</span> &#40;<span "
        "class=\"code-builtin\">is.numeric</span>&#40;value&#41;&#41; <span "
        "class=\"code-builtin\">print</span>&#40;<span "
        "class=\"code-literal\">TRUE</span>&#41; <span "
        "class=\"code-comment\"># result</span>\n");

    QCOMPARE(converter.process(rCode), expected);
}

void TestNotes::testCodeToHtmlConversionJsx() {
    const CodeToHtmlConverter jsx(QStringLiteral("jsx"));
    const CodeToHtmlConverter tsx(QStringLiteral("tsx"));
    const CodeToHtmlConverter js(QStringLiteral("js"));
    const QString input = QStringLiteral(
        "const view = <>\n"
        "  <UI.Card\n"
        "    data-name='a > b' {...props} value={{ count: 2 }}>\n"
        "    It's true &amp; fine {/* hidden */}{ready ? <Icon /> : null}\n"
        "  </UI.Card>\n"
        "</>;");
    const QString expected = QStringLiteral(
        "<span class=\"code-keyword\">const</span> view = &lt;&gt;\n"
        "  &lt;<span class=\"code-builtin\">UI.Card</span>\n"
        "    <span class=\"code-other\">data-name</span>="
        "<span class=\"code-string\">&#39;a &gt; b&#39;</span> "
        "{...props} <span class=\"code-other\">value</span>={{ count: "
        "<span class=\"code-literal\">2</span> }}&gt;\n"
        "    It&#39;s true &amp;amp; fine {<span class=\"code-comment\">&#47;* hidden "
        "*&#47;</span>}"
        "{ready ? &lt;<span class=\"code-builtin\">Icon</span> &#47;&gt; : "
        "<span class=\"code-literal\">null</span>}\n"
        "  &lt;&#47;<span class=\"code-builtin\">UI.Card</span>&gt;\n"
        "&lt;&#47;&gt;;");
    QCOMPARE(jsx.process(input), expected);

    const QString typescript = QStringLiteral(
        "function identity<T>(value: T): T { return value; }\n"
        "const count: number = 1;\n"
        "const view = count<limit ? <Card /> : null;");
    const QString output = tsx.process(typescript);
    QVERIFY(output.contains(QStringLiteral("identity&lt;T&gt;")));
    QVERIFY(output.contains(QStringLiteral("<span class=\"code-builtin\">number</span>")));
    QVERIFY(
        output.contains(QStringLiteral("count&lt;limit ? &lt;<span "
                                       "class=\"code-builtin\">Card</span> &#47;&gt;")));

    const QString jsOnly = QStringLiteral(
        "const text = '<Fake />';\n"
        "const template = `<Fake />`;\n"
        "/* <Fake /> */const open = <Unclosed>\n"
        "// <Fake />");
    const QString jsOutput = jsx.process(jsOnly);
    QVERIFY(!jsOutput.contains(QStringLiteral("class=\"code-builtin\"")));
    QVERIFY(jsOutput.contains(QStringLiteral("*&#47;</span><span class=\"code-keyword\">const")));
    QVERIFY(jsOutput.endsWith(QStringLiteral("&#47;&#47; &lt;Fake &#47;&gt;</span>")));
    QCOMPARE(jsx.process(QStringLiteral("a<b>c")), js.process(QStringLiteral("a<b>c")));
    QCOMPARE(js.process(QStringLiteral("<Card />")), QStringLiteral("&lt;Card &#47;&gt;"));
}

void TestNotes::testCodeToHtmlConversionHashComment() {
    QString hashStyleComment = QStringLiteral("#hello my qownnotes blah blah\n");
    CodeToHtmlConverter c2(QStringLiteral("bash"));
    QString outputHashStyleComment = c2.process(hashStyleComment.mid(0, hashStyleComment.length()));
    QString expectedOutputHashStyleComment =
        QStringLiteral("<span class=\"code-comment\">#hello my qownnotes blah blah</span>\n");

    QVERIFY(outputHashStyleComment == expectedOutputHashStyleComment);
}

void TestNotes::testCodeToHtmlConversionConsole() {
    const QString consoleCode = QStringLiteral("foo@bar:~$ whoami\nfoo\n# id\nuid=0\n");

    const CodeToHtmlConverter c(QStringLiteral("console"));
    const QString outputConsole = c.process(consoleCode);

    const QString expectedOutputConsole = QStringLiteral(
        "<span class=\"code-console-prompt code-type\">foo@bar:&#126;$ </span>"
        "<span class=\"code-builtin\">whoami</span>\n"
        "foo\n"
        "<span class=\"code-console-prompt code-type\"># </span>"
        "<span class=\"code-builtin\">id</span>\n"
        "uid=0\n");

    QCOMPARE(outputConsole, expectedOutputConsole);
}

void TestNotes::testCodeToHtmlConversionSingleLineComment() {
    QString comment = QStringLiteral("//hello my qownnotes blah blah single line\n");
    QString commentpy = QStringLiteral("#hello my qownnotes blah blah single line\n");

    CodeToHtmlConverter cpp(QStringLiteral("cpp"));
    CodeToHtmlConverter py(QStringLiteral("py"));

    QString outputSingleLineComment = cpp.process(comment.mid(0, comment.length()));
    QString outputCommentPy = py.process(commentpy.mid(0, commentpy.length()));

    QString expectedOutputSingleLineComment = QStringLiteral(
        "<span class=\"code-comment\">&#47;&#47;hello my qownnotes blah blah "
        "single line</span>\n");
    QString expectedCommentPy = QStringLiteral(
        "<span class=\"code-comment\">#hello my qownnotes blah blah single "
        "line</span>\n");

    QVERIFY(outputSingleLineComment == expectedOutputSingleLineComment);
    QVERIFY(outputCommentPy == expectedCommentPy);
}

void TestNotes::testCodeToHtmlConversionMultiLineComment() {
    QString comment = QStringLiteral("/*hello my qownnotes blah blah single line*/\n");
    QString commentTrueMultiLine =
        QStringLiteral("/*hello my \nqownnotes blah \nblah single line*/\n");
    QString commentTrueMultiLineNoEnd =
        QStringLiteral("/*hello my \nqownnotes blah \nblah single line\n");
    QString notAComment = QStringLiteral("isnot/ a /comment");

    CodeToHtmlConverter c(QStringLiteral("cpp"));
    CodeToHtmlConverter css("css");

    QString outputMultiLineComment = c.process(comment.mid(0, comment.length()));
    QString outputTrueMultiLine =
        c.process(commentTrueMultiLine.mid(0, commentTrueMultiLine.length()));
    QString outputTrueMultiLineNoEnd =
        c.process(commentTrueMultiLineNoEnd.mid(0, commentTrueMultiLineNoEnd.length()));
    QString outputNotAComment = c.process(notAComment.mid(0, notAComment.length()));
    QString outputCSSNotAComment = css.process(notAComment.mid(0, notAComment.length()));

    QString expectedMultiLineComment = QStringLiteral(
        "<span class=\"code-comment\">&#47;*hello my qownnotes blah blah "
        "single line*&#47;</span>\n");
    QString expectedTrueMultiLine = QStringLiteral(
        "<span class=\"code-comment\">&#47;*hello my \nqownnotes blah \nblah "
        "single line*&#47;</span>\n");
    QString expectedTrueMultiLineNoEnd = QStringLiteral(
        "<span class=\"code-comment\">&#47;*hello my \nqownnotes blah \nblah "
        "single line</span>\n");
    QString expectedNotAComment = QStringLiteral("isnot&#47; a &#47;comment");
    QString expectedCSSNotAComment = QStringLiteral("isnot&#47; a &#47;comment");

    QVERIFY(outputMultiLineComment == expectedMultiLineComment);
    QVERIFY(outputTrueMultiLine == expectedTrueMultiLine);
    QVERIFY(outputTrueMultiLineNoEnd == expectedTrueMultiLineNoEnd);
    QVERIFY(outputNotAComment == expectedNotAComment);
    QVERIFY(outputCSSNotAComment == expectedCSSNotAComment);
}

void TestNotes::testCodeToHtmlNumericLiterals() {
    QString a = "123";
    QString a1 = "123+321";
    QString a2 = "(123)";
    QString a3 = "[123]";
    QString bad = "a123";
    QString bad1 = "123a";
    QString bad2 = "12a3";
    QString bad3 = "a123b";
    QString bad4 = "12pxa";
    QString a5 = "0x123";
    QString a7 = "12em;";

    CodeToHtmlConverter c(QStringLiteral("c"));
    CodeToHtmlConverter css(QStringLiteral("css"));
    QString ar = c.process(a.mid(0, a.length()));
    QString a1r = c.process(a1.mid(0, a1.length()));
    QString a2r = c.process(a2.mid(0, a2.length()));
    QString a3r = c.process(a3.mid(0, a3.length()));
    QString badResult = c.process(bad.mid(0, bad.length()));
    QString badResult1 = c.process(bad1.mid(0, bad1.length()));
    QString badResult2 = c.process(bad2.mid(0, bad2.length()));
    QString badResult3 = c.process(bad3.mid(0, bad3.length()));
    QString badResult4 = c.process(bad4.mid(0, bad4.length()));
    QString a5r = c.process(a5.mid(0, a5.length()));
    QString a7r = css.process(a7.mid(0, a7.length()));

    QString e = "<span class=\"code-literal\">123</span>";
    QString e1 =
        "<span class=\"code-literal\">123</span>+<span "
        "class=\"code-literal\">321</span>";
    QString e2 = "&#40;<span class=\"code-literal\">123</span>&#41;";
    QString e3 = "[<span class=\"code-literal\">123</span>]";
    QString expectedBad = "a123";
    QString expectedBad1 = "123a";
    QString expectedBad2 = "12a3";
    QString expectedBad3 = "a123b";
    QString expectedBad4 = "12pxa";
    QString e5 = "<span class=\"code-literal\">0x123</span>";

    QString e7 = "<span class=\"code-literal\">12</span>em;";

    QVERIFY(ar == e);
    QVERIFY(a1r == e1);
    QVERIFY(a2r == e2);
    QVERIFY(a3r == e3);
    QVERIFY(badResult == expectedBad);
    QVERIFY(badResult1 == expectedBad1);
    QVERIFY(badResult2 == expectedBad2);
    QVERIFY(badResult3 == expectedBad3);
    QVERIFY(badResult4 == expectedBad4);
    QVERIFY(a5r == e5);
    QVERIFY(a7r == e7);
}

void TestNotes::testCodeToHtmlNumericEquations() {
    QString a1 = "123+321";
    QString a2 = "123-321";
    QString a3 = "123/321";
    QString a4 = "123*321";
    QString a5 = "123%321";
    QString a6 = "a<<1";
    QString a7 = "b>>2";
    QString a8 = "100>>200";
    QString a9 = "[(1+2-3)+4/5] array[5] list{3}";

    CodeToHtmlConverter c(QStringLiteral("c"));
    QString a1r = c.process(a1.mid(0, a1.length()));
    QString a2r = c.process(a2.mid(0, a2.length()));
    QString a3r = c.process(a3.mid(0, a3.length()));
    QString a4r = c.process(a4.mid(0, a4.length()));
    QString a5r = c.process(a5.mid(0, a5.length()));
    QString a6r = c.process(a6.mid(0, a6.length()));
    QString a7r = c.process(a7.mid(0, a7.length()));
    QString a8r = c.process(a8.mid(0, a8.length()));
    QString a9r = c.process(a9.mid(0, a9.length()));

    QString e1 =
        "<span class=\"code-literal\">123</span>+<span "
        "class=\"code-literal\">321</span>";
    QString e2 =
        "<span class=\"code-literal\">123</span>-<span "
        "class=\"code-literal\">321</span>";
    QString e3 =
        "<span class=\"code-literal\">123</span>&#47;<span "
        "class=\"code-literal\">321</span>";
    QString e4 =
        "<span class=\"code-literal\">123</span>*<span "
        "class=\"code-literal\">321</span>";
    QString e5 =
        "<span class=\"code-literal\">123</span>%<span "
        "class=\"code-literal\">321</span>";
    QString e6 = "a&lt;&lt;<span class=\"code-literal\">1</span>";
    QString e7 = "b&gt;&gt;<span class=\"code-literal\">2</span>";
    QString e8 =
        "<span class=\"code-literal\">100</span>&gt;&gt;<span "
        "class=\"code-literal\">200</span>";
    QString e9 =
        "[&#40;<span class=\"code-literal\">1</span>+<span "
        "class=\"code-literal\">2</span>-<span "
        "class=\"code-literal\">3</span>&#41;+<span "
        "class=\"code-literal\">4</span>&#47;<span "
        "class=\"code-literal\">5</span>] <span "
        "class=\"code-builtin\">array</span>[<span "
        "class=\"code-literal\">5</span>] <span "
        "class=\"code-builtin\">list</span>{<span "
        "class=\"code-literal\">3</span>}";

    QVERIFY(a1r == e1);
    QVERIFY(a2r == e2);
    QVERIFY(a3r == e3);
    QVERIFY(a4r == e4);
    QVERIFY(a5r == e5);
    QVERIFY(a6r == e6);
    QVERIFY(a7r == e7);
    QVERIFY(a8r == e8);
    QVERIFY(a9r == e9);
}

void TestNotes::testCodeToHtmlStringLiterals() {
    QString s = "\"hello\"";
    /*single char escapes */
    QString sa = "\"hell\\a\"";
    QString sb = "\"hell\\b\"";
    QString se = "\"hell\\e\"";
    QString sf = "\"hell\\f\"";
    QString sn = "\"hell\\n\"";
    QString sr = "\"hell\\r\"";
    QString st = "\"hell\\t\"";
    QString sv = "\"hell\\v\"";
    QString sslash = "\" hell\\\\ \"";
    QString squote = "\" hell \\\" \"";
    QString sq = "\"hell\\?\"";

    QString charBef = "G\"hello\"";

    CodeToHtmlConverter c(QStringLiteral("c"));
    // R = result
    QString sR = c.process(s.mid(0, s.length()));
    QString saR = c.process(sa.mid(0, sa.length()));
    QString sbR = c.process(sb.mid(0, sb.length()));
    QString seR = c.process(se.mid(0, se.length()));
    QString sfR = c.process(sf.mid(0, sf.length()));
    QString snR = c.process(sn.mid(0, sn.length()));
    QString srR = c.process(sr.mid(0, sr.length()));
    QString stR = c.process(st.mid(0, st.length()));
    QString svR = c.process(sv.mid(0, sv.length()));
    QString sslashR = c.process(sslash.mid(0, sslash.length()));
    QString sqR = c.process(sq.mid(0, sq.length()));
    QString squoteR = c.process(squote.mid(0, squote.length()));
    QString charBefR = c.process(charBef.mid(0, charBef.length()));

    // e = expected
    QString e = QStringLiteral("<span class=\"code-string\">&quot;hello&quot;</span>");
    QString esa = QStringLiteral(
        "<span class=\"code-string\">&quot;hell</span><span "
        "class=\"code-literal\">\\a</span><span "
        "class=\"code-string\">&quot;</span>");
    QString esb = QStringLiteral(
        "<span class=\"code-string\">&quot;hell</span><span "
        "class=\"code-literal\">\\b</span><span "
        "class=\"code-string\">&quot;</span>");
    QString ese = QStringLiteral(
        "<span class=\"code-string\">&quot;hell</span><span "
        "class=\"code-literal\">\\e</span><span "
        "class=\"code-string\">&quot;</span>");
    QString esf = QStringLiteral(
        "<span class=\"code-string\">&quot;hell</span><span "
        "class=\"code-literal\">\\f</span><span "
        "class=\"code-string\">&quot;</span>");
    QString esn = QStringLiteral(
        "<span class=\"code-string\">&quot;hell</span><span "
        "class=\"code-literal\">\\n</span><span "
        "class=\"code-string\">&quot;</span>");
    QString esr = QStringLiteral(
        "<span class=\"code-string\">&quot;hell</span><span "
        "class=\"code-literal\">\\r</span><span "
        "class=\"code-string\">&quot;</span>");
    QString est = QStringLiteral(
        "<span class=\"code-string\">&quot;hell</span><span "
        "class=\"code-literal\">\\t</span><span "
        "class=\"code-string\">&quot;</span>");
    QString esv = QStringLiteral(
        "<span class=\"code-string\">&quot;hell</span><span "
        "class=\"code-literal\">\\v</span><span "
        "class=\"code-string\">&quot;</span>");
    QString esslash = QStringLiteral(
        "<span class=\"code-string\">&quot; hell</span><span "
        "class=\"code-literal\">\\\\</span><span class=\"code-string\"> "
        "&quot;</span>");
    QString esq = QStringLiteral(
        "<span class=\"code-string\">&quot;hell</span><span "
        "class=\"code-literal\">\\?</span><span "
        "class=\"code-string\">&quot;</span>");
    QString esquote = QStringLiteral(
        "<span class=\"code-string\">&quot; hell </span><span "
        "class=\"code-literal\">\\&quot;</span><span class=\"code-string\"> "
        "&quot;</span>");
    QString eCharBef = QStringLiteral("G<span class=\"code-string\">&quot;hello&quot;</span>");

    QVERIFY(sR == e);
    QVERIFY(saR == esa);
    QVERIFY(sbR == esb);
    QVERIFY(seR == ese);
    QVERIFY(sfR == esf);
    QVERIFY(snR == esn);
    QVERIFY(srR == esr);
    QVERIFY(stR == est);
    QVERIFY(svR == esv);
    QVERIFY(sslashR == esslash);
    QVERIFY(sqR == esq);
    QVERIFY(squoteR == esquote);
    QVERIFY(charBefR == eCharBef);
}

void TestNotes::testOctal() {
    QString o1 = QStringLiteral("\"Waqar\\256\"");
    QString ofail1 = QStringLiteral("\"Waqar\\183\"");
    QString ofail2 = QStringLiteral("\"Waqar\\1234\"");

    QString eOctal = QStringLiteral(
        "<span class=\"code-string\">&quot;Waqar</span><span "
        "class=\"code-literal\">\\256</span><span "
        "class=\"code-string\">&quot;</span>");
    QString eOctalFail1 =
        QStringLiteral("<span class=\"code-string\">&quot;Waqar\\183&quot;</span>");
    QString eOctalFail2 = QStringLiteral(
        "<span class=\"code-string\">&quot;Waqar</span><span "
        "class=\"code-literal\">\\123</span><span "
        "class=\"code-string\">4&quot;</span>");

    CodeToHtmlConverter c(QStringLiteral("c"));

    QString octal = c.process(o1.mid(0, o1.length()));
    QString octalFail1 = c.process(ofail1.mid(0, ofail1.length()));
    QString octalFail2 = c.process(ofail2.mid(0, ofail2.length()));

    QVERIFY(octal == eOctal);
    QVERIFY(octalFail1 == eOctalFail1);
    QVERIFY(octalFail2 == eOctalFail2);
}

void TestNotes::testHex() {
    QString h1 = QStringLiteral("\"Waqar\\x1b\"");
    QString hfail = QStringLiteral("\"Waqar\\x123\"");

    CodeToHtmlConverter c(QStringLiteral("c"));

    QString hR = c.process(h1.mid(0, h1.length()));
    QString hfailR = c.process(hfail.mid(0, hfail.length()));

    QString eh = QStringLiteral(
        "<span class=\"code-string\">&quot;Waqar</span><span "
        "class=\"code-literal\">\\x1b</span><span "
        "class=\"code-string\">&quot;</span>");
    QString ehFail = QStringLiteral(
        "<span class=\"code-string\">&quot;Waqar</span><span "
        "class=\"code-literal\">\\x12</span><span "
        "class=\"code-string\">3&quot;</span>");

    QVERIFY(hR == eh);
    QVERIFY(hfailR == ehFail);
}

void TestNotes::testHTMLescape() {
    QString str = "/ & < >";
    CodeToHtmlConverter c1("");
    QString result = c1.process(str.mid(0, str.length()));
    QString expected = "&#47; &amp; &lt; &gt;";
    QVERIFY(result == expected);
}

/**
 * Test that the XML highlighter properly escapes angle brackets so that
 * XML tags in code blocks are not stripped by the QLiteHTML preview.
 * See: https://github.com/pbek/QOwnNotes/issues/3521
 */
void TestNotes::testXmlHighlighterEscaping() {
    CodeToHtmlConverter c("xml");

    // Simple XML tag: both '<' and '>' must be escaped
    {
        QString input = QStringLiteral("<tag>content</tag>");
        QString result = c.process(input);
        QVERIFY2(result.contains(QStringLiteral("&lt;")), "Opening '<' must be escaped as &lt;");
        QVERIFY2(result.contains(QStringLiteral("&gt;")), "Closing '>' must be escaped as &gt;");
        QVERIFY2(!result.contains(QRegularExpression(QStringLiteral("(?<!&[a-z]+)>(?!</span>)"))),
                 "No unescaped '>' outside of span tags");
    }

    // XML processing instruction: '?' must be preserved
    {
        QString input = QStringLiteral("<?xml version=\"1.0\"?>");
        QString result = c.process(input);
        QVERIFY2(result.contains(QStringLiteral("?")),
                 "'?' in processing instruction must not be dropped");
    }

    // Nested XML: inner tags must have escaped angle brackets
    {
        QString input = QStringLiteral("<root><child>text</child></root>");
        QString result = c.process(input);
        // Count occurrences of &lt; - should be 4 (root open, child open,
        // child close, root close)
        QCOMPARE(result.count(QStringLiteral("&lt;")), 4);
        // Count occurrences of &gt; - should be 4
        QCOMPARE(result.count(QStringLiteral("&gt;")), 4);
    }

    // Multi-line XML matching the user's bug report (issue #3521):
    // Tags like <iconReference> and <description> must be escaped
    {
        QString input = QStringLiteral(
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
            "<searchConnectorDescription "
            "xmlns=\"http://schemas.microsoft.com/windows/2009/searchConnector\">\n"
            "    <iconReference>\\\\user\\test</iconReference>\n"
            "    <description>Some description here.</description>\n"
            "</searchConnectorDescription>");
        QString result = c.process(input);
        qDebug() << "Multi-line XML highlighter output:" << result;
        // Every '<' must be escaped as &lt; (7 tags total:
        // <?xml, <searchConnector, <iconRef, </iconRef,
        // <description, </description, </searchConnector)
        QCOMPARE(result.count(QStringLiteral("&lt;")), 7);
        // Every '>' must be escaped as &gt; (7 closing brackets)
        QCOMPARE(result.count(QStringLiteral("&gt;")), 7);
        // None of the XML tag names should appear as unescaped HTML tags
        QVERIFY2(!result.contains(QStringLiteral("<iconReference>")),
                 "Raw <iconReference> tag must not appear in output");
        QVERIFY2(!result.contains(QStringLiteral("<description>")),
                 "Raw <description> tag must not appear in output");
    }

    // Full pipeline test: XML code block through note → HTML
    {
        QString md = QStringLiteral(
            "# Test\n```xml\n"
            "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
            "<searchConnectorDescription "
            "xmlns=\"http://schemas.microsoft.com/windows/2009/searchConnector\">\n"
            "    <iconReference>\\\\user\\test</iconReference>\n"
            "    <description>Some description here.</description>\n"
            "</searchConnectorDescription>\n"
            "```\n");
        Note note;
        note.setNoteText(md);
        QString html = note.toMarkdownHtml("", 980, true);
        qDebug() << "Full pipeline XML HTML:" << html;
        // The output must NOT contain raw <child> or </child> tags
        QVERIFY2(!html.contains(QStringLiteral("<iconReference>")),
                 "Raw <iconReference> tag must not appear in final HTML");
        QVERIFY2(!html.contains(QStringLiteral("</iconReference>")),
                 "Raw </iconReference> tag must not appear in final HTML");
        QVERIFY2(!html.contains(QStringLiteral("<description>")),
                 "Raw <description> tag must not appear in final HTML");
    }
}

/**
 * Test that angle-bracket content like <stdio.h> inside various code block
 * types is NOT converted to a file link in the preview HTML.
 * See: https://github.com/pbek/QOwnNotes/issues/3084
 */
void TestNotes::testAngleBracketsInCodeBlocksNotConvertedToLinks() {
    // Test backtick-fenced code block
    {
        QString md = QStringLiteral("# Test\n```c\n#include <stdio.h>\n```\n");
        Note note;
        note.setNoteText(md);
        QString html = note.toMarkdownHtml("", 980, true);
        // Should NOT contain a file link for stdio.h
        QVERIFY(!html.contains(QStringLiteral("](file://")));
        QVERIFY(!html.contains(QStringLiteral("[stdio.h]")));
        // Should contain stdio.h as text (HTML-escaped angle brackets)
        QVERIFY(html.contains(QStringLiteral("stdio.h")));
    }

    // Test tilde-fenced code block
    {
        QString md = QStringLiteral("# Test\n~~~c\n#include <stdio.h>\n~~~\n");
        Note note;
        note.setNoteText(md);
        QString html = note.toMarkdownHtml("", 980, true);
        QVERIFY(!html.contains(QStringLiteral("](file://")));
        QVERIFY(!html.contains(QStringLiteral("[stdio.h]")));
        QVERIFY(html.contains(QStringLiteral("stdio.h")));
    }

    // Test inline code
    {
        QString md = QStringLiteral("# Test\nUse `#include <stdio.h>` in C.\n");
        Note note;
        note.setNoteText(md);
        QString html = note.toMarkdownHtml("", 980, true);
        QVERIFY(!html.contains(QStringLiteral("](file://")));
        QVERIFY(!html.contains(QStringLiteral("[stdio.h]")));
        QVERIFY(html.contains(QStringLiteral("stdio.h")));
    }

    // Test 4-space indented code block
    {
        QString md = QStringLiteral("# Test\n\n    #include <stdio.h>\n\nSome text.\n");
        Note note;
        note.setNoteText(md);
        QString html = note.toMarkdownHtml("", 980, true);
        QVERIFY(!html.contains(QStringLiteral("](file://")));
        QVERIFY(!html.contains(QStringLiteral("[stdio.h]")));
        QVERIFY(html.contains(QStringLiteral("stdio.h")));
    }

    // Test tab-indented code block
    {
        QString md = QStringLiteral("# Test\n\n\t#include <stdlib.h>\n\nSome text.\n");
        Note note;
        note.setNoteText(md);
        QString html = note.toMarkdownHtml("", 980, true);
        QVERIFY(!html.contains(QStringLiteral("](file://")));
        QVERIFY(!html.contains(QStringLiteral("[stdlib.h]")));
        QVERIFY(html.contains(QStringLiteral("stdlib.h")));
    }

    // Test that angle brackets OUTSIDE code blocks still get converted
    {
        QString md = QStringLiteral("# Test\nSee <test.md> for details.\n");
        Note note;
        note.setNoteText(md);
        QString html = note.toMarkdownHtml("", 980, true);
        // Outside code blocks, <test.md> should become a link
        QVERIFY(html.contains(QStringLiteral("test.md")));
    }
}

/**
 * Test that a backtick-fenced code block nested inside a tilde-fenced code
 * block does not result in raw HTML span tags being visible in the preview.
 * See: https://github.com/pbek/QOwnNotes/issues/2671
 */
void TestNotes::testBacktickBlockInsideTildeFenceNotDoubleHighlighted() {
    // A tilde fence containing a backtick-fenced ini block
    QString md = QStringLiteral("~~~\n```ini\ntest1=test2\n```\n~~~\n");

    Note note;
    note.setNoteText(md);
    QString html = note.toMarkdownHtml("", 980, true);
    // Raw HTML span tags must NOT appear as visible text in the output.
    // Before the fix, the backtick block was highlighted first (injecting spans),
    // then the outer tilde block processor escaped those spans, causing
    // "&lt;span class=\"code-keyword\"&gt;test1&lt;/span&gt;=test2" to show up literally.
    QVERIFY(!html.contains(QStringLiteral("&lt;span")));
    QVERIFY(!html.contains(QStringLiteral("&gt;test1&lt;")));

    // The raw content should still be present (as plain text, not wrapped in spans)
    QVERIFY(html.contains(QStringLiteral("test1")));
    QVERIFY(html.contains(QStringLiteral("test2")));
}

/**
 * Test that a backtick-fenced code block nested inside a 4-space/tab indented
 * code block does not result in raw HTML span tags being visible in the preview.
 * See: https://github.com/pbek/QOwnNotes/issues/2671
 */
void TestNotes::testBacktickBlockInsideIndentedCodeNotHighlighted() {
    // A tab-indented code block containing a backtick-fenced ini block
    QString md = QStringLiteral("\t```ini\n\ttest1=test2\n\t```\n");

    Note note;
    note.setNoteText(md);
    QString html = note.toMarkdownHtml("", 980, true);

    // The entire block is a 4-space/tab indented code block, so MD4C renders
    // it as a <pre><code> block. No highlighting should be injected — the
    // backtick fences are literal content, not Markdown code fences.
    // Before the fix, highlightCode would see the ```ini, run the INI
    // highlighter, and inject <span class="code-keyword"> into the output.
    QVERIFY2(!html.contains(QStringLiteral("<span class=\"code-keyword\">")),
             "Indented code block content must not contain injected highlight spans");

    // The raw content should be present
    QVERIFY(html.contains(QStringLiteral("test1")));
    QVERIFY(html.contains(QStringLiteral("test2")));
}

void TestNotes::testPercentEncodedFileUrlUsesDecodedLocalPath() {
    const QString filePath = notesPath + QStringLiteral("/attachments/Test File.pdf");
    const QString encodedFileUrl = QUrl::fromLocalFile(filePath).toString();
    const QUrl fileUrl = UrlHandler::localFileUrlForDesktopOpen(encodedFileUrl);
    QCOMPARE(fileUrl.toLocalFile(), filePath);
}

void TestNotes::testInternalFragmentUrlDetection() {
    QVERIFY(UrlHandler::isInternalFragmentUrl(QUrl(QStringLiteral("#footnote"))));
    QVERIFY(UrlHandler::isInternalFragmentUrl(QUrl(QStringLiteral("/#footnote"))));
    QVERIFY(!UrlHandler::isInternalFragmentUrl(
        QUrl(QStringLiteral("https://www.openstreetmap.org/#map=11/48.7704/2.2079"))));
    QVERIFY(!UrlHandler::isInternalFragmentUrl(QUrl(QStringLiteral("file:///#footnote"))));
    QVERIFY(!UrlHandler::isInternalFragmentUrl(QUrl(QStringLiteral("https://example.com/"))));
}

void TestNotes::testWikiLinkSupportDisabledLeavesPlainText() {
    SettingsService().setValue(QStringLiteral("Editor/wikiLinkSupport"), false);

    Note note;
    note.setNoteText(QStringLiteral("[[Disabled Link]]"));
    const QString html = note.toMarkdownHtml(QString(), 980, true);

    QVERIFY(!html.contains(QStringLiteral("wikilink:")));
    QVERIFY(!html.contains(QStringLiteral("class=\"wikilink\"")));
    QVERIFY(html.contains(QStringLiteral("[[Disabled Link]]")));
}

void TestNotes::testResolveWikiLinkPrefersCurrentSubfolderAndFindsNestedNotes() {
    SettingsService().setValue(QStringLiteral("Editor/wikiLinkSupport"), true);

    const QString sharedName = uniqueTestName(QStringLiteral("wiki-shared"));
    const QString nestedName = uniqueTestName(QStringLiteral("wiki-nested"));

    const NoteSubFolder currentFolder =
        createTestNoteSubFolder(uniqueTestName(QStringLiteral("current")));
    const NoteSubFolder nestedFolder =
        createTestNoteSubFolder(uniqueTestName(QStringLiteral("nested")), currentFolder.getId());

    const Note rootNote = createTestNote(sharedName);
    const Note currentNote = createTestNote(sharedName, currentFolder.getId());
    const Note nestedNote = createTestNote(nestedName, nestedFolder.getId());

    const Note resolvedShared = Note::resolveWikiLink(sharedName, currentFolder.getId());
    QVERIFY(resolvedShared.isFetched());
    QCOMPARE(resolvedShared.getId(), currentNote.getId());

    const Note resolvedNested = Note::resolveWikiLink(nestedName, currentFolder.getId());
    QVERIFY(resolvedNested.isFetched());
    QCOMPARE(resolvedNested.getId(), nestedNote.getId());

    const Note resolvedQualified = Note::resolveWikiLink(
        nestedFolder.getName() + QStringLiteral("/") + nestedName, currentFolder.getId());
    QVERIFY(resolvedQualified.isFetched());
    QCOMPARE(resolvedQualified.getId(), nestedNote.getId());

    QVERIFY(rootNote.isFetched());
}

namespace {
QString textWithAliases(const QStringList &aliases) {
    return QStringLiteral("---\naliases: [%1]\n---\n\nNote text\n")
        .arg(aliases.join(QStringLiteral(", ")));
}

QStringList completionLabels(const QVector<WikiLinkCompletion> &completions) {
    QStringList labels;
    for (const WikiLinkCompletion &completion : completions) {
        labels << completion.label;
    }
    return labels;
}
}    // namespace

void TestNotes::testWikiLinkCompletions() {
    const NoteSubFolder folder = createTestNoteSubFolder(uniqueTestName(QStringLiteral("folder")));
    const QString name = uniqueTestName(QStringLiteral("Artificial Intelligence"));
    const QString id = name.section(QLatin1Char('-'), 1);
    const QString alias = QStringLiteral("AI ") + id;
    const QString secondAlias = QStringLiteral("Machine intelligence ") + id;
    createTestNote(name, folder.getId(), textWithAliases({secondAlias, alias}));

    // Names and paths are completed as before
    const QString path = folder.getName() + QLatin1Char('/') + name;
    auto completions = Note::wikiLinkCompletions(name.toUpper(), 0);
    QCOMPARE(completionLabels(completions), (QStringList{name, path}));
    QCOMPARE(completions.at(0).target, name);
    QCOMPARE(completions.at(1).target, path);
    QVERIFY(completions.at(0).alias.isEmpty());
    QCOMPARE(completionLabels(Note::wikiLinkCompletions(name, 0)), QStringList{path});

    // An alias is still suggested if it was typed in full
    for (const QString &filterText : {alias, alias.toLower()}) {
        completions = Note::wikiLinkCompletions(filterText, 0);
        QCOMPARE(completionLabels(completions), QStringList{alias + QStringLiteral(" → ") + name});
        QCOMPARE(completions.at(0).target, name);
        QCOMPARE(completions.at(0).alias, alias);
    }
    QCOMPARE(completionLabels(Note::wikiLinkCompletions(id, 0)),
             (QStringList{alias + QStringLiteral(" → ") + name, name, path,
                          secondAlias + QStringLiteral(" → ") + name}));

    // A wiki link can't address a note with a "#" in its name or with a very long name
    for (const QString &noteName : {QStringLiteral("C# basics"), QString(101, QLatin1Char('x'))}) {
        const QString noteAlias = uniqueTestName(QStringLiteral("Alias"));
        createTestNote(uniqueTestName(noteName), 0, textWithAliases({noteAlias}));
        QVERIFY(Note::wikiLinkCompletions(noteAlias, 0).isEmpty());
    }
}

void TestNotes::testWikiLinkAliasCompletionsForSharedNames() {
    SettingsService().setValue(QStringLiteral("Editor/wikiLinkSupport"), true);
    const NoteSubFolder folderA = createTestNoteSubFolder(uniqueTestName(QStringLiteral("a")));
    const NoteSubFolder folderB = createTestNoteSubFolder(uniqueTestName(QStringLiteral("b")));
    const QString name = uniqueTestName(QStringLiteral("Shared"));
    const QString alias = uniqueTestName(QStringLiteral("AI"));
    const Note noteA = createTestNote(name, folderA.getId(), textWithAliases({alias}));
    const Note noteB = createTestNote(name, folderB.getId(), textWithAliases({alias.toUpper()}));

    const QString pathA = QStringLiteral("/%1/%2").arg(folderA.getName(), name);
    const QString pathB = QStringLiteral("/%1/%2").arg(folderB.getName(), name);
    for (const int currentFolderId : {0, folderA.getId(), folderB.getId()}) {
        const auto completions = Note::wikiLinkCompletions(alias, currentFolderId);
        QCOMPARE(completionLabels(completions),
                 (QStringList{alias + QStringLiteral(" → %1/%2.md").arg(folderA.getName(), name),
                              alias.toUpper() +
                                  QStringLiteral(" → %1/%2.md").arg(folderB.getName(), name)}));
        QCOMPARE(Note::resolveWikiLink(completions.at(0).target, currentFolderId).getId(),
                 noteA.getId());
        QCOMPARE(Note::resolveWikiLink(completions.at(1).target, currentFolderId).getId(),
                 noteB.getId());
    }
    // Without a path, the link would follow the note that was modified last
    auto completions = Note::wikiLinkCompletions(alias, 0);
    QCOMPARE(completions.at(0).target, pathA);
    QCOMPARE(completions.at(1).target, pathB);
    completions = Note::wikiLinkCompletions(alias, folderA.getId());
    QCOMPARE(completions.at(0).target, name);
    QCOMPARE(completions.at(1).target, pathB);

    // Only the file name tells notes with the same title in one subfolder apart
    const QString fileName = uniqueTestName(QStringLiteral("draft"));
    const QString draftAlias = uniqueTestName(QStringLiteral("Draft"));
    Note draft = createTestNote(fileName, folderA.getId(), textWithAliases({draftAlias}));
    draft.setName(name);
    QVERIFY(draft.store());
    QCOMPARE(Note::wikiLinkCompletions(draftAlias, 0).at(0).target, fileName);
    createTestNote(fileName, folderB.getId());
    QCOMPARE(Note::wikiLinkCompletions(draftAlias, folderA.getId()).at(0).target, fileName);
    QCOMPARE(Note::wikiLinkCompletions(draftAlias, 0).at(0).target,
             QStringLiteral("/%1/%2").arg(folderA.getName(), fileName));

    // These paths can't be used, but the name leads to the note in the nested subfolder first
    for (const QString &folderName : {QStringLiteral("c#"), QStringLiteral("a%20b"),
                                      QStringLiteral("\u00A0a"), QString(100, QLatin1Char('x'))}) {
        const NoteSubFolder nested =
            createTestNoteSubFolder(uniqueTestName(folderName), folderB.getId());
        const QString planName = uniqueTestName(QStringLiteral("Plan"));
        const QString planAlias = uniqueTestName(QStringLiteral("Roadmap"));
        createTestNote(planName, folderA.getId());
        createTestNote(planName, nested.getId(), textWithAliases({planAlias}));
        QCOMPARE(Note::wikiLinkCompletions(planAlias, folderB.getId()).at(0).target, planName);

        // In the subfolder itself, the file name is enough if the title is too long
        const QString longAlias = uniqueTestName(QStringLiteral("Long"));
        Note longTitle = createTestNote(fileName, nested.getId(), textWithAliases({longAlias}));
        longTitle.setName(QString(101, QLatin1Char('x')));
        QVERIFY(longTitle.store());
        QCOMPARE(Note::wikiLinkCompletions(longAlias, nested.getId()).at(0).target, fileName);
    }
}

void TestNotes::testWikiLinkAliasCompletionsInPreview_data() {
    QTest::addColumn<QString>("title");
    QTest::addColumn<QString>("heading");
    QTest::addColumn<bool>("isUsable");

    QTest::newRow("100 bytes") << QString(100, QLatin1Char('x')) << "" << true;
    QTest::newRow("101 bytes") << QString(101, QLatin1Char('x')) << "" << false;
    QTest::newRow("102 bytes") << QString(51, QChar(0xE9)) << "" << false;
    QTest::newRow("101 bytes with heading") << QString(96, QLatin1Char('x')) << "#Uses" << false;
    QTest::newRow("percent sign at the end") << "Up 50%" << "" << true;
    QTest::newRow("percent sign before a heading") << "Up 50%" << "#Uses" << false;
    QTest::newRow("percent sign") << "100% sure" << "" << false;
    QTest::newRow("percent sign in the heading") << "AI" << "#100% sure" << true;
    QTest::newRow("ampersand") << "R&D" << "" << true;
    QTest::newRow("entity") << "R&amp;D" << "" << false;
    QTest::newRow("backslash") << "a\\b" << "" << true;
    QTest::newRow("escape") << "a\\_b" << "" << false;
    QTest::newRow("backslash at the end") << "C:\\" << "" << false;
    QTest::newRow("brackets") << "AI [draft]" << "" << false;
    QTest::newRow("pipe in code") << "`a | b`" << "" << false;
    QTest::newRow("angle brackets") << "List<T> <a@example.com>" << "" << true;
    QTest::newRow("file link") << "Using <stdio.h>" << "" << false;
}

void TestNotes::testWikiLinkAliasCompletionsInPreview() {
    QFETCH(QString, title);
    QFETCH(QString, heading);
    QFETCH(bool, isUsable);
    SettingsService().setValue(QStringLiteral("Editor/wikiLinkSupport"), true);

    // The file name is used if the preview can't link to the title
    const QString fileName = uniqueTestName(QStringLiteral("file"));
    const QString alias = uniqueTestName(QStringLiteral("Alias"));
    Note note = createTestNote(fileName, 0, textWithAliases({alias}));
    note.setName(title);
    QVERIFY(note.store());
    const auto completions = Note::wikiLinkCompletions(alias, 0, heading);
    QCOMPARE(completions.size(), 1);
    const QString target = completions.at(0).target;
    QCOMPARE(target, isUsable ? title : fileName);

    Note host;
    host.setNoteText(QStringLiteral("[[%1%2|%3]]").arg(target, heading, alias));
    const QString html = host.toMarkdownHtml(QString(), 980, true);
    QVERIFY(html.contains(QStringLiteral("<a class=\"wikilink\" href=\"wikilink:") +
                          QString::fromUtf8(QUrl::toPercentEncoding(target))));
}

void TestNotes::testWikiLinkAliasCompletionsAfterChanges() {
    const QString name = uniqueTestName(QStringLiteral("Artificial Intelligence"));
    const QString oldAlias = uniqueTestName(QStringLiteral("AI"));
    const QString newAlias = uniqueTestName(QStringLiteral("Machine intelligence"));
    Note note = createTestNote(name, 0, textWithAliases({oldAlias}));
    const QString link = QStringLiteral("[[%1|%2]]").arg(name, oldAlias);
    const Note linkingNote = createTestNote(uniqueTestName(QStringLiteral("Linking")), 0, link);
    QCOMPARE(Note::wikiLinkCompletions(oldAlias, 0).size(), 1);

    QVERIFY(note.storeNewText(textWithAliases({newAlias})));
    QVERIFY(Note::wikiLinkCompletions(oldAlias, 0).isEmpty());
    QCOMPARE(Note::wikiLinkCompletions(newAlias, 0).size(), 1);
    QCOMPARE(Note::fetch(linkingNote.getId()).getNoteText(), link);

    note.setCryptoPassword(QStringLiteral("password"));
    note.encryptNoteText();
    QVERIFY(note.store());
    QVERIFY(Note::wikiLinkCompletions(newAlias, 0).isEmpty());

    QVERIFY(note.storeNewText(textWithAliases({newAlias})));
    QCOMPARE(Note::wikiLinkCompletions(newAlias, 0).size(), 1);
    QVERIFY(note.remove());
    QVERIFY(Note::wikiLinkCompletions(newAlias, 0).isEmpty());
}

void TestNotes::testWikiLinkHtmlRenderingMarksResolvedAndBrokenLinks() {
    SettingsService().setValue(QStringLiteral("Editor/wikiLinkSupport"), true);

    const QString resolvedName = uniqueTestName(QStringLiteral("wiki-html-resolved"));
    createTestNote(resolvedName);

    Note note;
    note.setNoteText(QStringLiteral("[[%1]] and [[Missing %2]]")
                         .arg(resolvedName, uniqueTestName(QStringLiteral("wiki-html-broken"))));

    const QString html = note.toMarkdownHtml(QString(), 980, true);

    QVERIFY(html.contains(QStringLiteral("<a class=\"wikilink\"")));
    QVERIFY(html.contains(QStringLiteral("href=\"wikilink:")));
    QVERIFY(html.contains(resolvedName));
    QVERIFY(html.contains(QStringLiteral("class=\"wikilink\"")));
    QVERIFY(html.contains(QStringLiteral("class=\"wikilink broken\"")));
}

void TestNotes::testCalloutRendering_data() {
    QTest::addColumn<QString>("markdown");
    QTest::addColumn<QStringList>("expected");
    QTest::addColumn<int>("calloutCount");

    const auto start = [](const char *type, const char *title) {
        return QStringLiteral(
                   "<blockquote class=\"callout callout-%1\">\n"
                   "<p class=\"callout-title callout-title-%1\">%2</p>")
            .arg(QLatin1String(type), QLatin1String(title));
    };

    // Titles
    QTest::newRow("default title")
        << "> [!NOTE]\n> Some **text**"
        << QStringList{start("note", "Note") + "\n<p>Some <strong>text</strong></p>"} << 1;
    QTest::newRow("explicit title")
        << "> [!WARNING] Before upgrading\n> Back up first."
        << QStringList{start("warning", "Warning: Before upgrading")} << 1;
    QTest::newRow("casing and spacing")
        << "text\n>   [!tIp]\t Hint  \r\n> body" << QStringList{start("tip", "Tip: Hint")} << 1;
    QTest::newRow("title repeats the type")
        << "> [!TIP] tip\n> body" << QStringList{start("tip", "Tip")} << 1;
    QTest::newRow("header only") << "> [!NOTE]" << QStringList{start("note", "Note")} << 1;
    QTest::newRow("title is plain text")
        << "> [!NOTE] <img src=x> & **b** `c` [d](e) https://example.org <note://f>\n> body"
        << QStringList{start("note",
                             "Note: &lt;img src=x&gt; &amp; **b** `c` [d](e) https://example.org "
                             "&lt;note://f&gt;")}
        << 1;

    // Bodies
    QTest::newRow("list and blank line")
        << "> [!TIP]\n> - one\n>   - two\n>\n> last\n\nafter"
        << QStringList{start("tip", "Tip") + "\n<ul>", "<p>last</p>\n</blockquote>\n<p>after</p>"}
        << 1;
    QTest::newRow("table") << "> [!TIP]\n> | a | b |\n> | - | - |\n> | 1 | 2 |"
                           << QStringList{"<table>"} << 1;
    QTest::newRow("code block") << "> [!TIP]\n> ```\n> > [!NOTE]\n> ```"
                                << QStringList{"&gt; [!NOTE]\n"} << 1;
    QTest::newRow("nested") << "> [!TIP]\n> text\n> > [!NOTE]\n> > inner"
                            << QStringList{start("tip", "Tip"), start("note", "Note")} << 2;
    QTest::newRow("in list") << "- > [!NOTE]\n  > body" << QStringList{start("note", "Note")} << 1;
    QTest::newRow("after fenced quote")
        << "> ```\n> code\n\n> [!NOTE]\n> body" << QStringList{start("note", "Note")} << 1;

    // No callouts
    QTest::newRow("ordinary quote") << "> text" << QStringList{"<blockquote>\n<p>text</p>"} << 0;
    QTest::newRow("unsupported type")
        << "> [!DANGER] text" << QStringList{"<blockquote>\n<p>[!DANGER] text</p>"} << 0;
    QTest::newRow("foldable") << "> [!TIP]- a\n\ntext\n\n> [!TIP]+ b"
                              << QStringList{"<p>[!TIP]- a</p>", "<p>[!TIP]+ b</p>"} << 0;
    QTest::newRow("not first line")
        << "> text\n> [!NOTE]" << QStringList{"<p>text\n[!NOTE]</p>"} << 0;
    QTest::newRow("after empty quote line")
        << ">\n> [!NOTE]" << QStringList{"<blockquote>\n<p>[!NOTE]</p>"} << 0;
    QTest::newRow("not a quote") << "[!NOTE] text" << QStringList{"<p>[!NOTE] text</p>"} << 0;
    QTest::newRow("escaped") << "> \\[!NOTE]" << QStringList{"<p>[!NOTE]</p>"} << 0;
    QTest::newRow("backtick fence")
        << "```\n> [!NOTE] a & b\n```" << QStringList{"&gt; [!NOTE] a &amp; b</code>"} << 0;
    QTest::newRow("tilde fence") << "~~~\n> [!NOTE]\n~~~" << QStringList{"&gt; [!NOTE]</code>"}
                                 << 0;
    QTest::newRow("indented code")
        << "    > [!NOTE] a & b" << QStringList{"<code>&gt; [!NOTE] a &amp; b</code>"} << 0;
    QTest::newRow("quoted indented code")
        << ">     [!NOTE]" << QStringList{"<code>[!NOTE]</code>"} << 0;
    QTest::newRow("inline code") << "Use `> [!NOTE]`" << QStringList{"<code>&gt; [!NOTE]</code>"}
                                 << 0;
    QTest::newRow("multiline inline code")
        << "Use `a\n> [!NOTE] b` c" << QStringList{"Note: b` c"} << 1;
    QTest::newRow("raw html") << "<pre>\n> [!NOTE] text\n</pre>"
                              << QStringList{"<pre>\n> [!NOTE] text\n</pre>"} << 0;
}

void TestNotes::testCalloutRendering() {
    QFETCH(QString, markdown);
    QFETCH(QStringList, expected);
    QFETCH(int, calloutCount);

    Note note;
    note.setNoteText(markdown);
    for (const bool forExport : {false, true}) {
        const QString html = note.toMarkdownHtml(QString(), 980, forExport);
        const QString body = html.mid(html.indexOf(QStringLiteral("<body")));
        for (const QString &part : expected) {
            QVERIFY2(body.contains(part), qPrintable(body));
        }
        QCOMPARE(int(html.count(QStringLiteral("<blockquote class=\"callout "))), calloutCount);
        QVERIFY2(!body.contains(QStringLiteral("CALLOUT")), qPrintable(body));
        // The style is only needed for notes with callouts
        QCOMPARE(html.contains(QStringLiteral("blockquote.callout ")), calloutCount > 0);
    }
    QCOMPARE(note.getNoteText(), markdown);
}

void TestNotes::testCalloutsKeepQuoteStructure_data() {
    QTest::addColumn<QString>("markdown");
    QTest::addColumn<int>("calloutCount");

    // The unprefixed line is a lazy continuation, so there is only one blockquote
    QTest::newRow("after lazy continuation")
        << "> quoted\nlazy continuation\n> [!NOTE]\n> body" << 0;
    QTest::newRow("in lazy continuation") << "> quoted\n[!NOTE]\nlazy" << 0;
    QTest::newRow("nested after lazy continuation")
        << "> > quoted\nlazy continuation\n> > [!TIP]\n> > body" << 0;
    QTest::newRow("in nested paragraph") << "> > quoted\n> [!NOTE]\n> body" << 0;
    QTest::newRow("in list item") << "> - item\n> [!NOTE]\n> body" << 0;
    QTest::newRow("after empty quote line in list item") << "- >\n  > [!NOTE]\n  > body" << 0;
    QTest::newRow("after empty nested quote line in list item")
        << "> 1. >\n>    > [!NOTE]\n>    > body" << 0;
    QTest::newRow("outdented from empty quote in list item") << "- >\n> [!NOTE]\n> body" << 1;
    QTest::newRow("setext heading") << "> [!NOTE]\n> ---\n> body" << 0;
    QTest::newRow("before callout") << "> quoted\nlazy\n\n> [!NOTE]\n> body\nlazy" << 1;
}

void TestNotes::testCalloutsKeepQuoteStructure() {
    QFETCH(QString, markdown);
    QFETCH(int, calloutCount);

    SettingsService settings;
    const QString key = QLatin1String(Utils::Callouts::settingKey);
    const auto restoreSetting = qScopeGuard([&]() { settings.remove(key); });
    const auto render = [&](bool enabled) {
        settings.setValue(key, enabled);
        Note note;
        note.setNoteText(markdown);
        const QString html = note.toMarkdownHtml(QString(), 980);
        return html.mid(html.indexOf(QStringLiteral("<body")));
    };

    QString html = render(true);
    QCOMPARE(int(html.count(QStringLiteral("<blockquote class=\"callout "))), calloutCount);
    // Apart from the header itself the HTML is the one of ordinary blockquotes
    html.replace(QStringLiteral("<blockquote class=\"callout callout-note\">\n"
                                "<p class=\"callout-title callout-title-note\">Note</p>\n<p>"),
                 QStringLiteral("<blockquote>\n<p>[!NOTE]\n"));
    QCOMPARE(html, render(false));
}

void TestNotes::testCalloutRenderingDisabled() {
    SettingsService settings;
    const QString key = QLatin1String(Utils::Callouts::settingKey);
    const auto restoreSetting = qScopeGuard([&]() { settings.remove(key); });
    settings.remove(key);
    QVERIFY(Utils::Callouts::isRenderingEnabled());
    settings.setValue(key, false);

    const QString markdown = QStringLiteral("> [!TIP] Title\n> Some **text**\n\n> > [!NOTE]");
    Note note;
    note.setNoteText(markdown);
    for (const bool forExport : {false, true}) {
        const QString html = note.toMarkdownHtml(QString(), 980, forExport);
        QVERIFY(html.contains(QStringLiteral(
            "<blockquote>\n<p>[!TIP] Title\nSome <strong>text</strong></p>\n</blockquote>")));
        QVERIFY(html.contains(QStringLiteral("<p>[!NOTE]</p>")));
        QVERIFY(!html.contains(QStringLiteral("callout")));
    }
    QCOMPARE(note.getNoteText(), markdown);
}

void TestNotes::testCalloutStyle() {
    SettingsService settings;
    const auto *schema = Utils::Schema::schemaSettings;
    const QString currentKey = QStringLiteral("Editor/CurrentSchemaKey");
    const QVariant currentSchema = settings.value(currentKey);
    const QString lightKey = Utils::Schema::lightEditorSchemaKey();
    const QString darkKey = QStringLiteral("EditorColorSchema-callout-test");
    const QString colorKey = QStringLiteral("ForegroundColor");
    const int index = Utils::Schema::CalloutWarningPresetIndex;
    const QString customColorKey =
        lightKey + QLatin1Char('/') + Utils::Schema::textSettingsKey(colorKey, index);
    const QString customColorEnabledKey =
        lightKey + QLatin1Char('/') +
        Utils::Schema::textSettingsKey(QStringLiteral("ForegroundColorEnabled"), index);
    const auto restoreSettings = qScopeGuard([&]() {
        currentSchema.isValid() ? settings.setValue(currentKey, currentSchema)
                                : settings.remove(currentKey);
        settings.remove(customColorKey);
        settings.remove(customColorEnabledKey);
        settings.remove(darkKey);
    });
    const auto style = [](const char *color, bool forExport = false) {
        Note note;
        note.setNoteText(QStringLiteral("> [!WARNING]\n> text"));
        return note.toMarkdownHtml(QString(), 980, forExport)
            .contains(QStringLiteral("blockquote.callout-warning { border-left-color: %1; }"
                                     ".callout-title-warning { color: %1; }")
                          .arg(QLatin1String(color)));
    };

    settings.setValue(darkKey + QStringLiteral("/BackgroundColorEnabled_-1"), true);
    settings.setValue(darkKey + QStringLiteral("/BackgroundColor_-1"), QColor(32, 32, 32));
    settings.setValue(currentKey, darkKey);
    QVERIFY(schema->currentSchemaIsDark());
    QVERIFY(style("#e8b04a"));
    // Exports are always light
    QVERIFY(style("#8a5300", true));

    settings.setValue(currentKey, lightKey);
    QVERIFY(!schema->currentSchemaIsDark());
    QVERIFY(style("#8a5300"));

    settings.setValue(customColorKey, QColor(QStringLiteral("#123456")));
    settings.setValue(customColorEnabledKey, true);
    QVERIFY(style("#123456"));
    QVERIFY(style("#123456", true));
}

void TestNotes::testNoteEmbedRendering() {
    SettingsService settings;
    settings.setValue(QStringLiteral("Editor/wikiLinkSupport"), true);
    const auto name = uniqueTestName(QStringLiteral("Project & review"));
    Note source = createTestNote(
        name, 0,
        QStringLiteral("---\nprivate: hidden-front-matter\n---\n# %1\n\nBefore section.\n\n"
                       "## Next *steps* ##\n\n- Embedded task\n\n### Details\n\nChild content.\n\n"
                       "```markdown\n## Not a heading\n```\n\nOther section\n-------------\n\n"
                       "After section.")
            .arg(name));
    const auto cleanup = qScopeGuard([&] { source.remove(); });
    QVERIFY(source.wikiEmbedHeadings().contains(QStringLiteral("Next steps")));
    QVERIFY(!source.wikiEmbedHeadings().contains(QStringLiteral("Not a heading")));

    Note host;
    const QString embed = QStringLiteral("![[%1#Next steps]]").arg(name);
    host.setNoteText(QStringLiteral("Host intro\n%1\nHost outro").arg(embed));
    const QString html = host.toMarkdownHtml(notesPath);
    QVERIFY(html.contains(QStringLiteral("<blockquote class=\"note-embed\">")));
    QVERIFY(html.contains(QStringLiteral("<h2>Next <em>steps</em></h2>")));
    QVERIFY(html.contains(QStringLiteral("<h3>Details</h3>")));
    QVERIFY(html.contains(QStringLiteral("Embedded task")));
    QVERIFY(html.contains(QStringLiteral("#Next%20steps")));
    QVERIFY(html.contains(QStringLiteral("<p>Host intro</p>")));
    QVERIFY(html.contains(QStringLiteral("<p>Host outro</p>")));
    QVERIFY(!html.contains(QStringLiteral("Before section.")));
    QVERIFY(!html.contains(QStringLiteral("After section.")));
    QCOMPARE(host.getNoteText(), QStringLiteral("Host intro\n%1\nHost outro").arg(embed));

    host.setNoteText(QStringLiteral("![[%1]]").arg(name));
    const QString wholeNote = host.toMarkdownHtml(notesPath);
    QVERIFY(wholeNote.contains(QStringLiteral("Before section.")));
    QVERIFY(wholeNote.contains(QStringLiteral("After section.")));
    QVERIFY(!wholeNote.contains(QStringLiteral("hidden-front-matter")));

    host.setNoteText(QStringLiteral("`%1`\n\n```\n%1\n```\n\n    %1\n\n\\%1\n\n"
                                    "<!--\n%1\n-->\n\n[[%2#Next steps]]")
                         .arg(embed, name));
    const QString literal = host.toMarkdownHtml(notesPath);
    QVERIFY(!literal.contains(QStringLiteral("class=\"note-embed\"")));
    QVERIFY(!literal.contains(QStringLiteral("QONEMBEDMARKER")));
    QVERIFY(literal.contains(QStringLiteral("wikilink:")));
}

void TestNotes::testNoteLinkPreview() {
    SettingsService settings;
    const auto wikiKey = QStringLiteral("Editor/wikiLinkSupport");
    const auto previousWikiSetting = settings.value(wikiKey);
    const auto restore = qScopeGuard([&] {
        if (previousWikiSetting.isValid()) {
            settings.setValue(wikiKey, previousWikiSetting);
        } else {
            settings.remove(wikiKey);
        }
    });
    settings.setValue(wikiKey, true);

    const auto name = uniqueTestName(QStringLiteral("Project plan"));
    const auto folder = createTestNoteSubFolder(uniqueTestName(QStringLiteral("Hover Folder")));
    const Note source =
        createTestNote(uniqueTestName(QStringLiteral("Hover source")), folder.getId());
    const Note duplicate = createTestNote(name);
    const Note target = createTestNote(
        name, folder.getId(),
        QStringLiteral("---\nprivate: hidden metadata\n---\n# %1\n\nBefore the section.\n\n"
                       "```md\n## False heading\n```\n\n## Next *steps* ##\n\n"
                       "**Start here.** ![Image label](https://example.com/img.png)\n\n"
                       "![[%1]]\n\nLater section\n-------------\n\nNot in this section.")
            .arg(name));

    const auto path = Note::urlEncodeNoteUrl(target.getFileName());
    const auto markdown =
        UrlHandler::resolveNoteLink(path + QStringLiteral("#Next%20steps"), source);
    QCOMPARE(markdown.note.getId(), target.getId());
    QCOMPARE(markdown.heading, QStringLiteral("Next steps"));
    const auto root = UrlHandler::resolveNoteLink(QStringLiteral("../") + path, source);
    QCOMPARE(root.note.getId(), duplicate.getId());

    const auto wiki =
        UrlHandler::resolveNoteLink(QStringLiteral("wikilink:%1%23Next%20steps%7CRead%20more")
                                        .arg(Note::urlEncodeNoteUrl(name)),
                                    source);
    QCOMPARE(wiki.note.getId(), target.getId());
    QCOMPARE(wiki.heading, markdown.heading);

    // Model the active editor with a non-default heading color.
    class EditorHighlighter : public MarkdownHighlighter {
       public:
        using MarkdownHighlighter::_formats;
        using MarkdownHighlighter::_highlightingRules;
        using MarkdownHighlighter::MarkdownHighlighter;
    };
    const auto formats = EditorHighlighter::_formats;
    const auto rules = EditorHighlighter::_highlightingRules;
    const auto restoreHighlighting = qScopeGuard([&] {
        EditorHighlighter::_formats = formats;
        EditorHighlighter::_highlightingRules = rules;
    });
    QTextDocument editorDocument;
    editorDocument.setPlainText(QStringLiteral("# Editor heading"));
    EditorHighlighter editorHighlighter(&editorDocument);
    auto headingFormat = EditorHighlighter::_formats.value(MarkdownHighlighter::H1);
    const QColor headingColor(QStringLiteral("#e69b55"));
    headingFormat.setForeground(headingColor);
    MarkdownHighlighter::setTextFormat(MarkdownHighlighter::H1, headingFormat);
    const auto editorHeadingColor = [&] {
        editorHighlighter.rehighlight();
        for (const auto &range : editorDocument.firstBlock().layout()->formats()) {
            if (range.start <= 2 && range.start + range.length > 2) {
                return range.format.foreground().color();
            }
        }
        return QColor();
    };
    QCOMPARE(editorHeadingColor(), headingColor);

    const auto section = wiki.previewHtml();
    QCOMPARE(section, markdown.previewHtml());
    QCOMPARE(editorHeadingColor(), headingColor);
    QVERIFY(section.contains(QStringLiteral("<h2>Next <em>steps</em></h2>")));
    QVERIFY(section.contains(QStringLiteral("<strong>Start here.</strong>")));
    QVERIFY(section.contains(QStringLiteral("Image label")));
    QVERIFY(!section.contains(QStringLiteral("example.com")));
    QVERIFY(!section.contains(QStringLiteral("note-embed")));
    QVERIFY(!section.contains(QStringLiteral("Before the section.")));
    QVERIFY(!section.contains(QStringLiteral("Not in this section.")));

    const auto whole = UrlHandler::resolveNoteLink(path, source).previewHtml();
    QVERIFY(whole.contains(QStringLiteral("Before the section.")));
    QVERIFY(!whole.contains(QStringLiteral("hidden metadata")));
    QVERIFY(UrlHandler::resolveNoteLink(path + QStringLiteral("#missing"), source)
                .previewHtml()
                .isEmpty());
    QVERIFY(UrlHandler::resolveNoteLink(path + QStringLiteral("#False%20heading"), source)
                .previewHtml()
                .isEmpty());
    QVERIFY(UrlHandler::resolveNoteLink(QStringLiteral("not-indexed.md"), source)
                .previewHtml()
                .isEmpty());
    QVERIFY(UrlHandler::resolveNoteLink(QStringLiteral("https://example.com/Note.md"), source)
                .previewHtml()
                .isEmpty());
    const auto attachmentFolder =
        createTestNoteSubFolder(QStringLiteral("attachments"), folder.getId());
    const Note attachment = createTestNote(QStringLiteral("Attachment"), attachmentFolder.getId());
    QVERIFY(UrlHandler::resolveNoteLink(QStringLiteral("attachments/") + attachment.getFileName(),
                                        source)
                .previewHtml()
                .isEmpty());

    Note locked = createTestNote(uniqueTestName(QStringLiteral("Locked hover target")));
    locked.setCryptoPassword(QStringLiteral("password"));
    QVERIFY(!locked.encryptNoteText().isEmpty());
    const auto encrypted =
        UrlHandler::resolveNoteLink(Note::urlEncodeNoteUrl(locked.getFileName()), duplicate);
    QVERIFY(encrypted.note.hasEncryptedNoteText());
    QVERIFY(encrypted.previewHtml().isEmpty());

    settings.setValue(wikiKey, false);
    QVERIFY(
        !UrlHandler::resolveNoteLink(QStringLiteral("wikilink:") + name, source).note.isFetched());
}

void TestNotes::testNoteLinkPreviewCancellation() {
    QWidget viewport;
    viewport.setMouseTracking(true);
    NoteLinkPreview preview(&viewport);
    preview.setEnabled(true, false);
    const Note source;
    QString link = QStringLiteral("target.md");
    preview.watch(
        &viewport, [&link](const QPoint &) { return link; },
        [&source]() -> const Note & { return source; });
    const auto *delay = preview.findChild<QTimer *>();
    QVERIFY(delay != nullptr);
    QVERIFY(!delay->isActive());
    const auto hover = [&] {
        QMouseEvent move(QEvent::MouseMove, QPointF(10, 10), QPointF(10, 10), Qt::NoButton,
                         Qt::NoButton, Qt::ControlModifier);
        QCoreApplication::sendEvent(&viewport, &move);
    };

    hover();
    QVERIFY(delay->isActive());
    const auto id = delay->timerId();
    hover();
    QCOMPARE(delay->timerId(), id);

    QTest::keyClick(&viewport, Qt::Key_Escape);
    QVERIFY(!delay->isActive());
    hover();
    QVERIFY(!delay->isActive());

    link = QStringLiteral("other.md");
    hover();
    QVERIFY(delay->isActive());
    QTest::keyRelease(&viewport, Qt::Key_Control);
    QVERIFY(!delay->isActive());
    hover();
    QVERIFY(delay->isActive());
    QEvent leave(QEvent::Leave);
    QCoreApplication::sendEvent(&viewport, &leave);
    QVERIFY(!delay->isActive());
    hover();
    QVERIFY(delay->isActive());
    preview.cancel();
    QVERIFY(!delay->isActive());
}

void TestNotes::testNoteEmbedAndWikiLinkSettingsAreIndependent() {
    SettingsService settings;
    const auto wikiKey = QStringLiteral("Editor/wikiLinkSupport");
    const auto embedKey = QStringLiteral("Editor/noteEmbedSupport");
    const auto previousWikiSetting = settings.value(wikiKey);
    const auto restoreSettings = qScopeGuard([&] {
        if (previousWikiSetting.isValid()) {
            settings.setValue(wikiKey, previousWikiSetting);
        } else {
            settings.remove(wikiKey);
        }
        settings.remove(embedKey);
    });
    settings.remove(wikiKey);
    QVERIFY(!Note::isWikiLinkSupportEnabled());
    QVERIFY(Note::isNoteEmbedSupportEnabled());

    const auto name = uniqueTestName(QStringLiteral("Embed & wikilink"));
    Note source = createTestNote(
        name, 0,
        QStringLiteral("# %1\n\n## Details\n\nEmbedded body.\n\n[[%1|Source link]]").arg(name));
    Note host = createTestNote(uniqueTestName(QStringLiteral("Embed settings host")));
    const auto cleanup = qScopeGuard([&] {
        host.remove();
        source.remove();
    });
    const auto embed = QStringLiteral("![[%1#Details]]").arg(name);
    host.setNoteText(QStringLiteral("[[%1|Host link]]\n\n%2").arg(name, embed));
    const auto embedMatch = Note::matchNoteEmbedLine(QStringLiteral("  ") + embed);
    QVERIFY(embedMatch.hasMatch());
    QCOMPARE(embedMatch.captured(1), QStringLiteral("!"));
    QCOMPARE(embedMatch.captured(2), name + QStringLiteral("#Details"));
    QVERIFY(!Note::matchNoteEmbedLine(QStringLiteral("\\") + embed).hasMatch());
    QVERIFY(
        !Note::matchNoteEmbedLine(QStringLiteral("`") + embed + QStringLiteral("`")).hasMatch());
    QVERIFY(!Note::matchNoteEmbedLine(QStringLiteral("Inline ") + embed).hasMatch());

    QString html = host.toMarkdownHtml(notesPath);
    QVERIFY(html.contains(QStringLiteral("Embedded body.")));
    QVERIFY(host.previewHasNoteEmbeds());
    QVERIFY(html.contains(QStringLiteral("|Host link]]")));
    QVERIFY(html.contains(QStringLiteral("|Source link]]")));
    QVERIFY(!html.contains(QStringLiteral("class=\"wikilink")));
    QVERIFY(!Note::resolveWikiLink(name, 0).isFetched());
    QCOMPARE(Note::resolveNoteEmbed(embedMatch.captured(2), 0).getId(), source.getId());
    QCOMPARE(source.wikiEmbedTarget(host), name);

    settings.setValue(wikiKey, true);
    html = host.toMarkdownHtml(notesPath);
    QVERIFY(html.contains(QStringLiteral("Embedded body.")));
    QVERIFY(html.contains(QStringLiteral("href=\"wikilink:")));

    settings.setValue(embedKey, false);
    QVERIFY(!Note::resolveNoteEmbed(embedMatch.captured(2), 0).isFetched());
    html = host.toMarkdownHtml(notesPath);
    QVERIFY(!html.contains(QStringLiteral("Embedded body.")));
    QVERIFY(!host.previewHasNoteEmbeds());
    QVERIFY(html.contains(QStringLiteral("href=\"wikilink:")));

    settings.setValue(wikiKey, false);
    html = host.toMarkdownHtml(notesPath);
    QVERIFY(!html.contains(QStringLiteral("Embedded body.")));
    QVERIFY(!html.contains(QStringLiteral("href=\"wikilink:")));
    QVERIFY(html.contains(embed.toHtmlEscaped()));

    settings.setValue(embedKey, true);
    host.setNoteText(QStringLiteral("%1\n\n[%2#Details]: https://example.com/").arg(embed, name));
    QVERIFY(host.toMarkdownHtml(notesPath).contains(QStringLiteral("Embedded body.")));

    host.setNoteText(QStringLiteral("<p>\n%1\n</p>\n\n```\n%1\n```\n\n    %1\n\n"
                                    "`%1`\n\n\\%1\n\n<!--\n%1\n-->")
                         .arg(embed));
    html = host.toMarkdownHtml(notesPath);
    QVERIFY(!html.contains(QStringLiteral("class=\"note-embed")));
    QVERIFY(!html.contains(QStringLiteral("ONEMBEDMARKER")));
    QVERIFY(html.contains(embed.toHtmlEscaped()));
}

void TestNotes::testNoteEmbedRefreshAndErrors() {
    SettingsService().setValue(QStringLiteral("Editor/wikiLinkSupport"), false);
    const auto targetName = uniqueTestName(QStringLiteral("Embed target"));
    const auto childName = uniqueTestName(QStringLiteral("Embed child"));
    Note host = createTestNote(uniqueTestName(QStringLiteral("Embed host")));
    const auto cleanupHost = qScopeGuard([&] { host.remove(); });
    host.setNoteText(
        QStringLiteral("![[%1]]\n\n![[%1#Missing heading]]\n\nStill visible.").arg(targetName));
    QString html = host.toMarkdownHtml(notesPath);
    QVERIFY(html.contains(QStringLiteral("Embedded note not found")));

    Note target =
        createTestNote(targetName, 0, QStringLiteral("# %1\n\n![[%2]]").arg(targetName, childName));
    Note child = createTestNote(
        childName, 0, QStringLiteral("# %1\n\nVersion one.\n\n![[%2]]").arg(childName, targetName));
    const auto cleanupSources = qScopeGuard([&] {
        target.remove();
        child.remove();
    });
    html = host.toMarkdownHtml(notesPath);
    QVERIFY(html.contains(QStringLiteral("Version one.")));
    QVERIFY(html.contains(QStringLiteral("Circular note embed")));
    QVERIFY(html.contains(QStringLiteral("Embedded heading not found")));
    QVERIFY(html.contains(QStringLiteral("Still visible.")));

    child.setNoteText(QStringLiteral("# %1\n\nVersion two.").arg(childName));
    QVERIFY(child.store());
    html = host.toMarkdownHtml(notesPath);
    QVERIFY(html.contains(QStringLiteral("Version two.")));
    QVERIFY(!html.contains(QStringLiteral("Version one.")));
    QVERIFY(!html.contains(QStringLiteral("Circular note embed")));
    child.setCryptoPassword(QStringLiteral("password"));
    child.encryptNoteText();
    QVERIFY(child.store());
    html = host.toMarkdownHtml(notesPath);
    QVERIFY(html.contains(QStringLiteral("Encrypted notes cannot be embedded")));
    QVERIFY(!html.contains(QStringLiteral("Version two.")));
}

void TestNotes::testNoteEmbedSourceContext() {
    SettingsService().setValue(QStringLiteral("Editor/wikiLinkSupport"), true);
    const auto folder = createTestNoteSubFolder(uniqueTestName(QStringLiteral("Embed folder")));
    const auto projectName = uniqueTestName(QStringLiteral("Project"));
    Note projectInRoot = createTestNote(projectName);
    Note projectInFolder = createTestNote(
        projectName, folder.getId(),
        QStringLiteral("# %1\n\n[Spec][reference]\n\n![Diagram](media/diagram.png \"caption\")\n\n"
                       "[reference]: spec.pdf\n\n[[%1#Details]]\n\n## Details\n\n- [ ] Read only.")
            .arg(projectName));
    const auto cleanup = qScopeGuard([&] {
        projectInRoot.remove();
        projectInFolder.remove();
    });
    const auto local = QStringLiteral("/") + folder.getName() + QStringLiteral("/") + projectName;
    QCOMPARE(projectInFolder.wikiEmbedTarget(projectInRoot), local);
    QCOMPARE(projectInRoot.wikiEmbedTarget(projectInFolder), QStringLiteral("/") + projectName);

    projectInRoot.setNoteText(QStringLiteral("![[%1]]").arg(local));
    const QString html = projectInRoot.toMarkdownHtml(notesPath);
    const QString base = QUrl::fromLocalFile(projectInFolder.fullNoteFilePath())
                             .adjusted(QUrl::RemoveFilename)
                             .toString(QUrl::FullyEncoded);
    QVERIFY(html.contains(base + QStringLiteral("spec.pdf")));
    QVERIFY(html.contains(base + QStringLiteral("media/diagram.png")));
    QVERIFY(html.contains(
        base + QString::fromUtf8(QUrl::toPercentEncoding(projectInFolder.getFileName())) +
        QStringLiteral("#Details")));
    QVERIFY(html.contains(QStringLiteral("&#9744;")));
    QVERIFY(!html.contains(QStringLiteral("checkbox://")));
}

void TestNotes::testQualifiedWikiLinksAreUpdatedOnSubfolderRename() {
    SettingsService().setValue(QStringLiteral("Editor/wikiLinkSupport"), true);

    const NoteSubFolder parentFolder =
        createTestNoteSubFolder(uniqueTestName(QStringLiteral("issue-3512-parent")));
    NoteSubFolder childFolder = createTestNoteSubFolder(
        uniqueTestName(QStringLiteral("issue-3512-child")), parentFolder.getId());
    const QString oldChildName = childFolder.getName();

    const QString targetName = uniqueTestName(QStringLiteral("issue-3512-target"));
    createTestNote(targetName, childFolder.getId());

    const QString sourceName = uniqueTestName(QStringLiteral("issue-3512-source"));
    const QString originalText =
        QStringLiteral("See [[%1/%2/%3]]").arg(parentFolder.getName(), oldChildName, targetName);
    const Note sourceNote = createTestNote(sourceName, 0, originalText);

    const QString newChildName = uniqueTestName(QStringLiteral("issue-3512-renamed"));
    QVERIFY(childFolder.rename(newChildName));

    const Note updatedSource = Note::fetch(sourceNote.getId());
    QVERIFY(updatedSource.isFetched());
    QVERIFY(updatedSource.getNoteText().contains(
        QStringLiteral("[[%1/%2/%3]]").arg(parentFolder.getName(), newChildName, targetName)));
    QVERIFY(!updatedSource.getNoteText().contains(
        QStringLiteral("[[%1/%2/%3]]").arg(parentFolder.getName(), oldChildName, targetName)));
}

void TestNotes::testWikiLinksShowInNoteRelations() {
    SettingsService().setValue(QStringLiteral("Editor/wikiLinkSupport"), true);

    const QString targetName = uniqueTestName(QStringLiteral("relations-target"));
    const Note targetNote = createTestNote(targetName);
    const QString excludedTargetName = uniqueTestName(QStringLiteral("relations-excluded"));
    createTestNote(excludedTargetName);
    Note sourceNote =
        createTestNote(uniqueTestName(QStringLiteral("relations-source")), 0,
                       QStringLiteral("See [[%1]] and [[%1#Heading|alias]] and [[%2]]")
                           .arg(targetName, excludedTargetName));

    const QHash<Note, QSet<LinkHit>> linkedNotes = sourceNote.findLinkedNotes({targetNote});

    QCOMPARE(linkedNotes.size(), 1);
    QVERIFY(linkedNotes.contains(targetNote));
    QCOMPARE(linkedNotes.value(targetNote).size(), 2);
}

void TestNotes::testWikiLinkBacklinksShowInBacklinkPanel() {
    SettingsService().setValue(QStringLiteral("Editor/wikiLinkSupport"), true);

    // Create a target note that will be linked to
    const QString targetName = uniqueTestName(QStringLiteral("backlink-target"));
    Note targetNote = createTestNote(targetName);

    // Create source notes that link to the target via wiki links in various forms
    const QString srcExactName = uniqueTestName(QStringLiteral("backlink-src-exact"));
    Note srcExact = createTestNote(
        srcExactName, 0,
        QStringLiteral("# %1\nSee [[%2]] for details.").arg(srcExactName, targetName));

    const QString srcAliasName = uniqueTestName(QStringLiteral("backlink-src-alias"));
    Note srcAlias = createTestNote(
        srcAliasName, 0,
        QStringLiteral("# %1\nSee [[%2|my alias]] for details.").arg(srcAliasName, targetName));

    const QString srcHeadingName = uniqueTestName(QStringLiteral("backlink-src-heading"));
    Note srcHeading = createTestNote(
        srcHeadingName, 0,
        QStringLiteral("# %1\nSee [[%2#Section]] for details.").arg(srcHeadingName, targetName));

    const QString srcHeadingAliasName =
        uniqueTestName(QStringLiteral("backlink-src-heading-alias"));
    Note srcHeadingAlias =
        createTestNote(srcHeadingAliasName, 0,
                       QStringLiteral("# %1\nSee [[%2#Section|label]] for details.")
                           .arg(srcHeadingAliasName, targetName));

    // Create a note that does NOT link to the target (negative control)
    const QString unrelatedName = uniqueTestName(QStringLiteral("backlink-unrelated"));
    createTestNote(unrelatedName);

    // Find backlinks for the target note
    const QVector<int> backlinkIds = targetNote.findBacklinkedNoteIds();

    // Verify all source notes are found as backlinks
    QVERIFY2(backlinkIds.contains(srcExact.getId()),
             "Exact wiki link [[NoteName]] should appear as backlink");
    QVERIFY2(backlinkIds.contains(srcAlias.getId()),
             "Alias wiki link [[NoteName|alias]] should appear as backlink");
    QVERIFY2(backlinkIds.contains(srcHeading.getId()),
             "Heading wiki link [[NoteName#Heading]] should appear as backlink");
    QVERIFY2(backlinkIds.contains(srcHeadingAlias.getId()),
             "Heading+alias wiki link [[NoteName#H|alias]] should appear as backlink");

    // Verify the reverse link notes hash contains the wiki link text
    const QHash<Note, QSet<LinkHit>> reverseLinks = targetNote.findReverseLinkNotes();
    QVERIFY(!reverseLinks.isEmpty());

    // Check that each source note appears in the reverse links
    bool foundExact = false, foundAlias = false, foundHeading = false, foundHeadingAlias = false;
    for (auto it = reverseLinks.constBegin(); it != reverseLinks.constEnd(); ++it) {
        if (it.key().getId() == srcExact.getId()) foundExact = true;
        if (it.key().getId() == srcAlias.getId()) foundAlias = true;
        if (it.key().getId() == srcHeading.getId()) foundHeading = true;
        if (it.key().getId() == srcHeadingAlias.getId()) foundHeadingAlias = true;
    }

    QVERIFY2(foundExact, "findReverseLinkNotes should include exact wiki link source");
    QVERIFY2(foundAlias, "findReverseLinkNotes should include alias wiki link source");
    QVERIFY2(foundHeading, "findReverseLinkNotes should include heading wiki link source");
    QVERIFY2(foundHeadingAlias,
             "findReverseLinkNotes should include heading+alias wiki link source");
}

void TestNotes::testMarkdownLinkTitleUpdatedOnNoteRename() {
    SettingsService settings;
    settings.setValue(QStringLiteral("MessageBoxOverride/note-replace-links"),
                      static_cast<int>(QMessageBox::Yes));

    const QString oldTargetName = uniqueTestName(QStringLiteral("issue-705 old title"));
    Note targetNote = createTestNote(oldTargetName);

    const QString sourceName = uniqueTestName(QStringLiteral("issue-705-source"));
    Note sourceNote = createTestNote(sourceName);
    const QString oldTarget = sourceNote.getFilePathRelativeToNote(targetNote);
    const QString sourceText = QStringLiteral(
                                   "[%1](%2)\n[%1 - Details](%2#Details)\n"
                                   "[custom label](%2)\n<%2>\n")
                                   .arg(oldTargetName, oldTarget);
    QVERIFY(sourceNote.storeNewText(sourceText));

    const QString newTargetName = uniqueTestName(QStringLiteral("issue-705 new title"));
    targetNote.setNoteText(QStringLiteral("# ") + newTargetName + QStringLiteral("\n"));

    bool currentNoteTextChanged = false;
    QVERIFY(targetNote.storeNoteTextFileToDisk(currentNoteTextChanged));

    const Note renamedTargetNote = Note::fetch(targetNote.getId());
    const Note updatedSourceNote = Note::fetch(sourceNote.getId());
    QVERIFY(renamedTargetNote.isFetched());
    QVERIFY(updatedSourceNote.isFetched());

    const QString newTarget =
        Note::urlEncodeNoteUrl(updatedSourceNote.getFilePathRelativeToNote(renamedTargetNote));
    const QString updatedText = updatedSourceNote.getNoteText();

    QVERIFY(updatedText.contains(QStringLiteral("[%1](%2)").arg(newTargetName, newTarget)));
    QVERIFY(updatedText.contains(
        QStringLiteral("[%1 - Details](%2#Details)").arg(oldTargetName, newTarget)));
    QVERIFY(updatedText.contains(QStringLiteral("[custom label](%1)").arg(newTarget)));
    QVERIFY(updatedText.contains(QStringLiteral("<%1>").arg(newTarget)));
}

void TestNotes::testBookmarkSuggestionsPrefixSubstringAndExact() {
    QVector<Bookmark> bookmarks = {
        Bookmark(QStringLiteral("https://example.com/home"), QStringLiteral("Homepage")),
        Bookmark(QStringLiteral("https://example.com/about-home"), QStringLiteral("About")),
        Bookmark(QStringLiteral("https://foo.bar"), QStringLiteral("Some Home Link"))};

    const QStringList suggestions =
        Bookmark::suggestionStrings(bookmarks, QStringLiteral("home"), 10);
    QVERIFY(!suggestions.isEmpty());
    QCOMPARE(suggestions.at(0), QStringLiteral("Homepage"));
    QVERIFY(suggestions.contains(QStringLiteral("Some Home Link")) ||
            suggestions.contains(QStringLiteral("https://example.com/home")));
}

void TestNotes::testBookmarkSuggestionsDeduplication() {
    QVector<Bookmark> bookmarks = {
        Bookmark(QStringLiteral("https://example.com/home"), QStringLiteral("Homepage")),
        Bookmark(QStringLiteral("https://example.com/home"), QStringLiteral("Homepage")),
        Bookmark(QStringLiteral("https://EXAMPLE.com/home"), QStringLiteral("homepage"))};

    const QStringList suggestions =
        Bookmark::suggestionStrings(bookmarks, QStringLiteral("home"), 10);
    int homepageCount = 0;
    int urlCount = 0;

    for (const QString &value : suggestions) {
        if (value.compare(QStringLiteral("Homepage"), Qt::CaseInsensitive) == 0) {
            homepageCount++;
        }
        if (value.compare(QStringLiteral("https://example.com/home"), Qt::CaseInsensitive) == 0) {
            urlCount++;
        }
    }

    QVERIFY(homepageCount <= 1);
    QVERIFY(urlCount <= 1);
}

void TestNotes::testBookmarkSuggestionsMultiTokenAndOrderIndependent() {
    QVector<Bookmark> bookmarks = {Bookmark(QStringLiteral("https://example.com/qownnotes-launch"),
                                            QStringLiteral("QOwnNotes launch guide")),
                                   Bookmark(QStringLiteral("https://example.com/launch-only"),
                                            QStringLiteral("Launch helper")),
                                   Bookmark(QStringLiteral("https://example.com/qownnotes-only"),
                                            QStringLiteral("QOwnNotes docs"))};

    const QStringList suggestionsForward =
        Bookmark::suggestionStrings(bookmarks, QStringLiteral("qow launch"), 10);
    QVERIFY(suggestionsForward.contains(QStringLiteral("QOwnNotes launch guide")) ||
            suggestionsForward.contains(QStringLiteral("https://example.com/qownnotes-launch")));

    const QStringList suggestionsReverse =
        Bookmark::suggestionStrings(bookmarks, QStringLiteral("launch qow"), 10);
    QVERIFY(suggestionsReverse.contains(QStringLiteral("QOwnNotes launch guide")) ||
            suggestionsReverse.contains(QStringLiteral("https://example.com/qownnotes-launch")));

    QVERIFY(!suggestionsForward.contains(QStringLiteral("Launch helper")));
    QVERIFY(!suggestionsForward.contains(QStringLiteral("QOwnNotes docs")));
}

void TestNotes::testBookmarkSuggestionsKeepNameUrlPairing() {
    QVector<Bookmark> bookmarks = {
        Bookmark(QStringLiteral("https://github.com/digital-blueprint/cabinet-app"),
                 QStringLiteral("Cabinet Frontend UI Wireframe")),
        Bookmark(QStringLiteral("https://github.com/digital-blueprint/relay-cabinet-bundle"),
                 QStringLiteral("System Architecture Diagram for the Cabinet Bundle"))};

    const QStringList suggestions =
        Bookmark::suggestionStrings(bookmarks, QStringLiteral("cabi"), 20);

    const int cabinetNameIndex =
        suggestions.indexOf(QStringLiteral("Cabinet Frontend UI Wireframe"));
    const int cabinetUrlIndex =
        suggestions.indexOf(QStringLiteral("https://github.com/digital-blueprint/cabinet-app"));
    QVERIFY(cabinetNameIndex >= 0);
    QVERIFY(cabinetUrlIndex > cabinetNameIndex);

    const int bundleNameIndex =
        suggestions.indexOf(QStringLiteral("System Architecture Diagram for the Cabinet Bundle"));
    const int bundleUrlIndex = suggestions.indexOf(
        QStringLiteral("https://github.com/digital-blueprint/relay-cabinet-bundle"));
    QVERIFY(bundleNameIndex >= 0);
    QVERIFY(bundleUrlIndex > bundleNameIndex);
}

void TestNotes::testBookmarkSuggestionsIncludeMarkdownMetadata() {
    const QString bookmarkText = QStringLiteral(
        "* [TU Zeiterfassung Stundenaufzeichnung / Urlaub / Krankenstanderfassung / "
        "Homeoffice / Gehalt / Lohnzettel](https://sap.tugraz.at/) #tu time "
        "(IIIB, Gehaltsstufe: 01) Bestellservice");
    const QVector<Bookmark> bookmarks = Bookmark::parseBookmarks(bookmarkText, true);
    QVERIFY(!bookmarks.isEmpty());

    const QStringList urlaubSuggestions =
        Bookmark::suggestionStrings(bookmarks, QStringLiteral("Urlaub"), 10);
    QVERIFY(urlaubSuggestions.contains(
        QStringLiteral("TU Zeiterfassung Stundenaufzeichnung / Urlaub / Krankenstanderfassung / "
                       "Homeoffice / Gehalt / Lohnzettel")));

    const QStringList gehaltsstufeSuggestions =
        Bookmark::suggestionStrings(bookmarks, QStringLiteral("Gehaltsstufe"), 10);
    QVERIFY(gehaltsstufeSuggestions.contains(
        QStringLiteral("TU Zeiterfassung Stundenaufzeichnung / Urlaub / Krankenstanderfassung / "
                       "Homeoffice / Gehalt / Lohnzettel")));
}

void TestNotes::testBookmarkSuggestionsEmptyQuery() {
    QVector<Bookmark> bookmarks = {
        Bookmark(QStringLiteral("https://example.com/home"), QStringLiteral("Homepage"))};

    QVERIFY(Bookmark::suggestionStrings(bookmarks, QStringLiteral("   "), 10).isEmpty());
}

void TestNotes::testBookmarkSuggestionsLimitHandling() {
    QVector<Bookmark> bookmarks;
    for (int i = 0; i < 40; ++i) {
        bookmarks.append(Bookmark(QStringLiteral("https://example.com/home-%1").arg(i),
                                  QStringLiteral("home-%1").arg(i)));
    }

    QCOMPARE(Bookmark::suggestionStrings(bookmarks, QStringLiteral("home"), 3).count(), 3);
    QCOMPARE(Bookmark::suggestionStrings(bookmarks, QStringLiteral("home"), 100).count(), 50);
}

void TestNotes::testBookmarkSuggestionsResponseShape() {
    const QString query = QStringLiteral("home");
    const QStringList suggestions = {QStringLiteral("suggestion 1"),
                                     QStringLiteral("suggestion 2")};
    const QJsonDocument doc = Bookmark::homepageSuggestionResponseJson(query, suggestions);
    QVERIFY(doc.isArray());

    const QJsonArray root = doc.array();
    QCOMPARE(root.count(), 2);
    QCOMPARE(root.at(0).toString(), query);
    QVERIFY(root.at(1).isArray());

    const QJsonArray suggestionArray = root.at(1).toArray();
    QCOMPARE(suggestionArray.count(), 2);
    QCOMPARE(suggestionArray.at(0).toString(), QStringLiteral("suggestion 1"));
    QCOMPARE(suggestionArray.at(1).toString(), QStringLiteral("suggestion 2"));
}

void TestNotes::testCommandSnippetsKeepNearestHeadingForCodeBlocks() {
    const QString text = QStringLiteral(
        "Commands 2\n"
        "========================\n"
        "\n"
        "- `date` aktuelles Datum\n"
        " \n"
        "## Test 1b\n"
        "\n"
        "- `who` Wer?\n"
        "\n"
        "## Test 2b\n"
        "\n"
        "```bash\n"
        "ls\n"
        "```\n");

    const auto snippets = CommandSnippet::parseCommandSnippets(text);
    const auto json = QJsonDocument::fromJson(
        CommandSnippet::commandSnippetsWebServiceJsonText(snippets).toUtf8());
    const auto data = json.object().value(QStringLiteral("data")).toArray();

    QCOMPARE(data.size(), 3);

    QJsonObject dateSnippet;
    QJsonObject whoSnippet;
    QJsonObject lsSnippet;

    for (const auto &value : data) {
        const QJsonObject snippet = value.toObject();
        const QString command = snippet.value(QStringLiteral("command")).toString();

        if (command == QStringLiteral("date")) {
            dateSnippet = snippet;
        } else if (command == QStringLiteral("who")) {
            whoSnippet = snippet;
        } else if (command == QStringLiteral("ls\n")) {
            lsSnippet = snippet;
        }
    }

    QCOMPARE(dateSnippet.value(QStringLiteral("description")).toString(),
             QStringLiteral("aktuelles Datum"));
    QCOMPARE(whoSnippet.value(QStringLiteral("description")).toString(), QStringLiteral("Wer?"));
    QCOMPARE(lsSnippet.value(QStringLiteral("description")).toString(), QStringLiteral("Test 2b"));
}

/**
 * Duplicate-title-collision fix, found via Joplin-import validation but not
 * import-specific: it affects any note creation/rename in the app.
 *
 * Before the fix, Note::handleNoteTextFileName()'s duplicate-avoidance loop
 * called Note::fetchByFileName(fileName) with no explicit subfolder, which
 * resolved to NoteSubFolder::activeNoteSubFolderId() -- the UI's currently
 * active subfolder, not the subfolder the note is actually being written
 * into. Combined with canWriteToNoteFile() probing writability by opening
 * QIODevice::WriteOnly (which truncates an existing file), two notes with an
 * identical title landing in the same *non-active* subfolder (e.g. a Joplin
 * notebook import) would silently destroy one another's content instead of
 * the second being suffixed away from the collision.
 *
 * This reproduces the exact sequence JoplinImportDialog::importNote()
 * performs and asserts the *fixed* (correct) outcome: note B gets suffixed,
 * note A's file and content are left untouched.
 */
void TestNotes::testDuplicateTitleInNonActiveSubfolderGetsSuffixedNotOverwritten() {
    // The trashItem table lives in the per-note-folder database, which
    // initTestCase() never sets up (only the "memory" note/tag/subfolder
    // tables); the real app does this at startup (see
    // NoteIndexManager::buildNotesIndex(), noteindexmanager.cpp:354-355).
    DatabaseService::createNoteFolderConnection();
    DatabaseService::setupNoteFolderTables();

    NoteSubFolder targetFolder =
        createTestNoteSubFolder(uniqueTestName(QStringLiteral("joplin-notebook")));

    // Sanity check on the premise: the folder notes are being imported into
    // is not the UI's "active" subfolder, exactly as during a real import.
    QVERIFY(NoteSubFolder::activeNoteSubFolderId() != targetFolder.getId());

    const QString title = uniqueTestName(QStringLiteral("Duplicate Title"));

    // --- Note A: imported first, writes cleanly ---
    Note noteA;
    noteA.setNoteSubFolder(targetFolder);
    noteA.setNoteText(QStringLiteral("# %1\n\nContent A\n").arg(title));
    QVERIFY(noteA.handleNoteTextFileName());
    QVERIFY(noteA.store());
    QVERIFY(noteA.storeNoteTextFileToDisk());

    const QString noteAFileName = noteA.getFileName();
    const QString noteAFilePath = noteA.fullNoteFilePath();
    QVERIFY2(QFile::exists(noteAFilePath), "note A's file should exist after its own write");
    const qint64 noteAOriginalSize = QFileInfo(noteAFilePath).size();
    QVERIFY(noteAOriginalSize > 0);

    // --- Note B: same title, same target subfolder ---
    Note noteB;
    noteB.setNoteSubFolder(targetFolder);
    noteB.setNoteText(QStringLiteral("# %1\n\nContent B\n").arg(title));

    // FIXED: the collision-avoidance loop now scopes the check to this
    // note's own target subfolder, so it correctly finds note A and
    // suffixes note B's name away from the collision.
    QVERIFY(noteB.handleNoteTextFileName());
    QVERIFY2(noteB.getFileName() != noteAFileName,
             "note B should be suffixed away from note A's colliding name");

    // FIXED: canWriteToNoteFile()'s writability probe no longer truncates
    // note A's file as a side effect (it isn't even the same file anymore,
    // but assert the content survived regardless).
    QFile fileAAfterCollisionCheck(noteAFilePath);
    QVERIFY(fileAAfterCollisionCheck.exists());
    QCOMPARE(fileAAfterCollisionCheck.size(), noteAOriginalSize);

    QVERIFY(noteB.store());
    QVERIFY(noteB.storeNoteTextFileToDisk());

    // Both notes now have their own distinct file, each with its own
    // content intact.
    QFile fileA(noteAFilePath);
    QVERIFY(fileA.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString contentsA = QString::fromUtf8(fileA.readAll());
    fileA.close();
    QVERIFY(contentsA.contains(QStringLiteral("Content A")));
    QVERIFY(!contentsA.contains(QStringLiteral("Content B")));

    QFile fileB(noteB.fullNoteFilePath());
    QVERIFY(fileB.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString contentsB = QString::fromUtf8(fileB.readAll());
    fileB.close();
    QVERIFY(contentsB.contains(QStringLiteral("Content B")));
    QVERIFY(!contentsB.contains(QStringLiteral("Content A")));

    // Two independent, non-colliding DB rows, correctly scoped to the same
    // subfolder but with distinct file names.
    const Note refetchedA = Note::fetch(noteA.getId());
    const Note refetchedB = Note::fetch(noteB.getId());
    QVERIFY(refetchedA.isFetched());
    QVERIFY(refetchedB.isFetched());
    QVERIFY(refetchedA.getFileName() != refetchedB.getFileName());
    QCOMPARE(refetchedA.getNoteSubFolderId(), refetchedB.getNoteSubFolderId());

    // No trash entry was needed -- there was no collision left to clean up.
    QCOMPARE(TrashItem::countAll(), 0);
}

/**
 * Regression check for the fix above: the far more common case (two notes
 * with an identical title created directly in the currently *active*
 * subfolder, e.g. plain in-app note creation, no import involved) must keep
 * working exactly as before -- the second note still gets suffixed.
 */
void TestNotes::testDuplicateTitleInActiveSubfolderStillGetsSuffixed() {
    QVERIFY(NoteSubFolder::activeNoteSubFolderId() == 0);

    const QString title = uniqueTestName(QStringLiteral("Active Folder Duplicate"));

    Note noteA;
    noteA.setNoteText(QStringLiteral("# %1\n\nContent A\n").arg(title));
    QVERIFY(noteA.handleNoteTextFileName());
    QVERIFY(noteA.store());
    QVERIFY(noteA.storeNoteTextFileToDisk());

    Note noteB;
    noteB.setNoteText(QStringLiteral("# %1\n\nContent B\n").arg(title));
    QVERIFY(noteB.handleNoteTextFileName());

    QVERIFY2(noteB.getFileName() != noteA.getFileName(),
             "duplicate titles in the active subfolder must still be suffixed apart");
    QVERIFY(noteB.getName().startsWith(title));
}

/**
 * Answers a direct question: can the duplicate-title bug's *sibling*
 * manifest outside of import, via the app's ordinary "Rename note" action
 * (or the scripting API's rename)? Note::renameNoteFile() has the exact same
 * unscoped Note::fetchByName(newName) pattern (note.cpp ~3697), resolving to
 * NoteSubFolder::activeNoteSubFolderId() rather than this note's own
 * subfolder.
 *
 * Unlike handleNoteTextFileName()'s canWriteToNoteFile() probe, this does
 * NOT destroy the other note's content: renameNoteFile()'s final step is
 * QFile::rename(), and direct testing confirms Qt's QFile::rename() safely
 * *refuses* when the destination already exists (returns false, error
 * "Destination file exists", touching neither file). So the practical bug
 * here is narrower than data loss: before the fix, the wrong-scope check
 * produces a false negative, letting _fileName/_name/store() run for a name
 * that DOES already exist in this note's actual subfolder -- only the final
 * file.rename() call stops the operation, by which point the DB row would
 * already claim a file_name that the rename never actually produced on
 * disk. The fix makes the existence check correct up front, so the whole
 * rename is refused cleanly, before anything is mutated.
 */
void TestNotes::testRenameNoteFileToExistingNameInNonActiveSubfolder() {
    NoteSubFolder targetFolder =
        createTestNoteSubFolder(uniqueTestName(QStringLiteral("some-notebook")));
    QVERIFY(NoteSubFolder::activeNoteSubFolderId() != targetFolder.getId());

    const QString existingName = uniqueTestName(QStringLiteral("Existing Note"));
    Note noteA;
    noteA.setNoteSubFolder(targetFolder);
    noteA.setNoteText(
        QStringLiteral("# %1\n\nOriginal content, not involved in any rename\n").arg(existingName));
    QVERIFY(noteA.handleNoteTextFileName());
    QVERIFY(noteA.store());
    QVERIFY(noteA.storeNoteTextFileToDisk());

    const QString noteAFilePath = noteA.fullNoteFilePath();
    QVERIFY(QFile::exists(noteAFilePath));

    const QString otherName = uniqueTestName(QStringLiteral("Some Other Note"));
    Note noteB;
    noteB.setNoteSubFolder(targetFolder);
    noteB.setNoteText(QStringLiteral("# %1\n\nAbout to be renamed\n").arg(otherName));
    QVERIFY(noteB.handleNoteTextFileName());
    QVERIFY(noteB.store());
    QVERIFY(noteB.storeNoteTextFileToDisk());
    const QString noteBFileNameBefore = noteB.getFileName();
    const QString noteBFilePath = noteB.fullNoteFilePath();

    // FIXED: correctly detects the real collision in note B's own subfolder
    // and refuses the rename outright, before mutating anything.
    QVERIFY2(!noteB.renameNoteFile(existingName),
             "renaming onto an existing note's name in the same subfolder must be refused");

    // Nothing was mutated by the refused attempt: note B still has its own
    // original name/file, note A's file is completely untouched.
    QCOMPARE(noteB.getFileName(), noteBFileNameBefore);
    QVERIFY(QFile::exists(noteBFilePath));

    QFile fileA(noteAFilePath);
    QVERIFY(fileA.open(QIODevice::ReadOnly | QIODevice::Text));
    const QString contentsA = QString::fromUtf8(fileA.readAll());
    fileA.close();
    QVERIFY(contentsA.contains(QStringLiteral("Original content")));
}

/**
 * The far more common real-world trigger than Note::renameNoteFile(): since
 * QOwnNotes derives a note's name from the first line of its own Markdown
 * text, simply editing an EXISTING note's title (in the normal editor, no
 * dedicated "Rename" action, no import) to match another existing note's
 * title in the same *non-active* subfolder goes through
 * storeNoteTextFileToDisk() -> handleNoteTextFileName() ->
 * canWriteToNoteFile() -- the exact same truncate-as-a-side-effect path
 * traced for Joplin import. Unlike renameNoteFile()'s QFile::rename() (which
 * safely refuses when the destination already exists, per direct testing:
 * QFile::rename returns false with "Destination file exists" and touches
 * neither file), canWriteToNoteFile() opens the colliding path directly with
 * QIODevice::WriteOnly, which has no such existence check and destroys the
 * target's content before any rename is even attempted.
 */
void TestNotes::testEditingExistingNoteTitleToMatchAnotherNoteDestroysItsContent() {
    NoteSubFolder targetFolder =
        createTestNoteSubFolder(uniqueTestName(QStringLiteral("another-notebook")));
    QVERIFY(NoteSubFolder::activeNoteSubFolderId() != targetFolder.getId());

    const QString victimTitle = uniqueTestName(QStringLiteral("Victim Note"));
    Note victim;
    victim.setNoteSubFolder(targetFolder);
    victim.setNoteText(
        QStringLiteral("# %1\n\nImportant content nobody is touching\n").arg(victimTitle));
    QVERIFY(victim.handleNoteTextFileName());
    QVERIFY(victim.store());
    QVERIFY(victim.storeNoteTextFileToDisk());

    const QString victimFilePath = victim.fullNoteFilePath();
    QVERIFY(QFile::exists(victimFilePath));
    QVERIFY(QFileInfo(victimFilePath).size() > 0);

    // A second, pre-existing note in the same subfolder, being edited by the
    // user -- nothing to do with the victim, no import, no dedicated rename
    // action. The user just retitles it (e.g. a typo fix, or copy-pasting a
    // heading) to something that happens to already exist in this notebook.
    const QString editedTitle = uniqueTestName(QStringLiteral("Being Edited"));
    Note edited;
    edited.setNoteSubFolder(targetFolder);
    edited.setNoteText(QStringLiteral("# %1\n\nOriginal text before the edit\n").arg(editedTitle));
    QVERIFY(edited.handleNoteTextFileName());
    QVERIFY(edited.store());
    QVERIFY(edited.storeNoteTextFileToDisk());

    // The user edits the first line of "edited" to the victim's title and
    // saves -- ordinary editing, the app's normal live-save path.
    edited.setNoteText(QStringLiteral("# %1\n\nText after the retitle\n").arg(victimTitle));
    bool currentNoteTextChanged = false;
    edited.storeNoteTextFileToDisk(currentNoteTextChanged);

    QFile victimFileAfterEdit(victimFilePath);
    QVERIFY2(victimFileAfterEdit.exists(), "the victim note's file should still be present");
    QVERIFY2(victimFileAfterEdit.size() > 0,
             "editing an unrelated note's title to collide with the victim, with no import and "
             "no dedicated rename action involved, must not destroy the victim's content");
}

/**
 * Direct regression test for the excludeNoteId parameter added to
 * Note::fetchByFileName()/fillByFileName(), per pbek's review comment on this
 * PR: without it, the collision-avoidance loop excluded "myself" only *after*
 * fetching a single row -- SQLite gives no ordering guarantee without ORDER
 * BY -- so on a database that already has two rows sharing the same
 * (file_name, note_sub_folder_id) from before this fix existed, there was a
 * real chance the query would hand back the calling note's own row, get
 * waved through by the self-id check, and never surface the genuine
 * remaining duplicate at all.
 *
 * This constructs that already-corrupted state directly (two notes stored
 * with an identical file_name in the same subfolder, via the raw store()
 * used to seed test data rather than the app's own collision-avoidance path)
 * and asserts the new parameter deterministically finds the *other* row,
 * regardless of which of the two ids is excluded.
 */
void TestNotes::testFetchByFileNameExcludesGivenNoteIdAmongDuplicates() {
    NoteSubFolder targetFolder =
        createTestNoteSubFolder(uniqueTestName(QStringLiteral("corrupted-notebook")));

    const QString sharedName = uniqueTestName(QStringLiteral("Shared"));
    const QString sharedFileName = sharedName + QStringLiteral(".md");

    Note noteX;
    noteX.setNoteSubFolder(targetFolder);
    noteX.setName(sharedName);
    QVERIFY(noteX.store());
    QCOMPARE(noteX.getFileName(), sharedFileName);

    Note noteY;
    noteY.setNoteSubFolder(targetFolder);
    noteY.setName(sharedName);
    QVERIFY(noteY.store());
    QCOMPARE(noteY.getFileName(), sharedFileName);

    QVERIFY(noteX.getId() != noteY.getId());

    const Note foundExcludingX =
        Note::fetchByFileName(sharedFileName, targetFolder.getId(), noteX.getId());
    QVERIFY2(foundExcludingX.isFetched(),
             "excluding note X must still surface note Y's duplicate row");
    QCOMPARE(foundExcludingX.getId(), noteY.getId());

    const Note foundExcludingY =
        Note::fetchByFileName(sharedFileName, targetFolder.getId(), noteY.getId());
    QVERIFY2(foundExcludingY.isFetched(),
             "excluding note Y must still surface note X's duplicate row");
    QCOMPARE(foundExcludingY.getId(), noteX.getId());
}

/**
 * Direct regression test for canWriteToNoteFile()'s writability probe, per
 * pbek's review comment on this PR: opening with QIODevice::ReadWrite (the
 * fix in place before this test was added) requires read permission in
 * addition to write permission, so it misreported "can't write" for a file
 * that has write permission but not read permission -- something an actual
 * write (opened WriteOnly, which needs no read access) would have handled
 * fine. QIODevice::WriteOnly | QIODevice::Append avoids that false negative
 * while still not truncating, unlike bare WriteOnly (the original bug this
 * whole PR exists to close).
 */
void TestNotes::testCanWriteToNoteFileSucceedsWithoutReadPermission() {
#ifdef Q_OS_UNIX
    if (::geteuid() == 0) {
        QSKIP("running as root -- file permission bits aren't enforced, test is meaningless");
    }

    const QString title = uniqueTestName(QStringLiteral("Write Only Permissions"));
    Note note;
    note.setNoteText(QStringLiteral("# %1\n\nOriginal content\n").arg(title));
    QVERIFY(note.handleNoteTextFileName());
    QVERIFY(note.store());
    QVERIFY(note.storeNoteTextFileToDisk());

    const QString path = note.fullNoteFilePath();
    QVERIFY(QFile::exists(path));

    QByteArray originalContent;
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        originalContent = file.readAll();
    }
    QVERIFY(!originalContent.isEmpty());

    // Write-only, no read permission for anyone -- an unusual but valid state
    // (e.g. after a restrictive umask or an external sync tool).
    QVERIFY(QFile::setPermissions(path, QFileDevice::WriteOwner));

    QVERIFY2(note.canWriteToNoteFile(),
             "a write-only-permissioned file is still writable and must not be misreported as "
             "unwritable");

    // Restore read permission so the test itself can verify the content --
    // the probe must never have truncated the file as a side effect.
    QVERIFY(QFile::setPermissions(path, QFileDevice::ReadOwner | QFileDevice::WriteOwner));

    QFile fileAfter(path);
    QVERIFY(fileAfter.open(QIODevice::ReadOnly));
    QCOMPARE(fileAfter.readAll(), originalContent);
    fileAfter.close();
#else
    QSKIP("POSIX permission bits test only applies on unix-like platforms");
#endif
}

/**
 * Regression test for the Joplin-import resource-dedup follow-up to #3726:
 * Note::getInsertMediaMarkdown()'s "does this file already exist" check used
 * to probe for the source file's own extension, even though it may write the
 * file under Qt's MIME-derived canonical suffix instead (".jpeg" source ->
 * ".jpg" written, ".htm" -> ".html", etc.). That mismatch meant the check
 * could never succeed once the suffix had been normalized even once, so
 * every later reference to the same resource minted a fresh byte-identical
 * "<name>-1.<ext>" duplicate instead of reusing the first copy.
 */
void TestNotes::testGetInsertMediaMarkdownReusesFileDespiteMimeExtensionMismatch() {
    Note note = createTestNote(uniqueTestName(QStringLiteral("Mime Suffix Note")));

    SettingsService settings;
    const QVariant previousOverride =
        settings.value(QStringLiteral("MessageBoxOverride/insert-media-use-existing-image"));
    // Force "always reuse the existing file", matching what
    // JoplinImportDialog::on_importButton_clicked() does for the whole
    // import, so this test doesn't block on a real message box.
    settings.setValue(QStringLiteral("MessageBoxOverride/insert-media-use-existing-image"),
                      QMessageBox::Yes);

    // ".jpeg" is a real image/jpeg file extension, but Qt's MIME database
    // normalizes image/jpeg's canonical suffix to "jpg" -- exactly the
    // mismatch this bug needs to trigger.
    const QString sourceBaseName = uniqueTestName(QStringLiteral("resource"));
    const QString sourcePath =
        QDir::tempPath() + QDir::separator() + sourceBaseName + QStringLiteral(".jpeg");
    QFile sourceSetupFile(sourcePath);
    QVERIFY(sourceSetupFile.open(QIODevice::WriteOnly));
    sourceSetupFile.write(QByteArrayLiteral("not real jpeg bytes, just needs to be non-empty"));
    sourceSetupFile.close();

    const QDir mediaDir(NoteFolder::currentMediaPath());

    QFile firstReference(sourcePath);
    const QString firstMarkdown = note.getInsertMediaMarkdown(&firstReference, false, false);
    QVERIFY2(!firstMarkdown.isEmpty(), "first reference must produce a media link");
    QCOMPARE(mediaDir.entryList({sourceBaseName + QStringLiteral("*")}, QDir::Files).count(), 1);

    QFile secondReference(sourcePath);
    const QString secondMarkdown = note.getInsertMediaMarkdown(&secondReference, false, false);
    QVERIFY2(!secondMarkdown.isEmpty(), "second reference must still produce a media link");

    QVERIFY2(mediaDir.entryList({sourceBaseName + QStringLiteral("*")}, QDir::Files).count() == 1,
             "a second reference to the same resource must reuse the existing media file, not "
             "mint a '-1' duplicate");
    QCOMPARE(secondMarkdown, firstMarkdown);

    QVERIFY(QFile::remove(sourcePath));
    if (previousOverride.isValid()) {
        settings.setValue(QStringLiteral("MessageBoxOverride/insert-media-use-existing-image"),
                          previousOverride);
    } else {
        settings.remove(QStringLiteral("MessageBoxOverride/insert-media-use-existing-image"));
    }
}

/**
 * Regression test for the compounding orphan bug in
 * JoplinImportDialog::handleImages(): when the exact same image tag appears
 * more than once in a single note, the old code matched all occurrences
 * against a one-time text snapshot but replaced them with
 * `noteText.replace(imageTag, mediaMarkdown)`, which rewrites every
 * occurrence of that literal tag text at once on the first match. Every
 * later match still ran importImage() (writing another duplicate file, given
 * the bug above) but its markdown was never actually inserted anywhere --
 * silently orphaning the file.
 *
 * handleImages() and importImage() are private, so this test is declared a
 * friend of JoplinImportDialog (see joplinimportdialog.h) to call them
 * directly against a crafted note and resource, without needing to drive the
 * whole interactive import dialog.
 */
void TestNotes::testHandleImagesDoesNotOrphanRepeatedIdenticalImageTagInSameNote() {
    SettingsService settings;
    const QVariant previousOverride =
        settings.value(QStringLiteral("MessageBoxOverride/insert-media-use-existing-image"));
    settings.setValue(QStringLiteral("MessageBoxOverride/insert-media-use-existing-image"),
                      QMessageBox::Yes);

    const QString resourceBaseName = uniqueTestName(QStringLiteral("resource"));
    const QString resourceId = uniqueTestName(QStringLiteral("id")).remove(QLatin1Char('-'));

    const QString dirPath =
        QDir::tempPath() + QDir::separator() + uniqueTestName(QStringLiteral("joplin-export"));
    QDir().mkpath(dirPath + QStringLiteral("/resources"));
    const QString resourcePath =
        dirPath + QStringLiteral("/resources/") + resourceId + QStringLiteral(".jpeg");
    QFile resourceFile(resourcePath);
    QVERIFY(resourceFile.open(QIODevice::WriteOnly));
    resourceFile.write(QByteArrayLiteral("not real jpeg bytes, just needs to be non-empty"));
    resourceFile.close();

    Note note = createTestNote(uniqueTestName(QStringLiteral("Repeated Image Note")));
    const QString imageTag = QStringLiteral("![%1](:/%2)").arg(resourceBaseName, resourceId);
    note.setNoteText(
        QStringLiteral("# Repeated Image\n\n%1\n\nSome text in between.\n\n%1\n").arg(imageTag));

    JoplinImportDialog dialog;
    dialog._imageData.insert(resourceId, QStringLiteral("mime: image/jpeg\n"));
    dialog.handleImages(note, dirPath);

    const QDir mediaDir(NoteFolder::currentMediaPath());
    QVERIFY2(mediaDir.entryList({resourceId + QStringLiteral("*")}, QDir::Files).count() == 1,
             "two identical references to the same resource in one note must not create a '-1' "
             "duplicate file");

    const QString resultText = note.getNoteText();
    QVERIFY2(!resultText.contains(imageTag),
             "both occurrences of the image tag must have been replaced with markdown");
    const int linkCount = resultText.count(QStringLiteral("](../media/")) +
                          resultText.count(QStringLiteral("](media/"));
    QVERIFY2(linkCount == 2,
             "both occurrences must produce a link -- the second one must not be silently "
             "dropped/orphaned");

    QVERIFY(QDir(dirPath).removeRecursively());
    if (previousOverride.isValid()) {
        settings.setValue(QStringLiteral("MessageBoxOverride/insert-media-use-existing-image"),
                          previousOverride);
    } else {
        settings.remove(QStringLiteral("MessageBoxOverride/insert-media-use-existing-image"));
    }
}

/**
 * Regression test for a case an automated review flagged as a suspected
 * infinite loop: when a matched resource is zero bytes,
 * getInsertMediaMarkdown() returns an empty string, and importImage()'s
 * resume offset is computed as matchStart + mediaMarkdown.length() ==
 * matchStart. That looks like it could re-match the same spot forever, but
 * it doesn't: noteText.replace(matchStart, matchLength, "") still removes
 * the matched tag text, shifting whatever followed it back to matchStart, so
 * the next search from matchStart finds new content, not the same tag.
 * Verified empirically here (two zero-byte-resource tags in one note) rather
 * than left as an unconfirmed concern; QtTest's 5-minute per-test timeout
 * would fail this with "Test function timed out" if the loop were real.
 */
void TestNotes::testHandleImagesTerminatesOnZeroByteResource() {
    const QString resourceId = uniqueTestName(QStringLiteral("id")).remove(QLatin1Char('-'));

    const QString dirPath =
        QDir::tempPath() + QDir::separator() + uniqueTestName(QStringLiteral("joplin-export-zero"));
    QDir().mkpath(dirPath + QStringLiteral("/resources"));
    const QString resourcePath =
        dirPath + QStringLiteral("/resources/") + resourceId + QStringLiteral(".jpeg");
    QFile resourceFile(resourcePath);
    QVERIFY(resourceFile.open(QIODevice::WriteOnly));
    resourceFile.close();    // zero bytes

    Note note = createTestNote(uniqueTestName(QStringLiteral("Zero Byte Resource Note")));
    const QString imageTag = QStringLiteral("![zero](:/%1)").arg(resourceId);
    note.setNoteText(
        QStringLiteral("# Zero Byte\n\n%1\n\nSome text in between.\n\n%1\nTail.\n").arg(imageTag));

    JoplinImportDialog dialog;
    dialog._imageData.insert(resourceId, QStringLiteral("mime: image/jpeg\n"));
    dialog.handleImages(note, dirPath);

    QVERIFY2(!note.getNoteText().contains(imageTag),
             "both zero-byte-resource tags must have been removed, not left in an infinite loop");
    QVERIFY(note.getNoteText().contains(QStringLiteral("Tail.")));

    QVERIFY(QDir(dirPath).removeRecursively());
}

// QTEST_MAIN(TestNotes)
