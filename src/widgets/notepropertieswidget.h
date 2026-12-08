#pragma once

#include <QWidget>
#include <optional>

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

    // A nonempty note name limits the dialog to editing an existing property's value.
    static std::optional<Utils::NoteFrontMatter::Property> promptForProperty(
        QWidget *parent, const Utils::NoteFrontMatter &snapshot,
        const Utils::NoteFrontMatter::Property &property, bool add, const QString &noteName = {});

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
