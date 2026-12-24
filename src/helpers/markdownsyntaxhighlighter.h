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
    // Set the callout header formats that are shared by all highlighters.
    static void setCalloutFormats(const QString &schemaKey = QString());
    static QVector<QTextLayout::FormatRange> markdownCodeFormats(
        const QString &source, HighlightingOptions options = HighlightingOption::None);

   protected:
    void highlightBlock(const QString &text) override;
    void highlightMarkdownCode(const QString &text);
    void highlightReactCode(const QString &text);
    void highlightMath(const QString &text);
    void highlightCallout(const QString &text);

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

    // Keep these format keys distinct from the library's and our own block states.
    enum { CalloutNote = 74, CalloutTip = 75, CalloutWarning = 76 };
    struct CalloutHeader {
        QTextBlock block;
        int format;
        int start;
        int length;

        bool operator==(const CalloutHeader &other) const {
            return block == other.block && format == other.format && start == other.start &&
                   length == other.length;
        }
    };

    static bool isReactState(int state);
    static bool isMarkdownState(int state);
    static QTextBlock findOpener(QTextBlock block, int state);
    void cacheFence(const QTextBlock &opener, int state);
    void queueFenceRefresh(int position, int charsAdded);
    void refreshFences();
    void findCalloutHeaders();
    void queueCalloutRefresh();
    void refreshCallouts();

    Fence _fence{};
    QVector<QTextBlock> _pendingFences;
    QVector<CalloutHeader> _calloutHeaders;
    QVector<CalloutHeader> _highlightedCallouts;
    int _calloutRevision = -1;
    bool _hasCalloutSyntax = false;
    bool _calloutRefreshPending = false;
    QMetaObject::Connection _contentsConnection;
};
