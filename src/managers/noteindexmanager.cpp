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

#include "noteindexmanager.h"

#include <dialogs/notediffdialog.h>
#include <entities/calendaritem.h>
#include <entities/note.h>
#include <entities/notefolder.h>
#include <entities/notesubfolder.h>
#include <entities/tag.h>
#include <entities/trashitem.h>
#include <managers/notetreemanager.h>
#include <services/cloudservice.h>
#include <services/databaseservice.h>
#include <services/metricsservice.h>
#include <services/notificationservice.h>
#include <services/scriptingservice.h>
#include <services/settingsservice.h>
#include <services/updateservice.h>
#include <utils/gui.h>
#include <utils/misc.h>
#include <utils/startuptiming.h>
#include <widgets/notefilepathlabel.h>
#include <widgets/notesubfoldertree.h>
#include <widgets/notetreewidgetitem.h>

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileSystemWatcher>
#include <QOperatingSystemVersion>
#include <QPointer>
#include <QProgressDialog>
#include <QScopedValueRollback>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTextDocument>
#include <QTextStream>
#include <QTimer>
#include <QTreeWidgetItem>

#ifdef Q_OS_UNIX
#include <sys/stat.h>
#elif defined(Q_OS_WIN)
#include <qt_windows.h>
#endif

#include "mainwindow.h"
#include "ui_mainwindow.h"

namespace {
template <typename Operation>
auto measureDatabase(StartupTiming *startupTiming, Operation operation) -> decltype(operation()) {
    return StartupTiming::measure(startupTiming, &StartupTiming::indexDatabase, operation);
}

QByteArray watchedSubfolderId(const QString &path) {
#ifdef Q_OS_WIN
    QString nativePath = QDir::toNativeSeparators(path);
    if (nativePath.size() >= MAX_PATH && !nativePath.startsWith(QStringLiteral("\\\\?\\"))) {
        if (nativePath.startsWith(QStringLiteral("\\\\"))) {
            nativePath.replace(0, 2, QStringLiteral("\\\\?\\UNC\\"));
        } else {
            nativePath.prepend(QStringLiteral("\\\\?\\"));
        }
    }
    const HANDLE directory =
        CreateFileW(reinterpret_cast<const wchar_t *>(nativePath.utf16()), FILE_READ_ATTRIBUTES,
                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                    FILE_FLAG_BACKUP_SEMANTICS, nullptr);
    if (directory == INVALID_HANDLE_VALUE) {
        return {};
    }

#if _WIN32_WINNT >= 0x0602
    // ReFS uses 128-bit file IDs.
    FILE_ID_INFO id;
    if (GetFileInformationByHandleEx(directory, FileIdInfo, &id, sizeof(id))) {
        CloseHandle(directory);
        const QByteArray fileId(reinterpret_cast<const char *>(id.FileId.Identifier),
                                sizeof(id.FileId.Identifier));
        if (fileId.count('\0') == fileId.size()) {
            return {};
        }
        return "128:" + QByteArray::number(quint64(id.VolumeSerialNumber)) + ':' + fileId;
    }
#endif

    BY_HANDLE_FILE_INFORMATION info;
    const bool found = GetFileInformationByHandle(directory, &info);
    CloseHandle(directory);
    if (found && (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
        (info.nFileIndexHigh != 0 || info.nFileIndexLow != 0)) {
        return "64:" + QByteArray::number(quint64(info.dwVolumeSerialNumber)) + ':' +
               QByteArray::number((quint64(info.nFileIndexHigh) << 32) | info.nFileIndexLow);
    }
#else
    Q_UNUSED(path)
#endif
    return {};
}
}    // namespace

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

NoteIndexManager::NoteIndexManager(MainWindow *mainWindow, Ui::MainWindow *ui, QObject *parent)
    : QObject(parent), _mainWindow(mainWindow), _ui(ui) {
    _directoryRecheckTimer.setSingleShot(true);
    connect(&_directoryRecheckTimer, &QTimer::timeout, this,
            &NoteIndexManager::recheckChangedDirectories);
}

/**
 * Builds the index of notes and note sub folders
 */
bool NoteIndexManager::buildNotesIndex(int noteSubFolderId, bool forceRebuild,
                                       const QSet<QString> &changedNotePaths,
                                       StartupTiming *startupTiming) {
    QString notePath = Utils::Misc::removeIfEndsWith(_mainWindow->notesPath, QDir::separator());
    NoteSubFolder noteSubFolder;
    bool hasNoteSubFolder = false;
    bool wasModified = false;

    if (noteSubFolderId == 0) {
        qDebug() << __func__ << " - 'noteSubFolderId': " << noteSubFolderId;

        // make sure we destroy nothing
        storeUpdatedNotesToDisk();

        // init the lists to check for removed items
        measureDatabase(startupTiming, [this] {
            _mainWindow->_buildNotesIndexBeforeNoteIdList = Note::fetchAllIds();
            _mainWindow->_buildNotesIndexBeforeNoteSubFolderIdList = NoteSubFolder::fetchAllIds();
        });
        _mainWindow->_buildNotesIndexAfterNoteIdList.clear();
        _mainWindow->_buildNotesIndexAfterNoteSubFolderIdList.clear();
    } else {
        noteSubFolder =
            measureDatabase(startupTiming, [&] { return NoteSubFolder::fetch(noteSubFolderId); });
        hasNoteSubFolder = noteSubFolder.isFetched();

        if (!hasNoteSubFolder) {
            return false;
        }

        notePath += QDir::separator() + noteSubFolder.relativePath();
    }

    //    qDebug() << __func__ << " - 'notePath': " << notePath;

    QDir notesDir(notePath);
    const NoteFolder noteFolder = NoteFolder::currentNoteFolder();
    if (!noteFolder.isNotePathAllowed(notePath)) {
        return false;
    }

    // only show certain files
    auto filters = Note::noteFileExtensionList(QStringLiteral("*."));

    // show the newest entry first
    const auto scanFiles = [&] {
        return StartupTiming::measure(startupTiming, &StartupTiming::indexScan, [&] {
            return notesDir.entryList(filters, QDir::Files, QDir::Time);
        });
    };
    QStringList files = scanFiles();
    qDebug() << __func__ << " - 'files': " << files;

    Note::applyIgnoredNotesSetting(files);
    //    qDebug() << __func__ << " - 'files': " << files;

    bool createDemoNotes = (files.count() == 0) && !hasNoteSubFolder;

    if (createDemoNotes) {
        SettingsService settings;
        // check if we already have created the demo notes once
        createDemoNotes = !settings.value(QStringLiteral("demoNotesCreated")).toBool();

        if (createDemoNotes) {
            // we don't want to create the demo notes again
            settings.setValue(QStringLiteral("demoNotesCreated"), true);
        }
    }

    // add some notes if there aren't any, and we haven't already created them once
    if (createDemoNotes) {
        qDebug() << "No notes! We will add some...";
        const QStringList filenames =
            QStringList({"Markdown Cheatsheet.md", "Welcome to QOwnNotes.md"});

        // copy note files to the notes path
        for (const auto &filename : filenames) {
            const QString destinationFile = _mainWindow->notesPath + QDir::separator() + filename;
            QFile sourceFile(QStringLiteral(":/demonotes/") + filename);
            sourceFile.copy(destinationFile);
            // set read/write permissions for the owner and user
            QFile::setPermissions(destinationFile, QFile::ReadOwner | QFile::WriteOwner |
                                                       QFile::ReadUser | QFile::WriteUser);
        }

        // copy the shortcuts file and handle its file permissions
        //        destinationFile = this->notesPath + QDir::separator() +
        //              "Important Shortcuts.txt";
        //        QFile::copy( ":/shortcuts", destinationFile );
        //        QFile::setPermissions( destinationFile, QFile::ReadOwner |
        //                  QFile::WriteOwner | QFile::ReadUser |
        //                  QFile::WriteUser );

        // fetch all files again
        files = scanFiles();

        // jump to the welcome note in the note selector in 500ms
        QTimer::singleShot(500, _mainWindow, SLOT(jumpToWelcomeNote()));
    }

    // get the current crypto key to set it again
    // after all notes were read again
    const qint64 cryptoKey = _mainWindow->currentNote.getCryptoKey();
    const QString cryptoPassword = _mainWindow->currentNote.getCryptoPassword();

    if (!hasNoteSubFolder && forceRebuild) {
        // first delete all notes and note sub folders in the database if a
        // rebuild was forced
        measureDatabase(startupTiming, [] {
            Note::deleteAll();
            NoteSubFolder::deleteAll();
        });
    }

    const bool withNoteNameHook = ScriptingService::instance()->handleNoteNameHookExists();
    const int numFiles = files.count();
    QProgressDialog progress(tr("Loading notes…"), tr("Abort"), 0, numFiles, _mainWindow);
    progress.setWindowModality(Qt::WindowModal);
    int currentCount = 0;

    _mainWindow->_buildNotesIndexAfterNoteIdList.reserve(files.size());
    const int maxNoteFileSize = Utils::Misc::getMaximumNoteFileSize();
    // create all notes from the files
    for (QString fileName : Utils::asConst(files)) {
        if (!noteFolder.isNotePathAllowed(notesDir.filePath(fileName))) {
            continue;
        }
        if (progress.wasCanceled()) {
            break;
        }

        if (hasNoteSubFolder) {
            fileName.prepend(noteSubFolder.relativePath() + QDir::separator());
        }

        // fetching the content of the file
        QFile file(Note::getFullFilePathForFile(fileName));

        if (file.size() > maxNoteFileSize) {
            qDebug() << "Note file '" << fileName << "' is too large: " << file.size() << " > "
                     << maxNoteFileSize;
            continue;
        }

        // update or create a note from the file
        bool noteWasUpdated = false;
        const Note note = Note::updateOrCreateFromFile(
            file, noteSubFolder, withNoteNameHook, &noteWasUpdated,
            !changedNotePaths.isEmpty() &&
                changedNotePaths.contains(QDir::fromNativeSeparators(fileName)),
            startupTiming);

        // add the note id to in the end check if notes need to be removed
        _mainWindow->_buildNotesIndexAfterNoteIdList << note.getId();

        if (!_mainWindow->_buildNotesIndexBeforeNoteIdList.contains(note.getId()) ||
            noteWasUpdated) {
            wasModified = true;
        }

        // update the UI
        // this causes to show notes twice in the ui->noteTreeWidget if a
        // not selected note is modified externally
        // https://github.com/pbek/QOwnNotes/issues/242
        // using a blocker on noteTreeWidget or just processing every 10th
        // time doesn't work neither
        //            QCoreApplication::processEvents();

        // we try these two instead to update the UI
        // QCoreApplication::flush() is obsolete since Qt 5.9
        //            QCoreApplication::flush();

        // this still causes double entries on macOS and maybe Windows
#ifdef Q_OS_LINUX
        QCoreApplication::sendPostedEvents();
#endif
        progress.setValue(++currentCount);
    }

    progress.setValue(numFiles);

    // update the UI and get user input after all the notes were loaded
    // this still can cause duplicate note subfolders to be viewed
    //    QCoreApplication::processEvents();

    // re-fetch current note (because all the IDs have changed after the
    // buildNotesIndex()
    measureDatabase(startupTiming, [this] { _mainWindow->currentNote.refetch(); });

    if (cryptoKey != 0) {
        // reset the old crypto key for the current note
        _mainWindow->currentNote.setCryptoKey(cryptoKey);
        _mainWindow->currentNote.setCryptoPassword(cryptoPassword);
        measureDatabase(startupTiming, [this] { _mainWindow->currentNote.store(); });
    }

    // build the note sub folders
    const bool showSubfolders = NoteFolder::isCurrentHasSubfolders();
    if (showSubfolders) {
        const QStringList folders = StartupTiming::measure(
            startupTiming, &StartupTiming::indexScan,
            [&] { return notesDir.entryList(QDir::Dirs | QDir::Hidden, QDir::Time); });

        for (const QString &folder : folders) {
            if (!noteFolder.isNotePathAllowed(notesDir.filePath(folder))) {
                continue;
            }
            if (NoteSubFolder::willFolderBeIgnored(folder)) {
                continue;
            }

            // fetch or create the parent note sub folder
            NoteSubFolder parentNoteSubFolder = measureDatabase(startupTiming, [&] {
                return NoteSubFolder::fetchByNameAndParentId(folder, noteSubFolderId);
            });
            if (!parentNoteSubFolder.isFetched()) {
                parentNoteSubFolder.setName(folder);
                parentNoteSubFolder.setParentId(noteSubFolderId);
                measureDatabase(startupTiming, [&] { parentNoteSubFolder.store(); });

                wasModified = true;
            }

            if (parentNoteSubFolder.isFetched()) {
                // Skip excluded subfolders recursively
                if (NoteFolder::isCurrentSubfolderPathExcluded(
                        parentNoteSubFolder.relativePath())) {
                    continue;
                }

                // add the note id to in the end check if notes need to
                // be removed
                _mainWindow->_buildNotesIndexAfterNoteSubFolderIdList
                    << parentNoteSubFolder.getId();

                // build the notes index for the note subfolder
                const bool result = buildNotesIndex(parentNoteSubFolder.getId(), false,
                                                    changedNotePaths, startupTiming);
                if (result) {
                    wasModified = true;
                }

                // update the UI
                // this causes to show sub note folders twice in the
                // ui->noteSubFolderTreeWidget if a
                // not selected note is modified externally
                //                    QCoreApplication::processEvents();

                // we try these two instead to update the UI
                // QCoreApplication::flush() is obsolete since Qt 5.9
                //                    QCoreApplication::flush();

                // this still causes double entries on macOS and maybe
                // Windows
#ifdef Q_OS_LINUX
                QCoreApplication::sendPostedEvents();
#endif
            }
        }
    }

    if (!hasNoteSubFolder) {
        // check for removed notes
#if (QT_VERSION >= QT_VERSION_CHECK(5, 14, 0))
        const QList<int> removedNoteIdList =
            QSet<int>(_mainWindow->_buildNotesIndexBeforeNoteIdList.begin(),
                      _mainWindow->_buildNotesIndexBeforeNoteIdList.end())
                .subtract(QSet<int>(_mainWindow->_buildNotesIndexAfterNoteIdList.begin(),
                                    _mainWindow->_buildNotesIndexAfterNoteIdList.end()))
                .values();
#else
        const QList<int> removedNoteIdList =
            _mainWindow->_buildNotesIndexBeforeNoteIdList.toList()
                .toSet()
                .subtract(_mainWindow->_buildNotesIndexAfterNoteIdList.toSet())
                .toList();
#endif

        // remove all missing notes
        for (const int noteId : removedNoteIdList) {
            measureDatabase(startupTiming, [&] {
                Note note = Note::fetch(noteId);
                if (note.isFetched()) {
                    note.remove();
                    wasModified = true;
                }
            });
        }

        // check for removed note subfolders
#if (QT_VERSION >= QT_VERSION_CHECK(5, 14, 0))
        QList<int> removedNoteSubFolderIdList =
            QSet<int>(_mainWindow->_buildNotesIndexBeforeNoteSubFolderIdList.begin(),
                      _mainWindow->_buildNotesIndexBeforeNoteSubFolderIdList.end())
                .subtract(QSet<int>(_mainWindow->_buildNotesIndexAfterNoteSubFolderIdList.begin(),
                                    _mainWindow->_buildNotesIndexAfterNoteSubFolderIdList.end()))
                .values();
#else
        const QList<int> removedNoteSubFolderIdList =
            _mainWindow->_buildNotesIndexBeforeNoteSubFolderIdList.toList()
                .toSet()
                .subtract(_mainWindow->_buildNotesIndexAfterNoteSubFolderIdList.toSet())
                .toList();
#endif

        // remove all missing note subfolders
        for (const int _noteSubFolderId : removedNoteSubFolderIdList) {
            measureDatabase(startupTiming, [&] {
                NoteSubFolder _noteSubFolder = NoteSubFolder::fetch(_noteSubFolderId);
                if (_noteSubFolder.isFetched()) {
                    _noteSubFolder.remove();
                    wasModified = true;
                }
            });
        }

        // Keep the existing connection for in-place updates: reopening it here
        // resets SQLite's data_version before the database watcher can compare it.
        measureDatabase(startupTiming, [this] {
            const QString connectionName = QStringLiteral("note_folder");
            if (!QSqlDatabase::contains(connectionName) ||
                !QSqlDatabase::database(connectionName, false).isOpen() ||
                QSqlDatabase::database(connectionName, false).databaseName() !=
                    DatabaseService::getNoteFolderDatabasePath()) {
                reopenNoteFolderDatabase();
            }
            DatabaseService::setupNoteFolderTables();
        });

        // update the note directory watcher
        updateNoteDirectoryWatcher();

        // update the information about shared notes
        CloudService *cloud = CloudService::instance();
        cloud->fetchShares();
    }

    if (noteSubFolderId == 0) {
        removeConflictedNotesDatabaseCopies();

        // Log checksum calculation statistics for the entire note folder
        qint64 totalTime = 0;
        int callCount = 0;
        Note::getChecksumStats(totalTime, callCount);
        qDebug() << "====================================================";
        qDebug() << "Note folder loading complete - Checksum statistics:";
        qDebug() << "  Total calculateChecksum() calls:" << callCount;
        qDebug() << "  Total time spent:" << (totalTime / 1000000.0) << "ms";
        if (callCount > 0) {
            qDebug() << "  Average time per call:" << (totalTime / callCount / 1000.0)
                     << "microseconds";
        }
        qDebug() << "====================================================";
    }

    qDebug() << __func__ << " - 'noteSubFolderId': " << noteSubFolderId;
    return wasModified;
}

/**
 * Builds the note index and loads the note directory list
 *
 * @param forceBuild
 * @param forceLoad
 * @param reloadTabs
 * @param changedNotePaths
 * @param startupTiming Optional startup diagnostics
 * @return Whether the note directory list was loaded
 */
bool NoteIndexManager::buildNotesIndexAndLoadNoteDirectoryList(
    bool forceBuild, bool forceLoad, bool reloadTabs, const QSet<QString> &changedNotePaths,
    StartupTiming *startupTiming) {
    const bool wasBuilt = StartupTiming::measure(startupTiming, &StartupTiming::noteIndex, [&] {
        return buildNotesIndex(0, forceBuild, changedNotePaths, startupTiming);
    });
    const bool shouldLoad = wasBuilt || forceLoad;

    if (shouldLoad) {
        StartupTiming::measure(startupTiming, &StartupTiming::noteList,
                               [this] { loadNoteDirectoryList(); });

        // Expire trashed items
        // It is safer to do that here than in MainWindow::frequentPeriodicChecker(), to avoid
        // sync errors after resuming from suspend
        TrashItem::expireItems();
    }

    if (wasBuilt && reloadTabs) {
        // restore the note tabs
        Utils::Gui::reloadNoteTabs(_ui->noteEditTabWidget);
    }

    return shouldLoad;
}

/**
 * Creates the items in the note tree widget from the note and note sub
 * folder tables
 */
void NoteIndexManager::loadNoteDirectoryList() {
    qDebug() << __func__;

    if (_mainWindow->currentNote.isFetched() &&
        !NoteFolder::isCurrentNotePathAllowed(_mainWindow->currentNote.fullNoteFilePath())) {
        _mainWindow->unsetCurrentNote();
    }

    // Clean up favorite notes list (remove entries for deleted notes)
    Note::cleanupFavoriteNotes();

    const QSignalBlocker blocker(_ui->noteTextEdit);
    Q_UNUSED(blocker)

    const QSignalBlocker blocker2(_ui->noteTreeWidget);
    Q_UNUSED(blocker2)

    const bool isCurrentNoteTreeEnabled = NoteFolder::isCurrentNoteTreeEnabled();
    _ui->noteTreeWidget->clear();
    //    ui->noteTreeWidget->setRootIsDecorated(isCurrentNoteTreeEnabled);
    int itemCount;

    if (isCurrentNoteTreeEnabled) {
        auto *noteFolderItem = new QTreeWidgetItem();
        noteFolderItem->setText(0, tr("Note folder"));
        noteFolderItem->setData(0, Qt::UserRole, 0);
        noteFolderItem->setData(0, Qt::UserRole + 1, MainWindow::FolderType);
        noteFolderItem->setIcon(0, Utils::Gui::folderIcon());
        noteFolderItem->setForeground(1, QColor(Qt::gray));
        _ui->noteTreeWidget->addTopLevelItem(noteFolderItem);

        _ui->noteSubFolderTreeWidget->buildTreeForParentItem(noteFolderItem);
        noteFolderItem->setExpanded(true);

        itemCount = Note::countAll();
    } else {
        // load all notes and add them to the note list widget
        const QVector<Note> noteList = Note::fetchAll();
        _mainWindow->noteTreeManager()->addNotesToNoteTreeWidget(noteList);

        itemCount = noteList.count();
    }

    MetricsService::instance()->sendEventIfEnabled(
        QStringLiteral("note/list/loaded"), QStringLiteral("note"),
        QStringLiteral("note list loaded"), QString::number(itemCount) + QStringLiteral(" notes"),
        itemCount);

    // sort alphabetically again if necessary
    SettingsService settings;
    if (settings.value(QStringLiteral("notesPanelSort"), SORT_BY_LAST_CHANGE).toInt() ==
        SORT_ALPHABETICAL) {
        _ui->noteTreeWidget->sortItems(
            0, Utils::Gui::toQtOrder(settings.value(QStringLiteral("notesPanelOrder")).toInt()));
    }

    // setup tagging
    _mainWindow->setupTags();

    if (!isCurrentNoteTreeEnabled) {
        // setup note sub folders
        _mainWindow->setupNoteSubFolders();
    }

    // generate the tray context menu
    _mainWindow->generateSystemTrayContextMenu();

    // clear the text edits if there is no visible note
    if (_mainWindow->firstVisibleNoteTreeWidgetItem() == nullptr) {
        _mainWindow->unsetCurrentNote();
    } else {
        const auto item = _mainWindow->findNoteInNoteTreeWidget(_mainWindow->currentNote);

        // in the end we need to set the current item again if we can find it
        if (item != nullptr) {
            _ui->noteTreeWidget->setCurrentItem(item);
        } else if (isCurrentNoteTreeEnabled) {
            // Keep the active folder selected if the current note was removed.
            auto *folderItem =
                _mainWindow->findFolderInNoteTreeWidget(NoteSubFolder::activeNoteSubFolderId());
            _ui->noteTreeWidget->setCurrentItem(folderItem);
        }
    }
    emit noteIndexChanged();
}

/**
 * Updates the note directory watcher
 */
void NoteIndexManager::updateNoteDirectoryWatcher() {
    // clear all paths from the directory watcher
    clearNoteDirectoryWatcher();

    if (shouldIgnoreExternalNoteFolderChanges()) {
        _watchedNoteFolderDatabasePath.clear();
        _noteFolderDatabaseFileId.clear();
        _noteFolderDatabaseDataVersion = -1;
        _noteFolderRootSignature.clear();
        return;
    }

    _noteFolderRootSignature = noteFolderRootSignature();

    const bool hasSubfolders = NoteFolder::isCurrentHasSubfolders();
    //    if (showSubfolders) {
    //        return;
    //    }

    const QString notePath =
        Utils::Misc::removeIfEndsWith(_mainWindow->notesPath, QDir::separator());
    if (QDir(notePath).exists()) {
        // watch the notes directory for changes
        noteDirectoryWatcherAddPath(notePath);
    }

    const QString databasePath = DatabaseService::getNoteFolderDatabasePath();
    _watchedNoteFolderDatabasePath = databasePath;
    if (QFile::exists(databasePath)) {
        noteDirectoryWatcherAddPath(databasePath);
        if (_noteFolderDatabaseDataVersion < 0) {
            storeNoteFolderDatabaseBaseline();
        }
    }

    // Git-internal events are ignored by the change handlers. Watching the entire
    // object database only adds filesystem work and can exhaust watcher resources.

    if (hasSubfolders) {
        const QVector<NoteSubFolder> noteSubFolderList = NoteSubFolder::fetchAll();
        for (const NoteSubFolder &noteSubFolder : noteSubFolderList) {
            const QString path = notePath + QDir::separator() + noteSubFolder.relativePath();

            QDir folderDir(path);

            if (folderDir.exists()) {
                // Watch the subfolder and remember which directory was at that path.
#ifdef Q_OS_WIN
                const QString absolutePath = folderDir.absolutePath();
                const QByteArray id = watchedSubfolderId(absolutePath);
                if (noteDirectoryWatcherAddPath(path) && !id.isEmpty()) {
                    _watchedSubfolderIds.insert(absolutePath, id);
                }
#else
                noteDirectoryWatcherAddPath(path);
#endif
            }
        }
    }

    int count = 0;
    const QVector<Note> noteList = Note::fetchAll();
    for (const Note &note : noteList) {
#ifdef Q_OS_LINUX
        // only add the last first 200 notes to the file watcher to
        // prevent that nothing is watched at all because of too many
        // open files
        if (count > 200) {
            break;
        }
#endif
        const QString path = note.fullNoteFilePath();
        const QFile file(path);

        if (file.exists()) {
            // watch the note for changes
            noteDirectoryWatcherAddPath(path);

            ++count;
        }
    }

    //    qDebug() << __func__ << " - 'noteDirectoryWatcher.files()': " <<
    //    noteDirectoryWatcher.files();
    //
    //    qDebug() << __func__ << " - 'noteDirectoryWatcher.directories()': " <<
    //    noteDirectoryWatcher.directories();
}

/**
 * Clears all paths from the directory watcher
 */
void NoteIndexManager::clearNoteDirectoryWatcher() {
    _watchedSubfolderIds.clear();
    const QStringList fileList =
        _mainWindow->noteDirectoryWatcher.directories() + _mainWindow->noteDirectoryWatcher.files();
    if (fileList.count() > 0) {
        _mainWindow->noteDirectoryWatcher.removePaths(fileList);
    }
}

/**
 * Asks to remove conflicted copies of the notes.sqlite database
 */
void NoteIndexManager::removeConflictedNotesDatabaseCopies() {
    const QStringList filter{"notes (*conflicted copy *).sqlite"};
    QDirIterator it(NoteFolder::currentLocalPath(), filter,
                    QDir::AllEntries | QDir::NoSymLinks | QDir::NoDotAndDotDot);
    auto files = QStringList();
    const QSignalBlocker blocker(_mainWindow->noteDirectoryWatcher);
    Q_UNUSED(blocker)

    FileWatchDisabler disable(_mainWindow);

    while (it.hasNext()) {
        const QString &file = it.next();
        bool preserveConflictCopy = false;
        qDebug() << "Found conflicting note folder database: " << file;

        // check if conflicted database copy is the same as the current note
        // folder database
        if (Utils::Misc::isSameFile(file, DatabaseService::getNoteFolderDatabasePath())) {
            _mainWindow->showStatusBarMessage(
                QFile::remove(file)
                    ? tr("Removed duplicate conflicted database: %1").arg(file)
                    : tr("Could not remove duplicate conflicted database: %1").arg(file),
                QStringLiteral("🗄️"), 4000);
        } else if (DatabaseService::mergeNoteFolderDatabase(file, preserveConflictCopy)) {
            emit noteIndexChanged();
            _mainWindow->showStatusBarMessage(
                QFile::remove(file)
                    ? tr("Removed merged conflicted database: %1").arg(file)
                    : tr("Could not remove merged conflicted database: %1").arg(file),
                QStringLiteral("🗄️"), 4000);
        } else if (preserveConflictCopy) {
            emit noteIndexChanged();
            _mainWindow->showStatusBarMessage(
                tr("Kept conflicted database copy to avoid losing saved property views: %1")
                    .arg(QFileInfo(file).fileName()),
                QStringLiteral("🗄️"), 7000);
        } else {
            files << file;
        }
    }

    int count = files.count();

    if (count == 0) {
        return;
    }

    if (Utils::Gui::question(
            _mainWindow, tr("Delete conflicted database copies"),
            tr("Proceed with automatic deletion of <strong>%n</strong>"
               " conflicted database copies that may block your Nextcloud / ownCloud"
               " sync process?",
               "", count) +
                QStringLiteral("<br /><br />") + files.join(QStringLiteral("<br />")),
            QStringLiteral("delete-conflicted-database-files")) != QMessageBox::Yes) {
        return;
    }

    count = 0;

    // remove the database files
    for (const QString &file : Utils::asConst(files)) {
        if (QFile::remove(file)) {
            ++count;
        }
    }

    _mainWindow->showStatusBarMessage(tr("Removed %n conflicted database copies", "", count),
                                      QStringLiteral("🗄️"));
}

void NoteIndexManager::notesWereModified(const QString &str) {
    if (str == _watchedNoteFolderDatabasePath) {
        noteFolderDatabaseWasModified();
        return;
    }

    // workaround when signal block doesn't work correctly
    if (_mainWindow->_isNotesWereModifiedDisabled) {
        return;
    }

    // if we should ignore all changes return here
    if (shouldIgnoreExternalNoteFolderChanges()) {
        return;
    }

    // We are ignoring changes in the .git folder
    if (str.contains(QStringLiteral("/.git/"))) {
        return;
    }

    QFileInfo fi(str);
    if (!NoteFolder::isCurrentNotePathAllowed(str)) {
        return;
    }
    Note note = Note::fetchByFileUrl(QUrl::fromLocalFile(str));

    qDebug() << __func__ << " - 'str': " << str;
    qDebug() << __func__ << " - 'note': " << note;
    qDebug() << __func__ << " - 'currentNote': " << _mainWindow->currentNote;

    // load note from disk if current note was changed
    if ((note.getFileName() == _mainWindow->currentNote.getFileName()) &&
        (note.getNoteSubFolderId() == _mainWindow->currentNote.getNoteSubFolderId())) {
        if (note.fileExists()) {
            // We can't rely only on the modified timestamp because some sync clients
            // replace files via move operations and preserve timestamps.
            if (fi.lastModified() == _mainWindow->currentNote.getFileLastModified()) {
                qDebug() << __func__ << " - Modification date didn't change, continuing";
            }

            // fetch text of note from disk
            if (!note.updateNoteTextFromDisk()) {
                return;
            }
            // The index may already contain the new text. Compare against the
            // last version loaded into the editor or saved by QOwnNotes instead.
            const QByteArray diskTextHash = MainWindow::noteTextHash(note.getNoteText());
            if (diskTextHash == _mainWindow->_currentNoteTextHash) {
                qDebug() << __func__
                         << " - Note text and _currentNoteTextHash are the same, ignoring";
                return;
            }

            const bool isCurrentNoteNotEditedForAWhile =
                _mainWindow->currentNoteLastEdited.addSecs(60) < QDateTime::currentDateTime();
            if (isCurrentNoteNotEditedForAWhile &&
                diskTextHash == MainWindow::noteTextHash(_ui->noteTextEdit->toPlainText())) {
                qDebug() << __func__ << " - Editor text matches the text on disk, ignoring";
                return;
            }

            _mainWindow->showStatusBarMessage(tr("Current note was modified externally"),
                                              QStringLiteral("🔄"), 5000);

            // if we don't want to get notifications at all
            // external modifications check if we really need one
            if (!_mainWindow->notifyAllExternalModifications) {
                // reloading the current note text straight away
                // if we didn't change it for a minute
                if (!_mainWindow->currentNote.getHasDirtyData() &&
                    !_ui->noteTextEdit->document()->isModified() &&
                    isCurrentNoteNotEditedForAWhile) {
                    _mainWindow->updateNoteTextFromDisk(std::move(note));
                    return;
                }
            }

            // Tell the user about the waiting dialog if QOwnNotes is in the background.
            // The note name isn't included, so no note details are shown on the desktop.
            if (!_mainWindow->isActiveWindow()) {
                const QPointer<MainWindow> mainWindow = _mainWindow;
                NotificationService::instance()->notify(
                    NotificationService::Event::ExternalNoteConflict,
                    tr("Note was modified externally"),
                    tr("The current note was modified outside of QOwnNotes. "
                       "Please review the changes."),
                    tr("Review changes"), [mainWindow]() {
                        if (mainWindow != nullptr) {
                            mainWindow->showWindow();
                        }
                    });
            }

            const int result = _mainWindow->openNoteDiffDialog(note);
            switch (result) {
                // overwrite file with local changes
                case NoteDiffDialog::Overwrite: {
                    // disconnect the watcher before saving on disk
                    FileWatchDisabler disable(_mainWindow);

                    _mainWindow->showStatusBarMessage(
                        tr("Overwriting external changes of: %1")
                            .arg(_mainWindow->currentNote.getFileName()),
                        QStringLiteral("💾"), 3000);

                    // the note text has to be stored newly because the
                    // external change is already in the note table entry
                    _mainWindow->currentNote.storeNewText(_ui->noteTextEdit->toPlainText());
                    if (_mainWindow->currentNote.storeNoteTextFileToDisk()) {
                        _mainWindow->updateCurrentNoteTextHash();
                        _ui->noteTextEdit->document()->setModified(false);
                        emit noteIndexChanged();
                    }
                } break;

                // reload note file from disk
                case NoteDiffDialog::Reload:
                    _mainWindow->showStatusBarMessage(
                        tr("Loading external changes from: %1")
                            .arg(_mainWindow->currentNote.getFileName()),
                        QStringLiteral("🔄"), 3000);
                    _mainWindow->updateNoteTextFromDisk(note);
                    break;

                    //                case NoteDiffDialog::Cancel:
                    //                case NoteDiffDialog::Ignore:
                default:
                    // do nothing
                    break;
            }
        } else if (_mainWindow->_noteExternallyRemovedCheckEnabled &&
                   (_mainWindow->currentNote.getNoteSubFolderId() == 0)) {
            // only allow the check if current note was removed externally in
            // the root note folder, because it gets triggered every time
            // a note gets renamed in subfolders

            qDebug() << "Current note was removed externally!";

            if (Utils::Gui::questionNoSkipOverride(
                    _mainWindow, tr("Note was removed externally!"),
                    tr("Current note was removed outside of this application!\n"
                       "Restore current note?"),
                    QStringLiteral("restore-note")) == QMessageBox::Yes) {
                const QSignalBlocker blocker(_mainWindow->noteDirectoryWatcher);
                Q_UNUSED(blocker)

                QString text = _ui->noteTextEdit->toPlainText();
                note.storeNewText(std::move(text));

                // store note to disk again
                const bool noteWasStored = note.storeNoteTextFileToDisk();
                _mainWindow->showStatusBarMessage(
                    noteWasStored ? tr("Stored current note to disk")
                                  : tr("Current note could not be stored to disk"),
                    noteWasStored ? QStringLiteral("💾") : QStringLiteral("❌"), 3000);

                // rebuild and reload the notes directory list
                buildNotesIndexAndLoadNoteDirectoryList();

                // fetch note new (because all the IDs have changed
                // after the buildNotesIndex()
                note.refetch();

                // restore old selected row (but don't update the note text)
                _mainWindow->setCurrentNote(note, false);
            } else {
                // rebuild and reload the notes directory list
                buildNotesIndexAndLoadNoteDirectoryList();

                _mainWindow->resetCurrentNote(true);
            }
        }
    } else {
        qDebug() << "other note was changed: " << str;

        _mainWindow->showStatusBarMessage(tr("Note was modified externally: %1").arg(str),
                                          QStringLiteral("🔄"), 5000);

        // rebuild and reload the notes directory list
        buildNotesIndexAndLoadNoteDirectoryList();
        _mainWindow->setCurrentNote(std::move(_mainWindow->currentNote), false);
    }
}

void NoteIndexManager::notesDirectoryWasModified(const QString &str) {
    // workaround when signal block doesn't work correctly
    if (_mainWindow->_isNotesDirectoryWasModifiedDisabled) {
        return;
    }

    // if we should ignore all changes return here
    if (shouldIgnoreExternalNoteFolderChanges()) {
        return;
    }

    // We are ignoring changes in the .git folder
    if (str.contains(QStringLiteral("/.git/"))) {
        return;
    }

    // SQLite journals and sync clients replacing notes.sqlite (e.g. Nextcloud
    // renaming a download over it) change the directory. Check after the write
    // settles, even if the fileChanged signal gets disconnected by the re-index.
    if (str == Utils::Misc::removeIfEndsWith(_mainWindow->notesPath, QDir::separator())) {
        noteFolderDatabaseWasModified();

        // If only the note folder database files changed, the database check
        // handles it and there is nothing to re-index
        const QString signature = noteFolderRootSignature();
        if (signature == _noteFolderRootSignature) {
            qDebug() << __func__ << " - only the note folder database changed, ignoring";
            return;
        }

        _noteFolderRootSignature = signature;
    }

    if (_directoryReloadInProgress) {
        scheduleDirectoryRecheck(str);
        return;
    }

    const QScopedValueRollback<bool> reloading(_directoryReloadInProgress, true);
    const int folderId = NoteFolder::currentNoteFolderId();
    const QString root = _mainWindow->notesPath;
    QSet<QString> changedNotePaths;
    if (!subfolderMatchesIndex(str, changedNotePaths)) {
        qDebug() << "notesDirectoryWasModified: " << str;
        reloadAfterDirectoryChange(changedNotePaths);
    }

    // Even if the directory matches now, a sync client may still be about to rename a
    // temporary file over a note without another directory notification (see #3468).
    if (folderId == NoteFolder::currentNoteFolderId() && root == _mainWindow->notesPath) {
        scheduleDirectoryRecheck(str);
    }
}

void NoteIndexManager::reloadAfterDirectoryChange(const QSet<QString> &changedNotePaths) {
    const Note &currentNote = _mainWindow->currentNote;
    if (currentNote.getHasDirtyData() &&
        changedNotePaths.contains(currentNote.relativeNoteFilePath(QStringLiteral("/")))) {
        // Review a detected external edit before the rebuild flushes local edits to disk.
        const int folderId = NoteFolder::currentNoteFolderId();
        const QString root = _mainWindow->notesPath;
        notesWereModified(currentNote.fullNoteFilePath());
        if (folderId != NoteFolder::currentNoteFolderId() || root != _mainWindow->notesPath) {
            return;
        }
    }

    _mainWindow->showStatusBarMessage(tr("Notes directory was modified externally"),
                                      QStringLiteral("🔄"), 5000);

    // rebuild and reload the notes directory list
    buildNotesIndexAndLoadNoteDirectoryList(false, false, true, changedNotePaths);

    // check if the current note was modified
    // this fixes not detected external note changes of the current note if the
    // event for the change in the current note comes after the event that the
    // note folder was modified
    if (!_mainWindow->currentNote.getFileName().isEmpty()) {
        notesWereModified(_mainWindow->currentNote.fullNoteFilePath());
    }

    // also update the text of the text edit if current note has changed
    bool updateNoteText = !_mainWindow->currentNote.exists();
    qDebug() << "updateNoteText: " << updateNoteText;

    // restore old selected row (but don't update the note text)
    _mainWindow->setCurrentNote(std::move(_mainWindow->currentNote), updateNoteText);
}

void NoteIndexManager::scheduleDirectoryRecheck(const QString &path) {
    const int folderId = NoteFolder::currentNoteFolderId();
    const QString root = _mainWindow->notesPath;
    if (!_directoryRecheckTimer.isActive() || folderId != _directoryRecheckFolderId ||
        root != _directoryRecheckRoot) {
        _pendingDirectoryRechecks.clear();
        _directoryRecheckFolderId = folderId;
        _directoryRecheckRoot = root;
        _directoryRecheckBatchAge.start();
    }

    _pendingDirectoryRechecks.insert(QDir::cleanPath(QDir::fromNativeSeparators(path)));
    // Give a burst time to settle without postponing the check indefinitely.
    const qint64 remaining = 2000 - _directoryRecheckBatchAge.elapsed();
    _directoryRecheckTimer.start(int(qBound(qint64(0), remaining, qint64(1000))));
}

void NoteIndexManager::recheckChangedDirectories() {
    if (_mainWindow->_isNotesDirectoryWasModifiedDisabled ||
        shouldIgnoreExternalNoteFolderChanges() ||
        _directoryRecheckRoot != _mainWindow->notesPath ||
        _directoryRecheckFolderId != NoteFolder::currentNoteFolderId()) {
        _pendingDirectoryRechecks.clear();
        return;
    }
    // A progress or conflict dialog can process timer events during an index rebuild.
    if (_directoryReloadInProgress) {
        _directoryRecheckTimer.start(200);
        return;
    }

    const QScopedValueRollback<bool> reloading(_directoryReloadInProgress, true);
    QSet<QString> paths;
    paths.swap(_pendingDirectoryRechecks);
    noteFolderDatabaseWasModified();
    QSet<QString> changedNotePaths;
    bool needsReindex = false;
    for (const QString &path : paths) {
        if (!subfolderMatchesIndex(path, changedNotePaths)) {
            needsReindex = true;
        }
    }
    if (needsReindex) {
        qDebug() << __func__ << " - deferred re-index after external directory change";
        // Even when we can't identify changed files before rebuilding, recheck
        // the editor if its directory was affected.
        if (changedNotePaths.isEmpty()) {
            buildNotesIndexAndLoadNoteDirectoryList();
            if (!_mainWindow->currentNote.getFileName().isEmpty()) {
                const QString notePath = _mainWindow->currentNote.fullNoteFilePath();
                const QString directory = QDir::cleanPath(QFileInfo(notePath).absolutePath());
                if (paths.contains(directory)) {
                    notesWereModified(notePath);
                }
            }
        } else {
            reloadAfterDirectoryChange(changedNotePaths);
        }
    }
}

bool NoteIndexManager::subfolderMatchesIndex(const QString &path,
                                             QSet<QString> &changedNotePaths) const {
    // On Windows, Qt's directory notification can be triggered by attribute-only
    // changes (e.g. OneDrive). Leave the root/database handling and other platforms alone.
    if (QOperatingSystemVersion::currentType() != QOperatingSystemVersion::Windows) {
        return false;
    }
    const NoteFolder noteFolder = NoteFolder::currentNoteFolder();
    const QDir root(noteFolder.getLocalPath());
    const QString absolutePath = QDir::cleanPath(QDir::fromNativeSeparators(path));
    const QString relativePath = root.relativeFilePath(absolutePath);
    if (relativePath == QStringLiteral(".") || !Utils::Misc::isSafeRelativePath(relativePath)) {
        return false;
    }
    const NoteSubFolder subfolder =
        NoteSubFolder::fetchByPathData(relativePath, QStringLiteral("/"));
    if (!subfolder.isFetched()) {
        return false;
    }

    // Bound synchronous verification. Fall back to the normal re-index on uncertainty.
    constexpr int maxFolders = 32;
    constexpr int maxNotes = 128;
    constexpr qint64 maxBytes = 8 * 1024 * 1024;
    const int maxNoteSize = Utils::Misc::getMaximumNoteFileSize();
    const auto filters = Note::noteFileExtensionList(QStringLiteral("*."));
    QSet<QString> watchedDirectories;
    const auto directories = _mainWindow->noteDirectoryWatcher.directories();
    for (const QString &watched : directories) {
        watchedDirectories.insert(QDir::cleanPath(QDir::fromNativeSeparators(watched)));
    }
    const auto hasMatchingDirectoryWatch = [&](const QString &directory) {
        const auto id = _watchedSubfolderIds.constFind(directory);
        return watchedDirectories.contains(directory) && id != _watchedSubfolderIds.cend() &&
               *id == watchedSubfolderId(directory);
    };
    QSet<QString> watchedFiles;
    const auto files = _mainWindow->noteDirectoryWatcher.files();
    for (const QString &watched : files) {
        watchedFiles.insert(QDir::cleanPath(QDir::fromNativeSeparators(watched)));
    }

    QList<QPair<QString, int>> pending{{absolutePath, subfolder.getId()}};
    int folderCount = 1;
    int noteCount = 0;
    qint64 bytes = 0;
    bool matches = hasMatchingDirectoryWatch(absolutePath);
    while (!pending.isEmpty()) {
        const auto item = pending.takeLast();
        const QDir dir(item.first);
        if (!dir.isReadable() || !noteFolder.isNotePathAllowed(item.first)) {
            return false;
        }

        QHash<QString, int> indexedFolders;
        for (const NoteSubFolder &child : NoteSubFolder::fetchAllByParentId(item.second)) {
            indexedFolders.insert(child.getName(), child.getId());
        }
        for (const QFileInfo &child :
             dir.entryInfoList(QDir::Dirs | QDir::Hidden | QDir::NoDotAndDotDot, QDir::Unsorted)) {
            const QString name = child.fileName();
            if (NoteSubFolder::willFolderBeIgnored(name)) {
                continue;
            }
            const QString childPath = child.absoluteFilePath();
            if (NoteFolder::isCurrentSubfolderPathExcluded(root.relativeFilePath(childPath))) {
                continue;
            }
            const int childId = indexedFolders.take(name);
            if (childId == 0 || child.isSymLink() || ++folderCount > maxFolders ||
                !noteFolder.isNotePathAllowed(childPath)) {
                return false;
            }
            // Stable children have their own nonrecursive Windows watches. If a
            // child was replaced or lost its watch, rebuild and still try to find
            // notes there whose contents changed without a size or mtime change.
            if (!hasMatchingDirectoryWatch(childPath)) {
                pending.append(qMakePair(childPath, childId));
                matches = false;
            }
        }
        if (!indexedFolders.isEmpty()) {
            return false;
        }

        QStringList filenames = dir.entryList(filters, QDir::Files, QDir::Unsorted);
        Note::applyIgnoredNotesSetting(filenames);
        if (filenames.size() > maxNotes - noteCount) {
            return false;
        }
        noteCount += int(filenames.size());
        const auto notes = Note::fetchAllByNoteSubFolderId(item.second);
        if (notes.size() != filenames.size()) {
            return false;
        }
        for (const Note &note : notes) {
            const bool dirty = note.getHasDirtyData();
            if (!filenames.contains(note.getFileName()) ||
                (dirty && (note.getId() != _mainWindow->currentNote.getId() ||
                           _mainWindow->_currentNoteTextHash.isEmpty()))) {
                return false;
            }
            const QString notePath = dir.filePath(note.getFileName());
            const QFileInfo info(notePath);
            const qint64 size = info.size();
            if (!info.isFile() || info.isSymLink() || size > maxNoteSize ||
                size > maxBytes - bytes || !noteFolder.isNotePathAllowed(notePath)) {
                return false;
            }
            // A rename can drop the watch and preserve the file's metadata.
            // Rebuild to restore the watch, but still compare the file contents.
            if (!watchedFiles.contains(notePath)) {
                matches = false;
            }
            bytes += size;
            QFile file(notePath);
            if (!file.open(Utils::Misc::getNoteFileOpenFlags())) {
                return false;
            }
            QTextStream stream(&file);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
            stream.setCodec("UTF-8");
#endif
            // Compare contents even when size and mtime match. For a dirty current
            // note, use the editor baseline instead of the unsaved text in the index.
            const QString indexedText = dirty ? QString() : note.getNoteText();
            const qint64 readLimit = dirty ? size + 1 : qint64(indexedText.size()) + 1;
            const QString text = stream.read(readLimit);
            if (file.error() != QFileDevice::NoError ||
                stream.status() == QTextStream::ReadCorruptData) {
                return false;
            }
            const bool textMatches =
                dirty ? MainWindow::noteTextHash(text) == _mainWindow->_currentNoteTextHash
                      : text == indexedText;
            if (!textMatches || !stream.atEnd()) {
                changedNotePaths.insert(root.relativeFilePath(notePath));
                matches = false;
            }
            if (info.lastModified() != note.getFileLastModified()) {
                matches = false;
            }
        }
    }
    return matches;
}

void NoteIndexManager::noteFolderDatabaseWasModified() {
    if (shouldIgnoreExternalNoteFolderChanges() || _watchedNoteFolderDatabasePath.isEmpty()) {
        return;
    }

    if (_noteFolderDatabaseCheckPending) {
        return;
    }

    _noteFolderDatabaseCheckPending = true;
    const QString path = _watchedNoteFolderDatabasePath;
    QTimer::singleShot(500, this, [this, path]() {
        _noteFolderDatabaseCheckPending = false;
        if (path == _watchedNoteFolderDatabasePath && !shouldIgnoreExternalNoteFolderChanges()) {
            checkNoteFolderDatabaseChange();
        }
    });
}

void NoteIndexManager::checkNoteFolderDatabaseChange() {
    const QString path = _watchedNoteFolderDatabasePath;
    if (!QFile::exists(path)) {
        return;
    }

    // Sync clients like Nextcloud replace the file by renaming a download over
    // it. The open SQLite connection and the file watcher both keep using the
    // old, unlinked file, and data_version never changes, so compare the file
    // identity to detect that.
    const QString currentFileId = fileIdentity(path);
    const bool replaced = !currentFileId.isEmpty() && !_noteFolderDatabaseFileId.isEmpty() &&
                          currentFileId != _noteFolderDatabaseFileId;
    if (replaced) {
        qDebug() << __func__ << " - note folder database was replaced: " << path;

        if (!reopenNoteFolderDatabase()) {
            return;
        }

        // Re-add the path so the watcher follows the new file
        _mainWindow->noteDirectoryWatcher.removePath(path);
        noteDirectoryWatcherAddPath(path);
    } else if (!_mainWindow->noteDirectoryWatcher.files().contains(path)) {
        noteDirectoryWatcherAddPath(path);
    }

    // data_version changes when another process commits to the file in place,
    // but not for our own writes
    const qint64 version = noteFolderDatabaseDataVersion();
    if (version < 0) {
        return;
    }

    const bool changed = replaced || (_noteFolderDatabaseDataVersion >= 0 &&
                                      version != _noteFolderDatabaseDataVersion);
    _noteFolderDatabaseDataVersion = version;
    if (changed) {
        qDebug() << __func__ << " - note folder database was modified externally";

        // Tag links and colors in the note tree, tag tree, and current note all
        // come from the note-folder database.
        loadNoteDirectoryList();
        _mainWindow->showStatusBarMessage(tr("Notes database reloaded after external change"),
                                          QStringLiteral("🔄"), 5000);
    }
}

/**
 * Reopens the note folder database connection and stores a new change baseline
 */
bool NoteIndexManager::reopenNoteFolderDatabase() {
    if (!DatabaseService::createNoteFolderConnection()) {
        return false;
    }

    storeNoteFolderDatabaseBaseline();
    return true;
}

/**
 * Stores the file identity and data_version of the open note folder database
 * to compare them when the database file changes
 */
void NoteIndexManager::storeNoteFolderDatabaseBaseline() {
    _noteFolderDatabaseFileId = fileIdentity(DatabaseService::getNoteFolderDatabasePath());
    _noteFolderDatabaseDataVersion = noteFolderDatabaseDataVersion();
}

/**
 * Returns SQLite's data_version of the note folder database connection or -1
 */
qint64 NoteIndexManager::noteFolderDatabaseDataVersion() {
    QSqlQuery query(DatabaseService::getNoteFolderDatabase());
    if (!query.exec(QStringLiteral("PRAGMA data_version")) || !query.next()) {
        return -1;
    }

    const qint64 version = query.value(0).toLongLong();
    query.finish();
    return version;
}

/**
 * Returns an identity of the file at path that changes if the file is replaced
 * (device and inode), or an empty string if it can't be determined
 */
QString NoteIndexManager::fileIdentity(const QString &path) {
#ifdef Q_OS_UNIX
    struct stat fileStat;
    if (::stat(QFile::encodeName(path).constData(), &fileStat) == 0) {
        return QString::number(static_cast<quint64>(fileStat.st_dev)) + QLatin1Char(':') +
               QString::number(static_cast<quint64>(fileStat.st_ino));
    }
#else
    // Windows doesn't allow replacing the database file while SQLite has it open
    Q_UNUSED(path)
#endif

    return {};
}

/**
 * Returns a signature of the entries in the note folder root, leaving out the
 * note folder database and its SQLite / sync client temporary files, to tell
 * database-only changes apart from changes that need a re-index
 */
QString NoteIndexManager::noteFolderRootSignature() const {
    const QString notePath =
        Utils::Misc::removeIfEndsWith(_mainWindow->notesPath, QDir::separator());
    const QString databaseFileName =
        QFileInfo(DatabaseService::getNoteFolderDatabasePath()).fileName();
    const QString hiddenDatabaseFileName = QLatin1Char('.') + databaseFileName;

    // Hidden files aren't indexed as notes, but hidden folders are
    const QFileInfoList entries = QDir(notePath).entryInfoList(
        QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden | QDir::System, QDir::Name);

    QStringList parts;
    parts.reserve(entries.count());
    for (const QFileInfo &entry : entries) {
        const QString name = entry.fileName();

        // Covers notes.sqlite, -journal, -wal, -shm and temporary downloads
        // of sync clients like ".notes.sqlite.~1a2b3c"
        if (name.startsWith(databaseFileName) || name.startsWith(hiddenDatabaseFileName)) {
            continue;
        }

        if (entry.isDir()) {
            parts << QStringLiteral("d:") + name;
            continue;
        }

        if (entry.isHidden()) {
            continue;
        }

        // The file identity changes if a sync client renames a new version
        // over a note while preserving its timestamp
        parts << QStringLiteral("f:") + name + QLatin1Char(':') + QString::number(entry.size()) +
                     QLatin1Char(':') + QString::number(entry.lastModified().toMSecsSinceEpoch()) +
                     QLatin1Char(':') + fileIdentity(entry.absoluteFilePath());
    }

    return parts.join(QLatin1Char('\n'));
}

void NoteIndexManager::storeUpdatedNotesToDisk() {
    // Don't disconnect the watcher on an idle autosave tick.
    if (!Note::hasDirtyNotes()) {
        return;
    }

    // disconnect the watcher before saving on disk
    FileWatchDisabler disable(_mainWindow);

    const QString oldNoteName = _mainWindow->currentNote.getName();

    // For some reason this->noteDirectoryWatcher gets an event from this.
    // I didn't find another solution than to wait yet.
    // All flushing and syncing didn't help.
    bool currentNoteChanged = false;
    bool noteWasRenamed = false;
    bool currentNoteTextChanged = false;

    // The modal dialog processes autosave timers. An index rebuild can have
    // refreshed the checksum, so don't rely on it to protect the file here.
    // Leave this note dirty until the choice is made, but still save other notes.
    // Qt5 can leave the dialog visible after its event loop exits during shutdown.
    const bool skipCurrentNote =
        _mainWindow->_noteDiffDialogExecuting && _mainWindow->isNoteDiffDialogOpen();

    // currentNote will be set by this method if the filename has changed
    const int count =
        Note::storeDirtyNotesToDisk(_mainWindow->currentNote, &currentNoteChanged, &noteWasRenamed,
                                    &currentNoteTextChanged, skipCurrentNote);

    if (count > 0) {
        emit noteIndexChanged();
        _mainWindow->_noteViewNeedsUpdate = true;

        MetricsService::instance()->sendEventIfEnabled(
            QStringLiteral("note/notes/stored"), QStringLiteral("note"),
            QStringLiteral("notes stored"), QString::number(count) + QStringLiteral(" notes"),
            count);

        qDebug() << __func__ << " - 'count': " << count;

        _mainWindow->showStatusBarMessage(tr("Stored %n note(s) to disk", "", count),
                                          QStringLiteral("💾"), 3000);

        if (currentNoteChanged) {
            // strip trailing spaces of the current note (if enabled)
            if (SettingsService().value(QStringLiteral("Editor/removeTrailingSpaces")).toBool()) {
                const bool wasStripped = _mainWindow->currentNote.stripTrailingSpaces(
                    _mainWindow->activeNoteTextEdit()->textCursor().position());

                if (wasStripped) {
                    qDebug() << __func__ << " - 'wasStripped'";

                    // updating the current note text is disabled because it
                    // moves the cursor to the top
                    //                    const QSignalBlocker blocker2(activeNoteTextEdit());
                    //                    Q_UNUSED(blocker2)
                    //                    setNoteTextFromNote(&currentNote);
                }
            }

            if (currentNoteTextChanged) {
                // reload the current note if we had to change it during a note rename
                _mainWindow->reloadCurrentNoteByNoteId(true);
            }

            // just to make sure everything is up-to-date
            _mainWindow->currentNote.refetch();

            // create a hash of the text of the current note to be able if it
            // was modified outside of QOwnNotes
            _mainWindow->updateCurrentNoteTextHash();
            if (!_mainWindow->currentNote.getHasDirtyData()) {
                _ui->noteTextEdit->document()->setModified(false);
            }

            _ui->noteTextEdit->setMarkdownLspDocumentPath(
                _mainWindow->currentNote.fullNoteFilePath(), _ui->noteTextEdit->toPlainText());

            _mainWindow->_noteFilePathLabel->updateText();

            if (oldNoteName != _mainWindow->currentNote.getName()) {
                // just to make sure the window title is set correctly
                _mainWindow->updateWindowTitle();

                // update current tab name
                _mainWindow->updateCurrentTabData(_mainWindow->currentNote);
            }
        }

        if (noteWasRenamed) {
            // reload the directory list if note name has changed
            loadNoteDirectoryList();
        }

        _mainWindow->updateNoteGraphicsView();
    }
}

/**
 * Shows alerts for calendar items with an alarm date in the current minute
 * Also checks for expired note crypto keys
 */
void NoteIndexManager::frequentPeriodicChecker() {
    CalendarItem::alertTodoReminders();
    // An open decrypted editor needs its password for subsequent autosaves, even after inactivity.
    // Expire it normally once the user leaves the unlocked editor.
    Note::expireCryptoKeys(
        _ui->encryptedNoteTextEdit->isHidden() ? -1 : _mainWindow->currentNote.getId());

    if (QDateTime::currentDateTime().addSecs(-1200) >= _mainWindow->_lastHeartbeat) {
        _mainWindow->_lastHeartbeat = QDateTime::currentDateTime();
        MetricsService::instance()->sendHeartbeat();
    }

    SettingsService settings;
    QDateTime lastUpdateCheck = settings.value(QStringLiteral("LastUpdateCheck")).toDateTime();
    if (!lastUpdateCheck.isValid()) {
        // set the LastUpdateCheck if it wasn't set
        settings.setValue(QStringLiteral("LastUpdateCheck"), QDateTime::currentDateTime());
    } else if (lastUpdateCheck.addSecs(3600) <= QDateTime::currentDateTime()) {
        // check for updates every 1h
        _mainWindow->updateService->checkForUpdates(UpdateService::Periodic);
    }
}

/**
 * Activates or deactivates a workaround for the ill behaving directory watcher
 *
 * @param isNotesDirectoryWasModifiedDisabled
 * @param alsoHandleNotesWereModified
 */
void NoteIndexManager::directoryWatcherWorkaround(bool isNotesDirectoryWasModifiedDisabled,
                                                  bool alsoHandleNotesWereModified) {
    if (!isNotesDirectoryWasModifiedDisabled) {
        Utils::Misc::waitMsecs(200);
    }

    _mainWindow->_isNotesDirectoryWasModifiedDisabled = isNotesDirectoryWasModifiedDisabled;

    if (alsoHandleNotesWereModified) {
        _mainWindow->_isNotesWereModifiedDisabled = isNotesDirectoryWasModifiedDisabled;
    }
}

bool NoteIndexManager::noteDirectoryWatcherAddPath(const QString &path) {
    if (shouldIgnoreExternalNoteFolderChanges()) {
        return true;
    }

    const bool result = _mainWindow->noteDirectoryWatcher.addPath(path);

    if (!result) {
        qDebug() << "Failed to add path to directory watcher: " << path;
    }

    return result;
}

bool NoteIndexManager::shouldIgnoreExternalNoteFolderChanges() const {
    return SettingsService().value(QStringLiteral("ignoreAllExternalNoteFolderChanges")).toBool();
}

void NoteIndexManager::connectFileWatcher(bool delayed) {
    // Changes while the watcher was disconnected were our own, so take them into
    // the baseline to not mistake them for external changes later
    if (!_watchedNoteFolderDatabasePath.isEmpty()) {
        _noteFolderRootSignature = noteFolderRootSignature();
    }

    if (!delayed) {
        connect(&_mainWindow->noteDirectoryWatcher, &QFileSystemWatcher::directoryChanged, this,
                &NoteIndexManager::notesDirectoryWasModified, Qt::UniqueConnection);
        connect(&_mainWindow->noteDirectoryWatcher, &QFileSystemWatcher::fileChanged, this,
                &NoteIndexManager::notesWereModified, Qt::UniqueConnection);
    } else {
        // In some cases, there are delayed signals coming in which we don't want to handle
        // so reconnect with delay
        QTimer::singleShot(300, this, [this] {
            if (!_watchedNoteFolderDatabasePath.isEmpty()) {
                _noteFolderRootSignature = noteFolderRootSignature();
            }

            connect(&_mainWindow->noteDirectoryWatcher, &QFileSystemWatcher::directoryChanged, this,
                    &NoteIndexManager::notesDirectoryWasModified, Qt::UniqueConnection);
            connect(&_mainWindow->noteDirectoryWatcher, &QFileSystemWatcher::fileChanged, this,
                    &NoteIndexManager::notesWereModified, Qt::UniqueConnection);
        });
    }
}
