#pragma once

#include "codetohtmlconverter.h"
#include "libraries/qmarkdowntextedit/markdownhighlighter.h"

class ReactMarkdownHighlighter : public MarkdownHighlighter {
   public:
    explicit ReactMarkdownHighlighter(
        QTextDocument *document = nullptr,
        HighlightingOptions highlightingOptions = HighlightingOption::None);
    ~ReactMarkdownHighlighter() override;

   protected:
    void highlightBlock(const QString &text) override;
    void highlightReactCode(const QString &text);

   private:
    // Keep these between the library's language states and its tilde offset.
    enum { Jsx = 280, Tsx = 282 };
    struct Fence {
        QTextBlock opener;
        int first;
        int end;
        QVector<CodeToHtmlConverter::HighlightRange> ranges;
    };

    static bool isReactState(int state);
    static QTextBlock findOpener(QTextBlock block, int state);
    void cacheFence(const QTextBlock &opener, int state);
    void queueFenceRefresh(int position, int charsAdded);
    void refreshFences();

    Fence _fence{};
    QVector<QTextBlock> _pendingFences;
    QMetaObject::Connection _contentsConnection;
};
