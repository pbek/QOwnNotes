#include "test_nextclouddeckdialog.h"

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTimeEdit>
#include <QFrame>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSignalSpy>
#include <QSplitter>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QtTest>

#include "dialogs/nextclouddeckdialog.h"
#include "services/settingsservice.h"
#include "widgets/markdownformattoolbar.h"
#include "widgets/nextclouddecklabeldelegate.h"
#include "widgets/tagchipswidget.h"

namespace {
QTreeWidget *populatePicker(NextcloudDeckDialog &dialog) {
    auto *boards = dialog.findChild<QComboBox *>(QStringLiteral("boardStackComboBox"));
    // Supply offline fixtures without triggering a server reload.
    const QSignalBlocker blocker(boards);
    boards->addItem(QStringLiteral("Board / Stack"), 12);
    boards->setItemData(0, 34, Qt::UserRole + 1);
    boards->setCurrentIndex(0);

    auto *tree = dialog.findChild<QTreeWidget *>(QStringLiteral("cardItemTreeWidget"));
    tree->setEnabled(true);
    tree->setSortingEnabled(false);
    for (int i = 0; i < 3; ++i) {
        auto *item = new QTreeWidgetItem(tree, {QStringLiteral("Card %1").arg(i + 1)});
        item->setData(0, Qt::UserRole, 56 + i);
    }
    dialog.findChild<QLineEdit *>(QStringLiteral("newItemEdit"))->setEnabled(true);
    return tree;
}
}    // namespace

void TestNextcloudDeckDialog::testModes() {
    NextcloudDeckDialog manage;
    QVERIFY(!manage.findChild<QFrame *>(QStringLiteral("editFrame"))->isHidden());
    QVERIFY(!manage.findChild<QPushButton *>(QStringLiteral("insertLinksButton")));
    QCOMPARE(manage.objectName(), QStringLiteral("NextcloudDeckDialog"));

    NextcloudDeckDialog picker(nullptr, NextcloudDeckDialog::Mode::InsertLinks);
    QVERIFY(picker.findChild<QFrame *>(QStringLiteral("editFrame"))->isHidden());
    auto *markDone = picker.findChild<QPushButton *>(QStringLiteral("markCardDoneButton"));
    QVERIFY(!markDone->isVisibleTo(&picker));
    QVERIFY(picker.findChild<QPushButton *>(QStringLiteral("saveButton"))->shortcut().isEmpty());
    QVERIFY(picker.findChild<QPushButton *>(QStringLiteral("createAndInsertLinkButton"))
                ->shortcut()
                .isEmpty());
    auto *insert = picker.findChild<QPushButton *>(QStringLiteral("insertLinksButton"));
    QVERIFY(insert);
    QVERIFY(!insert->isEnabled());
    QCOMPARE(picker.objectName(), QStringLiteral("NextcloudDeckLinkDialog"));

    // The picker buttons must be laid out below the card list instead of overlapping it
    picker.resize(600, 400);
    static_cast<QWidget &>(picker).show();
    QApplication::processEvents();
    auto *splitter = picker.findChild<QSplitter *>();
    QVERIFY(splitter);
    const QRect splitterRect(splitter->mapTo(&picker, QPoint(0, 0)), splitter->size());
    const QRect insertRect(insert->mapTo(&picker, QPoint(0, 0)), insert->size());
    QVERIFY(!splitterRect.intersects(insertRect));
    QVERIFY(insertRect.top() >= splitterRect.bottom());
    QCOMPARE(
        picker.findChild<QTreeWidget *>(QStringLiteral("cardItemTreeWidget"))->contextMenuPolicy(),
        Qt::NoContextMenu);
}

void TestNextcloudDeckDialog::testOptionalCardColumns() {
    SettingsService settings;
    const auto settingsKey = QStringLiteral("NextcloudDeckDialog/cardColumnsState");
    settings.remove(settingsKey);

    const auto treeName = QStringLiteral("cardItemTreeWidget");
    const auto buttonName = QStringLiteral("cardColumnsButton");
    {
        NextcloudDeckDialog dialog;
        auto *tree = dialog.findChild<QTreeWidget *>(treeName);
        auto *button = dialog.findChild<QPushButton *>(buttonName);
        QVERIFY(button->menu());
        const auto actions = button->menu()->actions();
        QCOMPARE(actions.size(), 7);
        QCOMPARE(tree->columnCount(), 10);
        for (int column = 0; column < tree->columnCount(); ++column) {
            QCOMPARE(tree->isColumnHidden(column), column >= 3);
        }
        actions.at(0)->trigger();
        actions.at(4)->trigger();
        QVERIFY(!tree->isColumnHidden(3));
        QVERIFY(!tree->isColumnHidden(7));
        dialog.reject();
    }
    {
        NextcloudDeckDialog dialog;
        auto *tree = dialog.findChild<QTreeWidget *>(treeName);
        const auto actions = dialog.findChild<QPushButton *>(buttonName)->menu()->actions();
        QVERIFY(actions.at(0)->isChecked());
        QVERIFY(!actions.at(1)->isChecked());
        QVERIFY(actions.at(4)->isChecked());
        QVERIFY(!tree->isColumnHidden(3));
        QVERIFY(tree->isColumnHidden(4));
        QVERIFY(!tree->isColumnHidden(7));
        tree->sortItems(7, Qt::DescendingOrder);
        actions.at(4)->trigger();
        QVERIFY(tree->isColumnHidden(7));
        QCOMPARE(tree->sortColumn(), 0);

        NextcloudDeckDialog picker(nullptr, NextcloudDeckDialog::Mode::InsertLinks);
        QVERIFY(picker.findChild<QPushButton *>(buttonName)->isHidden());
        QCOMPARE(picker.findChild<QTreeWidget *>(treeName)->columnCount(), 3);
    }
    settings.remove(settingsKey);
}

void TestNextcloudDeckDialog::testSearchCardsByAssignee() {
    SettingsService().remove(QStringLiteral("NextcloudDeckDialog/cardColumnsState"));
    NextcloudDeckDialog dialog;
    auto *tree = populatePicker(dialog);
    const int assigneesColumn = 7;
    tree->topLevelItem(1)->setText(assigneesColumn, QStringLiteral("Alice Example"));
    tree->topLevelItem(1)->setData(assigneesColumn, Qt::UserRole, QStringLiteral("Alice Example"));
    // Placeholder of a card whose assignees Deck didn't provide
    tree->topLevelItem(2)->setText(assigneesColumn, QStringLiteral("—"));
    auto *search = dialog.findChild<QLineEdit *>(QStringLiteral("newItemEdit"));

    // Hidden assignees are not searched, so cards don't match for no visible reason
    search->setText(QStringLiteral("alice"));
    QVERIFY(tree->topLevelItem(1)->isHidden());

    // Showing the column applies the current search right away
    auto *assigneesAction = dialog.findChild<QPushButton *>(QStringLiteral("cardColumnsButton"))
                                ->menu()
                                ->actions()
                                .at(4);
    assigneesAction->trigger();
    QVERIFY(tree->topLevelItem(0)->isHidden());
    QVERIFY(!tree->topLevelItem(1)->isHidden());
    QVERIFY(tree->topLevelItem(2)->isHidden());

    search->setText(QStringLiteral("card 2 alice"));
    QVERIFY(!tree->topLevelItem(1)->isHidden());
    search->setText(QStringLiteral("—"));
    QVERIFY(tree->topLevelItem(2)->isHidden());

    assigneesAction->trigger();
    search->setText(QStringLiteral("alice"));
    QVERIFY(tree->topLevelItem(1)->isHidden());
}

void TestNextcloudDeckDialog::testDescriptionToolbar() {
    NextcloudDeckDialog dialog;
    auto *toolbar = dialog.findChild<MarkdownFormatToolbar *>();
    auto *editor = dialog.findChild<QPlainTextEdit *>(QStringLiteral("descriptionTextEdit"));
    QVERIFY(toolbar);
    QVERIFY(editor);
    auto *frame = dialog.findChild<QFrame *>(QStringLiteral("editFrame"));
    frame->setEnabled(true);
    editor->setPlainText(QStringLiteral("description"));
    editor->selectAll();
    auto *bold = toolbar->findChild<QAction *>(QStringLiteral("markdownFormat_bold"));
    QVERIFY(bold);
    bold->trigger();
    QCOMPARE(editor->toPlainText(), QStringLiteral("**description**"));
    frame->setEnabled(false);
    QVERIFY(!bold->isEnabled());
}

void TestNextcloudDeckDialog::testInsertLinks_data() {
    QTest::addColumn<QString>("activation");
    QTest::newRow("button") << QStringLiteral("button");
    QTest::newRow("enter-list") << QStringLiteral("list");
    QTest::newRow("enter-search") << QStringLiteral("search");
    QTest::newRow("double-click") << QStringLiteral("double-click");
}

void TestNextcloudDeckDialog::testInsertLinks() {
    QFETCH(QString, activation);
    NextcloudDeckDialog picker(nullptr, NextcloudDeckDialog::Mode::InsertLinks);
    auto *tree = populatePicker(picker);
    auto *search = picker.findChild<QLineEdit *>(QStringLiteral("newItemEdit"));
    auto *insert = picker.findChild<QPushButton *>(QStringLiteral("insertLinksButton"));
    QSignalSpy links(&picker, &NextcloudDeckDialog::cardLinksSelected);
    static_cast<QWidget &>(picker).show();
    // Select in reverse order; insertion must still follow list order.
    tree->topLevelItem(2)->setSelected(true);
    tree->topLevelItem(0)->setSelected(true);
    tree->topLevelItem(1)->setSelected(true);
    search->setText(QStringLiteral("Card 1"));
    QVERIFY(insert->isEnabled());
    search->setText(QStringLiteral("missing"));
    QVERIFY(!insert->isEnabled());
    QTest::keyClick(search, Qt::Key_Return);
    QCOMPARE(links.count(), 0);
    search->clear();
    tree->topLevelItem(1)->setHidden(true);

    if (activation == QStringLiteral("button")) {
        insert->click();
    } else if (activation == QStringLiteral("list")) {
        QTest::keyClick(tree, Qt::Key_Return);
    } else if (activation == QStringLiteral("search")) {
        QTest::keyClick(search, Qt::Key_Return);
    } else {
        QVERIFY(QMetaObject::invokeMethod(tree, "itemDoubleClicked",
                                          Q_ARG(QTreeWidgetItem *, tree->topLevelItem(0)),
                                          Q_ARG(int, 0)));
    }

    QCOMPARE(links.count(), 1);
    const QStringList inserted = links.first().first().toString().split(QLatin1Char('\n'));
    QCOMPARE(inserted.size(), 2);
    QVERIFY(inserted.at(0).startsWith(QStringLiteral("[Card 1](")));
    QVERIFY(inserted.at(0).endsWith(QStringLiteral("/board/12/card/56)")));
    QVERIFY(inserted.at(1).startsWith(QStringLiteral("[Card 3](")));
    QVERIFY(inserted.at(1).endsWith(QStringLiteral("/board/12/card/58)")));
    QCOMPARE(picker.result(), int(QDialog::Accepted));
}

void TestNextcloudDeckDialog::testPickerDoesNotCreateOrDeleteCards() {
    NextcloudDeckDialog picker(nullptr, NextcloudDeckDialog::Mode::InsertLinks);
    auto *tree = populatePicker(picker);
    static_cast<QWidget &>(picker).show();
    tree->topLevelItem(0)->setSelected(true);
    QTest::keyClick(tree, Qt::Key_Delete);
    QTest::keyClick(tree, Qt::Key_Backspace);
    QCOMPARE(tree->topLevelItemCount(), 3);
    tree->clearSelection();
    auto *search = picker.findChild<QLineEdit *>(QStringLiteral("newItemEdit"));
    search->setText(QStringLiteral("New card title"));
    QTest::keyClick(search, Qt::Key_Return);
    QVERIFY(picker.findChild<QFrame *>(QStringLiteral("editFrame"))->isHidden());
    QVERIFY(picker.findChild<QLineEdit *>(QStringLiteral("titleLineEdit"))->text().isEmpty());
    QCOMPARE(search->text(), QStringLiteral("New card title"));
    QCOMPARE(tree->topLevelItemCount(), 3);
    QTest::keyClick(&picker, Qt::Key_Escape);
    QCOMPARE(picker.result(), int(QDialog::Rejected));
}

void TestNextcloudDeckDialog::testNewCardButtons() {
    NextcloudDeckDialog dialog;
    populatePicker(dialog);
    static_cast<QWidget &>(dialog).show();
    auto *save = dialog.findChild<QPushButton *>(QStringLiteral("saveButton"));
    auto *createAndInsert =
        dialog.findChild<QPushButton *>(QStringLiteral("createAndInsertLinkButton"));
    QVERIFY(createAndInsert);

    // Start a new card from the search field
    auto *search = dialog.findChild<QLineEdit *>(QStringLiteral("newItemEdit"));
    search->setText(QStringLiteral("New card title"));
    QTest::keyClick(search, Qt::Key_Return);

    QCOMPARE(dialog.findChild<QLineEdit *>(QStringLiteral("titleLineEdit"))->text(),
             QStringLiteral("New card title"));
    QVERIFY(save->isVisible());
    QVERIFY(createAndInsert->isVisible());
    QVERIFY(save->isEnabled());
    QVERIFY(createAndInsert->isEnabled());
    QVERIFY(dialog.findChild<QPushButton *>(QStringLiteral("markCardDoneButton"))->isHidden());

    // Creating and inserting a link keeps the established Ctrl+S shortcut
    QCOMPARE(createAndInsert->shortcut(), QKeySequence(QStringLiteral("Ctrl+S")));
    QCOMPARE(save->shortcut(), QKeySequence(QStringLiteral("Ctrl+Shift+S")));

    // Both buttons need a title
    dialog.findChild<QLineEdit *>(QStringLiteral("titleLineEdit"))->clear();
    QVERIFY(!save->isEnabled());
    QVERIFY(!createAndInsert->isEnabled());
}

void TestNextcloudDeckDialog::testLabelsEditor() {
    NextcloudDeckDialog dialog;
    auto *widget = dialog.findChild<TagChipsWidget *>(QStringLiteral("labelsWidget"));
    QVERIFY(widget);
    QCOMPARE(widget->findChild<QToolButton *>(QStringLiteral("addTagButton"))->shortcut(),
             QKeySequence(QStringLiteral("Ctrl+T")));

    // Deck labels are converted to colored tag chips
    const auto item = NextcloudDeckLabelDelegate::labelToItem(
        {5, QStringLiteral("Finished"), QStringLiteral("31CC7C")});
    QCOMPARE(item.id, 5);
    QCOMPARE(item.name, QStringLiteral("Finished"));
    QCOMPARE(item.color, QColor(0x31, 0xCC, 0x7C));
    QCOMPARE(NextcloudDeckLabelDelegate::labelColor(QStringLiteral("invalid")),
             QColor(0x99, 0x99, 0x99));

    // New tags are offered with the Deck colors
    widget->setItems({item});
    widget->show();
    widget->showPopup();
    auto *popup = widget->findChild<QFrame *>(QStringLiteral("tagChipsPopup"));
    popup->findChild<QLineEdit *>(QStringLiteral("tagSearchEdit"))->setText(QStringLiteral("New"));
    QStringList colors;
    for (const auto *button : popup->findChildren<QToolButton *>()) {
        if (button->property("tagColor").isValid()) {
            colors.append(button->property("tagColor").toString());
        }
    }
    QCOMPARE(colors, NextcloudDeckService::defaultLabelColors());
}

void TestNextcloudDeckDialog::testMarkCardDoneButton() {
    NextcloudDeckDialog dialog;
    auto *tree = populatePicker(dialog);
    auto *button = dialog.findChild<QPushButton *>(QStringLiteral("markCardDoneButton"));
    QVERIFY(button);
    QVERIFY(button->isHidden());
    QVERIFY(!button->isEnabled());
    QVERIFY(!button->autoDefault());

    NextcloudDeckService::Card card{};
    card.id = 56;
    card.title = QStringLiteral("Card 1");
    card.supportsDone = true;
    dialog._cards.insert(card.id, card);

    card.id = 57;
    card.done = QDateTime::currentDateTimeUtc();
    dialog._cards.insert(card.id, card);

    card.id = 58;
    card.done = {};
    card.supportsDone = false;
    dialog._cards.insert(card.id, card);

    tree->setCurrentItem(tree->topLevelItem(0));
    QVERIFY(!button->isHidden());
    QVERIFY(button->isEnabled());

    // Completing a card must not silently save or discard other edits.
    auto *title = dialog.findChild<QLineEdit *>(QStringLiteral("titleLineEdit"));
    title->setText(QStringLiteral("Unsaved title"));
    bool prompted = false;
    QTimer::singleShot(0, &dialog, [&]() {
        if (auto *message = qobject_cast<QMessageBox *>(QApplication::activeModalWidget())) {
            prompted = true;
            message->button(QMessageBox::Cancel)->click();
        }
    });
    button->click();
    QVERIFY(prompted);
    QCOMPARE(title->text(), QStringLiteral("Unsaved title"));
    QVERIFY(button->isEnabled());

    tree->setCurrentItem(tree->topLevelItem(1));
    QVERIFY(!button->isHidden());
    QVERIFY(!button->isEnabled());
    QCOMPARE(button->toolTip(), NextcloudDeckDialog::doneDateText(dialog._currentCard));

    tree->setCurrentItem(tree->topLevelItem(2));
    QVERIFY(!button->isHidden());
    QVERIFY(!button->isEnabled());

    tree->setCurrentItem(nullptr);
    QVERIFY(button->isHidden());
}

void TestNextcloudDeckDialog::testSearchCardsByTag() {
    NextcloudDeckDialog dialog;
    auto *tree = populatePicker(dialog);
    tree->topLevelItem(1)->setText(2, QStringLiteral("Finished, Later"));
    auto *search = dialog.findChild<QLineEdit *>(QStringLiteral("newItemEdit"));

    search->setText(QStringLiteral("later"));
    QVERIFY(tree->topLevelItem(0)->isHidden());
    QVERIFY(!tree->topLevelItem(1)->isHidden());
    QVERIFY(tree->topLevelItem(2)->isHidden());

    // Every word has to match either the title or the tags
    search->setText(QStringLiteral("card later"));
    QVERIFY(!tree->topLevelItem(1)->isHidden());
    search->setText(QStringLiteral("card 1 later"));
    QVERIFY(tree->topLevelItem(1)->isHidden());

    search->clear();
    QVERIFY(!tree->topLevelItem(0)->isHidden());
    QVERIFY(!tree->topLevelItem(2)->isHidden());

    QVERIFY(dynamic_cast<NextcloudDeckLabelDelegate *>(tree->itemDelegateForColumn(2)) != nullptr);
}

void TestNextcloudDeckDialog::testDueDateButtons() {
    NextcloudDeckDialog dialog;
    auto *dateEdit = dialog.findChild<QDateEdit *>(QStringLiteral("dueDateEdit"));
    auto *timeEdit = dialog.findChild<QTimeEdit *>(QStringLiteral("dueTimeEdit"));
    auto *quickFrame = dialog.findChild<QFrame *>(QStringLiteral("dueDateQuickFrame"));
    auto *shiftLabel = dialog.findChild<QLabel *>(QStringLiteral("dueDateShiftLabel"));
    QVERIFY(dateEdit && timeEdit && quickFrame && shiftLabel);

    // The edit frame is only enabled while a card is edited
    dialog.findChild<QFrame *>(QStringLiteral("editFrame"))->setEnabled(true);
    auto *checkBox = dialog.findChild<QCheckBox *>(QStringLiteral("dueDateTimeCheckBox"));
    checkBox->setChecked(true);

    // The quick buttons set the date and keep the time
    timeEdit->setTime(QTime(16, 45));
    dialog.findChild<QToolButton *>(QStringLiteral("dueDateTomorrowButton"))->click();
    QCOMPARE(dateEdit->date(), QDate::currentDate().addDays(1));
    QCOMPARE(timeEdit->time(), QTime(16, 45));
    dialog.findChild<QToolButton *>(QStringLiteral("dueDateTodayButton"))->click();
    QCOMPARE(dateEdit->date(), QDate::currentDate());
    dialog.findChild<QToolButton *>(QStringLiteral("dueDateNextWeekButton"))->click();
    QCOMPARE(dateEdit->date(), NextcloudDeckDialog::nextWeekStartDate(QDate::currentDate(),
                                                                      QLocale().firstDayOfWeek()));
    QCOMPARE(timeEdit->time(), QTime(16, 45));

    // The next week always starts after the given day
    QCOMPARE(NextcloudDeckDialog::nextWeekStartDate(QDate(2026, 11, 19), Qt::Monday),
             QDate(2026, 11, 23));
    QCOMPARE(NextcloudDeckDialog::nextWeekStartDate(QDate(2026, 11, 23), Qt::Monday),
             QDate(2026, 11, 30));
    QCOMPARE(NextcloudDeckDialog::nextWeekStartDate(QDate(2026, 11, 21), Qt::Sunday),
             QDate(2026, 11, 22));

    // The labels and buttons follow the due date checkbox
    checkBox->setChecked(false);
    QVERIFY(!quickFrame->isEnabled());
    QVERIFY(!shiftLabel->isEnabled());
    checkBox->setChecked(true);
    QVERIFY(quickFrame->isEnabled());
    QVERIFY(shiftLabel->isEnabled());
}
