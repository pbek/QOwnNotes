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

#pragma once

#include <QTreeWidget>

#include "entities/note.h"
#include "utils/unlinkedmentions.h"

class QTreeWidgetItem;

class BacklinkWidget : public QTreeWidget {
    Q_OBJECT

   public:
    explicit BacklinkWidget(QWidget *parent = 0);

    void setResults(const QHash<Note, QSet<LinkHit>> &reverseLinkNotes,
                    QVector<UnlinkedMentions::Source> mentions = {}, const QString &title = {},
                    quint64 targetToken = 0, bool mentionsLoaded = false);
    bool shouldScanMentions() const;
    void filterResults(const QString &text);

   protected:
    void contextMenuEvent(QContextMenuEvent *event) override;
    void showEvent(QShowEvent *event) override;

   private slots:
    void onCurrentItemChanged(QTreeWidgetItem *current, QTreeWidgetItem *previous);
    void onItemClicked(QTreeWidgetItem *current, int column);

   private:
    void activateItem(QTreeWidgetItem *item);
    QVector<UnlinkedMentions::Source> _mentions;
    QTreeWidgetItem *_mentionSection = nullptr;
    quint64 _targetToken = 0;

   signals:
    void noteClicked(int noteId, const QString &markdown);
    void mentionsRequested();
    void mentionActivated(const UnlinkedMentions::Source &source, const UnlinkedMentions::Hit &hit,
                          quint64 targetToken, bool convert);
};
