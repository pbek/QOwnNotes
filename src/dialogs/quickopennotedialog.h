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
    enum class Mode { OpenOrCreate, SelectReference };

    explicit QuickOpenNoteDialog(const NoteHistory &history, int currentNoteId, QWidget *parent,
                                 Mode mode = Mode::OpenOrCreate);
    int noteId() const { return _noteId; }
    QString newNoteTitle() const { return _newNoteTitle; }

   protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

   private:
    struct Entry {
        int id;
        QString title;
        QString fileName;
        QString path;
        int subfolderId;
    };

    const Mode _mode;
    QVector<Entry> _entries;
    QVector<int> _recentEntries;
    QLineEdit *_search;
    QLabel *_section;
    QListWidget *_results;
    QLabel *_keys;
    QStackedWidget *_resultStack;
    QLabel *_emptyTitle;
    QString _newNoteTitle;
    QString _creationDestination;
    int _destinationSubfolderId = 0;
    int _noteId = 0;

    void refreshResults();
    void updateKeyHints();
    void openResult(const QListWidgetItem *item);
};

#endif    // QUICKOPENNOTEDIALOG_H
