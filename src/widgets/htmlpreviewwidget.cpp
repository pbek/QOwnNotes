#include "htmlpreviewwidget.h"

#ifdef USE_QLITEHTML

#include <dialogs/filedialog.h>
#include <services/settingsservice.h>
#include <utils/gui.h>
#include <utils/misc.h>
#include <utils/schema.h>

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QDebug>
#include <QDialog>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QMenu>
#include <QMimeData>
#include <QNetworkReply>
#include <QScrollBar>
#include <QTextStream>
#include <QVBoxLayout>
#include <QWheelEvent>

#include "libraries/qlitehtml/src/qlitehtmlsearchwidget.h"

// HtmlPreviewWidgetInternal implementation
HtmlPreviewWidgetInternal::HtmlPreviewWidgetInternal(QWidget *parent) : QLiteHtmlWidget(parent) {
    Utils::Gui::enableTouchScrolling(this);

    viewport()->setStyleSheet(
        QStringLiteral("background-color: %1;")
            .arg(Utils::Schema::schemaSettings
                     ->getBackgroundColor(MarkdownHighlighter::HighlighterState::NoState)
                     .name()));

    verticalScrollBar()->setStyle(nullptr);
    horizontalScrollBar()->setStyle(nullptr);

    auto callback = [this](const QUrl &url) { return resourceLoadCallBack(url); };
    setResourceHandler(callback);

    connect(this, &QLiteHtmlWidget::linkClicked, this, &HtmlPreviewWidgetInternal::anchorClicked);

    connect(this, &QLiteHtmlWidget::contextMenuRequested, this,
            &HtmlPreviewWidgetInternal::onContextMenuRequested);
}

QByteArray HtmlPreviewWidgetInternal::resourceLoadCallBack(const QUrl &url) {
    if (!url.isValid()) return {};

    // Rendered equations are embedded images and do not need a network reply.
    if (url.scheme() == QLatin1String("data")) {
        const QByteArray encoded = url.toEncoded();
        const QByteArray prefix("data:image/png;base64,");
        if (encoded.startsWith(prefix)) {
            return QByteArray::fromBase64(
                QByteArray::fromPercentEncoding(encoded.mid(prefix.size())));
        }
    }

    m_nam.get(QNetworkRequest(url));

    QEventLoop loop;
    QByteArray data;

    QNetworkReply *reply = m_nam.get(QNetworkRequest(url));
    connect(reply, &QNetworkReply::finished, this, [&data, &loop, reply] {
        if (reply->error() == QNetworkReply::NoError) data = reply->readAll();
        reply->deleteLater();
        loop.exit();
    });
    loop.exec(QEventLoop::ExcludeUserInputEvents);

    return data;
}

void HtmlPreviewWidgetInternal::onContextMenuRequested(QPoint pos, const QUrl &linkUrl,
                                                       const QUrl &imageUrl) {
    QMenu menu;

    QAction *act = new QAction(tr("Copy"), this);
    act->setDisabled(selectedText().isEmpty());
    connect(act, &QAction::triggered, this, [this] {
        auto *mimeData = new QMimeData();
        mimeData->setText(selectedText());
        const QString html = selectedHtml();
        if (!html.isEmpty()) {
            mimeData->setHtml(html);
        }
        qApp->clipboard()->setMimeData(mimeData);
    });
    menu.addAction(act);

    QAction *copyImagePathAction = nullptr;
    QAction *copyImageClipboardAction = nullptr;

    if (!imageUrl.isEmpty() && imageUrl.isValid()) {
        copyImagePathAction = new QAction(tr("Copy image file path"), this);
        copyImageClipboardAction = new QAction(tr("Copy image to clipboard"), this);
        menu.addAction(copyImagePathAction);
        menu.addAction(copyImageClipboardAction);
    }

    if (!linkUrl.isEmpty() && linkUrl.isValid() && !Utils::PreviewDetails::isToggleUrl(linkUrl)) {
        QAction *copyLinkAction = new QAction(tr("Copy link location"), this);
        copyLinkAction->setEnabled(selectedText().isEmpty());
        connect(copyLinkAction, &QAction::triggered, this,
                [linkUrl] { qApp->clipboard()->setText(linkUrl.toString()); });
        menu.addAction(copyLinkAction);
    }

    menu.addSeparator();
    QAction *htmlFileExportAction = menu.addAction(tr("Export generated raw HTML"));

    menu.addAction(tr("Reset zoom"), this, [this] { setZoomFactor(1.0); });

    QAction *selectedItem = menu.exec(mapToGlobal(pos));
    if (selectedItem == copyImagePathAction) {
        qApp->clipboard()->setText(imageUrl.isLocalFile() ? imageUrl.toLocalFile()
                                                          : imageUrl.toString());
    } else if (selectedItem == copyImageClipboardAction) {
        copyImageToClipboard(imageUrl);
    } else if (selectedItem == htmlFileExportAction) {
        exportAsHTMLFile();
    }
}

void HtmlPreviewWidgetInternal::copyImageToClipboard(const QUrl &imageUrl) {
    QImage image;

    if (imageUrl.isLocalFile()) {
        image = QImage(imageUrl.toLocalFile());
    } else {
        const QString imageUrlString = imageUrl.toString();

        if (imageUrlString.startsWith(QLatin1String("data:image/"), Qt::CaseInsensitive)) {
            const QStringList parts = imageUrlString.split(QStringLiteral(";base64,"));

            if (parts.count() == 2) {
                image = QImage::fromData(QByteArray::fromBase64(parts[1].toLatin1()));
            }
        } else {
            image = QImage::fromData(resourceLoadCallBack(imageUrl));
        }
    }

    if (!image.isNull()) {
        qApp->clipboard()->setImage(image);
    }
}

bool HtmlPreviewWidgetInternal::eventFilter(QObject *src, QEvent *e) {
    if (e->type() == QEvent::Wheel) {
        auto we = static_cast<QWheelEvent *>(e);
        if (we->modifiers() == Qt::ControlModifier) {
            e->ignore();
            return true;
        }
    }

    return QLiteHtmlWidget::eventFilter(src, e);
}

void HtmlPreviewWidgetInternal::wheelEvent(QWheelEvent *event) {
    if (event->modifiers() != Qt::ControlModifier) return QLiteHtmlWidget::wheelEvent(event);

    event->accept();
    const int deltaY = event->angleDelta().y();
    if (deltaY > 0) {
        setZoomFactor(zoomFactor() + .1);
    } else {
        setZoomFactor(zoomFactor() - .1);
    }
}

void HtmlPreviewWidgetInternal::exportAsHTMLFile() {
    FileDialog dialog(QStringLiteral("PreviewHTMLFileExport"));
    dialog.setFileMode(QFileDialog::AnyFile);
    dialog.setAcceptMode(QFileDialog::AcceptSave);
    dialog.setNameFilter(tr("HTML files") + " (*.html)");
    dialog.setWindowTitle(
        tr("Export preview as raw HTML file",
           "\"Raw\" means that actually the html that was fed to the preview will be stored (the "
           "QTextBrowser modifies the html that it is showing)"));
    dialog.selectFile(QStringLiteral("preview.html"));
    int ret = dialog.exec();

    if (ret == QDialog::Accepted) {
        QString fileName = dialog.selectedFile();

        if (!fileName.isEmpty()) {
            if (QFileInfo(fileName).suffix().isEmpty()) {
                fileName.append(".html");
            }

            QFile file(fileName);

            qDebug() << "exporting raw preview html file: " << fileName;

            if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
                qCritical() << file.errorString();
                return;
            }
            QTextStream out(&file);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
            out.setCodec("UTF-8");
#endif
            out << _sourceHtml;
            file.flush();
            file.close();
            Utils::Misc::openFolderSelect(
                fileName, QStringLiteral("show-exported-preview-html-in-file-manager"));
        }
    }
}

// HtmlPreviewWidget implementation
HtmlPreviewWidget::HtmlPreviewWidget(QWidget *parent)
    : QWidget(parent),
      _htmlWidget(new HtmlPreviewWidgetInternal(this)),
      _searchWidget(new QLiteHtmlSearchWidget(_htmlWidget)) {
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(_htmlWidget);
    layout->addWidget(_searchWidget);

    // Set dark mode for the search widget based on settings
    SettingsService settings;
    const bool darkMode = settings.value(QStringLiteral("darkMode")).toBool();
    _searchWidget->setDarkMode(darkMode);

    // Handle disclosure links locally; forward ordinary links to the main window.
    connect(_htmlWidget, &HtmlPreviewWidgetInternal::anchorClicked, this, [this](const QUrl &url) {
        if (Utils::PreviewDetails::isToggleUrl(url)) {
            if (_details.toggle(url)) {
                const int scroll = verticalScrollBar()->value();
                _htmlWidget->setHtml(_details.renderedHtml());
                verticalScrollBar()->setValue(scroll);
            }
            return;
        }
        emit anchorClicked(url);
    });
}

void HtmlPreviewWidget::keyPressEvent(QKeyEvent *event) {
    if (event->key() == Qt::Key_Escape && _searchWidget->isVisible()) {
        _searchWidget->deactivate();
        event->accept();
    } else if ((event->key() == Qt::Key_F) && event->modifiers().testFlag(Qt::ControlModifier)) {
        _searchWidget->activate();
        event->accept();
    } else if (event->key() == Qt::Key_F3) {
        _searchWidget->doSearch(!event->modifiers().testFlag(Qt::ShiftModifier));
        event->accept();
    } else {
        QWidget::keyPressEvent(event);
    }
}

QLiteHtmlSearchWidget *HtmlPreviewWidget::searchWidget() { return _searchWidget; }

void HtmlPreviewWidget::setHtml(const QString &text, const QString &noteReference) {
    // Inject strikeout CSS so that <del> tags produced by the Markdown renderer
    // are displayed with a line-through decoration in QLiteHtml (issue #3466).
    // QLiteHtml's built-in master CSS has no rule for <del> or <s>, so without
    // this the strikethrough formatting from ~~text~~ would be lost in the preview.
    QString processed = text;
    const QString underlineCss =
        QStringLiteral("<style>u, u * { text-decoration: underline; }</style>");

    // Also target descendant elements (e.g. <a> links inside <del>) explicitly,
    // because CSS text-decoration is not an inherited property and the preview
    // stylesheet sets "a { text-decoration: none; }" which would otherwise win.
    const QString strikeoutCss =
        QStringLiteral("<style>del, s, del *, s * { text-decoration: line-through; }</style>");

    // QLiteHtml doesn't implement vertical-align for subscript and superscript,
    // so use relative positioning to preserve raw HTML <sub> and <sup> formatting.
    const QString scriptCss = QStringLiteral(
        "<style>sub, sup { font-size: 75%; line-height: 0; position: relative; "
        "vertical-align: baseline; } sup { bottom: 0.5em; } sub { top: 0.25em; }</style>");

    // Inject hr CSS so that horizontal rules use the "Horizontal rule" schema
    // color and render as a single line in QLiteHtml (issue #3466). The
    // built-in master CSS uses an inset border on all sides, which can appear
    // as a two-line beveled separator instead.
    const QColor hrColor = Utils::Schema::schemaSettings->getForegroundColor(
        MarkdownHighlighter::HighlighterState::HorizontalRule);
    const QString hrCss =
        QStringLiteral("<style>hr { border: 0; border-top: 1px solid %1; height: 0; }</style>")
            .arg(hrColor.name());

    const int headEnd = processed.indexOf(QStringLiteral("</head>"));
    if (headEnd != -1) {
        processed.insert(headEnd, underlineCss + strikeoutCss + scriptCss + hrCss);
    } else {
        // Fallback: prepend the style blocks if there is no <head> section
        processed.prepend(underlineCss + strikeoutCss + scriptCss + hrCss);
    }
    processed = Utils::Misc::parseTaskList(processed, true);
    _htmlWidget->setSourceHtml(processed);
    _details.setHtml(processed, noteReference);
    _htmlWidget->setHtml(_details.renderedHtml());
}

void HtmlPreviewWidget::setZoomFactor(qreal scale) { _htmlWidget->setZoomFactor(scale); }

qreal HtmlPreviewWidget::zoomFactor() const { return _htmlWidget->zoomFactor(); }

QString HtmlPreviewWidget::selectedText() const { return _htmlWidget->selectedText(); }

void HtmlPreviewWidget::scrollToAnchor(const QString &name) {
    // Expand collapsed <details> sections that contain the anchor, so there is something to
    // scroll to
    if (_details.revealAnchor(name)) {
        _htmlWidget->setHtml(_details.renderedHtml());
    }

    _htmlWidget->scrollToAnchor(name);
}

void HtmlPreviewWidget::setDefaultFont(const QFont &font) { _htmlWidget->setDefaultFont(font); }

QFont HtmlPreviewWidget::defaultFont() const { return _htmlWidget->defaultFont(); }

bool HtmlPreviewWidget::findText(const QString &text, QTextDocument::FindFlags flags,
                                 bool incremental, bool *wrapped) {
    return _htmlWidget->findText(text, flags, incremental, wrapped);
}

bool HtmlPreviewWidget::findText(const QRegularExpression &expression,
                                 QTextDocument::FindFlags flags, bool incremental, bool *wrapped) {
    return _htmlWidget->findText(expression, flags, incremental, wrapped);
}

QWidget *HtmlPreviewWidget::viewport() const { return _htmlWidget->viewport(); }

QScrollBar *HtmlPreviewWidget::verticalScrollBar() const {
    return _htmlWidget->verticalScrollBar();
}

QScrollBar *HtmlPreviewWidget::horizontalScrollBar() const {
    return _htmlWidget->horizontalScrollBar();
}

/**
 * Updates the viewport background color and search widget dark mode to match
 * the current schema/dark mode settings. Call this after a dark/light mode
 * switch before regenerating the note preview.
 */
void HtmlPreviewWidget::updateBackground() {
    _htmlWidget->viewport()->setStyleSheet(
        QStringLiteral("background-color: %1;")
            .arg(Utils::Schema::schemaSettings
                     ->getBackgroundColor(MarkdownHighlighter::HighlighterState::NoState)
                     .name()));

    SettingsService settings;
    const bool darkMode = settings.value(QStringLiteral("darkMode")).toBool();
    _searchWidget->setDarkMode(darkMode);
}

#endif
