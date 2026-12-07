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

#include "searchfiltermanager.h"

#include <entities/note.h>
#include <entities/notefolder.h>
#include <entities/notesubfolder.h>
#include <entities/tag.h>
#include <services/scriptingservice.h>
#include <services/settingsservice.h>
#include <utils/gui.h>
#include <utils/misc.h>
#include <widgets/htmlpreviewwidget.h>
#include <widgets/qownnotesmarkdowntextedit.h>

#include <QApplication>
#include <QCompleter>
#include <QCoreApplication>
#include <QDebug>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDockWidget>
#include <QFontMetrics>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QShortcut>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStyle>
#include <QToolButton>
#include <QTreeWidgetItem>
#include <QVariant>
#include <algorithm>
#include <utility>

#include "mainwindow.h"
#include "ui_mainwindow.h"

namespace {
template <typename FolderMatches>
void filterNoteTreeFolders(QTreeWidget *tree, FolderMatches folderMatches, bool expandMatches) {
    QVector<QTreeWidgetItem *> folders;
    for (QTreeWidgetItemIterator it(tree); *it; ++it) {
        if ((*it)->data(0, Qt::UserRole + 1) == MainWindow::FolderType) {
            folders.append(*it);
        }
    }

    // Filter children first so a visible descendant keeps all its ancestors visible.
    for (auto it = folders.crbegin(); it != folders.crend(); ++it) {
        auto *folder = *it;
        bool shouldShow = false;

        for (int i = 0; i < folder->childCount(); ++i) {
            if (!folder->child(i)->isHidden()) {
                shouldShow = true;
                break;
            }
        }

        shouldShow = shouldShow || folderMatches(folder->text(0));
        folder->setHidden(!shouldShow);

        if (shouldShow && expandMatches) {
            folder->setExpanded(true);
        }
    }
}

void restoreTreeSelection(QTreeWidget *tree, const QList<QTreeWidgetItem *> &items) {
    const QSignalBlocker blocker(tree);
    tree->clearSelection();
    tree->setCurrentItem(items.isEmpty() ? nullptr : items.constFirst(), 0,
                         QItemSelectionModel::NoUpdate);
    for (auto *item : items) {
        item->setSelected(true);
    }
    if (!items.isEmpty()) {
        tree->scrollToItem(items.constFirst());
    }
}

int bookmarkMessage(QWidget *parent, QMessageBox::Icon icon, const QString &title,
                    const QString &text, QMessageBox::StandardButtons buttons = QMessageBox::Ok) {
    QMessageBox box(icon, title, QString(), buttons, parent);
    box.setTextFormat(Qt::PlainText);
    box.setText(text);
    if (buttons.testFlag(QMessageBox::Cancel)) {
        box.setDefaultButton(QMessageBox::Cancel);
    }
    return box.exec();
}

bool confirmBookmarkChange(QWidget *parent, const QString &title, const QString &text,
                           const QString &acceptText) {
    QMessageBox box(QMessageBox::Question, title, QString(), QMessageBox::Cancel, parent);
    box.setTextFormat(Qt::PlainText);
    box.setText(text);
    auto *accept = box.addButton(acceptText, QMessageBox::AcceptRole);
    box.setDefaultButton(QMessageBox::Cancel);
    box.exec();
    return box.clickedButton() == accept;
}

// Prefers the active icon theme, but falls back to the bundled icon that matches the
// light or dark palette, so the icon stays visible on dark backgrounds
QIcon savedSearchIcon(const QString &name) {
    const bool dark = qApp->palette().color(QPalette::Button).lightness() < 128;
    const QString path = dark ? QStringLiteral(":/icons/breeze-dark-qownnotes/16x16/")
                              : QStringLiteral(":/icons/breeze-qownnotes/16x16/");
    return QIcon::fromTheme(name, QIcon(path + name + QStringLiteral(".svg")));
}

QIcon bookmarkIcon() { return savedSearchIcon(QStringLiteral("bookmarks")); }

void addDialogHeading(const QString &title, const QString &description, QWidget *parent,
                      QVBoxLayout *layout) {
    auto *heading = new QLabel(title, parent);
    heading->setTextFormat(Qt::PlainText);
    Utils::Gui::setSectionHeaderFont(heading);
    layout->addWidget(heading);

    auto *subtitle = new QLabel(description, parent);
    subtitle->setTextFormat(Qt::PlainText);
    subtitle->setWordWrap(true);
    Utils::Gui::setMutedTextColor(subtitle);
    layout->addWidget(subtitle);
    layout->addSpacing(6);
}

struct SummaryCard {
    QFrame *frame = nullptr;
    QList<QLabel *> values;
};

// Shows the query and filters of a saved search as labeled rows in a framed card
SummaryCard createSummaryCard(QWidget *parent) {
    SummaryCard card;
    card.frame = new QFrame(parent);
    card.frame->setFrameShape(QFrame::StyledPanel);
    card.frame->setFrameShadow(QFrame::Plain);
    auto *form = new QFormLayout(card.frame);
    form->setContentsMargins(14, 12, 14, 12);
    form->setHorizontalSpacing(18);
    form->setVerticalSpacing(8);
    form->setLabelAlignment(Qt::AlignLeft | Qt::AlignTop);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    form->setRowWrapPolicy(QFormLayout::DontWrapRows);
    const QStringList labels{SearchFilterManager::tr("Search text"),
                             SearchFilterManager::tr("Tags"),
                             SearchFilterManager::tr("Subfolders")};
    for (const QString &text : labels) {
        auto *label = new QLabel(text, card.frame);
        Utils::Gui::setMutedTextColor(label);
        auto *value = new QLabel(card.frame);
        value->setTextFormat(Qt::PlainText);
        value->setWordWrap(true);
        value->setTextInteractionFlags(Qt::TextSelectableByMouse);
        value->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        form->addRow(label, value);
        card.values.append(value);
    }
    return card;
}

void setSummaryCard(const SummaryCard &card, const QStringList &fields) {
    const QStringList placeholders{SearchFilterManager::tr("Any text"),
                                   SearchFilterManager::tr("Any tag"),
                                   SearchFilterManager::tr("All subfolders")};
    for (int i = 0; i < card.values.size(); ++i) {
        auto *value = card.values.at(i);
        const bool empty = fields.value(i).isEmpty();
        value->setText(empty ? placeholders.at(i) : fields.at(i));
        // Placeholders are italic and softened so they read as "no filter". The color is
        // blended from the palette, because the disabled text color can be almost
        // invisible in dark color schemes.
        QFont font = value->font();
        font.setItalic(empty);
        value->setFont(font);
        QPalette palette = card.frame->palette();
        if (empty) {
            const QColor text = palette.color(QPalette::WindowText);
            const QColor background = palette.color(QPalette::Window);
            palette.setColor(QPalette::WindowText,
                             QColor((text.red() * 3 + background.red() * 2) / 5,
                                    (text.green() * 3 + background.green() * 2) / 5,
                                    (text.blue() * 3 + background.blue() * 2) / 5));
        }
        value->setPalette(palette);
    }
}
}    // namespace

SearchFilterManager::SearchFilterManager(MainWindow *mainWindow, Ui::MainWindow *ui,
                                         QObject *parent)
    : QObject(parent), _mainWindow(mainWindow), _ui(ui) {}

/**
 * Does the note filtering
 */
void SearchFilterManager::filterNotes(bool searchForText) {
    _ui->noteTreeWidget->scrollToTop();

    // filter the notes by text in the search line edit
    filterNotesBySearchLineEditText(searchForText);

    if (NoteFolder::isCurrentShowSubfolders() && !_mainWindow->_showNotesFromAllNoteSubFolders) {
        // filter the notes by note sub folder
        filterNotesByNoteSubFolders();
    }

    filterNotesByTag();

    if (searchForText) {
        // let's highlight the text from the search line edit
        searchForSearchLineTextInNoteTextEdit();

        // prevent that the last occurrence of the search term is found
        // first, instead the first occurrence should be found first
        _ui->noteTextEdit->searchWidget()->doSearchDown();
    }
}

/**
 * Does the note filtering by text in the search line edit
 */
void SearchFilterManager::filterNotesBySearchLineEditText(bool searchInNote) {
    const QString searchText = _ui->searchLineEdit->text();

    QTreeWidgetItemIterator it(_ui->noteTreeWidget);
    _ui->noteTreeWidget->setColumnCount(1);

    // Search notes when at least 2 characters were entered
    if (searchText.size() >= 2) {
        if (searchInNote) {
            // open search dialog
            doSearchInNote(searchText);
        }

        // Search all candidates first when the subfolder filter spans multiple folders.
        const bool searchAllFolders = NoteFolder::isCurrentNoteTreeEnabled() ||
                                      _mainWindow->_showNotesFromAllNoteSubFolders ||
                                      NoteSubFolder::isNoteSubfoldersPanelShowNotesRecursively() ||
                                      (NoteFolder::isCurrentShowSubfolders() &&
                                       _ui->noteSubFolderTreeWidget->selectedItems().size() > 1);
        const bool ignoreAccents = Utils::Misc::isSearchIgnoreAccentsEnabled();
        QVector<int> noteIdList = Note::searchInNotes(searchText, searchAllFolders, -1,
                                                      QStringLiteral("memory"), ignoreAccents);

        int columnWidth = _ui->noteTreeWidget->columnWidth(0);
        _ui->noteTreeWidget->setColumnCount(2);
        int maxWidth = 0;
        const QVector<NoteSearchTerm> searchTerms =
            Note::buildSearchTermList(searchText, ignoreAccents);
        const SettingsService settings;
        const bool showMatches = settings.value(QStringLiteral("showMatches"), true).toBool();
        const auto folderMatchesSearch = [&searchTerms](const QString &folderName) {
            for (const NoteSearchTerm &searchTerm : searchTerms) {
                if (Note::textMatchesSearchTerm(folderName, searchTerm)) {
                    return true;
                }
            }

            return false;
        };

        while (*it) {
            QTreeWidgetItem *item = *it;

            // skip note folders (if they are also shown in the note list)
            if (item->data(0, Qt::UserRole + 1) != MainWindow::NoteType) {
                ++it;
                continue;
            }

            const int noteId = item->data(0, Qt::UserRole).toInt();
            bool isHidden = noteIdList.indexOf(noteId) < 0;

            // hide all filtered notes
            item->setHidden(isHidden);

            // count occurrences of search terms in notes
            if (!isHidden && showMatches) {
                const Note note = Note::fetch(noteId);
                item->setForeground(1, QColor(Qt::gray));
                int count = 0;

                for (const NoteSearchTerm &searchTerm : searchTerms) {
                    count += note.countSearchTextInNote(searchTerm);
                }

                const QString text = QString::number(count);
                item->setText(1, text);

                const QString &toolTipText =
                    searchTerms.count() == 1 ? tr("Found <strong>%n</strong> occurrence(s) of "
                                                  "<strong>%1</strong>",
                                                  "", count)
                                                   .arg(searchText)
                                             : tr("Found <strong>%n</strong> occurrence(s) of any "
                                                  "term of <strong>%1</strong>",
                                                  "", count)
                                                   .arg(searchText);
                item->setToolTip(1, toolTipText);

                // calculate the size of the search count column
                QFontMetrics fm(item->font(1));

#if QT_VERSION < QT_VERSION_CHECK(5, 11, 0)
                maxWidth = std::max(maxWidth, fm.width(text));
#else
                maxWidth = std::max(maxWidth, fm.horizontalAdvance(text));
#endif
            }

            ++it;
        }

        if (NoteFolder::isCurrentNoteTreeEnabled()) {
            filterNoteTreeFolders(_ui->noteTreeWidget, folderMatchesSearch, true);
        }

        // resize the column 0, so we can see the search counts
        columnWidth = std::max(10, columnWidth - maxWidth - 5);
        //        _ui->noteTreeWidget->resizeColumnToContents(1);
        _ui->noteTreeWidget->setColumnWidth(0, columnWidth);
        _ui->noteTreeWidget->setColumnWidth(1, maxWidth);
    } else {
        // otherwise show all items
        while (*it) {
            (*it)->setHidden(false);
            ++it;
        }
    }
}

/**
 * Opens the search widget in the current note and searches for all
 * occurrences of the words in the search text
 *
 * @param searchText
 */
void SearchFilterManager::doSearchInNote(QString searchText) {
    const QVector<NoteSearchTerm> searchTerms =
        Note::buildSearchTermList(searchText, Utils::Misc::isSearchIgnoreAccentsEnabled());
    if (searchTerms.isEmpty()) {
        return;
    }

    // Accent-insensitive search terms need a regular expression to also find
    // the accented variants of the letters
    if (searchTerms.count() > 1 || searchTerms.constFirst().wholeWord ||
        searchTerms.constFirst().accentInsensitive) {
        QStringList patterns;
        patterns.reserve(searchTerms.count());
        for (const NoteSearchTerm &searchTerm : searchTerms) {
            patterns.append(Note::searchTermRegularExpression(searchTerm));
        }
        QString localSearchTerm =
            QStringLiteral("(") + patterns.join(QStringLiteral("|")) + QStringLiteral(")");
#if (QT_VERSION >= QT_VERSION_CHECK(5, 13, 0))
        localSearchTerm.prepend(QStringLiteral("(*UCP)"));
#endif
        _mainWindow->activeNoteTextEdit()->doSearch(
            localSearchTerm, QPlainTextEditSearchWidget::RegularExpressionMode);
    } else {
        searchText = searchTerms.constFirst().text;
        _mainWindow->activeNoteTextEdit()->doSearch(searchText);
    }
}

/**
 * Does the note filtering by tags
 */
void SearchFilterManager::filterNotesByTag() {
    if (!_mainWindow->isTagsEnabled()) {
        return;    // do nothing
    }

    const int tagId = Tag::activeTagId();
    if (tagId == Tag::AllNotesId) {
        return;
    }

    const bool noteTreeEnabled = NoteFolder::isCurrentNoteTreeEnabled();
    QVector<int> noteIdList;

    switch (tagId) {
        case Tag::AllUntaggedNotesId:
            // get all note names that are not tagged
            noteIdList = Note::fetchAllNotTaggedIds();
            break;
        default:
            // check for multiple active;
            const auto selectedItems = _ui->tagTreeWidget->selectedItems();
            QVector<int> tagIds;
            Tag activeTag;

            if (selectedItems.count() > 1) {
                tagIds.reserve(selectedItems.count());
                for (auto *i : selectedItems) {
                    const int id = i->data(0, Qt::UserRole).toInt();
                    tagIds << id;
                }
            } else {
                // check if there is an active tag
                activeTag = Tag::activeTag();
                if (!activeTag.isFetched()) {
                    return;
                }
                tagIds << activeTag.getId();
            }

            QVector<int> tagIdList;
            if (Tag::isTaggingShowNotesRecursively()) {
                tagIdList.reserve(tagIds.count());
                for (const int tId : Utils::asConst(tagIds)) {
                    tagIdList << Tag::fetchTagIdsRecursivelyByParentId(tId);
                }
            } else {
                tagIdList = std::move(tagIds);
            }

            qDebug() << __func__ << " - 'tags': " << tagIds;

            const auto selectedFolderItems = _ui->noteSubFolderTreeWidget->selectedItems();

            const bool showNotesFromAllNoteSubFolders =
                noteTreeEnabled || _mainWindow->_showNotesFromAllNoteSubFolders;
            noteIdList.reserve(tagIdList.count() * 2);
            if (!noteTreeEnabled && selectedFolderItems.count() > 1) {
                for (const int tagId_ : Utils::asConst(tagIdList)) {
                    for (const QTreeWidgetItem *i : selectedFolderItems) {
                        const int id = i->data(0, Qt::UserRole).toInt();
                        const NoteSubFolder folder = NoteSubFolder::fetch(id);

                        noteIdList << Tag::fetchAllLinkedNoteIdsForFolder(
                            tagId_, folder, showNotesFromAllNoteSubFolders);
                    }
                }
            } else {
                for (const int tagId_ : Utils::asConst(tagIdList)) {
                    noteIdList << Tag::fetchAllLinkedNoteIds(tagId_,
                                                             showNotesFromAllNoteSubFolders);
                }
            }
            break;
    }

    qDebug() << __func__ << " - 'noteIdList': " << noteIdList;

    // omit the already hidden notes
    QTreeWidgetItemIterator it(_ui->noteTreeWidget, QTreeWidgetItemIterator::NotHidden);

    // Only hide notes that passed the other filters.
    while (*it) {
        if ((*it)->data(0, Qt::UserRole + 1) != MainWindow::NoteType) {
            ++it;
            continue;
        }

        if (!noteIdList.contains((*it)->data(0, Qt::UserRole).toInt())) {
            (*it)->setHidden(true);
        }

        ++it;
    }

    if (noteTreeEnabled) {
        filterNoteTreeFolders(_ui->noteTreeWidget, [](const QString &) { return false; }, false);
    }
}

/**
 * Does the note filtering by note sub folders
 */
void SearchFilterManager::filterNotesByNoteSubFolders() {
    const auto selectedItems = _ui->noteSubFolderTreeWidget->selectedItems();

    // get all the folder ids
    QVector<int> selectedNoteSubFolderIds;
    selectedNoteSubFolderIds.reserve(selectedItems.count());
    if (selectedItems.count() > 1) {
        for (QTreeWidgetItem *i : selectedItems) {
            selectedNoteSubFolderIds << i->data(0, Qt::UserRole).toInt();
        }
    } else {
        selectedNoteSubFolderIds << NoteSubFolder::activeNoteSubFolderId();
    }

    QVector<int> noteSubFolderIds;
    noteSubFolderIds.reserve(selectedNoteSubFolderIds.count());
    // check if the notes should be viewed recursively
    if (NoteSubFolder::isNoteSubfoldersPanelShowNotesRecursively()) {
        for (int subFolId : Utils::asConst(selectedNoteSubFolderIds)) {
            noteSubFolderIds << NoteSubFolder::fetchIdsRecursivelyByParentId(subFolId);
        }
    } else {
        noteSubFolderIds << selectedNoteSubFolderIds;
    }

    qDebug() << __func__ << " - 'noteSubFolderIds': " << noteSubFolderIds;

    // get the notes from the subfolders
    QVector<int> noteIdList;
    noteIdList.reserve(noteSubFolderIds.count());
    for (int noteSubFolderId : Utils::asConst(noteSubFolderIds)) {
        // get all notes of a note sub folder
        noteIdList << Note::fetchAllIdsByNoteSubFolderId(noteSubFolderId);
    }

    // omit the already hidden notes
    QTreeWidgetItemIterator it(_ui->noteTreeWidget, QTreeWidgetItemIterator::NotHidden);

    // loop through all visible notes
    while (*it) {
        // hide all notes that are not in the note sub folder
        if (!noteIdList.contains((*it)->data(0, Qt::UserRole).toInt())) {
            (*it)->setHidden(true);
        }
        ++it;
    }
}

/**
 * Highlights all occurrences of str in the note text edit and does a "in note
 * search"
 */
void SearchFilterManager::searchInNoteTextEdit(QString str) {
    QList<QTextEdit::ExtraSelection> extraSelections;
    QList<QTextEdit::ExtraSelection> extraSelections2;
    QList<QTextEdit::ExtraSelection> extraSelections3;

    // Highlight occurrences when at least 2 characters were entered
    if (str.size() >= 2) {
        // do an in-note search
        doSearchInNote(str);
        _ui->noteTextEdit->moveCursor(QTextCursor::Start);
#ifndef USE_QLITEHTML
        _ui->noteTextView->moveCursor(QTextCursor::Start);
#endif
        _ui->encryptedNoteTextEdit->moveCursor(QTextCursor::Start);
        const QColor color = QColor(0, 180, 0, 100);

        const QVector<NoteSearchTerm> searchTerms =
            Note::buildSearchTermList(str, Utils::Misc::isSearchIgnoreAccentsEnabled());

        if (!searchTerms.isEmpty()) {
            QStringList patterns;
            patterns.reserve(searchTerms.count());
            for (const NoteSearchTerm &searchTerm : searchTerms) {
                patterns.append(Note::searchTermRegularExpression(searchTerm));
            }
#if (QT_VERSION >= QT_VERSION_CHECK(5, 13, 0))
            const QRegularExpression regExp(
                QLatin1Char('(') + patterns.join(QLatin1String("|")) + QLatin1Char(')'),
                QRegularExpression::CaseInsensitiveOption |
                    QRegularExpression::UseUnicodePropertiesOption);
#else
            const QRegExp regExp(
                QLatin1String("(") + patterns.join(QLatin1String("|")) + QLatin1String(")"),
                Qt::CaseInsensitive);
#endif
            while (_ui->noteTextEdit->find(regExp)) {
                QTextEdit::ExtraSelection extra = QTextEdit::ExtraSelection();
                extra.format.setBackground(color);

                extra.cursor = _ui->noteTextEdit->textCursor();
                extraSelections.append(extra);
            }

            // TODO:
#ifdef USE_QLITEHTML
            const bool hasAccentInsensitiveSearch = std::any_of(
                searchTerms.cbegin(), searchTerms.cend(),
                [](const NoteSearchTerm &searchTerm) { return searchTerm.accentInsensitive; });

            if (hasAccentInsensitiveSearch) {
                // Only accent-insensitive searches use a regular expression,
                // so the other searches keep their previous behavior
                const QRegularExpression previewRegExp(
                    QLatin1Char('(') + patterns.join(QLatin1String("|")) + QLatin1Char(')'),
                    QRegularExpression::CaseInsensitiveOption |
                        QRegularExpression::UseUnicodePropertiesOption);
                _mainWindow->_notePreviewWidget->findText(previewRegExp, QTextDocument::FindFlags(),
                                                          true);
            } else if (searchTerms.count() == 1) {
                const NoteSearchTerm &searchTerm = searchTerms.constFirst();
                const QTextDocument::FindFlags findFlags = searchTerm.wholeWord
                                                               ? QTextDocument::FindWholeWords
                                                               : QTextDocument::FindFlags();
                _mainWindow->_notePreviewWidget->findText(searchTerm.text, findFlags, true);
            } else {
                _mainWindow->_notePreviewWidget->findText(
                    str, QTextDocument::FindFlag::FindWholeWords, true);
            }
#else
            while (_ui->noteTextView->find(regExp)) {
                QTextEdit::ExtraSelection extra = QTextEdit::ExtraSelection();
                extra.format.setBackground(color);

                extra.cursor = _ui->noteTextView->textCursor();
                extraSelections2.append(extra);
            }
#endif
            while (_ui->encryptedNoteTextEdit->find(regExp)) {
                QTextEdit::ExtraSelection extra = QTextEdit::ExtraSelection();
                extra.format.setBackground(color);

                extra.cursor = _ui->encryptedNoteTextEdit->textCursor();
                extraSelections3.append(extra);
            }
        }
    }

    _ui->noteTextEdit->setExtraSelections(extraSelections);
#ifndef USE_QLITEHTML
    _ui->noteTextView->setExtraSelections(extraSelections2);
#endif
    _ui->encryptedNoteTextEdit->setExtraSelections(extraSelections3);
}

/**
 * highlights all occurrences of the search line text in the note text edit
 */
void SearchFilterManager::searchForSearchLineTextInNoteTextEdit() {
    QString searchString = _ui->searchLineEdit->text();

    if (searchString.isEmpty()) {
        _mainWindow->activeNoteTextEdit()->searchWidget()->close();
    } else {
        searchInNoteTextEdit(std::move(searchString));
    }
}

/**
 * Jumps to found note or create a new one if not found
 */
void SearchFilterManager::jumpToNoteOrCreateNew(bool disableLoadNoteDirectoryList) {
    // ignore if `return` was pressed in the completer
    if (_mainWindow->_searchLineEditFromCompleter) {
        _mainWindow->_searchLineEditFromCompleter = false;
        return;
    }

    const QString text = _ui->searchLineEdit->text().trimmed();

    // prevent creation of broken note text files
    if (text.isEmpty()) {
        return;
    }

    // add the current search text to the saved searches
    storeSavedSearch();

    // clear search line edit so all notes will be viewed again and to prevent
    // a brief appearing of the note search widget when creating a new note
    // with action_New_note
    _ui->searchLineEdit->clear();

    openOrCreateNote(text, disableLoadNoteDirectoryList);
}

void SearchFilterManager::openOrCreateNote(const QString &title,
                                           bool disableLoadNoteDirectoryList) {
    const QSignalBlocker blocker(_mainWindow->noteDirectoryWatcher);

    // first let us search for the entered text
    Note note = Note::fetchByName(title);

    // if we can't find a note we create a new one
    bool createdNewNote = false;
    if (note.getId() == 0) {
        createdNewNote = true;

        // Allow note editing if it was disabled
        _mainWindow->allowNoteEditing();

        // check if a hook wants to set the text
        QString noteText = ScriptingService::instance()->callHandleNewNoteHeadlineHook(title);

        // check if a hook changed the text
        if (noteText.isEmpty()) {
            // fallback to the old text if no hook changed the text
            noteText = Note::createNoteHeader(title);
        } else {
            noteText.append(QLatin1String("\n\n"));
        }

        const NoteSubFolder noteSubFolder = NoteSubFolder::activeNoteSubFolder();
        const QString noteSubFolderPath = noteSubFolder.fullPath();

        note = Note();
        note.setName(title);
        note.setNoteText(noteText);
        note.setNoteSubFolderId(noteSubFolder.getId());
        ScriptingService::instance()->callNewNoteHook(note);
        note.store();

        // workaround when signal block doesn't work correctly
        _mainWindow->directoryWatcherWorkaround(true);

        // we even need a 2nd workaround because something triggers that the
        // note folder was modified
        _mainWindow->noteDirectoryWatcher.removePath(_mainWindow->notesPath);
        _mainWindow->noteDirectoryWatcher.removePath(noteSubFolderPath);

        // store the note to disk
        // if a tag is selected add the tag to the just created note
        const Tag tag = Tag::activeTag();
        if (tag.isFetched()) {
            tag.linkToNote(note);
        }

        const bool noteWasStored = note.storeNoteTextFileToDisk();
        _mainWindow->showStatusBarMessage(
            noteWasStored ? tr("Stored current note to disk")
                          : tr("Current note could not be stored to disk"),
            noteWasStored ? QStringLiteral("💾") : QStringLiteral("❌"), 3000);

        // Check if a name was set in a script
        // We need to do that in the end or the changed name will leak into the note filename
        const QString hookName = ScriptingService::instance()->callHandleNoteNameHook(&note);

        if (!hookName.isEmpty()) {
            note.setName(hookName);
            note.store();
        }

        {
            const QSignalBlocker blocker2(_ui->noteTreeWidget);
            Q_UNUSED(blocker2)

            // adds the note to the note tree widget
            _mainWindow->addNoteToNoteTreeWidget(note);
        }

        //        buildNotesIndex();
        if (!disableLoadNoteDirectoryList) {
            _mainWindow->loadNoteDirectoryList();
        }

        // fetch note new (because all the IDs have changed after
        // the buildNotesIndex()
        //        note.refetch();

        // add the file to the note directory watcher
        _mainWindow->noteDirectoryWatcherAddPath(note.fullNoteFilePath());

        // add the paths from the workaround
        _mainWindow->noteDirectoryWatcherAddPath(_mainWindow->notesPath);
        _mainWindow->noteDirectoryWatcherAddPath(noteSubFolderPath);

        // turn on the method again
        _mainWindow->directoryWatcherWorkaround(false);
    }

    // jump to the found or created note
    const bool openCreatedNotesInNewTab =
        SettingsService().value(QStringLiteral("noteSearchPanelOpenCreatedNotesInNewTab")).toBool();
    if (createdNewNote && openCreatedNotesInNewTab) {
        _mainWindow->openNoteInTab(note, true);
    } else {
        _mainWindow->setCurrentNote(std::move(note));
    }

    // hide the search widget after creating a new note
    _mainWindow->activeNoteTextEdit()->hideSearchWidget(true);

    // focus the note text edit and set the cursor correctly
    _mainWindow->focusNoteTextEdit();
}

/**
 * Adds the current search text to the saved searches
 */
void SearchFilterManager::storeSavedSearch() {
    SettingsService settings;

    if (!settings.value(QStringLiteral("enableSavedSearchesAutoCompletion"), false).toBool()) {
        return;
    }

    const QString text = _ui->searchLineEdit->text();
    // Only store searches with less than 30 characters to prevent clogging the settings
    if (!text.isEmpty() && text.length() < 30) {
        int noteFolderId = NoteFolder::currentNoteFolderId();
        QString settingsKey =
            QStringLiteral("savedSearches/noteFolder-") + QString::number(noteFolderId);
        QStringList savedSearches = settings.value(settingsKey).toStringList();

        // add the text to the saved searches
        savedSearches.prepend(text);

        // remove duplicate entries, `text` will remain at the top
        savedSearches.removeDuplicates();

        // only keep 100 searches
        while (savedSearches.count() > 100) {
            savedSearches.removeLast();
        }

        settings.setValue(settingsKey, savedSearches);

        // init the saved searches completer
        initSavedSearchesCompleter();
    }
}

/**
 * Initializes the saved searches completer
 */
void SearchFilterManager::initSavedSearchesCompleter() {
    const int noteFolderId = NoteFolder::currentNoteFolderId();
    QStringList savedSearches;
    SettingsService settings;

    if (settings.value(QStringLiteral("enableSavedSearchesAutoCompletion"), false).toBool()) {
        QString settingsKey =
            QStringLiteral("savedSearches/noteFolder-") + QString::number(noteFolderId);
        savedSearches = settings.value(settingsKey).toStringList();
    }

    // release the old completer
    auto *completer = _ui->searchLineEdit->completer();
    delete completer;

    // add the completer
    completer = new QCompleter(savedSearches, _ui->searchLineEdit);
    completer->setCaseSensitivity(Qt::CaseInsensitive);
    _ui->searchLineEdit->setCompleter(completer);

    // install event filter for the popup
    completer->popup()->installEventFilter(_mainWindow);
}

QWidget *SearchFilterManager::createSearchPanel() {
    auto *panel = new QWidget(_mainWindow);
    auto *layout = new QHBoxLayout(panel);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    layout->addWidget(_ui->searchLineEdit, 1);

    auto *button = new QToolButton(panel);
    button->setObjectName(QStringLiteral("savedSearchesButton"));
    button->setText(tr("Saved searches"));
    button->setToolTip(button->text());
    button->setAccessibleName(button->text());
    button->setIcon(bookmarkIcon());
    button->setPopupMode(QToolButton::InstantPopup);
    button->setAutoRaise(true);
    button->setFocusPolicy(Qt::StrongFocus);
    layout->addWidget(button);

    auto *menu = new QMenu(button);
    menu->setToolTipsVisible(true);
    button->setMenu(menu);
    connect(menu, &QMenu::aboutToShow, this, [this, menu] {
        menu->clear();
        const NoteFolder folder = NoteFolder::currentNoteFolder();
        const auto bookmarks = searchBookmarks(folder);
        const auto current = currentSearchBookmark();
        // Use the same icon as the "Save search" button, the thin bookmark-new
        // theme icon is hard to see in some icon themes
        auto *save = menu->addAction(
            savedSearchIcon(QStringLiteral("document-save")), tr("Save current search…"), this,
            [this, folder] {
                auto bookmark = currentSearchBookmark();
                // Suggest a name from the most specific part of the search
                bookmark.name = bookmark.query.trimmed();
                if (bookmark.name.isEmpty() && !bookmark.tags.isEmpty()) {
                    bookmark.name = bookmark.tags.constLast().isEmpty()
                                        ? tr("Untagged notes")
                                        : bookmark.tags.constLast().constLast();
                }
                if (bookmark.name.isEmpty() && !bookmark.subfolders.isEmpty()) {
                    bookmark.name = bookmark.subfolders.constLast().section(QLatin1Char('/'), -1);
                }
                auto entries = searchBookmarks(folder);
                bookmark.name = promptForBookmarkName(_mainWindow, bookmark, entries);
                if (!bookmark.name.isEmpty()) {
                    entries.append(bookmark);
                    storeSearchBookmarks(folder, entries);
                    _mainWindow->showStatusBarMessage(tr("Saved search “%1”").arg(bookmark.name),
                                                      QStringLiteral("🔖"), 3000);
                }
            });
        save->setEnabled(folder.isFetched() && canBookmarkSearch(current));
        save->setToolTip(save->isEnabled()
                             ? tr("Save the search text, tags and subfolders that are active now")
                             : tr("Enter search text or select a tag or subfolder first"));

        menu->addSection(tr("Saved searches"));
        if (bookmarks.isEmpty()) {
            auto *empty = menu->addAction(tr("No saved searches yet"));
            empty->setEnabled(false);
        }
        for (const auto &bookmark : bookmarks) {
            QString label = bookmark.name;
            // User-entered ampersands are literal, not menu mnemonics
            label.replace(QLatin1Char('&'), QStringLiteral("&&"));
            auto *action = menu->addAction(bookmarkIcon(), label, this,
                                           [this, bookmark] { openSearchBookmark(bookmark); });
            action->setToolTip(searchBookmarkSummary(bookmark));

            // Highlight the saved search that is active right now
            if (bookmark.query.trimmed() == current.query.trimmed() &&
                bookmark.tags == current.tags && bookmark.subfolders == current.subfolders) {
                QFont font = action->font();
                font.setBold(true);
                action->setFont(font);
            }
        }
        menu->addSeparator();
        auto *manage = menu->addAction(savedSearchIcon(QStringLiteral("configure")),
                                       tr("Manage saved searches…"), this,
                                       [this, folder] { manageSearchBookmarks(folder); });
        manage->setEnabled(!bookmarks.isEmpty());
    });

    return panel;
}

SearchFilterManager::SearchBookmark SearchFilterManager::currentSearchBookmark() const {
    SearchBookmark bookmark;
    bookmark.query = _ui->searchLineEdit->text();

    if (_mainWindow->isTagsEnabled()) {
        const int activeTagId = Tag::activeTagId();
        const auto appendTag = [&](int id) {
            QStringList path;
            if (id != Tag::AllUntaggedNotesId) {
                auto tag = Tag::fetch(id);
                if (!tag.isFetched()) {
                    return;
                }
                path = tag.getParentTagNames();
                std::reverse(path.begin(), path.end());
                path.append(tag.getName());
            }
            // Keep the active tag first when restoring a multi-selection.
            if (id == activeTagId) {
                bookmark.tags.prepend(path);
            } else {
                bookmark.tags.append(path);
            }
        };
        if (activeTagId != Tag::AllNotesId) {
            const auto selected = _ui->tagTreeWidget->selectedItems();
            if (selected.size() > 1 && activeTagId != Tag::AllUntaggedNotesId) {
                for (auto *item : selected) {
                    appendTag(item->data(0, Qt::UserRole).toInt());
                }
            } else {
                appendTag(activeTagId);
            }
        }
    }

    if (NoteFolder::isCurrentShowSubfolders() && !_mainWindow->_showNotesFromAllNoteSubFolders) {
        const auto selected = _ui->noteSubFolderTreeWidget->selectedItems();
        const int activeId = NoteSubFolder::activeNoteSubFolderId();
        if (selected.size() > 1) {
            for (auto *item : selected) {
                const int id = item->data(0, Qt::UserRole).toInt();
                const QString path = NoteSubFolder::fetch(id).relativePath();
                if (id == activeId) {
                    bookmark.subfolders.prepend(path);
                } else {
                    bookmark.subfolders.append(path);
                }
            }
        } else {
            bookmark.subfolders.append(NoteSubFolder::activeNoteSubFolder().relativePath());
        }
    }
    return bookmark;
}

QStringList SearchFilterManager::searchBookmarkFields(const SearchBookmark &bookmark) const {
    QStringList tags;
    for (const auto &path : bookmark.tags) {
        tags.append(path.isEmpty() ? tr("Untagged notes") : path.join(QStringLiteral(" / ")));
    }
    QStringList folders;
    for (const auto &path : bookmark.subfolders) {
        folders.append(path.isEmpty() ? tr("Note folder root") : path);
    }
    return {bookmark.query.trimmed(), tags.join(QStringLiteral(", ")),
            folders.join(QStringLiteral(", "))};
}

QString SearchFilterManager::searchBookmarkSummary(const SearchBookmark &bookmark) const {
    const auto fields = searchBookmarkFields(bookmark);
    return tr("Search text: %1\nTags: %2\nSubfolders: %3")
        .arg(fields.at(0).isEmpty() ? tr("Any text") : fields.at(0),
             fields.at(1).isEmpty() ? tr("Any tag") : fields.at(1),
             fields.at(2).isEmpty() ? tr("All subfolders") : fields.at(2));
}

bool SearchFilterManager::canBookmarkSearch(const SearchBookmark &bookmark) {
    return bookmark.query.trimmed().size() >= 2 || !bookmark.tags.isEmpty() ||
           !bookmark.subfolders.isEmpty();
}

QList<SearchFilterManager::SearchBookmark> SearchFilterManager::searchBookmarks(
    const NoteFolder &folder) {
    QList<SearchBookmark> bookmarks;
    const auto entries = folder.settingsValue(QStringLiteral("searchBookmarks")).toList();
    for (const auto &entry : entries) {
        const auto data = entry.toMap();
        SearchBookmark bookmark{data.value(QStringLiteral("name")).toString(),
                                data.value(QStringLiteral("query")).toString(),
                                {},
                                data.value(QStringLiteral("subfolders")).toStringList()};
        const auto tags = data.value(QStringLiteral("tags")).toList();
        for (const auto &tag : tags) {
            bookmark.tags.append(tag.toStringList());
        }
        bookmarks.append(bookmark);
    }
    return bookmarks;
}

void SearchFilterManager::storeSearchBookmarks(NoteFolder folder,
                                               const QList<SearchBookmark> &bookmarks) {
    QVariantList entries;
    for (const auto &bookmark : bookmarks) {
        QVariantList tags;
        for (const auto &path : bookmark.tags) {
            tags.append(path);
        }
        entries.append(QVariantMap{{QStringLiteral("name"), bookmark.name},
                                   {QStringLiteral("query"), bookmark.query},
                                   {QStringLiteral("tags"), tags},
                                   {QStringLiteral("subfolders"), bookmark.subfolders}});
    }
    folder.setSettingsValue(QStringLiteral("searchBookmarks"), entries);
}

QString SearchFilterManager::promptForBookmarkName(QWidget *parent, const SearchBookmark &bookmark,
                                                   const QList<SearchBookmark> &bookmarks,
                                                   int row) {
    const bool renaming = row >= 0;
    QDialog dialog(parent);
    dialog.setWindowTitle(renaming ? tr("Rename saved search") : tr("Save search"));
    dialog.setMinimumWidth(460);
    auto *layout = new QVBoxLayout(&dialog);
    layout->setSpacing(8);
    layout->setContentsMargins(20, 18, 20, 16);
    addDialogHeading(
        renaming ? tr("Rename saved search") : tr("Save current search"),
        renaming ? tr("Only the name changes. The search text and filters stay the same.")
                 : tr("Name this search to run it again from the Saved searches menu. It always "
                      "searches your current notes in “%1”.")
                       .arg(NoteFolder::currentNoteFolder().getName()),
        &dialog, layout);

    auto *nameLabel = new QLabel(tr("&Name"), &dialog);
    layout->addWidget(nameLabel);
    auto *name = new QLineEdit(bookmark.name, &dialog);
    name->setPlaceholderText(tr("For example, Project meetings"));
    name->setClearButtonEnabled(true);
    name->setMaxLength(100);
    nameLabel->setBuddy(name);
    layout->addWidget(name);

    // Keep the error row's space reserved so the dialog doesn't jump while typing
    auto *error = new QWidget(&dialog);
    auto *errorLayout = new QHBoxLayout(error);
    errorLayout->setContentsMargins(0, 0, 0, 0);
    errorLayout->setSpacing(6);
    auto *errorIcon = new QLabel(error);
    const int iconSize = dialog.style()->pixelMetric(QStyle::PM_SmallIconSize);
    errorIcon->setPixmap(
        dialog.style()->standardIcon(QStyle::SP_MessageBoxWarning).pixmap(iconSize, iconSize));
    errorLayout->addWidget(errorIcon);
    auto *errorText =
        new QLabel(tr("A saved search with this name already exists in this note folder."), error);
    errorLayout->addWidget(errorText, 1);
    QSizePolicy errorPolicy = error->sizePolicy();
    errorPolicy.setRetainSizeWhenHidden(true);
    error->setSizePolicy(errorPolicy);
    layout->addWidget(error);

    auto *includesLabel =
        new QLabel(renaming ? tr("Saved search") : tr("What will be saved"), &dialog);
    Utils::Gui::setMutedTextColor(includesLabel);
    layout->addWidget(includesLabel);
    const auto card = createSummaryCard(&dialog);
    setSummaryCard(card, searchBookmarkFields(bookmark));
    layout->addWidget(card.frame);

    layout->addSpacing(8);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, &dialog);
    auto *accept = buttons->addButton(renaming ? tr("Rename") : tr("Save search"),
                                      QDialogButtonBox::AcceptRole);
    if (!renaming) {
        accept->setIcon(savedSearchIcon(QStringLiteral("document-save")));
    } else {
        accept->setIcon(savedSearchIcon(QStringLiteral("document-edit")));
    }
    accept->setDefault(true);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    const auto validate = [&] {
        const QString text = name->text().trimmed();
        bool exists = false;
        for (int i = 0; i < bookmarks.size(); ++i) {
            if (i != row && bookmarks.at(i).name.compare(text, Qt::CaseInsensitive) == 0) {
                exists = true;
                break;
            }
        }
        error->setVisible(exists);
        accept->setEnabled(!exists && !text.isEmpty() &&
                           (!renaming || text != bookmarks.at(row).name));
    };
    connect(name, &QLineEdit::textChanged, &dialog, validate);
    validate();
    name->setFocus();
    name->selectAll();
    dialog.resize(dialog.sizeHint());
    return dialog.exec() == QDialog::Accepted ? name->text().trimmed() : QString();
}

void SearchFilterManager::manageSearchBookmarks(const NoteFolder &folder) {
    const auto current = currentSearchBookmark();
    auto bookmarks = searchBookmarks(folder);
    QDialog dialog(_mainWindow);
    dialog.setWindowTitle(tr("Saved searches"));
    dialog.resize(740, 440);
    auto *layout = new QVBoxLayout(&dialog);
    layout->setSpacing(8);
    layout->setContentsMargins(20, 18, 20, 16);
    addDialogHeading(tr("Saved searches"),
                     tr("Searches saved for “%1”. Double-click a search to run it, or drag it to "
                        "change the menu order.")
                         .arg(folder.getName()),
                     &dialog, layout);

    auto *content = new QHBoxLayout;
    content->setSpacing(18);
    layout->addLayout(content, 1);

    auto *list = new QListWidget(&dialog);
    list->setAccessibleName(tr("Saved searches"));
    list->setMinimumWidth(220);
    list->setMaximumWidth(280);
    list->setUniformItemSizes(true);
    list->setSpacing(1);
    list->setDragDropMode(QAbstractItemView::InternalMove);
    list->setDefaultDropAction(Qt::MoveAction);
    content->addWidget(list);
    for (const auto &bookmark : std::as_const(bookmarks)) {
        auto *item = new QListWidgetItem(bookmarkIcon(), bookmark.name, list);
        item->setToolTip(searchBookmarkSummary(bookmark));
    }

    auto *pages = new QStackedWidget(&dialog);
    content->addWidget(pages, 1);

    auto *details = new QWidget(pages);
    auto *detailsLayout = new QVBoxLayout(details);
    detailsLayout->setContentsMargins(0, 0, 0, 0);
    detailsLayout->setSpacing(10);
    auto *title = new QLabel(details);
    title->setTextFormat(Qt::PlainText);
    title->setWordWrap(true);
    Utils::Gui::setSectionHeaderFont(title);
    detailsLayout->addWidget(title);
    const auto card = createSummaryCard(details);
    detailsLayout->addWidget(card.frame);

    auto *actions = new QHBoxLayout;
    actions->setSpacing(6);
    auto *open =
        new QPushButton(savedSearchIcon(QStringLiteral("edit-find")), tr("&Open"), details);
    open->setToolTip(tr("Run this search and close the dialog"));
    auto *rename =
        new QPushButton(savedSearchIcon(QStringLiteral("document-edit")), tr("Re&name…"), details);
    rename->setToolTip(tr("Change the name of this saved search"));
    auto *replace = new QPushButton(savedSearchIcon(QStringLiteral("view-refresh")),
                                    tr("&Update to current search…"), details);
    actions->addWidget(open);
    actions->addWidget(rename);
    actions->addWidget(replace);
    actions->addStretch();
    detailsLayout->addLayout(actions);
    detailsLayout->addStretch();
    pages->addWidget(details);

    auto *empty = new QLabel(tr("No saved searches are left in this note folder.\n\nUse “Save "
                                "current search…” in the Saved searches menu to add one."),
                             pages);
    empty->setAlignment(Qt::AlignCenter);
    empty->setWordWrap(true);
    Utils::Gui::setMutedTextColor(empty);
    pages->addWidget(empty);

    // Keep the destructive action apart from the others, below the list it acts on
    layout->addSpacing(4);
    auto *bottom = new QHBoxLayout;
    auto *remove =
        new QPushButton(savedSearchIcon(QStringLiteral("edit-delete")), tr("&Remove…"), &dialog);
    remove->setToolTip(tr("Remove the selected saved search. No notes are deleted."));
    bottom->addWidget(remove);
    bottom->addStretch();
    auto *close = new QDialogButtonBox(QDialogButtonBox::Close, &dialog);
    connect(close, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    bottom->addWidget(close);
    layout->addLayout(bottom);

    const auto update = [&](int row) {
        remove->setEnabled(row >= 0 && row < bookmarks.size());
        if (row < 0 || row >= bookmarks.size()) {
            pages->setCurrentWidget(empty);
            return;
        }
        pages->setCurrentWidget(details);
        title->setText(bookmarks.at(row).name);
        setSummaryCard(card, searchBookmarkFields(bookmarks.at(row)));
        replace->setEnabled(canBookmarkSearch(current));
        replace->setToolTip(
            replace->isEnabled()
                ? tr("Keep the name, but use the search text and filters that are active now")
                : tr("There is no active search to use. Enter search text or select a tag or "
                     "subfolder first."));
    };
    connect(list, &QListWidget::currentRowChanged, &dialog, update);

    // Keep the stored order in sync with drag and drop reordering; names are unique
    connect(list->model(), &QAbstractItemModel::rowsMoved, &dialog, [&] {
        QList<SearchBookmark> reordered;
        for (int i = 0; i < list->count(); ++i) {
            for (const auto &bookmark : std::as_const(bookmarks)) {
                if (bookmark.name == list->item(i)->text()) {
                    reordered.append(bookmark);
                    break;
                }
            }
        }
        if (reordered.size() == bookmarks.size()) {
            bookmarks = reordered;
            storeSearchBookmarks(folder, bookmarks);
        }
        update(list->currentRow());
    });

    int openRow = -1;
    const auto openCurrent = [&] {
        openRow = list->currentRow();
        if (openRow >= 0) {
            dialog.accept();
        }
    };
    connect(open, &QPushButton::clicked, &dialog, openCurrent);
    connect(list, &QListWidget::itemActivated, &dialog, openCurrent);
    connect(rename, &QPushButton::clicked, &dialog, [&] {
        const int row = list->currentRow();
        const QString name = promptForBookmarkName(&dialog, bookmarks.at(row), bookmarks, row);
        if (!name.isEmpty()) {
            bookmarks[row].name = name;
            list->currentItem()->setText(name);
            storeSearchBookmarks(folder, bookmarks);
            update(row);
        }
    });
    connect(replace, &QPushButton::clicked, &dialog, [&] {
        const int row = list->currentRow();
        const auto saved = bookmarks.at(row);
        if (confirmBookmarkChange(
                &dialog, tr("Update saved search"),
                tr("Update “%1” to use the current search?\n\n"
                   "Currently saved:\n%2\n\nWill become:\n%3")
                    .arg(saved.name, searchBookmarkSummary(saved), searchBookmarkSummary(current)),
                tr("Update"))) {
            auto replacement = current;
            replacement.name = saved.name;
            bookmarks[row] = replacement;
            list->currentItem()->setToolTip(searchBookmarkSummary(replacement));
            storeSearchBookmarks(folder, bookmarks);
            update(row);
        }
    });
    const auto removeCurrent = [&] {
        const int row = list->currentRow();
        if (row < 0) {
            return;
        }
        if (confirmBookmarkChange(
                &dialog, tr("Remove saved search"),
                tr("Remove “%1” from saved searches?\n\nNo notes will be deleted.")
                    .arg(bookmarks.at(row).name),
                tr("Remove"))) {
            bookmarks.removeAt(row);
            {
                // The list's current row can change while its model is removing the item
                const QSignalBlocker blocker(list);
                delete list->takeItem(row);
                list->setCurrentRow(qMin(row, list->count() - 1));
            }
            storeSearchBookmarks(folder, bookmarks);
            update(list->currentRow());
        }
    };
    connect(remove, &QPushButton::clicked, &dialog, removeCurrent);
    auto *deleteShortcut = new QShortcut(QKeySequence::Delete, list);
    deleteShortcut->setContext(Qt::WidgetShortcut);
    connect(deleteShortcut, &QShortcut::activated, &dialog, removeCurrent);

    list->setCurrentRow(0);
    update(list->currentRow());
    list->setFocus();
    if (dialog.exec() == QDialog::Accepted && openRow >= 0 && openRow < bookmarks.size()) {
        openSearchBookmark(bookmarks.at(openRow));
    }
}

void SearchFilterManager::openSearchBookmark(const SearchBookmark &bookmark) {
    const auto warn = [this](const QString &message) {
        bookmarkMessage(_mainWindow, QMessageBox::Warning, tr("Cannot open saved search"), message);
    };
    auto *subfolderTree = _ui->noteSubFolderTreeWidget;
    QList<QTreeWidgetItem *> subfolderItems;
    if (!bookmark.subfolders.isEmpty()) {
        if (!NoteFolder::isCurrentShowSubfolders()) {
            warn(
                tr("This saved search uses subfolder filters, but the Subfolders panel is not "
                   "used in the current note folder view."));
            return;
        }
        for (const auto &path : bookmark.subfolders) {
            const auto folder = NoteSubFolder::fetchByPathData(path, QStringLiteral("/"));
            auto *item = Utils::Gui::getTreeWidgetItemWithUserData(subfolderTree, folder.getId());
            if ((!path.isEmpty() && !folder.isFetched()) || item == nullptr) {
                warn(tr("The saved subfolder “%1” is no longer available.").arg(path));
                return;
            }
            subfolderItems.append(item);
        }
    }

    QList<int> tagIds;
    for (const auto &path : bookmark.tags) {
        if (path.isEmpty()) {
            tagIds.append(Tag::AllUntaggedNotesId);
            continue;
        }
        const auto tag = Tag::getTagByNameBreadcrumbList(path, false);
        if (!tag.isFetched()) {
            warn(tr("The saved tag “%1” is no longer available.")
                     .arg(path.join(QStringLiteral(" / "))));
            return;
        }
        tagIds.append(tag.getId());
    }

    // Restore scope before the text, without running filters on intermediate selections.
    const QSignalBlocker blocker(_ui->searchLineEdit);
    if (NoteFolder::isCurrentShowSubfolders()) {
        const bool allSubfolders = subfolderItems.isEmpty();
        if (allSubfolders) {
            auto *all = Utils::Gui::getTreeWidgetItemWithUserData(subfolderTree, -1);
            if (all == nullptr) {
                // With recursive subfolder display, the root row covers all subfolders.
                all = Utils::Gui::getTreeWidgetItemWithUserData(subfolderTree, 0);
            }
            if (all != nullptr) {
                subfolderItems.append(all);
            }
        }
        const int id =
            allSubfolders ? 0 : subfolderItems.constFirst()->data(0, Qt::UserRole).toInt();
        NoteSubFolder::setAsActive(id);
        _mainWindow->setShowNotesFromAllNoteSubFolders(allSubfolders);
        restoreTreeSelection(subfolderTree, subfolderItems);
    }

    Tag::setAsActive(tagIds.isEmpty() ? Tag::AllNotesId : tagIds.constFirst());
    if (!tagIds.isEmpty() && !_mainWindow->isTagsEnabled()) {
        _mainWindow->_taggingDockWidget->show();
        _mainWindow->_taggingDockWidget->raise();
    }
    if (_mainWindow->isTagsEnabled()) {
        auto *tagTree = _ui->tagTreeWidget;
        const QSignalBlocker tagBlocker(tagTree);
        _mainWindow->reloadTagTree();
        QList<QTreeWidgetItem *> tagItems;
        if (tagIds.isEmpty()) {
            tagIds.append(Tag::AllNotesId);
        }
        for (const int id : std::as_const(tagIds)) {
            auto *item = Utils::Gui::getTreeWidgetItemWithUserData(tagTree, id);
            if (item != nullptr) {
                tagItems.append(item);
            }
        }
        restoreTreeSelection(tagTree, tagItems);
    }
    _ui->searchLineEdit->setText(bookmark.query);
    filterNotes();
}

/**
 * Jumps to "All notes" in the note subfolder and tag tree widget and triggers
 * a "Find note"
 */
void SearchFilterManager::on_actionFind_notes_in_all_subfolders_triggered() {
    // send an event to jump to "All notes" in the note subfolder tree widget
    _mainWindow->selectAllNotesInNoteSubFolderTreeWidget();

    // send an event to jump to "All notes" in the tag tree widget
    _mainWindow->selectAllNotesInTagTreeWidget();

    // trigger a "Find note"
    on_action_Find_note_triggered();
}

/**
 * Opens the widget to replace text in the current note
 */
void SearchFilterManager::on_actionReplace_in_current_note_triggered() {
    QOwnNotesMarkdownTextEdit *textEdit = _mainWindow->activeNoteTextEdit();
    textEdit->searchWidget()->activateReplace();
}

//
// set focus on search line edit if Ctrl + Shift + F was pressed
//
void SearchFilterManager::on_action_Find_note_triggered() {
    if (!Utils::Gui::enableDockWidgetQuestion(_mainWindow->_noteSearchDockWidget)) {
        return;
    }

    // Search for the selected text if there is any
    const auto selectedText = _mainWindow->activeNoteTextEdit()->textCursor().selectedText();
    if (!selectedText.isEmpty()) {
        _ui->searchLineEdit->setText(selectedText);
    }

    _mainWindow->changeDistractionFreeMode(false);
    _ui->searchLineEdit->setFocus();
    _ui->searchLineEdit->selectAll();
}

void SearchFilterManager::on_searchLineEdit_textChanged(const QString &arg1) {
    Q_UNUSED(arg1)
    filterNotes();
}

//
// jump to found note or create a new one if not found
//
void SearchFilterManager::on_searchLineEdit_returnPressed() { jumpToNoteOrCreateNew(); }

void SearchFilterManager::on_action_Find_text_in_note_triggered() {
    QOwnNotesMarkdownTextEdit *textEdit = _mainWindow->activeNoteTextEdit();
    textEdit->searchWidget()->activate();
}
