#pragma once

#include <QTextLayout>
#include <memory>

#include "codetohtmlconverter.h"
#include "libraries/qmarkdowntextedit/markdownhighlighter.h"

class MarkdownSyntaxHighlighter : public MarkdownHighlighter {
   public:
    explicit MarkdownSyntaxHighlighter(
        QTextDocument *document = nullptr,
        HighlightingOptions highlightingOptions = HighlightingOption::None);
    ~MarkdownSyntaxHighlighter() override;

    static std::unique_ptr<MarkdownHighlighter> createScratchHighlighter(
        QTextDocument &document, HighlightingOptions options = HighlightingOption::None);
    static QVector<QTextLayout::FormatRange> markdownCodeFormats(
        const QString &source, HighlightingOptions options = HighlightingOption::None);

   protected:
    void highlightBlock(const QString &text) override;
    void highlightMarkdownCode(const QString &text);
    void highlightReactCode(const QString &text);
    void highlightMath(const QString &text);

   private:
    // Keep display math distinct from the library's inline and code block states.
    static constexpr int DisplayMath = 72;
    void formatMath(const QString &text, int start, int length);

    // Keep these between the library's language states and its tilde offset.
    enum { Jsx = 280, Tsx = 282, Markdown = 284 };
    struct Fence {
        QTextBlock opener;
        int first;
        int end;
        QVector<CodeToHtmlConverter::HighlightRange> ranges;
        QString marker;
        QVector<QTextLayout::FormatRange> markdownRanges;
    };

    static bool isReactState(int state);
    static bool isMarkdownState(int state);
    static QTextBlock findOpener(QTextBlock block, int state);
    void cacheFence(const QTextBlock &opener, int state);
    void queueFenceRefresh(int position, int charsAdded);
    void refreshFences();

    Fence _fence{};
    QVector<QTextBlock> _pendingFences;
    QMetaObject::Connection _contentsConnection;
};
