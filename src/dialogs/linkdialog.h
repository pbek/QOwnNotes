#pragma once

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QTreeWidgetItem>
#include <QUrl>

#include "masterdialog.h"
#include "widgets/qownnotesmarkdowntextedit.h"

namespace Ui {
class LinkDialog;
}

class Note;
class QTimer;

class LinkDialog : public MasterDialog {
    Q_OBJECT

   public:
    enum LinkDialogPages { TextLinkPage, NoteLinkPage };

    explicit LinkDialog(int page, const QString &dialogTitle = QString(), QWidget *parent = nullptr,
                        const Note *embedSource = nullptr);
    ~LinkDialog();

    QString getSelectedNoteName() const;
    Note getSelectedNote() const;
    QString getURL() const;
    void setURL(const QString &text);
    QString getLinkName() const;
    void setLinkName(const QString &text);
    QString getLinkDescription() const;
    static QString getTitleFromHtml(const QString &html);
    QString getSelectedHeading() const;
    bool isWikiLink() const;
    QString getEmbedMarkup() const;

   private slots:
    void on_buttonBox_accepted();
    void on_searchLineEdit_textChanged(const QString &arg1);
    void on_notesListWidget_doubleClicked(const QModelIndex &index);
    void on_urlEdit_textChanged(const QString &arg1);
    void addFileUrl(bool relative = false);
    void addDirectoryUrl(bool relative = false);
    void slotReplyFinished(QNetworkReply *reply);
    void slotReplyReadyRead();
    void downloadProgress(qint64 bytesReceived, qint64 bytesTotal);
    void runPendingTitleFetch();
    void cancelTitleFetch();
    void on_nameLineEdit_textEdited(const QString &text);

    void on_headingSearchLineEdit_textChanged(const QString &arg1);

    void on_notesListWidget_currentItemChanged(QTreeWidgetItem *current, QTreeWidgetItem *previous);

    void on_headingListWidget_doubleClicked(const QModelIndex &index);

    void on_tabWidget_currentChanged(int index);

    void on_refreshButton_clicked();

   private:
    Ui::LinkDialog *ui;
    const Note *_embedSource;
    QString _embedTarget;
    int firstVisibleNoteListRow;
    bool eventFilter(QObject *obj, QEvent *event) override;
    QString selectedNoteText;
    QNetworkAccessManager *_networkManager;
    QOwnNotesMarkdownTextEdit *_markdownTextEdit;
    QTimer *_titleFetchTimer;
    QTimer *_titleFetchStatusHideTimer;
    QPointer<QNetworkReply> _titleReply;
    QByteArray _titleReplyData;
    QUrl _pendingTitleUrl;
    QString _namePlaceholderText;
    void setupFileUrlMenu();
    void loadNoteHeadings();
    void doAccept();
    void scheduleTitleFetch(const QUrl &url, int delayMs);
    void startTitleFetchRequest(const QUrl &url);
    void abortTitleReply();
    void setTitleFetchInProgress(const QUrl &url);
    void finishTitleFetch(const QString &title, const QString &errorText = QString());
    void updateNoteCountLabel();
    void updateOkButton();
};
