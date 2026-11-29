#ifndef NEXTCLOUDDECKDIALOG_H
#define NEXTCLOUDDECKDIALOG_H

#include <QDate>
#include <QDialog>
#include <QHash>
#include <QList>
#include <QPointer>
#include <QSplitter>
#include <QTreeWidgetItem>

#include "masterdialog.h"
#include "services/nextclouddeckservice.h"

namespace Ui {
class NextcloudDeckDialog;
}

class QPushButton;

class NextcloudDeckDialog : public MasterDialog {
    Q_OBJECT
   Q_SIGNALS:
    void searchInNotes(QString text);
    void cardLinksSelected(const QString &links);

   public:
    enum class Mode { Manage, InsertLinks };
    explicit NextcloudDeckDialog(QWidget *parent = nullptr, Mode mode = Mode::Manage);
    ~NextcloudDeckDialog();
    void setTitle(const QString &title);
    void setCardId(int id, int boardId = -1);
    static QDate nextWeekStartDate(const QDate &date, Qt::DayOfWeek firstDayOfWeek);

   private slots:
    void on_saveButton_clicked();

    void on_createAndInsertLinkButton_clicked();

    void on_add1HourButton_clicked();

    void on_add10MinButton_clicked();

    void on_add1DayButton_clicked();

    void on_sub10MinButton_clicked();

    void on_sub1HourButton_clicked();

    void on_subd1DayButton_clicked();

    void on_dueDateTodayButton_clicked();

    void on_dueDateTomorrowButton_clicked();

    void on_dueDateNextWeekButton_clicked();

    void on_titleLineEdit_textChanged(const QString &arg1);

    void on_dueDateTimeCheckBox_toggled(bool checked);

    void reloadCardList();

    void on_cardItemTreeWidget_currentItemChanged(QTreeWidgetItem *current,
                                                  QTreeWidgetItem *previous);

    void on_newItemEdit_textChanged(const QString &arg1);

    void on_newItemEdit_returnPressed();

    void on_markCardDoneButton_clicked();

    void on_deleteCardButton_clicked();

    void on_archiveCardButton_clicked();

    void on_moveCardButton_clicked();

    void on_cardItemTreeWidget_itemDoubleClicked(QTreeWidgetItem *item, int column);

    void on_cardItemTreeWidget_customContextMenuRequested(const QPoint &pos);

    void searchLinkInNotes(QTreeWidgetItem *item);

    void on_showArchivedCardsCheckBox_toggled(bool checked);

    void on_boardStackComboBox_currentIndexChanged(int index);

    void on_reloadCardListButton_clicked();

   protected:
    void done(int result) override;
    void showEvent(QShowEvent *event) override;

   private:
    friend class TestNextcloudDeckDialog;

    bool _initialLoadPending = false;
    bool _initialLoadScheduled = false;
    int _pendingCardId = -1;
    int _pendingBoardId = -1;
    int _loadingDepth = 0;
    bool _loadingCanceled = false;
    bool _sizeCardColumnsOnLoad = false;
    QPointer<NextcloudDeckService> _activeDeckService;
    void initialLoad();
    void beginLoading(const QString &title);
    void endLoading();
    void trackDeckService(NextcloudDeckService &nextcloudDeckService);
    Ui::NextcloudDeckDialog *ui;
    const Mode _mode;
    QPushButton *_insertLinksButton = nullptr;
    void insertSelectedCardLinks();
    void updateInsertLinksButton();
    void setupMainSplitter();
    void setupCardColumns();
    QSplitter *mainSplitter;
    void setupUi();
    void refreshUi();
    void reloadDeckData();
    void loadBoardStackComboBox();
    void persistSelectedBoardAndStack() const;
    bool selectBoardStack(int boardId, int stackId = -1);
    bool selectBoardForCard(int boardId, int cardId);
    void resetEditFrameControls();
    void jumpToCard(int id);
    int selectedBoardId() const;
    int selectedStackId() const;
    void configureDeckService(NextcloudDeckService &nextcloudDeckService) const;
    void configureDeckServiceForCard(NextcloudDeckService &nextcloudDeckService, int cardId) const;
    void updateDeckControlsEnabledState();
    void updateCardCountLabel();
    QString dependencyTitle(int cardId) const;
    void updateEditState();
    void setSaveButtonsEnabled(bool enabled);
    void storeCurrentCard(bool insertLinkAndClose);
    void deleteSelectedCards();
    void moveCards(const QList<int> &cardIds);
    void setCardsDone(const QList<int> &cardIds, bool done);
    bool updateCardsDoneState(NextcloudDeckService &nextcloudDeckService, const QList<int> &cardIds,
                              bool done);
    QString boardStackTitle(int boardId, int stackId) const;
    static QString doneDateText(const NextcloudDeckService::Card &card);
    QHash<int, NextcloudDeckService::Card> _cards;
    NextcloudDeckService::Card _currentCard;
    QHash<int, QList<NextcloudDeckService::Label>> _boardLabels;
    void mergeBoardLabels(int boardId, const QList<NextcloudDeckService::Label> &labels);
    void updateAvailableLabels();
    int editedCardBoardId() const;
    void createLabel(const QString &title, const QString &color);
    bool hasUnsavedChanges() const;
    QDateTime dueDateTime() const;
    void setDueDateTime(const QDateTime &dateTime);
    void setDueDateEditsEnabled(bool enabled);
    void filterCardList(const QString &text);

    void openUrlInBrowserForItem(const QTreeWidgetItem *item);
    void addCardLinkToCurrentNote(const QTreeWidgetItem *item);
    void selectCardInList(int cardId);
    bool eventFilter(QObject *obj, QEvent *event) override;
};

#endif    // NEXTCLOUDDECKDIALOG_H
