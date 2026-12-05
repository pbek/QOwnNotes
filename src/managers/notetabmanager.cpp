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

#include "notetabmanager.h"

#include <entities/note.h>
#include <entities/tag.h>
#include <helpers/notetabmenu.h>
#include <services/settingsservice.h>
#include <utils/gui.h>

#include <QFrame>
#include <QGuiApplication>
#include <QHash>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPointer>
#include <QScreen>
#include <QShortcut>
#include <QTabBar>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QWindow>

#include "mainwindow.h"
#include "ui_mainwindow.h"

namespace {
class TabPickerButton : public QToolButton {
   public:
    using QToolButton::QToolButton;

   protected:
    bool eventFilter(QObject *watched, QEvent *event) override {
        // A QTabWidget does not automatically hide its corner widget along with the tab bar.
        if (event->type() == QEvent::ShowToParent || event->type() == QEvent::HideToParent) {
            setVisible(event->type() == QEvent::ShowToParent);
        }

        return QToolButton::eventFilter(watched, event);
    }
};
}    // namespace

NoteTabManager::NoteTabManager(MainWindow *mainWindow, Ui::MainWindow *ui, QObject *parent)
    : QObject(parent), _mainWindow(mainWindow), _ui(ui) {}

void NoteTabManager::setupTabPicker() {
    auto *tabs = _ui->noteEditTabWidget;
    // In document mode Qt paints the native tab-bar base in the tab strip and under its
    // corner button. Suppress it so it doesn't leave bright lines in the dark theme.
    tabs->tabBar()->setDrawBase(false);

    _tabPickerButton = new TabPickerButton(tabs);
    _tabPickerButton->setObjectName(QStringLiteral("openNoteTabsButton"));
    _tabPickerButton->setArrowType(Qt::DownArrow);
    _tabPickerButton->setAutoRaise(true);
    _tabPickerButton->setToolTip(_ui->actionOpen_note_tabs->text());
    _tabPickerButton->setAccessibleName(_ui->actionOpen_note_tabs->text());
    tabs->setCornerWidget(_tabPickerButton, Qt::TopRightCorner);
    _tabPickerButton->setVisible(!tabs->tabBar()->isHidden());
    tabs->tabBar()->installEventFilter(_tabPickerButton);

    connect(_tabPickerButton, &QToolButton::clicked, this, &NoteTabManager::showTabPicker);
    connect(_ui->actionOpen_note_tabs, &QAction::triggered, this, &NoteTabManager::showTabPicker);
}

void NoteTabManager::setupTabPositionActions() {
    const QList<QAction *> numberedActions = {
        _ui->actionSwitch_to_note_tab_1, _ui->actionSwitch_to_note_tab_2,
        _ui->actionSwitch_to_note_tab_3, _ui->actionSwitch_to_note_tab_4,
        _ui->actionSwitch_to_note_tab_5, _ui->actionSwitch_to_note_tab_6,
        _ui->actionSwitch_to_note_tab_7, _ui->actionSwitch_to_note_tab_8,
    };
    for (int index = 0; index < numberedActions.size(); ++index) {
        connect(numberedActions.at(index), &QAction::triggered, this,
                [this, index]() { switchToTab(index); });
    }
    connect(_ui->actionSwitch_to_last_note_tab, &QAction::triggered, this,
            [this]() { switchToTab(_ui->noteEditTabWidget->count() - 1); });
}

void NoteTabManager::switchToTab(int index) {
    auto *tabs = _ui->noteEditTabWidget;
    if (index < 0 || index >= tabs->count()) {
        return;
    }

    tabs->setCurrentIndex(index);
    _mainWindow->focusNoteTextEdit();
}

void NoteTabManager::applySettings() {
    const SettingsService settings;
    Utils::Gui::setNoteTabTagColorsEnabled(
        _ui->noteEditTabWidget, settings.value(QStringLiteral("showNoteTabTagColors")).toBool());
    Utils::Gui::setNoteTabHoverHighlightEnabled(
        _ui->noteEditTabWidget, _ui->noteTreeWidget, MainWindow::NoteType,
        settings.value(QStringLiteral("highlightNoteTabsOnHover")).toBool());
}

void NoteTabManager::scheduleTagColorRefresh() {
    if (_tagColorRefreshPending || !Utils::Gui::noteTabTagColorsEnabled(_ui->noteEditTabWidget)) {
        return;
    }
    _tagColorRefreshPending = true;
    QTimer::singleShot(0, this, [this]() {
        _tagColorRefreshPending = false;
        Utils::Gui::refreshNoteTabTagColors(_ui->noteEditTabWidget);
    });
}

void NoteTabManager::showTabPicker() {
    auto *tabs = _ui->noteEditTabWidget;
    auto *popup = new QFrame(_mainWindow, Qt::Popup);
    popup->setObjectName(QStringLiteral("openNoteTabsPopup"));
    popup->setAttribute(Qt::WA_DeleteOnClose);
    popup->setFrameShape(QFrame::StyledPanel);
    popup->setFrameShadow(QFrame::Raised);
    popup->setWindowTitle(tr("Open note tabs"));

    auto *layout = new QVBoxLayout(popup);
    auto *search = new QLineEdit(popup);
    search->setPlaceholderText(tr("Filter open note tabs…"));
    search->setAccessibleName(search->placeholderText());
    search->setClearButtonEnabled(true);
    layout->addWidget(search);

    auto *list = new QListWidget(popup);
    list->setAccessibleName(popup->windowTitle());
    list->setUniformItemSizes(true);
    list->setTextElideMode(Qt::ElideMiddle);
    list->setIconSize(QSize(12, 12));
    layout->addWidget(list);

    auto *emptyLabel = new QLabel(popup);
    emptyLabel->setAlignment(Qt::AlignCenter);
    emptyLabel->setWordWrap(true);
    layout->addWidget(emptyLabel);

    struct TabEntry {
        QPointer<QWidget> page;
        QIcon colorIcon;
    };
    QList<TabEntry> pages;
    QHash<QString, int> titleCounts;
    QHash<int, QIcon> colorIcons;
    for (int i = 0; i < tabs->count(); ++i) {
        auto *page = tabs->widget(i);
        const int noteId = Utils::Gui::getTabWidgetNoteId(tabs, i);
        if (noteId > 0) {
            // Look up tag colors once when opening the picker, not while typing its filter.
            if (!colorIcons.contains(noteId)) {
                const Note note = Note::fetch(noteId);
                const QColor color =
                    note.isFetched() ? Tag::fetchOneOfNoteWithColor(note).getColor() : QColor();
                colorIcons.insert(noteId, Utils::Gui::tagColorDotIcon(color));
            }
            pages.append(TabEntry{QPointer<QWidget>(page), colorIcons.value(noteId)});
            ++titleCounts[page->property("note-name").toString()];
        }
    }

    // Track pages rather than note IDs or tab indexes: a note can have multiple tabs.
    const auto updateList = [tabs, search, list, emptyLabel, pages, titleCounts]() {
        list->clear();
        QListWidgetItem *currentItem = nullptr;
        const QString filter = search->text().trimmed();
        for (int i = 0; i < pages.size(); ++i) {
            const auto &entry = pages.at(i);
            auto *page = entry.page.data();
            if (page == nullptr || tabs->indexOf(page) < 0) {
                continue;
            }

            const QString title = page->property("note-name").toString();
            const QString folder = page->property("note-subfolder-path-data")
                                       .toString()
                                       .replace(QLatin1Char('\n'), QLatin1Char('/'));
            if (!title.contains(filter, Qt::CaseInsensitive) &&
                !folder.contains(filter, Qt::CaseInsensitive)) {
                continue;
            }

            QString label = title;
            if (titleCounts.value(title) > 1) {
                label = tr("%1 — %2").arg(title, folder.isEmpty() ? tr("Note folder") : folder);
            }
            const bool isCurrent = page == tabs->currentWidget();
            auto *item = new QListWidgetItem(
                entry.colorIcon, isCurrent ? QStringLiteral("✓ %1").arg(label) : label, list);
            item->setToolTip(QStringLiteral("<qt>%1</qt>").arg(label.toHtmlEscaped()));
            item->setData(Qt::UserRole, i);
            if (isCurrent) {
                currentItem = item;
            }
        }

        const bool hasResults = list->count() > 0;
        list->setVisible(hasResults);
        emptyLabel->setText(pages.isEmpty() ? tr("No open note tabs")
                                            : tr("No matching note tabs"));
        emptyLabel->setVisible(!hasResults);
        if (hasResults) {
            list->setCurrentItem(currentItem != nullptr ? currentItem : list->item(0));
        }
    };

    const auto activate = [this, tabs, popup, pages](QListWidgetItem *item) {
        if (item == nullptr || !popup->isVisible()) {
            return;
        }

        const auto &page = pages.at(item->data(Qt::UserRole).toInt()).page;
        const int index = page ? tabs->indexOf(page.data()) : -1;
        if (index >= 0) {
            popup->close();
            tabs->setCurrentIndex(index);
            _mainWindow->focusNoteTextEdit();
        }
    };

    connect(search, &QLineEdit::textChanged, popup, updateList);
    connect(search, &QLineEdit::returnPressed, popup,
            [list, activate]() { activate(list->currentItem()); });
    connect(list, &QListWidget::itemClicked, popup, activate);
    connect(list, &QListWidget::itemActivated, popup, activate);
    auto *cancel = new QShortcut(QKeySequence(Qt::Key_Escape), popup);
    cancel->setContext(Qt::WidgetWithChildrenShortcut);
    connect(cancel, &QShortcut::activated, popup, &QWidget::close);

    // Browse results without moving keyboard focus out of the filter field.
    for (const auto key : {Qt::Key_Up, Qt::Key_Down}) {
        auto *shortcut = new QShortcut(QKeySequence(key), search);
        shortcut->setContext(Qt::WidgetShortcut);
        connect(shortcut, &QShortcut::activated, popup, [list, key]() {
            const int row = list->currentRow() + (key == Qt::Key_Up ? -1 : 1);
            if (row >= 0 && row < list->count()) {
                list->setCurrentRow(row);
            }
        });
    }

    updateList();

    // Anchor below the corner button, or to the editor when the tab bar is hidden.
    const QWidget *anchor = _mainWindow;
    if (_tabPickerButton->isVisible()) {
        anchor = _tabPickerButton;
    } else if (tabs->isVisible()) {
        anchor = tabs;
    }
    const QPoint topRight = anchor->mapToGlobal(QPoint(anchor->width(), 0));
    const int offset = anchor == _tabPickerButton ? anchor->height() : 0;
    const QPoint bottomRight = topRight + QPoint(0, offset);
    QScreen *screen = QGuiApplication::screenAt(topRight - QPoint(1, 0));
    if (screen == nullptr && _mainWindow->windowHandle() != nullptr) {
        screen = _mainWindow->windowHandle()->screen();
    }
    if (screen == nullptr) {
        screen = QGuiApplication::primaryScreen();
    }
    const QRect available = screen->availableGeometry();
    const int preferredWidth = qMax(320, popup->fontMetrics().averageCharWidth() * 50);
    const int width = qMin(available.width(), preferredWidth);
    const int height = qMin(available.height(), 280);
    popup->resize(width, height);
    const int y = bottomRight.y() + height <= available.bottom() + 1 ? bottomRight.y()
                                                                     : topRight.y() - height;
    popup->move(qBound(available.left(), bottomRight.x() - width, available.right() + 1 - width),
                qBound(available.top(), y, available.bottom() + 1 - height));
    search->setFocus();
    popup->show();
}

void NoteTabManager::updateCurrentTabData(const Note &note) const {
    Utils::Gui::updateTabWidgetTabData(_ui->noteEditTabWidget,
                                       _ui->noteEditTabWidget->currentIndex(), note);
}

void NoteTabManager::closeOrphanedTabs() const {
    const int maxIndex = _ui->noteEditTabWidget->count() - 1;

    for (int i = maxIndex; i >= 0; i--) {
        const int noteId = Utils::Gui::getTabWidgetNoteId(_ui->noteEditTabWidget, i);

        if (!Note::noteIdExists(noteId)) {
            removeNoteTab(i);
        }
    }
}

bool NoteTabManager::jumpToTab(const Note &note) const {
    const int noteId = note.getId();
    const int tabIndexOfNote = getNoteTabIndex(noteId);

    if (tabIndexOfNote == -1) {
        return false;
    }

    _ui->noteEditTabWidget->setCurrentIndex(tabIndexOfNote);
    QWidget *widget = _ui->noteEditTabWidget->currentWidget();

    if (widget->layout() == nullptr) {
        widget->setLayout(_ui->noteEditTabWidgetLayout);
        closeOrphanedTabs();
    }

    return true;
}

void NoteTabManager::openSelectedNotesInTab() {
    const auto selectedItems = _ui->noteTreeWidget->selectedItems();
    for (QTreeWidgetItem *item : selectedItems) {
        if (item->data(0, Qt::UserRole + 1) != MainWindow::NoteType) {
            continue;
        }

        const int noteId = item->data(0, Qt::UserRole).toInt();
        Note note = Note::fetch(noteId);

        if (!note.isFetched()) {
            continue;
        }

        //        setCurrentNote(note);
        //        openCurrentNoteInTab();

        openNoteInTab(note);
    }
}

void NoteTabManager::openNoteInTab(const Note &note, bool forceNewTab) {
    // Simulate a newly opened tab by updating the current tab with the last note
    if (_lastNoteId > 0) {
        auto previousNote = Note::fetch(_lastNoteId);

        // Open the previous note in a new tab only if it is not already open in a tab
        if (previousNote.isFetched() && getNoteTabIndex(_lastNoteId) == -1) {
            updateCurrentTabData(previousNote);
        }
    }

    const QString &noteName = note.getName();
    const int noteId = note.getId();

    // If forceNewTab is true, always create a new tab (set tabIndex to -1)
    // Otherwise, check if the note is already open in a tab
    int tabIndex = forceNewTab ? -1 : getNoteTabIndex(noteId);

    if (tabIndex == -1) {
        auto *widgetPage = new QWidget();
        widgetPage->setLayout(_ui->noteEditTabWidgetLayout);
        tabIndex = _ui->noteEditTabWidget->addTab(widgetPage, noteName);
    }

    Utils::Gui::updateTabWidgetTabData(_ui->noteEditTabWidget, tabIndex, note);

    _ui->noteEditTabWidget->setCurrentIndex(tabIndex);

    // remove the tab initially created by the ui file
    if (_ui->noteEditTabWidget->widget(0)->property("note-id").isNull()) {
        _ui->noteEditTabWidget->removeTab(0);
    }
}

void NoteTabManager::openCurrentNoteInTab() {
    // simulate a newly opened tab by updating the current tab with the last note
    if (_lastNoteId > 0) {
        auto previousNote = Note::fetch(_lastNoteId);

        // open the previous note in a new tab only if it is not already open in a tab
        if (previousNote.isFetched() && getNoteTabIndex(_lastNoteId) == -1) {
            updateCurrentTabData(previousNote);
        }
    }

    Note &currentNote = _mainWindow->currentNote;
    const QString &noteName = currentNote.getName();
    const int noteId = currentNote.getId();
    int tabIndex = getNoteTabIndex(noteId);

    if (tabIndex == -1) {
        auto *widgetPage = new QWidget();
        widgetPage->setLayout(_ui->noteEditTabWidgetLayout);
        tabIndex = _ui->noteEditTabWidget->addTab(widgetPage, noteName);
    }

    Utils::Gui::updateTabWidgetTabData(_ui->noteEditTabWidget, tabIndex, currentNote);

    _ui->noteEditTabWidget->setCurrentIndex(tabIndex);

    // remove the tab initially created by the ui file
    if (_ui->noteEditTabWidget->widget(0)->property("note-id").isNull()) {
        _ui->noteEditTabWidget->removeTab(0);
    }
}

int NoteTabManager::getNoteTabIndex(int noteId) const {
    return Utils::Gui::getTabWidgetIndexByProperty(_ui->noteEditTabWidget,
                                                   QStringLiteral("note-id"), noteId);
}

/**
 * Returns a list of note ids that are opened in tabs
 */
QList<int> NoteTabManager::getNoteTabNoteIdList() const {
    QList<int> resultList;

    for (int i = 0; i < _ui->noteEditTabWidget->count(); i++) {
        auto widget = _ui->noteEditTabWidget->widget(i);
        const int noteId = widget->property("note-id").toInt();
        resultList.append(noteId);
    }

    return resultList;
}

void NoteTabManager::on_noteEditTabWidget_currentChanged(int index) {
    QWidget *widget = _ui->noteEditTabWidget->currentWidget();

    if (widget == nullptr) {
        return;
    }

    const int noteId = widget->property("note-id").toInt();

    // close the tab if note doesn't exist anymore
    if (!Note::noteIdExists(noteId)) {
        removeNoteTab(index);
        return;
    }

    // Allow the subfolder of the note to be selected in the subfolder list
    // See: https://github.com/pbek/QOwnNotes/issues/2861
    if (!_mainWindow->_preserveNoteFilters &&
        SettingsService()
            .value(QStringLiteral("noteSubfoldersPanelTabsUnsetAllNotesSelection"))
            .toBool()) {
        _mainWindow->setShowNotesFromAllNoteSubFolders(false);
    }

    _mainWindow->setCurrentNoteFromNoteId(noteId);
    widget->setLayout(_ui->noteEditTabWidgetLayout);

    closeOrphanedTabs();
}

void NoteTabManager::on_noteEditTabWidget_tabCloseRequested(int index) { removeNoteTab(index); }

void NoteTabManager::on_actionPrevious_note_tab_triggered() {
    int index = _ui->noteEditTabWidget->currentIndex() - 1;

    if (index < 0) {
        index = _ui->noteEditTabWidget->count() - 1;
    }

    _ui->noteEditTabWidget->setCurrentIndex(index);
    _mainWindow->focusNoteTextEdit();
}

void NoteTabManager::on_actionNext_note_tab_triggered() {
    int index = _ui->noteEditTabWidget->currentIndex() + 1;

    if (index >= _ui->noteEditTabWidget->count()) {
        index = 0;
    }

    _ui->noteEditTabWidget->setCurrentIndex(index);
    _mainWindow->focusNoteTextEdit();
}

void NoteTabManager::on_actionClose_current_note_tab_triggered() {
    removeNoteTab(_ui->noteEditTabWidget->currentIndex());
}

void NoteTabManager::on_actionNew_note_in_new_tab_triggered() {
    _mainWindow->on_action_New_note_triggered();
    openCurrentNoteInTab();
}

/**
 * Close a note tab on a specific index.
 * @param index The index of the tab to close.
 */
bool NoteTabManager::removeNoteTab(int index) const {
    const int maxIndex = _ui->noteEditTabWidget->count() - 1;

    if (maxIndex <= 0 || index > maxIndex) {
        return false;
    }

    _ui->noteEditTabWidget->removeTab(index);
    return true;
}

void NoteTabManager::on_noteEditTabWidget_tabBarDoubleClicked(int index) {
    // If the empty area of the tab widget is clicked, open a new note in a new tab
    if (index == -1) {
        _mainWindow->createNewNote();
        openCurrentNoteInTab();
        return;
    }

    // Toggle the note tab pin state
    Utils::Gui::setTabWidgetTabSticky(
        _ui->noteEditTabWidget, index,
        !Utils::Gui::isTabWidgetTabSticky(_ui->noteEditTabWidget, index));
}

void NoteTabManager::on_actionToggle_note_stickiness_of_current_tab_triggered() {
    on_noteEditTabWidget_tabBarDoubleClicked(_ui->noteEditTabWidget->currentIndex());
}

/**
 * If the tab of current note was clicked now the subfolder of the note is
 * activated if that is needed to show the note in the note list
 */
void NoteTabManager::on_noteEditTabWidget_tabBarClicked(int index) {
    if (_ui->noteEditTabWidget->currentIndex() != index) {
        return;
    }

    if (!_mainWindow->showNotesFromAllNoteSubFolders() &&
        !_mainWindow->currentNote.isInCurrentNoteSubFolder()) {
        _mainWindow->jumpToNoteSubFolder(_mainWindow->currentNote.getNoteSubFolderId());
    }
}

/**
 * Note tab context menu
 */
void NoteTabManager::showNoteEditTabWidgetContextMenu(const QPoint &point) {
    auto *tabs = _ui->noteEditTabWidget;
    auto *bar = tabs->tabBar();
    const int index = bar->tabAt(point);
    const int noteId = Utils::Gui::getTabWidgetNoteId(tabs, index);
    if (noteId <= 0) {
        return;
    }

    const SettingsService settings;
    const auto ids =
        NoteTabMenu::visibleActions(settings.value(NoteTabMenu::orderSetting()).toStringList(),
                                    settings.value(NoteTabMenu::hiddenSetting()).toStringList());
    if (ids.isEmpty()) {
        return;
    }

    QMenu menu;
    for (const auto &id : ids) {
        menu.addAction(NoteTabMenu::label(id))->setData(id);
    }
    const QPointer<QWidget> page(tabs->widget(index));
    const QPointer<QTabWidget> tabsGuard(tabs);
    const auto *selected = menu.exec(bar->mapToGlobal(point));
    if (selected == nullptr || !tabsGuard || !page) {
        return;
    }

    // The tab may have moved, been closed, or changed notes while the menu was open.
    const int tabIndex = tabs->indexOf(page.data());
    if (Utils::Gui::getTabWidgetNoteId(tabs, tabIndex) != noteId) {
        return;
    }

    const QString id = selected->data().toString();
    if (id == NoteTabMenu::togglePinId()) {
        on_noteEditTabWidget_tabBarDoubleClicked(tabIndex);
    } else if (id == NoteTabMenu::closeOthersId()) {
        for (int i = tabs->count() - 1; i >= 0; --i) {
            if (Utils::Gui::getTabWidgetNoteId(tabs, i) != noteId) {
                removeNoteTab(i);
            }
        }
    } else if (id == NoteTabMenu::closeTabId()) {
        removeNoteTab(tabIndex);
    }
}
