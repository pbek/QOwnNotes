#ifndef TESTNOTES_H
#define TESTNOTES_H

// #include "basetestcase.h"
// #include "models/key-models/keyfactory.h"
#include <QObject>
#include <QUrl>
#include <QVariant>

#include "entities/note.h"
#include "entities/notefolder.h"
#include "entities/notesubfolder.h"

class TestNotes : public QObject {
    Q_OBJECT
   private:
    QString notesPath;
    QString noteFile;
    QString noteName;
    QString noteFileName;
    QVariant wikiLinkSupportSetting;
    QVariant noteEmbedSupportSetting;
    QVariant ensureEmptyLastLineSetting;
    QVariant useUNIXNewlineSetting;

    QString uniqueTestName(const QString &baseName) const;
    Note createTestNote(const QString &name, int noteSubFolderId = 0,
                        const QString &text = QString()) const;
    NoteSubFolder createTestNoteSubFolder(const QString &name, int parentId = 0) const;

   private Q_SLOTS:
    void initTestCase();
    void testFolderExpansionActions_data();
    void testFolderExpansionActions();
    void testNoteDragMimeData();
    void testNoteDragRejectsExternalDrops();
    void testNoteDragStartsWithoutConfirmation();
    void testNoteDropChoice_data();
    void testNoteDropChoice();
    void testNoteDragCursor();
    void testDirectoryCopy();
    void testCopiedNotePath();
    void cleanupTestCase();
    void testNoteCreating();
    void testQuickOpenNote();
    void testTagColorWithCachedSubfolderPath();
    void testNoteTabToolTips();
    void testNoteTabTagColors();
    void testNoteTabHoverHighlight();
    void testNoteTabMenuActions();
    void testEmojiDisplayName_data();
    void testEmojiDisplayName();
    void testResourceFileNames_data();
    void testResourceFileNames();
    void testMoveNoteWithSeveralLinksOnOneLine();
    void testMoveNoteWithLinksToOtherFolder();
    void testExportNoteWithEqualFileNames();
    void testResourceCopyContainment_data();
    void testResourceCopyContainment();
    void testNoteFileWritesStayInsideNoteFolder();
    void testExternalSymlinkPolicy();
    void testNewNoteTitleCleanup_data();
    void testNewNoteTitleCleanup();
    void testTrashRestoreRejectsUnsafeFileName();
    void testHtmlExportEmbedsOnlyImages();
    void testJoplinImportRejectsUnsafePaths();
    void testNoteEncryption();
    void testNoteDecryption();
    void testNoteDecryptionFail();
    void testNoteEncryptionWithFrontMatter_data();
    void testNoteEncryptionWithFrontMatter();
    void testDecryptLegacySplitFrontMatter();
    void testNoteEncryptionRejectsEmptyPassword();
    void testEncryptedSaveRejectsMissingPassword_data();
    void testEncryptedSaveRejectsMissingPassword();
    void testCryptoKeyExpiryKeepsUnlockedNote();
    void testFinalNewlineOnSave_data();
    void testFinalNewlineOnSave();
    void testNoteToMarkdownHtml();
    void testFrontMatterInTitleAndPreview();
    void testLatexMathPreview();
    void testLatexMathPreviewFallback();
    void testExportFontToMarkdownHtml();
    void testBareUrlsToMarkdownHtml();
    void testFootnotesToMarkdownHtml();
    void testMalformedUnderlineToMarkdownHtml();
    void testMarkdownImageDimensionsToHtml();
    void testSearchQueryStringListModes();
    void testSearchInNotesModes();
    void testFoldLatinAccents();
    void testAccentInsensitiveRegularExpressionPattern();
    void testSearchInNotesIgnoringAccents();
    void testLocalTrashTextSearch();

    /* Preview Syntax Highlighter Tests */
    void testMarkdownTildeCodeFenceToHtml();
    void testMarkdownBacktickCodeFenceToHtml();
    void testMarkdownRustCodeFenceToHtml();
    void testMarkdownYamlCodeFenceToHtml_data();
    void testMarkdownYamlCodeFenceToHtml();
    void testMarkdownReactCodeFenceToHtml_data();
    void testMarkdownReactCodeFenceToHtml();
    void testMarkdownSourceCodeFenceToHtml_data();
    void testMarkdownSourceCodeFenceToHtml();
    void testMarkdownCodeBlockPreviewPadding();
    void testCodeToHtmlConversionPython();
    void testCodeToHtmlConversionR();
    void testCodeToHtmlConversionJsx();
    void testCodeToHtmlConversionHashComment();
    void testCodeToHtmlConversionConsole();
    void testCodeToHtmlConversionSingleLineComment();
    void testCodeToHtmlConversionMultiLineComment();
    void testCodeToHtmlNumericLiterals();
    void testCodeToHtmlNumericEquations();
    void testCodeToHtmlStringLiterals();
    void testOctal();
    void testHex();
    void testHTMLescape();
    void testXmlHighlighterEscaping();

    /* Code block angle-bracket protection tests (issue #3084) */
    void testAngleBracketsInCodeBlocksNotConvertedToLinks();

    /* Nested fence tests (issue #2671) */
    void testBacktickBlockInsideTildeFenceNotDoubleHighlighted();
    void testBacktickBlockInsideIndentedCodeNotHighlighted();

    /* File URL handling tests (issue #3483) */
    void testPercentEncodedFileUrlUsesDecodedLocalPath();
    void testInternalFragmentUrlDetection();

    /* Wiki-link tests (issue #3512) */
    void testWikiLinkSupportDisabledLeavesPlainText();
    void testResolveWikiLinkPrefersCurrentSubfolderAndFindsNestedNotes();
    void testWikiLinkHtmlRenderingMarksResolvedAndBrokenLinks();
    void testWikiLinkCompletions();
    void testWikiLinkAliasCompletionsForSharedNames();
    void testWikiLinkAliasCompletionsInPreview_data();
    void testWikiLinkAliasCompletionsInPreview();
    void testWikiLinkAliasCompletionsAfterChanges();
    void testCalloutRendering_data();
    void testCalloutRendering();
    void testCalloutsKeepQuoteStructure_data();
    void testCalloutsKeepQuoteStructure();
    void testCalloutRenderingDisabled();
    void testCalloutStyle();
    void testNoteEmbedRendering();
    void testNoteLinkPreview();
    void testNoteLinkPreviewCancellation();
    void testNoteEmbedAndWikiLinkSettingsAreIndependent();
    void testNoteEmbedRefreshAndErrors();
    void testNoteEmbedSourceContext();
    void testQualifiedWikiLinksAreUpdatedOnSubfolderRename();
    void testWikiLinksShowInNoteRelations();

    /* Wiki-link backlink tests (issue #3535) */
    void testWikiLinkBacklinksShowInBacklinkPanel();
    void testUnlinkedMentionBoundariesAndOffsets();
    void testUnlinkedMentionsSkipLinksAndCode();
    void testUnlinkedMentionsRequestedOnlyWhenVisibleAndExpanded();

    /* Markdown link refactoring tests (issue #705) */
    void testMarkdownLinkTitleUpdatedOnNoteRename();

    /* Homepage suggestion API helper tests */
    void testBookmarkSuggestionsPrefixSubstringAndExact();
    void testBookmarkSuggestionsDeduplication();
    void testBookmarkSuggestionsMultiTokenAndOrderIndependent();
    void testBookmarkSuggestionsKeepNameUrlPairing();
    void testBookmarkSuggestionsIncludeMarkdownMetadata();
    void testBookmarkSuggestionsEmptyQuery();
    void testBookmarkSuggestionsLimitHandling();
    void testBookmarkSuggestionsResponseShape();

    /* Command snippet parsing tests */
    void testCommandSnippetsKeepNearestHeadingForCodeBlocks();

    /* Duplicate-title-collision fix (found via Joplin-import validation, not
     * import-specific -- affects any note creation/rename) */
    void testDuplicateTitleInNonActiveSubfolderGetsSuffixedNotOverwritten();
    void testDuplicateTitleInActiveSubfolderStillGetsSuffixed();
    void testRenameNoteFileToExistingNameInNonActiveSubfolder();
    void testEditingExistingNoteTitleToMatchAnotherNoteDestroysItsContent();

    /* Follow-up fixes for pbek's review comments on this PR */
    void testFetchByFileNameExcludesGivenNoteIdAmongDuplicates();
    void testCanWriteToNoteFileSucceedsWithoutReadPermission();

    /* Joplin-import image resource dedup, follow-up to #3726 */
    void testGetInsertMediaMarkdownReusesFileDespiteMimeExtensionMismatch();
    void testHandleImagesDoesNotOrphanRepeatedIdenticalImageTagInSameNote();
    void testHandleImagesTerminatesOnZeroByteResource();

    void testDeferredCurrentNoteSave_data();
    void testDeferredCurrentNoteSave();
    void testSavedViewPropertyWrite();
    void testSavedViewPropertyEditing();
    void testForcedReadWithUnchangedFileMetadata();
};

#endif    // TESTNOTES_H
