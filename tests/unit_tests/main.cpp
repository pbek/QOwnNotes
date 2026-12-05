#include <QApplication>
#include <QTest>
#include <iostream>

#include "release.h"
#include "services/databaseservice.h"
#include "testcases/app/test_cryptoservice.h"
#include "testcases/app/test_fakevim.h"
#include "testcases/app/test_htmlentities.h"
#include "testcases/app/test_languagetool.h"
#include "testcases/app/test_layoutpresetwidget.h"
#include "testcases/app/test_markdownformattoolbar.h"
#include "testcases/app/test_metricsservice.h"
#include "testcases/app/test_navigationwidget.h"
#include "testcases/app/test_network.h"
#include "testcases/app/test_nextclouddeckdialog.h"
#include "testcases/app/test_nextclouddeckservice.h"
#include "testcases/app/test_notefolderdetection.h"
#include "testcases/app/test_notefrontmatter.h"
#include "testcases/app/test_notes.h"
#include "testcases/app/test_openaiservice.h"
#include "testcases/app/test_previewdetails.h"
#include "testcases/app/test_qmarkdowntextedit.h"
#include "testcases/app/test_savedpropertyview.h"
#include "testcases/app/test_script.h"
#include "testcases/app/test_searchwidgets.h"
#include "testcases/app/test_settingsservice.h"
#include "testcases/app/test_tagchipswidget.h"
#include "testcases/app/test_timepickerbutton.h"
#include "testcases/app/test_todosettingswidget.h"
#include "testcases/app/test_touchscrolling.h"
#include "testcases/app/test_utilsgit.h"
#include "testcases/app/test_utilsmisc.h"
#include "utils/schema.h"
#include "version.h"

// tests
int main(int argc, char *argv[]) {
    QApplication app(argc, argv);

    // Native macOS styling can crash while painting dialogs on headless platforms.
    if (QApplication::platformName() == QStringLiteral("minimal") ||
        QApplication::platformName() == QStringLiteral("offscreen")) {
        QApplication::setStyle(QStringLiteral("Fusion"));
    }

    QCoreApplication::setOrganizationDomain("PBE");
    QCoreApplication::setOrganizationName("PBE");
    QCoreApplication::setApplicationName("QOwnNotesTests");
    QCoreApplication::setApplicationVersion(QString(VERSION) + " " + QString(RELEASE));

    Utils::Schema::schemaSettings = new Utils::Schema::Settings();

    // Start every run with a fresh test database (it lives in the app data path of
    // "QOwnNotesTests", not the one of QOwnNotes), so rows left over by an aborted
    // or failed earlier run can't influence or crash the tests
    DatabaseService::removeDiskDatabase();

    int allTestsResult = 0 + QTest::qExec(new TestNotes(), argc, argv) +
                         QTest::qExec(new TestHTMLEntities(), argc, argv) +
                         QTest::qExec(new TestMetricsService(), argc, argv) +
                         QTest::qExec(new TestNavigationWidget(), argc, argv) +
                         QTest::qExec(new TestLayoutPresetWidget(), argc, argv) +
                         QTest::qExec(new TestSettingsService(), argc, argv) +
                         QTest::qExec(new TestTodoSettingsWidget(), argc, argv) +
                         QTest::qExec(new TestCryptoService(), argc, argv) +
                         QTest::qExec(new TestFakeVim(), argc, argv) +
                         QTest::qExec(new TestScript(), argc, argv) +
                         QTest::qExec(new TestNetwork(), argc, argv) +
                         QTest::qExec(new TestOpenAiService(), argc, argv) +
                         QTest::qExec(new TestNextcloudDeckService(), argc, argv) +
                         QTest::qExec(new TestNextcloudDeckDialog(), argc, argv) +
                         QTest::qExec(new TestTagChipsWidget(), argc, argv) +
                         QTest::qExec(new TestTimePickerButton(), argc, argv) +
                         QTest::qExec(new TestMarkdownFormatToolbar(), argc, argv) +
                         QTest::qExec(new TestQMarkdownTextEdit(), argc, argv) +
                         QTest::qExec(new TestSearchWidgets(), argc, argv) +
                         QTest::qExec(new TestTouchScrolling(), argc, argv) +
                         QTest::qExec(new TestUtilsGit(), argc, argv) +
                         QTest::qExec(new TestUtilsMisc(), argc, argv) +
                         QTest::qExec(new TestNoteFolderDetection(), argc, argv) +
                         QTest::qExec(new TestNoteFrontMatter(), argc, argv) +
                         QTest::qExec(new TestSavedPropertyView(), argc, argv) +
                         QTest::qExec(new TestPreviewDetails(), argc, argv) +
#ifdef LANGUAGETOOL_ENABLED
                         QTest::qExec(new TestLanguageTool(), argc, argv) +
#endif
                         0;

    delete Utils::Schema::schemaSettings;
    Utils::Schema::schemaSettings = nullptr;

    if (allTestsResult == 0)
        qDebug() << "[Tests PASS]";
    else
        qDebug() << "[Tests FAIL]";

    return (allTestsResult != 0) ? 1 : 0;
}
