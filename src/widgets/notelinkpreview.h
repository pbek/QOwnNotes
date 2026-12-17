#pragma once

#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVector>
#include <functional>

class Note;
struct MarkdownImage;
class QPoint;
class QTextBrowser;
class QWidget;

class NoteLinkPreview : public QObject {
    Q_OBJECT

   public:
    explicit NoteLinkPreview(QWidget *window);
    ~NoteLinkPreview() override;

    static constexpr auto settingKey = "MainWindow/noteTextView.showNoteLinkPreviews";
    static constexpr bool enabledByDefault = true;
    static constexpr auto imageSettingKey = "Editor/showMarkdownImageHoverPreviews";
    static constexpr bool imagesEnabledByDefault = true;

    void setEnabled(bool linksEnabled, bool imagesEnabled);
    void watch(QWidget *viewport, std::function<QString(const QPoint &)> linkAt,
               std::function<const Note &()> source,
               std::function<QString(const QPoint &)> imageAt = {},
               std::function<MarkdownImage(const QString &)> loadImage = {});
    void imageAvailable(QWidget *viewport, const QString &source);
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
        std::function<QString(const QPoint &)> imageAt;
        std::function<MarkdownImage(const QString &)> loadImage;
    };

    QString targetAt(const Surface &surface, const QPoint &pos, bool &isImage) const;
    void updateTarget(const Surface &surface, const QPoint &pos);
    void dismiss();
    void showPreview();
    bool setImagePreview(const MarkdownImage &image, int &width, int maxHeight);

    QVector<Surface> _surfaces;
    QPointer<QWidget> _viewport;
    QPointer<QTextBrowser> _popup;
    QTimer _delay;
    QString _target;
    bool _linksEnabled = false;
    bool _imagesEnabled = false;
    bool _targetIsImage = false;
    bool _waitingForImage = false;
    bool _modifierHeld = false;
};
