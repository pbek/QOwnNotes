#ifndef QUICKOPENNOTEDIALOG_H
#define QUICKOPENNOTEDIALOG_H

#include <QDialog>
#include <QVector>

class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QStackedWidget;
class NoteHistory;

class QuickOpenNoteDialog : public QDialog {
    Q_OBJECT

   public:
    explicit QuickOpenNoteDialog(const NoteHistory &history, int currentNoteId, QWidget *parent);
    int noteId() const { return _noteId; }

   protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

   private:
    struct Entry {
        int id;
        QString title;
        QString fileName;
        QString path;
    };

    QVector<Entry> _entries;
    QVector<int> _recentEntries;
    QLineEdit *_search;
    QLabel *_section;
    QListWidget *_results;
    QLabel *_emptyTitle;
    QLabel *_emptyHint;
    QStackedWidget *_resultStack;
    int _noteId = 0;

    void refreshResults();
    void openResult(const QListWidgetItem *item);
};

#endif    // QUICKOPENNOTEDIALOG_H
