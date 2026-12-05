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
 */

#include "backlinkwidget.h"

#include <QContextMenuEvent>
#include <QMenu>
#include <QSignalBlocker>
#include <QTreeWidgetItem>

#include "utils/gui.h"

namespace {
constexpr int NoteIdRole = Qt::UserRole;
constexpr int MarkdownRole = Qt::UserRole + 1;
constexpr int MentionSourceRole = Qt::UserRole + 2;
constexpr int MentionHitRole = Qt::UserRole + 3;
}    // namespace

BacklinkWidget::BacklinkWidget(QWidget *parent) : QTreeWidget(parent) {
    // we want to handle currentItemChanged because it also works with the keyboard
    QObject::connect(this, &BacklinkWidget::currentItemChanged, this,
                     &BacklinkWidget::onCurrentItemChanged);
    // we want to handle itemClicked because it allows to click on an item a 2nd time
    QObject::connect(this, &BacklinkWidget::itemClicked, this, &BacklinkWidget::onItemClicked);
    connect(this, &QTreeWidget::itemExpanded, this, [this](QTreeWidgetItem *item) {
        if (item == _mentionSection && isVisible()) {
            emit mentionsRequested();
        }
    });
}

void BacklinkWidget::showEvent(QShowEvent *event) {
    QTreeWidget::showEvent(event);
    if (shouldScanMentions()) {
        emit mentionsRequested();
    }
}

bool BacklinkWidget::shouldScanMentions() const {
    return isVisible() && _mentionSection != nullptr && _mentionSection->isExpanded();
}

void BacklinkWidget::filterResults(const QString &text) {
    const bool collapsed = _mentionSection != nullptr && !_mentionSection->isExpanded();
    const QSignalBlocker blocker(this);
    Utils::Gui::searchForTextInTreeWidget(this, text, Utils::Gui::panelFilterSearchFlags());
    // Filtering can expand matching parents; only explicit expansion starts a mentions scan.
    if (collapsed) {
        _mentionSection->setExpanded(false);
    }
}

/**
 * Emits the noteClicked signal to jump to the changed navigation item's note
 */
void BacklinkWidget::onCurrentItemChanged(QTreeWidgetItem *current, QTreeWidgetItem *previous) {
    Q_UNUSED(previous)
    activateItem(current);
}

/**
 * Emits the noteClicked signal to jump to the clicked navigation item's note
 */
void BacklinkWidget::onItemClicked(QTreeWidgetItem *current, int column) {
    Q_UNUSED(column)
    activateItem(current);
}

void BacklinkWidget::activateItem(QTreeWidgetItem *item) {
    if (item == nullptr) {
        return;
    }

    if (item->data(0, MentionHitRole).isValid()) {
        // Copy the result: navigating can rebuild the tree while handling the signal.
        const auto source = _mentions.at(item->data(0, MentionSourceRole).toInt());
        const auto hit = source.hits.at(item->data(0, MentionHitRole).toInt());
        emit mentionActivated(source, hit, _targetToken, false);
    } else if (item->data(0, NoteIdRole).isValid()) {
        emit noteClicked(item->data(0, NoteIdRole).toInt(), item->data(0, MarkdownRole).toString());
    }
}

void BacklinkWidget::contextMenuEvent(QContextMenuEvent *event) {
    auto *item =
        event->reason() == QContextMenuEvent::Keyboard ? currentItem() : itemAt(event->pos());
    if (item == nullptr || !item->data(0, MentionHitRole).isValid()) {
        return;
    }

    const auto source = _mentions.at(item->data(0, MentionSourceRole).toInt());
    const auto hit = source.hits.at(item->data(0, MentionHitRole).toInt());
    const auto targetToken = _targetToken;
    QMenu menu(this);
    auto *link = menu.addAction(tr("Link this mention"));
    if (menu.exec(event->globalPos()) == link) {
        emit mentionActivated(source, hit, targetToken, true);
    }
}

void BacklinkWidget::setResults(const QHash<Note, QSet<LinkHit>> &reverseLinkNotes,
                                QVector<UnlinkedMentions::Source> mentions, const QString &title,
                                quint64 targetToken, bool mentionsLoaded) {
    const bool expanded =
        _targetToken == targetToken && _mentionSection != nullptr && _mentionSection->isExpanded();
    const QSignalBlocker blocker(this);
    _mentionSection = nullptr;
    clear();
    _mentions = std::move(mentions);
    _targetToken = targetToken;

    // Iterate over reverseLinkNotes
    for (auto it = reverseLinkNotes.begin(); it != reverseLinkNotes.end(); ++it) {
        const Note &backlinkNote = it.key();
        const QSet<LinkHit> &linkTextList = it.value();

        auto *topItem = new QTreeWidgetItem();

        topItem->setText(0, backlinkNote.getName());

        // Show the linking notes in bold, so they stand out from the links in them
        QFont font = topItem->font(0);
        font.setBold(true);
        topItem->setFont(0, font);
        Utils::Gui::setTreeWidgetItemToolTipForNote(topItem, backlinkNote);
        // Disable selection for the top items
        topItem->setFlags(topItem->flags() & ~Qt::ItemIsSelectable);

        addTopLevelItem(topItem);

        for (const LinkHit &linkHit : linkTextList) {
            auto *item = new QTreeWidgetItem();

            item->setText(0, linkHit.text);
            item->setData(0, NoteIdRole, backlinkNote.getId());
            item->setData(0, MarkdownRole, linkHit.markdown);
            item->setToolTip(0, tr("Open note and find <code>%1</code>")
                                    .arg(Utils::Misc::htmlspecialchars(linkHit.markdown)));

            topItem->addChild(item);
        }
    }

    // The notes come in random order, so sort them and their links by name
    sortItems(0, Qt::AscendingOrder);

    if (targetToken != 0) {
        auto *section = new QTreeWidgetItem(this, {tr("Unlinked mentions: %1").arg(title)});
        _mentionSection = section;
        section->setFlags(section->flags() & ~Qt::ItemIsSelectable);
        auto font = section->font(0);
        font.setBold(true);
        section->setFont(0, font);
        if (_mentions.isEmpty()) {
            auto *status = new QTreeWidgetItem(
                section, {mentionsLoaded ? tr("No unlinked mentions") : tr("Searching…")});
            status->setFlags(status->flags() & ~Qt::ItemIsSelectable);
        }

        for (int sourceIndex = 0; sourceIndex < _mentions.size(); ++sourceIndex) {
            const auto &source = _mentions.at(sourceIndex);
            auto *note = new QTreeWidgetItem(section, {source.name});
            note->setToolTip(0, source.fileName);
            note->setFlags(note->flags() & ~Qt::ItemIsSelectable);
            for (int hitIndex = 0; hitIndex < source.hits.size(); ++hitIndex) {
                const auto &hit = source.hits.at(hitIndex);
                auto *item = new QTreeWidgetItem(note, {hit.snippet});
                item->setData(0, NoteIdRole, source.noteId);
                item->setData(0, MentionSourceRole, sourceIndex);
                item->setData(0, MentionHitRole, hitIndex);
                item->setToolTip(0, Utils::Misc::htmlspecialchars(hit.snippet));
            }
        }
    }
    expandAll();
    if (_mentionSection != nullptr) {
        _mentionSection->setExpanded(expanded);
    }
}
