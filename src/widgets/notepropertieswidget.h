#pragma once

#include <QWidget>

#include "utils/notefrontmatter.h"

class QLabel;
class QPlainTextEdit;
class QPushButton;
class QShowEvent;
class QTableWidget;
class QTimer;

class NotePropertiesWidget : public QWidget {
    Q_OBJECT

   public:
    explicit NotePropertiesWidget(QPlainTextEdit *editor, QWidget *parent = nullptr);

    void setNoteState(const QString &noteReference, bool encrypted);
    void setNoteEncrypted(bool encrypted) { setNoteState(_noteReference, encrypted); }

   protected:
    void showEvent(QShowEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

   private:
    void scheduleRefresh();
    void refresh();
    void updateButtons();
    void editProperty(bool add);
    void removeProperty();
    void applyEdit(const Utils::NoteFrontMatter::Edit &edit);
    QString frontMatterSource() const;
    bool canEdit() const;
    static QString typeLabel(Utils::NoteFrontMatter::Type type);

    QPlainTextEdit *_editor;
    QTableWidget *_table;
    QLabel *_status;
    QPushButton *_add;
    QPushButton *_edit;
    QPushButton *_remove;
    QTimer *_refreshTimer;
    QString _noteReference;
    bool _encrypted = false;
    QString _source;
    Utils::NoteFrontMatter _frontMatter{QString()};
};
