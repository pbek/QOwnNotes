#pragma once

#ifdef USE_QLITEHTML

#include <libraries/qlitehtml/src/qlitehtmlwidget.h>

#include <QNetworkAccessManager>
#include <QWidget>

#include "utils/previewdetails.h"

class QLiteHtmlSearchWidget;
class QScrollBar;

// Internal widget that handles the actual HTML rendering
class HtmlPreviewWidgetInternal final : public QLiteHtmlWidget {
    Q_OBJECT
   public:
    explicit HtmlPreviewWidgetInternal(QWidget *parent);
    void setSourceHtml(const QString &html) { _sourceHtml = html; }

   Q_SIGNALS:
    void anchorClicked(const QUrl &url);

   private:
    QByteArray resourceLoadCallBack(const QUrl &);
    void onContextMenuRequested(QPoint pos, const QUrl &linkUrl, const QUrl &imageUrl);
    void copyImageToClipboard(const QUrl &imageUrl);

    QNetworkAccessManager m_nam;
    QString _sourceHtml;

    void exportAsHTMLFile();
};

// Container widget that holds the HTML preview and search bar
class HtmlPreviewWidget final : public QWidget {
    Q_OBJECT
   public:
    HtmlPreviewWidget(QWidget *parent);
    void setHtml(const QString &text, const QString &noteReference = QString());
    QLiteHtmlSearchWidget *searchWidget();

    // Expose QLiteHtmlWidget methods
    void setZoomFactor(qreal scale);
    qreal zoomFactor() const;
    QString selectedText() const;
    void setDefaultFont(const QFont &font);
    QFont defaultFont() const;
    bool findText(const QString &text, QTextDocument::FindFlags flags, bool incremental,
                  bool *wrapped = nullptr);
    bool findText(const QRegularExpression &expression, QTextDocument::FindFlags flags,
                  bool incremental, bool *wrapped = nullptr);
    void scrollToAnchor(const QString &name);

    // Update background color and dark mode after a theme change
    void updateBackground();

    // Expose QAbstractScrollArea methods
    QWidget *viewport() const;
    QScrollBar *verticalScrollBar() const;
    QScrollBar *horizontalScrollBar() const;
    QUrl highlightedLink() const { return _highlightedLink; }

   Q_SIGNALS:
    void anchorClicked(const QUrl &url);
    void linkHighlighted(const QUrl &url);

   protected:
    void keyPressEvent(QKeyEvent *event) override;

   private:
    HtmlPreviewWidgetInternal *_htmlWidget;
    QLiteHtmlSearchWidget *_searchWidget;
    Utils::PreviewDetails _details;
    QUrl _highlightedLink;
};

#endif
