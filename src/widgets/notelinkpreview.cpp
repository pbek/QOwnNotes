#include "notelinkpreview.h"

#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QCursor>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QTextBrowser>
#include <cmath>
#include <utility>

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

void NoteLinkPreview::setEnabled(bool enabled) {
    if (enabled == _enabled) {
        return;
    }
    _enabled = enabled;
    _modifierHeld = false;
    cancel();
    if (enabled) {
        qApp->installEventFilter(this);
    } else {
        qApp->removeEventFilter(this);
    }
}

void NoteLinkPreview::watch(QWidget *viewport, std::function<QString(const QPoint &)> linkAt,
                            std::function<const Note &()> source) {
    _surfaces.append({viewport, std::move(linkAt), std::move(source)});
}

void NoteLinkPreview::refresh(QWidget *viewport) {
    if (!_enabled || !_modifierHeld || !viewport || QApplication::mouseButtons() ||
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
    if (_popup) {
        _popup->hide();
    }
}

void NoteLinkPreview::cancel() {
    dismiss();
    _viewport.clear();
    _target.clear();
}

void NoteLinkPreview::updateTarget(const Surface &surface, const QPoint &pos) {
    const QString link = surface.linkAt(pos);
    if (surface.viewport == _viewport && link == _target) {
        return;
    }
    cancel();
    if (!link.isEmpty()) {
        _viewport = surface.viewport;
        _target = link;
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
    for (const auto &surface : _surfaces) {
        if (surface.viewport == _viewport && surface.linkAt(pos) == _target) {
            const Note &source = surface.source();
            if (source.isFetched()) {
                html = UrlHandler::resolveNoteLink(_target, source).previewHtml();
            }
            break;
        }
    }
    if (html.isEmpty()) {
        return;
    }

    const int width = qMin(380, _viewport->width());
    constexpr int gap = 16;
    const int below = _viewport->height() - pos.y() - gap;
    const int above = pos.y() - gap;
    const int maxHeight = qMin(240, qMax(above, below));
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
    _popup->setHtml(html);
    _popup->document()->setTextWidth(width - 2);
    const int height = qMin(maxHeight, int(std::ceil(_popup->document()->size().height())) + 2);
    const int x = qBound(0, pos.x() + gap, _viewport->width() - width);
    _popup->setGeometry(x, below >= height ? pos.y() + gap : above - height, width, height);
    _popup->show();
    _popup->raise();
}
