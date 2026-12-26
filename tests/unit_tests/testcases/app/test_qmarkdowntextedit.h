#ifndef TESTQMARKDOWNTEXTEDIT_H
#define TESTQMARKDOWNTEXTEDIT_H

#include <QObject>

class TestQMarkdownTextEdit : public QObject {
    Q_OBJECT

   private Q_SLOTS:
    void testEditorFontLigatures();
    void testConsecutiveTypingUsesSingleUndoStep();
    void testUpFromStartOfSecondLineMovesToFirstLine();
    void testEditingWrappedListDoesNotRestoreInvalidLayout();
    void testHangingIndentLinkHitTesting_data();
    void testHangingIndentLinkHitTesting();
    void testBareLinkHighlighting_data();
    void testBareLinkHighlighting();
    void testToPlainTextPreservesNoBreakSpaces();
    void testRCodeBlockHighlighting();
    void testRustCodeBlockHighlighting();
    void testReactCodeBlockHighlighting_data();
    void testReactCodeBlockHighlighting();
    void testReactCodeBlockRehighlightsEarlierLines();
    void testMarkdownCodeBlockHighlighting();
    void testMarkdownCodeBlockBasicSyntax();
    void testMarkdownCodeBlockRehighlightsEarlierLines();
    void testCalloutHighlighting_data();
    void testCalloutHighlighting();
    void testCalloutRehighlighting();
    void testCalloutHighlightingKeepsEachSchema();
    void testLatexMathHighlighting();
    void testLatexDisplayMathRehighlighting();
    void testCodeBlockLanguageAliases_data();
    void testCodeBlockLanguageAliases();
    void testCodeBlockInfoStrings();
    void testClosingCodeFence_data();
    void testClosingCodeFence();
    void testTripleBacktickInlineCode();
    void testDigitPrefixedIndentedCodeBlock();
    void testListMarkerPrefixedIndentedCodeBlock();
    void testIndentedNestedListIsNotCodeBlock();
    void testTildeSystemVerilogHighlighting();
    void testSqlCodeBlockHighlighting();
    void testForthCommentHighlighting();
    void testMultilineInlineHighlighting();
    void testMultilineInlineHighlightingDisabled();
    void testWhitespaceMarkerHighlighting();
    void testLinkedCheckBoxDetectionInReadOnlyEditor();
    void testPercentEncodedAttachmentLinkDetection();
    void testFootnoteNavigationAndHighlighting();
    void testAutoFormatTableAtCursor();
};

#endif    // TESTQMARKDOWNTEXTEDIT_H
