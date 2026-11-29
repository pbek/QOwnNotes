#ifndef TESTNEXTCLOUDDECKDIALOG_H
#define TESTNEXTCLOUDDECKDIALOG_H

#include <QObject>

class TestNextcloudDeckDialog : public QObject {
    Q_OBJECT

   private Q_SLOTS:
    void testModes();
    void testOptionalCardColumns();
    void testSearchCardsByAssignee();
    void testDescriptionToolbar();
    void testInsertLinks_data();
    void testInsertLinks();
    void testPickerDoesNotCreateOrDeleteCards();
    void testNewCardButtons();
    void testMarkCardDoneButton();
    void testLabelsEditor();
    void testSearchCardsByTag();
    void testDueDateButtons();
};

#endif    // TESTNEXTCLOUDDECKDIALOG_H
