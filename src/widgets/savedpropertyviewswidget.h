#pragma once

#include <QTimer>
#include <QWidget>

#include "services/savedpropertyviewstore.h"
#include "utils/savedpropertyview.h"

class QComboBox;
class QLabel;
class QPushButton;
class QShowEvent;
class QTableWidget;

class SavedPropertyViewsWidget : public QWidget {
    Q_OBJECT

   public:
    explicit SavedPropertyViewsWidget(QWidget *parent = nullptr);
    void scheduleRefresh();

   signals:
    void noteActivated(const QString &relativePath);

   protected:
    void showEvent(QShowEvent *event) override;

   private:
    struct Row {
        QString name;
        QString path;
        Utils::SavedPropertyView::Properties properties;
        bool available;
    };

    void refresh();
    void render();
    void edit(bool create);
    void remove();

    QComboBox *_picker;
    QPushButton *_add;
    QPushButton *_edit;
    QPushButton *_remove;
    QTableWidget *_table;
    QLabel *_status;
    QTimer _refreshTimer;
    QString _folder;
    QVector<Row> _rows;
    QVector<SavedPropertyViewStore::Record> _views;
    bool _loadFailed = false;
};
