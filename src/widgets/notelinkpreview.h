#pragma once

#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVector>
#include <functional>

class Note;
class QPoint;
class QTextBrowser;
class QWidget;

class NoteLinkPreview : public QObject {
   public:
    explicit NoteLinkPreview(QWidget *window);
    ~NoteLinkPreview() override;

    static constexpr auto settingKey = "MainWindow/noteTextView.showNoteLinkPreviews";
    static constexpr bool enabledByDefault = true;

    void setEnabled(bool enabled);
    void watch(QWidget *viewport, std::function<QString(const QPoint &)> linkAt,
               std::function<const Note &()> source);
    void refresh(QWidget *viewport);
    void cancelFor(QWidget *viewport);
    void cancel();

   protected:
    bool eventFilter(QObject *object, QEvent *event) override;

   private:
    struct Surface {
        QPointer<QWidget> viewport;
        std::function<QString(const QPoint &)> linkAt;
        std::function<const Note &()> source;
    };

    void updateTarget(const Surface &surface, const QPoint &pos);
    void dismiss();
    void showPreview();

    QVector<Surface> _surfaces;
    QPointer<QWidget> _viewport;
    QPointer<QTextBrowser> _popup;
    QTimer _delay;
    QString _target;
    bool _enabled = false;
    bool _modifierHeld = false;
};
