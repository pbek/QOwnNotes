/*
 * Copyright (c) 2014-2026 Patrizio Bekerle -- <patrizio@bekerle.com>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; version 2 of the License.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License
 * for more details.
 *
 */

#include "mainwindow.h"

#include <dialogs/actiondialog.h>
#include <dialogs/attachmentdialog.h>
#include <dialogs/dictionarymanagerdialog.h>
#include <dialogs/evernoteimportdialog.h>
#include <dialogs/filedialog.h>
#include <dialogs/imagedialog.h>
#include <dialogs/joplinimportdialog.h>
#include <dialogs/localtrashdialog.h>
#include <dialogs/nextclouddeckdialog.h>
#include <dialogs/notebookmarkdialog.h>
#include <dialogs/notedialog.h>
#include <dialogs/scriptrepositorydialog.h>
#include <dialogs/sharedialog.h>
#include <dialogs/tabledialog.h>
#include <dialogs/tagadddialog.h>
#include <diff_match_patch.h>
#include <entities/notefolder.h>
#include <entities/notesubfolder.h>
#include <entities/tag.h>
#include <entities/trashitem.h>
#include <helpers/clientproxy.h>
#include <helpers/fakevimproxy.h>
#include <helpers/flowlayout.h>
#include <helpers/toolbarcontainer.h>
#include <libraries/qtwaitingspinner/waitingspinnerwidget.h>
#include <services/cryptoservice.h>
#include <services/notificationservice.h>
#include <services/scriptingservice.h>
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
#include <services/xdgglobalshortcutmanager.h>
#endif
#ifdef Q_OS_LINUX
#include <managers/krunnermanager.h>
#include <services/plasmaactivityservice.h>
#endif
#ifdef QON_KDE_INTEGRATION
#include <services/kdeglobalshortcutmanager.h>
#include <services/kdesharemenu.h>
#endif
#include <utils/git.h>
#include <utils/gui.h>
#include <utils/listutils.h>
#include <utils/mathpreview.h>
#include <utils/misc.h>
#include <utils/schema.h>
#include <utils/startuptiming.h>
#include <widgets/documentoverviewwidget.h>
#include <widgets/logwidget.h>
#include <widgets/notefilepathlabel.h>
#include <widgets/notepropertieswidget.h>
#include <widgets/notesubfoldertree.h>
#include <widgets/notetreewidgetitem.h>
#include <widgets/savedpropertyviewswidget.h>

#include <QAbstractEventDispatcher>
#include <QActionGroup>
#include <QClipboard>
#include <QColorDialog>
#include <QCompleter>
#include <QCoreApplication>
#include <QDebug>
#include <QDesktopServices>
#include <QDir>
#include <QDirIterator>
#include <QDockWidget>
#include <QElapsedTimer>
#include <QFile>
#include <QFontInfo>
#include <QFontMetricsF>
#include <QGraphicsView>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QJSEngine>
#include <QJSValueIterator>
#include <QKeyEvent>
#include <QKeySequence>
#include <QListWidgetItem>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPageSetupDialog>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPrintDialog>
#include <QPrinter>
#include <QProgressDialog>
#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QRegularExpression>
#include <QRegularExpressionMatch>
#include <QRegularExpressionMatchIterator>
#include <QScopedValueRollback>
#include <QScreen>
#include <QScrollBar>
#include <QSet>
#include <QShortcut>
#include <QSplitter>
#include <QSystemTrayIcon>
#include <QTemporaryFile>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocumentFragment>
#include <QTextLength>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidgetItem>
#include <QUuid>
#include <QVBoxLayout>
#include <QWidgetAction>
#include <QtConcurrent>
#include <QtSql/QSqlDatabase>
#include <libraries/qttoolbareditor/src/toolbar_editor.hpp>
#include <memory>
#include <utility>

#include "build_number.h"
#include "dialogs/aboutdialog.h"
#include "dialogs/commandbar.h"
#include "dialogs/issueassistantdialog.h"
#include "dialogs/linkdialog.h"
#include "dialogs/notediffdialog.h"
#include "dialogs/passworddialog.h"
#include "dialogs/quickopennotedialog.h"
#include "dialogs/serverbookmarksimportdialog.h"
#include "dialogs/settingsdialog.h"
#include "dialogs/storedattachmentsdialog.h"
#include "dialogs/storedimagesdialog.h"
#include "dialogs/tododialog.h"
#include "dialogs/trashdialog.h"
#include "dialogs/versiondialog.h"
#include "entities/calendaritem.h"
#include "helpers/qownnotesmarkdownhighlighter.h"
#include "libraries/fakevim/fakevim/fakevimactions.h"
#include "libraries/fakevim/fakevim/fakevimhandler.h"
#include "libraries/sonnet/src/core/speller.h"
#include "release.h"
#include "services/databaseservice.h"
#ifdef LANGUAGETOOL_ENABLED
#include "services/languagetoolchecker.h"
#endif
#include "services/cloudservice.h"
#include "services/mcpservice.h"
#include "services/metricsservice.h"
#include "services/nextclouddeckservice.h"
#include "services/openaiservice.h"
#include "services/screenshotscenario.h"
#include "services/settingsservice.h"
#include "services/updateservice.h"
#include "services/webappclientservice.h"
#include "services/websocketserverservice.h"
#include "ui_mainwindow.h"
#include "utils/urlhandler.h"
#include "version.h"
#include "widgets/filenavigationwidget.h"
#include "widgets/htmlpreviewwidget.h"
#include "widgets/notelinkpreview.h"
#include "widgets/noterelationscene.h"
#include "widgets/qownnotesmarkdowntextedit.h"

// Manager includes
#include "managers/aitoolbarmanager.h"
#include "managers/distractionfreemanager.h"
#include "managers/exportprintmanager.h"
#include "managers/layoutmanager.h"
#include "managers/mediainsertionmanager.h"
#include "managers/navigationmanager.h"
#include "managers/noteencryptionmanager.h"
#include "managers/noteindexmanager.h"
#include "managers/noteoperationsmanager.h"
#include "managers/notetabmanager.h"
#include "managers/notetreemanager.h"
#include "managers/searchfiltermanager.h"
#include "managers/spellcheckmanager.h"
#include "managers/systemtraymanager.h"
#include "managers/tagmanager.h"

namespace {
QKeySequence shortcutFromSettings(const QString &shortcut) {
    if (shortcut.isEmpty()) {
        return QKeySequence();
    }

    QKeySequence sequence(shortcut, QKeySequence::PortableText);

    if (sequence.isEmpty()) {
        sequence = QKeySequence(shortcut, QKeySequence::NativeText);
    }

    return sequence;
}

QString webAppClientServiceSettingsKey() {
    return QStringList{
        Utils::Misc::isWebAppSupportEnabled() ? QStringLiteral("1") : QStringLiteral("0"),
        WebAppClientService::getServerUrl(), WebAppClientService::getOrGenerateToken(),
        WebAppClientService::getOrGenerateConnectionName()}
        .join(QChar::LineFeed);
}
}    // namespace

static MainWindow *s_self = nullptr;

struct FileWatchDisabler {
    FileWatchDisabler(MainWindow *mw) : _mainWindow(mw) {
        Q_ASSERT(mw);
        QObject::disconnect(&mw->noteDirectoryWatcher, nullptr, nullptr, nullptr);
    }

    ~FileWatchDisabler() {
        Q_ASSERT(_mainWindow);
        _mainWindow->connectFileWatcher(/*delayed = */ true);
    }

   private:
    MainWindow *const _mainWindow = nullptr;
};

MainWindow::MainWindow(QWidget *parent, StartupTiming *startupTiming) : QMainWindow(parent) {
    // static reference to us
    s_self = this;
    ui = new Ui::MainWindow;

    StartupTiming::measure(startupTiming, &StartupTiming::uiSetup, [this] { ui->setupUi(this); });
    const auto updateEmbedAction = [this] {
        ui->actionInsert_note_embed->setVisible(Note::isNoteEmbedSupportEnabled());
    };
    updateEmbedAction();
    connect(this, &MainWindow::settingsChanged, this, updateEmbedAction);
    ui->noteTextEdit->initializeMarkdownLsp();
    ui->encryptedNoteTextEdit->initializeMarkdownLsp();

    _logWidget = new LogWidget(this);
    connect(this, &MainWindow::log, _logWidget, &LogWidget::log);

    // use our custom log handler
    qInstallMessageHandler(LogWidget::logMessageOutput);

    // Instantiate manager classes
    _spellCheckManager = new SpellCheckManager(this, ui, this);
    _exportPrintManager = new ExportPrintManager(this, ui, this);
    _noteEncryptionManager = new NoteEncryptionManager(this, ui, this);
    _distractionFreeManager = new DistractionFreeManager(this, ui, this);
    _noteTabManager = new NoteTabManager(this, ui, this);
    _noteTreeManager = new NoteTreeManager(this, ui, this);
    _tagManager = new TagManager(this, ui, this);
    _noteOperationsManager = new NoteOperationsManager(this, ui, this);
    for (NoteDragTreeWidget *tree :
         {static_cast<NoteDragTreeWidget *>(ui->noteTreeWidget),
          static_cast<NoteDragTreeWidget *>(ui->noteSubFolderTreeWidget)}) {
        connect(tree, &NoteDragTreeWidget::saveRequested, this,
                &MainWindow::storeUpdatedNotesToDisk);
        connect(tree, &NoteDragTreeWidget::moveRequested, this,
                [this, tree](const QVector<int> &noteIds, const QVector<int> &folderIds,
                             int destinationId) {
                    const NoteSubFolder destination = NoteSubFolder::fetch(destinationId);
                    if (destinationId != 0 && !destination.isFetched()) {
                        return;
                    }
                    // Move loose notes first; moving folders rebuilds both trees immediately.
                    _noteOperationsManager->moveNotesToNoteSubFolder(destination, noteIds);
                    NoteSubFolderTree::moveNoteSubFoldersToParent(tree, destinationId, folderIds);
                });
        connect(tree, &NoteDragTreeWidget::copyRequested, this,
                [this, tree](const QVector<int> &noteIds, const QVector<int> &folderIds,
                             int destinationId) {
                    const NoteSubFolder destination = NoteSubFolder::fetch(destinationId);
                    if (destinationId != 0 && !destination.isFetched()) {
                        return;
                    }
                    _noteOperationsManager->copyNotesToNoteSubFolder(destination, noteIds);
                    NoteSubFolderTree::copyNoteSubFoldersToParent(tree, destinationId, folderIds);
                });
    }
    _noteIndexManager = new NoteIndexManager(this, ui, this);
    _searchFilterManager = new SearchFilterManager(this, ui, this);
    _mediaInsertionManager = new MediaInsertionManager(this, ui, this);
    _navigationManager = new NavigationManager(this, ui, this);
    _layoutManager = new LayoutManager(this, ui, this);
    SettingsService settings;

    // Disable note editing if the user has set the start in read-only mode
    // and read-only mode feature is enabled
    if (Utils::Misc::isReadOnlyModeEnabled() &&
        settings.value(QStringLiteral("startInReadOnlyMode")).toBool()) {
        settings.setValue(QStringLiteral("allowNoteEditing"), false);
    }

    const QString configuredCentralWidget =
        settings.value(QStringLiteral("centralWidget")).toString();
    _notePreviewIsCentralWidget = configuredCentralWidget == QLatin1String("note-preview");
    _noteEditIsCentralWidget =
        configuredCentralWidget == QLatin1String("note-edit") ||
        (configuredCentralWidget.isEmpty() &&
         settings.value(QStringLiteral("noteEditIsCentralWidget"), true).toBool());

    ui->noteEditTabWidget->setTabBarAutoHide(true);
    ui->noteEditTabWidget->setTabsClosable(
        !settings.value(QStringLiteral("hideTabCloseButton")).toBool());
    ui->noteEditTabWidget->tabBar()->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui->noteEditTabWidget->tabBar(), &QWidget::customContextMenuRequested, _noteTabManager,
            &NoteTabManager::showNoteEditTabWidgetContextMenu);
    Utils::Gui::installNoteTabToolTips(ui->noteEditTabWidget);
    _noteTabManager->setupTabPicker();
    _noteTabManager->setupTabPositionActions();
    _noteTabManager->applySettings();
    connect(this, &MainWindow::settingsChanged, _noteTabManager, &NoteTabManager::applySettings);
    connect(_tagManager, &TagManager::noteTagColorsMayHaveChanged, _noteTabManager,
            &NoteTabManager::scheduleTagColorRefresh);

    // Set the two shortcuts for the "increase note text size" action
    const QList<QKeySequence> shortcuts = {QKeySequence(Qt::CTRL | Qt::Key_Plus),
                                           QKeySequence(Qt::CTRL | Qt::Key_Equal)};
    ui->action_Increase_note_text_size->setShortcuts(shortcuts);

    initTreeWidgets();

    initNotePreviewAndTextEdits();

    setWindowIcon(getSystemTrayIcon());

    // initialize the layout combo box
    _layoutManager->initLayoutComboBox();

#ifdef Q_OS_MAC
    // set another shortcut for delete line under macOS
    ui->actionDelete_line->setShortcut(QKeySequence(QStringLiteral("Ctrl+Backspace")));
    ui->actionDelete_word->setShortcut(QKeySequence(QStringLiteral("Alt+Backspace")));

    // set another shortcut for the full-screen mode
    ui->actionToggle_fullscreen->setShortcut(QKeySequence(QStringLiteral("Ctrl+F11")));
#endif

    _noteViewIsRegenerated = false;
    _searchLineEditFromCompleter = false;
    _isNotesDirectoryWasModifiedDisabled = false;
    _isNotesWereModifiedDisabled = false;
    _isDefaultShortcutInitialized = false;
    _showNotesFromAllNoteSubFolders = showNotesFromAllNoteSubFolders();
    _noteFolderDockWidgetWasVisible = true;
    _noteSubFolderDockWidgetVisible = true;
    _noteExternallyRemovedCheckEnabled = true;
    _readOnlyButton = new QPushButton(this);
    _webAppStatusButton = new QPushButton(this);
    _lastNoteSelectionWasMultiple = false;
    _webSocketServerService = nullptr;
    _webAppClientService = nullptr;
    _mcpService = nullptr;
    _closeEventWasFired = false;
    _useNoteFolderButtons = settings.value("useNoteFolderButtons").toBool();

    this->setWindowTitle(QStringLiteral("QOwnNotes - version ") + QStringLiteral(VERSION) +
                         QStringLiteral(" - build ") + QString::number(BUILD));

    ClientProxy proxy;
    // refresh the Qt proxy settings
    proxy.setupQtProxyFromSettings();

    auto *sorting = new QActionGroup(this);
    sorting->addAction(ui->actionAlphabetical);
    sorting->addAction(ui->actionBy_date);

    auto *sortingOrder = new QActionGroup(this);
    sortingOrder->addAction(ui->actionAscending);
    sortingOrder->addAction(ui->actionDescending);
    sortingOrder->setExclusive(true);

    // hide the encrypted note text edit by default
    ui->encryptedNoteTextEdit->hide();
    ui->multiSelectActionFrame->hide();

    // initialize the tag button scroll area
    initTagButtonScrollArea();

    // initialize the toolbars
    initToolbars();

    // Initialize the Redo action as disabled (no action to redo yet)
    ui->actionRedo_action->setEnabled(false);

    if (!settings.value(QStringLiteral("guiFirstRunInit")).toBool()) {
        // hide the custom action toolbar initially
        _customActionToolbar->hide();
        settings.setValue(QStringLiteral("guiFirstRunInit"), true);
    }

#ifdef Q_OS_MAC
    // add some different shortcuts for the note history on the mac
    ui->action_Back_in_note_history->setShortcut(Qt::CTRL | Qt::ALT | Qt::Key_Left);
    ui->action_Forward_in_note_history->setShortcut(Qt::CTRL | Qt::ALT | Qt::Key_Right);

    // add another shortcut for the auto-completer
    ui->actionAutocomplete->setShortcut(Qt::META | Qt::Key_Space);

    // add another shortcut for inserting media
    ui->actionPaste_image->setShortcut(Qt::CTRL | Qt::ALT | Qt::Key_V);
#endif

    _autoReadOnlyModeTimer = new QTimer(this);
    _autoReadOnlyModeTimer->setSingleShot(true);
    connect(_autoReadOnlyModeTimer, &QTimer::timeout, this, &MainWindow::autoReadOnlyModeTimerSlot);

    _noteViewUpdateTimer = new QTimer(this);
    _noteViewUpdateTimer->setSingleShot(true);
    connect(_noteViewUpdateTimer, &QTimer::timeout, this, &MainWindow::noteViewUpdateTimerSlot);

    // setup the update available button
    setupStatusBarWidgets();

    // read the settings (shortcuts have to be defined before that)
    StartupTiming::measure(startupTiming, &StartupTiming::settings, [this] { readSettings(); });

    // do a bit more styling
    initStyling();

    // initialize the dock widgets
    initDockWidgets();

    // Delete the OpenAiService instance again, so we can add backends after the scripts are loaded
    // by initScriptingEngine()
    OpenAiService::deleteInstance();

    // Show notifications in the status bar if there is no notification service or tray,
    // connected before the scripting engine, so scripts can already show notifications
    connect(NotificationService::instance(), &NotificationService::statusMessageRequested, this,
            [this](const QString &message) {
                showStatusBarMessage(message, QStringLiteral("🔔"), 10000);
            });

#ifdef QON_KDE_INTEGRATION
    initKdeShareMenus();
#endif

    // initialize the scripting engine
    // initDockWidgets() has to be called before that so the scripting dock
    // widget is already in place
    StartupTiming::measure(startupTiming, &StartupTiming::scripts,
                           [this] { initScriptingEngine(); });

    // Reload the OpenAI controls after the scripting engine is initialized,
    // so that scripts can add custom backends
    _aiToolbarManager->reloadOpenAiControls();

    // we need to init global shortcuts after the scriptengine is initialized
    // in case there are global shortcuts for custom actions
    // https://github.com/pbek/QOwnNotes/issues/2530
    initGlobalKeyboardShortcuts();

    // restore toolbars
    // initDockWidgets() has to be called first so panel checkboxes can be
    // used in toolbars
    restoreToolbars();

    QTimer::singleShot(isMaximized() || isFullScreen() ? 600 : 0, this,
                       [this]() { checkAiToolbarConfiguration(false); });

    // update the layout menu and combobox entries again after
    // restoreToolbars() to fill the layout combo box again
    _layoutManager->updateLayoutLists();

    // Instantiate the system tray manager
    _systemTrayManager = new SystemTrayManager(this, ui, showSystemTray, this);
    _systemTrayManager->createSystemTrayIcon();

    const bool noteListLoaded = _noteIndexManager->buildNotesIndexAndLoadNoteDirectoryList(
        false, false, false, {}, startupTiming);

    this->noteDiffDialog = new NoteDiffDialog();

    // look if we need to save something every 10 sec (default)
    this->noteSaveTimer = new QTimer(this);
    connect(this->noteSaveTimer, &QTimer::timeout, this, &MainWindow::storeUpdatedNotesToDisk);

    this->noteSaveTimer->start(this->noteSaveIntervalTime * 1000);

    // look if we need update the note view every two seconds
    _noteViewUpdateTimer->start(2000);

    // commit changes from the current note folder to git every 30 sec
    gitCommitCurrentNoteFolder();
    _gitCommitTimer = new QTimer(this);
    connect(_gitCommitTimer, &QTimer::timeout, this, &MainWindow::gitCommitCurrentNoteFolder);
    _gitCommitTimer->start(_gitCommitInterval * 1000);

    // set last heartbeat in the past, so it gets called the first time
    _lastHeartbeat = QDateTime::currentDateTime().addDays(-1);

    // do some stuff periodically
    this->_frequentPeriodicTimer = new QTimer(this);
    connect(this->_frequentPeriodicTimer, &QTimer::timeout, this,
            &MainWindow::frequentPeriodicChecker);
    this->_frequentPeriodicTimer->start(60000);

    connectFileWatcher();

    ui->searchLineEdit->installEventFilter(this);
    ui->noteTreeWidget->installEventFilter(this);

    ui->tagTreeWidget->installEventFilter(this);
    ui->noteEditTabWidget->tabBar()->installEventFilter(this);

    // init the saved searches completer
    initSavedSearchesCompleter();

    // called now in readSettingsFromSettingsDialog() line 494
    // set the edit mode for the note text edit
    // this->setNoteTextEditMode(true);

    // load the note folder list in the menu
    this->loadNoteFolderListMenu();

#ifdef Q_OS_LINUX
    // React to KDE Plasma activity changes, deferred so the layout and
    // note folder are fully restored before the current activity is applied
    QTimer::singleShot(500, this, [this]() { initPlasmaActivityService(); });

    // Offer the notes in KDE Plasma's KRunner search, if its plugin file is installed
    _krunnerManager = new KRunnerManager(this, this);
#endif

    // Keep panel initialization synchronous, but don't rebuild an already loaded note list.
    // See: https://github.com/pbek/QOwnNotes/issues/2309
    // See: https://github.com/pbek/QOwnNotes/issues/2319
    updateNoteSortActions();
    if (!noteListLoaded) {
        StartupTiming::measure(startupTiming, &StartupTiming::noteList,
                               [this] { loadNoteDirectoryList(); });
    }
    reloadNoteSubFolderTree();

    this->updateService = new UpdateService(this);
    this->updateService->checkForUpdates(UpdateService::AppStart);

    // expire trashed items
    TrashItem::expireItems();

    // update the current folder tooltip
    updateCurrentFolderTooltip();

    // show the app metrics notification if not already shown
    showAppMetricsNotificationIfNeeded();

    frequentPeriodicChecker();

    // set up the shortcuts for the note bookmarks
    setupNoteBookmarkShortcuts();

    // restore the distraction free mode
    _distractionFreeManager->restoreDistractionFreeMode();

    // add action tracking
    connect(ui->menuBar, &QMenuBar::triggered, this, &MainWindow::trackAction);

    // set "show toolbar" menu item checked/unchecked
    const QSignalBlocker blocker(ui->actionShow_toolbar);
    {
        Q_UNUSED(blocker)
        ui->actionShow_toolbar->setChecked(isToolbarVisible());
    }

    const auto toolbars = findChildren<QToolBar *>();
    for (QToolBar *toolbar : toolbars) {
        connect(toolbar, &QToolBar::visibilityChanged, this, &MainWindow::toolbarVisibilityChanged);

        // Store the current layout when a toolbar is moved (docked/undocked)
        connect(toolbar, &QToolBar::topLevelChanged, this, [this]() { storeCurrentLayout(); });
    }

    // set the action group for the width selector of the distraction free mode
    auto *dfmEditorWidthActionGroup = new QActionGroup(this);
    dfmEditorWidthActionGroup->addAction(ui->actionEditorWidthNarrow);
    dfmEditorWidthActionGroup->addAction(ui->actionEditorWidthMedium);
    dfmEditorWidthActionGroup->addAction(ui->actionEditorWidthWide);
    dfmEditorWidthActionGroup->addAction(ui->actionEditorWidthFull);
    dfmEditorWidthActionGroup->addAction(ui->actionEditorWidthCustom);
    dfmEditorWidthActionGroup->setExclusive(true);

    connect(dfmEditorWidthActionGroup, &QActionGroup::triggered, _distractionFreeManager,
            &DistractionFreeManager::dfmEditorWidthActionTriggered);

    setAcceptDrops(true);

    // act on position clicks in the navigation widget
    connect(ui->navigationWidget, &NavigationWidget::positionClicked, this,
            &MainWindow::onNavigationWidgetPositionClicked);
    // act on heading renames in the navigation widget
    connect(ui->navigationWidget, &NavigationWidget::headingRenamed, this,
            &MainWindow::onNavigationWidgetHeadingRenamed);
    connect(ui->fileNavigationWidget, &FileNavigationWidget::positionClicked, this,
            &MainWindow::onFileNavigationWidgetPositionClicked);
    connect(ui->backlinkWidget, &BacklinkWidget::noteClicked, this,
            &MainWindow::onBacklinkWidgetNoteClicked);

    // reloads all tasks from the ownCloud server
    reloadTodoLists();

    // create a timer to load all tasks every 10min
    _todoListTimer = new QTimer(this);
    connect(_todoListTimer, &QTimer::timeout, this, &MainWindow::reloadTodoLists);
    _todoListTimer->start(600000);

    // set up the soft-wrap checkbox
    const QSignalBlocker blocker2(ui->actionUse_softwrap_in_note_editor);
    Q_UNUSED(blocker2)
    ui->actionUse_softwrap_in_note_editor->setChecked(
        settings.value(QStringLiteral("useSoftWrapInNoteEditor"), true).toBool());

    // initialize the editor soft wrapping
    initEditorSoftWrap();

    // check if user has set cloud settings
    MetricsService::instance()->sendEventIfEnabled(
        QStringLiteral("app/has-cloud-settings"), QStringLiteral("app"),
        QStringLiteral("has cloud settings"),
        CloudService::hasCloudSettings() ? QStringLiteral("yes") : QStringLiteral("no"));

    // send an event for counting the editor color schemes
    const int schemaCount =
        settings.value(QStringLiteral("Editor/ColorSchemes")).toStringList().count();
    MetricsService::instance()->sendEventIfEnabled(
        QStringLiteral("app/editor-color-schema-count"), QStringLiteral("editor"),
        QStringLiteral("editor color schema count"),
        QString::number(schemaCount) + QStringLiteral(" schemas"), schemaCount);

    _actionDialog = nullptr;
    _commandBar = nullptr;
    _todoDialog = nullptr;
    _storedImagesDialog = nullptr;
    _storedAttachmentsDialog = nullptr;
    _issueAssistantDialog = nullptr;

    // restore the note tabs
    Utils::Gui::restoreNoteTabs(ui->noteEditTabWidget, ui->noteEditTabWidgetLayout);

    if (isInDistractionFreeMode()) {
        ui->noteEditTabWidget->tabBar()->hide();
    }

    // restore the note history of the current note folder
    noteHistory.restoreForCurrentNoteFolder();

    if (settings.value(QStringLiteral("restoreLastNoteAtStartup"), true).toBool()) {
        // try to restore the last note before the app was quit
        // if that fails jump to the first note
        // we do that with a timer, because otherwise the scrollbar will not be
        // restored correctly, because the maximum position of the scrollbar is
        // 0
        QTimer::singleShot(250, this, SLOT(restoreActiveNoteHistoryItem()));
    }

    // wait some time for the tagTree to get visible, if selected, and apply
    // last selected tag search
    QTimer::singleShot(250, this, SLOT(filterNotesByTag()));

    // attempt to check the api app version
    startAppVersionTest();

#ifndef Q_OS_MAC
    // attempt to quit the application when a logout is initiated
    connect(qApp, &QApplication::commitDataRequest, this, &MainWindow::on_action_Quit_triggered);
#else
    // Avoid re-entering the Cocoa quit flow on macOS during session shutdown, see #3546.
    // Still mark shutdown so closeEvent doesn't minimize to the menu bar item and block logout.
    connect(qApp, &QApplication::commitDataRequest, this,
            [] { qApp->setProperty("appIsShuttingDown", true); });
#endif

    // Register the LogWidget::LogType type so showStatusBarMessage there doesn't throw a warning,
    // like this: `QMetaMethod::invoke: Unable to handle unregistered datatype 'LogWidget::LogType'`
    qRegisterMetaType<LogWidget::LogType>("LogWidget::LogType");

    automaticScriptUpdateCheck();

    // trigger cli parameter menu action if there was any set
    triggerStartupMenuAction();

    resizeTagTreeWidgetColumnToContents();

    // check if we want to start the application hidden
    initShowHidden();

    // Update the ignored click url regexps for the note text edits
    ui->encryptedNoteTextEdit->updateIgnoredClickUrlRegexps();
    ui->noteTextEdit->updateIgnoredClickUrlRegexps();
    ScreenshotScenario::initialize(this);
}

void MainWindow::initTreeWidgets() {
    connect(ui->noteSubFolderTreeWidget, &NoteSubFolderTree::multipleSubfoldersSelected, this,
            &MainWindow::onMultipleSubfoldersSelected);
    connect(ui->noteSubFolderTreeWidget, &NoteSubFolderTree::currentSubFolderChanged, this,
            &MainWindow::onCurrentSubFolderChanged);
    // The active note folder can switch the note list between flat and tree modes.
    connect(ui->noteTreeWidget, &QTreeWidget::itemExpanded, ui->noteSubFolderTreeWidget,
            &NoteSubFolderTree::onItemExpanded);
    connect(ui->noteTreeWidget, &QTreeWidget::itemCollapsed, ui->noteSubFolderTreeWidget,
            &NoteSubFolderTree::onItemExpanded);
}

void MainWindow::initNotePreviewAndTextEdits() {
    SettingsService settings;

    _noteLinkPreview = new NoteLinkPreview(this);
    const auto loadHoverPreviewSettings = [this] {
        const SettingsService settings;
        const bool linksEnabled = settings
                                      .value(QLatin1String(NoteLinkPreview::settingKey),
                                             NoteLinkPreview::enabledByDefault)
                                      .toBool();
        const bool imagesEnabled = settings
                                       .value(QLatin1String(NoteLinkPreview::imageSettingKey),
                                              NoteLinkPreview::imagesEnabledByDefault)
                                       .toBool();
        _noteLinkPreview->setEnabled(linksEnabled, imagesEnabled);
    };
    loadHoverPreviewSettings();
    connect(this, &MainWindow::settingsChanged, _noteLinkPreview, loadHoverPreviewSettings);
    const auto cancelOnScroll = [this](QWidget *viewport, QScrollBar *scrollbar) {
        connect(scrollbar, &QScrollBar::valueChanged, _noteLinkPreview,
                [this, viewport] { _noteLinkPreview->cancelFor(viewport); });
    };
    for (auto *editor : {ui->noteTextEdit, ui->encryptedNoteTextEdit}) {
        _noteLinkPreview->watch(
            editor->viewport(), [editor](const QPoint &pos) { return editor->noteLinkAt(pos); },
            [this]() -> const Note & { return currentNote; },
            [editor](const QPoint &pos) { return editor->markdownImageAt(pos); },
            &QOwnNotesMarkdownTextEdit::loadMarkdownImagePixmap);
        connect(editor, &QOwnNotesMarkdownTextEdit::markdownImageAvailable, _noteLinkPreview,
                [this, editor](const QString &source) {
                    _noteLinkPreview->imageAvailable(editor->viewport(), source);
                });
        cancelOnScroll(editor->viewport(), editor->verticalScrollBar());
        cancelOnScroll(editor->viewport(), editor->horizontalScrollBar());
        connect(editor, &QPlainTextEdit::textChanged, _noteLinkPreview,
                [this, editor] { _noteLinkPreview->cancelFor(editor->viewport()); });
    }

    // set the search frames for the note text edits
    const bool darkMode = settings.value(QStringLiteral("darkMode")).toBool();
    ui->noteTextEdit->initSearchFrame(ui->noteTextEditSearchFrame, darkMode);
    ui->encryptedNoteTextEdit->initSearchFrame(ui->noteTextEditSearchFrame, darkMode);
    ui->noteTextEdit->setCurrentNoteReference(QString());

    // setup vim mode
    if (settings.value(QStringLiteral("Editor/vimMode")).toBool()) {
        initFakeVim(ui->noteTextEdit);
        initFakeVim(ui->encryptedNoteTextEdit);
    }

    // do the navigation parsing after the highlighter was finished
    connect(ui->noteTextEdit->highlighter(), &QOwnNotesMarkdownHighlighter::highlightingFinished,
            this, &MainWindow::startNavigationParser);

    connect(ui->encryptedNoteTextEdit->highlighter(),
            &QOwnNotesMarkdownHighlighter::highlightingFinished, this,
            &MainWindow::startNavigationParser);

    // track cursor position changes for the line number label
    connect(ui->noteTextEdit, &QOwnNotesMarkdownTextEdit::cursorPositionChanged, this,
            &MainWindow::noteEditCursorPositionChanged);
    connect(ui->noteTextEdit, &QPlainTextEdit::textChanged, this, &MainWindow::noteEditTextChanged);

    // track cursor position changes for the line number label
    connect(ui->encryptedNoteTextEdit, &QOwnNotesMarkdownTextEdit::cursorPositionChanged, this,
            &MainWindow::noteEditCursorPositionChanged);
    connect(ui->encryptedNoteTextEdit, &QPlainTextEdit::textChanged, this,
            &MainWindow::noteEditTextChanged);

    // TODO: Remove and handle this in widgets directly
    ui->noteTextEdit->installEventFilter(this);
    ui->noteTextEdit->viewport()->installEventFilter(this);
    ui->encryptedNoteTextEdit->installEventFilter(this);
    ui->encryptedNoteTextEdit->viewport()->installEventFilter(this);

    // Allow to update the preview if the zoom level of the note text edits change
    // Using regenerateNotePreview(), refreshNotePreview(true) or ui->noteTextView->repaint() didn't
    // work
    connect(ui->noteTextEdit, &QOwnNotesMarkdownTextEdit::zoomIn, this,
            &MainWindow::forceRegenerateNotePreview);
    connect(ui->noteTextEdit, &QOwnNotesMarkdownTextEdit::zoomOut, this,
            &MainWindow::forceRegenerateNotePreview);
    connect(ui->encryptedNoteTextEdit, &QOwnNotesMarkdownTextEdit::zoomIn, this,
            &MainWindow::forceRegenerateNotePreview);
    connect(ui->encryptedNoteTextEdit, &QOwnNotesMarkdownTextEdit::zoomOut, this,
            &MainWindow::forceRegenerateNotePreview);

#ifdef USE_QLITEHTML
    _notePreviewWidget = new HtmlPreviewWidget(this);
    auto *noteViewLayout = ui->noteViewFrame->layout();
    if (!noteViewLayout) {
        noteViewLayout = new QVBoxLayout(ui->noteViewFrame);
        ui->noteViewFrame->setLayout(noteViewLayout);
    }

    noteViewLayout->setContentsMargins(0, 0, 0, 0);
    noteViewLayout->setSpacing(0);

    auto *noteViewGridLayout = qobject_cast<QGridLayout *>(noteViewLayout);
    if (noteViewGridLayout != nullptr) {
        noteViewGridLayout->addWidget(_notePreviewWidget, 1, 1);
        noteViewGridLayout->setRowStretch(1, 1);
        noteViewGridLayout->setColumnStretch(1, 1);
    } else {
        noteViewLayout->addWidget(_notePreviewWidget);
    }

    // QTextBrowser previewer is hidden when we use qlitehtml
    ui->noteTextView->setVisible(false);
    ui->noteTextViewSearchFrame->setVisible(false);

    // TODO: remove this, and handle stuff in the widget directly
    _notePreviewWidget->installEventFilter(this);
    _notePreviewWidget->viewport()->installEventFilter(this);

    connect(_notePreviewWidget, &HtmlPreviewWidget::anchorClicked, this,
            &MainWindow::onNotePreviewAnchorClicked);
    auto *preview = _notePreviewWidget;
    _noteLinkPreview->watch(
        preview->viewport(),
        [preview](const QPoint &) { return preview->highlightedLink().toString(); },
        [this]() -> const Note & { return _notePreviewLinkSource; });
    connect(preview, &HtmlPreviewWidget::linkHighlighted, _noteLinkPreview,
            [this, preview] { _noteLinkPreview->refresh(preview->viewport()); });

#else
    ui->noteTextView->installEventFilter(this);
    ui->noteTextView->viewport()->installEventFilter(this);

    connect(ui->noteTextView, &NotePreviewWidget::resize, this, &MainWindow::onNoteTextViewResize);

    // TODO centralize dark mode handling
    ui->noteTextView->initSearchFrame(ui->noteTextViewSearchFrame, darkMode);

    connect(ui->noteTextView, &NotePreviewWidget::previewLinkClicked, this,
            &MainWindow::onNotePreviewAnchorClicked);
    auto *preview = ui->noteTextView;
    _noteLinkPreview->watch(
        preview->viewport(), [preview](const QPoint &pos) { return preview->anchorAt(pos); },
        [this]() -> const Note & { return _notePreviewLinkSource; });
#endif
    cancelOnScroll(preview->viewport(), preview->verticalScrollBar());
    cancelOnScroll(preview->viewport(), preview->horizontalScrollBar());
}

void MainWindow::connectFileWatcher(bool delayed) {
    _noteIndexManager->connectFileWatcher(delayed);
}

/**
 * Triggers the cli parameter menu action if there was any set
 */
void MainWindow::triggerStartupMenuAction() {
    const auto actionName = qApp->property("startupAction").toString();

    if (actionName.isEmpty()) {
        return;
    }

    QAction *action = findAction(actionName);

    // use a single-shot timer to prevent crashes when called by SingleApplication::receivedMessage
    QTimer::singleShot(0, this, [this, actionName, action]() {
        if (action != nullptr) {
            qDebug() << "Running menu action: " << actionName;
            action->trigger();
        } else {
            Utils::Gui::warning(this, tr("Action not found!"),
                                tr("Could not find menu action <code>%1</code>! "
                                   "Did you spell it correctly?")
                                    .arg(actionName),
                                "menu-action-not-found");
        }
    });
}

#ifdef QON_KDE_INTEGRATION
namespace {
/**
 * Collects the actions that can get a global shortcut in the settings dialog, so Plasma
 * offers the same actions even if no shortcut was assigned yet
 *
 * The description contains the menu path (e.g. "Note → Export → PDF"), because the action
 * text alone is often ambiguous in Plasma's shortcut settings
 */
void collectGlobalShortcutActions(const QMenu *menu, const QStringList &menuPath,
                                  QMap<QString, QString> &descriptions) {
    // Shortcuts on toolbars and note folders aren't offered in the settings dialog either
    static const QStringList disabledMenuNames = {QStringLiteral("menuToolbars"),
                                                  QStringLiteral("noteFoldersMenu")};
    if (disabledMenuNames.contains(menu->objectName())) {
        return;
    }

    QStringList path = menuPath;
    const QString title = menu->title().remove(QLatin1Char('&')).trimmed();
    if (!title.isEmpty()) {
        path.append(title);
    }

    const auto menuActions = menu->actions();
    for (QAction *action : menuActions) {
        if (action->menu() != nullptr) {
            collectGlobalShortcutActions(action->menu(), path, descriptions);
            continue;
        }

        const QString name = action->objectName();
        if (name.isEmpty() || action->isSeparator() || descriptions.contains(name)) {
            continue;
        }

        QString text = action->text().remove(QLatin1Char('&')).trimmed();
        if (text.isEmpty()) {
            text = name;
        }
        descriptions.insert(name, (QStringList(path) << text).join(QStringLiteral(" → ")));
    }
}
}    // namespace
#endif

/**
 * Initializes the global shortcuts
 */
void MainWindow::initGlobalKeyboardShortcuts() {
    // Deleting old global shortcut assignments
    foreach (QHotkey *hotKey, _globalShortcuts) {
        delete hotKey;
    }

    _globalShortcuts.clear();
    SettingsService settings;
    settings.beginGroup(QStringLiteral("GlobalShortcuts"));

    const auto allKeys = settings.allKeys();

#ifdef QON_KDE_INTEGRATION
    if (_kdeShortcutManager == nullptr) {
        _kdeShortcutManager = new KdeGlobalShortcutManager(this);
        connect(_kdeShortcutManager, &KdeGlobalShortcutManager::serviceChanged, this,
                &MainWindow::initGlobalKeyboardShortcuts, Qt::QueuedConnection);
        connect(_kdeShortcutManager, &KdeGlobalShortcutManager::shortcutChanged, this,
                [](const QString &name, const QKeySequence &sequence) {
                    const QString key = QStringLiteral("GlobalShortcuts/MainWindow-") + name;
                    SettingsService settings;
                    // Like the settings dialog, don't store empty global shortcuts
                    if (sequence.isEmpty()) {
                        settings.remove(key);
                    } else {
                        settings.setValue(key, sequence.toString());
                    }
                });
        connect(_kdeShortcutManager, &KdeGlobalShortcutManager::shortcutActivated, this,
                [this](const QString &name) {
                    // Menus and scripts may replace actions while the proxy remains registered.
                    const QPointer<QAction> action = findAction(name);
                    if (action == nullptr || !action->isEnabled()) {
                        return;
                    }
                    if (name != QStringLiteral("actionShow_Hide_application")) {
                        showWindow();
                    }
                    if (action != nullptr) {
                        action->trigger();
                    }
                });
    }
    QMap<QString, QString> globalShortcutDescriptions;
    const QList<QMenu *> topLevelMenus =
        ui->menuBar->findChildren<QMenu *>(QString(), Qt::FindDirectChildrenOnly);
    for (const QMenu *menu : topLevelMenus) {
        collectGlobalShortcutActions(menu, {}, globalShortcutDescriptions);
    }

    // Register all actions, so they can also be assigned in Plasma's shortcut settings
    QMap<QString, KdeGlobalShortcutManager::ShortcutInfo> kdeShortcuts;
    for (auto it = globalShortcutDescriptions.cbegin(); it != globalShortcutDescriptions.cend();
         ++it) {
        KdeGlobalShortcutManager::ShortcutInfo info;
        info.keySequence =
            QKeySequence(settings.value(QStringLiteral("MainWindow-") + it.key()).toString());
        info.description = it.value();
        kdeShortcuts.insert(it.key(), info);
    }
    // Close any portal session before registering KDE shortcuts, so only one backend owns them.
    if (_xdgShortcutManager != nullptr) {
        _xdgShortcutManager->closeSession();
        disconnect(_xdgShortcutManager, nullptr, this, nullptr);
        _xdgShortcutManager->deleteLater();
        _xdgShortcutManager = nullptr;
    }
    if (_kdeShortcutManager->configure(kdeShortcuts)) {
        return;
    }
#endif

#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
    const bool isWayland = QGuiApplication::platformName() == QStringLiteral("wayland");

    if (isWayland) {
        initWaylandGlobalShortcuts(settings, allKeys);
        return;
    }
#endif

    if (allKeys.isEmpty()) {
        return;
    }

    initX11GlobalShortcuts(settings, allKeys);
}

#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
/**
 * Initializes global shortcuts via XDG Desktop Portal on Wayland
 */
void MainWindow::initWaylandGlobalShortcuts(SettingsService &settings, const QStringList &allKeys) {
    // Clean up existing Wayland shortcut manager
    if (_xdgShortcutManager) {
        _xdgShortcutManager->closeSession();
        _xdgShortcutManager->deleteLater();
        _xdgShortcutManager = nullptr;
    }

    if (allKeys.isEmpty()) {
        return;
    }

    if (!XdgGlobalShortcutManager::isAvailable()) {
        qWarning() << "XDG GlobalShortcuts portal is not available. "
                      "Global shortcuts will not work on this Wayland session.";
        return;
    }

    _xdgShortcutManager = new XdgGlobalShortcutManager(this);

    QMap<QString, XdgGlobalShortcutManager::ShortcutInfo> shortcuts;

    for (const QString &key : allKeys) {
        if (!key.contains(QStringLiteral("MainWindow"))) {
            continue;
        }

        QString actionName = key;
        actionName.remove(QStringLiteral("MainWindow-"));
        QAction *action = findAction(actionName);

        if (action == nullptr) {
            qDebug() << "Failed to find action with name:" << actionName;
            continue;
        }

        QString shortcutStr = settings.value(key).toString();
        if (shortcutStr.isEmpty()) {
            continue;
        }

        XdgGlobalShortcutManager::ShortcutInfo info;
        info.keySequence = QKeySequence(shortcutStr);
        info.description = action->text().remove(QLatin1Char('&'));

        shortcuts.insert(actionName, info);
    }

    if (shortcuts.isEmpty()) {
        _xdgShortcutManager->deleteLater();
        _xdgShortcutManager = nullptr;
        return;
    }

    _xdgShortcutManager->setShortcuts(shortcuts);

    // Connect the activation signal to trigger the corresponding action
    connect(_xdgShortcutManager, &XdgGlobalShortcutManager::shortcutActivated, this,
            [this](const QString &shortcutId) {
                QAction *action = findAction(shortcutId);
                if (action == nullptr) {
                    qDebug() << "XDG GlobalShortcuts: failed to find action:" << shortcutId;
                    return;
                }

                qDebug() << "XDG global shortcut action triggered:" << action->objectName();

                // Don't call showWindow() for the "Show/Hide application" action
                // because it will call it itself
                if (action->objectName() != QStringLiteral("actionShow_Hide_application")) {
                    showWindow();
                }

                action->trigger();
            });

    // Start the session creation and shortcut binding flow
    _xdgShortcutManager->createSession();
}
#endif

/**
 * Initializes global shortcuts via QHotkey (X11/Windows/macOS)
 */
void MainWindow::initX11GlobalShortcuts(SettingsService &settings, const QStringList &allKeys) {
    for (const QString &key : allKeys) {
        if (!key.contains(QStringLiteral("MainWindow"))) {
            continue;
        }

        QString actionName = key;
        actionName.remove(QStringLiteral("MainWindow-"));
        QAction *action = findAction(actionName);

        if (action == nullptr) {
            qDebug() << "Failed to find action with name:" << actionName;
            continue;
        }

        QString shortcut = settings.value(key).toString();

        auto hotKey = new QHotkey(QKeySequence(shortcut), true, this);
        _globalShortcuts.append(hotKey);
        connect(hotKey, &QHotkey::activated, this, [this, actionName]() {
            // Menus can replace their actions after global shortcuts are initialized.
            const QPointer<QAction> action = findAction(actionName);
            if (action == nullptr) {
                qDebug() << "Failed to find global shortcut action with name:" << actionName;
                return;
            }

            qDebug() << "Global shortcut action triggered:" << action->objectName();

            // Don't call showWindow() for the "Show/Hide application" action
            // because it will call it itself
            if (action->objectName() != QStringLiteral("actionShow_Hide_application")) {
                // Bring application window to the front
                showWindow();
            }

            if (action != nullptr) {
                action->trigger();
            }
        });
    }
}

void MainWindow::initWebSocketServerService() {
    _webSocketServerService = new WebSocketServerService();
}

void MainWindow::initWebAppClientService() {
    _webAppClientServiceSettingsKey = webAppClientServiceSettingsKey();
    _webAppClientService = new WebAppClientService();
    connectWebAppClientServiceSignals();
    updateWebAppStatusButton();
}

/**
 * Reinitializes the web app client service by deleting and recreating it,
 * which causes it to re-read all settings (server URL, token, connection name)
 * and reconnect — so no application restart is needed when web app settings change
 */
void MainWindow::reinitWebAppClientService() {
    const QString settingsKey = webAppClientServiceSettingsKey();
    if (settingsKey == _webAppClientServiceSettingsKey) {
        return;
    }

    _webAppClientServiceSettingsKey = settingsKey;

    delete _webAppClientService;
    _webAppClientService = nullptr;
    _webAppConnectedDevices.clear();
    initWebAppClientService();
}

void MainWindow::initMcpService() {
    _mcpService = new McpService(this);
    _mcpService->start();
}

#ifdef Q_OS_LINUX
/**
 * Listens to KDE Plasma activity changes and applies the note folder and
 * layout linked to the current activity at startup
 */
void MainWindow::initPlasmaActivityService() {
    if (_plasmaActivityService != nullptr) {
        return;
    }

    _plasmaActivityService = new PlasmaActivityService(this);
    connect(_plasmaActivityService, &PlasmaActivityService::currentActivityChanged, this,
            &MainWindow::onPlasmaActivityChanged);

    _plasmaActivityTimer = new QTimer(this);
    _plasmaActivityTimer->setSingleShot(true);
    connect(_plasmaActivityTimer, &QTimer::timeout, this, &MainWindow::applyPendingPlasmaActivity);

    // Apply the links of the activity that is active at startup
    _plasmaActivityService->requestCurrentActivity();
}

/**
 * Switches to the note folder and layout linked to a KDE Plasma activity
 */
void MainWindow::onPlasmaActivityChanged(const QString &activityId) {
    if (activityId.isEmpty() || qApp->property("clearAppDataAndExit").toBool() ||
        qApp->property("appIsShuttingDown").toBool() || _closeEventWasFired) {
        return;
    }

    _pendingPlasmaActivityId = activityId;
    if (!_applyingPlasmaActivity) {
        _plasmaActivityTimer->start(100);
    }
}

/**
 * Applies the latest pending activity after activity changes have settled
 */
void MainWindow::applyPendingPlasmaActivity() {
    if (_pendingPlasmaActivityId.isEmpty() || _applyingPlasmaActivity ||
        qApp->property("clearAppDataAndExit").toBool() ||
        qApp->property("appIsShuttingDown").toBool() || _closeEventWasFired) {
        return;
    }

    // Don't switch while a modal dialog, like the settings dialog, is open.
    if (QApplication::activeModalWidget() != nullptr) {
        _plasmaActivityTimer->start(250);
        return;
    }

    const QString activityId = _pendingPlasmaActivityId;
    _pendingPlasmaActivityId.clear();
    _applyingPlasmaActivity = true;
    QStringList messages;

    const int noteFolderId = PlasmaActivityService::noteFolderIdForActivity(activityId);

    if (noteFolderId > 0 && noteFolderId != NoteFolder::currentNoteFolderId()) {
        const NoteFolder noteFolder = NoteFolder::fetch(noteFolderId);

        if (!noteFolder.localPathExists()) {
            qWarning() << "Note folder for KDE Plasma activity" << activityId
                       << "does not exist:" << noteFolder.getLocalPath();
            messages << tr("Note folder \"%1\" does not exist").arg(noteFolder.getName());
        } else if (changeNoteFolder(noteFolderId)) {
            messages << tr("Switched to note folder \"%1\"").arg(noteFolder.getName());
        }
    }

    // A nested event loop may have delivered a newer activity while changing folders.
    if (!_pendingPlasmaActivityId.isEmpty()) {
        _applyingPlasmaActivity = false;
        _plasmaActivityTimer->start(0);
        return;
    }

    const QString layoutUuid = PlasmaActivityService::layoutUuidForActivity(activityId);

    if (!layoutUuid.isEmpty() && layoutUuid != _layoutManager->currentLayoutUuid() &&
        _layoutManager->getLayoutUuidList().contains(layoutUuid)) {
        _layoutManager->setCurrentLayout(layoutUuid);
        const SettingsService settings;
        messages << tr("Switched to layout \"%1\"")
                        .arg(settings
                                 .value(QStringLiteral("layout-") + layoutUuid +
                                        QStringLiteral("/name"))
                                 .toString());
    }

    if (!messages.isEmpty()) {
        showStatusBarMessage(
            tr("KDE Plasma activity changed: %1").arg(messages.join(QStringLiteral(", "))),
            QStringLiteral("🖥️"), 5000);
    }

    _applyingPlasmaActivity = false;
    if (!_pendingPlasmaActivityId.isEmpty()) {
        _plasmaActivityTimer->start(0);
    }
}
#endif

void MainWindow::initFakeVim(QOwnNotesMarkdownTextEdit *noteTextEdit) {
    auto handler = new FakeVim::Internal::FakeVimHandler(noteTextEdit, this);
    new FakeVimProxy(noteTextEdit, handler);
}

/**
 * Attempts to check the api app version
 */
void MainWindow::startAppVersionTest() {
    if (!CloudService::hasCloudSettings() ||
        !CloudConnection::currentCloudConnection().getAppQOwnNotesAPIEnabled()) {
        return;
    }

    CloudService *cloud = CloudService::instance();
    cloud->startAppVersionTest();
}

/**
 * Restores the active note history item
 */
bool MainWindow::restoreActiveNoteHistoryItem() {
    SettingsService settings;
    QVariant var = settings.value(QStringLiteral("ActiveNoteHistoryItem"));
    //    qDebug() << __func__ << " - 'var': " << var;

    // check if the NoteHistoryItem could be de-serialized
    if (var.isValid()) {
        NoteHistoryItem noteHistoryItem = var.value<NoteHistoryItem>();
        //        qDebug() << __func__ << " - 'noteHistoryItem': " <<
        //        noteHistoryItem;

        if (jumpToNoteHistoryItem(noteHistoryItem)) {
            noteHistoryItem.restoreTextEditPosition(ui->noteTextEdit);
            reloadCurrentNoteTags();
            return true;
        }
    }

    // if restoring the last note failed jump to the first note
    resetCurrentNote();

    reloadCurrentNoteTags();

    return false;
}

MainWindow::~MainWindow() {
    _noteLinkPreview->setEnabled(false, false);
    _noteRelationScene->stopDrawing();
    disableFullScreenMode();

    const bool forceQuit = qApp->property("clearAppDataAndExit").toBool();

    // make sure no settings get written after we got the
    // clearAppDataAndExit call
    if (!forceQuit) {
        storeSettings();
    }

    // Checks will be done in the method
    storeCurrentLayout();

    MetricsService::instance()->sendVisitIfEnabled(QStringLiteral("app/end"),
                                                   QStringLiteral("app end"));

    storeUpdatedNotesToDisk();

    // commit the changes in the current note folder to git
    // (#1269, may cause an interruption of the shutdown process)
    //    gitCommitCurrentNoteFolder();

    delete ui;

    s_self = nullptr;
}

/*!
 * Methods
 */

/**
 * Initializes the layout combo box
 */
void MainWindow::initLayoutComboBox() { _layoutManager->initLayoutComboBox(); }

/**
 * Initializes the dock widgets
 */
void MainWindow::initDockWidgets() {
#if (QT_VERSION >= QT_VERSION_CHECK(5, 6, 0))
    setDockOptions(dockOptions() | GroupedDragging);
#endif
    QSizePolicy sizePolicy;

    initReferenceNotePane();

    _noteSubFolderDockWidget = new QDockWidget(tr("Subfolders"), this);
    _noteSubFolderDockWidget->setObjectName(QStringLiteral("noteSubFolderDockWidget"));
    _noteSubFolderDockWidget->setWidget(ui->noteSubFolderFrame);
    _noteSubFolderDockTitleBarWidget = _noteSubFolderDockWidget->titleBarWidget();
    sizePolicy = _noteSubFolderDockWidget->sizePolicy();
    sizePolicy.setHorizontalStretch(2);
    _noteSubFolderDockWidget->setSizePolicy(sizePolicy);
    addDockWidget(Qt::LeftDockWidgetArea, _noteSubFolderDockWidget, Qt::Horizontal);

    _taggingDockWidget = new QDockWidget(tr("Tags"), this);
    _taggingDockWidget->setObjectName(QStringLiteral("taggingDockWidget"));
    _taggingDockWidget->setWidget(ui->tagFrame);
    _taggingDockTitleBarWidget = _taggingDockWidget->titleBarWidget();
    sizePolicy = _taggingDockWidget->sizePolicy();
    sizePolicy.setHorizontalStretch(2);
    _taggingDockWidget->setSizePolicy(sizePolicy);
    addDockWidget(Qt::LeftDockWidgetArea, _taggingDockWidget, Qt::Vertical);

    _noteSearchDockWidget = new QDockWidget(tr("Note search"), this);
    _noteSearchDockWidget->setObjectName(QStringLiteral("noteSearchDockWidget"));
    _noteSearchDockWidget->setWidget(_searchFilterManager->createSearchPanel());
    _noteSearchDockTitleBarWidget = _noteSearchDockWidget->titleBarWidget();
    sizePolicy = _noteSearchDockWidget->sizePolicy();
    sizePolicy.setHorizontalStretch(2);
    _noteSearchDockWidget->setSizePolicy(sizePolicy);
    addDockWidget(Qt::LeftDockWidgetArea, _noteSearchDockWidget, Qt::Vertical);

    _noteFolderDockWidget = new QDockWidget(tr("Note folder"), this);
    _noteFolderDockWidget->setObjectName(QStringLiteral("noteFolderDockWidget"));

    if (_useNoteFolderButtons) {
        _noteFolderDockWidgetFrame = new QFrame(_noteFolderDockWidget);
        _noteFolderDockWidgetFrame->setLayout(new FlowLayout());
        _noteFolderDockWidget->setWidget(_noteFolderDockWidgetFrame);
        ui->noteFolderComboBox->setHidden(true);
    } else {
        _noteFolderDockWidget->setWidget(ui->noteFolderComboBox);
    }

    _noteFolderDockTitleBarWidget = _noteFolderDockWidget->titleBarWidget();
    sizePolicy = _noteFolderDockWidget->sizePolicy();
    sizePolicy.setHorizontalStretch(2);
    _noteFolderDockWidget->setSizePolicy(sizePolicy);
    addDockWidget(Qt::LeftDockWidgetArea, _noteFolderDockWidget, Qt::Vertical);

    _noteListDockWidget = new QDockWidget(tr("Note list"), this);
    _noteListDockWidget->setObjectName(QStringLiteral("noteListDockWidget"));
    _noteListDockWidget->setWidget(ui->notesListFrame);
    _noteListDockTitleBarWidget = _noteListDockWidget->titleBarWidget();
    sizePolicy = _noteListDockWidget->sizePolicy();
    sizePolicy.setHorizontalStretch(2);
    _noteListDockWidget->setSizePolicy(sizePolicy);
    addDockWidget(Qt::LeftDockWidgetArea, _noteListDockWidget, Qt::Vertical);

    _noteNavigationDockWidget = new QDockWidget(tr("Navigation"), this);
    _noteNavigationDockWidget->setObjectName(QStringLiteral("noteNavigationDockWidget"));
    _noteNavigationDockWidget->setWidget(ui->navigationFrame);
    _noteNavigationDockTitleBarWidget = _noteNavigationDockWidget->titleBarWidget();
    sizePolicy = _noteNavigationDockWidget->sizePolicy();
    sizePolicy.setHorizontalStretch(2);
    _noteNavigationDockWidget->setSizePolicy(sizePolicy);
    addDockWidget(Qt::LeftDockWidgetArea, _noteNavigationDockWidget, Qt::Vertical);
    // we want the navigation under the note list
    splitDockWidget(_noteListDockWidget, _noteNavigationDockWidget, Qt::Vertical);
    // We want to start with the Navigation tab
    ui->navigationTabWidget->setCurrentIndex(0);

    if (!_noteEditIsCentralWidget) {
        createNoteEditDockWidget();
    }

    _noteTagDockWidget = new QDockWidget(tr("Note tags"), this);
    _noteTagDockWidget->setObjectName(QStringLiteral("noteTagDockWidget"));
    _noteTagDockWidget->setWidget(ui->noteTagFrame);
    _noteTagDockTitleBarWidget = _noteTagDockWidget->titleBarWidget();
    sizePolicy = _noteTagDockWidget->sizePolicy();
    sizePolicy.setHorizontalStretch(5);
    _noteTagDockWidget->setSizePolicy(sizePolicy);
    addDockWidget(_noteEditIsCentralWidget ? Qt::LeftDockWidgetArea : Qt::RightDockWidgetArea,
                  _noteTagDockWidget, Qt::Vertical);

    if (!_notePreviewIsCentralWidget) {
        createNotePreviewDockWidget();
    }

    _noteGraphicsViewDockWidget = new QDockWidget(tr("Note relations"), this);
    _noteGraphicsViewDockWidget->setObjectName(QStringLiteral("noteGraphicsViewDockWidget"));
    _noteGraphicsViewDockWidget->setWidget(ui->noteGraphicsView);
    _noteGraphicsViewDockTitleBarWidget = _noteGraphicsViewDockWidget->titleBarWidget();
    addDockWidget(Qt::RightDockWidgetArea, _noteGraphicsViewDockWidget, Qt::Horizontal);
    _noteGraphicsViewDockWidget->hide();
    // Prevent that widget can't be seen when enabled
    _noteGraphicsViewDockWidget->setMinimumHeight(20);
    setupNoteRelationScene();

    _documentOverviewDockWidget = new QDockWidget(tr("Document overview"), this);
    _documentOverviewDockWidget->setObjectName(QStringLiteral("documentOverviewDockWidget"));
    _documentOverviewDockWidget->setWidget(new DocumentOverviewWidget(
        ui->noteTextEdit, ui->encryptedNoteTextEdit, _documentOverviewDockWidget));
    _documentOverviewDockTitleBarWidget = _documentOverviewDockWidget->titleBarWidget();
    addDockWidget(Qt::RightDockWidgetArea, _documentOverviewDockWidget, Qt::Horizontal);
    _documentOverviewDockWidget->hide();

    _notePropertiesDockWidget = new QDockWidget(tr("Note properties"), this);
    _notePropertiesDockWidget->setObjectName(QStringLiteral("notePropertiesDockWidget"));
    _notePropertiesWidget = new NotePropertiesWidget(ui->noteTextEdit, _notePropertiesDockWidget);
    _notePropertiesDockWidget->setWidget(_notePropertiesWidget);
    addDockWidget(Qt::RightDockWidgetArea, _notePropertiesDockWidget);
    _notePropertiesDockWidget->hide();

    _savedPropertyViewsDockWidget = new QDockWidget(tr("Saved property views"), this);
    _savedPropertyViewsDockWidget->setObjectName(QStringLiteral("savedPropertyViewsDockWidget"));
    _savedPropertyViewsWidget = new SavedPropertyViewsWidget(
        [this](const Note &note) -> QString {
            if (note.getId() != currentNote.getId() &&
                (!currentNote.isFetched() ||
                 QFileInfo(note.fullNoteFilePath()).canonicalFilePath() !=
                     QFileInfo(currentNote.fullNoteFilePath()).canonicalFilePath())) {
                return {};
            }
            if (currentNote.getHasDirtyData() || ui->noteTextEdit->document()->isModified() ||
                isNoteDiffDialogOpen()) {
                return tr(
                    "This note has unsaved changes. Save it before editing its property here.");
            }
            return ui->noteTextEdit->isReadOnly() ? tr("This note is read-only.") : QString();
        },
        _savedPropertyViewsDockWidget);
    _savedPropertyViewsDockWidget->setWidget(_savedPropertyViewsWidget);
    addDockWidget(Qt::LeftDockWidgetArea, _savedPropertyViewsDockWidget, Qt::Vertical);
    _savedPropertyViewsDockWidget->hide();
    connect(_noteIndexManager, &NoteIndexManager::noteIndexChanged, _savedPropertyViewsWidget,
            &SavedPropertyViewsWidget::scheduleRefresh);
    connect(
        _noteIndexManager, &NoteIndexManager::noteIndexChanged, this,
        [this] {
            if (_notePreviewHasEmbeds) {
                setNoteTextFromNote(&currentNote, true, false, false);
            }
        },
        Qt::QueuedConnection);
    connect(
        _savedPropertyViewsWidget, &SavedPropertyViewsWidget::notePropertySaved, this,
        [this](const Note &note) {
            const QString path = note.fullNoteFilePath();
            // Atomic replacement can remove the file watch.
            if (!noteDirectoryWatcher.files().contains(path))
                _noteIndexManager->noteDirectoryWatcherAddPath(path);
            if (currentNote.isFetched() &&
                (note.getId() == currentNote.getId() ||
                 QFileInfo(path).canonicalFilePath() ==
                     QFileInfo(currentNote.fullNoteFilePath()).canonicalFilePath())) {
                // Keep the editor at the same place without focusing or reopening the note.
                const NoteHistoryItem position(&currentNote, ui->noteTextEdit);
                updateNoteTextFromDisk(currentNote);
                if (position.getCursorPosition() < ui->noteTextEdit->document()->characterCount())
                    position.restoreTextEditPosition(ui->noteTextEdit);
            }
            emit _noteIndexManager->noteIndexChanged();
        });
    connect(_savedPropertyViewsWidget, &SavedPropertyViewsWidget::noteActivated, this,
            [this](const QString &path) {
                const Note note = Note::fetchByRelativeFilePath(path);
                if (!note.isFetched() || !note.fileExists() ||
                    !NoteFolder::isCurrentNotePathAllowed(note.fullNoteFilePath())) {
                    _savedPropertyViewsWidget->scheduleRefresh();
                    return;
                }
                const QScopedValueRollback<bool> preserveFilters(_preserveNoteFilters, true);
                if (note.getId() != currentNote.getId()) setCurrentNote(note);
                focusNoteTextEdit();
            });

    _logDockWidget = new QDockWidget(tr("Log"), this);
    _logDockWidget->setObjectName(QStringLiteral("logDockWidget"));
    _logDockWidget->setWidget(_logWidget);
    _logDockTitleBarWidget = _logDockWidget->titleBarWidget();
    addDockWidget(Qt::RightDockWidgetArea, _logDockWidget, Qt::Vertical);
    _logDockWidget->hide();
    // prevent that log widgets can't be seen when enabled
    _logDockWidget->setMinimumHeight(20);

    _scriptingDockWidget = new QDockWidget(tr("Scripting"), this);
    _scriptingDockWidget->setObjectName(QStringLiteral("scriptingDockWidget"));
    _scriptingDockWidget->setWidget(ui->scriptingScrollArea);
    _scriptingDockTitleBarWidget = _scriptingDockWidget->titleBarWidget();
    addDockWidget(Qt::RightDockWidgetArea, _scriptingDockWidget, Qt::Vertical);
    _scriptingDockWidget->hide();
    // we only needed that label to set a layout in QtCreator
    delete ui->scriptingDemoLabel;

    SettingsService settings;

    // forcing some dock widget sizes on the first application start
    if (!settings.value(QStringLiteral("dockWasInitializedOnce")).toBool()) {
        // setting a small height for the note tag panel
        _noteTagDockWidget->setMaximumHeight(40);

        // giving the left panels with the note list a fifth of the screen
        _noteListDockWidget->setMaximumWidth(width() / 5);

        // giving the preview pane a third of the screen, the rest goes to the
        // note edit pane
        if (_notePreviewDockWidget != nullptr) {
            _notePreviewDockWidget->setMaximumWidth(width() / 3);
        }

        settings.setValue(QStringLiteral("dockWasInitializedOnce"), true);

        // releasing the forced maximum sizes
        QTimer::singleShot(250, this, SLOT(releaseDockWidgetSizes()));
    }

    //    ui->noteEditTabWidget->setStyleSheet("* { border: none; }");
    //    ui->noteTextEdit->setStyleSheet("* { border: none; }");
    //    ui->noteEditTabWidget->layout()->setContentsMargins(0, 0, 0, 0);

    setDockNestingEnabled(true);
    setCentralWidget(_noteEditIsCentralWidget
                         ? static_cast<QWidget *>(_noteEditSplitter)
                         : (_notePreviewIsCentralWidget ? ui->noteViewFrame : nullptr));
    updateNoteEditFrameShape();

    // Restore the saved state only once. Replaying it after the window is shown
    // can crash Qt while it resizes dock widgets in a maximized window.
    restoreCurrentLayout();

    // lock the dock widgets
    on_actionUnlock_panels_toggled(false);

    // update the layout menu and combobox entries
    updateLayoutLists();

    // initialize the panel menu
    initPanelMenu();
}

void MainWindow::createNoteEditDockWidget() {
    if (_noteEditDockWidget != nullptr) {
        return;
    }

    auto *noteEditDockWidget = new QDockWidget(tr("Note edit"), this);
    noteEditDockWidget->setObjectName(QStringLiteral("noteEditDockWidget"));
    noteEditDockWidget->setWidget(_noteEditSplitter);

    QSizePolicy sizePolicy = noteEditDockWidget->sizePolicy();
    sizePolicy.setHorizontalStretch(5);
    noteEditDockWidget->setSizePolicy(sizePolicy);
    addDockWidget(Qt::RightDockWidgetArea, noteEditDockWidget, Qt::Horizontal);

    _noteEditDockWidget = noteEditDockWidget;
    _noteEditDockTitleBarWidget = _noteEditDockWidget->titleBarWidget();
}

void MainWindow::createNotePreviewDockWidget() {
    if (_notePreviewDockWidget != nullptr) {
        return;
    }

    auto *notePreviewDockWidget = new QDockWidget(tr("Note preview"), this);
    notePreviewDockWidget->setObjectName(QStringLiteral("notePreviewDockWidget"));
    notePreviewDockWidget->setWidget(ui->noteViewFrame);
    addDockWidget(Qt::RightDockWidgetArea, notePreviewDockWidget, Qt::Horizontal);

    _notePreviewDockWidget = notePreviewDockWidget;
    _notePreviewDockTitleBarWidget = _notePreviewDockWidget->titleBarWidget();
}

void MainWindow::setNoteEditCentralWidgetEnabled(bool enabled) {
    setCentralWidgetIdentifier(enabled ? QStringLiteral("note-edit") : QStringLiteral("none"));
}

QString MainWindow::centralWidgetIdentifier() const {
    if (_noteEditIsCentralWidget) {
        return QStringLiteral("note-edit");
    }

    return _notePreviewIsCentralWidget ? QStringLiteral("note-preview") : QStringLiteral("none");
}

void MainWindow::setCentralWidgetIdentifier(const QString &identifier) {
    const QString targetIdentifier =
        (identifier == QLatin1String("note-edit") || identifier == QLatin1String("note-preview"))
            ? identifier
            : QStringLiteral("none");
    if (centralWidgetIdentifier() == targetIdentifier) {
        return;
    }

    // The focused widget may belong to a dock widget that is deleted below.
    const QPointer<QWidget> focusWidget = qApp->focusWidget();
    const bool panelsUnlocked = ui->actionUnlock_panels->isChecked();

    if (_noteEditIsCentralWidget) {
        if (centralWidget() == _noteEditSplitter) {
            takeCentralWidget();
        }
        createNoteEditDockWidget();
    } else if (_notePreviewIsCentralWidget) {
        if (centralWidget() == ui->noteViewFrame) {
            takeCentralWidget();
        }
        createNotePreviewDockWidget();
    }

    _noteEditIsCentralWidget = targetIdentifier == QLatin1String("note-edit");
    _notePreviewIsCentralWidget = targetIdentifier == QLatin1String("note-preview");

    if (_noteEditIsCentralWidget) {
        if (_noteEditDockWidget != nullptr) {
            _noteEditDockWidget->hide();
            _noteEditSplitter->hide();
            _noteEditSplitter->setParent(this);
            removeDockWidget(_noteEditDockWidget);
            delete _noteEditDockWidget;
            _noteEditDockWidget = nullptr;
            _noteEditDockTitleBarWidget = nullptr;
        }

        setCentralWidget(_noteEditSplitter);
        _noteEditSplitter->show();
    } else if (_notePreviewIsCentralWidget) {
        if (_notePreviewDockWidget != nullptr) {
            _notePreviewDockWidget->hide();
            ui->noteViewFrame->hide();
            ui->noteViewFrame->setParent(this);
            removeDockWidget(_notePreviewDockWidget);
            delete _notePreviewDockWidget;
            _notePreviewDockWidget = nullptr;
            _notePreviewDockTitleBarWidget = nullptr;
        }

        setCentralWidget(ui->noteViewFrame);
        ui->noteViewFrame->show();
    }

    if ((_noteTagDockWidget != nullptr) && !_noteTagDockWidget->isFloating()) {
        removeDockWidget(_noteTagDockWidget);
        addDockWidget(_noteEditIsCentralWidget ? Qt::LeftDockWidgetArea : Qt::RightDockWidgetArea,
                      _noteTagDockWidget, Qt::Vertical);
    }

    updateNoteEditFrameShape();
    setDockNestingEnabled(true);
    initPanelMenu();
    on_actionUnlock_panels_toggled(panelsUnlocked);
    updatePanelMenu();

    if (focusWidget != nullptr) {
        focusWidget->setFocus();
    }
}

void MainWindow::updateNoteEditFrameShape() const {
#ifdef Q_OS_LINUX
    const auto shape = _noteEditIsCentralWidget ? QFrame::StyledPanel : QFrame::NoFrame;
    ui->noteTextEdit->setFrameShape(shape);
    ui->encryptedNoteTextEdit->setFrameShape(shape);
#endif
}

void MainWindow::setupNoteRelationScene() {
    _noteRelationScene = new NoteRelationScene();
    ui->noteGraphicsView->setScene(_noteRelationScene);
    ui->noteGraphicsView->setRenderHint(QPainter::Antialiasing);
}

/**
 * Releasing the forced maximum sizes on some dock widgets
 */
void MainWindow::releaseDockWidgetSizes() {
    _noteListDockWidget->setMaximumWidth(10000);
    if (_notePreviewDockWidget != nullptr) {
        _notePreviewDockWidget->setMaximumWidth(10000);
    }
    _noteTagDockWidget->setMaximumHeight(10000);
}

/**
 * Initializes if we want to start the application hidden
 */
void MainWindow::initShowHidden() {
    SettingsService settings;
    const bool startHidden = settings.value(QStringLiteral("StartHidden"), false).toBool();

    if (startHidden) {
        QTimer::singleShot(0, this, SLOT(hide()));
    }
}

/**
 * Initializes the scroll area of the note tag chips
 *
 * The chips wrap onto more lines, if there are more tags than fit into the panel,
 * a vertical scrollbar is shown, so the panel can still be small
 */
void MainWindow::initTagButtonScrollArea() {
    _noteTagButtonScrollArea = new QScrollArea(this);
    _noteTagButtonScrollArea->setObjectName(QStringLiteral("noteTagScrollArea"));
    _noteTagButtonScrollArea->setWidgetResizable(true);
    _noteTagButtonScrollArea->setFrameShape(QFrame::NoFrame);
    _noteTagButtonScrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    _noteTagButtonScrollArea->setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::Ignored);
    _noteTagButtonScrollArea->setMinimumHeight(ui->noteTagChipsWidget->rowHeight() + 8);
    _noteTagButtonScrollArea->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    _noteTagButtonScrollArea->setContentsMargins(0, 0, 0, 0);
    _noteTagButtonScrollArea->viewport()->setAutoFillBackground(false);

    // Wrap the chips widget with margins, so the chips don't stick to the panel borders
    auto *container = new QWidget(_noteTagButtonScrollArea);
    container->setObjectName(QStringLiteral("noteTagChipsContainer"));
    container->setAutoFillBackground(false);

    // The dark mode style sheet paints plain widgets in the window color, which would show
    // the background color of the note tag frame only as a dark margin around the chips
    _noteTagButtonScrollArea->setStyleSheet(
        QStringLiteral("QScrollArea#noteTagScrollArea { border: none; background: transparent; }"
                       "QWidget#noteTagChipsContainer { background: transparent; }"));
    auto *layout = new QVBoxLayout(container);
    layout->setContentsMargins(0, 4, 0, 4);
    layout->addWidget(ui->noteTagChipsWidget);
    layout->addStretch();
    _noteTagButtonScrollArea->setWidget(container);

    ui->noteTagFrame->layout()->addWidget(_noteTagButtonScrollArea);

    // Line up the label of the selected notes with the first row of tag chips
    ui->noteTagSelectionLabel->setContentsMargins(0, 4, 0, 4);
    ui->noteTagSelectionLabel->setMinimumHeight(ui->noteTagChipsWidget->rowHeight() + 8);
    ui->noteTagFrame->layout()->setAlignment(ui->noteTagSelectionLabel, Qt::AlignTop);
}

/**
 * Returns all menus from the menu bar
 */
QList<QMenu *> MainWindow::menuList() { return ui->menuBar->findChildren<QMenu *>(); }

/**
 * Finds an action in all menus of the menu bar
 */
QAction *MainWindow::findAction(const QString &objectName) {
    const QList<QMenu *> menus = menuList();

    // loop through all menus because we were not able to find the action with
    // ui->menuBar->findChild<QAction *>(objectName);
    for (QMenu *menu : menus) {
        // loop through all actions of the menu
        const auto menuActions = menu->actions();
        for (QAction *action : menuActions) {
            if (action->objectName() == objectName) {
                return action;
            }
        }
    }

    return nullptr;
}

/**
 * Builds the note index and loads the note directory list
 *
 * @param forceBuild
 * @param forceLoad
 * @param reloadTabs
 */
void MainWindow::buildNotesIndexAndLoadNoteDirectoryList(bool forceBuild, bool forceLoad,
                                                         bool reloadTabs) {
    _noteIndexManager->buildNotesIndexAndLoadNoteDirectoryList(forceBuild, forceLoad, reloadTabs);
}

/**
 * Returns the global main window instance
 */
MainWindow *MainWindow::instance() { return s_self; }

/**
 * Initializes the editor soft wrapping
 */
void MainWindow::initEditorSoftWrap() {
    SettingsService settings;
    const bool useSoftWrapInNoteEditor =
        settings.value(QStringLiteral("useSoftWrapInNoteEditor"), true).toBool();

    QTextEdit::LineWrapMode mode =
        useSoftWrapInNoteEditor ? QTextEdit::WidgetWidth : QTextEdit::NoWrap;
    QPlainTextEdit::LineWrapMode pMode =
        useSoftWrapInNoteEditor ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap;
    Q_UNUSED(mode)

    ui->noteTextEdit->setLineWrapMode(pMode);
    ui->encryptedNoteTextEdit->setLineWrapMode(pMode);

#ifndef USE_QLITEHTML
    ui->noteTextView->setLineWrapMode(mode);
#endif
}

/**
 * Reloads all tasks from the ownCloud server
 */
void MainWindow::reloadTodoLists() {
    if (!CloudService::isTodoCalendarSupportEnabled()) {
        return;
    }

    SettingsService settings;
    QStringList calendars =
        settings.value(QStringLiteral("ownCloud/todoCalendarEnabledList")).toStringList();
    QString serverUrl = CloudConnection::currentCloudConnection().getServerUrl();

    if (calendars.count() > 0 && !serverUrl.isEmpty()) {
        CloudService *cloud = CloudService::instance();

        QListIterator<QString> itr(calendars);
        while (itr.hasNext()) {
            QString calendar = itr.next();
            cloud->todoGetTodoList(calendar, nullptr);
        }

        showStatusBarMessage(tr("Your tasks are being loaded from your server"),
                             QStringLiteral("☑️"), 4000);

        // generate the system tray context menu to show modified tasks
        // in 15 sec (because we don't know when all new tasks will be loaded)
        QTimer::singleShot(15000, this, SLOT(generateSystemTrayContextMenu()));
    }
}

/**
 * Initializes the scripting engine
 */
void MainWindow::initScriptingEngine() {
    qDebug() << __func__ << " - 'initScriptingEngine'";

    ui->menuCustom_actions->hide();
    //    _customActionToolbar->hide();

    ScriptingService *scriptingService = ScriptingService::createInstance(this);
    QQmlEngine *engine = scriptingService->engine();
    //    engine->setObjectOwnership(ui->noteTextEdit,
    //    QQmlEngine::CppOwnership);
    engine->rootContext()->setContextProperty(QStringLiteral("noteTextEdit"), ui->noteTextEdit);

    scriptingService->initComponents();
}

/**
 * Invokes the custom action in the scripting service
 *
 * @param identifier
 */
void MainWindow::onCustomActionInvoked(const QString &identifier) {
    ScriptingService *scriptingService = ScriptingService::instance();
    if (scriptingService != nullptr) {
        scriptingService->onCustomActionInvoked(identifier);
    }
}

/**
 * Initializes the toolbars
 */
void MainWindow::initToolbars() {
    _formattingToolbar = new QToolBar(tr("formatting toolbar"), this);
    _formattingToolbar->addAction(ui->actionFormat_text_bold);
    _formattingToolbar->addAction(ui->actionFormat_text_italic);
    _formattingToolbar->addAction(ui->actionStrike_out_text);
    _formattingToolbar->addAction(ui->actionInsert_code_block);
    _formattingToolbar->addAction(ui->actionInsert_block_quote);
    _formattingToolbar->setObjectName(QStringLiteral("formattingToolbar"));
    addToolBar(_formattingToolbar);

    _insertingToolbar = new QToolBar(tr("inserting toolbar"), this);
    _insertingToolbar->addAction(ui->actionInsert_text_link);
    _insertingToolbar->addAction(ui->actionInsert_image);
    _insertingToolbar->addAction(ui->actionInsert_current_time);
    _insertingToolbar->setObjectName(QStringLiteral("insertingToolbar"));
    addToolBar(_insertingToolbar);

    _encryptionToolbar = new QToolBar(tr("encryption toolbar"), this);
    _encryptionToolbar->addAction(ui->action_Encrypt_note);
    _encryptionToolbar->addAction(ui->actionEdit_encrypted_note);
    _encryptionToolbar->addAction(ui->actionDecrypt_note);
    _encryptionToolbar->setObjectName(QStringLiteral("encryptionToolbar"));
    addToolBar(_encryptionToolbar);

    auto *aiToolbar = new QToolBar(tr("AI toolbar"), this);
    aiToolbar->setObjectName(QStringLiteral("aiToolbar"));
    addToolBar(aiToolbar);

    // Instantiate the AI toolbar manager with the toolbar
    _aiToolbarManager = new AiToolbarManager(this, ui, aiToolbar, this);

    _windowToolbar = new QToolBar(tr("window toolbar"), this);
    updateWindowToolbar();
    _windowToolbar->setObjectName(QStringLiteral("windowToolbar"));
    addToolBar(_windowToolbar);

    _customActionToolbar = new QToolBar(tr("custom action toolbar"), this);
    _customActionToolbar->setObjectName(QStringLiteral("customActionsToolbar"));
    //    _customActionToolbar->hide();
    addToolBar(_customActionToolbar);

    _quitToolbar = new QToolBar(tr("quit toolbar"), this);
    _quitToolbar->addAction(ui->action_Quit);
    _quitToolbar->setObjectName(QStringLiteral("quitToolbar"));
    addToolBar(_quitToolbar);

    // Connect all toolbars to track action triggers
    connect(_formattingToolbar, &QToolBar::actionTriggered, this, &MainWindow::trackAction);
    connect(_insertingToolbar, &QToolBar::actionTriggered, this, &MainWindow::trackAction);
    connect(_encryptionToolbar, &QToolBar::actionTriggered, this, &MainWindow::trackAction);
    connect(aiToolbar, &QToolBar::actionTriggered, this, &MainWindow::trackAction);
    connect(_windowToolbar, &QToolBar::actionTriggered, this, &MainWindow::trackAction);
    connect(_customActionToolbar, &QToolBar::actionTriggered, this, &MainWindow::trackAction);
    connect(_quitToolbar, &QToolBar::actionTriggered, this, &MainWindow::trackAction);
}

/**
 * Populates the window toolbar
 */
void MainWindow::updateWindowToolbar() {
    _windowToolbar->clear();

    auto *widgetAction = new QWidgetAction(this);
    widgetAction->setDefaultWidget(_layoutManager->layoutComboBox());
    widgetAction->setObjectName(QStringLiteral("actionLayoutComboBox"));
    widgetAction->setText(tr("Layout selector"));
    _windowToolbar->addAction(widgetAction);
    _windowToolbar->addAction(ui->actionManage_layouts);
    _windowToolbar->addAction(ui->actionSwitch_to_previous_layout);
    _windowToolbar->addAction(ui->actionUnlock_panels);

    _windowToolbar->addSeparator();
    _windowToolbar->addAction(ui->actionFold_all_headings);
    _windowToolbar->addAction(ui->actionUnfold_all_headings);
    _windowToolbar->addAction(ui->actionToggle_distraction_free_mode);
    _windowToolbar->addAction(ui->action_Increase_note_text_size);
    _windowToolbar->addAction(ui->action_Decrease_note_text_size);
    _windowToolbar->addAction(ui->action_Reset_note_text_size);
}

/**
 * Updates the layout menu and combobox entries
 */
void MainWindow::updateLayoutLists(bool rebuild) { _layoutManager->updateLayoutLists(rebuild); }

/**
 * Initializes the panel menu
 */
void MainWindow::initPanelMenu() {
    // update the panel menu if the visibility of a panel was changed
    const auto dockWidgets = findChildren<QDockWidget *>();
    for (QDockWidget *dockWidget : dockWidgets) {
        QObject::disconnect(dockWidget, SIGNAL(visibilityChanged(bool)), this,
                            SLOT(updatePanelMenu()));

        // seems to crash the application on exit
        //        connect(dockWidget, &QDockWidget::visibilityChanged, this,
        //        [this](){
        //            updatePanelMenu();
        //        });

        // this connect works without crash, it doesn't seem to trigger on exit
        QObject::connect(dockWidget, SIGNAL(visibilityChanged(bool)), this,
                         SLOT(updatePanelMenu()));

        // we are disabling the dock widget context menu to prevent enabling
        // of the note subfolder toolbar if subfolders are disabled
        dockWidget->setContextMenuPolicy(Qt::PreventContextMenu);
    }
}

/**
 * Initializes the toolbar menu
 */
void MainWindow::initToolbarMenu() {
    // update the toolbar menu if the visibility of a toolbar was changed
    const auto toolbars = findChildren<QToolBar *>();
    for (QToolBar *toolbar : toolbars) {
        // in case the connection was already established
        QObject::disconnect(toolbar, &QToolBar::visibilityChanged, this,
                            &MainWindow::updateToolbarMenu);
        QObject::connect(toolbar, &QToolBar::visibilityChanged, this,
                         &MainWindow::updateToolbarMenu);

        // we are disabling the toolbar context menu to prevent enabling of the
        // note subfolder toolbar if subfolders are disabled
        toolbar->setContextMenuPolicy(Qt::PreventContextMenu);
    }
}

/**
 * Updates the panel menu entries
 */
void MainWindow::updatePanelMenu() {
    qDebug() << __func__ << " - 'updatePanelMenu'";

    ui->menuPanels->clear();
    SettingsService settings;

    const auto dockWidgets = findChildren<QDockWidget *>();
    for (QDockWidget *dockWidget : dockWidgets) {
        auto *action = new QAction(this);
        const QString objectName = QStringLiteral("togglePanel-") + dockWidget->objectName();

        action->setText(tr("Show %1 panel").arg(dockWidget->windowTitle()));
        action->setObjectName(objectName);
        action->setCheckable(true);
        action->setChecked(!dockWidget->isHidden());

        // disable the noteSubFolderDockWidget menu entry if subfolders are
        // not enabled
        if (dockWidget->objectName() == QStringLiteral("noteSubFolderDockWidget") &&
            !NoteFolder::isCurrentShowSubfolders()) {
            action->setEnabled(false);
        }

        // try to load a key sequence from the settings
        QKeySequence shortcut = QKeySequence(
            settings.value(QStringLiteral("Shortcuts/MainWindow-") + objectName).toString());
        action->setShortcut(shortcut);

        // toggle the panel if the checkbox was triggered
        connect(action, &QAction::triggered, this, [this, dockWidget]() {
            togglePanelVisibility(dockWidget->objectName());
            updateJumpToActionsAvailability();
        });

        ui->menuPanels->addAction(action);
    }

    updateJumpToActionsAvailability();

    // update the preview in case it was disabled previously
    if (_notePreviewIsCentralWidget ||
        ((_notePreviewDockWidget != nullptr) && _notePreviewDockWidget->isVisible())) {
        setNoteTextFromNote(&currentNote, true);
    }
}

/**
 * Updates the toolbar menu entries
 */
void MainWindow::updateToolbarMenu() {
    ui->menuToolbars->clear();

    const auto toolbars = findChildren<QToolBar *>();
    for (QToolBar *toolbar : toolbars) {
        auto *action = new QAction(this);
        action->setText(tr("Show %1").arg(toolbar->windowTitle()));
        action->setObjectName(QStringLiteral("toggleToolBar-") + toolbar->objectName());
        action->setCheckable(true);
        action->setChecked(!toolbar->isHidden());

        // toggle the panel if the checkbox was triggered
        connect(action, &QAction::triggered, this,
                [this, toolbar]() { toggleToolbarVisibility(toolbar->objectName()); });

        ui->menuToolbars->addAction(action);
    }
}

/**
 * Toggles the visibility of a panel by object name
 *
 * @param objectName
 */
void MainWindow::togglePanelVisibility(const QString &objectName) {
    auto *dockWidget = findChild<QDockWidget *>(objectName);

    if (dockWidget == nullptr) {
        return;
    }

    // to prevent crashes if updatePanelMenu removes all actions
    const QSignalBlocker blocker(dockWidget);
    Q_UNUSED(blocker)

    bool newVisibility = dockWidget->isHidden();

    // remember that the user wanted the note subfolder dock widget to be set
    // to visible or invisible
    if (objectName == QStringLiteral("noteSubFolderDockWidget")) {
        _noteSubFolderDockWidgetVisible = newVisibility;

        // don't allow the note subfolder dock widget to be visible if the
        // note folder has no subfolders activated or if the note tree feature is enabled
        if (newVisibility) {
            newVisibility =
                NoteFolder::isCurrentShowSubfolders() && !Utils::Misc::isEnableNoteTree();
        }
    }

    dockWidget->setVisible(newVisibility);

    // filter notes again according to new widget state
    filterNotes();

    // Ensure we have the latest note preview
    if (dockWidget == _notePreviewDockWidget && dockWidget->isVisible()) {
        refreshNotePreview(true);
    }

    if (objectName == QStringLiteral("noteGraphicsViewDockWidget")) {
        updateNoteGraphicsView();
    }

    // Store the layout to persist the panel visibility change
    storeCurrentLayout();
}

/**
 * Toggles the visibility of a toolbar by object name
 *
 * @param objectName
 */
void MainWindow::toggleToolbarVisibility(const QString &objectName) {
    auto *toolbar = findChild<QToolBar *>(objectName);

    if (toolbar == nullptr) {
        return;
    }

    // to prevent crashes if updateToolbarMenu removes all actions
    const QSignalBlocker blocker(toolbar);
    Q_UNUSED(blocker)

    const bool newVisibility = toolbar->isHidden();
    toolbar->setVisible(newVisibility);

    // Store the layout to persist the toolbar visibility change
    storeCurrentLayout();
}

/**
 * Restores the distraction free mode
 */
void MainWindow::restoreDistractionFreeMode() {
    _distractionFreeManager->restoreDistractionFreeMode();
}

/**
 * Checks if we are in distraction free mode
 */
bool MainWindow::isInDistractionFreeMode() {
    return DistractionFreeManager::isInDistractionFreeMode();
}

/**
 * Toggles the distraction free mode
 */
void MainWindow::toggleDistractionFreeMode() {
    _distractionFreeManager->toggleDistractionFreeMode();
}

/**
 * Applies the accent color of the current color mode (if one is set) to the
 * application stylesheet
 *
 * @param appStyleSheet the application stylesheet to modify
 * @param darkMode true if the qdarkstyle stylesheet is used
 */
void MainWindow::applyAccentColor(QString &appStyleSheet, bool darkMode) {
    const QColor accentColor(SettingsService().value(QStringLiteral("accentColor")).toString());

    if (!accentColor.isValid()) {
        return;
    }

    // Replace the orange accent color that is hardcoded in qdarkstyle
    if (darkMode) {
        appStyleSheet.replace(QStringLiteral("#c64a13"), accentColor.name(), Qt::CaseInsensitive);
    }

    // Use black or white text on the accent color, depending on its perceived brightness
    const double luminance =
        0.299 * accentColor.red() + 0.587 * accentColor.green() + 0.114 * accentColor.blue();
    const QString textColorName =
        luminance > 150 ? QStringLiteral("#000000") : QStringLiteral("#ffffff");

    // Set the selection colors for all widgets (including the note text edit),
    // this also works if qdarkstyle isn't used
    appStyleSheet += QStringLiteral("QWidget{selection-background-color:%1;selection-color:%2;}")
                         .arg(accentColor.name(), textColorName);
}

/**
 * Does some basic styling
 */
void MainWindow::initStyling() {
    SettingsService settings;
    const bool darkMode = settings.value(QStringLiteral("darkMode")).toBool();
    QString appStyleSheet;
    QString noteTagFrameColorName;

    // turn on the dark mode if enabled
    if (darkMode) {
        QFile f(QStringLiteral(":qdarkstyle/style.qss"));
        if (!f.exists()) {
            qWarning("Unable to set stylesheet, file not found!");
        } else if (!f.open(QFile::ReadOnly | QFile::Text)) {
            qWarning() << "Failed to open file:" << f.fileName();
        } else {
            QTextStream ts(&f);
            appStyleSheet = ts.readAll();
            f.close();
        }

        // QTextEdit background color of qdarkstyle
        noteTagFrameColorName = QStringLiteral("#201F1F");
    } else {
        QPalette palette;
        const QColor &color = palette.color(QPalette::Base);
        noteTagFrameColorName = color.name();
    }

    _styledPaletteBaseColor = QPalette().color(QPalette::Base);

    applyAccentColor(appStyleSheet, darkMode);

    // get the color name of the background color of the default text
    // highlighting item
    const QString fgColorName =
        Utils::Schema::schemaSettings
            ->getForegroundColor(MarkdownHighlighter::HighlighterState::NoState)
            .name();
    const QString bgColorName =
        Utils::Schema::schemaSettings
            ->getBackgroundColor(MarkdownHighlighter::HighlighterState::NoState)
            .name();

    // set the foreground and background color for the note text edits
    appStyleSheet += QStringLiteral("QMarkdownTextEdit{color:%1;background-color:%2;}")
                         .arg(fgColorName, bgColorName);
    appStyleSheet += QStringLiteral(
                         "QPlainTextEdit#referenceNoteTextEdit "
                         "{color:%1;background-color:%2;border:none;}")
                         .arg(fgColorName, bgColorName);

    // set the background color for the note tag frame and its children QFrames
    appStyleSheet += QStringLiteral(
                         "QFrame#noteTagFrame, QFrame#noteTagFrame QFrame "
                         "{background-color: %1;}")
                         .arg(noteTagFrameColorName);

    // Keep stylesheets that were added by scripts with script.addStyleSheet(),
    // so they survive switching color modes
    static const QRegularExpression customStyleSheetRegExp(
        QRegularExpression::escape(QStringLiteral("\n/* BEGIN CUSTOM STYLESHEET */")) +
            QStringLiteral(".*?") +
            QRegularExpression::escape(QStringLiteral("/* END CUSTOM STYLESHEET */")),
        QRegularExpression::DotMatchesEverythingOption);
    QRegularExpressionMatchIterator customStyleSheetIterator =
        customStyleSheetRegExp.globalMatch(qApp->styleSheet());
    while (customStyleSheetIterator.hasNext()) {
        appStyleSheet += customStyleSheetIterator.next().captured(0);
    }

    qApp->setStyleSheet(appStyleSheet);

#if (QT_VERSION >= QT_VERSION_CHECK(5, 4, 0))
    QTimer::singleShot(1, this, [] {
#endif
        Utils::Gui::updateInterfaceFontSize();
#if (QT_VERSION >= QT_VERSION_CHECK(5, 4, 0))
    });
#endif

    if (!isInDistractionFreeMode()) {
        ui->noteTextEdit->setPaperMargins(0);
        ui->encryptedNoteTextEdit->setPaperMargins(0);
    }

#ifdef Q_OS_MAC
    // no stylesheets needed for macOS, the margins doesn't work the same there
    ui->tagFrame->setStyleSheet(QString());
    ui->notesListFrame->setStyleSheet(QString());
    ui->noteListSubFrame->setStyleSheet(QString());
    ui->navigationFrame->setStyleSheet(QString());
    ui->noteEditTabWidget->setStyleSheet(QString());
    ui->navigationTabWidget->setStyleSheet(QString());
    ui->noteViewFrame->setStyleSheet(QString());

    // add some margins in macOS to match the styling of the note list
    ui->navigationFrame->setContentsMargins(3, 0, 3, 0);

    // add a padding for the note tag frame so the `add tag` button doesn't
    // stick to the right corner
    ui->noteTagFrame->setStyleSheet("QFrame {border: none; padding-right: 5px;}");
#endif

    // Disconnect first to avoid duplicate connections when initStyling() is
    // called multiple times (e.g. during live dark mode preview in settings)
    disconnect(ui->noteTextEdit->verticalScrollBar(), SIGNAL(valueChanged(int)), this,
               SLOT(noteTextSliderValueChanged(int)));
    disconnect(ui->encryptedNoteTextEdit->verticalScrollBar(), SIGNAL(valueChanged(int)), this,
               SLOT(noteTextSliderValueChanged(int)));

    // move the note view scrollbar when the note edit scrollbar was moved
    connect(ui->noteTextEdit->verticalScrollBar(), SIGNAL(valueChanged(int)), this,
            SLOT(noteTextSliderValueChanged(int)));
    connect(ui->encryptedNoteTextEdit->verticalScrollBar(), SIGNAL(valueChanged(int)), this,
            SLOT(noteTextSliderValueChanged(int)));

    // move the note edit scrollbar when the note view scrollbar was moved
#ifdef USE_QLITEHTML
    disconnect(_notePreviewWidget->verticalScrollBar(), SIGNAL(valueChanged(int)), this,
               SLOT(noteViewSliderValueChanged(int)));
    connect(_notePreviewWidget->verticalScrollBar(), SIGNAL(valueChanged(int)), this,
            SLOT(noteViewSliderValueChanged(int)));
#else
    disconnect(ui->noteTextView->verticalScrollBar(), SIGNAL(valueChanged(int)), this,
               SLOT(noteViewSliderValueChanged(int)));
    connect(ui->noteTextView->verticalScrollBar(), SIGNAL(valueChanged(int)), this,
            SLOT(noteViewSliderValueChanged(int)));
#endif

    // hide the combo box if it looses focus if it should not be viewed
    disconnect(ui->noteFolderComboBox, &ComboBox::focusOut, this,
               &MainWindow::hideNoteFolderComboBoxIfNeeded);
    connect(ui->noteFolderComboBox, &ComboBox::focusOut, this,
            &MainWindow::hideNoteFolderComboBoxIfNeeded);

    Utils::Gui::fixDarkModeIcons(this);
}

void MainWindow::applyDarkModeSettings() {
    SettingsService settings;
    const bool systemIconTheme = settings.value(QStringLiteral("systemIconTheme")).toBool();

    if (systemIconTheme) {
        QIcon::setThemeName(qApp->property("systemIconThemeName").toString());
    } else {
        const bool internalIconTheme = settings.value(QStringLiteral("internalIconTheme")).toBool();

#if (QT_VERSION >= QT_VERSION_CHECK(5, 12, 0))
        if (!internalIconTheme && QIcon::themeName().isEmpty()) {
            QIcon::setThemeName(QIcon::fallbackThemeName());
        }
#endif

        const bool darkModeIconTheme = Utils::Misc::isDarkModeIconTheme();
        const bool useInternalIconTheme =
            internalIconTheme || QIcon::themeName().isEmpty() ||
            (QIcon::themeName() == QLatin1String("breeze-qownnotes")) ||
            (QIcon::themeName() == QLatin1String("breeze-dark-qownnotes"));

        if (darkModeIconTheme || useInternalIconTheme) {
            QIcon::setThemeName(darkModeIconTheme ? QStringLiteral("breeze-dark-qownnotes")
                                                  : QStringLiteral("breeze-qownnotes"));
        }
    }

    // The color scheme depends on whether the dark mode theme is used
    Utils::Gui::applyKdeColorScheme();
    initStyling();
    setWindowIcon(getSystemTrayIcon());

    if (_systemTrayManager != nullptr && _systemTrayManager->trayIcon() != nullptr) {
        _systemTrayManager->trayIcon()->setIcon(getSystemTrayIcon());
    }

    readSettingsFromSettingsDialog();
    Q_EMIT settingsChanged();
#ifdef USE_QLITEHTML
    // Update the QLiteHtml viewport background color and search widget dark
    // mode to match the new theme before regenerating the note preview
    _notePreviewWidget->updateBackground();
#endif
    forceRegenerateNotePreview();
}

/**
 * Moves the note view scrollbar when the note edit scrollbar was moved
 */
void MainWindow::noteTextSliderValueChanged(int value, bool force) {
    // don't react if note text edit doesn't have the focus
    if (!activeNoteTextEdit()->hasFocus() && !force) {
        return;
    }

    QScrollBar *editScrollBar = activeNoteTextEdit()->verticalScrollBar();
#ifdef USE_QLITEHTML
    QScrollBar *viewScrollBar = _notePreviewWidget->verticalScrollBar();
#else
    QScrollBar *viewScrollBar = ui->noteTextView->verticalScrollBar();
#endif

    const float editScrollFactor = static_cast<float>(value) / editScrollBar->maximum();
    const int viewPosition = static_cast<int>(viewScrollBar->maximum() * editScrollFactor);

    // set the scroll position in the note text view
    viewScrollBar->setSliderPosition(viewPosition);
}

/**
 * Moves the note edit scrollbar when the note view scrollbar was moved
 */
void MainWindow::noteViewSliderValueChanged(int value, bool force) {
    // don't react if note text view doesn't have the focus

#ifdef USE_QLITEHTML
    if (!_notePreviewWidget->hasFocus() && !force) {
#else
    if (!ui->noteTextView->hasFocus() && !force) {
#endif
        return;
    }

    QScrollBar *editScrollBar = activeNoteTextEdit()->verticalScrollBar();
#ifdef USE_QLITEHTML
    QScrollBar *viewScrollBar = _notePreviewWidget->verticalScrollBar();
#else
    QScrollBar *viewScrollBar = ui->noteTextView->verticalScrollBar();
#endif

    const float editScrollFactor = static_cast<float>(value) / viewScrollBar->maximum();

    const int editPosition = static_cast<int>(editScrollBar->maximum() * editScrollFactor);

    // for some reason we get some int-min value here sometimes
    if (editPosition < 0) {
        return;
    }

    // set the scroll position in the note text edit
    editScrollBar->setSliderPosition(editPosition);
}

/**
 * Enables or disables the distraction free mode
 */
void MainWindow::setDistractionFreeMode(const bool enabled) {
    _distractionFreeManager->setDistractionFreeMode(enabled);
}

/**
 * Sets the distraction free mode if it is currently other than we want it to be
 */
void MainWindow::changeDistractionFreeMode(const bool enabled) {
    _distractionFreeManager->changeDistractionFreeMode(enabled);
}

/**
 * Shows a status bar message if not in distraction free mode
 */
void MainWindow::showStatusBarMessage(const QString &message, const QString &symbol, int timeout) {
    // Add a symbol to the message
    const QString text = symbol.isEmpty() ? message : QStringLiteral("%1 %2").arg(symbol, message);

    // If timeout is smaller than 100, it is in seconds
    if (timeout < 100) {
        timeout = timeout * 1000;
    }

    if (!isInDistractionFreeMode()) {
        ui->statusBar->showMessage(text, timeout);
    }

    // Write to the log widget
    emit log(LogWidget::StatusLogType, text);
}

void MainWindow::showStatusBarMessage(const QString &message, int timeout) {
    showStatusBarMessage(message, QString(), timeout);
}

/**
 * Sets the shortcuts for the note bookmarks up
 */
/**
 * Sets up the note bookmark actions in the menu
 * This supersedes the old raw QShortcut approach so that shortcuts are
 * configurable via the shortcut settings dialog
 */
void MainWindow::setupNoteBookmarkShortcuts() {
    // Map slot number to the corresponding store/goto actions defined in mainwindow.ui
    const QList<QAction *> storeActions = {
        ui->actionStore_note_bookmark_1, ui->actionStore_note_bookmark_2,
        ui->actionStore_note_bookmark_3, ui->actionStore_note_bookmark_4,
        ui->actionStore_note_bookmark_5, ui->actionStore_note_bookmark_6,
        ui->actionStore_note_bookmark_7, ui->actionStore_note_bookmark_8,
        ui->actionStore_note_bookmark_9,
    };

    const QList<QAction *> gotoActions = {
        ui->actionGoto_note_bookmark_1, ui->actionGoto_note_bookmark_2,
        ui->actionGoto_note_bookmark_3, ui->actionGoto_note_bookmark_4,
        ui->actionGoto_note_bookmark_5, ui->actionGoto_note_bookmark_6,
        ui->actionGoto_note_bookmark_7, ui->actionGoto_note_bookmark_8,
        ui->actionGoto_note_bookmark_9,
    };

    for (int i = 0; i < 9; i++) {
        const int slot = i + 1;

        connect(storeActions[i], &QAction::triggered, this,
                [this, slot]() { storeNoteBookmark(slot); });

        connect(gotoActions[i], &QAction::triggered, this,
                [this, slot]() { gotoNoteBookmark(slot); });
    }

    // Gray out the "Store note bookmark" sub-menu when the note editor does not have focus,
    // since storing a bookmark only works when the note text edit is focused
    connect(ui->menuNavigation, &QMenu::aboutToShow, this,
            [this]() { ui->menuStore_note_bookmark->setEnabled(ui->noteTextEdit->hasFocus()); });
}

/*
 * Loads the menu entries for the note folders
 */
void MainWindow::loadNoteFolderListMenu() {
    // clear menu list
    // we must not do this, because the app might crash if trackAction() is
    // called, because the action was triggered and then removed
    //    ui->noteFoldersMenu->clear();

    // find all actions of the recent note folders menu
    const QList<QAction *> actions = ui->noteFoldersMenu->findChildren<QAction *>();

    // loop through all actions of the recent note folders menu and hide them
    // this is a workaround because the app might crash if trackAction() is
    // called, because the action was triggered and then removed
    int c = 0;
    for (QAction *action : actions) {
        // start with the 2nd item, the first item is the menu itself
        if (c++ > 0) {
            // hide menu item
            action->setVisible(false);
        }
    }

    const auto noteFolders = NoteFolder::fetchAll();
    const auto noteFoldersCount = noteFolders.count();

    const QSignalBlocker blocker(ui->noteFolderComboBox);
    Q_UNUSED(blocker)

    ui->noteFolderComboBox->clear();
    int index = 0;
    int noteFolderComboBoxIndex = 0;

    // clear all note folder buttons
    if (_useNoteFolderButtons) {
        QLayoutItem *child;

        while ((child = _noteFolderDockWidgetFrame->layout()->takeAt(0)) != nullptr) {
            _noteFolderDockWidgetFrame->layout()->removeWidget(child->widget());
            delete child->widget();
            delete child;
        }
    }

    // populate the note folder list
    if (noteFoldersCount > 0) {
        QFont font;

        for (const NoteFolder &noteFolder : noteFolders) {
            // don't show not existing folders or if path is empty
            if (!noteFolder.localPathExists()) {
                continue;
            }

            const int folderId = noteFolder.getId();
            const QString name = noteFolder.getName();
            const bool isCurrentNoteFolder = noteFolder.isCurrent();

            // add an entry to the combo box
            ui->noteFolderComboBox->addItem(name, folderId);

            // add a menu entry
            QAction *action = ui->noteFoldersMenu->addAction(name);
            action->setData(folderId);
            action->setToolTip(noteFolder.getLocalPath());
            action->setStatusTip(noteFolder.getLocalPath());
            action->setObjectName(QStringLiteral("noteFolder-") + QString::number(folderId));
            action->setIcon(Utils::Gui::folderIcon());

            if (isCurrentNoteFolder) {
                font = action->font();
                font.setBold(true);
                action->setFont(font);

                noteFolderComboBoxIndex = index;
            }

            connect(action, &QAction::triggered, this,
                    [this, folderId]() { changeNoteFolder(folderId); });

            // add note folder button if enabled
            if (_useNoteFolderButtons) {
                auto *button = new QPushButton(name);
                button->setToolTip(tr("Switch to note folder"));

                if (isCurrentNoteFolder) {
                    button->setFont(font);
                }

                _noteFolderDockWidgetFrame->layout()->addWidget(button);

                connect(button, &QPushButton::pressed, this,
                        [this, folderId]() { changeNoteFolder(folderId); });
            }

            ++index;
        }

        // set the current row
        ui->noteFolderComboBox->setCurrentIndex(noteFolderComboBoxIndex);
    }
}

/*
 * Set a new note folder
 */
bool MainWindow::changeNoteFolder(const int noteFolderId, const bool forceChange) {
    const int currentNoteFolderId = NoteFolder::currentNoteFolderId();

    // store the current position in the note of the current note folder
    _activeNoteFolderNotePositions[currentNoteFolderId] =
        NoteHistoryItem(&currentNote, ui->noteTextEdit);

    // store the note history of the old note folder
    noteHistory.storeForCurrentNoteFolder();

    Utils::Gui::storeNoteTabs(ui->noteEditTabWidget);

    // recheck for broken tag note links
    resetBrokenTagNotesLinkFlag();

    const NoteFolder noteFolder = NoteFolder::fetch(noteFolderId);
    if (!noteFolder.isFetched()) {
        return false;
    }

    if (noteFolder.isCurrent() && !forceChange) {
        return false;
    }

    QString folderName = noteFolder.getLocalPath();
    const QString oldPath = this->notesPath;
    const bool notesPathChanged = (oldPath != folderName);

    // reload notes if notes folder was changed
    if (notesPathChanged) {
        // Store everything before changing folder
        storeUpdatedNotesToDisk();

        if (Note::hasDirtyNotes()) {
            loadNoteFolderListMenu();
            QMessageBox::warning(
                this, tr("Could not switch note folder"),
                tr("Modified notes could not be written to disk. Please resolve the problem and "
                   "try switching note folders again."));
            return false;
        }

        closeReferenceNote();

        const QSignalBlocker blocker2(this->ui->searchLineEdit);
        {
            Q_UNUSED(blocker2)
            ui->searchLineEdit->clear();
        }

        // commit the changes in the current note folder to git
        gitCommitCurrentNoteFolder();

        // update the recent note folder list
        storeRecentNoteFolder(this->notesPath, folderName);

        // Switch the active note folder only after all pending writes for the
        // current folder were flushed to disk.
        noteFolder.setAsCurrent();

        // Rebuild the selector and menu after switching so the newly active
        // note folder stays selected in the UI.
        loadNoteFolderListMenu();

        // change notes path
        this->notesPath = folderName;

        // store notesPath setting
        SettingsService settings;
        // make the path relative to the portable data path if we are in
        // portable mode
        settings.setValue(
            QStringLiteral("notesPath"),
            Utils::Misc::makePathRelativeToPortableDataPathIfNeeded(std::move(folderName)));

        // we have to unset the current note otherwise it might show up after
        // switching to another note folder
        unsetCurrentNote();
    } else {
        noteFolder.setAsCurrent();

        // Keep selector and Note -> Note folders menu in sync when switching
        // between folders that share the same path.
        loadNoteFolderListMenu();
    }

    buildNotesIndexAndLoadNoteDirectoryList(false, !notesPathChanged, false);

    // update the current folder tooltip
    updateCurrentFolderTooltip();

    // restore the note tabs
    Utils::Gui::restoreNoteTabs(ui->noteEditTabWidget, ui->noteEditTabWidgetLayout);

    // restore the note history of the new note folder
    noteHistory.restoreForCurrentNoteFolder();

    // check if there is a note name set and jump to it
    QString noteName = _activeNoteFolderNotePositions[noteFolderId].getNoteName();

    // if there was no NoteHistory found try the note history
    if (noteName.isEmpty()) {
        _activeNoteFolderNotePositions[noteFolderId] = noteHistory.getCurrentHistoryItem();
        noteName = _activeNoteFolderNotePositions[noteFolderId].getNoteName();
    }

    if (!noteName.isEmpty()) {
        jumpToNoteName(noteName);

        // restore the current position in the note
        _activeNoteFolderNotePositions[noteFolderId].restoreTextEditPosition(ui->noteTextEdit);
    }

    if (notesPathChanged) {
        // commit the changes in the selected note folder to git
        gitCommitCurrentNoteFolder();
    }

    updateCloudActionsEnabled();
    updateDeckInsertActionVisibility();
    generateSystemTrayContextMenu();
    updateWindowTitle();
    _noteTabManager->_lastNoteId = 0;

    // Update the ignored click url regexps for the note text edits
    ui->encryptedNoteTextEdit->updateIgnoredClickUrlRegexps();
    ui->noteTextEdit->updateIgnoredClickUrlRegexps();

    return true;
}

/*
 * Adds and removes a folder from the recent note folders
 */
void MainWindow::storeRecentNoteFolder(const QString &addFolderName,
                                       const QString &removeFolderName) {
    SettingsService settings;
    QStringList recentNoteFolders =
        settings.value(QStringLiteral("recentNoteFolders")).toStringList();

    recentNoteFolders.removeAll(addFolderName);
    recentNoteFolders.removeAll(removeFolderName);

    // remove empty paths
    recentNoteFolders.removeAll(QLatin1String(""));

    if (addFolderName != removeFolderName) {
        recentNoteFolders.prepend(addFolderName);
    }

    settings.setValue(QStringLiteral("recentNoteFolders"), recentNoteFolders);
    // reload menu
    loadNoteFolderListMenu();
}

int MainWindow::openNoteDiffDialog(Note changedNote) {
    if (this->noteDiffDialog->isVisible()) {
        this->noteDiffDialog->close();
    }

    qDebug() << __func__ << " - 'changedNote': " << changedNote;

    SettingsService settings;

    // check if we should ignore all changes
    if (settings.value(QStringLiteral("ignoreAllExternalModifications")).toBool()) {
        return NoteDiffDialog::Ignore;
    }

    // check if we should accept all changes
    if (settings.value(QStringLiteral("acceptAllExternalModifications")).toBool()) {
        return NoteDiffDialog::Reload;
    }

    const QString text1 = this->ui->noteTextEdit->toPlainText();

    changedNote.updateNoteTextFromDisk();
    const QString text2 = changedNote.getNoteText();

    //    qDebug() << __func__ << " - 'text1': " << text1;
    //    qDebug() << __func__ << " - 'text2': " << text2;

    diff_match_patch diff;
    QList<Diff> diffList = diff.diff_main(text1, text2);

    // Group the changes to whole words, so the differences are easier to read
    diff.diff_cleanupSemantic(diffList);

    const QString html = diff.diff_prettyHtml(diffList);
    //    qDebug() << __func__ << " - 'html': " << html;

    this->noteDiffDialog = new NoteDiffDialog(this, html);
    const QScopedValueRollback<bool> reviewingExternalChanges(_noteDiffDialogExecuting, true);
    this->noteDiffDialog->exec();

    int result = this->noteDiffDialog->resultActionRole();
    return result;
}

void MainWindow::createSystemTrayIcon() { _systemTrayManager->createSystemTrayIcon(); }

/**
 * Returns a proper system tray icon
 *
 * @return
 */
QIcon MainWindow::getSystemTrayIcon() { return SystemTrayManager::getSystemTrayIcon(); }

/**
 * Creates the items in the note tree widget from the note and note sub
 * folder tables
 */
void MainWindow::loadNoteDirectoryList() { _noteIndexManager->loadNoteDirectoryList(); }

/**
 * Adds a note to the note tree widget
 */
bool MainWindow::addNoteToNoteTreeWidget(const Note &note, QTreeWidgetItem *parent) {
    return _noteTreeManager->addNoteToNoteTreeWidget(note, parent);
}

void MainWindow::updateNoteTreeWidgetItem(const Note &note, QTreeWidgetItem *noteItem) {
    _noteTreeManager->updateNoteTreeWidgetItem(note, noteItem);
}

void MainWindow::updateNoteTreeWidgetItemIcon(const Note &note) {
    _noteTreeManager->updateNoteTreeWidgetItemIcon(note);
}

/**
 * @brief makes the current note the first item in the note list without
 * reloading the whole list
 */
void MainWindow::makeCurrentNoteFirstInNoteList() {
    _noteTreeManager->makeCurrentNoteFirstInNoteList();
}

/**
 * Finds a note in the note tree widget and returns its item
 *
 * @param note
 * @return
 */
QTreeWidgetItem *MainWindow::findNoteInNoteTreeWidget(const Note &note) {
    return _noteTreeManager->findNoteInNoteTreeWidget(note);
}

QTreeWidgetItem *MainWindow::findFolderInNoteTreeWidget(int folderId) {
    return _noteTreeManager->findFolderInNoteTreeWidget(folderId);
}

void MainWindow::readSettings() {
    NoteFolder::migrateToNoteFolders();

    SettingsService settings;
    showSystemTray = settings.value(QStringLiteral("ShowSystemTray"), false).toBool();

#if (QT_VERSION >= QT_VERSION_CHECK(5, 4, 0))
    QTimer::singleShot(1, this, [this] {
#endif
        restoreGeometry(
            SettingsService().value(QStringLiteral("MainWindow/geometry")).toByteArray());
#if (QT_VERSION >= QT_VERSION_CHECK(5, 4, 0))
    });
#endif

    ui->menuBar->restoreGeometry(
        settings.value(QStringLiteral("MainWindow/menuBarGeometry")).toByteArray());

    // read all relevant settings, that can be set in the settings dialog
    readSettingsFromSettingsDialog(true);

    // get the notes path
    // prepend the portable data path if we are in portable mode
    this->notesPath = Utils::Misc::prependPortableDataPathIfNeeded(
        settings.value(QStringLiteral("notesPath")).toString());

    qDebug() << __func__ << " - 'this->notesPath': " << this->notesPath;

    // migration: remove GAnalytics-cid
    if (!settings.value(QStringLiteral("GAnalytics-cid")).toString().isEmpty()) {
        settings.remove(QStringLiteral("GAnalytics-cid"));
    }

    // let us select a folder if we haven't found one in the settings
    if (this->notesPath.isEmpty()) {
        selectCloudNotesFolder();
    }

    // migration: remove notes path from recent note folders
    if (!this->notesPath.isEmpty()) {
        QStringList recentNoteFolders =
            settings.value(QStringLiteral("recentNoteFolders")).toStringList();
        if (recentNoteFolders.contains(this->notesPath)) {
            recentNoteFolders.removeAll(this->notesPath);
            settings.setValue(QStringLiteral("recentNoteFolders"), recentNoteFolders);
        }
    }

    // set the editor width selector for the distraction free mode
    const int editorWidthMode =
        settings.value(QStringLiteral("DistractionFreeMode/editorWidthMode")).toInt();

    switch (editorWidthMode) {
        case QOwnNotesMarkdownTextEdit::Medium:
            ui->actionEditorWidthMedium->setChecked(true);
            break;
        case QOwnNotesMarkdownTextEdit::Wide:
            ui->actionEditorWidthWide->setChecked(true);
            break;
        case QOwnNotesMarkdownTextEdit::Full:
            ui->actionEditorWidthFull->setChecked(true);
            break;
        case QOwnNotesMarkdownTextEdit::Custom:
            ui->actionEditorWidthCustom->setChecked(true);
            break;
        default:
        case QOwnNotesMarkdownTextEdit::Narrow:
            ui->actionEditorWidthNarrow->setChecked(true);
            break;
    }

    // toggle the show status bar checkbox
    const bool showStatusBar = settings.value(QStringLiteral("showStatusBar"), true).toBool();
    on_actionShow_status_bar_triggered(showStatusBar);

    // toggle the show menu bar checkbox
    // use the current menu bar visibility as default (so it will not be
    // shown by default on Unity desktop)
    const bool showMenuBar =
        settings.value(QStringLiteral("showMenuBar"), !ui->menuBar->isHidden()).toBool();
    on_actionShow_menu_bar_triggered(showMenuBar);

    {
        const QSignalBlocker blocker(ui->actionAllow_note_editing);
        Q_UNUSED(blocker)

        const bool isReadOnlyModeEnabled = Utils::Misc::isReadOnlyModeEnabled();

        // Hide the action and the status bar button if read-only mode is disabled
        ui->actionAllow_note_editing->setVisible(isReadOnlyModeEnabled);
        _readOnlyButton->setVisible(isReadOnlyModeEnabled);

        bool isAllowNoteEditing = Utils::Misc::isNoteEditingAllowed();

        // If read-only mode feature is disabled, force note editing to be allowed
        if (!isReadOnlyModeEnabled) {
            isAllowNoteEditing = true;
        }

        ui->actionAllow_note_editing->setChecked(isAllowNoteEditing);
        // we want to trigger the method regardless if the button was toggled
        // or not
        on_actionAllow_note_editing_triggered(isAllowNoteEditing);
    }

    // we want to trigger the event afterward so the settings of the note edits
    // are updated
    const bool centerCursor = settings.value(QStringLiteral("Editor/centerCursor")).toBool();
    ui->actionTypewriter_mode->setChecked(centerCursor);

    // restore old spell check settings
    ui->actionCheck_spelling->setChecked(
        settings.value(QStringLiteral("checkSpelling"), true).toBool());

#ifdef LANGUAGETOOL_ENABLED
    ui->actionCheck_grammar_with_LanguageTool->setChecked(
        settings.value(QStringLiteral("languageToolEnabled"), false).toBool());
#else
    ui->actionCheck_grammar_with_LanguageTool->setVisible(false);
#endif

#ifdef HARPER_ENABLED
    ui->actionCheck_grammar_with_Harper->setChecked(
        settings.value(QStringLiteral("harperEnabled"), false).toBool());
#else
    ui->actionCheck_grammar_with_Harper->setVisible(false);
#endif

    // load backends
#ifdef ASPELL_ENABLED
    loadSpellingBackends();
#else
    ui->menuSpelling_backend->menuAction()->setVisible(false);
#endif

    // load language dicts names into menu
    // Delay loading, loading dictionary names is slow
#if (QT_VERSION >= QT_VERSION_CHECK(5, 4, 0))
    QTimer::singleShot(10, this, [this] {
#endif
        loadDictionaryNames();
#if (QT_VERSION >= QT_VERSION_CHECK(5, 4, 0))
    });
#endif

    // Enable/disable auto read-only mode
    if (!startAutoReadOnlyModeIfEnabled()) {
        _autoReadOnlyModeTimer->stop();
    }

    loadNoteBookmarks();
    buildAiToolbarAndActions();
}

bool MainWindow::startAutoReadOnlyModeIfEnabled() {
    SettingsService settings;

    // Only start auto read-only mode if the read-only mode feature is enabled
    if (Utils::Misc::isReadOnlyModeEnabled() &&
        settings.value(QStringLiteral("autoReadOnlyMode")).toBool()) {
        _autoReadOnlyModeTimer->start(
            settings.value(QStringLiteral("autoReadOnlyModeTimeout")).toInt() * 1000);

        return true;
    }

    return false;
}

/**
 * Restores the toolbars
 */
void MainWindow::restoreToolbars() {
    SettingsService settings;
    QList<ToolbarContainer> toolbarContainers;
    const int toolbarCount = settings.beginReadArray(QStringLiteral("toolbar"));

    for (int i = 0; i < toolbarCount; i++) {
        settings.setArrayIndex(i);

        ToolbarContainer toolbarContainer;

        toolbarContainer.name = settings.value(QStringLiteral("name")).toString();
        if (toolbarContainer.name.isEmpty()) {
            qWarning() << tr("Toolbar could not be loaded without name");
            continue;
        }

        toolbarContainer.title = settings.value(QStringLiteral("title")).toString();
        toolbarContainer.actions = settings.value(QStringLiteral("items")).toStringList();

        toolbarContainers.push_back(toolbarContainer);
    }

    settings.endArray();

    if (!toolbarContainers.empty()) {
        // delete the custom toolbars
        const auto toolbars = findChildren<QToolBar *>();
        for (QToolBar *toolbar : toolbars) {
            if (!toolbar->objectName().startsWith(Toolbar_Editor::customToolbarNamePrefix)) {
                continue;
            }

            delete toolbar;
        }

        for (ToolbarContainer toolbarContainer : Utils::asConst(toolbarContainers)) {
            if (toolbarContainer.toolbarFound()) {
                toolbarContainer.updateToolbar();
            } else {
                toolbarContainer.create(this);
            }
        }
    }

    // initialize the toolbar menu
    initToolbarMenu();

    // update the toolbar menu
    updateToolbarMenu();

    // initialize web app websocket connection
    QTimer::singleShot(250, this, SLOT(initWebAppClientService()));

    // Reinitialize the web app client service when settings change so that
    // token, server URL, or enable/disable changes take effect without a restart
    connect(this, &MainWindow::settingsChanged, this, &MainWindow::reinitWebAppClientService);

    // Initialize MCP server
    QTimer::singleShot(300, this, SLOT(initMcpService()));
}

/**
 * @brief Reads all relevant settings, that can be set in the settings dialog
 */
void MainWindow::readSettingsFromSettingsDialog(const bool isAppLaunch) {
    SettingsService settings;
    QString centralWidget = settings.value(QStringLiteral("centralWidget")).toString();
    if (centralWidget.isEmpty()) {
        centralWidget = settings.value(QStringLiteral("noteEditIsCentralWidget"), true).toBool()
                            ? QStringLiteral("note-edit")
                            : QStringLiteral("none");
    }

    if (centralWidgetIdentifier() != centralWidget) {
        setCentralWidgetIdentifier(centralWidget);
        storeCurrentLayout();
    }

    this->notifyAllExternalModifications =
        settings.value(QStringLiteral("notifyAllExternalModifications")).toBool();
    this->noteSaveIntervalTime = settings.value(QStringLiteral("noteSaveIntervalTime"), 10).toInt();

    // default value is 10 seconds
    if (this->noteSaveIntervalTime == 0) {
        this->noteSaveIntervalTime = 10;
        settings.setValue(QStringLiteral("noteSaveIntervalTime"), this->noteSaveIntervalTime);
    }

    // set the git commit interval time
    _gitCommitInterval = settings.value(QStringLiteral("gitCommitInterval"), 30).toInt();

    // load note text view font
    QString fontString = Utils::Misc::previewFontString();

    // store the current font if there isn't any set yet
    if (fontString.isEmpty()) {
#ifdef USE_QLITEHTML
        fontString = _notePreviewWidget->defaultFont().toString();
#else
        fontString = ui->noteTextView->font().toString();
#endif
        settings.setValue(QStringLiteral("MainWindow/noteTextView.font"), fontString);
    }

    // set the note text view font
    QFont font;
    font.fromString(fontString);
#ifdef USE_QLITEHTML
    _notePreviewWidget->setDefaultFont(font);
#else
    ui->noteTextView->setFont(font);
#endif

    // set the main toolbar icon size
    int toolBarIconSize = settings.value(QStringLiteral("MainWindow/mainToolBar.iconSize")).toInt();
    if (toolBarIconSize == 0) {
        toolBarIconSize = ui->mainToolBar->iconSize().height();
        settings.setValue(QStringLiteral("MainWindow/mainToolBar.iconSize"), toolBarIconSize);
    } else {
        QSize size(toolBarIconSize, toolBarIconSize);
        ui->mainToolBar->setIconSize(size);
        _formattingToolbar->setIconSize(size);
        _customActionToolbar->setIconSize(size);
        _insertingToolbar->setIconSize(size);
        _encryptionToolbar->setIconSize(size);
        _aiToolbarManager->aiToolbar()->setIconSize(size);
        _windowToolbar->setIconSize(size);
        _quitToolbar->setIconSize(size);
    }

    // change the search notes symbol between dark and light mode
    QString fileName = settings.value(QStringLiteral("darkModeColors")).toBool()
                           ? QStringLiteral("search-notes-dark.svg")
                           : QStringLiteral("search-notes.svg");
    QString styleSheet = ui->searchLineEdit->styleSheet();
    static const QRegularExpression re(QStringLiteral("background-image: url\\(:.+\\);"));
    styleSheet.replace(re, QStringLiteral("background-image: url(:/images/%1);").arg(fileName));
    ui->noteSubFolderLineEdit->setStyleSheet(styleSheet);
    ui->tagLineEdit->setStyleSheet(styleSheet);
    ui->searchLineEdit->setStyleSheet(styleSheet);
    ui->navigationLineEdit->setStyleSheet(styleSheet);

    // initialize the shortcuts for the actions
    initShortcuts();

    // initialize the item height of the tree widgets
    initTreeWidgetItemHeight();

    // we need to initialize the toolbar menu again in case there are new
    // toolbars
    initToolbarMenu();

    // update the toolbar menu
    updateToolbarMenu();

    // init the saved searches completer
    initSavedSearchesCompleter();

    // show or hide the note git version menu entry
    ui->actionShow_note_git_versions->setVisible(Utils::Git::hasNoteHistoryBackend());
#ifdef USE_LIBGIT2
    ui->actionShow_note_git_versions_external->setVisible(Utils::Git::hasLogCommand());
#else
    ui->actionShow_note_git_versions_external->setVisible(false);
#endif

    updateLocalTrashActionVisibility();

    // show or hide 'Find or create ...' search in Note Subfolders & Tags Panels
    ui->noteSubFolderLineEdit->setHidden(
        settings.value(QStringLiteral("noteSubfoldersPanelHideSearch")).toBool());
    ui->tagLineEdit->setHidden(settings.value(QStringLiteral("tagsPanelHideSearch")).toBool());
    ui->navigationLineEdit->setHidden(
        settings.value(QStringLiteral("navigationPanelHideSearch")).toBool());

    // set the cursor width of the note text-edits
    int cursorWidth = settings.value(QStringLiteral("cursorWidth"), 1).toInt();
    ui->noteTextEdit->setCursorWidth(cursorWidth);
    ui->encryptedNoteTextEdit->setCursorWidth(cursorWidth);

    // turn line numbers on if enabled
    bool showLineNumbersInEditor =
        settings.value(QStringLiteral("Editor/showLineNumbers")).toBool();
    ui->noteTextEdit->setLineNumberEnabled(showLineNumbersInEditor);
    ui->encryptedNoteTextEdit->setLineNumberEnabled(showLineNumbersInEditor);
    const bool headingFoldingEnabled =
        settings.value(QStringLiteral("Editor/headingFolding"), false).toBool();
    ui->actionFold_all_headings->setVisible(headingFoldingEnabled);
    ui->actionUnfold_all_headings->setVisible(headingFoldingEnabled);

    if (showLineNumbersInEditor) {
        bool darkMode = settings.value(QStringLiteral("darkMode")).toBool();
        ui->noteTextEdit->setLineNumbersCurrentLineColor(
            QColor(darkMode ? QStringLiteral("#eef067") : QStringLiteral("##141414")));
    }

    ui->noteTextEdit->setPaperMargins();
    ui->encryptedNoteTextEdit->setPaperMargins();
    _noteFilePathLabel->setVisible(
        settings.value(QStringLiteral("showStatusBarNotePath"), true).toBool());
    _noteFilePathLabel->updateText();

    if (_webSocketServerService == nullptr) {
        QTimer::singleShot(250, this, SLOT(initWebSocketServerService()));
    } else {
        _webSocketServerService->refreshServers();
    }

    // Refresh MCP server (start/stop based on settings)
    if (_mcpService == nullptr) {
        QTimer::singleShot(300, this, SLOT(initMcpService()));
    } else {
        if (McpService::isEnabled()) {
            _mcpService->start();
        } else {
            _mcpService->stop();
        }
    }

    if (settings.value(QStringLiteral("Editor/disableCursorBlinking")).toBool()) {
        qApp->setCursorFlashTime(0);
    }

    // reset cloud service instance
    CloudService::instance(true);

    // The cloud settings or the current folder's connection may have changed.
    updateCloudActionsEnabled();
    updateDeckInsertActionVisibility();

    if (!isAppLaunch) {
        // the notes need to be reloaded and subfolder panel needs to be populated
        // if subfolders were activated for a note folder in the settings
        if (NoteFolder::isCurrentShowSubfolders()) {
            buildNotesIndexAndLoadNoteDirectoryList();
        }

        // Read AI API key, in case the keys changed
        OpenAiService::instance()->setApiKeyForCurrentBackend();
    }

    initGlobalKeyboardShortcuts();

    const bool isWebAppSupportEnabled = Utils::Misc::isWebAppSupportEnabled();
    ui->actionSend_clipboard->setEnabled(isWebAppSupportEnabled);
    ui->actionSend_clipboard_as_text->setEnabled(isWebAppSupportEnabled);

    // Update the read-only mode action and status bar button visibility
    // in case the "Enable read-only mode" setting was changed
    {
        const QSignalBlocker blocker(ui->actionAllow_note_editing);
        Q_UNUSED(blocker)

        const bool isReadOnlyModeEnabled = Utils::Misc::isReadOnlyModeEnabled();

        // Hide the action and the status bar button if read-only mode is disabled
        ui->actionAllow_note_editing->setVisible(isReadOnlyModeEnabled);
        _readOnlyButton->setVisible(isReadOnlyModeEnabled);

        bool isAllowNoteEditing = Utils::Misc::isNoteEditingAllowed();

        // If read-only mode feature is disabled, force note editing to be allowed
        if (!isReadOnlyModeEnabled) {
            isAllowNoteEditing = true;
        }

        // Always sync the toolbar action checked state and the status bar
        // read-only button so they are in sync with the current editing state
        // (fixes the read-only button showing up even when editing is allowed
        // after enabling the read-only mode feature for the first time)
        ui->actionAllow_note_editing->setChecked(isAllowNoteEditing);
        on_actionAllow_note_editing_triggered(isAllowNoteEditing);
    }

    // Enable/disable auto read-only mode timer based on current settings
    if (!startAutoReadOnlyModeIfEnabled()) {
        _autoReadOnlyModeTimer->stop();
    }
}

void MainWindow::updateLocalTrashActionVisibility() {
    ui->actionShow_local_trash->setVisible(TrashItem::isLocalTrashEnabled());
}

/**
 * Initializes the item height of the tree widgets
 */
void MainWindow::initTreeWidgetItemHeight() {
    SettingsService settings;
    int height = settings.value(QStringLiteral("itemHeight")).toInt();

    // if the height was 0 set it the current height of a tree widget item
    if (height == 0) {
        QTreeWidget treeWidget(this);
        auto *treeWidgetItem = new QTreeWidgetItem();
        treeWidget.addTopLevelItem(treeWidgetItem);
        height = treeWidget.visualItemRect(treeWidgetItem).height();
        settings.setValue(QStringLiteral("itemHeight"), height);
    }

    updateTreeWidgetItemHeight(ui->tagTreeWidget, height);
    updateTreeWidgetItemHeight(ui->noteTreeWidget, height);
    updateTreeWidgetItemHeight(ui->noteSubFolderTreeWidget, height);
    updateTreeWidgetItemHeight(ui->navigationWidget, height);
    updateTreeWidgetItemHeight(ui->backlinkWidget, height);
}

/**
 * Sets height of the items of a tree widget
 *
 * @param treeWidget
 * @param height
 */
void MainWindow::updateTreeWidgetItemHeight(QTreeWidget *treeWidget, int height) {
    QString styleText = treeWidget->styleSheet();

    // remove the old height stylesheet
    static const QRegularExpression re(QStringLiteral("\nQTreeWidget::item \\{height: \\d+px\\}"),
                                       QRegularExpression::CaseInsensitiveOption);
    styleText.remove(re);

    // add the new height stylesheet
    styleText += QStringLiteral("\nQTreeWidget::item {height: %1px}").arg(QString::number(height));

    treeWidget->setStyleSheet(styleText);
}

void MainWindow::updateNoteTextFromDisk(Note note) {
    if (!note.updateNoteTextFromDisk()) {
        return;
    }

    note.setHasDirtyData(false);
    note.store();
    this->currentNote = note;
    if (_savedPropertyViewsWidget) _savedPropertyViewsWidget->scheduleRefresh();
    updateCurrentNoteTextHash();
    updateNoteEncryptionUI();

    {
        const QSignalBlocker blocker(this->ui->noteTextEdit);
        Q_UNUSED(blocker)
        this->setNoteTextFromNote(&note, false, false, true);
    }

    ScriptingService::instance()->onCurrentNoteChanged(&currentNote);
}

void MainWindow::notesWereModified(const QString &str) {
    _noteIndexManager->notesWereModified(str);
}

void MainWindow::notesDirectoryWasModified(const QString &str) {
    _noteIndexManager->notesDirectoryWasModified(str);
}

/**
 * Checks if the note view needs an update because the text has changed
 */
void MainWindow::noteViewUpdateTimerSlot() {
    if (_noteViewNeedsUpdate) {
        if (isMarkdownViewEnabled()) {
            setNoteTextFromNote(&currentNote, true);
        }
        _noteViewNeedsUpdate = false;
    }
    _noteViewUpdateTimer->start(2000);
}

void MainWindow::autoReadOnlyModeTimerSlot() {
    // Disable note editing if it was enabled
    if (ui->actionAllow_note_editing->isChecked()) {
        ui->actionAllow_note_editing->trigger();
    }

    // Start timer again
    startAutoReadOnlyModeIfEnabled();
}

void MainWindow::storeUpdatedNotesToDisk() {
    // A mismatch with the file on disk is not evidence of an edit. The file
    // may have changed externally while the editor is still showing old text.
    if (!ui->encryptedNoteTextEdit->isHidden() || ui->noteTextEdit->document()->isModified()) {
        noteTextEditTextWasUpdated();
    }
    _noteIndexManager->storeUpdatedNotesToDisk();
}

/**
 * Shows alerts for calendar items with an alarm date in the current minute
 * Also checks for expired note crypto keys
 */
void MainWindow::frequentPeriodicChecker() { _noteIndexManager->frequentPeriodicChecker(); }

/**
 * Does the setup the status bar widgets
 */
void MainWindow::setupStatusBarWidgets() {
    /*
     * setup of file path label
     */
    _noteFilePathLabel = new NoteFilePathLabel(this);
    ui->statusBar->addWidget(_noteFilePathLabel);

    initializeOpenAiActivitySpinner();
    ui->statusBar->addPermanentWidget(_aiToolbarManager->openAiActivitySpinner());

    /*
     * setup of readonly button
     */
    _readOnlyButton->setText(tr("Read-only"));
    _readOnlyButton->setToolTip(
        tr("Note editing is disabled, click to "
           "enable"));
    _readOnlyButton->setStyleSheet(QStringLiteral("QPushButton {padding: 0 5px}"));
    _readOnlyButton->setFlat(true);
    _readOnlyButton->setHidden(Utils::Misc::isNoteEditingAllowed());

    connect(_readOnlyButton, &QPushButton::pressed, this, &MainWindow::allowNoteEditing);

    ui->statusBar->addPermanentWidget(_readOnlyButton);

    /*
     * setup of line number label
     */
    _noteEditLineNumberLabel = new QLabel(this);
    _noteEditLineNumberLabel->setText(QStringLiteral("0:0"));
    _noteEditLineNumberLabel->setToolTip(tr("Line numbers"));
    _noteEditLineNumberLabel->setContentsMargins(5, 0, 5, 0);

    ui->statusBar->addPermanentWidget(_noteEditLineNumberLabel);

    _noteEditStatisticsLabel = new QLabel(this);
    _noteEditStatisticsLabel->setContentsMargins(5, 0, 5, 0);
    _noteEditStatisticsLabel->setVisible(
        SettingsService().value(QStringLiteral("Editor/showNoteTextStats"), false).toBool());

    ui->statusBar->addPermanentWidget(_noteEditStatisticsLabel);

    setupWebAppStatusButton();
    ui->statusBar->addPermanentWidget(_webAppStatusButton);

    /*
     * setup of update available button
     */
    _updateAvailableButton = new QPushButton(this);
    _updateAvailableButton->setFlat(true);
    _updateAvailableButton->setToolTip(
        tr("Click here to see what has changed and to be able to "
           "update to the latest version"));
    _updateAvailableButton->hide();
    _updateAvailableButton->setStyleSheet(QStringLiteral("QPushButton {padding: 0 5px}"));

    connect(_updateAvailableButton, &QPushButton::pressed, this,
            &MainWindow::on_actionCheck_for_updates_triggered);

    ui->statusBar->addPermanentWidget(_updateAvailableButton);
}

void MainWindow::setupWebAppStatusButton() {
    _webAppStatusButton->setFlat(true);
    _webAppStatusButton->setText(tr("Web"));
    _webAppStatusButton->setStyleSheet(QStringLiteral("QPushButton {padding: 0 5px}"));
    _webAppStatusButton->setContextMenuPolicy(Qt::CustomContextMenu);

    connect(_webAppStatusButton, &QWidget::customContextMenuRequested, this,
            &MainWindow::showWebAppStatusContextMenu);

    updateWebAppStatusButton();
}

void MainWindow::connectWebAppClientServiceSignals() {
    if (_webAppClientService == nullptr) {
        return;
    }

    connect(_webAppClientService, &WebAppClientService::connectionStateChanged, this,
            [this](bool) { updateWebAppStatusButton(); });
    connect(_webAppClientService, &WebAppClientService::connectedDevicesUpdated, this,
            &MainWindow::updateWebAppConnectedDevices);
}

void MainWindow::updateWebAppStatusButton() {
    if (_webAppStatusButton == nullptr) {
        return;
    }

    const bool enabled = Utils::Misc::isWebAppSupportEnabled();
    const bool connected =
        _webAppClientService != nullptr && _webAppClientService->checkIsConnected();
    _webAppStatusButton->setVisible(enabled);
    _webAppStatusButton->setToolTip(connected ? tr("Web app is connected")
                                              : tr("Web app is not connected"));
    _webAppStatusButton->setStyleSheet(
        connected ? QStringLiteral("QPushButton {padding: 0 5px; color: #2e7d32}")
                  : QStringLiteral("QPushButton {padding: 0 5px; color: #b71c1c}"));
}

void MainWindow::updateWebAppConnectedDevices(const QStringList &deviceNames) {
    _webAppConnectedDevices = deviceNames;
    updateWebAppStatusButton();
}

void MainWindow::showWebAppStatusContextMenu(const QPoint &point) {
    if (_webAppStatusButton == nullptr || !Utils::Misc::isWebAppSupportEnabled()) {
        return;
    }

    const bool connected =
        _webAppClientService != nullptr && _webAppClientService->checkIsConnected();
    if (connected) {
        _webAppClientService->sendRequestConnectedDevices();
    }

    QMenu menu(this);
    menu.addAction(connected ? tr("Web app connected") : tr("Web app disconnected"))
        ->setEnabled(false);

    QMenu *connectedSystemsMenu = menu.addMenu(tr("Connected systems"));
    if (_webAppConnectedDevices.isEmpty()) {
        connectedSystemsMenu->addAction(tr("No connected systems"))->setEnabled(false);
    } else {
        const QStringList &connectedDevices = _webAppConnectedDevices;
        for (const QString &deviceName : connectedDevices) {
            connectedSystemsMenu->addAction(deviceName)->setEnabled(false);
        }
    }

    menu.exec(_webAppStatusButton->mapToGlobal(point));
}

void MainWindow::initializeOpenAiActivitySpinner() {
    _aiToolbarManager->initializeOpenAiActivitySpinner();
}

void MainWindow::showUpdateAvailableButton(const QString &version) {
    _updateAvailableButton->setText(tr("new version %1 available").arg(version));
    _updateAvailableButton->show();
}

void MainWindow::hideUpdateAvailableButton() { _updateAvailableButton->hide(); }

/**
 * Builds the index of notes and note sub folders
 */
bool MainWindow::buildNotesIndex(int noteSubFolderId, bool forceRebuild) {
    return _noteIndexManager->buildNotesIndex(noteSubFolderId, forceRebuild);
}

/**
 * Asks to remove conflicted copies of the notes.sqlite database
 */
void MainWindow::removeConflictedNotesDatabaseCopies() {
    _noteIndexManager->removeConflictedNotesDatabaseCopies();
}

bool MainWindow::noteDirectoryWatcherAddPath(const QString &path) {
    return _noteIndexManager->noteDirectoryWatcherAddPath(path);
}

/**
 * Updates the note directory watcher
 */
void MainWindow::updateNoteDirectoryWatcher() { _noteIndexManager->updateNoteDirectoryWatcher(); }

/**
 * Clears all paths from the directory watcher
 */
void MainWindow::clearNoteDirectoryWatcher() { _noteIndexManager->clearNoteDirectoryWatcher(); }

/**
 * Jumps to the welcome note in the note selector
 */
void MainWindow::jumpToWelcomeNote() { jumpToNoteName(QStringLiteral("Welcome to QOwnNotes")); }

/**
 * Jumps to a note in the note selector
 */
bool MainWindow::jumpToNoteName(const QString &name) {
    // search for the note
    QList<QTreeWidgetItem *> items =
        ui->noteTreeWidget->findItems(name, Qt::MatchExactly | Qt::MatchRecursive, 0);

    if (items.count() > 0) {
        ui->noteTreeWidget->setCurrentItem(items.at(0));
        return true;
    }

    return false;
}

/**
 * Jumps to a note in the note selector by NoteHistoryItem
 */
bool MainWindow::jumpToNoteHistoryItem(const NoteHistoryItem &historyItem) {
    // search for the note
    const QList<QTreeWidgetItem *> items = ui->noteTreeWidget->findItems(
        historyItem.getNoteName(), Qt::MatchExactly | Qt::MatchRecursive, 0);
    const bool isCurrentNoteTreeEnabled = NoteFolder::isCurrentNoteTreeEnabled();
    const int noteSubFolderId =
        NoteSubFolder::fetchByPathData(historyItem.getNoteSubFolderPathData()).getId();

    for (QTreeWidgetItem *item : items) {
        if (item->data(0, Qt::UserRole + 1).toInt() != NoteType) {
            continue;
        }

        if (isCurrentNoteTreeEnabled) {
            const auto *parentItem = item->parent();
            const int parentId =
                parentItem == nullptr ? 0 : parentItem->data(0, Qt::UserRole).toInt();

            if (parentId != noteSubFolderId) {
                continue;
            }
        }

        ui->noteTreeWidget->setCurrentItem(item);
        return true;
    }

    return false;
}

/**
 * Jumps to a note subfolder in the note subfolder tree
 *
 * @param noteSubFolderId
 * @return
 */
bool MainWindow::jumpToNoteSubFolder(int noteSubFolderId) {
    QTreeWidgetItem *item =
        Utils::Gui::getTreeWidgetItemWithUserData(ui->noteSubFolderTreeWidget, noteSubFolderId);

    if (item != nullptr) {
        // If the selection isn't cleared then the old subfolder is still selected too
        ui->noteSubFolderTreeWidget->clearSelection();
        ui->noteSubFolderTreeWidget->setCurrentItem(item);

        return true;
    }

    return false;
}

void MainWindow::selectNavigationItemAtPosition(int position) {
    _navigationManager->selectNavigationItemAtPosition(position);
}

void MainWindow::setOptionalNavigationTabVisible(QWidget *tab, const QString &title,
                                                 int preferredIndex, bool visible) {
    _navigationManager->setOptionalNavigationTabVisible(tab, title, preferredIndex, visible);
}

void MainWindow::updateFileNavigationTab() { _navigationManager->updateFileNavigationTab(); }

void MainWindow::updateBacklinkNavigationTab() {
    _navigationManager->updateBacklinkNavigationTab();
}

QString MainWindow::selectCloudNotesFolder() {
    QString path = this->notesPath;

    if (path.isEmpty()) {
        path = Utils::Misc::defaultNotesPath();
    }

    // TODO(pbek): We sometimes seem to get a "QCoreApplication::postEvent:
    // Unexpected null receiver" here.
    QString dir = QFileDialog::getExistingDirectory(
        this, tr("Please select the folder where your notes will get stored"), path,
        QFileDialog::ShowDirsOnly);

    QDir d = QDir(dir);

    if (d.exists() && (!dir.isEmpty())) {
        // let's remove trailing slashes
        dir = d.path();

        if (dir != notesPath) {
            closeReferenceNote();
        }

        // update the recent note folder list
        storeRecentNoteFolder(this->notesPath, dir);

        this->notesPath = dir;
        SettingsService settings;
        // make the path relative to the portable data path if we are in
        // portable mode
        settings.setValue(QStringLiteral("notesPath"),
                          Utils::Misc::makePathRelativeToPortableDataPathIfNeeded(std::move(dir)));

        // update the current folder tooltip
        updateCurrentFolderTooltip();
    } else {
        if (this->notesPath.isEmpty()) {
            if (QMessageBox::question(
                    this, tr("No folder was selected"),
                    tr("You have to select your Nextcloud / ownCloud notes folder to make this "
                       "software work!"),
                    QMessageBox::Retry | QMessageBox::Close,
                    QMessageBox::Retry) == QMessageBox::Retry) {
                selectCloudNotesFolder();
            } else {
                // No other way to quit the application worked
                // in the constructor
                // Waqar144: this doesn't seem very wise...
                QTimer::singleShot(0, this, SLOT(quitApp()));
                QTimer::singleShot(100, this, SLOT(quitApp()));
            }
        }
    }

    return this->notesPath;
}

/**
 * Sets the current note from a note id
 */
void MainWindow::setCurrentNoteFromNoteId(const int noteId) {
    // make sure the main window is visible
    show();

    Note note = Note::fetch(noteId);
    if (note.isFetched()) {
        setCurrentNote(std::move(note));
    }
}

/**
 * Reloads the current note by id
 * This is useful when the path or filename of the current note changed
 */
void MainWindow::reloadCurrentNoteByNoteId(bool updateNoteText) {
    // get current cursor position
    auto cursor = activeNoteTextEdit()->textCursor();
    const int pos = cursor.position();

    // update the current note
    currentNote = Note::fetch(currentNote.getId());
    setCurrentNote(std::move(currentNote), updateNoteText);

    // restore old cursor position
    cursor.setPosition(pos);
    activeNoteTextEdit()->setTextCursor(cursor);
}

void MainWindow::setCurrentNote(Note note, bool updateNoteText, bool updateSelectedNote,
                                bool addNoteToHistory) {
    qDebug() << __func__ << " - 'note': " << note << " - 'updateNoteText': " << updateNoteText
             << " - 'updateSelectedNote': " << updateSelectedNote;

    MetricsService::instance()->sendVisitIfEnabled(QStringLiteral("note/current-note/changed"));

    // if note subfolder was different than the current we will
    // switch to that note subfolder
    // TODO: don't switch if "All notes" was selected!
    if (!_preserveNoteFilters && !_showNotesFromAllNoteSubFolders &&
        !note.isInCurrentNoteSubFolder() &&
        !NoteSubFolder::isNoteSubfoldersPanelShowNotesRecursively()) {
        qDebug() << "Switching note subfolder";
        jumpToNoteSubFolder(note.getNoteSubFolderId());
    }

    enableShowVersionsButton();
    enableShowTrashButton();

    // update cursor position of previous note
    const int noteId = note.getId();
    if (!currentNote.isSameFile(note)) {
        _noteLinkPreview->cancel();
        _notePreviewLinkSource = Note();
    }
    if (currentNote.exists() && (currentNote.getId() != noteId)) {
        this->noteHistory.updateCursorPositionOfNote(this->currentNote, ui->noteTextEdit);

        if (currentNote.getHasDirtyData()) {
            storeUpdatedNotesToDisk();
        }
    }

    _noteTabManager->_lastNoteId = this->currentNote.getId();
    this->currentNote = note;
    const QString currentNoteReference = noteFoldingReference(this->currentNote);
    ui->noteTextEdit->setCurrentNoteReference(currentNoteReference);

    // for places we can't get the current note id, like the Markdown
    // highlighter
    qApp->setProperty("currentNoteId", noteId);

    updateWindowTitle();

    // update current tab
    if (!jumpToTab(note) && Utils::Gui::isTabWidgetTabSticky(
                                ui->noteEditTabWidget, ui->noteEditTabWidget->currentIndex())) {
        openCurrentNoteInTab();
    }

    updateCurrentTabData(note);

    // find and set the current item
    if (updateSelectedNote) {
        QTreeWidgetItem *item = findNoteInNoteTreeWidget(note);
        if (_preserveNoteFilters) {
            for (auto *ancestor = item; ancestor != nullptr; ancestor = ancestor->parent()) {
                if (ancestor->isHidden()) {
                    item = nullptr;
                    break;
                }
            }
        }
        if (item != nullptr || _preserveNoteFilters) {
            const QSignalBlocker blocker(ui->noteTreeWidget);
            Q_UNUSED(blocker)

            // to avoid that multiple notes will be selected
            ui->noteTreeWidget->clearSelection();

            if (item != nullptr) {
                for (QTreeWidgetItem *parent = item->parent(); parent != nullptr;
                     parent = parent->parent()) {
                    parent->setExpanded(true);
                }

                ui->noteTreeWidget->setCurrentItem(item);
                ui->noteTreeWidget->scrollToItem(item);
            } else {
                ui->noteTreeWidget->setCurrentItem(nullptr);
            }
        }
    }

    // update the text of the text edit
    if (updateNoteText) {
        updateCurrentNoteTextHash();
        const QSignalBlocker blocker(ui->noteTextEdit);
        Q_UNUSED(blocker)

        this->setNoteTextFromNote(&note, false, false, true);

        // hide the encrypted note text edit by default and show the regular one
        const QSignalBlocker encryptedBlocker(ui->encryptedNoteTextEdit);
        Q_UNUSED(encryptedBlocker)
        ui->encryptedNoteTextEdit->hide();
        ui->encryptedNoteTextEdit->clear();
        ui->encryptedNoteTextEdit->document()->clearUndoRedoStacks();
        ui->noteTextEdit->show();
    }

    if (updateNoteText && note.exists()) {
        ui->noteTextEdit->setMarkdownLspDocumentPath(note.fullNoteFilePath(),
                                                     ui->noteTextEdit->toPlainText());
    } else if (updateNoteText) {
        ui->noteTextEdit->closeMarkdownLspDocument();
    }

    _notePropertiesWidget->setNoteState(currentNoteReference,
                                        _noteEncryptionManager->updateNoteEncryptionUI());
    // we also need to do this in on_noteTreeWidget_itemSelectionChanged
    // because of different timings
    reloadCurrentNoteTags();
    updateNoteTextEditReadOnly();

    ScriptingService::instance()->onCurrentNoteChanged(&currentNote);

    // update the share button
    updateShareButton();

    // update the cloud dependent actions (cloud versions, trash and sharing)
    updateCloudActionsEnabled();

    // call a script hook that a new note was opened
    ScriptingService::instance()->callHandleNoteOpenedHook(&currentNote);

    // update file path label
    _noteFilePathLabel->updateText();

    //    putenv(QStringLiteral("QOWNNOTES_CURRENT_NOTE_PATH=%1").arg(currentNote)
    //            .fullNoteFilePath()).toLatin1().data());
    //    setenv("QOWNNOTES_CURRENT_NOTE_PATH",
    //           currentNote.fullNoteFilePath().toLatin1().data(),
    //           1);

    // add new note to history
    if (addNoteToHistory && note.exists()) {
        this->noteHistory.add(note, ui->noteTextEdit);
    }

    _navigationManager->updateNoteTextStatistics();
    noteEditCursorPositionChanged();

    // clear external image cache
    Note::externalImageHash()->clear();

    ui->actionToggle_distraction_free_mode->setEnabled(true);

    updateNoteGraphicsView();

    // Update bookmark display for the current note
    updateNoteBookmarkDisplay();
    _navigationManager->updateBacklinkNavigationTab();
}

void MainWindow::updateNoteGraphicsView() {
    if (_noteRelationScene && _noteGraphicsViewDockWidget->isVisible()) {
        _noteRelationScene->drawForNote(currentNote);
    }
}

void MainWindow::updateCurrentTabData(const Note &note) const {
    _noteTabManager->updateCurrentTabData(note);
}

void MainWindow::closeOrphanedTabs() const { _noteTabManager->closeOrphanedTabs(); }

bool MainWindow::jumpToTab(const Note &note) const { return _noteTabManager->jumpToTab(note); }

/**
 * Hashes note text consistently for the editor baseline and disk comparison.
 */
QByteArray MainWindow::noteTextHash(const QString &text) {
    return QCryptographicHash::hash(Utils::Misc::transformLineFeeds(text).toUtf8(),
                                    QCryptographicHash::Sha1);
}

void MainWindow::updateCurrentNoteTextHash() {
    _currentNoteTextHash = noteTextHash(currentNote.getNoteText());
}

void MainWindow::updateActionUiEnabled() {
    const bool allowEditing = !ui->noteTextEdit->isReadOnly();

    ui->action_DuplicateText->setEnabled(allowEditing);
    ui->action_FormatTable->setEnabled(allowEditing);
    ui->actionDelete_line->setEnabled(allowEditing);
    ui->actionDelete_word->setEnabled(allowEditing);
    setMenuEnabled(ui->menuInsert, allowEditing);
    setMenuEnabled(ui->menuFormat, allowEditing);
    ui->actionPaste_image->setEnabled(allowEditing);
    ui->actionReplace_in_current_note->setEnabled(allowEditing);
    ui->actionAutocomplete->setEnabled(isNoteEditPaneEnabled());
    ui->actionSplit_note_at_cursor_position->setEnabled(allowEditing);

    // The note text edit context menu submenu is only enabled when the note
    // edit panel is visible
    setMenuEnabled(ui->menuNoteTextEditContext, isNoteEditPaneEnabled());
}

/**
 * Sets the note text edit to readonly if the note does not exist or the
 * note file is not writable or the note is encrypted
 */
void MainWindow::updateNoteTextEditReadOnly() {
    setNoteTextEditReadOnly(!(currentNote.exists() && currentNote.fileWriteable() &&
                              Utils::Misc::isNoteEditingAllowed()));

    if (ui->noteTextEdit->isVisible() && currentNote.hasEncryptedNoteText()) {
        ui->noteTextEdit->setReadOnly(true);
    }

    // Also update the other UI elements
    updateActionUiEnabled();

    ui->noteTextEdit->setTextInteractionFlags(ui->noteTextEdit->textInteractionFlags() |
                                              Qt::TextSelectableByKeyboard);
}

/**
 * Sets the readonly state of the note text edits
 *
 * @param readonly
 */
void MainWindow::setNoteTextEditReadOnly(bool readonly) const {
    ui->noteTextEdit->setReadOnly(readonly);
    ui->encryptedNoteTextEdit->setReadOnly(readonly);

    ui->noteTextEdit->setTextInteractionFlags(ui->noteTextEdit->textInteractionFlags() |
                                              Qt::TextSelectableByKeyboard);
    ui->encryptedNoteTextEdit->setTextInteractionFlags(
        ui->encryptedNoteTextEdit->textInteractionFlags() | Qt::TextSelectableByKeyboard);
}

/**
 * Updates the share button
 */
void MainWindow::updateShareButton() {
    const QSignalBlocker blocker(ui->actionShare_note);
    Q_UNUSED(blocker)
    ui->actionShare_note->setChecked(currentNote.isShared());
}

/**
 * Enables cloud versions, trash and sharing only if cloud support is enabled
 * and the current note folder uses a cloud connection.
 */
void MainWindow::updateCloudActionsEnabled() {
    const bool enabled = CloudService::isCloudSupportEnabled();
    ui->actionShow_versions->setEnabled(enabled);
    ui->actionShow_trash->setEnabled(enabled);
    ui->actionShare_note->setEnabled(enabled);
}

void MainWindow::updateDeckInsertActionVisibility() {
    // Keep Deck management visible as a setup entry.
    NextcloudDeckService deckService(this);
    ui->actionInsert_Nextcloud_Deck_card->setVisible(deckService.isEnabled());
}

/**
 * Updates the window title
 */
void MainWindow::updateWindowTitle() {
    const QString &session = qApp->property("session").toString();
    QString title = currentNote.exists() ? currentNote.getName() : QStringLiteral("#");

    if (NoteFolder::countAll() > 0) {
        title += QStringLiteral(" - %1").arg(NoteFolder::currentNoteFolder().getName());
    }

    if (!session.isEmpty()) {
        title += QStringLiteral(" - %1").arg(session);
    }

    title += QStringLiteral(" - QOwnNotes");

    if (Utils::Misc::isInPortableMode()) {
        title += QStringLiteral(" Portable");
    }

    title += QStringLiteral(" - %3").arg(QStringLiteral(VERSION));

#ifdef QT_DEBUG
    title.prepend(QStringLiteral("[Debug] "));
#endif

    setWindowTitle(title);
}

/**
 * Focuses the note text edit and sets the cursor
 */
void MainWindow::focusNoteTextEdit() {
    QTextCursor tmpCursor = ui->noteTextEdit->textCursor();

    // move the cursor to the 4th line if the cursor was at the beginning
    if (tmpCursor.position() == 0) {
        tmpCursor.movePosition(QTextCursor::Start, QTextCursor::MoveAnchor);
        tmpCursor.movePosition(QTextCursor::Down, QTextCursor::MoveAnchor);
        tmpCursor.movePosition(QTextCursor::Down, QTextCursor::MoveAnchor);
        tmpCursor.movePosition(QTextCursor::Down, QTextCursor::MoveAnchor);
        ui->noteTextEdit->setTextCursor(tmpCursor);
    }

    // focus note text edit
    ui->noteTextEdit->setFocus();
}

/**
 * Removes the current note
 */
void MainWindow::removeCurrentNote() { _noteOperationsManager->removeCurrentNote(); }

/**
 * Searches and removes note from the note tree widget
 */
void MainWindow::removeNoteFromNoteTreeWidget(Note &note) const {
    _noteTreeManager->removeNoteFromNoteTreeWidget(note);
}

/**
 * Resets the current note to the first note
 */
void MainWindow::resetCurrentNote(bool goToTop) {
    auto *event =
        new QKeyEvent(QEvent::KeyPress, goToTop ? Qt::Key_Home : Qt::Key_Down, Qt::NoModifier);
    QApplication::postEvent(ui->noteTreeWidget, event);
    _noteFilePathLabel->setText(QLatin1String());
}

/**
 * Stores the settings
 */
void MainWindow::storeSettings() {
    SettingsService settings;

    // don't store the window settings in distraction free mode
    if (!isInDistractionFreeMode()) {
        settings.setValue(QStringLiteral("MainWindow/geometry"), saveGeometry());
        settings.setValue(QStringLiteral("MainWindow/menuBarGeometry"),
                          ui->menuBar->saveGeometry());
    }

    // store a NoteHistoryItem to open the note again after the app started
    const NoteHistoryItem noteHistoryItem(&currentNote, ui->noteTextEdit);
    qDebug() << __func__ << " - 'noteHistoryItem': " << noteHistoryItem;
    settings.setValue(QStringLiteral("ActiveNoteHistoryItem"),
                      QVariant::fromValue(noteHistoryItem));

    // store the note history of the current note folder
    noteHistory.storeForCurrentNoteFolder();

    Utils::Gui::storeNoteTabs(ui->noteEditTabWidget);
}

/*!
 * Internal events
 */

void MainWindow::closeEvent(QCloseEvent *event) {
    const bool forceQuit = qApp->property("clearAppDataAndExit").toBool();
    const bool isAppShuttingDown = qApp->property("appIsShuttingDown").toBool();
    const bool isJustHide = showSystemTray && !isAppShuttingDown;

#ifdef Q_OS_MAC
    // #1113, unfortunately the closeEvent is also fired when the application
    // will be quit in the dock menu
//    isJustHide = true;
#endif

    // #1496, don't ignore close event when the app is hidden to tray
    // this can occur when the OS issues close events on shutdown
    if (isJustHide && !forceQuit && !isHidden()) {
#ifdef Q_OS_MAC
        showMinimized();
#else
        hide();
#endif
        event->ignore();
    } else {
        // Store the current geometry before the close tears down widgets.
        storeSettings();

        // we need to do this in the close event (and _not_ in the destructor),
        // because in the destructor the layout will be destroyed in dark mode
        // when the window was closed
        // https://github.com/pbek/QOwnNotes/issues/1015
        // Checks will be done in the method
        storeCurrentLayout();

        _closeEventWasFired = true;

        QMainWindow::closeEvent(event);
    }
}

//
// Event filters on the MainWindow
//
bool MainWindow::eventFilter(QObject *obj, QEvent *event) {
    if (event->type() == QEvent::KeyPress) {
        auto *keyEvent = static_cast<QKeyEvent *>(event);

        if (obj == ui->searchLineEdit->completer()->popup()) {
            if (keyEvent->key() == Qt::Key_Return || keyEvent->key() == Qt::Key_Enter) {
                // set a variable to ignore that first "Return" in the
                // return-handler
                _searchLineEditFromCompleter = true;
                return QMainWindow::eventFilter(obj, event);
            }
        } else if (obj == ui->searchLineEdit) {
            bool downSelectNote = false;

            // fallback to the default completion
            ui->searchLineEdit->completer()->setCompletionMode(QCompleter::PopupCompletion);

            if (keyEvent->key() == Qt::Key_Down) {
                if (ui->searchLineEdit->completer()->completionCount() > 0) {
                    // the search text is empty we want to show all saved
                    // searches if "Down" was pressed
                    if (ui->searchLineEdit->text().isEmpty()) {
                        ui->searchLineEdit->completer()->setCompletionMode(
                            QCompleter::UnfilteredPopupCompletion);
                    }

                    // open the completer
                    ui->searchLineEdit->completer()->complete();
                    return QMainWindow::eventFilter(obj, event);
                } else {
                    // if nothing was found in the completer we want to jump
                    // to the note list
                    downSelectNote = true;
                }
            }

            // set focus to the notes list if Key_Tab was pressed in the search line edit
            if (keyEvent->key() == Qt::Key_Tab || downSelectNote) {
                // add the current search text to the saved searches
                storeSavedSearch();

                // choose another selected item if current item is invisible
                QTreeWidgetItem *item = ui->noteTreeWidget->currentItem();
                if ((item != nullptr) && item->isHidden()) {
                    QTreeWidgetItem *firstVisibleItem = firstVisibleNoteTreeWidgetItem();
                    if (firstVisibleItem != nullptr) {
                        ui->noteTreeWidget->setCurrentItem(firstVisibleItem);
                    }
                }

                // give the keyboard focus to the note tree widget
                ui->noteTreeWidget->setFocus();
                return true;
            }
            return QMainWindow::eventFilter(obj, event);
        } else if (obj == activeNoteTextEdit()) {
            // check if we want to leave the distraction free mode and the
            // search widget is not visible (because we want to close that
            // first)
            if ((keyEvent->key() == Qt::Key_Escape) && isInDistractionFreeMode() &&
                !activeNoteTextEdit()->searchWidget()->isVisible()) {
                toggleDistractionFreeMode();

                return true;
            }

            return QMainWindow::eventFilter(obj, event);
        } else if (obj == ui->noteTreeWidget) {
            // set focus to the note text edit if Key_Return or Key_Tab were
            // pressed in the notes list
            if ((keyEvent->key() == Qt::Key_Return) || (keyEvent->key() == Qt::Key_Tab)) {
                // focusNoteTextEdit() might cause a crash in
                // on_noteTreeWidget_itemChanged if Note::allowDifferentFileName()
                // is true when Note::handleNoteRenaming is called, the
                // QTimer::singleShot helps with that
                QTimer::singleShot(150, this, SLOT(focusNoteTextEdit()));

                return true;
            } else if ((keyEvent->key() == Qt::Key_Delete) ||
                       (keyEvent->key() == Qt::Key_Backspace)) {
                removeSelectedNotes();
                return true;
            } else if (keyEvent->key() == Qt::Key_Escape) {
                ui->searchLineEdit->clear();
                return true;
            }
            return QMainWindow::eventFilter(obj, event);
        } else if (obj == ui->tagTreeWidget) {
            if ((keyEvent->key() == Qt::Key_Delete) || (keyEvent->key() == Qt::Key_Backspace)) {
                removeSelectedTags();
                return true;
            }
            return QMainWindow::eventFilter(obj, event);
        }
    } else if (event->type() == QEvent::MouseButtonRelease) {
        auto *mouseEvent = static_cast<QMouseEvent *>(event);

        if ((mouseEvent->button() == Qt::BackButton)) {
            // There was an issue with the back button triggering infinitely when
            // the selected notes were opened in a new tab, the singleShot helped
            QTimer::singleShot(0, this, [this]() {
                // move back in the note history
                on_action_Back_in_note_history_triggered();
            });
        } else if ((mouseEvent->button() == Qt::ForwardButton)) {
            // move forward in the note history
            on_action_Forward_in_note_history_triggered();
        }
    } else if (obj == ui->noteEditTabWidget->tabBar() &&
               event->type() == QEvent::MouseButtonPress) {
        auto *mouseEvent = static_cast<QMouseEvent *>(event);
        int tabIndex = ui->noteEditTabWidget->tabBar()->tabAt(mouseEvent->pos());

        // Close the note tab on the middle-click
        if (mouseEvent->button() == Qt::MiddleButton && tabIndex != -1) {
            ui->noteEditTabWidget->removeTab(tabIndex);
            return true;
        }
    }

    return QMainWindow::eventFilter(obj, event);
}

/**
 * Finds the first visible tree widget item
 */
QTreeWidgetItem *MainWindow::firstVisibleNoteTreeWidgetItem() {
    return _noteTreeManager->firstVisibleNoteTreeWidgetItem();
}

/**
 * Highlights all occurrences of str in the note text edit and does a "in note
 * search"
 */
void MainWindow::searchInNoteTextEdit(QString str) {
    _searchFilterManager->searchInNoteTextEdit(str);
}

/**
 * highlights all occurrences of the search line text in the note text edit
 */
void MainWindow::searchForSearchLineTextInNoteTextEdit() {
    _searchFilterManager->searchForSearchLineTextInNoteTextEdit();
}

/**
 * Asks for the password if the note is encrypted and can't be decrypted
 */
void MainWindow::askForEncryptedNotePasswordIfNeeded(const QString &additionalText) {
    _noteEncryptionManager->askForEncryptedNotePasswordIfNeeded(additionalText);
}

/**
 * Gets the maximum image width
 */
int MainWindow::getMaxImageWidth() const {
    // TODO: Make sure this works or not
#ifndef USE_QLITEHTML
    const QMargins margins = ui->noteTextView->contentsMargins();
    int maxImageWidth = ui->noteTextView->viewport()->width() - margins.left() -
#else
    const QMargins margins = _notePreviewWidget->contentsMargins();
    int maxImageWidth = _notePreviewWidget->viewport()->width() - margins.left() -
#endif
                        margins.right() - 15;

    if (maxImageWidth < 0) {
        maxImageWidth = 16;
    }

    return maxImageWidth;
}

/**
 * Sets the note text according to a note
 */
void MainWindow::setNoteTextFromNote(Note *note, bool updateNoteTextViewOnly,
                                     bool ignorePreviewVisibility,
                                     bool allowRestoreCursorPosition) {
    if (note == nullptr) {
        return;
    }

    auto historyItem = noteHistory.getLastItemOfNote(currentNote);

    if (!updateNoteTextViewOnly) {
        const QString noteReference = noteFoldingReference(*note);
        qobject_cast<QOwnNotesMarkdownHighlighter *>(ui->noteTextEdit->highlighter())
            ->updateCurrentNote(note);
        ui->noteTextEdit->closeMarkdownLspDocument();
        ui->noteTextEdit->setCurrentNoteReference(noteReference);
        ui->noteTextEdit->setText(note->getNoteText());
        if (note->exists()) {
            ui->noteTextEdit->setMarkdownLspDocumentPath(note->fullNoteFilePath(),
                                                         ui->noteTextEdit->toPlainText());
        }
    }

    if (allowRestoreCursorPosition && Utils::Misc::isRestoreCursorPosition()) {
        historyItem.restoreTextEditPosition(ui->noteTextEdit);
        ui->noteTextEdit->highlightCurrentLine();
    }

    // update the preview text edit if the dock widget is visible
    if (_notePreviewIsCentralWidget ||
        ((_notePreviewDockWidget != nullptr) && _notePreviewDockWidget->isVisible()) ||
        ignorePreviewVisibility) {
        const bool decrypt = ui->noteTextEdit->isHidden();

        QString html = note->toMarkdownHtml(NoteFolder::currentLocalPath(), getMaxImageWidth(),
                                            false, decrypt);
        _notePreviewHasEmbeds = note->previewHasNoteEmbeds();
        const QString noteReference = noteFoldingReference(*note);
        QColor mathColor;
        int mathFontSize = 0;
        QString mathStyle;
        if (html.contains(QLatin1String("<x-equation")) &&
            SettingsService()
                .value(QLatin1String(Utils::MathPreview::settingKey),
                       Utils::MathPreview::enabledByDefault)
                .toBool()) {
#ifdef USE_QLITEHTML
            const QFont previewFont = _notePreviewWidget->defaultFont();
            mathColor = _notePreviewWidget->palette().color(QPalette::Text);
#else
            const QFont previewFont = ui->noteTextView->font();
            mathColor = ui->noteTextView->palette().color(QPalette::Text);
#endif
            if (Utils::Misc::isPreviewUseEditorStyles()) {
                mathColor =
                    Utils::Schema::schemaSettings->getForegroundColor(MarkdownHighlighter::NoState);
            }
            mathFontSize = QFontInfo(previewFont).pixelSize();
            mathStyle = mathColor.name(QColor::HexArgb) + QString::number(mathFontSize);
        }

        // Include the note identity so identical notes do not share disclosure state.
        const QString hash =
            QString(QCryptographicHash::hash(
                        (html + QChar(0) + noteReference + QChar(0) + mathStyle).toUtf8(),
                        QCryptographicHash::Sha1)
                        .toHex());

        // update the note preview if the text has changed
        // we use our hash because ui->noteTextView->toHtml() may return
        // a different text than before
        if (_notePreviewHash != hash) {
            // Run after the note-to-HTML script hook and only in the preview path.
            if (!mathStyle.isEmpty()) {
                html = Utils::MathPreview::render(html, mathColor, mathFontSize);
            }
#ifdef USE_QLITEHTML
            _noteLinkPreview->cancelFor(_notePreviewWidget->viewport());
            _notePreviewWidget->setHtml(html, noteReference);
#else
            _noteLinkPreview->cancelFor(ui->noteTextView->viewport());
            ui->noteTextView->setHtml(html, noteReference);
#endif
            _notePreviewHash = hash;
        }
        _notePreviewLinkSource = *note;
    }

    // update the slider when editing notes
    noteTextSliderValueChanged(activeNoteTextEdit()->verticalScrollBar()->value(), true);
}

/**
 * Starts the parsing for the navigation widget
 */
void MainWindow::startNavigationParser() { _navigationManager->startNavigationParser(); }

/**
 * Sets the text of the current note.
 * This is a public callback function for the version dialog.
 *
 * @brief MainWindow::setCurrentNoteText
 * @param text
 */
void MainWindow::setCurrentNoteText(const QString &text) {
    bool canDecryptNoteText = currentNote.canDecryptNoteText();
    allowNoteEditing();

    // If the note can be decrypted, we need to show the encrypted note text edit and set the text
    // there
    if (canDecryptNoteText) {
        ui->encryptedNoteTextEdit->setText(text);
        ui->encryptedNoteTextEdit->show();
        ui->noteTextEdit->hide();
    } else {
        currentNote.setNoteText(text);
        setNoteTextFromNote(&currentNote, false);
    }
}

/**
 * Creates a new note (to restore a trashed note)
 * This is a public callback function for the trash dialog.
 *
 * @brief MainWindow::createNewNote
 * @param name
 * @param text
 * @param cursorAtEnd
 */
void MainWindow::createNewNote(QString name, QString text, CreateNewNoteOptions options) {
    _noteOperationsManager->createNewNote(std::move(name), std::move(text), options);
}

/**
 * @brief Restores a trashed note on the server.
 * @param name
 * @param text
 *
 * This is a public callback function for the trash dialog.
 */
void MainWindow::restoreTrashedNoteOnServer(const QString &fileName, int timestamp) {
    CloudService *cloud = CloudService::instance();
    cloud->restoreTrashedNoteOnServer(fileName, timestamp);
}

/**
 * @brief Removes selected notes after a confirmation
 */
void MainWindow::removeSelectedNotes() { _noteOperationsManager->removeSelectedNotes(); }

/**
 * Removes selected tags after a confirmation
 */
void MainWindow::removeSelectedTags() { _tagManager->removeSelectedTags(); }

/**
 * @brief Select all notes
 */
void MainWindow::selectAllNotes() { ui->noteTreeWidget->selectAll(); }

/**
 * @brief Moves selected notes after a confirmation
 * @param destinationFolder
 */
void MainWindow::moveSelectedNotesToFolder(const QString &destinationFolder) {
    _noteOperationsManager->moveSelectedNotesToFolder(destinationFolder);
}

/**
 * Returns a list of all selected notes
 *
 * @return
 */
QVector<Note> MainWindow::selectedNotes() { return _noteTreeManager->selectedNotes(); }

#ifdef QON_KDE_INTEGRATION
/**
 * Adds menus to send note files to installed Purpose targets, e.g. KDE Connect or email
 *
 * The files are shared as they are stored, so encrypted notes stay encrypted.
 */
void MainWindow::initKdeShareMenus() {
    _noteShareMenu = new KdeShareMenu(tr("Send note to"), this);
    ui->menuQOwnNotes->insertMenu(ui->actionSave_modified_notes, _noteShareMenu->menu());
    connect(ui->menuQOwnNotes, &QMenu::aboutToShow, this, [this]() {
        _noteShareMenu->setFiles(
            currentNote.isFetched() ? QStringList{currentNote.fullNoteFilePath()} : QStringList());
    });

    _selectedNotesShareMenu = new KdeShareMenu(tr("Send notes to"), this);

    for (KdeShareMenu *shareMenu : {_noteShareMenu, _selectedNotesShareMenu}) {
        // Share the current note text, not an outdated file
        connect(shareMenu, &KdeShareMenu::aboutToShare, this, &MainWindow::storeUpdatedNotesToDisk);
        connect(shareMenu, &KdeShareMenu::finished, this,
                [this](const QString &message, bool failed) {
                    showStatusBarMessage(message, failed ? QStringLiteral("⚠️") : QString(), 10000);
                });
    }
}

/**
 * Returns the menu to send the selected notes, or nullptr if no target is available
 */
QMenu *MainWindow::selectedNotesShareMenu() {
    if (_selectedNotesShareMenu == nullptr) {
        return nullptr;
    }

    QStringList filePaths;
    const QVector<Note> notes = selectedNotes();
    for (const Note &note : notes) {
        filePaths.append(note.fullNoteFilePath());
    }

    _selectedNotesShareMenu->menu()->setTitle(filePaths.size() > 1 ? tr("Send notes to")
                                                                   : tr("Send note to"));
    return _selectedNotesShareMenu->setFiles(filePaths) ? _selectedNotesShareMenu->menu() : nullptr;
}
#endif

/**
 * Un-sets the current note
 */
void MainWindow::unsetCurrentNote() {
    _noteLinkPreview->cancel();
    _notePreviewLinkSource = Note();
    ui->noteTextEdit->setCurrentNoteReference(QString());

    // reset the current note
    currentNote = Note();

    // clear the note preview
#ifndef USE_QLITEHTML
    const QSignalBlocker blocker(ui->noteTextView);
    ui->noteTextView->clear();
#else
    const QSignalBlocker blocker(_notePreviewWidget);
    _notePreviewWidget->setHtml(QString());
#endif
    Q_UNUSED(blocker)

    // clear the note text edit
    const QSignalBlocker blocker2(ui->noteTextEdit);
    Q_UNUSED(blocker2)
    ui->noteTextEdit->clear();
    ui->noteTextEdit->show();

    // clear the encrypted note text edit
    const QSignalBlocker blocker3(ui->encryptedNoteTextEdit);
    Q_UNUSED(blocker3)
    ui->encryptedNoteTextEdit->hide();
    ui->encryptedNoteTextEdit->clear();

    ui->actionToggle_distraction_free_mode->setEnabled(false);

    // set the note text edits to readonly
    setNoteTextEditReadOnly(true);
    _notePropertiesWidget->setNoteState(QString(), false);
}

QString MainWindow::noteFoldingReference(const Note &note) const {
    if (!note.exists()) {
        return QString();
    }

    return QStringLiteral("%1:%2")
        .arg(NoteFolder::currentNoteFolderId())
        .arg(note.relativeNoteFilePath(QStringLiteral("/")));
}

/**
 * @brief Copies selected notes after a confirmation
 * @param destinationFolder
 */
void MainWindow::copySelectedNotesToFolder(const QString &destinationFolder,
                                           const QString &noteFolderPath) {
    _noteOperationsManager->copySelectedNotesToFolder(destinationFolder, noteFolderPath);
}

/**
 * Tags selected notes
 */
void MainWindow::tagSelectedNotes(const Tag &tag) { _tagManager->tagSelectedNotes(tag); }

/**
 * Removes a tag from the selected notes
 */
void MainWindow::removeTagFromSelectedNotes(const Tag &tag) {
    _tagManager->removeTagFromSelectedNotes(tag);
}

/**
 * Activates or deactivates a workaround for the ill behaving directory watcher
 *
 * @param isNotesDirectoryWasModifiedDisabled
 * @param alsoHandleNotesWereModified
 */
void MainWindow::directoryWatcherWorkaround(bool isNotesDirectoryWasModifiedDisabled,
                                            bool alsoHandleNotesWereModified) {
    _noteIndexManager->directoryWatcherWorkaround(isNotesDirectoryWasModifiedDisabled,
                                                  alsoHandleNotesWereModified);
}

/**
 * Handle the coloring of the note in the note tree widget
 *
 * @param note
 */
void MainWindow::handleNoteTreeTagColoringForNote(const Note &note) {
    _tagManager->handleNoteTreeTagColoringForNote(note);
}

/**
 * @brief Updates the current folder tooltip
 */
void MainWindow::updateCurrentFolderTooltip() {
    ui->actionSet_Cloud_Folder->setStatusTip(tr("Current notes folder: ") + this->notesPath);
    ui->actionSet_Cloud_Folder->setToolTip(tr("Set the notes folder. Current notes folder: ") +
                                           this->notesPath);
}

/**
 * Opens the settings dialog
 */
void MainWindow::openSettingsDialog(int page, bool openScriptRepository) {
    QPointer<SettingsDialog> settingsDialog = new SettingsDialog(page, this);

    if (openScriptRepository) {
        QTimer::singleShot(10, settingsDialog, &SettingsDialog::searchScriptInRepository);
    }

    // open the settings dialog
    int ret = settingsDialog->exec();

    delete settingsDialog;

    if (ret != QDialog::Accepted) {
        return;
    }

    // let the world know that settings have change
    // anything that uses settings should use this
    // signal to adapt dynamically
    Q_EMIT settingsChanged();

    // TODO: Remove the need for restart
    // shows a restart application notification if needed
    if (showRestartNotificationIfNeeded()) {
        return;
    }

    // make sure no settings get written after we got the clearAppDataAndExit call
    if (qApp->property("clearAppDataAndExit").toBool()) {
        return;
    }

    // disable spell checking if current note is encrypted
    updateNoteEncryptionUI();

    // read all relevant settings, that can be set in the settings dialog,
    // even if the dialog was canceled
    readSettingsFromSettingsDialog();
    _navigationManager->updateNoteTextStatistics();
    noteEditCursorPositionChanged();
    checkAiToolbarConfiguration();

    // update the panels sort and order
    updatePanelsSortOrder();

    // reset the note save timer
    this->noteSaveTimer->stop();
    this->noteSaveTimer->start(this->noteSaveIntervalTime * 1000);

    // reset the git commit timer
    _gitCommitTimer->stop();
    _gitCommitTimer->start(_gitCommitInterval * 1000);

    // set the current note folder again in case its path was changed
    const NoteFolder noteFolder = NoteFolder::currentNoteFolder();

    if (noteFolder.isFetched()) {
        changeNoteFolder(noteFolder.getId(), true);
    }

    // reload note folders in case we changed them in the settings
    loadNoteFolderListMenu();

    // load the note list again in case the setting on the note name has changed
    loadNoteDirectoryList();

    // force that the preview is regenerated
    forceRegenerateNotePreview();
}

void MainWindow::checkAiToolbarConfiguration(bool askToShowToolbar) {
    QToolBar *aiToolbar = _aiToolbarManager->aiToolbar();
    const bool hasConfiguredAiBackend = OpenAiService::instance()->hasConfiguredBackend();
    const bool aiToolbarWasHidden = aiToolbar->isHidden();

    if (!hasConfiguredAiBackend) {
        aiToolbar->hide();

        if (!aiToolbarWasHidden) {
            storeCurrentLayout();
        }

        return;
    }

    if (askToShowToolbar && aiToolbarWasHidden &&
        Utils::Gui::question(this, tr("AI toolbar disabled"),
                             tr("An AI backend is configured, but the AI toolbar is currently "
                                "disabled. Do you want to turn it on?"),
                             QStringLiteral("enable-ai-toolbar-question"),
                             QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes,
                             QMessageBox::Yes) == QMessageBox::Yes) {
        aiToolbar->show();
        storeCurrentLayout();
    }
}

void MainWindow::forceRegenerateNotePreview() {
    _notePreviewHash.clear();
    currentNote.resetNoteTextHtmlConversionHash();
    regenerateNotePreview();
}

/**
 * Shows a restart application notification if needed
 *
 * @return true if the applications is restarting
 */
bool MainWindow::showRestartNotificationIfNeeded(bool force) {
    const bool needsRestart = qApp->property("needsRestart").toBool() || force;

    if (!needsRestart) {
        return false;
    }

    qApp->setProperty("needsRestart", false);

    if (QMessageBox::question(this, tr("Restart application"),
                              tr("You may need to restart the application to let the "
                                 "changes take effect."),
                              QMessageBox::Yes | QMessageBox::Cancel,
                              QMessageBox::Yes) == QMessageBox::Yes) {
        storeSettings();
        Utils::Misc::restartApplication();

        return true;
    }

    return false;
}

/**
 * @brief Returns the active note text edit
 */
QOwnNotesMarkdownTextEdit *MainWindow::activeNoteTextEdit() {
    return ui->noteTextEdit->isHidden() ? ui->encryptedNoteTextEdit : ui->noteTextEdit;
}

/**
 * @brief Handles the linking of text
 */
void MainWindow::handleTextNoteLinking(int page) {
    QOwnNotesMarkdownTextEdit *textEdit = activeNoteTextEdit();
    auto *dialog = new LinkDialog(page, QString(), this);

    QString selectedText = textEdit->textCursor().selectedText();
    if (!selectedText.isEmpty()) {
        const QString trimmedSelectedText = selectedText.trimmed();
        const QUrl selectedUrl(trimmedSelectedText);

        if (selectedUrl.isValid() && selectedUrl.scheme().startsWith(QStringLiteral("http"))) {
            dialog->setLinkName(QString());
            dialog->setURL(trimmedSelectedText);
        } else {
            dialog->setLinkName(selectedText);
        }
    }

    dialog->exec();

    if (dialog->result() == QDialog::Accepted) {
        const QString url = dialog->getURL();
        const QString linkName = dialog->getLinkName();
        const QString linkDescription = dialog->getLinkDescription();
        // remove "]" characters, because they will break Markdown links
        QString noteName = dialog->getSelectedNoteName().remove("]");

        if ((!noteName.isEmpty()) || (!url.isEmpty())) {
            QString newText;
            QString chosenLinkName =
                linkName.isEmpty() ? textEdit->textCursor().selectedText() : linkName;
            // remove "]" characters, because they will break Markdown links
            chosenLinkName.remove("]");

            // if user has entered a URL
            if (!url.isEmpty()) {
                newText = !chosenLinkName.isEmpty()
                              ? QStringLiteral("[") + chosenLinkName + QStringLiteral("](") + url +
                                    QStringLiteral(")")
                              : QStringLiteral("<") + url + QStringLiteral(">");
            } else if (dialog->isWikiLink()) {
                // Insert as wiki-style link [[Note Name]]
                const Note selectedNote = dialog->getSelectedNote();
                const QString wikiName =
                    selectedNote.isFetched() ? selectedNote.getName() : noteName;
                newText = QStringLiteral("[[") + wikiName + QStringLiteral("]]");
            } else {
                const QString noteUrl =
                    currentNote.getNoteUrlForLinkingTo(dialog->getSelectedNote());

                const QString heading = dialog->getSelectedHeading();
                const QString headingText =
                    heading.isEmpty() ? QStringLiteral()
                                      : QStringLiteral("#") + QUrl::toPercentEncoding(heading);

                // if user has selected a note
                if (!chosenLinkName.isEmpty()) {
                    noteName = chosenLinkName;
                } else if (!heading.isEmpty()) {
                    // if a note and a heading were selected add heading text to link title
                    noteName += QStringLiteral(" - ") + heading;
                }

                newText = QStringLiteral("[") + noteName + QStringLiteral("](") + noteUrl +
                          headingText + QStringLiteral(")");
            }

            if (!linkDescription.isEmpty()) {
                newText += QStringLiteral(" ") + linkDescription;
            }

            if (doNoteEditingCheck()) {
                textEdit->textCursor().insertText(newText);
            }
        }
    }

    delete (dialog);
}

/**
 * @brief Sets the current note from a CurrentNoteHistoryItem
 * @param item
 */
void MainWindow::setCurrentNoteFromHistoryItem(const NoteHistoryItem &item) {
    qDebug() << item;
    qDebug() << item.getNote();

    setCurrentNote(item.getNote(), true, true, false);
    item.restoreTextEditPosition(ui->noteTextEdit);
}

/**
 * @brief Prepares the printer to print the content of a text edit widget
 * @param textEdit
 */
bool MainWindow::preparePrintNotePrinter(QPrinter *printer) {
    return _exportPrintManager->preparePrintNotePrinter(printer);
}

/**
 * @brief Prints the content of a text document
 * @param textEdit
 */
void MainWindow::printTextDocument(QTextDocument *textDocument,
                                   bool useLightEditorSchemaForDarkSchema) {
    _exportPrintManager->printTextDocument(textDocument, useLightEditorSchemaForDarkSchema);
}

/**
 * @brief Prepares the printer dialog to exports the content of a text edit
 *        widget as PDF
 * @param printer
 */
bool MainWindow::prepareExportNoteAsPDFPrinter(QPrinter *printer) {
    return _exportPrintManager->prepareExportNoteAsPDFPrinter(printer);
}

/**
 * @brief Exports the content of a plain text edit widget as PDF
 * @param textEdit
 */
void MainWindow::exportNoteAsPDF(QPlainTextEdit *textEdit) {
    _exportPrintManager->exportNoteAsPDF(textEdit);
}

/**
 * @brief Exports the document as PDF
 * @param doc
 */
void MainWindow::exportNoteAsPDF(QTextDocument *doc, bool useLightEditorSchemaForDarkSchema) {
    _exportPrintManager->exportNoteAsPDF(doc, useLightEditorSchemaForDarkSchema);
}

/**
 * Shows the app metrics notification if not already shown
 */
void MainWindow::showAppMetricsNotificationIfNeeded() {
    SettingsService settings;
    bool showDialog = !settings.value(QStringLiteral("appMetrics/notificationShown")).toBool();

    if (showDialog) {
        settings.setValue(QStringLiteral("appMetrics/notificationShown"), true);

        QMessageBox msgBox(QMessageBox::Information, QStringLiteral("QOwnNotes"),
                           tr("QOwnNotes will track anonymous usage data, that helps to "
                              "decide what parts of QOwnNotes to improve next "
                              "and to find and fix bugs. You can disable that "
                              "behaviour in the settings."),
                           QMessageBox::NoButton, this);
        msgBox.addButton(tr("&Ok"), QMessageBox::AcceptRole);
        QPushButton *settingsButton =
            msgBox.addButton(tr("Open &settings"), QMessageBox::ActionRole);
        msgBox.setDefaultButton(settingsButton);
        msgBox.exec();

        if (msgBox.clickedButton() == settingsButton) {
            openSettingsDialog(SettingsDialog::NetworkPage);
        }
    }
}

/**
 * Opens the task list dialog
 */
void MainWindow::openTodoDialog(const QString &taskUid) {
    if (!CloudService::isTodoCalendarSupportEnabled()) {
        QMessageBox msgBox(QMessageBox::Warning, tr("Todo lists disabled!"),
                           tr("You have disabled the todo lists.<br />"
                              "Please check your <strong>Todo</strong> "
                              "configuration in the settings!"),
                           QMessageBox::NoButton, nullptr);
        QPushButton *settingsButton =
            msgBox.addButton(tr("Open &settings"), QMessageBox::AcceptRole);
        msgBox.addButton(tr("&Cancel"), QMessageBox::RejectRole);
        msgBox.setDefaultButton(settingsButton);
        msgBox.exec();

        if (msgBox.clickedButton() == settingsButton) {
            openSettingsDialog(SettingsDialog::TodoPage);
        }

        return;
    }

    // show main window to prevent crashes on Windows
    show();

    SettingsService settings;
    QStringList todoCalendarEnabledUrlList =
        settings.value(QStringLiteral("ownCloud/todoCalendarEnabledUrlList")).toStringList();

    // check if we have got any task list enabled
    if (todoCalendarEnabledUrlList.count() == 0) {
        QMessageBox msgBox(QMessageBox::Warning, tr("No selected todo lists!"),
                           tr("You have not selected any todo lists.<br />"
                              "Please check your <strong>Todo</strong> "
                              "configuration in the settings!"),
                           QMessageBox::NoButton, nullptr);
        QPushButton *settingsButton =
            msgBox.addButton(tr("Open &settings"), QMessageBox::AcceptRole);
        msgBox.addButton(tr("&Cancel"), QMessageBox::RejectRole);
        msgBox.setDefaultButton(settingsButton);
        msgBox.exec();

        if (msgBox.clickedButton() == settingsButton) {
            openSettingsDialog(SettingsDialog::TodoPage);
        }

        return;
    }

    if (_todoDialog == nullptr) {
        _todoDialog = new TodoDialog(taskUid, this);
    } else {
        _todoDialog->refreshUi();
        _todoDialog->jumpToTask(taskUid);
    }

    _todoDialog->show();
    _todoDialog->activateWindow();
    _todoDialog->raise();

    // generate the system tray context menu to show modified tasks
    generateSystemTrayContextMenu();
}

// *****************************************************************************
// *
// *
// * Slot implementations
// *
// *
// *****************************************************************************

/**
 * Triggers if the text in the note text edit was modified
 */
void MainWindow::on_noteTextEdit_textChanged() {
    noteTextEditTextWasUpdated();

    // Override the _noteViewUpdateTimer with a debounce time
    const int debounceTime = Utils::Misc::getPreviewRefreshDebounceTime();
    if (debounceTime > 0) {
        _noteViewUpdateTimer->start(debounceTime);
    }

    startAutoReadOnlyModeIfEnabled();
}

void MainWindow::noteTextEditTextWasUpdated() {
    if (!ui->encryptedNoteTextEdit->isHidden()) {
        QString text = ui->encryptedNoteTextEdit->toPlainText();
        if (SettingsService().value(QStringLiteral("Editor/ensureEmptyLastLine"), false).toBool()) {
            Note::ensureEmptyLastLine(text);
        }

        if (currentNote.storeNewDecryptedText(std::move(text), false)) {
            currentNoteLastEdited = QDateTime::currentDateTime();
            _noteViewNeedsUpdate = true;

            handleNoteTextChanged();
        }

        return;
    }

    Note note = this->currentNote;
    note.updateNoteTextFromDisk();

    // we are transforming line feeds, because in some instances Windows
    // managed to sneak some "special" line feeds in
    const QString noteTextFromDisk = Utils::Misc::transformLineFeeds(note.getNoteText());
    QString text = Utils::Misc::transformLineFeeds(ui->noteTextEdit->toPlainText());
    if (SettingsService().value(QStringLiteral("Editor/ensureEmptyLastLine"), false).toBool()) {
        Note::ensureEmptyLastLine(text);
    }

    // store the note to the database if the note text differs from the one
    // on the disk or the note was already modified but not stored to disk
    if ((text != noteTextFromDisk || currentNote.getHasDirtyData())) {
        this->currentNote.storeNewText(std::move(text));
        this->currentNote.refetch();
        this->currentNoteLastEdited = QDateTime::currentDateTime();
        _noteViewNeedsUpdate = true;

        ScriptingService::instance()->onCurrentNoteChanged(&currentNote);

        updateNoteEncryptionUI();
        handleNoteTextChanged();
    }
}

void MainWindow::handleNoteTextChanged() {
    SettingsService settings;
    if (settings.value(QStringLiteral("notesPanelSort"), SORT_BY_LAST_CHANGE).toInt() ==
        SORT_BY_LAST_CHANGE) {
        makeCurrentNoteFirstInNoteList();
    } else if (Utils::Misc::isNoteListPreview()) {
        updateNoteTreeWidgetItem(currentNote);
    }

    // Update the note list icon in case the leading emoji in the title changed
    updateNoteTreeWidgetItemIcon(currentNote);

    const QSignalBlocker blocker(ui->noteTreeWidget);
    Q_UNUSED(blocker)

    // update the note list tooltip of the note
    Utils::Gui::setTreeWidgetItemToolTipForNote(ui->noteTreeWidget->currentItem(), currentNote,
                                                &currentNoteLastEdited);
}

void MainWindow::on_action_Quit_triggered() {
    qApp->setProperty("appIsShuttingDown", true);
    storeSettings();
    QApplication::quit();
}

void MainWindow::quitApp() {
    qApp->setProperty("appIsShuttingDown", true);
    QApplication::quit();
}

void MainWindow::on_actionSet_Cloud_Folder_triggered() {
    // store updated notes to disk
    storeUpdatedNotesToDisk();

    openSettingsDialog(SettingsDialog::NoteFolderPage);
}

void MainWindow::on_searchLineEdit_textChanged(const QString &arg1) {
    _searchFilterManager->on_searchLineEdit_textChanged(arg1);
}

/**
 * Does the note filtering
 */
void MainWindow::filterNotes(bool searchForText) {
    _searchFilterManager->filterNotes(searchForText);
}

/**
 * Checks if tagging is enabled
 */
bool MainWindow::isTagsEnabled() { return _taggingDockWidget->isVisible(); }

/**
 * Checks if the NoteDiffDialog is currently open
 */
bool MainWindow::isNoteDiffDialogOpen() {
    return noteDiffDialog != nullptr && noteDiffDialog->isVisible();
}

/**
 * Checks if the Markdown view is enabled
 */
bool MainWindow::isMarkdownViewEnabled() {
    SettingsService settings;
    return settings.value(QStringLiteral("markdownViewEnabled"), true).toBool();
}

/**
 * Checks if the note edit pane is enabled
 */
bool MainWindow::isNoteEditPaneEnabled() {
    return _noteEditIsCentralWidget ||
           ((_noteEditDockWidget != nullptr) && _noteEditDockWidget->isVisible());
}

/**
 * Opens the search widget in the current note and searches for all
 * occurrences of the words in the search text
 *
 * @param searchText
 */
void MainWindow::doSearchInNote(QString searchText) {
    _searchFilterManager->doSearchInNote(searchText);
}

/**
 * Applies tag filtering when tag links change or the tag panel becomes available at startup
 */
void MainWindow::filterNotesByTag() {
    if (NoteFolder::isCurrentNoteTreeEnabled()) {
        // Reset visibility before applying the tag filter again.
        filterNotes(false);
    } else {
        _searchFilterManager->filterNotesByTag();
    }
}

/**
 * Does the note filtering by note sub folders
 */
void MainWindow::filterNotesByNoteSubFolders() {
    _searchFilterManager->filterNotesByNoteSubFolders();
}

//
// set focus on search line edit if Ctrl + Shift + F was pressed
//
void MainWindow::on_action_Find_note_triggered() {
    _searchFilterManager->on_action_Find_note_triggered();
}

//
// jump to found note or create a new one if not found
//
void MainWindow::on_searchLineEdit_returnPressed() {
    _searchFilterManager->on_searchLineEdit_returnPressed();
}

/**
 * Jumps to found note or create a new one if not found
 */
void MainWindow::jumpToNoteOrCreateNew(bool disableLoadNoteDirectoryList) {
    _searchFilterManager->jumpToNoteOrCreateNew(disableLoadNoteDirectoryList);
}

void MainWindow::on_action_Remove_note_triggered() {
    _noteOperationsManager->on_action_Remove_note_triggered();
}

void MainWindow::on_actionAbout_QOwnNotes_triggered() {
    auto *dialog = new AboutDialog(this);
    dialog->exec();
    delete (dialog);
}

/**
 * Triggered by the shortcut to create a new note with date in the headline
 */
void MainWindow::on_action_New_note_triggered() {
    _noteOperationsManager->on_action_New_note_triggered();
}

/**
 * Creates a new note
 *
 * @param noteName
 */
void MainWindow::createNewNote(QString noteName, bool withNameAppend) {
    _noteOperationsManager->createNewNote(std::move(noteName), withNameAppend);
}

/*
 * Handles urls in the note preview
 */
void MainWindow::onNotePreviewAnchorClicked(const QUrl &url) {
    qDebug() << __func__ << " - 'url': " << url;

    if (UrlHandler::isInternalFragmentUrl(url)) {
#ifdef USE_QLITEHTML
        _notePreviewWidget->scrollToAnchor(url.fragment());
#else
        ui->noteTextView->scrollToAnchor(url.fragment());
#endif
        return;
    }

    // Check if Ctrl key is pressed to open in new tab
    bool openInNewTab = QGuiApplication::keyboardModifiers().testFlag(Qt::ControlModifier);

    const bool isLocalScheme = UrlHandler::isUrlSchemeLocal(url);
    const bool isDeckCardUrl = NextcloudDeckService::isCardUrl(url.toString());

    if (isLocalScheme || isDeckCardUrl) {
        // Update _lastNoteId when opening in a new tab to ensure the current note
        // is correctly placed in the old tab, not some previous note
        if (openInNewTab && currentNote.exists()) {
            _noteTabManager->_lastNoteId = currentNote.getId();
        }

        UrlHandler().openUrl(url.toString(), openInNewTab);
    } else {
        ui->noteTextEdit->openUrl(url.toString(), false);
    }
}

/*
 * Handles note urls
 */
void MainWindow::openLocalUrl(QString urlString) { UrlHandler().openUrl(std::move(urlString)); }

/*
 * Manually check for updates
 */
void MainWindow::on_actionCheck_for_updates_triggered() {
    this->updateService->checkForUpdates(UpdateService::Manual);
}

/*
 * Open the issue page
 */
void MainWindow::on_actionReport_problems_or_ideas_triggered() {
    //    QDesktopServices::openUrl(QUrl("https://github.com/pbek/QOwnNotes/issues"));

    openIssueAssistantDialog();
}

void MainWindow::openIssueAssistantDialog() {
    if (_issueAssistantDialog == nullptr) {
        _issueAssistantDialog = new IssueAssistantDialog(this);
    } else {
    }

    _issueAssistantDialog->show();
    _issueAssistantDialog->activateWindow();
    _issueAssistantDialog->raise();
}

void MainWindow::on_actionAlphabetical_triggered(bool checked) {
    if (checked) {
        SettingsService settings;
        settings.setValue(QStringLiteral("notesPanelSort"), SORT_ALPHABETICAL);
        loadNoteDirectoryList();
    }

    // update the visibility of the note sort order selector
    updateNoteSortOrderSelectorVisibility(checked);
}

void MainWindow::on_actionBy_date_triggered(bool checked) {
    if (checked) {
        SettingsService settings;
        settings.setValue(QStringLiteral("notesPanelSort"), SORT_BY_LAST_CHANGE);
        loadNoteDirectoryList();
    }

    // update the visibility of the note sort order selector
    updateNoteSortOrderSelectorVisibility(!checked);
}

void MainWindow::systemTrayIconClicked(QSystemTrayIcon::ActivationReason reason) {
    _systemTrayManager->systemTrayIconClicked(reason);
}

/**
 * Shows the window (also brings it to the front and un-minimizes it)
 */
void MainWindow::showWindow() { _systemTrayManager->showWindow(); }

/**
 * Generates the system tray context menu
 */
void MainWindow::generateSystemTrayContextMenu() {
    _systemTrayManager->generateSystemTrayContextMenu();
}

void MainWindow::on_action_Settings_triggered() {
    // open the settings dialog
    openSettingsDialog();
}

void MainWindow::on_actionShow_versions_triggered() {
    if (!currentNote.exists() || !CloudService::isCloudSupportEnabled()) {
        return;
    }

    ui->actionShow_versions->setDisabled(true);

    // Show the dialog right away with a loading overlay, closing it cancels the request
    auto *dialog = new VersionDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    const auto *editor = activeNoteTextEdit();
    dialog->enableLocalComparison(currentNote, editor->toPlainText(),
                                  editor == ui->encryptedNoteTextEdit);
    connect(dialog, &QDialog::finished, this, &MainWindow::enableShowVersionsButton);
    dialog->showLoadingOverlay(
        tr("Loading note versions…"),
        tr("Note versions are currently loaded from your Nextcloud / ownCloud server"));
    dialog->open();

    CloudService *cloud = CloudService::instance();
    cloud->loadVersions(this->currentNote.relativeNoteFilePath(QStringLiteral("/")), dialog);
}

void MainWindow::enableShowVersionsButton() {
    ui->actionShow_versions->setEnabled(CloudService::isCloudSupportEnabled());
}

void MainWindow::on_actionShow_trash_triggered() {
    if (!CloudService::isCloudSupportEnabled()) {
        return;
    }

    ui->actionShow_trash->setDisabled(true);

    // Show the dialog right away with a loading overlay, closing it cancels the request
    auto *dialog = new TrashDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    connect(dialog, &QDialog::finished, this, &MainWindow::enableShowTrashButton);
    dialog->showLoadingOverlay(
        tr("Loading trashed notes…"),
        tr("Trashed notes are currently loaded from your Nextcloud / ownCloud server"));
    dialog->open();

    CloudService *cloud = CloudService::instance();
    cloud->loadTrash(dialog);
}

void MainWindow::enableShowTrashButton() {
    ui->actionShow_trash->setEnabled(CloudService::isCloudSupportEnabled());
}

void MainWindow::on_actionSelect_all_notes_triggered() { selectAllNotes(); }

void MainWindow::on_actionInsert_text_link_triggered() {
    // handle the linking of text
    handleTextNoteLinking(LinkDialog::TextLinkPage);
}

void MainWindow::on_actionInsert_note_link_triggered() {
    // handle the linking of a note; the dialog shows a wiki-style checkbox when
    // wiki-link support is enabled, so no need to bypass the dialog
    handleTextNoteLinking(LinkDialog::NoteLinkPage);
}

void MainWindow::on_actionInsert_note_embed_triggered() {
    if (!Note::isNoteEmbedSupportEnabled() || !currentNote.isFetched() || !doNoteEditingCheck()) {
        return;
    }
    const Note source = currentNote;
    LinkDialog dialog(LinkDialog::NoteLinkPage, tr("Insert note embed"), this, &source);
    if (dialog.exec() != QDialog::Accepted || !currentNote.isSameFile(source)) {
        return;
    }
    QString markup = dialog.getEmbedMarkup();
    if (markup.isEmpty()) {
        return;
    }
    // Make the embed a separate Markdown block without adding unnecessary blank
    // lines at the beginning/end or replacing surrounding text.
    auto *editor = activeNoteTextEdit();
    QTextCursor cursor = editor->textCursor();
    const QString text = editor->toPlainText();
    const qsizetype start = cursor.selectionStart();
    const qsizetype end = cursor.selectionEnd();
    if (start > 0) {
        if (text.at(start - 1) != QLatin1Char('\n')) {
            markup.prepend(QStringLiteral("\n\n"));
        } else if (start > 1 && text.at(start - 2) != QLatin1Char('\n')) {
            markup.prepend(QLatin1Char('\n'));
        }
    }
    if (end < text.size()) {
        if (text.at(end) != QLatin1Char('\n')) {
            markup += QStringLiteral("\n\n");
        } else if (end + 1 < text.size() && text.at(end + 1) != QLatin1Char('\n')) {
            markup += QLatin1Char('\n');
        }
    }
    cursor.insertText(markup);
    editor->setTextCursor(cursor);
}

void MainWindow::on_action_DuplicateText_triggered() { activeNoteTextEdit()->duplicateText(); }

void MainWindow::on_actionToggle_checkboxes_triggered() {
    auto *textEdit = activeNoteTextEdit();
    textEdit->replaceFullLineSelection(
        Utils::ListUtils::toggleCheckboxes(textEdit->fullLineSelectionCursor().selectedText()));
}

void MainWindow::on_actionCreate_ordered_list_triggered() {
    auto *textEdit = activeNoteTextEdit();
    textEdit->replaceFullLineSelection(
        Utils::ListUtils::createOrderedList(textEdit->fullLineSelectionCursor().selectedText()));
}

void MainWindow::on_actionCreate_alphabetical_list_triggered() {
    auto *textEdit = activeNoteTextEdit();
    textEdit->replaceFullLineSelection(Utils::ListUtils::createAlphabeticalList(
        textEdit->fullLineSelectionCursor().selectedText()));
}

void MainWindow::on_actionCreate_unordered_list_triggered() {
    auto *textEdit = activeNoteTextEdit();
    textEdit->replaceFullLineSelection(
        Utils::ListUtils::createUnorderedList(textEdit->fullLineSelectionCursor().selectedText()));
}

void MainWindow::on_actionCreate_checkbox_list_triggered() {
    auto *textEdit = activeNoteTextEdit();
    textEdit->replaceFullLineSelection(
        Utils::ListUtils::createCheckboxList(textEdit->fullLineSelectionCursor().selectedText()));
}

void MainWindow::on_actionClear_list_formatting_triggered() {
    auto *textEdit = activeNoteTextEdit();
    textEdit->replaceFullLineSelection(
        Utils::ListUtils::clearListFormatting(textEdit->fullLineSelectionCursor().selectedText()));
}

void MainWindow::on_actionOrder_checkboxes_triggered() {
    auto *textEdit = activeNoteTextEdit();
    textEdit->replaceFullLineSelection(
        Utils::ListUtils::orderCheckboxes(textEdit->fullLineSelectionCursor().selectedText()));
}

void MainWindow::on_actionIncrease_heading_depth_triggered() {
    activeNoteTextEdit()->changeHeadingDepthOfSelection(1);
}

void MainWindow::on_actionDecrease_heading_depth_triggered() {
    activeNoteTextEdit()->changeHeadingDepthOfSelection(-1);
}

void MainWindow::on_actionCopy_code_block_triggered() {
    auto *textEdit = activeNoteTextEdit();
    const QTextBlock currentTextBlock = textEdit->textCursor().block();
    Utils::Gui::copyCodeBlockText(currentTextBlock);
}

void MainWindow::on_actionSelect_enclosed_text_triggered() {
    activeNoteTextEdit()->selectEnclosedText();
}

void MainWindow::on_action_Back_in_note_history_triggered() {
    if (this->noteHistory.back()) {
        ui->searchLineEdit->clear();
        setCurrentNoteFromHistoryItem(this->noteHistory.getCurrentHistoryItem());
    }
}

void MainWindow::on_action_Forward_in_note_history_triggered() {
    if (this->noteHistory.forward()) {
        ui->searchLineEdit->clear();
        setCurrentNoteFromHistoryItem(this->noteHistory.getCurrentHistoryItem());
    }
}

void MainWindow::on_action_Previous_heading_triggered() {
    if (!ui->navigationWidget->isVisible()) {
        return;
    }

    auto *textEdit = activeNoteTextEdit();
    int currentPosition = textEdit->textCursor().position();
    int headingPosition = ui->navigationWidget->getPreviousHeadingPosition(currentPosition);

    if (headingPosition >= 0) {
        QTextCursor cursor = textEdit->textCursor();
        cursor.setPosition(headingPosition);
        textEdit->setTextCursor(cursor);
        textEdit->ensureCursorVisible();
    }
}

void MainWindow::on_action_Next_heading_triggered() {
    if (!ui->navigationWidget->isVisible()) {
        return;
    }

    auto *textEdit = activeNoteTextEdit();
    int currentPosition = textEdit->textCursor().position();
    int headingPosition = ui->navigationWidget->getNextHeadingPosition(currentPosition);

    if (headingPosition >= 0) {
        QTextCursor cursor = textEdit->textCursor();
        cursor.setPosition(headingPosition);
        textEdit->setTextCursor(cursor);
        textEdit->ensureCursorVisible();
    }
}

void MainWindow::on_actionFold_all_headings_triggered() { activeNoteTextEdit()->foldAllHeadings(); }

void MainWindow::on_actionUnfold_all_headings_triggered() {
    activeNoteTextEdit()->unfoldAllHeadings();
}

void MainWindow::on_action_Shortcuts_triggered() {
    QDesktopServices::openUrl(
        QUrl(QStringLiteral("https://www.qownnotes.org/getting-started/shortcuts.html")));
}

void MainWindow::on_action_Knowledge_base_triggered() {
    QDesktopServices::openUrl(
        QUrl(QStringLiteral("https://www.qownnotes.org/getting-started/concept.html")));
}

/**
 * Inserts the current date
 */
void MainWindow::on_actionInsert_current_time_triggered() {
    QOwnNotesMarkdownTextEdit *textEdit = activeNoteTextEdit();
    QTextCursor c = textEdit->textCursor();
    const QDateTime dateTime = QDateTime::currentDateTime();
    SettingsService settings;
    const QString format = settings.value(QStringLiteral("insertTimeFormat")).toString();

    QLocale locale = QLocale::system();
    QString text;
    if (format.isEmpty()) {
        text = locale.toString(dateTime.date(), QLocale::FormatType::ShortFormat);
    } else {
        text = locale.toString(dateTime, format);
    }

    // insert the current date
    c.insertText(text);
}

void MainWindow::on_actionShow_Todo_List_triggered() { openTodoDialog(); }

/**
 * @brief Exports the current note as PDF (Markdown)
 */
void MainWindow::on_action_Export_note_as_PDF_markdown_triggered() {
    _exportPrintManager->on_action_Export_note_as_PDF_markdown_triggered();
}

/**
 * @brief Exports the current note as PDF (text)
 */
void MainWindow::on_action_Export_note_as_PDF_text_triggered() {
    _exportPrintManager->on_action_Export_note_as_PDF_text_triggered();
}

QTextDocument *MainWindow::getDocumentForPreviewExport() {
    return _exportPrintManager->getDocumentForPreviewExport();
}

/**
 * @brief Prints the current note (Markdown)
 */
void MainWindow::on_action_Print_note_markdown_triggered() {
    _exportPrintManager->on_action_Print_note_markdown_triggered();
}

/**
 * @brief Prints the current note (text)
 */
void MainWindow::on_action_Print_note_text_triggered() {
    _exportPrintManager->on_action_Print_note_text_triggered();
}

/**
 * @brief Inserts a chosen image at the current cursor position in the note text
 * edit
 */
void MainWindow::on_actionInsert_image_triggered() {
    auto *dialog = new ImageDialog(this);
    const int ret = dialog->exec();

    if (ret == QDialog::Accepted) {
        QString title = dialog->getImageTitle();

        if (dialog->isDisableCopying()) {
            QString pathOrUrl = dialog->getFilePathOrUrl();
            auto url = QUrl(pathOrUrl);

            if (!url.isValid()) {
                return;
            }

            if (url.scheme() == QStringLiteral("file")) {
                pathOrUrl = url.toLocalFile();
            }

            if (!url.scheme().startsWith(QStringLiteral("http"))) {
                pathOrUrl = currentNote.relativeFilePath(pathOrUrl);
            }

#ifdef Q_OS_WIN32
            // make sure a local path on a different drive really works
            if (Utils::Misc::fileExists(pathOrUrl)) {
                pathOrUrl = QUrl::toPercentEncoding(pathOrUrl).prepend("file:///");
            }
#endif

            // title must not be empty
            if (title.isEmpty()) {
                title = QStringLiteral("img");
            }

            insertNoteText(QStringLiteral("![") + title + QStringLiteral("](") + pathOrUrl +
                           QStringLiteral(")"));
        } else {
            QFile *file = dialog->getImageFile();

            if (file->size() > 0) {
                insertMedia(file, title);
            }
        }
    }

    delete (dialog);
}

/**
 * Inserts a media file into the current note
 */
bool MainWindow::insertMedia(QFile *file, QString title) {
    QString text = currentNote.getInsertMediaMarkdown(file, true, false, std::move(title));

    if (!text.isEmpty()) {
        ScriptingService *scriptingService = ScriptingService::instance();
        // attempts to ask a script for another Markdown text
        text = scriptingService->callInsertMediaHook(file, text);
        qDebug() << __func__ << " - 'text': " << text;

        insertNoteText(text);

        return true;
    }

    return false;
}

void MainWindow::insertNoteText(const QString &text) {
    if (!doNoteEditingCheck()) {
        return;
    }

    QOwnNotesMarkdownTextEdit *textEdit = activeNoteTextEdit();
    QTextCursor c = textEdit->textCursor();

    // if we try to insert media in the first line of the note (aka.
    // note name) move the cursor to the last line
    if (c.block() == textEdit->document()->firstBlock()) {
        c.movePosition(QTextCursor::End, QTextCursor::MoveAnchor);
        textEdit->setTextCursor(c);
    }

    // insert the image link
    c.insertText(text);
}

/**
 * Inserts text as a file attachment into the current note
 */
bool MainWindow::insertTextAsAttachment(const QString &text) {
    if (text.isEmpty()) {
        return false;
    }

    // Select the file extension
    QStringList fileExtensions;
    fileExtensions << QStringLiteral("txt") << QStringLiteral("json") << QStringLiteral("xml")
                   << QStringLiteral("log") << QStringLiteral("csv") << QStringLiteral("md")
                   << QStringLiteral("cpp") << QStringLiteral("nix") << QStringLiteral("html")
                   << QStringLiteral("yaml") << QStringLiteral("sql") << QStringLiteral("py")
                   << QStringLiteral("js") << QStringLiteral("ini");

    QString extension = Utils::Misc::detectFileFormat(text);
    int index = fileExtensions.indexOf(extension);

    bool ok;
    QString fileExtension =
        QInputDialog::getItem(this, tr("File extension"), tr("Extension of file attachment:"),
                              fileExtensions, index, true, &ok);

    if (!ok) {
        return false;
    }

    QString fileBaseName = QInputDialog::getText(
        this, tr("File base name"),
        tr("Base name of file attachment:") + QStringLiteral("<br><i>") +
            tr("Leave empty for automatic name", "Leave the base name empty for automatic name") +
            QStringLiteral("</i>"),
        QLineEdit::Normal, QString(), &ok);

    if (!ok) {
        return false;
    }

    QString templateName = QDir::tempPath() + QDir::separator() + QStringLiteral("text-XXXXXX");

    if (!fileExtension.isEmpty()) {
        templateName += QStringLiteral(".") + fileExtension;
    }

    // Create a temporary file for the attachment
    auto *tempFile = new QTemporaryFile(templateName);

    if (!tempFile->open()) {
        showStatusBarMessage(tr("Temporary file can't be opened"), QStringLiteral("❌"), 3000);

        return false;
    }

    // write file data to the temporary file
    tempFile->write(text.toUtf8());
    tempFile->flush();
    tempFile->close();

    // We need a reference to tempFile, or else it will be gone before inserted
    auto *file = new QFile(tempFile->fileName());

    // Determine the filename for the attachment
    QString fileName;
    if (fileBaseName.isEmpty()) {
        auto currentDate = QDateTime::currentDateTime();
        fileName = QStringLiteral("file-") +
                   currentDate.toString(QStringLiteral("yyyy-MM-dd-HH'h'mm's'ss"));
    } else {
        fileName = fileBaseName;
    }

    // If there is a file extension, append it to the filename
    if (!fileExtension.isEmpty()) {
        fileName += QStringLiteral(".") + fileExtension;
    }

    bool result = insertAttachment(file, fileName, fileName);

    if (result) {
        showStatusBarMessage(tr("Inserted text as text attachment file"), QStringLiteral("📄"),
                             3000);
    }

    // For some reason the temp file on disk will not be removed automatically
    // without deleting the pointer manually
    delete tempFile;

    return result;
}

/**
 * Inserts a file attachment into the current note
 */
bool MainWindow::insertAttachment(QFile *file, const QString &title, const QString &fileName) {
    if (!doNoteEditingCheck()) {
        return false;
    }

    QString text = currentNote.getInsertAttachmentMarkdown(file, title, false, fileName);

    if (!text.isEmpty()) {
        ScriptingService *scriptingService = ScriptingService::instance();
        // attempts to ask a script for another Markdown text
        text = scriptingService->callInsertAttachmentHook(file, text);
        qDebug() << __func__ << " - 'text': " << text;

        QOwnNotesMarkdownTextEdit *textEdit = activeNoteTextEdit();
        QTextCursor c = textEdit->textCursor();

        // if we try to insert the attachment in the first line of the note
        // (aka. note name) move the cursor to the last line
        if (c.block() == textEdit->document()->firstBlock()) {
            c.movePosition(QTextCursor::End, QTextCursor::MoveAnchor);
            textEdit->setTextCursor(c);
        }

        // add a space if we are not at the start of a line or if there is no
        // space in front of the current cursor position
        c.movePosition(QTextCursor::Left, QTextCursor::KeepAnchor);
        if (!c.atBlockStart() && c.selectedText() != QStringLiteral(" ")) {
            text = QStringLiteral(" ") + text;
        }

        // insert the attachment link
        c = textEdit->textCursor();
        c.insertText(text);

        return true;
    }

    return false;
}

/**
 * @brief Opens a browser with the changelog page
 */
void MainWindow::on_actionShow_changelog_triggered() {
    QDesktopServices::openUrl(QUrl(QStringLiteral("https://www.qownnotes.org/changelog.html")));
}

void MainWindow::on_action_Find_text_in_note_triggered() {
    _searchFilterManager->on_action_Find_text_in_note_triggered();
}

/**
 * Asks the user for a password and encrypts the note text with it
 */
void MainWindow::on_action_Encrypt_note_triggered() {
    _noteEncryptionManager->on_action_Encrypt_note_triggered();
}

/**
 * Enables or disables the encrypt note buttons
 */
void MainWindow::updateNoteEncryptionUI() {
    const bool encrypted = _noteEncryptionManager->updateNoteEncryptionUI();
    if (_notePropertiesWidget != nullptr) {
        _notePropertiesWidget->setNoteEncrypted(encrypted);
    }
}

/**
 * Attempt to decrypt note text
 */
void MainWindow::on_actionDecrypt_note_triggered() {
    _noteEncryptionManager->on_actionDecrypt_note_triggered();
}

/**
 * Lets the user edit an encrypted note text in a 2nd text edit
 */
void MainWindow::on_actionEdit_encrypted_note_triggered() {
    _noteEncryptionManager->on_actionEdit_encrypted_note_triggered();
}

void MainWindow::editEncryptedNoteAsync() { _noteEncryptionManager->editEncryptedNoteAsync(); }

void MainWindow::editEncryptedNote() { _noteEncryptionManager->editEncryptedNote(); }

/**
 * Puts the encrypted text back to the note text edit
 */
void MainWindow::on_encryptedNoteTextEdit_textChanged() {
    _noteEncryptionManager->on_encryptedNoteTextEdit_textChanged();
}

/**
 * Opens the current note in an external editor
 */
void MainWindow::on_action_Open_note_in_external_editor_triggered() {
    SettingsService settings;
    const QString externalEditorPath =
        settings.value(QStringLiteral("externalEditorPath")).toString();

    // use the default editor if no other editor was set
    if (externalEditorPath.isEmpty()) {
        const QUrl url = currentNote.fullNoteFileUrl();
        qDebug() << __func__ << " - 'url': " << url;

        // open note file in default application for the type of file
        QDesktopServices::openUrl(url);
    } else {
        const QString path = currentNote.fullNoteFilePath();

        qDebug() << __func__ << " - 'externalEditorPath': " << externalEditorPath;
        qDebug() << __func__ << " - 'path': " << path;

        // open note file in external editor
        Utils::Misc::openFilesWithApplication(externalEditorPath, QStringList({path}));
    }
}

/**
 * Exports the current note as Markdown file
 */
void MainWindow::on_action_Export_note_as_markdown_triggered() {
    _noteEncryptionManager->on_action_Export_note_as_markdown_triggered();
}

void MainWindow::showEvent(QShowEvent *event) {
    QMainWindow::showEvent(event);
    MetricsService::instance()->sendVisitIfEnabled(QStringLiteral("dialog/") + objectName());
}

void MainWindow::on_actionGet_invloved_triggered() {
    QDesktopServices::openUrl(QUrl("https://www.qownnotes.org/contributing/get-involved.html"));
}

/**
 * Sets a note bookmark on bookmark slot 0..9
 */
void MainWindow::storeNoteBookmark(int slot) {
    // return if note text edit doesn't have the focus
    if (!ui->noteTextEdit->hasFocus()) {
        return;
    }

    NoteHistoryItem item = NoteHistoryItem(&currentNote, ui->noteTextEdit);
    noteBookmarks[slot] = item;

    SettingsService().setValue(QStringLiteral("NoteBookmark%1").arg(slot),
                               QVariant::fromValue(item));

    showStatusBarMessage(tr("Bookmarked note position at slot %1").arg(QString::number(slot)),
                         QStringLiteral("🔖"), 3000);

    // Update the bookmark display in the line number area
    updateNoteBookmarkDisplay();
}

/**
 * Updates the bookmark markers display in the line number area
 */
void MainWindow::updateNoteBookmarkDisplay() {
    // Build a hash map of bookmark slot -> line number for the current note
    QHash<int, int> bookmarkLines;

    for (auto it = noteBookmarks.constBegin(); it != noteBookmarks.constEnd(); ++it) {
        const NoteHistoryItem &item = it.value();

        // Only show bookmarks for the current note
        if (item.getNoteName() == currentNote.getName() &&
            item.getNoteSubFolderPathData() == currentNote.noteSubFolderPathData()) {
            // Convert cursor position to line number
            QTextCursor cursor(ui->noteTextEdit->document());
            cursor.setPosition(item.getCursorPosition());
            int lineNumber = cursor.blockNumber() + 1;    // Line numbers are 1-based

            bookmarkLines[it.key()] = lineNumber;
        }
    }

    ui->noteTextEdit->setBookmarkLines(bookmarkLines);
}

void MainWindow::loadNoteBookmarks() {
    SettingsService settings;

    for (int i = 0; i <= 9; i++) {
        QVariant bookmark = settings.value(QStringLiteral("NoteBookmark%1").arg(i));

        if (bookmark.isValid()) {
            noteBookmarks[i] = bookmark.value<NoteHistoryItem>();
        }
    }
}

/**
 * Loads and jumps to a note bookmark from bookmark slot 0..9
 */
void MainWindow::gotoNoteBookmark(int slot) {
    NoteHistoryItem item = noteBookmarks[slot];

    // check if the note (still) exists
    if (item.getNote().isFetched()) {
        ui->noteTextEdit->setFocus();
        setCurrentNoteFromHistoryItem(item);

        showStatusBarMessage(
            tr("Jumped to bookmark position at slot %1").arg(QString::number(slot)),
            QStringLiteral("🔖"), 3000);
    }
}

/**
 * Removes the note bookmark at the given slot
 */
void MainWindow::deleteNoteBookmark(int slot) {
    noteBookmarks.remove(slot);
    SettingsService().remove(QStringLiteral("NoteBookmark%1").arg(slot));
    updateNoteBookmarkDisplay();
}

/**
 * Opens the non-modal note bookmark management dialog
 */
void MainWindow::on_actionOpen_note_bookmark_dialog_triggered() {
    auto *dialog = new NoteBookmarkDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setBookmarks(noteBookmarks);

    connect(dialog, &NoteBookmarkDialog::jumpToBookmarkRequested, this,
            &MainWindow::gotoNoteBookmark);

    connect(dialog, &NoteBookmarkDialog::deleteBookmarkRequested, this, [this, dialog](int slot) {
        deleteNoteBookmark(slot);
        // Refresh the dialog table after deletion
        dialog->setBookmarks(noteBookmarks);
    });

    connect(dialog, &NoteBookmarkDialog::reloadRequested, this, [this, dialog]() {
        // Reload bookmarks from settings and refresh the dialog table
        loadNoteBookmarks();
        dialog->setBookmarks(noteBookmarks);
    });

    dialog->show();
}

/**
 * Inserts a code block at the current cursor position
 */
void MainWindow::on_actionInsert_code_block_triggered() { activeNoteTextEdit()->insertCodeBlock(); }

/**
 * Inserts a checkbox list item marker at the beginning of the current text block
 */
void MainWindow::on_actionInsert_checkbox_list_item_triggered() {
    auto *textEdit = activeNoteTextEdit();
    QTextCursor cursor = textEdit->textCursor();

    if (cursor.hasSelection()) {
        QTextCursor selectionStartCursor(cursor.document());
        selectionStartCursor.setPosition(cursor.selectionStart());

        QTextCursor selectionEndCursor(cursor.document());
        selectionEndCursor.setPosition(cursor.selectionEnd());
        if (cursor.selectionEnd() > cursor.selectionStart() && selectionEndCursor.atBlockStart()) {
            selectionEndCursor.movePosition(QTextCursor::PreviousCharacter);
        }

        if (selectionStartCursor.blockNumber() != selectionEndCursor.blockNumber()) {
            on_actionCreate_checkbox_list_triggered();
            return;
        }
    }

    const int cursorPosition = cursor.position();
    const QTextBlock block = cursor.block();
    const QString blockText = block.text();

    int indentLength = 0;
    while (indentLength < blockText.length() && (blockText.at(indentLength) == QLatin1Char(' ') ||
                                                 blockText.at(indentLength) == QLatin1Char('\t'))) {
        ++indentLength;
    }

    const int markerPosition = block.position() + indentLength;
    const QString textAfterIndent = blockText.mid(indentLength);
    const auto checkboxMarkerLength = [](const QString &text) {
        if (text.startsWith(QStringLiteral("- [ ] ")) ||
            text.startsWith(QStringLiteral("- [x] ")) ||
            text.startsWith(QStringLiteral("- [X] "))) {
            return 6;
        }

        if (text == QStringLiteral("- [ ]") || text == QStringLiteral("- [x]") ||
            text == QStringLiteral("- [X]")) {
            return 5;
        }

        return 0;
    };

    const int replaceLength = checkboxMarkerLength(textAfterIndent);
    const QString replacementText =
        replaceLength > 0 ? QStringLiteral("- ") : QStringLiteral("- [ ] ");
    const int markerLength = replaceLength > 0
                                 ? replaceLength
                                 : (textAfterIndent.startsWith(QStringLiteral("- ")) ? 2 : 0);

    cursor.setPosition(markerPosition);
    if (markerLength > 0) {
        cursor.setPosition(markerPosition + markerLength, QTextCursor::KeepAnchor);
    }

    cursor.insertText(replacementText);

    int newCursorPosition = cursorPosition;
    if (cursorPosition >= markerPosition + markerLength) {
        newCursorPosition += replacementText.length() - markerLength;
    } else if (cursorPosition > markerPosition) {
        newCursorPosition = markerPosition + replacementText.length();
    }

    cursor.setPosition(newCursorPosition);
    textEdit->setTextCursor(cursor);
}

void MainWindow::on_actionNext_note_triggered() { gotoNextNote(); }

/**
 * Jumps to the next visible note
 */
void MainWindow::gotoNextNote() {
    auto *event = new QKeyEvent(QEvent::KeyPress, Qt::Key_Down, Qt::NoModifier);
    QApplication::postEvent(ui->noteTreeWidget, event);
}

/**
 * Activate the context menu in the currently focused widget
 */
void MainWindow::activateContextMenu() {
    auto *event = new QContextMenuEvent(QContextMenuEvent::Keyboard, QPoint(), QPoint());
    QApplication::postEvent(focusWidget(), event);
}

void MainWindow::on_actionPrevious_Note_triggered() { gotoPreviousNote(); }

/**
 * Jumps to the previous visible note
 */
void MainWindow::gotoPreviousNote() {
    auto *event = new QKeyEvent(QEvent::KeyPress, Qt::Key_Up, Qt::NoModifier);
    QApplication::postEvent(ui->noteTreeWidget, event);
}

void MainWindow::on_actionToggle_distraction_free_mode_triggered() {
    _distractionFreeManager->on_actionToggle_distraction_free_mode_triggered();
}

/**
 * Tracks an action
 */
void MainWindow::trackAction(QAction *action) {
    if (action == nullptr) {
        return;
    }

    MetricsService::instance()->sendVisitIfEnabled(QStringLiteral("action/") +
                                                   action->objectName());

    // Remember the last triggered action (excluding the Redo action itself and "Find action")
    if (action != ui->actionRedo_action && action != ui->actionFind_action) {
        _lastTriggeredAction = action;

        // Update the Redo action text to show which action will be redone
        QString actionText = action->text().remove(QChar('&'));    // Remove mnemonic
        ui->actionRedo_action->setText(tr("Redo action: %1").arg(actionText));
        ui->actionRedo_action->setEnabled(true);
    }
}

void MainWindow::resizeTagTreeWidgetColumnToContents() const {
    _tagManager->resizeTagTreeWidgetColumnToContents();
}

/**
 * Toggles the visibility of the toolbars
 */
void MainWindow::on_actionShow_toolbar_triggered(bool checked) {
    const auto toolbars = findChildren<QToolBar *>();
    for (QToolBar *toolbar : toolbars) {
        toolbar->setVisible(checked);
    }
}

/**
 * Toggles the checked state of the "show toolbar" checkbox in the main menu
 */
void MainWindow::toolbarVisibilityChanged(bool visible) {
    Q_UNUSED(visible)

    const QSignalBlocker blocker(ui->actionShow_toolbar);
    {
        Q_UNUSED(blocker)
        ui->actionShow_toolbar->setChecked(isToolbarVisible());
    }
}

/**
 * Checks if at least one toolbar is visible
 */
bool MainWindow::isToolbarVisible() {
    const auto toolbars = findChildren<QToolBar *>();
    for (QToolBar *toolbar : toolbars) {
        if (toolbar->isVisible()) {
            return true;
        }
    }

    return false;
}

void MainWindow::dfmEditorWidthActionTriggered(QAction *action) {
    _distractionFreeManager->dfmEditorWidthActionTriggered(action);
}

/**
 * Allows files to be dropped to QOwnNotes
 */
void MainWindow::dragEnterEvent(QDragEnterEvent *e) {
    if (e->mimeData()->hasFormat(QStringLiteral("application/x-qownnotes-items"))) {
        e->ignore();
        return;
    }
    if (e->mimeData()->hasUrls()) {
        e->acceptProposedAction();
    }
}

/**
 * Handles the copying of notes to the current notes folder
 */
void MainWindow::dropEvent(QDropEvent *e) {
    if (e->mimeData()->hasFormat(QStringLiteral("application/x-qownnotes-items"))) {
        e->ignore();
        return;
    }
    handleInsertingFromMimeData(e->mimeData());
}

/**
 * Handles the inserting of media files and notes from a mime data, for example
 * produced by a drop event or a paste action
 */
void MainWindow::handleInsertingFromMimeData(const QMimeData *mimeData) {
    //    qDebug() << __func__ << " - 'mimeData->hasText()': " << mimeData->hasText();
    //    qDebug() << __func__ << " - 'mimeData->hasHtml()': " << mimeData->hasHtml();
    //    qDebug() << __func__ << " - 'mimeData->hasImage()': " << mimeData->hasImage();
    //    qDebug() << __func__ << " - 'mimeData->hasUrls()': " << mimeData->hasUrls();

    const bool noteEditorReadOnly = ui->noteTextEdit->isReadOnly();

    // check if a QML wants to set the inserted text
    if (!noteEditorReadOnly && (mimeData->hasText() || mimeData->hasHtml())) {
        ScriptingService *scriptingService = ScriptingService::instance();
        QString text = scriptingService->callInsertingFromMimeDataHook(mimeData);

        if (!text.isEmpty()) {
            QOwnNotesMarkdownTextEdit *textEdit = activeNoteTextEdit();
            QTextCursor c = textEdit->textCursor();

            // insert text from QML
            c.insertText(text);

            return;
        }
    }

    if (mimeData->hasUrls()) {
        int successCount = 0;
        int failureCount = 0;
        int skipCount = 0;
        int readOnlySkipCount = 0;

        const auto urls = mimeData->urls();
        for (const QUrl &url : urls) {
            const QString path(url.toLocalFile());
            const QFileInfo fileInfo(path);
            qDebug() << __func__ << " - 'path': " << path;

            if (fileInfo.isReadable()) {
                auto *file = new QFile(path);

                // Only allow Markdown and text files to be copied as note
                if (isValidNoteFile(file)) {
                    QMessageBox msgBox(QMessageBox::Question, tr("Insert note file"),
                                       tr("How should the file <strong>%1</strong> be handled?")
                                           .arg(fileInfo.fileName().toHtmlEscaped()),
                                       QMessageBox::NoButton, this);
                    QPushButton *newNoteButton =
                        msgBox.addButton(tr("Add as &new note"), QMessageBox::AcceptRole);
                    QPushButton *attachmentButton =
                        msgBox.addButton(tr("Insert as &attachment"), QMessageBox::ActionRole);
                    msgBox.addButton(tr("&Cancel"), QMessageBox::RejectRole);
                    msgBox.setDefaultButton(newNoteButton);
                    attachmentButton->setEnabled(!noteEditorReadOnly);

                    if (noteEditorReadOnly) {
                        msgBox.setInformativeText(
                            tr("The current note is read-only and cannot accept attachments."));
                    }

                    msgBox.exec();

                    if (msgBox.clickedButton() == newNoteButton) {
                        const NoteSubFolder noteSubFolder = NoteSubFolder::activeNoteSubFolder();
                        const QString noteSubFolderPath = noteSubFolder.fullPath();

                        // Copy file to notes path
                        const bool success =
                            file->copy(noteSubFolderPath + QDir::separator() + fileInfo.fileName());

                        if (success) {
                            successCount++;
                        } else {
                            failureCount++;
                        }
                    } else if (msgBox.clickedButton() == attachmentButton) {
                        showStatusBarMessage(tr("Inserting attachment"), QStringLiteral("🖼️"), 0);
                        insertAttachment(file);
                        showStatusBarMessage(tr("Done inserting attachment"), QStringLiteral("📥️"),
                                             3000);
                    }
                } else if (noteEditorReadOnly) {
                    readOnlySkipCount++;
                    // only allow image files to be inserted as image
                } else if (isValidMediaFile(file)) {
                    showStatusBarMessage(tr("Inserting image"), QStringLiteral("🖼️"), 0);

                    // insert the image
                    insertMedia(file);

                    showStatusBarMessage(tr("Done inserting image"), QStringLiteral("🖼️"), 3000);
                } else {
                    showStatusBarMessage(tr("Inserting attachment"), QStringLiteral("🖼️"), 0);

                    // inserting the attachment
                    insertAttachment(file);

                    showStatusBarMessage(tr("Done inserting attachment"), QStringLiteral("📥️"),
                                         3000);
                }

                delete file;
            } else {
                skipCount++;
            }
        }

        QString message;
        if (successCount > 0) {
            message += tr("Copied %n note(s) to %1", "", successCount).arg(notesPath);
            on_action_Reload_note_folder_triggered();
        }

        if (failureCount > 0) {
            if (!message.isEmpty()) {
                message += QStringLiteral(", ");
            }

            message +=
                tr("Failed to copy %n note(s) (most likely already existing)", "", failureCount);
        }

        if (skipCount > 0) {
            if (!message.isEmpty()) {
                message += QStringLiteral(", ");
            }

            message +=
                tr("Skipped copying of %n note(s) "
                   "(no Markdown or text file or not readable)",
                   "", skipCount);
        }

        if (readOnlySkipCount > 0) {
            if (!message.isEmpty()) {
                message += QStringLiteral(", ");
            }

            message += tr("Skipped inserting %n file(s) because the current note is read-only", "",
                          readOnlySkipCount);
        }

        if (!message.isEmpty()) {
            showStatusBarMessage(message, QStringLiteral("⤵️️"), 5000);
        }
    } else if (noteEditorReadOnly) {
        return;
    } else if (mimeData->hasImage()) {
        // get the image from mime data
        QImage image = mimeData->imageData().value<QImage>();

        if (!image.isNull()) {
            showStatusBarMessage(tr("Saving temporary image"), QStringLiteral("🖼️"), 0);

            QTemporaryFile tempFile(QDir::tempPath() + QDir::separator() +
                                    QStringLiteral("qownnotes-media-XXXXXX.png"));

            if (tempFile.open()) {
                // save temporary png image
                image.save(tempFile.fileName(), "PNG");

                // insert media into note
                auto *file = new QFile(tempFile.fileName());

                showStatusBarMessage(tr("Inserting image"), QStringLiteral("🖼️"), 0);
                insertMedia(file);
                delete file;

                showStatusBarMessage(tr("Done inserting image"), QStringLiteral("🖼️"), 3000);
            } else {
                showStatusBarMessage(tr("Temporary file can't be opened"), QStringLiteral("❌️"),
                                     3000);
            }
        }
    } else if (mimeData->hasText() || mimeData->hasHtml()) {
        const auto textEdit = activeNoteTextEdit();
        auto rect = textEdit->cursorRect(textEdit->textCursor());
        //    const auto pos = textEdit->cursor().pos();
        const QPoint globalPos = textEdit->mapToGlobal(rect.bottomRight());
        QMenu menu;

        // We need to fetch the text and html from the mime data here, because the mimeData object
        // may not be available anymore after the menu was closed and accessing it may cause a crash
        const auto text = mimeData->text();
        const auto html = mimeData->html();

        QAction *htmlAction = menu.addAction(tr("Paste &HTML as Markdown"));
        QAction *textAttachmentAction = menu.addAction(tr("Paste as &text file attachment"));
        QAction *selectedItem = menu.exec(globalPos);

        if (selectedItem == htmlAction) {
            insertHtmlAsMarkdownIntoCurrentNote(html);
        } else if (selectedItem == textAttachmentAction) {
            // Insert text as an attachment file
            insertTextAsAttachment(text);
        }
    }
}

/**
 * Inserts html as Markdown in the current note
 * Images are also downloaded
 */
void MainWindow::insertHtmlAsMarkdownIntoCurrentNote(QString html) {
    if (!doNoteEditingCheck()) {
        return;
    }

    // convert html tags to Markdown
    html = Utils::Misc::htmlToMarkdown(std::move(html));

    // Download all remote and inline images to the media folder and link them locally
    html = currentNote.importRemoteImagesInMarkdown(html, [this](const QString &url) {
        showStatusBarMessage(tr("Downloading %1").arg(url), QStringLiteral("⬇️️"), 0);
    });

    showStatusBarMessage(tr("Downloading images finished"), QStringLiteral("🖼️"), 3000);

    // remove all html tags
    static const QRegularExpression tagRE(QStringLiteral("<.+?>"));
    html.remove(tagRE);

    // unescape some html special characters
    html = Utils::Misc::unescapeHtml(std::move(html)).trimmed();

    QOwnNotesMarkdownTextEdit *textEdit = activeNoteTextEdit();
    QTextCursor c = textEdit->textCursor();

    c.insertText(html);
}

void MainWindow::resetBrokenTagNotesLinkFlag() {
    if (_brokenTagNoteLinksRemoved) _brokenTagNoteLinksRemoved = false;
}

QString MainWindow::getLayoutUuid(const QString &layoutName) {
    return _layoutManager->getLayoutUuid(layoutName);
}

/**
 * Evaluates if file is a media file
 */
bool MainWindow::isValidMediaFile(QFile *file) {
    const QStringList mediaExtensions = QStringList({"jpg", "png", "gif", "webp"});
    const QFileInfo fileInfo(file->fileName());
    const QString extension = fileInfo.suffix();
    return mediaExtensions.contains(extension, Qt::CaseInsensitive);
}

/**
 * Evaluates if file is a note file
 */
bool MainWindow::isValidNoteFile(QFile *file) {
    auto mediaExtensions = Note::noteFileExtensionList();
    const QFileInfo fileInfo(file->fileName());
    const QString extension = fileInfo.suffix();
    return mediaExtensions.contains(extension, Qt::CaseInsensitive);
}

void MainWindow::on_actionPaste_image_triggered() { pasteMediaIntoNote(); }

/**
 * Handles the pasting of media into notes
 */
void MainWindow::pasteMediaIntoNote() {
    const QClipboard *clipboard = QApplication::clipboard();
    const QMimeData *mimeData = clipboard->mimeData(QClipboard::Clipboard);
    handleInsertingFromMimeData(mimeData);
}

void MainWindow::on_actionShow_note_in_file_manager_triggered() {
    Utils::Misc::openFolderSelect(currentNote.fullNoteFilePath(),
                                  QStringLiteral("show-note-in-file-manager"));
}

/**
 * Applies a formatter to a selected string
 *
 * @param formatter
 */
void MainWindow::applyFormatter(const QString &formatter) {
    activeNoteTextEdit()->applyFormatter(formatter);
}

/**
 * Inserts a bold block at the current cursor position
 */
void MainWindow::on_actionFormat_text_bold_triggered() { applyFormatter(QStringLiteral("**")); }

/**
 * Inserts a underline block at the current cursor position
 */
void MainWindow::on_actionFormat_text_underline_triggered() {
    applyFormatter(QStringLiteral("__"));
}

/**
 * Inserts an italic block at the current cursor position
 */
void MainWindow::on_actionFormat_text_italic_triggered() { applyFormatter(QStringLiteral("*")); }

/**
 * Increases the note text font size by one
 */
void MainWindow::on_action_Increase_note_text_size_triggered() {
    Q_EMIT activeNoteTextEdit()->zoomIn();
}

/**
 * Decreases the note text font size by one
 */
void MainWindow::on_action_Decrease_note_text_size_triggered() {
    Q_EMIT activeNoteTextEdit()->zoomOut();
}

/**
 * Resets the note text font size
 */
void MainWindow::on_action_Reset_note_text_size_triggered() {
    const int fontSize = ui->noteTextEdit->modifyFontSize(QOwnNotesMarkdownTextEdit::Reset);
    ui->encryptedNoteTextEdit->setStyles();
    showStatusBarMessage(tr("Reset font size to %1 pt",
                            "Will be shown after "
                            "the font size is reset by 'Reset note text size'")
                             .arg(fontSize),
                         QStringLiteral("🔤️"), 3000);

    // Allow to update the preview if the zoom level of the note text edits change
    forceRegenerateNotePreview();
}

/**
 * Sets the note folder from the recent note folder combobox
 */
void MainWindow::on_noteFolderComboBox_currentIndexChanged(int index) {
    const int noteFolderId = ui->noteFolderComboBox->itemData(index).toInt();
    const NoteFolder noteFolder = NoteFolder::fetch(noteFolderId);

    if (noteFolder.isFetched()) {
        if (!noteFolder.localPathExists()) {
            QMessageBox::warning(
                this, tr("Note folder does not exist!"),
                tr("Note folder <b>%1</b> with path <b>%2</b> does not exist anymore!")
                    .arg(noteFolder.getName(), noteFolder.getLocalPath()));
            Utils::Gui::setComboBoxIndexByUserData(ui->noteFolderComboBox,
                                                   NoteFolder::currentNoteFolderId());

            return;
        }
        changeNoteFolder(noteFolderId);
        resetBrokenTagNotesLinkFlag();
    }

    // hide the noteSubFolderDockWidget menu entry if subfolders are
    // not enabled
    QAction *action = findAction(QStringLiteral("togglePanel-noteSubFolderDockWidget"));

    if (action != nullptr) {
        action->setVisible(NoteFolder::isCurrentShowSubfolders());
    }

    // hide the note folder combobox if it should not be visible
    hideNoteFolderComboBoxIfNeeded();
}

/**
 * Hides the note folder combobox if it should not be visible
 */
void MainWindow::hideNoteFolderComboBoxIfNeeded() {
    if (!_noteFolderDockWidgetWasVisible) {
        _noteFolderDockWidget->hide();
        _noteFolderDockWidgetWasVisible = true;
    }
}

/**
 * Reloads the tag tree
 */
void MainWindow::reloadTagTree() { _tagManager->reloadTagTree(); }

/**
 * Reloads the note sub folder tree
 */
void MainWindow::reloadNoteSubFolderTree() {
    qDebug() << __func__;
    ui->noteSubFolderTreeWidget->reload();
}

/**
 * Populates the tag tree recursively with its tags
 */
void MainWindow::buildTagTreeForParentItem(QTreeWidgetItem *parent, bool topLevel) {
    _tagManager->buildTagTreeForParentItem(parent, topLevel);
}

/**
 * Ads a tag to the tag tree widget
 */
QTreeWidgetItem *MainWindow::addTagToTagTreeWidget(QTreeWidgetItem *parent, const TagHeader &tag) {
    return _tagManager->addTagToTagTreeWidget(parent, tag);
}

/**
 * Creates a new tag
 */
void MainWindow::on_tagLineEdit_returnPressed() { _tagManager->on_tagLineEdit_returnPressed(); }

/**
 * Filters tags in the tag tree widget
 */
void MainWindow::on_tagLineEdit_textChanged(const QString &arg1) {
    _tagManager->on_tagLineEdit_textChanged(arg1);
}

/**
 * Shows or hides everything for the note tags
 */
void MainWindow::setupTags() { _tagManager->setupTags(); }

/**
 * Shows or hides everything for the note sub folders
 */
void MainWindow::setupNoteSubFolders() {
    const bool showSubfolders = NoteFolder::isCurrentShowSubfolders();

    // handle the visibility of the note subfolder panel
    handleNoteSubFolderVisibility();

    if (showSubfolders) {
        reloadNoteSubFolderTree();
    }

    // filter the notes again
    filterNotes(false);
}

/**
 * Links a tag to the current note (or all selected notes)
 *
 * @param tagName
 */
void MainWindow::linkTagNameToCurrentNote(const QString &tagName, bool linkToSelectedNotes) {
    _tagManager->linkTagNameToCurrentNote(tagName, linkToSelectedNotes);
}

void MainWindow::changeEvent(QEvent *event) {
    if (event->type() == QEvent::WindowStateChange) {
        QString windowStateString;
        switch (windowState()) {
            case Qt::WindowMinimized:
                windowStateString = "minimized";
                break;
            case Qt::WindowMaximized:
                windowStateString = "maximized";
                break;
            case Qt::WindowFullScreen:
                windowStateString = "fullscreen";
                break;
            case Qt::WindowActive:
                windowStateString = "active";
                break;
            default:
                windowStateString = "nostate";
                break;
        }

        ScriptingService::instance()->callWindowStateChangeHook(windowStateString);
    } else if (event->type() == QEvent::ApplicationPaletteChange) {
        // The system or the selected KDE color scheme changed, so colors that are derived from
        // the palette need to be updated
        QTimer::singleShot(0, this, [this]() {
            if (QPalette().color(QPalette::Base) != _styledPaletteBaseColor) {
                initStyling();
            }
        });
    }

    QMainWindow::changeEvent(event);
}

/**
 * Adds or removes a tag from the note text if defined via scripting engine
 *
 * @param note
 * @param tagName
 * @param doRemove
 * @param triggerPostMethods
 */
void MainWindow::handleScriptingNoteTagging(Note note, const Tag &tag, bool doRemove,
                                            bool triggerPostMethods) {
    _tagManager->handleScriptingNoteTagging(std::move(note), tag, doRemove, triggerPostMethods);
}

/**
 * Takes care that the tags are synced from the notes to the internal db
 */
void MainWindow::handleScriptingNotesTagUpdating() {
    _tagManager->handleScriptingNotesTagUpdating();
}

/**
 * Takes care that a tag is renamed in all notes
 *
 * @param oldTagName
 * @param newTagName
 */
void MainWindow::handleScriptingNotesTagRenaming(const Tag &tag, const QString &newTagName) {
    _tagManager->handleScriptingNotesTagRenaming(tag, newTagName);
}

/**
 * Takes care that a tag is removed from all notes
 *
 * @param tagName
 */
void MainWindow::handleScriptingNotesTagRemoving(const Tag &tag, bool forBulkOperation) {
    _tagManager->handleScriptingNotesTagRemoving(tag, forBulkOperation);
}

/**
 * Reloads the note tag buttons for the current note (or the selected notes)
 */
void MainWindow::reloadCurrentNoteTags() { _tagManager->reloadCurrentNoteTags(); }

/**
 * Highlights the tags of the current note in the tag tree
 */
void MainWindow::highlightCurrentNoteTagsInTagTree() {
    _tagManager->highlightCurrentNoteTagsInTagTree();
}

int MainWindow::getSelectedNotesCount() const { return _noteTreeManager->getSelectedNotesCount(); }

/**
 * Allows the user to add a tag to the current note
 */
void MainWindow::on_action_new_tag_triggered() { _tagManager->on_action_new_tag_triggered(); }

/**
 * Reloads the current note folder
 */
void MainWindow::on_action_Reload_note_folder_triggered() {
    // force build and load
    buildNotesIndexAndLoadNoteDirectoryList(true, true);
    currentNote.refetch();
    setNoteTextFromNote(&currentNote, false, false, true);
}

/**
 * Stores the tag after it was edited
 */
void MainWindow::on_tagTreeWidget_itemChanged(QTreeWidgetItem *item, int column) {
    _tagManager->on_tagTreeWidget_itemChanged(item, column);
}

/**
 * Sets a new active tag
 */
void MainWindow::on_tagTreeWidget_currentItemChanged(QTreeWidgetItem *current,
                                                     QTreeWidgetItem *previous) {
    _tagManager->on_tagTreeWidget_currentItemChanged(current, previous);
}

/**
 * Jumps to a tag in the tag tree
 *
 * @param tagId
 * @return
 */
bool MainWindow::jumpToTag(int tagId) { return _tagManager->jumpToTag(tagId); }

/**
 * Triggers filtering when multiple tags are selected
 */
void MainWindow::on_tagTreeWidget_itemSelectionChanged() {
    _tagManager->on_tagTreeWidget_itemSelectionChanged();
}

/**
 * Creates a context menu for the tag tree widget
 */
void MainWindow::on_tagTreeWidget_customContextMenuRequested(const QPoint pos) {
    _tagManager->on_tagTreeWidget_customContextMenuRequested(pos);
}

/**
 * Assigns and stores a color to a tag from the tag tree widget
 *
 * @param item
 */
void MainWindow::assignColorToTagItem(QTreeWidgetItem *item) {
    _tagManager->assignColorToTagItem(item);
}

/**
 * Assigns and stores a color to all selected tags from the tag tree widget
 */
void MainWindow::assignColorToSelectedTagItems() { _tagManager->assignColorToSelectedTagItems(); }

/**
 * Disables a color of a tag from the tag tree widget
 *
 * @param item
 */
void MainWindow::disableColorOfTagItem(QTreeWidgetItem *item) {
    _tagManager->disableColorOfTagItem(item);
}

/**
 * Populates a tag menu tree for moving tags
 */
void MainWindow::buildTagMoveMenuTree(QMenu *parentMenu, int parentTagId) {
    _tagManager->buildTagMoveMenuTree(parentMenu, parentTagId);
}

/**
 * Populates a tag menu tree for bulk note tagging
 */
void MainWindow::buildBulkNoteTagMenuTree(QMenu *parentMenu, int parentTagId) {
    _tagManager->buildBulkNoteTagMenuTree(parentMenu, parentTagId);
}

/**
 * Moves selected tags to tagId
 */
void MainWindow::moveSelectedTagsToTagId(int tagId) { _tagManager->moveSelectedTagsToTagId(tagId); }

/**
 * Tag selected notes to tagId
 */
void MainWindow::tagSelectedNotesToTagId(int tagId) { _tagManager->tagSelectedNotesToTagId(tagId); }

/**
 * Populates a subfolder menu tree for bulk note moving or copying
 */
void MainWindow::buildBulkNoteSubFolderMenuTree(QMenu *parentMenu, bool doCopy,
                                                int parentNoteSubFolderId) {
    _noteOperationsManager->buildBulkNoteSubFolderMenuTree(parentMenu, doCopy,
                                                           parentNoteSubFolderId);
}

/**
 * Populates a subfolder menu tree for bulk note moving or copying to
 * subfolders of other note folders
 */
void MainWindow::buildBulkNoteFolderSubFolderMenuTree(QMenu *parentMenu, bool doCopy,
                                                      const QString &parentNoteSubFolderPath,
                                                      bool isRoot) {
    _noteOperationsManager->buildBulkNoteFolderSubFolderMenuTree(parentMenu, doCopy,
                                                                 parentNoteSubFolderPath, isRoot);
}

/**
 * Moves selected notes to a note subfolder id
 */
void MainWindow::moveSelectedNotesToNoteSubFolderId(int noteSubFolderId) {
    _noteOperationsManager->moveSelectedNotesToNoteSubFolderId(noteSubFolderId);
}

/**
 * Copies selected notes to a note subfolder id
 */
void MainWindow::copySelectedNotesToNoteSubFolderId(int noteSubFolderId) {
    _noteOperationsManager->copySelectedNotesToNoteSubFolderId(noteSubFolderId);
}

/**
 * Moves selected notes to a note subfolder
 */
void MainWindow::moveSelectedNotesToNoteSubFolder(const NoteSubFolder &noteSubFolder) {
    _noteOperationsManager->moveSelectedNotesToNoteSubFolder(noteSubFolder);
}

/**
 * Sets the visibility of a dock widget by its object name
 */
void MainWindow::setDockWidgetVisible(const QString &objectName, bool visible) {
    auto *dockWidget = findChild<QDockWidget *>(objectName);
    if (dockWidget != nullptr) {
        dockWidget->setVisible(visible);
    }
}

/**
 * Restores the original title bar widgets on all dock widgets
 */
void MainWindow::restoreDockWidgetTitleBars() {
    _taggingDockWidget->setTitleBarWidget(_taggingDockTitleBarWidget);
    _noteSubFolderDockWidget->setTitleBarWidget(_noteSubFolderDockTitleBarWidget);
    _noteSearchDockWidget->setTitleBarWidget(_noteSearchDockTitleBarWidget);
    _noteFolderDockWidget->setTitleBarWidget(_noteFolderDockTitleBarWidget);
    _noteListDockWidget->setTitleBarWidget(_noteListDockTitleBarWidget);
    _noteNavigationDockWidget->setTitleBarWidget(_noteNavigationDockTitleBarWidget);
    _noteTagDockWidget->setTitleBarWidget(_noteTagDockTitleBarWidget);
    if (_notePreviewDockWidget != nullptr) {
        _notePreviewDockWidget->setTitleBarWidget(_notePreviewDockTitleBarWidget);
    }
    _noteGraphicsViewDockWidget->setTitleBarWidget(_noteGraphicsViewDockTitleBarWidget);
    _documentOverviewDockWidget->setTitleBarWidget(_documentOverviewDockTitleBarWidget);
    _notePropertiesDockWidget->setTitleBarWidget(nullptr);
    _savedPropertyViewsDockWidget->setTitleBarWidget(nullptr);
    _logDockWidget->setTitleBarWidget(_logDockTitleBarWidget);
    _scriptingDockWidget->setTitleBarWidget(_scriptingDockTitleBarWidget);

    if (_noteEditDockWidget != nullptr) {
        _noteEditDockWidget->setTitleBarWidget(_noteEditDockTitleBarWidget);
    }
}

/**
 * Enables the note externally removed check
 */
void MainWindow::enableNoteExternallyRemovedCheck() { _noteExternallyRemovedCheckEnabled = true; }

/**
 * Copies selected notes to a note subfolder
 */
void MainWindow::copySelectedNotesToNoteSubFolder(const NoteSubFolder &noteSubFolder) {
    _noteOperationsManager->copySelectedNotesToNoteSubFolder(noteSubFolder);
}

/**
 * Opens the widget to replace text in the current note
 */
void MainWindow::on_actionReplace_in_current_note_triggered() {
    _searchFilterManager->on_actionReplace_in_current_note_triggered();
}

/**
 * Jumps to the position that was clicked in the navigation widget
 */
void MainWindow::onNavigationWidgetPositionClicked(int position) {
    _navigationManager->onNavigationWidgetPositionClicked(position);
}

void MainWindow::onFileNavigationWidgetPositionClicked(int position) {
    _navigationManager->onFileNavigationWidgetPositionClicked(position);
}

/**
 * Handles renaming of headings from the navigation widget
 * Updates the heading text in the note
 */
void MainWindow::onNavigationWidgetHeadingRenamed(int position, const QString &oldText,
                                                  const QString &newText) {
    _navigationManager->onNavigationWidgetHeadingRenamed(position, oldText, newText);
}

/**
 * Updates backlinks after a heading has been renamed
 * Scans all notes that link to the current note and updates heading references
 * Also checks the current note itself for TOC links (e.g., [text](#old-heading))
 */
void MainWindow::updateBacklinksAfterHeadingRename(const QString &oldHeading,
                                                   const QString &newHeading) {
    _navigationManager->updateBacklinksAfterHeadingRename(oldHeading, newHeading);
}

/**
 * Jumps to the note that was clicked in the backlink widget
 */
void MainWindow::onBacklinkWidgetNoteClicked(int noteId, QString markdown) {
    setCurrentNoteFromNoteId(noteId);
    activeNoteTextEdit()->doSearch(markdown, QPlainTextEditSearchWidget::PlainTextMode);
}

/**
 * Starts a note preview regeneration to resize too large images
 */
void MainWindow::onNoteTextViewResize(QSize size, QSize oldSize) {
    Q_UNUSED(size)
    Q_UNUSED(oldSize)

    // just regenerate the note once a second for performance reasons
    if (!_noteViewIsRegenerated) {
        _noteViewIsRegenerated = true;
        QTimer::singleShot(1000, this, SLOT(regenerateNotePreview()));
    }
}

/**
 * Regenerates the note preview by converting the markdown to html again
 */
void MainWindow::regenerateNotePreview() {
    setNoteTextFromNote(&currentNote, true);
    _noteViewIsRegenerated = false;
}

/**
 * Tries to open a link at the current cursor position or solve an equation
 */
void MainWindow::on_actionAutocomplete_triggered() {
    activeNoteTextEdit()->onAutoCompleteRequested();
}

/**
 * Shows the note folder selection popup
 */
void MainWindow::on_actionSelect_note_folder_triggered() {
    _noteFolderDockWidgetWasVisible = _noteFolderDockWidget->isVisible();
    _noteFolderDockWidget->show();
    ui->noteFolderComboBox->showPopup();
}

/**
 * Reloads the scripting engine
 */
void MainWindow::on_actionReload_scripting_engine_triggered() {
    ScriptingService::instance()->reloadEngine();
    showStatusBarMessage(tr("The scripting engine was reloaded"), QStringLiteral("🔧"), 3000);
    forceRegenerateNotePreview();
}

void MainWindow::reloadOpenAiControls() { _aiToolbarManager->reloadOpenAiControls(); }

/**
 * Things to do before the scripting engine will be reloaded
 * Will be invoked by the ScriptingService
 */
void MainWindow::preReloadScriptingEngine() {
    // clear and hide the custom actions
    ui->menuCustom_actions->clear();
    ui->menuCustom_actions->hide();
    _customActionToolbar->clear();
    //    _customActionToolbar->hide();
    _noteTextEditContextMenuActions.clear();
    _noteListContextMenuActions.clear();
    _tagListContextMenuActions.clear();

    // hide the scripting dock widget and remove all registered labels
    _scriptingDockWidget->hide();
    const auto labels = ui->scriptingScrollArea->findChildren<QLabel *>();
    for (QLabel *label : labels) {
        delete label;
    }
}

void MainWindow::on_actionShow_log_triggered() { _logDockWidget->show(); }

/**
 * Exports the note preview as HTML
 */
void MainWindow::on_actionExport_preview_HTML_triggered() {
    _exportPrintManager->on_actionExport_preview_HTML_triggered();
}

/**
 * Opens the IRC web chat page
 */
void MainWindow::on_actionOpen_IRC_Channel_triggered() {
    QDesktopServices::openUrl(QUrl(QStringLiteral("https://web.libera.chat/#qownnotes")));
}

/**
 * Opens the Gitter room in a webpage
 */
void MainWindow::on_actionGitter_triggered() {
    QDesktopServices::openUrl(QUrl(QStringLiteral("https://gitter.im/qownnotes/qownnotes")));
}

/**
 * Adds the current search text to the saved searches
 */
void MainWindow::storeSavedSearch() { _searchFilterManager->storeSavedSearch(); }

/**
 * Initializes the saved searches completer
 */
void MainWindow::initSavedSearchesCompleter() {
    _searchFilterManager->initSavedSearchesCompleter();
}

/**
 * Inserts the note file name as headline
 */
void MainWindow::on_actionInsert_headline_from_note_filename_triggered() {
    QOwnNotesMarkdownTextEdit *textEdit = activeNoteTextEdit();
    QTextCursor c = textEdit->textCursor();
    c.movePosition(QTextCursor::Start, QTextCursor::MoveAnchor);

    const QString fileName = currentNote.fileBaseName(true);
    const QString text = Note::createNoteHeader(fileName);
    c.insertText(text);
}

/**
 * Toggles the editor soft wrapping
 */
void MainWindow::on_actionUse_softwrap_in_note_editor_toggled(bool arg1) {
    SettingsService settings;
    settings.setValue(QStringLiteral("useSoftWrapInNoteEditor"), arg1);

    // initialize the editor soft wrapping
    initEditorSoftWrap();
}

void MainWindow::on_actionShow_status_bar_triggered(bool checked) {
    ui->statusBar->setVisible(checked);

    const QSignalBlocker blocker(ui->actionShow_status_bar);
    {
        Q_UNUSED(blocker)
        ui->actionShow_status_bar->setChecked(checked);
    }

    SettingsService settings;
    settings.setValue(QStringLiteral("showStatusBar"), checked);
}

void MainWindow::on_noteTreeWidget_currentItemChanged(QTreeWidgetItem *current,
                                                      QTreeWidgetItem *previous) {
    _noteTreeManager->on_noteTreeWidget_currentItemChanged(current, previous);
}

void MainWindow::openSelectedNotesInTab() { _noteTabManager->openSelectedNotesInTab(); }

void MainWindow::openNoteInTab(const Note &note, bool forceNewTab) {
    _noteTabManager->openNoteInTab(note, forceNewTab);
}

void MainWindow::openCurrentNoteInTab() { _noteTabManager->openCurrentNoteInTab(); }

int MainWindow::getNoteTabIndex(int noteId) const {
    return _noteTabManager->getNoteTabIndex(noteId);
}

void MainWindow::on_noteTreeWidget_customContextMenuRequested(const QPoint pos) {
    _noteTreeManager->on_noteTreeWidget_customContextMenuRequested(pos);
}

void MainWindow::openNotesContextMenu(const QPoint globalPos, bool hasNotes, bool hasFolders) {
    _noteTreeManager->openNotesContextMenu(globalPos, hasNotes, hasFolders);
}

/**
 * Renames a note file if the note was renamed in the note tree widget
 */
void MainWindow::on_noteTreeWidget_itemChanged(QTreeWidgetItem *item, int /*column*/) {
    _noteTreeManager->on_noteTreeWidget_itemChanged(item, 0);
}

void MainWindow::onCurrentSubFolderChanged() {
    if (NoteFolder::isCurrentNoteTreeEnabled()) {
        // Selecting a folder in the note tree does not change the scope of the filters.
        return;
    }

    filterNotes();

    if (isTagsEnabled()) {
        reloadTagTree();
    }
}

void MainWindow::onMultipleSubfoldersSelected() {
    filterNotes();

    if (isTagsEnabled()) {
        reloadTagTree();
    }
}

void MainWindow::clearTagFilteringColumn() { _tagManager->clearTagFilteringColumn(); }

/**
 * Returns true if notes from all note sub folders should be shown
 * @return
 */
bool MainWindow::showNotesFromAllNoteSubFolders() const {
    SettingsService settings;
    return settings
        .value(QStringLiteral("MainWindow/showNotesFromAllNoteSubFolders"),
               _showNotesFromAllNoteSubFolders)
        .toBool();
}

void MainWindow::setShowNotesFromAllNoteSubFolders(bool show) {
    _showNotesFromAllNoteSubFolders = show;
    SettingsService settings;
    settings.setValue(QStringLiteral("MainWindow/showNotesFromAllNoteSubFolders"),
                      _showNotesFromAllNoteSubFolders);
}

NoteSubFolderTree *MainWindow::noteSubFolderTree() { return ui->noteSubFolderTreeWidget; }

QOwnNotesMarkdownTextEdit *MainWindow::noteTextEdit() { return ui->noteTextEdit; }

void MainWindow::refreshNotePreview(bool force) {
    if (force) {
        _noteViewNeedsUpdate = true;
    }

    _noteViewUpdateTimer->start(1);
}

/**
 * Searches for note sub folders in the note sub folder tree widget
 */
void MainWindow::on_noteSubFolderLineEdit_textChanged(const QString &arg1) {
    if (arg1.isEmpty()) {
        // reload the note subfolder tree, so that the expand/collapse state
        // of the items gets restored
        reloadNoteSubFolderTree();
    } else {
        // block the events because we don't want the expand/collapse state
        // of the items get stored while searching
        const QSignalBlocker blocker(ui->noteSubFolderTreeWidget);
        Q_UNUSED(blocker)

        // search for the text
        Utils::Gui::searchForTextInTreeWidget(ui->noteSubFolderTreeWidget, arg1,
                                              Utils::Gui::panelFilterSearchFlags());
    }
}

/**
 * Creates a new note subfolder in the current subfolder
 */
bool MainWindow::createNewNoteSubFolder(QString folderName) {
    bool ok = true;

    if (folderName.isEmpty()) {
        folderName = QInputDialog::getText(this, tr("Create a new folder"), tr("Folder name:"),
                                           QLineEdit::Normal, QString(), &ok);
    }

    if (!ok || folderName.isEmpty() || NoteSubFolder::willFolderBeIgnored(folderName, true)) {
        return false;
    }

    NoteSubFolder noteSubFolder = NoteFolder::currentNoteFolder().getActiveNoteSubFolder();
    const QString path = noteSubFolder.fullPath() + QDir::separator() + folderName;
    QDir directory;
    const bool success = directory.mkpath(path);

    // rebuild the index of the note subfolders
    buildNotesIndex();

    if (NoteFolder::isCurrentNoteTreeEnabled()) {
        loadNoteDirectoryList();
    } else {
        // reload note subfolders
        setupNoteSubFolders();
    }

    return success;
}

/**
 * Creates a new subfolder with a name already entered
 */
void MainWindow::on_noteSubFolderLineEdit_returnPressed() {
    if (createNewNoteSubFolder(ui->noteSubFolderLineEdit->text())) {
        // clear the line edit on success
        ui->noteSubFolderLineEdit->clear();
    }
}

void MainWindow::on_actionShare_note_triggered() {
    const QSignalBlocker blocker(ui->actionShare_note);
    Q_UNUSED(blocker)
    ui->actionShare_note->setChecked(currentNote.isShared());

    if (!CloudService::isCloudSupportEnabled()) {
        return;
    }

    ShareDialog *dialog = new ShareDialog(currentNote, this);
    dialog->exec();
    CloudService::instance()->unsetShareDialog();
    delete (dialog);

    currentNote.refetch();

    // update the share button
    updateShareButton();
}

/**
 * Toggles the case of the word under the Cursor or the selected text
 */
void MainWindow::on_actionToggle_text_case_triggered() { activeNoteTextEdit()->toggleCase(); }

/**
 * Opens the Markdown Cheatsheet webpage
 */
void MainWindow::on_actionMarkdown_cheatsheet_triggered() {
    QDesktopServices::openUrl(QUrl("https://www.qownnotes.org/getting-started/markdown.html"));
}

/**
 * Strikes out the selected text
 */
void MainWindow::on_actionStrike_out_text_triggered() { applyFormatter(QStringLiteral("~~")); }

/**
 * Initializes the shortcuts for the actions
 *
 * @param setDefaultShortcut
 */
void MainWindow::initShortcuts() {
    const QList<QMenu *> menus = menuList();
    QSet<QAction *> processedActions;
    SettingsService settings;

    // we also have to clear the shortcuts directly, just removing the
    // objects didn't remove the shortcut
    for (QShortcut *menuShortcut : Utils::asConst(_menuShortcuts)) {
        menuShortcut->setKey(QKeySequence());
    }

    // remove all menu shortcuts to create new ones
    _menuShortcuts.clear();

#ifndef Q_OS_MAC
    const bool menuBarIsVisible = !ui->menuBar->isHidden();
    qDebug() << __func__ << " - 'menuBarIsVisible': " << menuBarIsVisible;
#endif

    // loop through all menus
    for (QMenu *menu : menus) {
        // loop through all actions of the menu
        const auto actions = menu->actions();
        for (QAction *action : actions) {
            // we don't need empty objects
            if (action->objectName().isEmpty()) {
                continue;
            }

            // Some actions appear in multiple menus. Process them once, so a
            // restored custom shortcut is not captured as the default shortcut.
            if (processedActions.contains(action)) {
                continue;
            }
            processedActions.insert(action);

            QString oldShortcut = action->shortcut().toString();

#ifdef Q_OS_MAC
            // #1222, replace Option key by Ctrl key on macOS to prevent
            // blocking of accent characters when writing text
            oldShortcut.replace(QStringLiteral("Alt+"), QStringLiteral("Meta+"));
#endif

            const QString &key = QStringLiteral("Shortcuts/MainWindow-") + action->objectName();
            const bool settingFound = settings.contains(key);

            // try to load a key sequence from the settings
            auto shortcut = settingFound ? shortcutFromSettings(settings.value(key).toString())
                                         : QKeySequence();

            // do we can this method the first time?
            if (!_isDefaultShortcutInitialized) {
                // set the default shortcut
                action->setData(oldShortcut);

                // An explicitly empty setting disables the default shortcut.
                if (settingFound) {
                    action->setShortcut(shortcut);
                }
            } else if (!settingFound) {
                // set to the default shortcut if no shortcut setting was found
                action->setShortcut(action->data().toString());
            } else if (shortcut.isEmpty()) {
                // disable shortcut if setting is empty
                action->setShortcut(QKeySequence());
            } else {
                // else store the new shortcut
                action->setShortcut(shortcut);
            }

#ifndef Q_OS_MAC
            // if the menu bar is not visible (like for the Unity
            // desktop) create a workaround with a QShortcut so the
            // shortcuts are still working
            // we don't do that under macOS, it causes all shortcuts
            // to not be viewed
            if (!menuBarIsVisible) {
                shortcut = action->shortcut();
                action->setShortcut(QKeySequence());

                auto *shortcutItem = new QShortcut(shortcut, this);
                connect(shortcutItem, &QShortcut::activated, action, &QAction::trigger);
                _menuShortcuts.append(shortcutItem);
            }
#endif
        }
    }

    if (!_isDefaultShortcutInitialized) {
        _isDefaultShortcutInitialized = true;
    }
}

/**
 * Shows or hides the main menu bar
 *
 * @param checked
 */
void MainWindow::on_actionShow_menu_bar_triggered(bool checked) {
    ui->menuBar->setVisible(checked);

    const QSignalBlocker blocker(ui->actionShow_menu_bar);
    {
        Q_UNUSED(blocker)
        ui->actionShow_menu_bar->setChecked(checked);
    }

    SettingsService settings;
    settings.setValue(QStringLiteral("showMenuBar"), checked);

    // show the action in the toolbar if the main menu isn't shown
    if (checked) {
        _windowToolbar->removeAction(ui->actionShow_menu_bar);
    } else {
        _windowToolbar->addAction(ui->actionShow_menu_bar);
    }

    // init the shortcuts again to create or remove the menu bar shortcut
    // workaround
    initShortcuts();
}

/**
 * Splits the current note into two notes at the current cursor position
 */
void MainWindow::on_actionSplit_note_at_cursor_position_triggered() {
    _noteOperationsManager->on_actionSplit_note_at_cursor_position_triggered();
}

/**
 * Adds a custom action as menu item and button
 */
void MainWindow::addCustomAction(const QString &identifier, const QString &menuText,
                                 const QString &buttonText, const QString &icon,
                                 bool useInNoteEditContextMenu, bool hideButtonInToolbar,
                                 bool useInNoteListContextMenu, bool useInTagListContextMenu) {
    //    ui->menuCustom_actions->show();
    QAction *action = ui->menuCustom_actions->addAction(menuText);
    action->setObjectName(QStringLiteral("customAction_") + identifier);
    action->setData(QString());

    // restore the shortcut of the custom action
    SettingsService settings;
    const QString shortcutSettingsKey =
        QStringLiteral("Shortcuts/MainWindow-customAction_") + identifier;

    // Custom actions don't have a built-in default shortcut. Remove empty
    // values that older versions could store when the shortcut page was saved.
    if (settings.contains(shortcutSettingsKey) &&
        settings.value(shortcutSettingsKey).toString().isEmpty()) {
        settings.remove(shortcutSettingsKey);
    }

    QKeySequence shortcut = shortcutFromSettings(settings.value(shortcutSettingsKey).toString());
    if (!shortcut.isEmpty()) {
        action->setShortcut(shortcut);
    }

    // try to add an icon
    if (!icon.isEmpty()) {
        QFile file(icon);
        // if no icon file was found set it as freedesktop theme icon
        QIcon i = file.exists() ? QIcon(icon) : QIcon::fromTheme(icon);
        action->setIcon(i);
    }

    // set a button text if not empty
    if (!buttonText.isEmpty()) {
        action->setIconText(buttonText);
    }

    // add a button to the custom action toolbar
    if (!hideButtonInToolbar && (!buttonText.isEmpty() || !icon.isEmpty())) {
        //        _customActionToolbar->show();
        _customActionToolbar->addAction(action);
    }

    connect(action, &QAction::triggered, this,
            [this, identifier]() { onCustomActionInvoked(identifier); });

    // add the custom action to the note text edit context menu later
    if (useInNoteEditContextMenu) {
        _noteTextEditContextMenuActions.append(action);
    }

    // add the custom action to the note list context menu later
    if (useInNoteListContextMenu) {
        _noteListContextMenuActions.append(action);
    }

    if (useInTagListContextMenu) {
        _tagListContextMenuActions.append(action);
    }
}

/**
 * Adds a label to the scripting dock widget
 */
void MainWindow::addScriptingLabel(const QString &identifier, const QString &text) {
    _scriptingDockWidget->show();
    auto *label = new QLabel(text, _scriptingDockWidget);
    // It seems that if set to true QLabel::linkActivated doesn't trigger anymore!
    label->setOpenExternalLinks(false);
    label->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::LinksAccessibleByMouse);
    label->setWordWrap(true);
    label->setObjectName(QStringLiteral("scriptingLabel-") + identifier);

    connect(label, &QLabel::linkActivated, this, [this](const QString &link) {
        // Check for internal links and open them
        if (UrlHandler::isUrlSchemeLocal(QUrl(link))) {
            openLocalUrl(link);
        } else {
            QDesktopServices::openUrl(QUrl(link));
            return;
        }
    });

    ui->scriptingScrollAreaLayout->addWidget(label);
}

/**
 * Sets the text of a label in the scripting dock widget
 */
void MainWindow::setScriptingLabelText(const QString &identifier, const QString &text) {
    auto *label = ui->scriptingScrollArea->findChild<QLabel *>(QStringLiteral("scriptingLabel-") +
                                                               identifier);
    if (label != nullptr) {
        label->setText(text);
    }
}

/**
 * Opens the donation page
 */
void MainWindow::on_actionDonate_triggered() {
    QDesktopServices::openUrl(
        QUrl(QStringLiteral("https://www.qownnotes.org/contributing/donate.html")));
}

/**
 * Jumps to "All notes" in the note subfolder and tag tree widget and triggers
 * a "Find note"
 */
void MainWindow::on_actionFind_notes_in_all_subfolders_triggered() {
    _searchFilterManager->on_actionFind_notes_in_all_subfolders_triggered();
}

/**
 * Sends an event to jump to "All notes" in the note subfolder tree widget
 */
void MainWindow::selectAllNotesInNoteSubFolderTreeWidget() const {
    QKeyEvent *event = new QKeyEvent(QEvent::KeyPress, Qt::Key_Home, Qt::NoModifier);
    QCoreApplication::postEvent(ui->noteSubFolderTreeWidget, event);
}

/**
 * Sends an event to jump to "All notes" in the tag tree widget
 */
void MainWindow::selectAllNotesInTagTreeWidget() const {
    QKeyEvent *event = new QKeyEvent(QEvent::KeyPress, Qt::Key_Home, Qt::NoModifier);
    QCoreApplication::postEvent(ui->tagTreeWidget, event);
}

void MainWindow::on_actionImport_notes_from_Evernote_triggered() {
    const QSignalBlocker blocker(noteDirectoryWatcher);
    Q_UNUSED(blocker)

    auto dialog = new EvernoteImportDialog(this);
    dialog->exec();

    if (dialog->getImportCount() > 0) {
        // reload the note folder after importing new notes
        buildNotesIndexAndLoadNoteDirectoryList(true, true);
    }

    delete (dialog);
}

/**
 * Shows a dialog to manage stored images
 */
void MainWindow::on_actionManage_stored_images_triggered() {
    delete (_storedImagesDialog);
    _storedImagesDialog = new StoredImagesDialog(this);
    _storedImagesDialog->show();
}

/**
 * Writes text to the note text edit
 *
 * @param text
 */
void MainWindow::writeToNoteTextEdit(const QString &text) {
    // Enable note editing if it is disabled
    if (!Utils::Misc::isNoteEditingAllowed()) {
        on_actionAllow_note_editing_triggered(true);
        ui->actionAllow_note_editing->setChecked(true);
    }

    QOwnNotesMarkdownTextEdit *textEdit = activeNoteTextEdit();
    textEdit->insertPlainText(text);
}

/**
 * Returns the text that is selected in the note text edit
 *
 * @return
 */
QString MainWindow::selectedNoteTextEditText() {
    QOwnNotesMarkdownTextEdit *textEdit = activeNoteTextEdit();
    QString selectedText = textEdit->textCursor().selectedText();

    // transform Unicode line endings
    // this newline character seems to be used in multi-line selections
    const QString newLine = QString::fromUtf8(QByteArray::fromHex("e280a9"));
    selectedText.replace(newLine, QStringLiteral("\n"));

    return selectedText.isNull() ? QString() : selectedText;
}

/**
 * Locks and unlocks the dock widgets
 *
 * @param arg1
 */
void MainWindow::on_actionUnlock_panels_toggled(bool arg1) {
    _layoutManager->on_actionUnlock_panels_toggled(arg1);
}

void MainWindow::handleDockWidgetLocking(QDockWidget *dockWidget) {
    _layoutManager->handleDockWidgetLocking(dockWidget);
}

/**
 * Creates a new layout with asking for its name
 */
void MainWindow::on_actionStore_as_new_layout_triggered() {
    _layoutManager->on_actionStore_as_new_layout_triggered();
}

/**
 * Creates a new layout with name
 *
 * @param name
 * @return
 */
bool MainWindow::createNewLayout(QString name) { return _layoutManager->createNewLayout(name); }

/**
 * Returns the uuid of the current layout
 *
 * @return
 */
QString MainWindow::currentLayoutUuid() { return _layoutManager->currentLayoutUuid(); }

/**
 * Sets the new current layout when the layout combo box index has changed
 */
void MainWindow::onLayoutComboBoxCurrentIndexChanged(int index) {
    _layoutManager->onLayoutComboBoxCurrentIndexChanged(index);
}

/**
 * Sets the AI backend when the AI backend combo box index has changed
 */
void MainWindow::onAiBackendComboBoxCurrentIndexChanged(int index) {
    _aiToolbarManager->onAiBackendComboBoxCurrentIndexChanged(index);
}

/**
 * Puts items into the AI backend combo box
 */
void MainWindow::generateAiBackendComboBox() { _aiToolbarManager->generateAiBackendComboBox(); }

/**
 * Puts items into the AI model main menu
 */
void MainWindow::generateAiModelMainMenu() { _aiToolbarManager->generateAiModelMainMenu(); }

void MainWindow::aiModelMainMenuSetCurrentItem() {
    _aiToolbarManager->aiModelMainMenuSetCurrentItem();
}

/**
 * Sets the AI model when the AI model combo box index has changed
 */
void MainWindow::onAiModelComboBoxCurrentIndexChanged(int index) {
    _aiToolbarManager->onAiModelComboBoxCurrentIndexChanged(index);
}

void MainWindow::onAiModelGroupChanged(QAction *action) {
    _aiToolbarManager->onAiModelGroupChanged(action);
}

/**
 * Puts items into the AI model combo box
 */
void MainWindow::generateAiModelComboBox() { _aiToolbarManager->generateAiModelComboBox(); }

/**
 * Sets a new current layout
 */
void MainWindow::setCurrentLayout(const QString &uuid) { _layoutManager->setCurrentLayout(uuid); }

/**
 * Stores the current layout
 */
void MainWindow::storeCurrentLayout() { _layoutManager->storeCurrentLayout(); }

/**
 * Restores the current layout
 */
void MainWindow::restoreCurrentLayout() { _layoutManager->restoreCurrentLayout(); }

/**
 * Handles the visibility of the note subfolder panel
 */
void MainWindow::handleNoteSubFolderVisibility() const {
    // turn the subfolder dock widget on or off according to whether the
    // subfolders are enabled or not
    bool showSubfolders = NoteFolder::isCurrentShowSubfolders();
    _noteSubFolderDockWidget->setVisible(showSubfolders && _noteSubFolderDockWidgetVisible);
}

/**
 * Returns the list of layout uuids
 * @return
 */
QStringList MainWindow::getLayoutUuidList() { return _layoutManager->getLayoutUuidList(); }

/**
 * Removes the current layout
 */
void MainWindow::on_actionRemove_current_layout_triggered() {
    _layoutManager->on_actionRemove_current_layout_triggered();
}

void MainWindow::on_actionRename_current_layout_triggered() {
    _layoutManager->on_actionRename_current_layout_triggered();
}

/**
 * Switch to the previous layout
 */
void MainWindow::on_actionSwitch_to_previous_layout_triggered() {
    _layoutManager->on_actionSwitch_to_previous_layout_triggered();
}

/**
 * Opens the layout settings page
 */
void MainWindow::on_actionManage_layouts_triggered() {
    openSettingsDialog(SettingsDialog::LayoutsPage);
}

/**
 * Shows all dock widgets
 */
void MainWindow::on_actionShow_all_panels_triggered() {
    _layoutManager->on_actionShow_all_panels_triggered();
}

void MainWindow::on_actionQuick_open_note_triggered() {
    QuickOpenNoteDialog dialog(noteHistory, currentNote.getId(), this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    // Keep the search and scope intact, even when selecting an existing editor tab.
    const QScopedValueRollback<bool> preserveFilters(_preserveNoteFilters, true);
    if (!dialog.newNoteTitle().isEmpty()) {
        _searchFilterManager->openOrCreateNote(dialog.newNoteTitle());
        return;
    }

    const Note note = Note::fetch(dialog.noteId());
    if (!note.isFetched()) {
        return;
    }

    if (note.getId() != currentNote.getId()) {
        setCurrentNote(note);
    }
    focusNoteTextEdit();
}

namespace {
class ReferenceNoteTitle : public QLabel {
   public:
    using QLabel::QLabel;

   protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        const QRect area = contentsRect();
        const auto alignment =
            QStyle::visualAlignment(layoutDirection(), Qt::AlignLeading | Qt::AlignVCenter);
        style()->drawItemText(&painter, area, int(alignment), palette(), isEnabled(),
                              fontMetrics().elidedText(text(), Qt::ElideRight, area.width()),
                              foregroundRole());
    }
};
}    // namespace

void MainWindow::initReferenceNotePane() {
    // Keep the reference outside the shared tab-page layout so switching tabs never moves it.
    _noteEditSplitter = new QSplitter(Qt::Horizontal, this);
    _noteEditSplitter->setObjectName(QStringLiteral("noteEditSplitter"));
    _noteEditSplitter->setSizePolicy(ui->noteEditTabWidget->sizePolicy());
    _noteEditSplitter->setChildrenCollapsible(false);
    _noteEditSplitter->addWidget(ui->noteEditTabWidget);
    ui->noteEditTabWidget->show();

    _referenceNotePane = new QWidget(_noteEditSplitter);
    _referenceNotePane->setObjectName(QStringLiteral("referenceNotePane"));
    auto *layout = new QVBoxLayout(_referenceNotePane);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    auto *header = new QHBoxLayout;
    header->setContentsMargins(10, 5, 6, 5);
    header->setSpacing(4);
    layout->addLayout(header);

    auto *heading = new QVBoxLayout;
    heading->setSpacing(1);
    _referenceNoteTitle = new ReferenceNoteTitle(_referenceNotePane);
    _referenceNoteTitle->setTextFormat(Qt::PlainText);
    _referenceNoteTitle->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    QFont titleFont = _referenceNoteTitle->font();
    titleFont.setWeight(QFont::DemiBold);
    _referenceNoteTitle->setFont(titleFont);
    heading->addWidget(_referenceNoteTitle);
    auto *caption = new QLabel(tr("Reference · Read-only"), _referenceNotePane);
    Utils::Gui::setMutedTextColor(caption);
    heading->addWidget(caption);
    header->addLayout(heading, 1);

    auto *changeButton = new QToolButton(_referenceNotePane);
    changeButton->setAutoRaise(true);
    changeButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    changeButton->setText(tr("Change…"));
    changeButton->setIcon(QIcon::fromTheme(
        QStringLiteral("document-open"),
        QIcon(QStringLiteral(":/icons/breeze-qownnotes/16x16/document-open.svg"))));
    changeButton->setToolTip(tr("Choose a different reference note"));
    changeButton->setAccessibleName(changeButton->toolTip());
    header->addWidget(changeButton);
    connect(changeButton, &QToolButton::clicked, this,
            &MainWindow::on_actionOpen_reference_note_triggered);

    auto *closeButton = new QToolButton(_referenceNotePane);
    closeButton->setAutoRaise(true);
    closeButton->setIcon(QIcon::fromTheme(QStringLiteral("window-close"),
                                          style()->standardIcon(QStyle::SP_TitleBarCloseButton)));
    closeButton->setToolTip(tr("Close reference note"));
    closeButton->setAccessibleName(closeButton->toolTip());
    header->addWidget(closeButton);
    connect(closeButton, &QToolButton::clicked, this, &MainWindow::closeReferenceNote);

    auto *separator = new QFrame(_referenceNotePane);
    separator->setFrameShape(QFrame::HLine);
    separator->setFrameShadow(QFrame::Sunken);
    layout->addWidget(separator);

    _referenceNoteStatus = new QLabel(_referenceNotePane);
    _referenceNoteStatus->setTextFormat(Qt::PlainText);
    _referenceNoteStatus->setAlignment(Qt::AlignCenter);
    _referenceNoteStatus->setWordWrap(true);
    _referenceNoteStatus->setMargin(16);
    layout->addWidget(_referenceNoteStatus, 1);
    _referenceNoteStatus->hide();

    _referenceNoteText = new QPlainTextEdit(_referenceNotePane);
    _referenceNoteText->setObjectName(QStringLiteral("referenceNoteTextEdit"));
    _referenceNoteText->setAccessibleName(tr("Reference note (read-only)"));
    _referenceNoteText->setFrameShape(QFrame::NoFrame);
    _referenceNoteText->setReadOnly(true);
    _referenceNoteText->document()->setDocumentMargin(10);
    Utils::Gui::enableTouchScrolling(_referenceNoteText);
    layout->addWidget(_referenceNoteText, 1);

    // Use syntax highlighting without enabling editor-only diagnostics, scripts or autocomplete.
    const SettingsService initialSettings;
    MarkdownHighlighter::HighlightingOptions options;
    options.setFlag(MarkdownHighlighter::HighlightingOption::FullyHighlightedBlockQuote,
                    initialSettings.value(QStringLiteral("fullyHighlightedBlockquotes")).toBool());
    options.setFlag(
        MarkdownHighlighter::HighlightingOption::Underline,
        initialSettings.value(QStringLiteral("MainWindow/noteTextView.underline")).toBool());
    auto *highlighter = new MarkdownSyntaxHighlighter(_referenceNoteText->document(), options);
    // Constructing a highlighter initializes the shared formats to defaults.
    ui->noteTextEdit->setStyles();
    const auto syncStyles = [this, highlighter] {
        const SettingsService settings;
        const QFont font = ui->noteTextEdit->font();
        _referenceNoteText->setFont(font);
        _referenceNoteText->setTabStopDistance(4 * QFontMetricsF(font).horizontalAdvance(' '));
        highlighter->setMultilineInlineHighlightingEnabled(
            settings.value(QStringLiteral("Editor/multilineInlineHighlighting"), true).toBool());
        highlighter->setMarkdownHighlightingEnabled(
            settings.value(QStringLiteral("markdownHighlightingEnabled"), true).toBool());
        highlighter->rehighlight();
    };
    syncStyles();
    connect(this, &MainWindow::settingsChanged, _referenceNoteText, syncStyles);
    connect(ui->noteTextEdit, &QOwnNotesMarkdownTextEdit::zoomIn, _referenceNoteText, syncStyles);
    connect(ui->noteTextEdit, &QOwnNotesMarkdownTextEdit::zoomOut, _referenceNoteText, syncStyles);

    _noteEditSplitter->addWidget(_referenceNotePane);
    _referenceNotePane->hide();
    connect(_noteIndexManager, &NoteIndexManager::noteIndexChanged, this,
            &MainWindow::refreshReferenceNote);
}

void MainWindow::on_actionOpen_reference_note_triggered() {
    QuickOpenNoteDialog dialog(noteHistory, currentNote.getId(), this,
                               QuickOpenNoteDialog::Mode::SelectReference);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    openReferenceNote(Note::fetch(dialog.noteId()));
}

void MainWindow::openReferenceNote(const Note &note) {
    if (!note.isFetched()) {
        return;
    }

    const QString path = note.fullNoteFilePath();
    if (_referenceNotePath != path) {
        _referenceNotePath = path;
        _referenceNoteText->clear();
    }
    refreshReferenceNote();
    if (_noteEditDockWidget != nullptr) {
        _noteEditDockWidget->show();
    }
    if (_referenceNotePane->isHidden()) {
        _referenceNotePane->show();
        const int width = _noteEditSplitter->width();
        _noteEditSplitter->setSizes({width * 2 / 3, width / 3});
    }
}

void MainWindow::refreshReferenceNote() {
    if (_referenceNotePath.isEmpty()) {
        return;
    }

    const Note note = Note::fetchByFileUrl(QUrl::fromLocalFile(_referenceNotePath));
    const bool available = note.isFetched() &&
                           NoteFolder::isCurrentNotePathAllowed(_referenceNotePath) &&
                           note.fileExists();
    const QString title = available && !note.getName().isEmpty()
                              ? note.getName()
                              : QFileInfo(_referenceNotePath).fileName();
    _referenceNoteTitle->setText(title);
    _referenceNoteTitle->setToolTip(
        QStringLiteral("<qt>%1<br>%2</qt>")
            .arg(title.toHtmlEscaped(), _referenceNotePath.toHtmlEscaped()));

    // Never use decrypted editor text or cached passwords in the reference pane.
    QString status;
    if (!available) {
        status = tr("This reference note is no longer available.");
    } else if (note.hasEncryptedNoteText()) {
        status = tr("Encrypted notes cannot be displayed in the reference pane.");
    }
    _referenceNoteStatus->setText(status);
    _referenceNoteStatus->setVisible(!status.isEmpty());
    _referenceNoteText->setVisible(status.isEmpty());

    const QString text = status.isEmpty() ? note.getNoteText() : QString();
    if (_referenceNoteText->toPlainText() != text) {
        auto *scrollBar = _referenceNoteText->verticalScrollBar();
        const int scrollPosition = scrollBar->value();
        _referenceNoteText->setPlainText(text);
        scrollBar->setValue(scrollPosition);
    }
}

void MainWindow::closeReferenceNote() {
    if (_referenceNotePath.isEmpty()) {
        return;
    }

    const bool hadFocus = _referenceNotePane->isAncestorOf(QApplication::focusWidget());
    _referenceNotePane->hide();
    _referenceNotePath.clear();
    _referenceNoteTitle->clear();
    _referenceNoteTitle->setToolTip(QString());
    _referenceNoteText->clear();
    if (hadFocus) {
        activeNoteTextEdit()->setFocus();
    }
}

static void loadAllActions(QMenu *menu, QVector<QPair<QString, QAction *>> &outActions) {
    if (!menu) {
        return;
    }

    const auto menuActions = menu->actions();
    QVector<QPair<QString, QAction *>> actions;
    actions.reserve(menuActions.size());

    for (auto action : menuActions) {
        if (auto submenu = action->menu()) {
            loadAllActions(submenu, outActions);
        } else {
            if (!action->text().isEmpty() && !action->objectName().isEmpty() &&
                action->isVisible() &&
                action->objectName() != QStringLiteral("actionFind_action")) {
                outActions.append({menu->title(), action});
            }
        }
    }
}

/**
 * Opens the find action dialog
 */
void MainWindow::on_actionFind_action_triggered() {
#if 0
    if (_actionDialog == nullptr) {
        _actionDialog = new ActionDialog(ui->menuBar, this);
    } else {
        _actionDialog->refreshUi();
    }

    _actionDialog->show();
    _actionDialog->activateWindow();
    _actionDialog->raise();
#endif
    auto menuBar = this->menuBar();
    const auto menus = menuBar->actions();

    QVector<QPair<QString, QAction *>> actions;
    for (auto subMenu : menus) {
        if (auto menu = subMenu->menu()) {
            loadAllActions(menu, actions);
        }
    }

    if (_commandBar != nullptr) {
        delete _commandBar;
    }

    // We need to instantiate the class every time, otherwise no and then it's not drawn correctly
    _commandBar = new CommandBar(this);

    _commandBar->updateBar(actions);
    _commandBar->setFocus();

    // Keep in mind this call is not synchronous anymore for some reason, so we can't delete the
    // instance
    _commandBar->exec();

    //    QPointer<CommandBar> commandBar = new CommandBar(this);
    //
    //    commandBar->updateBar(actions);
    //    commandBar->setFocus();
    //    QAction *action = commandBar->exec();
    //
    //    delete commandBar;
    //
    //    qDebug() << __func__ << " - 'action': " << action;
}

/**
 * Opens the find action dialog
 */
void MainWindow::on_actionRedo_action_triggered() {
    qDebug() << __func__ << "actionRedo_action: " << ui->actionRedo_action->text();

    // Retrigger the last triggered action if it exists
    if (_lastTriggeredAction != nullptr) {
        qDebug() << "Retriggering action:" << _lastTriggeredAction->objectName()
                 << _lastTriggeredAction->text();
        _lastTriggeredAction->trigger();
    } else {
        qDebug() << "No action to redo";
    }
}

/**
 * Opens the table dialog
 */
void MainWindow::on_actionInsert_table_triggered() {
    auto *dialog = new TableDialog(this);
    dialog->exec();
    delete (dialog);
}

void MainWindow::on_actionInsert_block_quote_triggered() {
    activeNoteTextEdit()->insertBlockQuote();
}

void MainWindow::on_actionInsert_footnote_triggered() { activeNoteTextEdit()->insertFootnote(); }

/**
 * Searches for the selected text on the web
 */
void MainWindow::on_actionSearch_text_on_the_web_triggered() {
    auto *textEdit = activeNoteTextEdit();
    QString selectedText = textEdit->textCursor().selectedText().trimmed();

    if (selectedText.isEmpty()) {
        return;
    }

    // handling the case in which the saved engine id
    // has been removed

    SettingsService settings;
    typedef Utils::Misc::SearchEngine SearchEngine;
    int selectedSearchEngineId =
        settings.value(QStringLiteral("SearchEngineId"), Utils::Misc::getDefaultSearchEngineId())
            .toInt();
    QHash<int, SearchEngine> SearchEngines = Utils::Misc::getSearchEnginesHashMap();
    SearchEngine selectedEngine = SearchEngines.value(selectedSearchEngineId);
    QString searchEngineUrl = selectedEngine.searchUrl;
    QUrl url(searchEngineUrl + QUrl::toPercentEncoding(selectedText));
    QDesktopServices::openUrl(url);
}

/**
 * Updates the line number label and the selected navigation item, if required
 */
void MainWindow::noteEditCursorPositionChanged() {
    _navigationManager->noteEditCursorPositionChanged();
}

void MainWindow::noteEditTextChanged() { _navigationManager->noteEditTextChanged(); }

/**
 * Deletes the current line in the active note text edit
 */
void MainWindow::on_actionDelete_line_triggered() {
    QOwnNotesMarkdownTextEdit *textEdit = activeNoteTextEdit();

    // if the note text edit doesn't have the focus delegate the default
    // shortcut to the widget with the focus
    if (!textEdit->hasFocus()) {
        QKeyEvent *event = new QKeyEvent(QEvent::KeyPress, Qt::Key_Backspace, Qt::AltModifier);

        // we need a special fallback for QLineEdit because it seems to ignore
        // our event
        if (dynamic_cast<QLineEdit *>(QApplication::focusWidget()) != nullptr) {
            auto *lineEdit = dynamic_cast<QLineEdit *>(QApplication::focusWidget());
            lineEdit->clear();
        } else {
            QApplication::postEvent(QApplication::focusWidget(), event);
        }

        return;
    }

    QTextCursor cursor = textEdit->textCursor();
    cursor.select(QTextCursor::BlockUnderCursor);
    QString selectedText = cursor.selectedText();

    if (selectedText.isEmpty()) {
        cursor.deletePreviousChar();
    } else {
        // remove the text in the current line
        cursor.removeSelectedText();
    }

    cursor.movePosition(QTextCursor::NextBlock);
    textEdit->setTextCursor(cursor);
}

/**
 * Deletes the current word in the active note text edit
 */
void MainWindow::on_actionDelete_word_triggered() {
    QOwnNotesMarkdownTextEdit *textEdit = activeNoteTextEdit();

    // if the note text edit doesn't have the focus delegate the default
    // shortcut to the widget with the focus
    if (!textEdit->hasFocus()) {
        QKeyEvent *event = new QKeyEvent(QEvent::KeyPress, Qt::Key_Backspace, Qt::ControlModifier);

        // we need a special fallback for QLineEdit because it seems to ignore
        // our event
        if (dynamic_cast<QLineEdit *>(QApplication::focusWidget()) != nullptr) {
            auto *lineEdit = dynamic_cast<QLineEdit *>(QApplication::focusWidget());
            lineEdit->cursorWordBackward(true);
            lineEdit->del();
        } else {
            QApplication::postEvent(QApplication::focusWidget(), event);
        }

        return;
    }

    QTextCursor cursor = textEdit->textCursor();

    if (cursor.selectedText().isEmpty()) {
        cursor.movePosition(QTextCursor::PreviousWord, QTextCursor::KeepAnchor);
    }

    cursor.removeSelectedText();
}

/**
 * Opens the current note in a dialog
 */
void MainWindow::on_actionView_note_in_new_window_triggered() {
    auto *dialog = new NoteDialog(this);
    dialog->setNote(currentNote);
    dialog->show();
}

/**
 * Manually stores updated notes to disk
 */
void MainWindow::on_actionSave_modified_notes_triggered() {
    // store updated notes to disk
    storeUpdatedNotesToDisk();
}

/**
 * Sets ascending note sort order
 */
void MainWindow::on_actionAscending_triggered() {
    SettingsService settings;
    settings.setValue(QStringLiteral("notesPanelOrder"), ORDER_ASCENDING);
    ui->noteTreeWidget->sortItems(0, Utils::Gui::toQtOrder(ORDER_ASCENDING));
}

/**
 * Sets descending note sort order
 */
void MainWindow::on_actionDescending_triggered() {
    SettingsService settings;
    settings.setValue(QStringLiteral("notesPanelOrder"), ORDER_DESCENDING);
    ui->noteTreeWidget->sortItems(0, Utils::Gui::toQtOrder(ORDER_DESCENDING));
}

/**
 * Updates the visibility of the note sort order selector
 */
void MainWindow::updateNoteSortOrderSelectorVisibility(bool visible) {
    ui->actionAscending->setVisible(visible);
    ui->actionDescending->setVisible(visible);
    //    ui->sortOrderSeparator->setVisible(visible);
}

/**
 * Commits changes from the current note folder to git
 */
void MainWindow::gitCommitCurrentNoteFolder() { Utils::Git::commitCurrentNoteFolder(); }

/**
 * Shows a git log of the current note
 */
void MainWindow::on_actionShow_note_git_versions_triggered() {
    if (!Utils::Git::isCurrentNoteFolderUseGit()) {
        QMessageBox msgBox(QMessageBox::Information, QStringLiteral("Git support"),
                           tr("Git support is not enabled for the current note folder, "
                              "do you want to enable it in the settings?"),
                           QMessageBox::NoButton, this);
        QPushButton *settingsButton =
            msgBox.addButton(tr("Open &settings"), QMessageBox::AcceptRole);
        msgBox.addButton(tr("&Cancel"), QMessageBox::RejectRole);
        msgBox.setDefaultButton(settingsButton);
        msgBox.exec();

        if (msgBox.clickedButton() == settingsButton) {
            openSettingsDialog(SettingsDialog::NoteFolderPage);
        } else {
            // User doesn't want to enable git support
            return;
        }

        if (!Utils::Git::isCurrentNoteFolderUseGit()) {
            return;
        }
    }

#ifdef USE_LIBGIT2
    // Providing a QJSEngine instance to the Utils::Git::getNoteVersions is important, otherwise
    // the returned versions will not be usable
    QJSEngine engine;

    // Limit the number of versions to load, because loading all versions
    // can take a long time and use a lot of memory
    const int limit = 100;

    // Copy the note, because the current note could change while events are processed
    const Note note = currentNote;
    // Use the same editor snapshot (including unsaved edits) in the preview and in the diffs.
    const auto *editor = activeNoteTextEdit();
    const QString currentNoteText = editor->toPlainText();
    const bool currentNoteTextIsDecrypted = editor == ui->encryptedNoteTextEdit;

    // Show the dialog right away with a loading overlay, closing it cancels the gathering
    auto *dialog = new VersionDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->setWindowTitle(
        tr("Latest %n git versions of note: %1", "", limit).arg(note.getFileName()));
    dialog->showLoadingOverlay(
        tr("Loading note versions…"),
        tr("Latest %n note versions are currently gathered from your local git repository", "",
           limit));
    dialog->open();

    QPointer<VersionDialog> dialogPointer = dialog;
    auto isDialogOpen = [dialogPointer]() { return dialogPointer && dialogPointer->isVisible(); };
    QElapsedTimer eventTimer;
    eventTimer.start();

    auto versions = Utils::Git::getNoteVersions(
        engine, note, currentNoteText, currentNoteTextIsDecrypted, limit,
        [&dialogPointer, &isDialogOpen, &eventTimer, limit](int count) {
            if (!isDialogOpen()) {
                return false;
            }

            // Keep the dialog responsive, so the progress is shown and loading can be canceled
            if (eventTimer.elapsed() > 30) {
                dialogPointer->setLoadingCountProgress(
                    count, limit, tr("%1 of up to %2 versions found").arg(count).arg(limit));
                QCoreApplication::processEvents();
                eventTimer.restart();
            }

            return isDialogOpen();
        });

    // The user canceled the loading
    if (!isDialogOpen()) {
        return;
    }

    // Init the iterator for checking if there are versions
    QJSValueIterator versionsCheckIterator(versions);

    // QJSValueIterator may report hasNext as true even if there are no valid items,
    // so we check for at least one valid version with a humanReadableTimestamp property.
    bool hasValidVersion = false;
    while (versionsCheckIterator.hasNext()) {
        versionsCheckIterator.next();
        QJSValue property =
            versionsCheckIterator.value().property(QStringLiteral("humanReadableTimestamp"));
        if (!property.isUndefined() && !property.toString().isEmpty()) {
            hasValidVersion = true;
            break;
        }
    }

    if (!hasValidVersion) {
        dialog->close();
        Utils::Gui::information(this, tr("No versions available"),
                                tr("No versions are available for this note."),
                                QStringLiteral("git-no-versions"));
        return;
    }

    dialog->setGitVersions(versions, note, currentNoteText);
    dialog->hideLoadingOverlay();
#else
    QString relativeFilePath = currentNote.relativeNoteFilePath();
    Utils::Git::showLog(relativeFilePath);
#endif
}

void MainWindow::on_actionShow_note_git_versions_external_triggered() {
    QString relativeFilePath = currentNote.relativeNoteFilePath();
    Utils::Git::showLog(relativeFilePath);
}

/**
 * Stores the note tag tree expand state when an tree widget item was collapsed
 */
void MainWindow::on_tagTreeWidget_itemCollapsed(QTreeWidgetItem *item) {
    _tagManager->on_tagTreeWidget_itemCollapsed(item);
}

/**
 * Stores the note tag tree expand state when an tree widget item was expanded
 */
void MainWindow::on_tagTreeWidget_itemExpanded(QTreeWidgetItem *item) {
    _tagManager->on_tagTreeWidget_itemExpanded(item);
}

/**
 * Stores the note tag tree expand state
 */
void MainWindow::storeTagTreeWidgetExpandState() const {
    _tagManager->storeTagTreeWidgetExpandState();
}

/**
 * Opens the script repository
 */
void MainWindow::on_actionScript_repository_triggered() {
    openSettingsDialog(SettingsDialog::ScriptingPage, true);
}

/**
 * Opens the script settings
 */
void MainWindow::on_actionScript_settings_triggered() {
    openSettingsDialog(SettingsDialog::ScriptingPage);
}

void MainWindow::updatePanelsSortOrder() {
    updateNoteSortActions();
    loadNoteDirectoryList();
    reloadNoteSubFolderTree();
}

void MainWindow::updateNoteSortActions() {
    SettingsService settings;
    int sort = settings.value(QStringLiteral("notesPanelSort"), SORT_BY_LAST_CHANGE).toInt();
    ui->actionAlphabetical->setChecked(sort == SORT_ALPHABETICAL);
    ui->actionBy_date->setChecked(sort == SORT_BY_LAST_CHANGE);

    updateNoteSortOrderSelectorVisibility(sort == SORT_ALPHABETICAL);

    int order = settings.value(QStringLiteral("notesPanelOrder")).toInt();
    ui->actionAscending->setChecked(order == ORDER_ASCENDING);
    ui->actionDescending->setChecked(order == ORDER_DESCENDING);
}

/**
 * Inserts a file as attachment
 */
void MainWindow::on_actionInsert_attachment_triggered() {
    auto *dialog = new AttachmentDialog(this);
    dialog->exec();

    if (dialog->result() == QDialog::Accepted) {
        insertAttachment(dialog->getFile(), dialog->getTitle());
    }

    delete (dialog);
}

/**
 * Turns note editing on or off
 *
 * @param checked
 */
void MainWindow::on_actionAllow_note_editing_triggered(bool checked) {
    SettingsService settings;
    settings.setValue(QStringLiteral("allowNoteEditing"), checked);

    updateNoteTextEditReadOnly();
    setMenuEnabled(ui->menuEncryption, checked);

    // Only show/hide the read-only status bar button when read-only mode is enabled
    if (Utils::Misc::isReadOnlyModeEnabled()) {
        _readOnlyButton->setHidden(checked);
    }

    ui->actionAllow_note_editing->setText(checked ? tr("Disallow all note editing")
                                                  : tr("Allow all note editing"));
}

void MainWindow::allowNoteEditing() {
    if (!ui->actionAllow_note_editing->isChecked()) {
        ui->actionAllow_note_editing->trigger();
    }
}

/**
 * Checks if read-only mode is enabled and allows to get out of it
 */
bool MainWindow::doNoteEditingCheck() {
    if (Utils::Misc::isNoteEditingAllowed()) {
        return true;
    }

    if (Utils::Gui::questionNoSkipOverride(this, tr("Note editing disabled"),
                                           tr("Note editing is currently disabled, do you "
                                              "want to allow it again?"),
                                           QStringLiteral("readonly-mode-allow")) ==
        QMessageBox::Yes) {
        allowNoteEditing();

        return true;
    }

    return false;
}

void MainWindow::disallowNoteEditing() {
    if (ui->actionAllow_note_editing->isChecked()) {
        ui->actionAllow_note_editing->trigger();
    }
}

/**
 * Enables or disables a menu and all its actions
 *
 * @param menu
 * @param enabled
 */
void MainWindow::setMenuEnabled(QMenu *menu, bool enabled) {
    menu->setEnabled(enabled);

    // loop through all actions of the menu
    const auto actions = menu->actions();
    for (QAction *action : actions) {
        action->setEnabled(enabled);
    }
}

void MainWindow::on_actionCheck_for_script_updates_triggered() {
    ScriptRepositoryDialog::checkForScriptUpdates(this);
}

/**
 * This method checks if scripts need to be updated and open a dialog to ask if
 * the user wants to update them (if the dialog wasn't disabled)
 */
void MainWindow::automaticScriptUpdateCheck() {
    // Sqlite isn't available in a separate thread, so we need to fetch the scripts before that
    auto scripts = Script::fetchAll();

    // We don't need to check for updates if there are no scripts
    if (scripts.isEmpty()) {
        return;
    }

    _scriptUpdateFound = false;
    auto *dialog = new ScriptRepositoryDialog(this, true);

    // Show a message once if no script update were found
    // We need to do that in a slot, because you can't use a timer in a separate thread
    QObject::connect(dialog, &ScriptRepositoryDialog::noUpdateFound, this, [this, dialog]() {
        showStatusBarMessage(tr("No script updates were found"), QStringLiteral("🔧"), 3000);
        delete (dialog);
    });

    // Show a dialog once if a script update was found
    QObject::connect(dialog, &ScriptRepositoryDialog::updateFound, this, [this, dialog]() {
        // We only want to run this once
        if (_scriptUpdateFound) {
            return;
        }

        _scriptUpdateFound = true;
        showStatusBarMessage(tr("A script update was found!"), QStringLiteral("🔧"), 4000);
        delete (dialog);

        SettingsService settings;
        if (settings.value(QStringLiteral("automaticScriptUpdates")).toBool()) {
            const int updateCount = ScriptRepositoryDialog::updateAllScriptUpdates(this);
            if (updateCount > 0) {
                showStatusBarMessage(tr("%n script update(s) were installed", "", updateCount),
                                     QStringLiteral("🔧"), 4000);
            }
            return;
        }

        if (Utils::Gui::question(this, tr("Script updates"),
                                 tr("Updates to your scripts were found in the script "
                                    "repository! Do you want to update them?"),
                                 "auto-script-update") == QMessageBox::Yes) {
            on_actionCheck_for_script_updates_triggered();
        }
    });

    // Search for script updates in the background after the "updateFound" signal was connected
    // We must not do a `delete (dialog)` in the new thread, that was causing a crash on some
    // systems, see https://github.com/pbek/QOwnNotes/issues/2937
    QFuture<void> future = QtConcurrent::run([this, dialog, scripts]() {
        qDebug() << "start searchForUpdates";
        dialog->searchForUpdatesForScripts(scripts);
        qDebug() << "done searchForUpdates";

        if (_scriptUpdateFound) {
            _scriptUpdateFound = false;
        }
    });
}

void MainWindow::updateJumpToActionsAvailability() {
    ui->actionJump_to_note_list_panel->setEnabled(ui->notesListFrame->isVisible());
    ui->actionJump_to_note_subfolder_panel->setEnabled(ui->noteSubFolderFrame->isVisible());
    ui->actionJump_to_tags_panel->setEnabled(ui->tagFrame->isVisible());

    ui->actionMove_up_in_subfolder_list->setEnabled(ui->noteSubFolderFrame->isVisible());
    ui->actionMove_down_in_subfolder_list->setEnabled(ui->noteSubFolderFrame->isVisible());
    ui->actionMove_up_in_tag_list->setEnabled(ui->tagFrame->isVisible());
    ui->actionMove_down_in_tag_list->setEnabled(ui->tagFrame->isVisible());
}

void MainWindow::on_actionShow_local_trash_triggered() {
    auto *dialog = new LocalTrashDialog(this);
    dialog->exec();
}

void MainWindow::on_actionJump_to_note_text_edit_triggered() {
    if (!_noteEditIsCentralWidget && _noteEditDockWidget != nullptr) {
        _noteEditDockWidget->show();
    }

    activeNoteTextEdit()->setFocus();
}

/**
 * Double-clicking a tag assigns the tag to the current note
 */
void MainWindow::on_tagTreeWidget_itemDoubleClicked(QTreeWidgetItem *item, int column) {
    _tagManager->on_tagTreeWidget_itemDoubleClicked(item, column);
}

/**
 * Double-clicking a note calls a hook
 */
void MainWindow::on_noteTreeWidget_itemDoubleClicked(QTreeWidgetItem *item, int column) {
    _noteTreeManager->on_noteTreeWidget_itemDoubleClicked(item, column);
}

/**
 * Reloads the current note (and selected notes) tags if there were selected
 * multiple notes
 */
void MainWindow::on_noteTreeWidget_itemSelectionChanged() {
    _noteTreeManager->on_noteTreeWidget_itemSelectionChanged();
}

/**
 * Shows a dialog to delete stored attachments
 */
void MainWindow::on_actionManage_stored_attachments_triggered() {
    delete (_storedAttachmentsDialog);
    _storedAttachmentsDialog = new StoredAttachmentsDialog(this);
    _storedAttachmentsDialog->show();
}

void MainWindow::on_noteOperationsButton_clicked() {
    _noteTreeManager->on_noteOperationsButton_clicked();
}

/**
 * Returns the text of the log widget
 */
QString MainWindow::getLogText() { return _logWidget->getLogText(); }

/**
 * Enables all logging and shows the log panel
 */
void MainWindow::turnOnDebugLogging() {
    SettingsService settings;
    settings.setValue(QStringLiteral("LogWidget/debugLog"), true);
    settings.setValue(QStringLiteral("LogWidget/infoLog"), true);
    settings.setValue(QStringLiteral("LogWidget/warningLog"), true);
    settings.setValue(QStringLiteral("LogWidget/criticalLog"), true);
    settings.setValue(QStringLiteral("LogWidget/fatalLog"), true);
    settings.setValue(QStringLiteral("LogWidget/statusLog"), true);
    settings.setValue(QStringLiteral("LogWidget/scriptingLog"), true);

    _logDockWidget->show();
}

void MainWindow::on_actionImport_notes_from_text_files_triggered() {
    FileDialog dialog(QStringLiteral("ImportTextFiles"));
    dialog.setFileMode(QFileDialog::ExistingFiles);
    dialog.setAcceptMode(QFileDialog::AcceptOpen);
    dialog.setWindowTitle(tr("Select text files to import"));
    int ret = dialog.exec();

    if (ret != QDialog::Accepted) {
        return;
    }

    QStringList fileNames = dialog.selectedFiles();
    const int fileCount = fileNames.size();

    if (fileCount == 0) {
        return;
    }

    QProgressDialog progressDialog(QString(), tr("Cancel"), 0, fileCount, this);
    progressDialog.setWindowModality(Qt::WindowModal);

    const QSignalBlocker blocker(noteDirectoryWatcher);
    Q_UNUSED(blocker)

    for (int i = 0; i < fileCount; i++) {
        if (progressDialog.wasCanceled()) {
            break;
        }

        const QString &fileName = fileNames.at(i);

        QFile file(fileName);
        QFileInfo fileInfo(file);
        progressDialog.setLabelText(tr("Importing: %1").arg(fileInfo.fileName()));

        if (!file.open(QFile::ReadOnly | QFile::Text)) {
            qWarning() << "Failed to open file:" << file.fileName();
            continue;
        }

        QTextStream ts(&file);
        QString text = ts.readAll().trimmed();

        QRegularExpressionMatch match =
            QRegularExpression(QStringLiteral(R"(^.+\n=+)"), QRegularExpression::MultilineOption)
                .match(text);

        CreateNewNoteOptions options = CreateNewNoteOption::None;

        // add a headline if none was found
        if (!match.hasMatch()) {
            options = CreateNewNoteOption::UseNameAsHeadline;
        }

        options |= CreateNewNoteOption::DisableLoadNoteDirectoryList;

        createNewNote(fileInfo.baseName(), text, options);
        progressDialog.setValue(i);
    }

    progressDialog.setValue(fileCount);
    loadNoteDirectoryList();
}

/**
 * Opens the Telegram group
 */
void MainWindow::on_actionTelegram_triggered() {
    QDesktopServices::openUrl(QUrl(QStringLiteral("https://t.me/QOwnNotes")));
}

/**
 * Copies the headline of the current note
 */
void MainWindow::on_actionCopy_headline_triggered() {
    QString noteText = currentNote.getNoteText();

    // try regular headlines
    QRegularExpressionMatch match =
        QRegularExpression(QStringLiteral(R"(^(.+)\n=+)"), QRegularExpression::MultilineOption)
            .match(noteText);

    QString headline;
    if (match.hasMatch()) {
        headline = match.captured(1);
    } else {
        // try alternative headlines
        match =
            QRegularExpression(QStringLiteral(R"(^#+ (.+)$)"), QRegularExpression::MultilineOption)
                .match(noteText);

        if (match.hasMatch()) {
            headline = match.captured(1);
        }
    }

    if (!headline.isEmpty()) {
        QClipboard *clipboard = QApplication::clipboard();
        clipboard->setText(headline);
        showStatusBarMessage(tr("Note headline '%1' was copied to the clipboard").arg(headline),
                             QStringLiteral("📋"), 3000);
    }
}

void MainWindow::on_action_FormatTable_triggered() {
    QOwnNotesMarkdownTextEdit *textEdit = activeNoteTextEdit();
    Utils::Gui::autoFormatTableAtCursor(textEdit);
}

/**
 * Centers and resized the main window
 */
void MainWindow::centerAndResize() {
    // get the dimension available on this screen
    QSize availableSize = QGuiApplication::primaryScreen()->availableGeometry().size();
    int width = availableSize.width();
    int height = availableSize.height();
    qDebug() << "Available dimensions " << width << "x" << height;
    width *= 0.9;     // 90% of the screen size
    height *= 0.9;    // 90% of the screen size
    qDebug() << "Computed dimensions " << width << "x" << height;
    QSize newSize(width, height);

    setGeometry(QStyle::alignedRect(Qt::LeftToRight, Qt::AlignCenter, newSize,
                                    QGuiApplication::primaryScreen()->availableGeometry()));
}

/**
 * Filters navigation entries in the navigation tree widget
 */
void MainWindow::on_navigationLineEdit_textChanged(const QString &arg1) {
    _navigationManager->on_navigationLineEdit_textChanged(arg1);
}

const Note &MainWindow::getCurrentNote() { return currentNote; }

void MainWindow::on_actionJump_to_note_list_panel_triggered() { ui->noteTreeWidget->setFocus(); }

void MainWindow::on_actionJump_to_tags_panel_triggered() { ui->tagTreeWidget->setFocus(); }

void MainWindow::on_actionJump_to_note_subfolder_panel_triggered() {
    ui->noteSubFolderTreeWidget->setFocus();
}

void MainWindow::on_actionActivate_context_menu_triggered() { activateContextMenu(); }

void MainWindow::on_actionImport_bookmarks_from_server_triggered() {
    if (!CloudService::hasCloudSettings()) {
        return;
    }

    // Show the dialog right away with a loading overlay, closing it cancels the request
    auto *dialog = new ServerBookmarksImportDialog(this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->showLoadingOverlay(tr("Loading bookmarks…"),
                               tr("Bookmarks are currently loaded from your Nextcloud server"));
    dialog->open();

    CloudService *cloud = CloudService::instance();
    cloud->fetchBookmarks(dialog);
}

void MainWindow::on_actionElementMatrix_triggered() {
    QDesktopServices::openUrl(
        QUrl(QStringLiteral("https://app.element.io/#/room/"
                            "#qownnotes:matrix.org")));
}

void MainWindow::on_actionToggle_fullscreen_triggered() {
    _distractionFreeManager->on_actionToggle_fullscreen_triggered();
}

void MainWindow::disableFullScreenMode() { _distractionFreeManager->disableFullScreenMode(); }

void MainWindow::on_actionTypewriter_mode_toggled(bool arg1) {
    SettingsService settings;
    settings.setValue(QStringLiteral("Editor/centerCursor"), arg1);
    ui->noteTextEdit->updateSettings();
    ui->encryptedNoteTextEdit->updateSettings();

    if (arg1) {
        // center the cursor immediately if typewriter mode is turned on
        activeNoteTextEdit()->centerTheCursor();
    }
}

void MainWindow::on_actionCheck_spelling_toggled(bool checked) {
    _spellCheckManager->on_actionCheck_spelling_toggled(checked);
}

void MainWindow::loadDictionaryNames() { _spellCheckManager->loadDictionaryNames(); }

void MainWindow::onLanguageChanged(QAction *action) {
    _spellCheckManager->onLanguageChanged(action);
}

void MainWindow::loadSpellingBackends() { _spellCheckManager->loadSpellingBackends(); }

void MainWindow::onSpellBackendChanged(QAction *action) {
    _spellCheckManager->onSpellBackendChanged(action);
}

void MainWindow::on_actionManage_dictionaries_triggered() {
    _spellCheckManager->on_actionManage_dictionaries_triggered();
}

#ifdef LANGUAGETOOL_ENABLED
void MainWindow::on_actionCheck_grammar_with_LanguageTool_toggled(bool checked) {
    SettingsService settings;
    settings.setValue(QStringLiteral("languageToolEnabled"), checked);

    if (ui->noteTextEdit) {
        ui->noteTextEdit->updateSettings();
    }

    if (ui->encryptedNoteTextEdit) {
        ui->encryptedNoteTextEdit->updateSettings();
    }

    Q_EMIT settingsChanged();
}
#endif

#ifdef HARPER_ENABLED
void MainWindow::on_actionCheck_grammar_with_Harper_toggled(bool checked) {
    SettingsService settings;
    settings.setValue(QStringLiteral("harperEnabled"), checked);

    if (ui->noteTextEdit) {
        ui->noteTextEdit->updateSettings();
    }

    if (ui->encryptedNoteTextEdit) {
        ui->encryptedNoteTextEdit->updateSettings();
    }

    Q_EMIT settingsChanged();
}
#endif

void MainWindow::on_actionEditorWidthCustom_triggered() {
    _distractionFreeManager->on_actionEditorWidthCustom_triggered();
}

void MainWindow::on_actionShow_Hide_application_triggered() {
    _systemTrayManager->on_actionShow_Hide_application_triggered();
}

void MainWindow::on_noteEditTabWidget_currentChanged(int index) {
    if (_noteLinkPreview != nullptr) {
        _noteLinkPreview->cancel();
    }
    _noteTabManager->on_noteEditTabWidget_currentChanged(index);
}

void MainWindow::on_noteEditTabWidget_tabCloseRequested(int index) {
    _noteTabManager->on_noteEditTabWidget_tabCloseRequested(index);
}

void MainWindow::on_actionPrevious_note_tab_triggered() {
    _noteTabManager->on_actionPrevious_note_tab_triggered();
}

void MainWindow::on_actionNext_note_tab_triggered() {
    _noteTabManager->on_actionNext_note_tab_triggered();
}

void MainWindow::on_actionClose_current_note_tab_triggered() {
    _noteTabManager->on_actionClose_current_note_tab_triggered();
}

void MainWindow::on_actionNew_note_in_new_tab_triggered() {
    _noteTabManager->on_actionNew_note_in_new_tab_triggered();
}

/**
 * Close a note tab on a specific index.
 * @param index The index of the tab to close.
 */
bool MainWindow::removeNoteTab(int index) const { return _noteTabManager->removeNoteTab(index); }

/**
 * Returns a list of note ids that are opened in tabs
 */
QList<int> MainWindow::getNoteTabNoteIdList() const {
    return _noteTabManager->getNoteTabNoteIdList();
}

void MainWindow::on_noteEditTabWidget_tabBarDoubleClicked(int index) {
    _noteTabManager->on_noteEditTabWidget_tabBarDoubleClicked(index);
}

void MainWindow::on_actionToggle_note_stickiness_of_current_tab_triggered() {
    _noteTabManager->on_actionToggle_note_stickiness_of_current_tab_triggered();
}

/**
 * If the tab of current note was clicked now the subfolder of the note is
 * activated if that is needed to show the note in the note list
 */
void MainWindow::on_noteEditTabWidget_tabBarClicked(int index) {
    _noteTabManager->on_noteEditTabWidget_tabBarClicked(index);
}

/**
 * Note tab context menu
 */
void MainWindow::showNoteEditTabWidgetContextMenu(const QPoint &point) {
    _noteTabManager->showNoteEditTabWidgetContextMenu(point);
}

void MainWindow::on_actionJump_to_navigation_panel_triggered() {
    _navigationManager->on_actionJump_to_navigation_panel_triggered();
}

/**
 * Imports a DataUrl as file into QOwnNotes and inserts it into the current note
 * This currently only supports images
 * @param dataUrl
 * @return
 */
bool MainWindow::insertDataUrlAsFileIntoCurrentNote(const QString &dataUrl) {
    QString markdownCode = currentNote.importMediaFromDataUrl(dataUrl);

    if (markdownCode.isEmpty()) {
        return false;
    }

    insertNoteText(markdownCode);

    return true;
}

void MainWindow::on_actionImport_notes_from_Joplin_triggered() {
    const QSignalBlocker blocker(noteDirectoryWatcher);
    Q_UNUSED(blocker)

    auto dialog = new JoplinImportDialog(this);
    dialog->exec();

    if (dialog->getImportCount() > 0) {
        // reload the note folder after importing new notes
        buildNotesIndexAndLoadNoteDirectoryList(true, true);
    }

    delete (dialog);
}

QAction *MainWindow::reloadNoteFolderAction() { return ui->action_Reload_note_folder; }

QAction *MainWindow::newNoteAction() { return ui->action_New_note; }

QAction *MainWindow::insertTextLinkAction() { return ui->actionInsert_text_link; }

QAction *MainWindow::insertNoteLinkAction() { return ui->actionInsert_note_link; }

QAction *MainWindow::searchTextOnWebAction() { return ui->actionSearch_text_on_the_web; }

QAction *MainWindow::pasteImageAction() { return ui->actionPaste_image; }

QAction *MainWindow::autocompleteAction() { return ui->actionAutocomplete; }

QAction *MainWindow::splitNoteAtPosAction() { return ui->actionSplit_note_at_cursor_position; }

QAction *MainWindow::selectEnclosedTextAction() { return ui->actionSelect_enclosed_text; }

QAction *MainWindow::findNoteAction() { return ui->action_Find_note; }

QAction *MainWindow::toggleCheckboxesAction() { return ui->actionToggle_checkboxes; }
QAction *MainWindow::createOrderedListAction() { return ui->actionCreate_ordered_list; }
QAction *MainWindow::createAlphabeticalListAction() { return ui->actionCreate_alphabetical_list; }
QAction *MainWindow::createUnorderedListAction() { return ui->actionCreate_unordered_list; }
QAction *MainWindow::createCheckboxListAction() { return ui->actionCreate_checkbox_list; }
QAction *MainWindow::clearListFormattingAction() { return ui->actionClear_list_formatting; }
QAction *MainWindow::orderCheckboxesAction() { return ui->actionOrder_checkboxes; }
QAction *MainWindow::increaseHeadingDepthAction() { return ui->actionIncrease_heading_depth; }
QAction *MainWindow::decreaseHeadingDepthAction() { return ui->actionDecrease_heading_depth; }
QAction *MainWindow::copyCodeBlockAction() { return ui->actionCopy_code_block; }

QList<QAction *> MainWindow::customTextEditActions() { return _noteTextEditContextMenuActions; }

void MainWindow::on_actionToggle_Always_on_top_triggered() {
    Qt::WindowFlags flags = windowFlags();
    setWindowFlags(flags.testFlag(Qt::WindowStaysOnTopHint) ? flags & (~Qt::WindowStaysOnTopHint)
                                                            : flags | Qt::WindowStaysOnTopHint);
    show();
}

void MainWindow::on_action_Load_Todo_Items_triggered() { reloadTodoLists(); }

bool MainWindow::nextCloudDeckCheck() {
    NextcloudDeckService nextcloudDeckService(this);

    if (!nextcloudDeckService.isEnabled()) {
        if (QMessageBox::question(
                nullptr, QObject::tr("Nextcloud Deck support disabled!"),
                QObject::tr(
                    "Nextcloud Deck support is not enabled or the settings are invalid.<br />"
                    "Please check your <strong>Nextcloud</strong> configuration in the settings!"),
                QMessageBox::Open | QMessageBox::Cancel, QMessageBox::Open) == QMessageBox::Open) {
            openSettingsDialog(SettingsDialog::CloudPage);
        }

        return false;
    }

    return true;
}

void MainWindow::on_actionInsert_Nextcloud_Deck_card_triggered() {
    if (!nextCloudDeckCheck()) {
        return;
    }

    NextcloudDeckDialog dialog(this, NextcloudDeckDialog::Mode::InsertLinks);
    connect(&dialog, &NextcloudDeckDialog::cardLinksSelected, this,
            [this](const QString &links) { writeToNoteTextEdit(links); });
    dialog.exec();
    generateSystemTrayContextMenu();
}

void MainWindow::openNextcloudDeckDialog(int cardId, int boardId) {
    if (!nextCloudDeckCheck()) {
        return;
    }

    auto *dialog = new NextcloudDeckDialog(this);
    connect(dialog, &NextcloudDeckDialog::searchInNotes, this,
            [this](const QString &searchText) { ui->searchLineEdit->setText(searchText); });

    qDebug() << __func__ << "cardId: " << cardId;

    if (cardId > 0) {
        dialog->setCardId(cardId, boardId);
    } else {
        QOwnNotesMarkdownTextEdit *textEdit = activeNoteTextEdit();
        QString selectedText = textEdit->textCursor().selectedText();

        if (!selectedText.isEmpty()) {
            dialog->setTitle(selectedText);
        }
    }

    dialog->exec();
    generateSystemTrayContextMenu();
}

void MainWindow::on_actionCopy_path_to_note_to_clipboard_triggered() {
    const QString path = currentNote.fullNoteFilePath();

    QClipboard *clipboard = QApplication::clipboard();
    clipboard->setText(path);
    showStatusBarMessage(tr("Note path '%1' was copied to the clipboard").arg(path),
                         QStringLiteral("📋"), 3000);
}

void MainWindow::copyNoteFilenameToClipboardTriggered() {
    const QString fileName = currentNote.getFileName();

    QClipboard *clipboard = QApplication::clipboard();
    clipboard->setText(fileName);
    showStatusBarMessage(tr("Note filename '%1' was copied to the clipboard").arg(fileName),
                         QStringLiteral("📋"), 3000);
}

void MainWindow::on_actionMove_up_in_subfolder_list_triggered() {
    auto *event = new QKeyEvent(QEvent::KeyPress, Qt::Key_Up, Qt::NoModifier);
    QApplication::postEvent(ui->noteSubFolderTreeWidget, event);
}

void MainWindow::on_actionMove_down_in_subfolder_list_triggered() {
    auto *event = new QKeyEvent(QEvent::KeyPress, Qt::Key_Down, Qt::NoModifier);
    QApplication::postEvent(ui->noteSubFolderTreeWidget, event);
}

void MainWindow::on_actionMove_up_in_tag_list_triggered() {
    auto *event = new QKeyEvent(QEvent::KeyPress, Qt::Key_Up, Qt::NoModifier);
    QApplication::postEvent(ui->tagTreeWidget, event);
}

void MainWindow::on_actionMove_down_in_tag_list_triggered() {
    auto *event = new QKeyEvent(QEvent::KeyPress, Qt::Key_Down, Qt::NoModifier);
    QApplication::postEvent(ui->tagTreeWidget, event);
}

void MainWindow::buildAiToolbarAndActions() { _aiToolbarManager->buildAiToolbarAndActions(); }

void MainWindow::on_actionEnable_AI_toggled(bool arg1) {
    _aiToolbarManager->on_actionEnable_AI_toggled(arg1);
}

void MainWindow::on_navigationTabWidget_currentChanged(int index) {
    _navigationManager->on_navigationTabWidget_currentChanged(index);
}

void MainWindow::enableOpenAiActivitySpinner(bool enable) {
    _aiToolbarManager->enableOpenAiActivitySpinner(enable);
}

/**
 * Reattaches all floating panels in case they can't be reattached manually anymore
 */
void MainWindow::on_actionReattach_panels_triggered() {
    _layoutManager->on_actionReattach_panels_triggered();
}

void MainWindow::on_actionManage_Nextcloud_Deck_cards_triggered() { openNextcloudDeckDialog(); }

void MainWindow::on_actionSend_clipboard_triggered() {
    // We need to show the window because on some systems the clipboard
    // can't be accessed if the app is not focused
    showWindow();

    // We need a delay because otherwise the clipboard can't be properly accessed on some systems
    QTimer::singleShot(1000, this, [this] {
        if (_webAppClientService->sendClipboard()) {
            showStatusBarMessage(tr("Clipboard sent successfully"), QStringLiteral("✅"), 3000);
        } else {
            showStatusBarMessage(tr("Failed to send clipboard"), QStringLiteral("⚠️"), 5000);
        }
    });
}

void MainWindow::on_actionSend_clipboard_as_text_triggered() {
    // We need to show the window because on some systems the clipboard
    // can't be accessed if the app is not focused
    showWindow();

    // We need a delay because otherwise the clipboard can't be properly accessed on some systems
    QTimer::singleShot(1000, this, [this] {
        if (_webAppClientService->sendClipboardAsText()) {
            showStatusBarMessage(tr("Clipboard text sent successfully"), QStringLiteral("✅"),
                                 3000);
        } else {
            showStatusBarMessage(tr("Failed to send clipboard text"), QStringLiteral("⚠️"), 5000);
        }
    });
}
