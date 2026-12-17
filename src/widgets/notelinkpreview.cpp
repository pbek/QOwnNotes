#include "notelinkpreview.h"

#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QCursor>
#include <QFontMetrics>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QTextBrowser>
#include <QTextImageFormat>
#include <cmath>
#include <utility>

#include "qownnotesmarkdowntextedit.h"
#include "utils/misc.h"
#include "utils/schema.h"
#include "utils/urlhandler.h"

namespace {
class LinkPreviewBrowser : public QTextBrowser {
   public:
    using QTextBrowser::QTextBrowser;

   protected:
    QVariant loadResource(int, const QUrl &) override { return {}; }
};
}    // namespace

NoteLinkPreview::NoteLinkPreview(QWidget *window) : QObject(window), _delay(this) {
    _delay.setSingleShot(true);
    _delay.setInterval(400);
    connect(&_delay, &QTimer::timeout, this, &NoteLinkPreview::showPreview);
}

NoteLinkPreview::~NoteLinkPreview() { delete _popup.data(); }

void NoteLinkPreview::setEnabled(bool linksEnabled, bool imagesEnabled) {
    if (linksEnabled == _linksEnabled && imagesEnabled == _imagesEnabled) {
        return;
    }
    const bool wasEnabled = _linksEnabled || _imagesEnabled;
    _linksEnabled = linksEnabled;
    _imagesEnabled = imagesEnabled;
    _modifierHeld = false;
    cancel();
    const bool enabled = linksEnabled || imagesEnabled;
    if (enabled && !wasEnabled) {
        qApp->installEventFilter(this);
    } else if (!enabled) {
        qApp->removeEventFilter(this);
    }
}

void NoteLinkPreview::watch(QWidget *viewport, std::function<QString(const QPoint &)> linkAt,
                            std::function<const Note &()> source,
                            std::function<QString(const QPoint &)> imageAt,
                            std::function<MarkdownImage(const QString &)> loadImage) {
    _surfaces.append(
        {viewport, std::move(linkAt), std::move(source), std::move(imageAt), std::move(loadImage)});
}

void NoteLinkPreview::imageAvailable(QWidget *viewport, const QString &source) {
    if (_waitingForImage && viewport == _viewport && source == _target) {
        showPreview();
    }
}

void NoteLinkPreview::refresh(QWidget *viewport) {
    if (!_modifierHeld || !viewport || QApplication::mouseButtons() ||
        QApplication::widgetAt(QCursor::pos()) != viewport) {
        return;
    }
    for (const auto &surface : _surfaces) {
        if (surface.viewport == viewport) {
            updateTarget(surface, viewport->mapFromGlobal(QCursor::pos()));
            return;
        }
    }
}

void NoteLinkPreview::cancelFor(QWidget *viewport) {
    if (viewport == _viewport) {
        cancel();
    }
}

void NoteLinkPreview::dismiss() {
    _delay.stop();
    _waitingForImage = false;
    if (_popup) {
        _popup->hide();
    }
}

void NoteLinkPreview::cancel() {
    dismiss();
    _viewport.clear();
    _target.clear();
}

QString NoteLinkPreview::targetAt(const Surface &surface, const QPoint &pos, bool &isImage) const {
    const QString image = _imagesEnabled && surface.imageAt ? surface.imageAt(pos) : QString();
    isImage = !image.isEmpty();
    if (isImage) {
        return image;
    }
    return _linksEnabled ? surface.linkAt(pos) : QString();
}

void NoteLinkPreview::updateTarget(const Surface &surface, const QPoint &pos) {
    bool isImage;
    const QString target = targetAt(surface, pos, isImage);
    if (surface.viewport == _viewport && target == _target && isImage == _targetIsImage) {
        return;
    }
    cancel();
    if (!target.isEmpty()) {
        _viewport = surface.viewport;
        _target = target;
        _targetIsImage = isImage;
        _delay.start();
    }
}

bool NoteLinkPreview::eventFilter(QObject *object, QEvent *event) {
    switch (event->type()) {
        case QEvent::MouseMove: {
            const auto *mouse = static_cast<QMouseEvent *>(event);
            _modifierHeld = mouse->modifiers().testFlag(Qt::ControlModifier);
            if (!_modifierHeld || mouse->buttons()) {
                cancel();
                break;
            }
            for (const auto &surface : _surfaces) {
                if (surface.viewport && object == surface.viewport.data()) {
                    updateTarget(surface, mouse->pos());
                    break;
                }
            }
            break;
        }
        case QEvent::KeyPress:
        case QEvent::ShortcutOverride: {
            const auto *key = static_cast<QKeyEvent *>(event);
            if (key->key() == Qt::Key_Escape) {
                // Keep the target so moving within the same link doesn't reopen the popup.
                dismiss();
            } else if (event->type() == QEvent::KeyPress && key->key() == Qt::Key_Control &&
                       !key->isAutoRepeat()) {
                // Qt maps Control to Command on macOS, as it does for opening in a new tab.
                _modifierHeld = true;
                refresh(QApplication::widgetAt(QCursor::pos()));
            }
            break;
        }
        case QEvent::KeyRelease:
            if (static_cast<QKeyEvent *>(event)->key() == Qt::Key_Control) {
                _modifierHeld = false;
                cancel();
            }
            break;
        case QEvent::Leave:
        case QEvent::Hide:
        case QEvent::Resize:
            if (object == _viewport.data()) {
                cancel();
            }
            break;
        case QEvent::MouseButtonPress:
            dismiss();
            break;
        case QEvent::WindowDeactivate:
            if (object == parent()) {
                _modifierHeld = false;
                cancel();
            }
            break;
        default:
            break;
    }
    return false;
}

void NoteLinkPreview::showPreview() {
    const QPoint globalPos = QCursor::pos();
    if (!_modifierHeld || !_viewport || QApplication::widgetAt(globalPos) != _viewport.data()) {
        cancel();
        return;
    }
    const auto pos = _viewport->mapFromGlobal(globalPos);
    QString html;
    MarkdownImage image;
    _waitingForImage = false;
    for (const auto &surface : _surfaces) {
        bool isImage;
        if (surface.viewport != _viewport || targetAt(surface, pos, isImage) != _target ||
            isImage != _targetIsImage) {
            continue;
        }
        if (isImage) {
            // Nextcloud image loading can process events while the request is in flight.
            const QString target = _target;
            const auto viewport = _viewport;
            _waitingForImage = true;
            image = surface.loadImage(target);
            if (!_waitingForImage || _viewport != viewport || _target != target) {
                return;
            }
            _waitingForImage = image.pixmap.isNull();
        } else {
            const Note &source = surface.source();
            if (source.isFetched()) {
                html = UrlHandler::resolveNoteLink(_target, source).previewHtml();
            }
        }
        break;
    }
    if (html.isEmpty() && image.pixmap.isNull()) {
        return;
    }

    int width = qMin(_targetIsImage ? 480 : 380, _viewport->width());
    constexpr int gap = 16;
    const int below = _viewport->height() - pos.y() - gap;
    const int above = pos.y() - gap;
    const int maxHeight = qMin(_targetIsImage ? 360 : 240, qMax(above, below));
    if (width < 80 || maxHeight < 40) {
        return;
    }

    if (!_popup || _popup->parentWidget() != _viewport.data()) {
        delete _popup.data();
        _popup = new LinkPreviewBrowser(_viewport);
        _popup->setAttribute(Qt::WA_TransparentForMouseEvents);
        _popup->setFocusPolicy(Qt::NoFocus);
        _popup->setTextInteractionFlags(Qt::NoTextInteraction);
        _popup->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        _popup->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        _popup->document()->setDocumentMargin(8);
    }
    const bool useEditorStyles = Utils::Misc::isPreviewUseEditorStyles();
    const auto palette = QApplication::palette();
    QColor foreground = palette.color(QPalette::Text);
    QColor background = palette.color(QPalette::Base);
#ifdef USE_QLITEHTML
    // QLiteHtml uses the schema background even when editor styles are turned off.
    background = Utils::Schema::schemaSettings->getBackgroundColor(MarkdownHighlighter::NoState);
#endif
    if (useEditorStyles) {
        foreground =
            Utils::Schema::schemaSettings->getForegroundColor(MarkdownHighlighter::NoState);
        background =
            Utils::Schema::schemaSettings->getBackgroundColor(MarkdownHighlighter::NoState);
    }
    _popup->setStyleSheet(
        QStringLiteral("QTextBrowser { background: %1; color: %2; border: 1px solid %3; }")
            .arg(background.name(), foreground.name(), palette.color(QPalette::Mid).name()));
    QFont font = _popup->font();
    if (font.fromString(Utils::Misc::previewFontString())) {
        _popup->setFont(font);
    }
    _popup->document()->setDefaultStyleSheet(
        QStringLiteral("a { color: #FF9137; }") +
        (useEditorStyles ? Utils::Schema::getSchemaStyles() : QString()));
    if (_targetIsImage) {
        if (!setImagePreview(image, width, maxHeight)) {
            return;
        }
    } else {
        _popup->setHtml(html);
    }
    _popup->document()->setTextWidth(width - 2);
    const int height = qMin(maxHeight, int(std::ceil(_popup->document()->size().height())) + 2);
    const int x = qBound(0, pos.x() + gap, _viewport->width() - width);
    _popup->setGeometry(x, below >= height ? pos.y() + gap : above - height, width, height);
    _popup->show();
    _popup->raise();
}

bool NoteLinkPreview::setImagePreview(const MarkdownImage &image, int &width, int maxHeight) {
    const QSize resolution = image.pixmap.size();
    const QString caption = tr("%1 × %2 px · %3")
                                .arg(resolution.width())
                                .arg(resolution.height())
                                .arg(Utils::Misc::toHumanReadableByteSize(image.fileSize)) +
                            QLatin1Char('\n') + image.mimeType;
    auto *document = _popup->document();
    document->setPlainText(caption);
    document->setTextWidth(-1);

    // Reserve space for the caption and its gap before fitting the image.
    constexpr int border = 2;
    constexpr int captionGap = 6;
    const int captionWidth = qMin(width, int(std::ceil(document->idealWidth())) + border);
    document->setTextWidth(captionWidth - border);
    // The inline image shares a text baseline, so leave room for the line's descent.
    const QFontMetrics metrics(document->defaultFont());
    const int remainingHeight =
        maxHeight - int(std::ceil(document->size().height())) - border - captionGap;
    if (remainingHeight < metrics.lineSpacing()) {
        return false;
    }
    const int imageMaxHeight = remainingHeight - metrics.descent() - qMax(0, metrics.leading());
    const int padding = int(std::ceil(document->documentMargin() * 2)) + border;
    const int imageMaxWidth = width - padding;
    QSize size = resolution;
    if (size.width() > imageMaxWidth || size.height() > imageMaxHeight) {
        size.scale(imageMaxWidth, imageMaxHeight, Qt::KeepAspectRatio);
    }
    size = size.expandedTo(QSize(1, 1));
    width = qMax(captionWidth, size.width() + padding);

    const QUrl resource(QStringLiteral("qownnotes-hover-image"));
    document->addResource(QTextDocument::ImageResource, resource, image.pixmap);
    QTextImageFormat format;
    format.setName(resource.toString());
    format.setWidth(size.width());
    format.setHeight(size.height());
    QTextCursor cursor(document);
    cursor.insertImage(format);
    QTextBlockFormat captionFormat;
    captionFormat.setTopMargin(captionGap);
    cursor.insertBlock(captionFormat);
    return true;
}
