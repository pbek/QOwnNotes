#pragma once

#include <QTimer>
#include <QWidget>
#include <functional>

#include "services/savedpropertyviewstore.h"
#include "utils/savedpropertyview.h"

class QAction;
class Note;
class QComboBox;
class QLabel;
class QPushButton;
class QShowEvent;
class QTableWidget;

class SavedPropertyViewsWidget : public QWidget {
    Q_OBJECT

   public:
    using EditorBlocker = std::function<QString(const Note &)>;
    explicit SavedPropertyViewsWidget(EditorBlocker editorBlocker, QWidget *parent = nullptr);
    void scheduleRefresh();

   signals:
    void noteActivated(const QString &relativePath);
    void notePropertySaved(const Note &note);

   protected:
    void showEvent(QShowEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

   private:
    struct Row {
        QString name;
        QString path;
        Utils::SavedPropertyView::Properties properties;
        bool available;
    };

    void refresh();
    void render();
    void activateNote(int row);
    void edit(bool create);
    void editProperty();
    void showPropertyFeedback(const QString &message);
    void remove();

    QComboBox *_picker;
    QPushButton *_add;
    QPushButton *_edit;
    QPushButton *_remove;
    QPushButton *_editPropertyButton;
    QTableWidget *_table;
    QLabel *_status;
    QLabel *_propertyFeedback;
    QAction *_editProperty;
    QTimer _feedbackTimer;
    QTimer _refreshTimer;
    EditorBlocker _editorBlocker;
    QString _folder;
    QVector<Row> _rows;
    QVector<SavedPropertyViewStore::Record> _views;
    bool _loadFailed = false;
};
