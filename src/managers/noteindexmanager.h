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

#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>

class MainWindow;
struct StartupTiming;

namespace Ui {
class MainWindow;
}

class NoteIndexManager : public QObject {
    Q_OBJECT

   public:
    explicit NoteIndexManager(MainWindow *mainWindow, Ui::MainWindow *ui,
                              QObject *parent = nullptr);

    bool buildNotesIndex(int noteSubFolderId = 0, bool forceRebuild = false,
                         const QSet<QString> &changedNotePaths = {},
                         StartupTiming *startupTiming = nullptr);
    bool buildNotesIndexAndLoadNoteDirectoryList(bool forceBuild = false, bool forceLoad = false,
                                                 bool reloadTabs = true,
                                                 const QSet<QString> &changedNotePaths = {},
                                                 StartupTiming *startupTiming = nullptr);
    void loadNoteDirectoryList();
    void updateNoteDirectoryWatcher();
    void clearNoteDirectoryWatcher();
    void removeConflictedNotesDatabaseCopies();
    void storeUpdatedNotesToDisk();
    void frequentPeriodicChecker();
    void directoryWatcherWorkaround(bool isNotesDirectoryWasModifiedDisabled,
                                    bool alsoHandleNotesWereModified = false);
    bool noteDirectoryWatcherAddPath(const QString &path);
    void connectFileWatcher(bool delayed = false);

   signals:
    void noteIndexChanged();

   public slots:
    void notesWereModified(const QString &str);
    void notesDirectoryWasModified(const QString &str);

   private:
    bool shouldIgnoreExternalNoteFolderChanges() const;
    void noteFolderDatabaseWasModified();
    void checkNoteFolderDatabaseChange();
    bool reopenNoteFolderDatabase();
    void storeNoteFolderDatabaseBaseline();
    static qint64 noteFolderDatabaseDataVersion();
    static QString fileIdentity(const QString &path);
    QString noteFolderRootSignature() const;
    void scheduleDirectoryRecheck(const QString &path);
    void recheckChangedDirectories();
    bool subfolderMatchesIndex(const QString &path, QSet<QString> &changedNotePaths) const;
    void reloadAfterDirectoryChange(const QSet<QString> &changedNotePaths);

    MainWindow *_mainWindow;
    Ui::MainWindow *_ui;
    QString _watchedNoteFolderDatabasePath;
    // Entries of the note folder root, without the note folder database files
    QString _noteFolderRootSignature;
    // Device and inode of the database file the SQLite connection has open
    QString _noteFolderDatabaseFileId;
    qint64 _noteFolderDatabaseDataVersion = -1;
    bool _noteFolderDatabaseCheckPending = false;
    QTimer _directoryRecheckTimer;
    QElapsedTimer _directoryRecheckBatchAge;
    QSet<QString> _pendingDirectoryRechecks;
    QHash<QString, QByteArray> _watchedSubfolderIds;
    QString _directoryRecheckRoot;
    int _directoryRecheckFolderId = 0;
    bool _directoryReloadInProgress = false;
};
