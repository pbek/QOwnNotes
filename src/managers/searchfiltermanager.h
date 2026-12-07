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

#include <QList>
#include <QObject>
#include <QStringList>

class MainWindow;
class NoteFolder;
class QWidget;

namespace Ui {
class MainWindow;
}

class SearchFilterManager : public QObject {
    Q_OBJECT

   public:
    explicit SearchFilterManager(MainWindow *mainWindow, Ui::MainWindow *ui,
                                 QObject *parent = nullptr);

    void filterNotes(bool searchForText = true);
    void filterNotesByTag();
    void filterNotesByNoteSubFolders();
    void searchInNoteTextEdit(QString str);
    void doSearchInNote(QString searchText);
    void searchForSearchLineTextInNoteTextEdit();
    void jumpToNoteOrCreateNew(bool disableLoadNoteDirectoryList = false);
    void openOrCreateNote(const QString &title, bool disableLoadNoteDirectoryList = false);
    void storeSavedSearch();
    void initSavedSearchesCompleter();
    QWidget *createSearchPanel();

   public slots:
    void on_actionFind_notes_in_all_subfolders_triggered();
    void on_actionReplace_in_current_note_triggered();
    void on_action_Find_note_triggered();
    void on_searchLineEdit_textChanged(const QString &arg1);
    void on_searchLineEdit_returnPressed();
    void on_action_Find_text_in_note_triggered();

   private:
    struct SearchBookmark {
        QString name;
        QString query;
        // Store tag paths rather than reusable database IDs; an empty path means Untagged.
        QList<QStringList> tags;
        // Empty list means no subfolder filter; an empty path means the note folder root.
        QStringList subfolders;
    };

    void filterNotesBySearchLineEditText(bool searchInNote);
    SearchBookmark currentSearchBookmark() const;
    QStringList searchBookmarkFields(const SearchBookmark &bookmark) const;
    QString searchBookmarkSummary(const SearchBookmark &bookmark) const;
    static bool canBookmarkSearch(const SearchBookmark &bookmark);
    static QList<SearchBookmark> searchBookmarks(const NoteFolder &folder);
    static void storeSearchBookmarks(NoteFolder folder, const QList<SearchBookmark> &bookmarks);
    QString promptForBookmarkName(QWidget *parent, const SearchBookmark &bookmark,
                                  const QList<SearchBookmark> &bookmarks, int row = -1);
    void manageSearchBookmarks(const NoteFolder &folder);
    void openSearchBookmark(const SearchBookmark &bookmark);

    MainWindow *_mainWindow;
    Ui::MainWindow *_ui;
};
