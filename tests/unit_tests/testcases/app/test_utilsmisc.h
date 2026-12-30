#ifndef TESTUTILSMISC_H
#define TESTUTILSMISC_H

#include <QObject>

class TestUtilsMisc : public QObject {
    Q_OBJECT
   private Q_SLOTS:
    void initTestCase();
    void testDebugInformationAnonymizesConnectionNameAndMail();
    void testDebugInformationAnonymizesCloudAndCalendarDetails();
    void testRemoveIfStartsWith();
    void testRemoveIfEndsWith();
    void testPrependIfDoesNotStartWith();
    void testAppendIfDoesNotEndWith();
    void testStartDetachedProcess();
    void testPrepareRestartApplicationArguments();
    void testShorten();
    void testCycleTextCase();
    void testHtmlToMarkdown();
    void testHtmlToMarkdownTables();
    void testHtmlToMarkdownTableSpecialChars();
    void testHtmlToMarkdownImages();
    void testHtmlToMarkdownSimilarTagNames();
    void testHtmlToMarkdownLinks();
    void testHtmlToMarkdownCodeBlocks();
    void testHtmlToMarkdownEntities();
    void testReplaceRemoteMarkdownImages();
    void testParseTaskList();
    void testToggleCheckboxesDoesNotCreateCheckboxListItems();
    void testSetCheckboxState();
    void testUnescapeHtml();
    void testHtmlSpecialChars();
    void testToHumanReadableByteSize();
    void testTransformEvernoteImportCodeBlock();
    void testTransformEvernoteImportCodeBlock2();
    void testTransformEvernoteImportRussian();
    void testTransformEvernoteImportHyperlinks();
    void testGetBaseUrlFromUrlString();
    void testCreateAbsolutePathsInHtml();
    void testDetectFileFormatTxt();
    void testDetectFileFormatJson();
    void testDetectFileFormatXml();
    void testDetectFileFormatXmlWithoutDeclaration();
    void testDetectFileFormatHtml();
    void testDetectFileFormatCsv();
    void testDetectFileFormatIni();
    void testDetectFileFormatNix();
    void testDetectFileFormatYaml();
    void testDetectFileFormatSql();
    void testDetectFileFormatJavaScript();
    void testDetectFileFormatEdgeCases();
    void testFindAvailableFileNameOverrideSuffix();
    void testIsSafeFileName_data();
    void testIsSafeFileName();
    void testIsSafeRelativePath_data();
    void testIsSafeRelativePath();
    void testPathContainment();
    void testDocumentForPDFExport_data();
    void testDocumentForPDFExport();
};

#endif    // TESTUTILSMISC_H
